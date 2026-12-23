#include "QRPenDirector.h"
#include "QRMissionQuests.h"
#include "QRPenPiece.h"
#include "QRCharacter.h"
#include "QRColonyActorIndex.h"
#include "QRGameMode.h"
#include "QRGameState.h"
#include "QRLeaderComponent.h"
#include "QRMountHusbandryComponent.h"
#include "QRNPCBrainComponent.h"
#include "QRNPCColonist.h"
#include "QRPredatorDirector.h"
#include "QRSky.h"
#include "QRWaterSource.h"
#include "QRWildlifeAIController.h"
#include "QRWildlifeBase.h"
#include "Wildlife/QRWildlife_ColonyDog.h"
#include "QRWorkRules.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "UObject/UObjectIterator.h"

namespace QRYard
{
	constexpr double SliceHours   = 1.0;
	constexpr double AtLeastHours = 0.02;      // a second of play
	constexpr double HunterCm     = 6000.0;    // book: 60 m
	constexpr double FarmerCm     = 6000.0;
	constexpr double HandlerCm    = 1200.0;
	constexpr double ProtocolCm   = 10000.0;
	constexpr double WordHours    = 6.0;
	constexpr double CallHours    = 8.0;       // once each feeding time
	constexpr int32  LeaveLooks   = 20;        // seconds an open gate takes to be noticed

	static AQRGameMode* Mode(const UObject* WorldContext)
	{
		UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
		return World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	}

	static AQRWildlifeBase* BodyOf(const UQRMountHusbandryComponent* Care)
	{
		return Care ? Cast<AQRWildlifeBase>(Care->GetOwner()) : nullptr;
	}

	static int32 PlacesFor(const UQRMountHusbandryComponent& Care)
	{
		const AQRWildlifeBase* Animal = BodyOf(&Care);
		return QRPen::PlacesOf(Care.Beast(), Animal && Animal->bJuvenile);
	}
}

UQRPenDirector* UQRPenDirector::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UQRPenDirector>() : nullptr;
}

bool UQRPenDirector::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UQRPenDirector::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.GetNetMode() == NM_Client) return;
	InWorld.GetTimerManager().SetTimer(Beat, this, &UQRPenDirector::Look, 1.0f, true);
}

// ── The pieces ─────────────────────────────────────────────────

void UQRPenDirector::Enter(AQRPenPiece* Piece)
{
	if (Piece) Known.AddUnique(Piece);
}

void UQRPenDirector::Leave(AQRPenPiece* Piece)
{
	Known.RemoveAll([Piece](const TWeakObjectPtr<AQRPenPiece>& One) { return !One.IsValid() || One.Get() == Piece; });
	Around.Remove(Piece);
	Wells.Remove(Piece);
	NextWord.Remove(Piece);
	NextCall.Remove(Piece);
	const UWorld* World = GetWorld();
	if (!Piece || !Piece->IsPen() || !World || World->bIsTearingDown) return;
	// Its fence is gone: the tame ones stay about, the others are free.
	for (TActorIterator<AQRWildlifeBase> It(World); It; ++It)
	{
		UQRMountHusbandryComponent* Care = It->FindComponentByClass<UQRMountHusbandryComponent>();
		if (!Care || Care->GetPen() != Piece) continue;
		const FVector Here = It->GetActorLocation();
		Care->SetPen(nullptr);
		AQRWildlifeAIController* Will = Cast<AQRWildlifeAIController>(It->GetController());
		if (!Will) continue;
		if (Care->bIsTamed) Will->StayNear(Here);
		else Will->RoamFree(Here);
	}
}

TArray<AQRPenPiece*> UQRPenDirector::Pieces() const
{
	TArray<AQRPenPiece*> Out;
	for (const TWeakObjectPtr<AQRPenPiece>& One : Known)
		if (AQRPenPiece* Piece = One.Get()) Out.Add(Piece);
	return Out;
}

TArray<AQRPenPiece*> UQRPenDirector::Pens() const
{
	return Pieces().FilterByPredicate([](const AQRPenPiece* Piece) { return Piece->IsPen(); });
}

TArray<AQRPenPiece*> UQRPenDirector::Serving(const AQRPenPiece& Pen, QRPen::EPiece What) const
{
	const double Reach = What == QRPen::EPiece::Pit ? QRPen::PitCm
		: What == QRPen::EPiece::Chute ? 1500.0 : QRPen::ServeCm;
	return Pieces().FilterByPredicate([&](const AQRPenPiece* Piece)
		{ return Piece->GetKind() == What && Pen.AwayFrom(Piece->GetActorLocation()) <= Reach; });
}

