#include "QRPredatorDirector.h"
#include "QRBuildPieceTag.h"
#include "QRCarcassSite.h"
#include "QRCharacter.h"
#include "QRColonyActorIndex.h"
#include "QRColonyBoardComponent.h"
#include "QRCraftingBench.h"
#include "QRCraftingComponent.h"
#include "QRDefenceDirector.h"
#include "QRDefencePiece.h"
#include "QRDepotActor.h"
#include "QRDifficultyRules.h"
#include "QRGameMode.h"
#include "QRGameState.h"
#include "QRInventoryComponent.h"
#include "QRItemCatalog.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMountHusbandryComponent.h"
#include "QRNPCColonist.h"
#include "QRPenDirector.h"
#include "QRPenPiece.h"
#include "QRPowerPiece.h"
#include "QRSaveSnapshotLibrary.h"
#include "QRSaveTypes.h"
#include "QRSky.h"
#include "QRSurvivalComponent.h"
#include "QRUISound.h"
#include "QRWeatherComponent.h"
#include "QRWildlifeAIController.h"
#include "QRWildlifeBase.h"
#include "QRWorldItem.h"
#include "Wildlife/QRWildlife_ColonyDog.h"
#include "Wildlife/QRWildlife_HookjawStalker.h"
#include "Wildlife/QRWildlife_TrenchDiggers.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

namespace QRHunters
{
	constexpr float BeatSeconds = 1.0f;
	constexpr double LookEveryHours = 0.25;   // twelve seconds of play
	constexpr double ToldCm = 15000.0;        // who hears about things at the camp
	constexpr double BackCm = 10000.0;        // who counts as back at it

	static bool IsRawMeat(FName Item) { return QRPressure::IsRawMeat(TCHAR_TO_ANSI(*Item.ToString())); }
	static bool IsNight(double Hour) { return FMath::Fmod(Hour, 24.0) >= 12.0; }   // the clock starts at dawn

	static bool IsDown(const AActor* Person)
	{
		const UQRSurvivalComponent* Vitals = Person ? Person->FindComponentByClass<UQRSurvivalComponent>() : nullptr;
		return Vitals && Vitals->bIsDead;
	}

	static AQRWildlifeAIController* BrainOf(const AQRWildlifeBase* Animal)
	{
		return Animal ? Cast<AQRWildlifeAIController>(Animal->GetController()) : nullptr;
	}

	static UQRMountHusbandryComponent* KeptBy(const AQRWildlifeBase* Animal)
	{
		UQRMountHusbandryComponent* Care = Animal && !Animal->IsDead()
			? Animal->FindComponentByClass<UQRMountHusbandryComponent>() : nullptr;
		return Care && (Care->bIsTamed || Care->bPenned) ? Care : nullptr;
	}

	static FString NameOf(const AQRWildlifeBase& Animal)
	{
		const UQRMountHusbandryComponent* Care = Animal.FindComponentByClass<UQRMountHusbandryComponent>();
		const FString Kind = Animal.SpeciesDisplayName.ToString();
		return Care && !Care->MountName.IsEmpty() ? FString::Printf(TEXT("%s (%s)"), *Care->MountName, *Kind)
			: TEXT("the ") + Kind;
	}

	// "a Hookjaw", "an Ironstag", at the head of a sentence.
	static FString One(const AQRWildlifeBase& Animal)
	{
		const FString Kind = Animal.SpeciesDisplayName.ToString();
		return (FString(TEXT("AEIOU")).Contains(Kind.Left(1)) ? TEXT("An ") : TEXT("A ")) + Kind;
	}

	// "on the north side", "in the middle of the camp".
	static FString Where(const UObject* World, const FVector& At)
	{
		const UQRDefenceDirector* Plan = UQRDefenceDirector::Get(World);
		const FString Side = Plan ? Plan->SideOf(At) : FString();
		if (Side.IsEmpty() || Side == TEXT("far")) return TEXT("not far off");
		return Side == TEXT("middle") ? FString(TEXT("in the middle of the camp")) : FString::Printf(TEXT("on the %s side"), *Side);
	}

	// "The Silt Hounds", "A Hookjaw".
	static FString Who(const QRPressure::Visitor& Kind, int32 Heads)
	{
		if (Heads != 1) return FString(TEXT("The ")) + ANSI_TO_TCHAR(Kind.Many);
		const FString One = ANSI_TO_TCHAR(Kind.One);
		return (FString(TEXT("AEIOU")).Contains(One.Left(1)) ? TEXT("An ") : TEXT("A ")) + One;
	}
}

// ── Setting up ─────────────────────────────────────────────────

UQRPredatorDirector* UQRPredatorDirector::Get(const UObject* WorldContext)
{
	const UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	return W ? W->GetSubsystem<UQRPredatorDirector>() : nullptr;
}

bool UQRPredatorDirector::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UQRPredatorDirector::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.GetNetMode() == NM_Client) return;
	InWorld.GetTimerManager().SetTimer(Beat, this, &UQRPredatorDirector::Step, QRHunters::BeatSeconds, true);
}

void UQRPredatorDirector::Capture(FQRPredatorSaveData& Out) const
{
	Out.Pressure = Pressure;
	Out.Noise = Noise;
	Out.QuietUntil = QuietUntil;
	Out.Mornings = Mornings;
	Out.News = News;
}

void UQRPredatorDirector::Restore(const FQRPredatorSaveData& In)
{
	Pressure = FMath::Clamp(In.Pressure, 0.0f, 100.0f);
	Noise = FMath::Clamp(In.Noise, 0.0f, 1.0f);
	QuietUntil = In.QuietUntil;
	Mornings = FMath::Max(In.Mornings, 0);
	News = In.News;
	LastHour = -1.0;
	Visit = FVisit();   // the pack it was about went with the old world's herds
}

// ── What gives the camp away ───────────────────────────────────

void UQRPredatorDirector::Heard(const UWorld* World, const FVector& Where, float RadiusCm)
{
	const float Much = QRPressure::OfShot(RadiusCm);
	UQRPredatorDirector* Self = Much > 0.0f && World ? World->GetSubsystem<UQRPredatorDirector>() : nullptr;
	if (!Self || !Self->bCamp) return;
	if (FVector::DistSquared2D(Where, Self->Middle) > FMath::Square(1.5 * QRPressure::CampCm)) return;
	Self->Noise = FMath::Min(1.0f, Self->Noise + Much);
}