AQRPenPiece* UQRPenDirector::PenAt(const FVector& At) const
{
	for (const TWeakObjectPtr<AQRPenPiece>& One : Known)
	{
		AQRPenPiece* Piece = One.Get();
		if (Piece && Piece->IsPen() && Piece->Contains(At)) return Piece;
	}
	return nullptr;
}

TArray<UQRMountHusbandryComponent*> UQRPenDirector::HeadsIn(const AQRPenPiece& Pen) const
{
	TArray<UQRMountHusbandryComponent*> Out;
	for (TActorIterator<AQRWildlifeBase> It(GetWorld()); It; ++It)
	{
		UQRMountHusbandryComponent* Care = It->IsDead() ? nullptr : It->FindComponentByClass<UQRMountHusbandryComponent>();
		if (Care && Care->GetPen() == &Pen) Out.Add(Care);
	}
	return Out;
}

double UQRPenDirector::CleanShare() const
{
	double Served = 0.0, All = 0.0;
	bool bPit = false;
	for (const AQRPenPiece* Piece : Pieces())
	{
		if (Piece->GetKind() == QRPen::EPiece::Pit) bPit = true;
		if (!Piece->IsPen()) continue;
		All += Piece->GetHeads();
		if (Serving(*Piece, QRPen::EPiece::Pit).Num() > 0) Served += Piece->GetHeads();
	}
	return QRPen::Clean(Served, All, bPit);
}

// ── The settlement screen ──────────────────────────────────────

void UQRPenDirector::Publish(TArray<FQRPenNote>& Yards, TArray<FQRAnimalNote>& Animals)
{
	if (--NotesIn > 0) return;
	NotesIn = 5;

	const auto Per = [](double Share) { return uint8(FMath::Clamp(FMath::RoundToInt32(Share * 20.0) * 5, 0, 100)); };
	const auto Upto = [](double Much) { return uint8(FMath::Clamp(FMath::FloorToInt32(Much), 0, 250)); };
	constexpr int32 Most = 40;   // a screen, not a register

	TArray<FQRPenNote> Now;
	TArray<const AQRPenPiece*> Numbered;
	for (const AQRPenPiece* Pen : Pens())
	{
		FQRPenNote& Note = Now.AddDefaulted_GetRef();
		Numbered.Add(Pen);
		Note.Name = Pen->PrettyName().ToString();
		Note.Gate = uint8(Pen->IsBroken() ? QRPen::EWorry::Broken : Pen->IsShut() ? QRPen::EWorry::None : QRPen::EWorry::Open);
		Note.Places = uint8(QRPen::Places(Pen->GetKind()));
		int32 Taken = 0;
		for (const UQRMountHusbandryComponent* Care : HeadsIn(*Pen)) Taken += QRYard::PlacesFor(*Care);
		Note.Taken = uint8(FMath::Min(Taken, 250));
		double Meals = 0.0, Litres = 0.0;
		for (const AQRPenPiece* Trough : Serving(*Pen, QRPen::EPiece::Trough)) Meals += Trough->MealsLeft();
		for (const AQRPenPiece* Waterer : Serving(*Pen, QRPen::EPiece::Waterer)) Litres += Waterer->GetLitres();
		Note.Meals = Upto(Meals);
		Note.Litres = Upto(FMath::FloorToDouble(Litres / 5.0) * 5.0);
		Note.Dirt = Per(Pen->Filth);
		Note.Sickening = Per(Pen->Sickening);
	}

	TArray<FQRAnimalNote> Herd;
	for (TObjectIterator<UQRMountHusbandryComponent> It; It; ++It)
	{
		const UQRMountHusbandryComponent* Care = *It;
		const AQRWildlifeBase* Animal = QRYard::BodyOf(Care);
		if (!Animal || Animal->IsTemplate() || Animal->GetWorld() != GetWorld() || Animal->IsActorBeingDestroyed()) continue;
		if (Animal->CurrentHealth <= 0.0f || (!Care->bIsTamed && !Care->bPenned && !Care->bHobbled)) continue;
		FQRAnimalNote& Note = Herd.AddDefaulted_GetRef();
		Note.Name = Care->MountName;
		Note.Kind = Animal->SpeciesDisplayName.ToString();
		Note.Pen = uint8(FMath::Min(Numbered.IndexOfByKey(Care->GetPen()) + 1, 250));
		Note.Worry = uint8(Care->GetWorry());
		Note.Hunger = Per(Care->GetHunger());
		Note.Thirst = Per(Care->GetThirst());
		Note.Upset = Per(Care->CurrentStressPool / 100.0);
		Note.Trust = Care->bIsTamed ? 100 : uint8(FMath::Min<int32>(95, Per(Care->DaysTamed / FMath::Max(0.1f, Care->BaseTameDays))));
		Note.Training = Care->TrainLevel;
		for (const FName Worn : Care->Gear)
			if (const int32 Row = QRPen::GearOf(TCHAR_TO_ANSI(*Worn.ToString())); Row >= 0) Note.Gear |= uint8(1 << Row);
		Note.bYoung = Animal->bJuvenile;
	}
	// By pen, those that go free last; then by name, so the list stands still.
	Herd.Sort([](const FQRAnimalNote& A, const FQRAnimalNote& B)
	{
		const int32 PenA = A.Pen ? A.Pen : 999, PenB = B.Pen ? B.Pen : 999;
		return PenA != PenB ? PenA < PenB : A.Name != B.Name ? A.Name < B.Name : A.Kind < B.Kind;
	});
	if (Herd.Num() > Most) Herd.SetNum(Most);
	FQRAnimalNote Dog;
	if (AQRWildlife_ColonyDog::Describe(this, Dog.Name, Dog.Kind, Dog.Said)) Herd.Add(MoveTemp(Dog));
	Yards = MoveTemp(Now);
	Animals = MoveTemp(Herd);
}

// ── News ───────────────────────────────────────────────────────

void UQRPenDirector::Tell(const FString& Line) const
{
	if (const AQRGameMode* GM = QRYard::Mode(this)) GM->BroadcastColonyAlert(FText::FromString(Line));
}

void UQRPenDirector::TellNear(const AQRPenPiece& Pen, double WithinCm, const FString& Line) const
{
	const UWorld* World = GetWorld();
	if (!World) return;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		AQRCharacter* Person = It->IsValid() ? Cast<AQRCharacter>((*It)->GetPawn()) : nullptr;
		if (Person && Pen.AwayFrom(Person->GetActorLocation()) <= WithinCm)
			Person->NotifyHUD(FText::FromString(Line), EQRNote::Plain);
	}
}

// ── Once a second ──────────────────────────────────────────────

void UQRPenDirector::Look()
{
	const AQRGameMode* GM = QRYard::Mode(this);
	if (!GM || GM->IsWorldBuildActive()) return;
	const TArray<AQRPenPiece*> Yards = Pens();
	// Without a pen there is only somebody whose pen is gone to look after.
	if (Yards.IsEmpty() && ++Idle % 30 != 0) return;
	SeeWhoIsWhere(Yards);

	TArray<FVector> Hunters;
	for (TActorIterator<AQRWildlifeBase> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead() && !It->IsDormant() && It->BehaviorRole == EQRWildlifeBehaviorRole::Predator)
			Hunters.Add(It->GetActorLocation());
	}
	Around.Reset();
	for (const AQRPenPiece* Pen : Yards) Around.Add(Pen, AroundOf(*Pen, Hunters));
	CallToTrough(Yards);
}

void UQRPenDirector::SeeWhoIsWhere(const TArray<AQRPenPiece*>& Yards)
{
	TMap<TWeakObjectPtr<UQRMountHusbandryComponent>, int32> Still;
	for (TActorIterator<AQRWildlifeBase> It(GetWorld()); It; ++It)
	{
		AQRWildlifeBase* Animal = *It;
		UQRMountHusbandryComponent* Care = Animal->IsDead() ? nullptr : Animal->FindComponentByClass<UQRMountHusbandryComponent>();
		if (!Care || Care->Beast() < 0 || Care->IsRidden() || Care->OnLead()) continue;
		AQRWildlifeAIController* Will = Cast<AQRWildlifeAIController>(Animal->GetController());
		AQRPenPiece* const Was = Care->GetPen();
		AQRPenPiece* In = nullptr;
		for (AQRPenPiece* Pen : Yards)
			if (Pen->Contains(Animal->GetActorLocation())) { In = Pen; break; }

		if (Was)
		{
			if (In == Was)
			{
				if (Care->bIsTamed || Was->IsShut()) continue;
				// Nobody shut the gate, and a wild one doesn't miss that.
				const int32 Looks = Loose.FindRef(Care) + 1;
				if (Looks < QRYard::LeaveLooks) { Still.Add(Care, Looks); continue; }
				Care->SetPen(nullptr);
				if (Will) Will->RoamFree(Was->GateAt() + (Was->GateAt() - Was->MiddleAt()).GetSafeNormal2D() * 1500.0);
				continue;
			}
			// Out, whatever way it took. A tame one stays about.
			Care->SetPen(nullptr);
			if (Care->bIsTamed && Will && !Care->bPanicking) Will->StayNear(Animal->GetActorLocation());
			if (!In) continue;
		}
		if (!In)
		{
			// Saved in a pen that isn't there any more.
			if (!Care->bPenned) continue;
			const int32 Looks = Loose.FindRef(Care) + 1;
			if (Looks < QRYard::LeaveLooks) Still.Add(Care, Looks);
			else Care->SetPen(nullptr);
			continue;
		}
		if (Care->bPanicking) continue;
		if (Care->bIsTamed || Care->bPenned)
		{
			Care->SetPen(In);
			continue;
		}
		if (!In->IsShut()) continue;
		Care->SetPen(In, /*bCaught*/ true, Serving(*In, QRPen::EPiece::Chute).Num() > 0);
		Tell(FString::Printf(TEXT("%s is caught in %s. It needs fodder, water and a few quiet days."),
			*Care->Called(true), *In->Called()));
	}
	Loose = MoveTemp(Still);
}