bool UQRPredatorDirector::KeepsShut(const AActor& Store)
{
	const UQRBuildPieceTag* Tag = Store.FindComponentByClass<UQRBuildPieceTag>();
	return Tag && QRPressure::KeepsShut(TCHAR_TO_ANSI(*Tag->PieceId.ToString()));
}

void UQRPredatorDirector::Look()
{
	UWorld* W = GetWorld();
	const AQRGameMode* GM = W ? W->GetAuthGameMode<AQRGameMode>() : nullptr;
	Seen = QRPressure::Camp();
	Lights.Reset();
	Lamps = 0;
	bool bSettled = false;
	bCamp = GM && GM->GetColonyAnchor(Middle, &bSettled) && bSettled;
	if (!bCamp) return;

	const double Reach2 = FMath::Square(double(QRPressure::CampCm));
	auto Near = [this, Reach2](const AActor* A) { return A && FVector::DistSquared2D(A->GetActorLocation(), Middle) <= Reach2; };

	int32 Generators = 0, Working = 0, Fires = 0;
	if (const UQRPowerGridSubsystem* Grid = UQRPowerGridSubsystem::Get(W))
	{
		for (const TWeakObjectPtr<AQRPowerPiece>& Entry : Grid->GetPieces())
		{
			const AQRPowerPiece* Piece = Entry.Get();
			if (!Near(Piece) || !Piece->bLive) continue;
			if (Piece->GetKind() == QRPower::Kind::Generator) ++Generators;
			if (Piece->GetKind() != QRPower::Kind::Floodlight) continue;
			++Lamps;
			Lights.Add(FVector4(Piece->GetActorLocation(), QRPressure::LampCm));
		}
	}
	for (AActor* Table : UQRColonyActorIndex::Benches(W))
	{
		const AQRCraftingBench* Bench = Cast<AQRCraftingBench>(Table);
		if (!Near(Bench)) continue;
		if (Bench->Crafting && Bench->Crafting->IsCrafting()) ++Working;
		if (!Bench->HasOpenFire()) continue;
		++Fires;
		Lights.Add(FVector4(Bench->GetActorLocation(), QRPressure::FireCm));
	}
	for (AQRDepotActor* Store : UQRColonyActorIndex::Depots(W))
	{
		if (!Near(Store) || !Store->Storage) continue;
		const bool bShut = KeepsShut(*Store);
		for (const UQRItemInstance* Item : Store->Storage->Items)
		{
			const UQRItemDefinition* Def = Item ? Item->Definition.Get() : nullptr;
			if (!Def || Def->Category != EQRItemCategory::Food) continue;
			Seen.Food += float(Item->Quantity);
			if (!bShut && QRHunters::IsRawMeat(Def->ItemId)) Seen.RawKg += Def->MassKg * float(Item->Quantity);
		}
	}
	TArray<FVector> Bodies;
	for (TActorIterator<AQRCarcassSite> It(W); It; ++It)
	{
		if (!Near(*It)) continue;
		// Bare bones still smell a little.
		Seen.Carrion += float(FMath::Max(1, It->MeatLeft()));
		Bodies.Add(It->GetActorLocation());
	}
	for (TActorIterator<AQRWorldItem> It(W); It; ++It)
	{
		if (!Near(*It) || !QRHunters::IsRawMeat(It->ItemId)) continue;
		const FVector At = It->GetActorLocation();
		// What fell from a body is counted with it.
		if (Bodies.ContainsByPredicate([&At](const FVector& B) { return FVector::DistSquared2D(B, At) < 400.0 * 400.0; })) continue;
		Seen.Carrion += float(It->Quantity);
	}
	for (TActorIterator<AQRWildlifeBase> It(W); It; ++It)
	{
		if (Near(*It) && QRHunters::KeptBy(*It)) Seen.Herd += It->MassKg >= 150.0f ? 1.0f : 0.5f;
	const UQRPenDirector* Yards = UQRPenDirector::Get(this);
	Seen.Clean = Yards ? float(Yards->CleanShare()) : 0.0f;
	}
	Seen.Noise = QRPressure::Unit(Noise + QRPressure::OfMachines(Generators, Working));
	Seen.Light = QRPressure::OfLights(Fires, Lamps);
}

bool UQRPredatorDirector::IsLit(const FVector& At) const
{
	const AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	return GM && GM->IsCurrentlyNight() && UnderLamp(At);
}

bool UQRPredatorDirector::UnderLamp(const FVector& At) const
{
	return Lights.ContainsByPredicate([&At](const FVector4& L)
		{ return FVector::DistSquared2D(FVector(L), At) < FMath::Square(L.W); });
}

FString UQRPredatorDirector::Because() const
{
	QRPressure::Cause Why[2];
	const int N = QRPressure::Why(Seen, Why);
	if (N == 0) return FString();
	const FString First = ANSI_TO_TCHAR(QRPressure::Said(Why[0]));
	return N == 1 ? First : First + TEXT(" and ") + ANSI_TO_TCHAR(QRPressure::Said(Why[1]));
}

FString UQRPredatorDirector::Describe() const
{
	const FString How = ANSI_TO_TCHAR(QRPressure::Said(QRPressure::MoodAt(Pressure)));
	const FString Why = Because();
	return Why.IsEmpty() || Pressure < 20.0f ? How : How + TEXT(": ") + Why;
}

// ── The clock ──────────────────────────────────────────────────

void UQRPredatorDirector::Step()
{
	const UWorld* W = GetWorld();
	const AQRGameMode* GM = W ? W->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!GM || GM->IsWorldBuildActive()) return;

	LookForHunters();
	if (!News.IsEmpty() && Tell(News, false, QRHunters::BackCm)) News.Reset();
	if (Visit.bOn) RunVisit(QRHunters::BeatSeconds);

	const double Now = GM->GetTotalGameHours();
	if (LastHour < 0.0 || Now < LastHour)
	{
		LastHour = Now;   // just begun, or loaded
		Look();
		return;
	}
	if (Now - LastHour < QRHunters::LookEveryHours) return;
	Look();
	// Through a night slept away hour by hour, like any other.
	const bool bSkipped = Now - LastHour > 1.5;
	for (double T = FMath::Max(LastHour, Now - 240.0); T < Now; )
	{
		const double Next = FMath::Min(Now, FMath::FloorToDouble(T) + 1.0);
		const float Part = float(Next - T);
		Noise *= FMath::Pow(0.5f, Part / QRPressure::NoiseHalfHours);
		Pressure = QRPressure::Step(Pressure, Seen, QRHunters::IsNight(T), Part);
		if (FMath::FloorToDouble(Next) > FMath::FloorToDouble(T)) OnHour(int64(FMath::FloorToDouble(Next)), bSkipped);
		T = Next;
	}
	LastHour = Now;
}