UQRPenDirector::FAround UQRPenDirector::AroundOf(const AQRPenPiece& Pen, const TArray<FVector>& Hunters) const
{
	FAround Out;
	const FVector Middle = Pen.MiddleAt();
	for (const AQRNPCColonist* Person : UQRColonyActorIndex::Colonists(this))
	{
		if (!Person || Person->ColonistRole != EQRNPCRole::Farmer || Person->bAway) continue;
		const UQRNPCBrainComponent* Mind = Person->FindComponentByClass<UQRNPCBrainComponent>();
		const FVector At = Person->GetActorLocation();
		if (Pen.AwayFrom(At) > QRYard::FarmerCm && (!Mind || Pen.AwayFrom(Mind->AssignedWorkPost) > QRYard::FarmerCm)) continue;
		Out.bFarmer = true;
		Out.Farming = FMath::Max(Out.Farming, double(QRWork::Level(Person->TradeXP())));
		if (Pen.AwayFrom(At) <= QRYard::HandlerCm) Out.bHandler = true;
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APawn* Person = It->IsValid() ? (*It)->GetPawn() : nullptr;
		if (Person && Pen.AwayFrom(Person->GetActorLocation()) <= QRYard::HandlerCm) Out.bHandler = true;
	}
	Out.bHunters = Hunters.ContainsByPredicate([&](const FVector& At) { return Pen.AwayFrom(At) <= QRYard::HunterCm; });
	const UQRPredatorDirector* Hunts = UQRPredatorDirector::Get(this);
	Out.bLamp = Hunts && Hunts->UnderLamp(Middle);
	Out.bPit = Serving(Pen, QRPen::EPiece::Pit).Num() > 0;
	for (const AQRPenPiece* Other : Pens())
		if (Other->GetKind() == QRPen::EPiece::Quarantine && Pen.AwayFrom(Other->GetActorLocation()) <= QRYard::ProtocolCm) Out.Protocol = 2.0;
	return Out;
}

// Fodder behind an open gate: at first and last light a wild one comes for it.
void UQRPenDirector::CallToTrough(const TArray<AQRPenPiece*>& Yards)
{
	const AQRGameMode* GM = QRYard::Mode(this);
	const AQRGameState* GS = GM ? GM->GetGameState<AQRGameState>() : nullptr;
	if (!GS || !QRPen::FeedingHour(GS->GetDayProgress())) return;
	const double Hour = GM->GetTotalGameHours();
	for (AQRPenPiece* Pen : Yards)
	{
		if (Pen->IsShut() || Pen->IsBroken() || Hour < NextCall.FindRef(Pen)) continue;
		if (!Serving(*Pen, QRPen::EPiece::Trough).ContainsByPredicate([](const AQRPenPiece* Trough) { return Trough->MealsLeft() >= 1.0; })) continue;
		int32 Taken = 0;
		for (const UQRMountHusbandryComponent* Care : HeadsIn(*Pen)) Taken += QRYard::PlacesFor(*Care);

		UQRMountHusbandryComponent* Best = nullptr;
		double BestAway = FMath::Square(QRPen::LureCm);
		for (TActorIterator<AQRWildlifeBase> It(GetWorld()); It; ++It)
		{
			if (It->IsDead() || It->IsDormant() || It->AIState == EQRWildlifeAIState::Fleeing) continue;
			UQRMountHusbandryComponent* Care = It->FindComponentByClass<UQRMountHusbandryComponent>();
			if (!Care || Care->Beast() < 0 || Care->IsKept() || Care->IsLured() || Care->bPanicking) continue;
			if (Taken + QRYard::PlacesFor(*Care) > QRPen::Places(Pen->GetKind())) continue;
			const double Away = FVector::DistSquared(It->GetActorLocation(), Pen->GateAt());
			if (Away >= BestAway) continue;
			Best = Care;
			BestAway = Away;
		}
		if (!Best) continue;
		NextCall.Add(Pen, Hour + QRYard::CallHours);
		Best->Lure(*Pen);
	}
}