void UQRPredatorDirector::OnHour(int64 Hour, bool bSkipped)
{
	if (!bCamp) return;
	if (Hour % 24 == 0) Morning();
	else if (Hour % 24 > 12)
	{
		if (Hour % 24 == 17 && !bSkipped && !Visit.bOn && Pressure >= QRPressure::HowlAt) Call();
		Consider(double(Hour), bSkipped, false);
	}
}

void UQRPredatorDirector::Call()
{
	if (!Tell(TEXT("Something calls out in the dark, and something answers."), false, QRHunters::ToldCm)) return;
	// From the throat of one that is out there, if any is.
	AQRWildlifeBase* Nearest = nullptr;
	double Least = FMath::Square(50000.0);
	for (TActorIterator<AQRWildlifeBase> It(GetWorld()); It; ++It)
	{
		if (It->IsDead() || It->BehaviorRole != EQRWildlifeBehaviorRole::Predator) continue;
		const double D = FVector::DistSquared2D(It->GetActorLocation(), Middle);
		if (D < Least) { Least = D; Nearest = *It; }
	}
	if (Nearest) Nearest->Voice(AQRWildlifeBase::EVoice::Charge);
	else
	{
		const FVector Out = FRotator(0.0, FMath::FRandRange(0.0, 360.0), 0.0).Vector();
		QRUISound::PlayCue(GetWorld(), Middle + Out * 9000.0, TEXT("Creature_1-21"), 0.8f, 0.8f);   // the host's ears only
	}
}

void UQRPredatorDirector::Morning()
{
	if (Pressure < QRPressure::TracksAt) return;
	++Mornings;
	// Whose they are: the boldest that has its ground around here.
	const QRPressure::Visitor* Boldest = nullptr;
	if (AQRFaunaStreamer* Herds = AQRFaunaStreamer::Find(GetWorld()))
	{
		TArray<AQRFaunaStreamer::FPack> Packs;
		Herds->PacksAround(Middle, QRPressure::RangeKm(Pressure) * 100000.0, Packs);
		for (const AQRFaunaStreamer::FPack& P : Packs)
		{
			const FName Species = GetDefault<AQRWildlifeBase>(P.Cls)->SpeciesId;
			const QRPressure::Visitor* V = QRPressure::Find(TCHAR_TO_ANSI(*Species.ToString()));
			if (V && (!Boldest || QRPressure::Dares(*V, Pressure) > QRPressure::Dares(*Boldest, Pressure))) Boldest = V;
		}
	}
	FString Line = TEXT("Tracks round the camp this morning");
	if (Boldest) Line += FString(TEXT(", ")) + ANSI_TO_TCHAR(Boldest->Many) + TEXT(" by the look of them");
	const FString Why = Because();
	Line += Why.IsEmpty() ? FString(TEXT(".")) : FString::Printf(TEXT(". What draws them is %s."), *Why);
	Tell(Line, false, QRHunters::ToldCm);
}

bool UQRPredatorDirector::Consider(double Hour, bool bSkipped, bool bForced)
{
	UWorld* W = GetWorld();
	AQRFaunaStreamer* Herds = AQRFaunaStreamer::IsEnabled() ? AQRFaunaStreamer::Find(W) : nullptr;
	if (!Herds || !bCamp || Visit.bOn) return false;
	if (!bForced)
	{
		if (Mornings == 0 || Hour < QuietUntil) return false;
		// Shots, shouting and raiders between the houses: not tonight.
		const UQRDefenceDirector* Plan = UQRDefenceDirector::Get(W);
		if (Plan && Plan->UnderAttack()) return false;
		// In a storm they lie up like everybody else.
		const AGameStateBase* State = W->GetGameState();
		const UQRWeatherComponent* Weather = State ? State->FindComponentByClass<UQRWeatherComponent>() : nullptr;
		if (Weather && Weather->HasActiveEvent()) return false;
	}

	struct FCaller { AQRFaunaStreamer::FPack Pack; const QRPressure::Visitor* Kind; float Dare; };
	TArray<FCaller> Callers;
	TArray<AQRFaunaStreamer::FPack> Packs;
	Herds->PacksAround(Middle, QRPressure::RangeKm(bForced ? 100.0f : Pressure) * 100000.0, Packs);
	float Total = 0.0f, Most = -1.0f;
	for (const AQRFaunaStreamer::FPack& P : Packs)
	{
		const FName Species = GetDefault<AQRWildlifeBase>(P.Cls)->SpeciesId;
		const QRPressure::Visitor* V = QRPressure::Find(TCHAR_TO_ANSI(*Species.ToString()));
		if (!V) continue;
		const float Dare = bForced ? 10.0f : QRPressure::Dares(*V, Pressure);
		if (Dare < 0.0f) continue;
		Callers.Add({P, V, Dare});
		Total += 10.0f + Dare;
		Most = FMath::Max(Most, Dare);
	}
	if (Callers.Num() == 0)
	{
		// Nobody lives near. A loner passing through will do, a little later.
		const QRPressure::Visitor* V = QRPressure::Find("ANM_HookjawStalker");
		const float Dare = !V ? -1.0f : bForced ? 10.0f : QRPressure::Dares(*V, Pressure) - QRPressure::StrayExtra;
		if (Dare < 0.0f) return false;
		Callers.Add({Herds->PassingThrough(Middle, AQRWildlife_HookjawStalker::StaticClass(), Pressure > 65.0f ? 2 : 1), V, Dare});
		Total = 10.0f + Dare;
		Most = Dare;
	}
	if (!bForced && FMath::FRand() >= QRPressure::Chance(Most, Lamps) * QRDifficulty::Threat(AQRGameState::DifficultyOf(this))) return false;

	const FCaller* Chosen = &Callers.Last();
	float At = FMath::FRand() * Total;
	for (const FCaller& C : Callers)
	{
		At -= 10.0f + C.Dare;
		if (At <= 0.0f) { Chosen = &C; break; }
	}
	if (!bSkipped && AnybodyNear(QRPressure::SeenFromCm)) return StartVisit(Chosen->Pack, *Chosen->Kind);
	Unseen(Chosen->Pack, *Chosen->Kind, bSkipped && AnybodyNear(QRPressure::SeenFromCm));
	return true;
}

// ── A visit people are there for ───────────────────────────────

bool UQRPredatorDirector::StartVisit(const AQRFaunaStreamer::FPack& Pack, const QRPressure::Visitor& Kind)
{
	AQRFaunaStreamer* Herds = AQRFaunaStreamer::Find(GetWorld());
	if (!Herds) return false;
	// From where they live, or from anywhere when that is nowhere.
	const FVector Side = Pack.AwayCm > 100.0 ? Herds->GroundOf(Pack.Key)
		: Middle + FRotator(0.0, FMath::FRandRange(0.0, 360.0), 0.0).Vector() * 100000.0;
	FVector Stage;
	if (!Herds->FindStage(Middle, Side, QRPressure::StageMinCm, QRPressure::StageMaxCm, Stage)) return false;
	if (!Herds->Lead(Pack, Stage)) return false;
	Visit = FVisit();
	Visit.bOn = true;
	Visit.Pack = Pack;
	Visit.Kind = &Kind;
	Visit.Stage = Stage;
	UE_LOG(LogTemp, Log, TEXT("[QRHunters] %d %s come to the camp from %.0f m off (pressure %.0f: %s)"),
		Pack.Heads, ANSI_TO_TCHAR(Kind.Many), FVector::Dist2D(Stage, Middle) / 100.0, Pressure, *Because());
	return true;
}

UQRPredatorDirector::FGuest* UQRPredatorDirector::GuestOf(const AQRWildlifeBase& Animal)
{
	return Visit.bOn ? Visit.Guests.FindByPredicate([&Animal](const FGuest& G) { return G.Animal.Get() == &Animal; }) : nullptr;
}

void UQRPredatorDirector::LookForHunters()
{
	Hunters.Reset();
	const double Now = GetWorld()->GetTimeSeconds();
	for (TActorIterator<AQRWildlifeBase> It(GetWorld()); It; ++It)
	{
		AQRWildlifeBase* A = *It;
		if (A->BehaviorRole != EQRWildlifeBehaviorRole::Predator || A->IsDead() || A->IsDown() || A->IsDormant() || A->IsConcealed()) continue;
		if (A->AIState == EQRWildlifeAIState::Fleeing || A->AIState == EQRWildlifeAIState::Fleeing_Injured) continue;
		const AQRWildlifeAIController* Brain = QRHunters::BrainOf(A);
		// On its way out it is let go.
		if (!Brain || Brain->GetErrand() == AQRWildlifeAIController::EErrand::Away) continue;
		AActor* const Prey = Brain->HuntTarget();
		const AQRNPCColonist* Person = Cast<AQRNPCColonist>(Prey);
		const bool bAfterUs = Brain->GetErrand() != AQRWildlifeAIController::EErrand::None || Person || Cast<AQRCharacter>(Prey)
			|| QRHunters::KeptBy(Cast<AQRWildlifeBase>(Prey));
		const FVector At = A->GetActorLocation();
		if (!bAfterUs && !(bCamp && FVector::DistSquared2D(At, Middle) < FMath::Square(double(QRPressure::AmongUsCm)))) continue;
		Hunters.Add(A);
		if (!Person || Now < NextCry) continue;
		NextCry = Now + 20.0;
		Tell(FString::Printf(TEXT("%s is after %s, %s!"), *QRHunters::One(*A), *Person->DisplayName.ToString(), *QRHunters::Where(this, At)),
			true, QRHunters::ToldCm);
	}
}

AQRWildlifeBase* UQRPredatorDirector::NearestHunter(const FVector& From, float WithinCm) const
{
	AQRWildlifeBase* Best = nullptr;
	double Least = FMath::Square(double(WithinCm));
	for (const TWeakObjectPtr<AQRWildlifeBase>& One : Hunters)
	{
		AQRWildlifeBase* A = One.Get();
		if (!A || A->IsDead() || A->IsDown() || A->AIState == EQRWildlifeAIState::Fleeing ||
			A->AIState == EQRWildlifeAIState::Fleeing_Injured) continue;
		const double Away = FVector::DistSquared2D(A->GetActorLocation(), From);
		if (Away < Least) { Least = Away; Best = A; }
	}
	return Best;
}

void UQRPredatorDirector::DugThrough(const AQRWildlifeBase& Animal)
{
	// What was out of reach a moment ago may not be any more.
	Visit.Barred.Reset();
	Tell(FString::Printf(TEXT("%s has dug through a wall, %s."), *QRHunters::One(Animal), *QRHunters::Where(this, Animal.GetActorLocation())),
		true, QRHunters::ToldCm);
}