// ── The clock ──────────────────────────────────────────────────

void UQRPenDirector::PassHours(double Hours)
{
	const AQRGameMode* GM = QRYard::Mode(this);
	if (!GM || GM->IsWorldBuildActive() || Hours <= 0.0) return;
	if (Known.IsEmpty())
	{
		Owed = 0.0;
		return;
	}
	Owed += Hours;
	if (Owed < QRYard::AtLeastHours) return;
	const double Now = GM->GetTotalGameHours();
	while (Owed > 1e-6)
	{
		const double Slice = FMath::Min(Owed, QRYard::SliceHours);
		Owed -= Slice;
		const double Progress = FMath::Frac(FMath::Max(0.0, Now - Owed) / 24.0);
		FillWaterers(Slice);
		for (AQRPenPiece* Pen : Pens()) LivePen(*Pen, Slice, Progress);
	}
	Owed = 0.0;
}

void UQRPenDirector::FillWaterers(double Hours)
{
	const UWorld* World = GetWorld();
	for (AQRPenPiece* Piece : Pieces())
	{
		if (Piece->GetKind() != QRPen::EPiece::Waterer) continue;
		FWell& Well = Wells.FindOrAdd(Piece);
		if (World->GetTimeSeconds() - Well.LookedAt > 30.0)
		{
			const FVector Here = Piece->GetActorLocation();
			Well.LookedAt = World->GetTimeSeconds();
			Well.bSky = QRSky::Cover(World, Here + FVector(0.0, 0.0, 120.0), Piece) < 1.0f;
			Well.bPool = false;
			for (TActorIterator<AQRWaterSource> It(World); It && !Well.bPool; ++It)
			{
				if (It->bBrine) continue;
				// A creek is one long piece: from its nearest edge, not its middle.
				Well.bPool = It->GetComponentsBoundingBox(true).ComputeSquaredDistanceToPoint(Here) <= FMath::Square(QRPen::PoolCm);
			}
		}
		if (Well.bSky) Piece->Pour(QRPen::DewPerHour * Hours);
		if (Well.bPool) Piece->Pour(QRPen::PoolPerHour * Hours);
	}
}