void UQRPredatorDirector::RunVisit(float Seconds)
{
	const AQRFaunaStreamer* Herds = AQRFaunaStreamer::Find(GetWorld());
	const AQRGameMode* GM = GetWorld()->GetAuthGameMode<AQRGameMode>();
	if (!Herds || !GM) { Visit = FVisit(); return; }
	Visit.Seconds += Seconds;
	if (!AnybodyNear(2.0 * QRPressure::SeenFromCm))
	{
		// Everybody has left: the rest of it goes by the numbers.
		const FVisit Left = MoveTemp(Visit);
		Visit = FVisit();
		AQRFaunaStreamer::Find(GetWorld())->SendOff(Left.Pack.Key);
		Unseen(Left.Pack, *Left.Kind, false);
		return;
	}

	TArray<AQRWildlifeBase*> There;
	int32 StillToCome = 0;
	Herds->MembersOf(Visit.Pack.Key, There, StillToCome);
	const bool bFirst = Visit.Guests.Num() == 0;
	for (AQRWildlifeBase* A : There)
	{
		if (A->IsDead() || GuestOf(*A)) continue;
		// Its brain moves in a moment after its body.
		if (!QRHunters::BrainOf(A)) continue;
		FGuest G;
		G.Animal = A;
		Visit.Guests.Add(G);
		++Visit.Size;
		NextFor(*A);
	}
	if (bFirst && Visit.Guests.Num() > 0)
	{
		for (TActorIterator<AQRWildlifeBase> It(GetWorld()); It; ++It)
			if (QRHunters::KeptBy(*It) && FVector::DistSquared2D(It->GetActorLocation(), Middle) < FMath::Square(QRHunters::ToldCm))
				Visit.Herd.Emplace(*It, QRHunters::NameOf(**It));
		if (AQRWildlifeBase* Lead = Visit.Guests[0].Animal.Get()) Lead->Voice(AQRWildlifeBase::EVoice::Stalk);
		Tell(TEXT("Something moves in the dark beyond the camp."), false, QRHunters::ToldCm);
	}
	if (Visit.Guests.Num() == 0)
	{
		// Not one found ground to stand on: as if it had never been.
		if (StillToCome == 0 && Visit.Seconds > 10.0f) Visit = FVisit();
		return;
	}

	// From up there one sees them come, and how many.
	if (!Visit.bSeen)
	{
		const UQRDefenceDirector* Plan = UQRDefenceDirector::Get(this);
		for (const FGuest& G : Visit.Guests)
		{
			const AQRWildlifeBase* A = G.Animal.Get();
			const AQRDefencePiece* Post = Plan && A && !A->IsDead() && !G.bOut ? Plan->PostThatSees(A->GetActorLocation()) : nullptr;
			if (!Post || !Post->GetWatcher()) continue;
			Visit.bSeen = true;
			Tell(FString::Printf(TEXT("%s on watch: %d %s, %s."), *Post->GetWatcher()->DisplayName.ToString(), Visit.Guests.Num(),
				ANSI_TO_TCHAR(Visit.Guests.Num() == 1 ? Visit.Kind->One : Visit.Kind->Many), *QRHunters::Where(this, A->GetActorLocation())),
				true, QRHunters::ToldCm);
			UQRColonyBoardComponent::Noise(this, Post->DeckAt(), QRDefence::Sound::Alarm);
			break;
		}
	}

	// Whichever of them it was, and whatever it had come for.
	for (int32 I = Visit.Herd.Num() - 1; I >= 0; --I)
	{
		const AQRWildlifeBase* Animal = Visit.Herd[I].Key.Get();
		if (Animal && !Animal->IsDead()) continue;
		Visit.Killed.Add(Visit.Herd[I].Value);
		Visit.Herd.RemoveAt(I);
		Visit.bKill = true;
	}

	int32 Busy = 0;
	for (FGuest& G : Visit.Guests)
	{
		AQRWildlifeBase* A = G.Animal.Get();
		const bool bRuns = A && !A->IsDead() && (A->AIState == EQRWildlifeAIState::Fleeing ||
			A->AIState == EQRWildlifeAIState::Fleeing_Injured);
		if (!G.bOut && !G.bFed && (!A || A->IsDead() || bRuns))
		{
			G.bOut = true;
			++Visit.Beaten;
			if (AQRWildlifeAIController* Brain = QRHunters::BrainOf(A))
				Brain->SendTo(A->GetActorLocation() + (A->GetActorLocation() - Middle).GetSafeNormal2D() * 20000.0, true);
		}
		if (!G.bOut && !G.bFed) ++Busy;
	}
	if (QRPressure::HadEnough(Visit.Size + StillToCome, Visit.Beaten)) EndVisit(TEXT("beaten"));
	else if (Visit.bKill) EndVisit(TEXT("one animal is enough"));
	else if (Visit.Kilos >= QRPressure::PackKg) EndVisit(TEXT("they have had their fill"));
	else if (Busy == 0 && StillToCome == 0) EndVisit(TEXT("nothing left to do"));
	else if (Visit.Seconds >= QRPressure::VisitSeconds) EndVisit(TEXT("time"));
	else if (!Visit.bAnyHour && !GM->IsCurrentlyNight()) EndVisit(TEXT("dawn"));
}

void UQRPredatorDirector::EndVisit(const TCHAR* Why)
{
	const FVisit Done = MoveTemp(Visit);
	Visit = FVisit();
	for (const FGuest& G : Done.Guests)
	{
		AQRWildlifeBase* A = G.Animal.Get();
		if (!A || A->IsDead()) continue;
		// Straight away from the camp, each from where it stands.
		if (AQRWildlifeAIController* Brain = QRHunters::BrainOf(A))
			Brain->SendTo(A->GetActorLocation() + (A->GetActorLocation() - Middle).GetSafeNormal2D() * 20000.0, true);
	}
	if (AQRFaunaStreamer* Herds = AQRFaunaStreamer::Find(GetWorld())) Herds->SendOff(Done.Pack.Key);

	const bool bFed = Done.Fed > 0 || Done.bKill;
	const FString Name = QRHunters::Who(*Done.Kind, Done.Size);
	FString Line;
	if (Done.Killed.Num() > 0) Line = FString::Printf(TEXT("%s killed %s."), *Name, *FString::Join(Done.Killed, TEXT(" and ")));
	if (Done.Taken.Num() > 0)
		Line += (Line.IsEmpty() ? Name + TEXT(" got away with ") : FString(TEXT(" They took "))) + Listed(Done.Taken) + TEXT(".");
	if (Line.IsEmpty() && Done.Bites > 0) Line = Name + TEXT(" fed on a body and left.");
	if (Line.IsEmpty())
	{
		Line = Name + (QRPressure::HadEnough(Done.Size, Done.Beaten)
			? (Done.Size == 1 ? TEXT(" has been driven off.") : TEXT(" have been driven off."))
			: (Done.Size == 1 ? TEXT(" found nothing it could get at.") : TEXT(" found nothing they could get at.")));
	}
	const FString Cause = bFed ? Because() : FString();
	if (!Cause.IsEmpty()) Line += FString::Printf(TEXT(" It was %s that drew them."), *Cause);
	if (!Tell(Line, bFed, QRHunters::ToldCm)) News = Line;
	UE_LOG(LogTemp, Log, TEXT("[QRHunters] the visit is over (%s) after %.0f s: %d came, %d beaten, %d fed. %s"),
		Why, Done.Seconds, Done.Size, Done.Beaten, Done.Fed, *Line);
	Settle(bFed);
}

void UQRPredatorDirector::Settle(bool bFed)
{
	const AQRGameMode* GM = GetWorld()->GetAuthGameMode<AQRGameMode>();
	Pressure = QRPressure::After(Pressure, bFed);
	QuietUntil = (GM ? GM->GetTotalGameHours() : 0.0) + QRPressure::RestHours(bFed);
}

// ── What they are after ────────────────────────────────────────

int32 UQRPredatorDirector::Rank(EGoal Kind, QRPressure::Want First)
{
	// Loose, Remains, RawStore, Pantry, Herd.
	static constexpr int32 Order[3][5] = {
		{0, 0, 1, 3, 2},     // meat: what lies about, then the stores
		{1, 1, 2, 3, 0},     // animals first
		{2, 2, 0, 1, 3}};    // straight for the stores
	return Order[int32(First)][int32(Kind)];
}

void UQRPredatorDirector::GatherGoals(TArray<FGoal>& Out) const
{
	Out.Reset();
	UWorld* W = GetWorld();
	const double Reach2 = FMath::Square(double(QRPressure::CampCm));
	auto Add = [&](AActor* A, EGoal Kind)
	{
		if (!A || IsLit(A->GetActorLocation()) || Visit.Barred.Contains(A)) return;
		const double Away2 = FVector::DistSquared2D(A->GetActorLocation(), Middle);
		const bool bMeat = Kind == EGoal::Loose || Kind == EGoal::Remains;
		if (Away2 > (bMeat ? FMath::Square(double(QRPressure::DecoyCm)) : Reach2)) return;
		Out.Add({A, Kind, Away2 > Reach2});
	};
	for (TActorIterator<AQRCarcassSite> It(W); It; ++It) if (It->HasFood()) Add(*It, EGoal::Remains);
	for (TActorIterator<AQRWorldItem> It(W); It; ++It) if (It->Quantity > 0 && QRHunters::IsRawMeat(It->ItemId)) Add(*It, EGoal::Loose);
	for (TActorIterator<AQRWildlifeBase> It(W); It; ++It)
	{
		const UQRMountHusbandryComponent* Care = QRHunters::KeptBy(*It);
		if (Care && !Care->IsRidden()) Add(*It, EGoal::Herd);
	}
	for (AQRDepotActor* Store : UQRColonyActorIndex::Depots(W))
	{
		if (!Store->Storage || KeepsShut(*Store)) continue;
		bool bFood = false, bRaw = false;
		for (const UQRItemInstance* Item : Store->Storage->Items)
		{
			const UQRItemDefinition* Def = Item ? Item->Definition.Get() : nullptr;
			if (!Def || Def->Category != EQRItemCategory::Food || Item->Quantity <= 0) continue;
			bFood = true;
			bRaw |= QRHunters::IsRawMeat(Def->ItemId);
		}
		if (bFood) Add(Store, bRaw ? EGoal::RawStore : EGoal::Pantry);
	}
}

bool UQRPredatorDirector::StillWorth(const AActor& Goal) const
{
	if (!IsValid(&Goal)) return false;
	if (const AQRWildlifeBase* Animal = Cast<AQRWildlifeBase>(&Goal)) return QRHunters::KeptBy(Animal) != nullptr;
	if (const AQRCarcassSite* Site = Cast<AQRCarcassSite>(&Goal)) return Site->HasFood();
	if (const AQRWorldItem* Item = Cast<AQRWorldItem>(&Goal)) return Item->Quantity > 0;
	return true;
}

void UQRPredatorDirector::NextFor(AQRWildlifeBase& Animal)
{
	AQRWildlifeAIController* Brain = QRHunters::BrainOf(&Animal);
	FGuest* Guest = GuestOf(Animal);
	if (!Brain) return;
	if (!Guest || Guest->bFed || Guest->bOut) { Brain->DropErrand(); return; }

	TArray<FGoal> Goals;
	GatherGoals(Goals);
	const FVector Here = Animal.GetActorLocation();
	AActor* Best = nullptr;
	double Least = TNumericLimits<double>::Max();
	for (const FGoal& G : Goals)
	{
		int32 Others = 0;
		for (const FGuest& Other : Visit.Guests)
		{
			const AQRWildlifeBase* A = Other.Animal.Get();
			const AQRWildlifeAIController* Mind = A != &Animal ? QRHunters::BrainOf(A) : nullptr;
			if (Mind && Mind->GetErrandGoal() == G.Actor.Get()) ++Others;
		}
		// A pack hunts an animal together; at a store two are a crowd.
		const bool bCrowded = Others >= (G.Kind == EGoal::Herd ? 2 : 1) * QRPressure::AtOneGoal;
		const double Cost = Rank(G.Kind, Visit.Kind->First) * 6000.0 + FVector::Dist2D(Here, G.Actor->GetActorLocation()) +
			(bCrowded ? 30000.0 : 0.0);
		if (Cost < Least) { Least = Cost; Best = G.Actor.Get(); }
	}
	if (Best) { Brain->SendTo(Best); return; }
	if (Guest->Prowls++ >= QRPressure::Prowls)
	{
		// Nothing here for it. It counts as done, not as beaten.
		Guest->bFed = true;
		Brain->SendTo(Here + (Here - Middle).GetSafeNormal2D() * 20000.0, true);
		return;
	}
	FVector Spot = Middle;
	for (int32 Try = 0; Try < 6; ++Try)
	{
		Spot = Middle + FRotator(0.0, FMath::FRandRange(0.0, 360.0), 0.0).Vector() * FMath::FRandRange(2500.0, 4000.0);
		if (!IsLit(Spot)) break;
	}
	Brain->SendTo(Spot, false);
}

void UQRPredatorDirector::Dazzled(AQRWildlifeBase& Animal, const AActor* Goal)
{
	if (Goal && Visit.bOn) Visit.Barred.AddUnique(const_cast<AActor*>(Goal));
	AQRWildlifeAIController* Brain = QRHunters::BrainOf(&Animal);
	const FVector Here = Animal.GetActorLocation();
	const FVector4* Lamp = Lights.FindByPredicate([&Here](const FVector4& L)
		{ return FVector::DistSquared2D(FVector(L), Here) < FMath::Square(L.W); });
	if (!Brain || !Lamp) { NextFor(Animal); return; }
	const FVector Foot(*Lamp);
	Brain->SendTo(Foot + (Here - Foot).GetSafeNormal2D() * (Lamp->W + 900.0), false);
}