void UQRPenDirector::LivePen(AQRPenPiece& Pen, double Hours, double DayProgress)
{
	const FAround Near = Around.FindRef(&Pen);
	const TArray<UQRMountHusbandryComponent*> In = HeadsIn(Pen);
	const double Days = Hours / 24.0;
	int32 PlacesTaken = 0;
	double Meals = 0.0, Litres = 0.0;
	bool bUnseen = false, bSickOne = false, bWild = false;
	for (const UQRMountHusbandryComponent* Care : In)
	{
		PlacesTaken += QRYard::PlacesFor(*Care);
		Meals  += Care->WantsMeals(Hours);
		Litres += Care->WantsLitres(Hours);
		bUnseen  |= Care->IsFreshCatch();
		bSickOne |= Care->bSick;
		bWild    |= !Care->bIsTamed;
	}
	const double Crowding = double(PlacesTaken) / FMath::Max(1, QRPen::Places(Pen.GetKind()));

	// Everybody gets the same share of what the troughs hold.
	double Ate = 0.0, Goodness = 0.0, Drank = 0.0;
	bool bFresh = false;
	for (AQRPenPiece* Trough : Serving(Pen, QRPen::EPiece::Trough))
	{
		if (Meals - Ate <= 1e-6) break;
		double Quality = 1.0;
		const double Got = Trough->Eat(Meals - Ate, Quality);
		Ate += Got;
		Goodness += Got * Quality;
	}
	for (AQRPenPiece* Tank : Serving(Pen, QRPen::EPiece::Waterer))
	{
		if (Litres - Drank <= 1e-6) break;
		const double Got = Tank->Drink(Litres - Drank);
		Drank += Got;
		const FWell* Well = Wells.Find(Tank);
		bFresh |= Got > 0.0 && Well && Well->bPool;
	}

	const AQRGameState* GS = GetWorld()->GetGameState<AQRGameState>();
	FQRPenHours How;
	How.Hours = Hours;
	How.Fed = Meals > 0.0 ? Ate / Meals : 1.0;
	How.FeedQuality = Ate > 0.0 ? Goodness / Ate : 1.0;
	How.Watered = Litres > 0.0 ? Drank / Litres : 1.0;
	How.bFresh = bFresh;
	How.Mood.bHunters = Near.bHunters;
	How.Mood.bDark = DayProgress > 0.5 && !Near.bLamp;
	How.Mood.bRoof = Pen.GetKind() == QRPen::EPiece::Stable;
	How.Mood.bHandler = Near.bHandler;
	How.Mood.Crowding = Crowding;
	How.Hand.Farming = Near.Farming;
	How.Hand.PenQuality = QRPen::Quality(Pen.GetKind());
	How.Hand.Leader = GS && GS->ColonyLeader ? FMath::Clamp(double(GS->ColonyLeader->LeaderBuff), 0.85, 1.15) : 1.0;
	How.Protocol = Near.Protocol;
	How.bFarmer = Near.bFarmer;
	How.bHeld = Pen.IsShut();

	UQRMountHusbandryComponent* Worst = nullptr;
	UQRMountHusbandryComponent* Weakest = nullptr;
	int32 Left = In.Num();
	for (UQRMountHusbandryComponent* Care : In)
	{
		const FString Name = Care->Called(true);
		const uint8 What = Care->LiveInPen(How);
		using ECare = UQRMountHusbandryComponent;
		if (What & ECare::BecameTame) Tell(FString::Printf(TEXT("%s is tame now. You call it %s."), *Name, *Care->Called()));
		if (What & ECare::GrewUp)     Tell(FString::Printf(TEXT("%s is grown."), *Care->Called(true)));
		if (What & ECare::GotWell)    Tell(FString::Printf(TEXT("%s is well again."), *Care->Called(true)));
		if (What & ECare::Cleared)    TellNear(Pen, 30000.0, FString::Printf(TEXT("%s shows no sign of sickness. It can go to the others."), *Care->Called(true)));
		if (What & ECare::BrokeOut)
		{
			// Upset for two hours: the gate gives way. A tame one comes back
			// when it has calmed down.
			Pen.BreakGate();
			Tell(FString::Printf(TEXT("%s broke the gate of %s."), *Care->Called(true), *Pen.Called()));
			AQRWildlifeBase* Animal = QRYard::BodyOf(Care);
			AQRWildlifeAIController* Will = Animal ? Cast<AQRWildlifeAIController>(Animal->GetController()) : nullptr;
			const FVector Out = Pen.GateAt();
			Care->SetPen(nullptr);
			if (Will && !Care->bIsTamed) Will->RoamFree(Out + (Out - Pen.MiddleAt()).GetSafeNormal2D() * 3000.0);
			Care->Panic();
			if (UQRMissionQuests* Side = UQRMissionQuests::Get(this)) Side->NoteBreakout(Animal);
			--Left;
			continue;
		}
		if (!Worst || Care->GetWorry() == QRPen::EWorry::Sick ||
			(Worst->GetWorry() != QRPen::EWorry::Sick && Care->CurrentStressPool + 40.0 * QRPen::Want(Care->GetHunger(), Care->GetThirst())
				> Worst->CurrentStressPool + 40.0 * QRPen::Want(Worst->GetHunger(), Worst->GetThirst()))) Worst = Care;
		if (!Care->bSick && (!Weakest || Care->CurrentStressPool > Weakest->CurrentStressPool)) Weakest = Care;
	}

	// Dirt, and what comes of it.
	Pen.Filth = FMath::Clamp(Pen.Filth + QRPen::FilthPerDay(Crowding, Near.bPit) * Days, 0.0, 1.0);
	QRPen::FHygiene Dirt;
	Dirt.Farming = Near.Farming;
	Dirt.Protocol = Near.Protocol;
	Dirt.Filth = Pen.Filth;
	Dirt.bPit = Near.bPit;
	Dirt.Crowding = Crowding;
	Dirt.bUnseen = bUnseen;
	Dirt.bSickOne = bSickOne;
	if (Weakest)
	{
		Pen.Sickening += QRPen::SickPerDay(Dirt) * Days;
		if (Pen.Sickening >= 1.0)
		{
			Pen.Sickening = 0.0;
			Weakest->FallSick();
			Worst = Weakest;
			Tell(FString::Printf(TEXT("%s has fallen sick. A dose of medicine helps, and a clean pen."), *Weakest->Called(true)));
		}
	}
	HaveYoung(Pen, In, PlacesTaken, Days);

	QRPen::EWorry Said = Pen.IsBroken() ? QRPen::EWorry::Broken : Worst ? Worst->GetWorry() : QRPen::EWorry::None;
	if (Said == QRPen::EWorry::None || Said == QRPen::EWorry::Unseen)
	{
		if (Pen.Filth >= 0.6) Said = QRPen::EWorry::Dirty;
		else if (bWild && !Pen.IsShut()) Said = QRPen::EWorry::Open;
	}
	Pen.Show(Left, PlacesTaken, Said);

	// A word about it now and then, not a drumbeat.
	const bool bBad = Said == QRPen::EWorry::Hungry || Said == QRPen::EWorry::Thirsty || Said == QRPen::EWorry::Upset;
	const AQRGameMode* GM = QRYard::Mode(this);
	if (!bBad || !Worst || !GM || GM->GetTotalGameHours() < NextWord.FindRef(&Pen)) return;
	NextWord.Add(&Pen, GM->GetTotalGameHours() + QRYard::WordHours);
	Tell(FString::Printf(TEXT("%s in %s is %s."), *Worst->Called(true), *Pen.Called(), ANSI_TO_TCHAR(QRPen::Said(Said))));
}

void UQRPenDirector::HaveYoung(AQRPenPiece& Pen, const TArray<UQRMountHusbandryComponent*>& In, int32& PlacesTaken, double Days)
{
	for (int32 Kind = 0; Kind < QRPen::BeastCount; ++Kind)
	{
		UQRMountHusbandryComponent* Parents[2] = {};
		int32 Count = 0;
		for (UQRMountHusbandryComponent* Care : In)
			if (Care->GetPen() == &Pen && Care->Beast() == Kind && Care->Courts() && Count++ < 2) Parents[Count - 1] = Care;
		if (Count < 2 || PlacesTaken + QRPen::PlacesOf(Kind, true) > QRPen::Places(Pen.GetKind())) continue;
		Pen.Courting[Kind] += Days;
		if (Pen.Courting[Kind] < QRPen::Beasts[Kind].BreedDays) continue;
		Pen.Courting[Kind] = 0.0;

		UClass* Cls = UQRMountHusbandryComponent::ClassOf(FName(ANSI_TO_TCHAR(QRPen::Beasts[Kind].Species)));
		if (!Cls) continue;
		FActorSpawnParameters Args;
		Args.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		const AQRWildlifeBase* Mother = QRYard::BodyOf(Parents[0]);
		const FVector At = Mother->GetActorLocation() + (Pen.MiddleAt() - Mother->GetActorLocation()).GetSafeNormal2D() * 150.0;
		AQRWildlifeBase* Young = GetWorld()->SpawnActor<AQRWildlifeBase>(Cls, At, FRotator(0.0, FMath::FRandRange(0.0, 360.0), 0.0), Args);
		UQRMountHusbandryComponent* Care = Young ? Young->FindComponentByClass<UQRMountHusbandryComponent>() : nullptr;
		if (!Care) continue;
		Care->Born(Parents[0]->KeeperName);
		Care->SetPen(&Pen);
		PlacesTaken += QRPen::PlacesOf(Kind, true);
		Tell(FString::Printf(TEXT("%s and %s have a young one in %s. You call it %s."),
			*Parents[0]->Called(true), *Parents[1]->Called(), *Pen.Called(), *Care->Called()));
	}
}

// ── Chores ─────────────────────────────────────────────────────