void UQRPredatorDirector::NoWay(AQRWildlifeBase& Animal, const AActor* Goal)
{
	// A Trench Digger makes its own way.
	AQRWildlife_TrenchDiggers* Digger = Goal ? Cast<AQRWildlife_TrenchDiggers>(&Animal) : nullptr;
	if (Digger && Digger->DigTowards(*const_cast<AActor*>(Goal))) return;
	// A fence stops it only so long: the second time it throws itself against
	// the gate, the gate gives. A stable has walls.
	const AQRWildlifeBase* Prey = Cast<AQRWildlifeBase>(Goal);
	const UQRMountHusbandryComponent* Care = QRHunters::KeptBy(Prey);
	AQRPenPiece* Pen = Care ? Care->GetPen() : nullptr;
	if (Pen && Visit.bOn && Pen->IsShut() && Pen->GetKind() != QRPen::EPiece::Stable
		&& Pen->AwayFrom(Animal.GetActorLocation()) < 700.0)
	{
		const bool bAgain = Visit.Rammed.Contains(Pen);
		if (bAgain)
		{
			Visit.Rammed.Remove(Pen);
			Pen->BreakGate();
		}
		else Visit.Rammed.Add(Pen);
		QRUISound::PlayCue(this, Pen->WorkAt(Animal.GetActorLocation()), TEXT("Wood_Chop_1-4"), 1.0f, 0.7f);
		Tell(FString(bAgain ? TEXT("Hunters broke the gate of ") : TEXT("Something throws itself against the gate of "))
			+ Pen->Called() + TEXT("."), true, QRHunters::ToldCm);
		NextFor(Animal);
		return;
	}
	if (Goal && Visit.bOn) Visit.Barred.AddUnique(const_cast<AActor*>(Goal));
	NextFor(Animal);
}

int32 UQRPredatorDirector::Rob(AQRDepotActor& Store, float& Kg, TMap<FName, int32>& Out) const
{
	if (!Store.Storage) return 0;
	int32 Gone = 0;
	for (const bool bRawPass : {true, false})
	{
		// Names first: taking something changes the list.
		TArray<TPair<FName, float>> There;
		for (const UQRItemInstance* Item : Store.Storage->Items)
		{
			const UQRItemDefinition* Def = Item ? Item->Definition.Get() : nullptr;
			if (!Def || Def->Category != EQRItemCategory::Food || Item->Quantity <= 0) continue;
			if (QRHunters::IsRawMeat(Def->ItemId) != bRawPass) continue;
			if (!There.ContainsByPredicate([Def](const TPair<FName, float>& P) { return P.Key == Def->ItemId; }))
				There.Add(TPair<FName, float>(Def->ItemId, FMath::Max(Def->MassKg, 0.1f)));
		}
		for (const TPair<FName, float>& Thing : There)
		{
			if (Kg <= 0.0f) return Gone;
			const int32 Wants = FMath::Max(1, FMath::FloorToInt(Kg / Thing.Value));
			const int32 Takes = FMath::Min(Wants, Store.Storage->CountItem(Thing.Key));
			if (Takes <= 0 || !Store.Storage->TryRemoveItem(Thing.Key, Takes)) continue;
			Out.FindOrAdd(Thing.Key) += Takes;
			Gone += Takes;
			Kg -= float(Takes) * Thing.Value;
		}
		if (Gone > 0) break;   // raw meat was there: it does not look at the rest
	}
	return Gone;
}

void UQRPredatorDirector::Reached(AQRWildlifeBase& Animal, AActor& Goal)
{
	FGuest* Guest = GuestOf(Animal);
	AQRWildlifeAIController* Brain = QRHunters::BrainOf(&Animal);
	if (!Guest || !Brain) { if (Brain) Brain->DropErrand(); return; }

	bool bGot = false;
	const float Meal = QRPressure::MealKg(Animal.MassKg);
	if (AQRWildlifeBase* Prey = Cast<AQRWildlifeBase>(&Goal))
	{
		bGot = Prey->IsDead();
	}
	else if (AQRCarcassSite* Site = Cast<AQRCarcassSite>(&Goal))
	{
		bGot = Site->Feed();
		if (!bGot && Site->HasFood()) return;   // another has its head in it: a moment
		if (bGot) ++Visit.Bites;
	}
	else if (AQRWorldItem* Item = Cast<AQRWorldItem>(&Goal))
	{
		const UQRItemDefinition* Def = FQRSaveSnapshot::ResolveItemDefinition(Item->ItemId);
		const float Each = Def ? FMath::Max(Def->MassKg, 0.1f) : 1.0f;
		const int32 Takes = FMath::Clamp(FMath::FloorToInt(Meal / Each), 1, FMath::Max(Item->Quantity, 1));
		if (Item->Quantity > 0)
		{
			bGot = true;
			Visit.Kilos += float(Takes) * Each;
			Visit.Taken.FindOrAdd(Item->ItemId) += Takes;
			Item->Quantity -= Takes;
			if (Item->Quantity <= 0) Item->Destroy();
			else Item->ForceNetUpdate();
		}
	}
	else if (AQRDepotActor* Store = Cast<AQRDepotActor>(&Goal))
	{
		float Left = Meal;
		bGot = Rob(*Store, Left, Visit.Taken) > 0;
		Visit.Kilos += Meal - Left;
	}

	if (!bGot) { NoWay(Animal, &Goal); return; }
	Guest->bFed = true;
	++Visit.Fed;
	const FVector Here = Animal.GetActorLocation();
	Brain->SendTo(Here + (Here - Middle).GetSafeNormal2D() * 20000.0, true);
}

// ── A visit nobody is there for ────────────────────────────────

void UQRPredatorDirector::Unseen(const AQRFaunaStreamer::FPack& Pack, const QRPressure::Visitor& Kind, bool bAsleep)
{
	UWorld* W = GetWorld();
	const double Reach2 = FMath::Square(double(QRPressure::CampCm));
	int32 Guards = 0;
	for (const AQRNPCColonist* C : UQRColonyActorIndex::Colonists(W))
	{
		if (C->ColonistRole == EQRNPCRole::Guard && !QRHunters::IsDown(C) &&
			FVector::DistSquared2D(C->GetActorLocation(), Middle) <= Reach2) ++Guards;
	}
	bool bDog = false;
	for (TActorIterator<AQRWildlife_ColonyDog> It(W); It; ++It)
		if (!It->IsDead() && !It->IsDown() && FVector::DistSquared2D(It->GetActorLocation(), Middle) <= Reach2) { bDog = true; break; }

	Visit = FVisit();   // for its lists only
	Visit.Kind = &Kind;
	TArray<FGoal> Goals;
	GatherGoals(Goals);
	// What lies outside comes first: nobody guards it.
	Goals.Sort([&Kind](const FGoal& A, const FGoal& B)
	{
		if (A.bOutside != B.bOutside) return A.bOutside;
		return Rank(A.Kind, Kind.First) < Rank(B.Kind, Kind.First);
	});

	const FString Name = QRHunters::Who(Kind, Pack.Heads);
	const FString When = bAsleep ? TEXT("While you slept: ") : TEXT("While nobody was here: ");
	FString What;
	const float Meal = QRPressure::MealKg(GetDefault<AQRWildlifeBase>(Pack.Cls)->MassKg);
	const float Through = QRPressure::GetsThrough(Guards, Lamps, bDog);
	for (const FGoal& G : Goals)
	{
		AActor* Goal = G.Actor.Get();
		if (!Goal) continue;
		// Under a roof there are walls and a door as well, more often than not.
		if (!G.bOutside && FMath::FRand() >= Through * (QRSky::Cover(W, Goal->GetActorLocation(), Goal) >= 1.0f ? 0.5f : 1.0f)) continue;
		if (AQRWildlifeBase* Animal = Cast<AQRWildlifeBase>(Goal))
		{
			Animal->CurrentHealth = FMath::Min(Animal->CurrentHealth, Animal->MaxHealth * QRPressure::MauledTo);
			What = Name + TEXT(" mauled ") + QRHunters::NameOf(*Animal) + TEXT(". It lives, but it needs time.");
		}
		else if (AQRCarcassSite* Site = Cast<AQRCarcassSite>(Goal))
		{
			for (int32 I = 0; I < Pack.Heads; ++I) Site->Feed();
			What = Name + TEXT(" fed on the remains.");
		}
		else if (AQRWorldItem* Item = Cast<AQRWorldItem>(Goal))
		{
			Visit.Taken.Add(Item->ItemId, Item->Quantity);
			Item->Destroy();
		}
		else if (AQRDepotActor* Store = Cast<AQRDepotActor>(Goal))
		{
			float Kg = FMath::Min(Meal * float(Pack.Heads), QRPressure::PackKg);
			Rob(*Store, Kg, Visit.Taken);
		}
		if (Visit.Taken.Num() > 0) What = Name + TEXT(" got at the food: ") + Listed(Visit.Taken) + TEXT(" gone.");
		if (!What.IsEmpty()) break;
	}
	Visit = FVisit();
	const bool bFed = !What.IsEmpty();
	if (!bFed)
	{
		What = Name + TEXT(" went round the camp and left again.");
		if (Guards > 0 && FMath::FRand() < 0.4f)
		{
			What = Name + TEXT(" came close, and the watch shot one.");
			if (AQRFaunaStreamer* Herds = AQRFaunaStreamer::Find(W)) Herds->NoteLost(Pack, 1);
		}
	}
	const FString Line = When + What;
	if (!bAsleep || !Tell(Line, bFed, QRHunters::ToldCm)) News = Line;
	UE_LOG(LogTemp, Log, TEXT("[QRHunters] unseen (pressure %.0f, %d guards, %d lamps): %s"), Pressure, Guards, Lamps, *Line);
	Settle(bFed);
}

// ── Telling people ─────────────────────────────────────────────

FString UQRPredatorDirector::Listed(const TMap<FName, int32>& Things)
{
	TArray<FString> Parts;
	for (const TPair<FName, int32>& Thing : Things)
		Parts.Add(FString::Printf(TEXT("%d %s"), Thing.Value, *FQRItemCatalog::DisplayNameOf(Thing.Key).ToString()));
	return FString::Join(Parts, TEXT(", "));
}

bool UQRPredatorDirector::AnybodyNear(double WithinCm) const
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APawn* Body = It->Get() ? It->Get()->GetPawn() : nullptr;
		if (Body && !QRHunters::IsDown(Body) &&
			FVector::DistSquared2D(Body->GetActorLocation(), Middle) <= WithinCm * WithinCm) return true;
	}
	return false;
}

bool UQRPredatorDirector::Tell(const FString& Line, bool bBad, double WithinCm) const
{
	bool bTold = false;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		AQRCharacter* Person = It->Get() ? Cast<AQRCharacter>(It->Get()->GetPawn()) : nullptr;
		if (!Person || QRHunters::IsDown(Person) ||
			FVector::DistSquared2D(Person->GetActorLocation(), Middle) > WithinCm * WithinCm) continue;
		Person->NotifyHUD(FText::FromString(Line), bBad ? EQRNote::Refused : EQRNote::Plain);
		bTold = true;
	}
	return bTold;
}

FString UQRPredatorDirector::Force(float NewPressure, bool bNow)
{
	if (NewPressure >= 0.0f) Pressure = FMath::Clamp(NewPressure, 0.0f, 100.0f);
	Look();
	FString Out = FString::Printf(TEXT("pressure %.0f (settles at %.0f), %s. Noise %.2f light %.2f carrion %.0f raw %.0f kg food %.0f herd %.1f. %s"),
		Pressure, QRPressure::Settles(Seen), *Describe(), Seen.Noise, Seen.Light, Seen.Carrion, Seen.RawKg, Seen.Food, Seen.Herd,
		bCamp ? TEXT("") : TEXT("There is no camp yet."));
	if (bNow)
	{
		const AQRGameMode* GM = GetWorld()->GetAuthGameMode<AQRGameMode>();
		const bool bCame = GM && Consider(GM->GetTotalGameHours(), false, true);
		Visit.bAnyHour = Visit.bOn;
		Out += !bCame ? TEXT(" No pack could come (no camp, no hidden ground, or one is here already).")
			: Visit.bOn ? TEXT(" A pack is on its way.") : TEXT(" Nobody is near the camp: it was settled by the numbers.");
	}
	return Out;
}