TArray<FQRPenChore> UQRPenDirector::Chores(const AQRPenPiece& Pen) const
{
	TArray<FQRPenChore> Out;
	auto Add = [&Out](EQRPenChore What, const AActor* On) { Out.Add({What, const_cast<AActor*>(On)}); };
	const TArray<UQRMountHusbandryComponent*> In = HeadsIn(Pen);
	const AQRGameState* GS = GetWorld()->GetGameState<AQRGameState>();
	const float Progress = GS ? GS->GetDayProgress() : 0.0f;
	if (Pen.IsBroken()) Add(EQRPenChore::Mend, &Pen);
	else if (!Pen.IsShut())
	{
		// Behind a catch at once, behind the others towards the evening.
		bool bShut = !In.IsEmpty() && Progress > 0.38f;
		for (const UQRMountHusbandryComponent* Care : In) bShut |= !Care->bIsTamed;
		for (TActorIterator<AQRWildlifeBase> It(GetWorld()); It && !bShut; ++It)
		{
			const UQRMountHusbandryComponent* Care = It->IsDead() ? nullptr : It->FindComponentByClass<UQRMountHusbandryComponent>();
			bShut = Care && Care->IsLured() && Pen.Contains(It->GetActorLocation(), -80.0);
		}
		if (bShut) Add(EQRPenChore::Shut, &Pen);
	}

	double Meals = 0.0, Litres = 0.0;
	for (const UQRMountHusbandryComponent* Care : In)
	{
		if (Care->bSick && !Care->bTreated) Add(EQRPenChore::Treat, Care->GetOwner());
		if (Care->Waiting > 0) Add(EQRPenChore::Collect, Care->GetOwner());
		Meals += Care->WantsMeals(24.0);
		Litres += Care->WantsLitres(24.0);
	}
	const auto Emptiest = [](const TArray<AQRPenPiece*>& From, TFunctionRef<double(const AQRPenPiece&)> Holds, double& OutAll) -> const AQRPenPiece*
	{
		const AQRPenPiece* Least = nullptr;
		OutAll = 0.0;
		for (const AQRPenPiece* One : From)
		{
			OutAll += Holds(*One);
			if (!Least || Holds(*One) < Holds(*Least)) Least = One;
		}
		return Least;
	};
	// A day's worth is always there: people sleep, animals eat.
	double There = 0.0;
	const AQRPenPiece* Trough = Emptiest(Serving(Pen, QRPen::EPiece::Trough), [](const AQRPenPiece& P) { return P.MealsLeft(); }, There);
	if (Trough && There < Meals) Add(EQRPenChore::Feed, Trough);
	const AQRPenPiece* Tank = Emptiest(Serving(Pen, QRPen::EPiece::Waterer), [](const AQRPenPiece& P) { return P.GetLitres(); }, There);
	if (Tank && There < Litres && Tank->GetLitres() < QRPen::WatererLitres - QRPen::CarryLitres) Add(EQRPenChore::Water, Tank);
	if (!In.IsEmpty() && Pen.Filth >= QRPen::MuckAt) Add(EQRPenChore::Muck, &Pen);
	return Out;
}

int32 UQRPenDirector::ChoresWaiting() const
{
	int32 Count = 0;
	for (const AQRPenPiece* Pen : Pens()) Count += Chores(*Pen).Num();
	return Count;
}

FQRPenChore UQRPenDirector::TakeChore(const AQRNPCColonist& Farmer, double WithinCm)
{
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector Here = Farmer.GetActorLocation();
	FQRPenChore Best;
	double BestAway = 0.0;
	for (const AQRPenPiece* Pen : Pens())
	{
		const double Away = Pen->AwayFrom(Here);
		if (Away > WithinCm) continue;
		for (const FQRPenChore& One : Chores(*Pen))
		{
			if (Hands.FindRef(One.On) > Now || Put.FindRef(One.On) > Now) continue;
			if (Best.What != EQRPenChore::None && (One.What > Best.What || (One.What == Best.What && Away >= BestAway))) continue;
			Best = One;
			BestAway = Away;
		}
	}
	if (Best.What != EQRPenChore::None) Hands.Add(Best.On, Now + 90.0);
	return Best;
}

void UQRPenDirector::EndChore(const AActor* On, bool bLater)
{
	Hands.Remove(On);
	if (bLater && On) Put.Add(On, GetWorld()->GetTimeSeconds() + 600.0);
}

FString UQRPenDirector::Named(EQRPenChore What, const AQRPenPiece& Piece, const UQRMountHusbandryComponent* Care) const
{
	const FString Place = Piece.Called(), Who = Care ? Care->Called() : FString(TEXT("the animals"));
	switch (What)
	{
	case EQRPenChore::Shut:    return TEXT("Shutting the gate of ") + Place;
	case EQRPenChore::Mend:    return TEXT("Mending the gate of ") + Place;
	case EQRPenChore::Treat:   return TEXT("Giving ") + Who + TEXT(" its medicine");
	case EQRPenChore::Water:   return TEXT("Carrying water to the animals");
	case EQRPenChore::Feed:    return TEXT("Filling the trough");
	case EQRPenChore::Collect: return (Care && Care->Beast() == QRPen::Herdling ? TEXT("Milking ") : TEXT("Collecting the eggs of ")) + Who;
	case EQRPenChore::Muck:    return TEXT("Mucking out ") + Place;
	default:                   return FString();
	}
}
