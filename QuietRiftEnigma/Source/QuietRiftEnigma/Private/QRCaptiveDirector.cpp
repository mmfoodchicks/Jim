#include "QRCaptiveDirector.h"
#include "QRCampHomeRules.h"
#include "QRCampPerson.h"
#include "QRCampRules.h"
#include "QRCampSimComponent.h"
#include "QRCaptive.h"
#include "QRCaptiveRules.h"
#include "QRCharacter.h"
#include "QRColonyActorIndex.h"
#include "QRColonyStateComponent.h"
#include "QRFactionCamp.h"
#include "QRGameMode.h"
#include "QRLeaderComponent.h"
#include "QRMissionDirector.h"
#include "QRMissionQuestRules.h"
#include "QRNPCAppearance.h"
#include "QRNPCBrainComponent.h"
#include "QRNPCColonist.h"
#include "QRNPCMovement.h"
#include "QRRaidPartyAI.h"
#include "QRSurvivalComponent.h"
#include "QRVanguardColony.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

namespace QRCaptives
{
	constexpr double SeeCm   = 12000.0;    // a prisoner in the camp has a body this near
	constexpr double LeaveCm = 20000.0;
	constexpr double TellCm  = 6000.0;
	constexpr float  GoneSeconds = 60.0f;
	constexpr float  LostSeconds = 45.0f;  // on the way, with nobody of ours near
	constexpr float  LockedSeconds = 900.0f;

	static bool Alive(const AQRNPCActor* Who)
	{
		return Who && !Who->IsActorBeingDestroyed() && !(Who->Survival && Who->Survival->bIsDead);
	}

	static const AQRCharacter* Nearest(const UWorld* World, const FVector& At, double& Cm)
	{
		const AQRCharacter* Best = nullptr;
		Cm = TNumericLimits<double>::Max();
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			const APlayerController* Controller = It->Get();
			const AQRCharacter* Player = Controller ? Cast<AQRCharacter>(Controller->GetPawn()) : nullptr;
			if (!Player || (Player->Survival && Player->Survival->bIsDead)) continue;
			const double Far = FVector::Dist2D(Player->GetActorLocation(), At);
			if (Far < Cm) { Cm = Far; Best = Player; }
		}
		return Best;
	}

	static FString Name(const UWorld* World, const FQRCaptivesSaveData& Record, uint32 Seed)
	{
		TSet<FString> Taken;
		for (const AQRNPCColonist* It : UQRColonyActorIndex::Colonists(World)) Taken.Add(It->DisplayName.ToString());
		for (const FQRCaptiveSaveData& Row : Record.People) Taken.Add(Row.Called);
		const uint32 First = Seed % static_cast<uint32>(QRCamp::NameCount);
		for (int32 I = 0; I < QRCamp::NameCount; ++I)
		{
			const FString Try = ANSI_TO_TCHAR(QRCamp::FirstNames[(static_cast<int32>(First) + I) % QRCamp::NameCount]);
			if (!Taken.Contains(Try)) return Try;
		}
		return ANSI_TO_TCHAR(QRCamp::FirstNames[First]);
	}

	static FString Quote(const char* Words)
	{
		return FString(TEXT("\"")) + ANSI_TO_TCHAR(Words) + TEXT("\"");
	}
}


UQRCaptiveDirector::UQRCaptiveDirector()
{
	PrimaryComponentTick.bCanEverTick = false;
}

UQRCaptiveDirector* UQRCaptiveDirector::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	AQRGameMode* Mode = World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!Mode) return nullptr;
	UQRCaptiveDirector* Found = Mode->FindComponentByClass<UQRCaptiveDirector>();
	if (!Found && !Mode->IsActorBeingDestroyed())
	{
		Found = NewObject<UQRCaptiveDirector>(Mode, TEXT("CaptiveDirector"));
		Found->RegisterComponent();
	}
	return Found;
}

AQRGameMode* UQRCaptiveDirector::Game() const { return Cast<AQRGameMode>(GetOwner()); }

AQRFactionCamp* UQRCaptiveDirector::CampOf(const FQRCaptiveSaveData& Row) const
{
	if (Row.CampId.IsNone()) return nullptr;
	for (TActorIterator<AQRFactionCamp> It(GetWorld()); It; ++It)
		if (It->Sim && It->Sim->CampId == Row.CampId) return *It;
	return nullptr;
}

FQRCaptiveSaveData* UQRCaptiveDirector::RowOf(const FGuid& Id)
{
	return Record.People.FindByPredicate([&Id](const FQRCaptiveSaveData& Row) { return Row.Id == Id; });
}

AQRCaptive* UQRCaptiveDirector::BodyOf(const FGuid& Id) const
{
	for (const TWeakObjectPtr<AQRCaptive>& One : Bodies)
	{
		AQRCaptive* Body = One.Get();
		if (Body && Body->Id == Id && QRCaptives::Alive(Body)) return Body;
	}
	return nullptr;
}

int32 UQRCaptiveDirector::HeldNow() const
{
	int32 Many = 0;
	for (const FQRCaptiveSaveData& Row : Record.People) Many += Row.State == static_cast<uint8>(QRCaptive::State::Held);
	return Many;
}

int32 UQRCaptiveDirector::HeldBy(const UObject* WorldContext)
{
	const UQRCaptiveDirector* Mine = Get(WorldContext);
	return Mine ? Mine->HeldNow() : 0;
}

int32 UQRCaptiveDirector::LeadsFrom(const UObject* WorldContext)
{
	const UQRCaptiveDirector* Mine = Get(WorldContext);
	return Mine ? Mine->Record.Leads : 0;
}

bool UQRCaptiveDirector::AtHome(const FVector& At) const
{
	const AQRGameMode* Mode = Game();
	FVector Camp;
	return Mode && Mode->GetColonyAnchor(Camp) && FVector::Dist2D(Camp, At) < QRCaptive::HomeCm;
}

void UQRCaptiveDirector::Tell(const FString& Line) const
{
	const AQRGameMode* Mode = Game();
	if (Mode && Mode->MissionDirector) Mode->MissionDirector->TellAll(FText::FromString(Line));
}

// The same as a quest's answer to a question of mercy (QRMissionQuestEffects).
void UQRCaptiveDirector::Mercy(int32 Points) const
{
	const AQRGameMode* Mode = Game();
	constexpr QRQuest::Axis Axis = QRQuest::Axis::Compassion;
	if (UQRLeaderComponent* Leader = Mode ? Mode->ColonyLeader : nullptr; Leader && Leader->CampPolicyVector.IsValidIndex(int32(Axis)))
		Leader->CampPolicyVector[int32(Axis)] = FMath::Clamp(Leader->CampPolicyVector[int32(Axis)] + Points * QRQuest::CompassStep, -1.0f, 1.0f);
}


// ─── The save ────────────────────────────────────────────────────────

void UQRCaptiveDirector::Restore(const FQRCaptivesSaveData& In)
{
	for (const TWeakObjectPtr<AQRCaptive>& One : Bodies)
		if (AQRCaptive* Body = One.Get(); QRCaptives::Alive(Body)) Body->Destroy();
	Bodies.Reset();
	Waited.Reset();
	LastDay = -1;
	Record = In;
	// Whoever had only just put the gun down, or was on the way out, is gone. A
	// leader is back at their desk: their camp never lost them.
	Record.People.RemoveAll([](const FQRCaptiveSaveData& Row)
	{
		return Row.State >= static_cast<uint8>(QRCaptive::State::Leaving) || Row.Who >= static_cast<uint8>(QRCaptive::Who::Count) ||
			(Row.State == static_cast<uint8>(QRCaptive::State::Beaten) && Row.Who != static_cast<uint8>(QRCaptive::Who::LockedUp));
	});
}


// ─── Bodies ──────────────────────────────────────────────────────────

AQRCaptive* UQRCaptiveDirector::Embody(FQRCaptiveSaveData& Row, float Yaw)
{
	UWorld* World = GetWorld();
	const FTransform Pose(FRotator(0.0f, Yaw, 0.0f), Row.At);
	AQRCaptive* Body = World->SpawnActorDeferred<AQRCaptive>(AQRCaptive::StaticClass(), Pose, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Body) return nullptr;
	Body->Id = Row.Id;
	FQRNPCAppearance Dress;
	Dress.Preset   = QRAppearance::SurvivorPreset();
	Dress.BodyType = static_cast<EQRBodyType>(Row.Body);
	Dress.Uniform  = static_cast<EQRNPCUniform>(Row.Kit);
	Dress.Seed     = Row.Look;
	Body->SetAppearance(Dress);
	Body->DisplayName = FText::FromString(Row.Called);
	Show(Row, *Body);
	Body->FinishSpawning(Pose);
	FQRNPCMovement::SnapToGround(Body);
	if (Body->Survival) Body->Survival->DrainHealth(Body->Survival->MaxHealth * (1.0f - FMath::Clamp(Row.Health, 0.1f, 1.0f)));
	if (Body->Brain) Body->Brain->OrderHold(Body->GetActorLocation());
	Bodies.Add(Body);
	return Body;
}

void UQRCaptiveDirector::Show(const FQRCaptiveSaveData& Row, AQRCaptive& Body) const
{
	const AQRGameMode* Mode = Game();
	Body.WhoId    = Row.Who;
	Body.StateId  = Row.State;
	Body.Called   = Row.Called;
	Body.FromCamp = Row.CampName;
	Body.Offers   = QRCaptive::Offers(static_cast<QRCaptive::Who>(Row.Who), static_cast<QRCaptive::State>(Row.State),
		Mode && Row.AskedDay == Mode->DayNumber, AtHome(Row.At));
}


// ─── Giving up ───────────────────────────────────────────────────────

bool UQRCaptiveDirector::GivesUp(UQRRaidPartyAI& Fighter)
{
	using namespace QRCaptive;
	AQRNPCActor* Was = Cast<AQRNPCActor>(Fighter.GetOwner());
	const AQRGameMode* Mode = Game();
	if (!Mode || !QRCaptives::Alive(Was) || !Was->Survival) return false;
	const AQRCampPerson* Folk = Cast<AQRCampPerson>(Was);
	AQRFactionCamp* Camp = Folk ? Folk->Camp.Get() : Cast<AQRFactionCamp>(Fighter.SourceCamp.Get());
	if (!Camp && !Fighter.Serves.IsNone())
	{
		for (TActorIterator<AQRFactionCamp> It(GetWorld()); It && !Camp; ++It)
			if (It->Sim && It->Sim->CampId == Fighter.Serves) Camp = *It;
	}
	if (!Camp && Fighter.Serves.IsNone()) Camp = AQRFactionCamp::Garrison(this);
	const bool bCapital = Camp && Camp->Kind() == QRCamp::Kind::Concordat;
	const bool bLeads = Fighter.bCampLeader || (Folk && Folk->Part() == AQRCampPerson::EPart::Leader);
	const Who What = bLeads ? (bCapital ? Who::Director : Who::Leader) : Fighter.bCommands ? Who::Commander :
		Fighter.IsRaiding() ? Who::Raider : Who::Guard;
	const int32 Tier = static_cast<int32>(Fighter.ExperienceTier);
	const float Share = Was->Survival->Health / FMath::Max(1.0f, Was->Survival->MaxHealth);
	if (Share >= Line(What, Tier)) return false;

	// Who else is about?
	const FVector Here = Was->GetActorLocation();
	TArray<FOverlapResult> Near;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRGivesUp), false, Was);
	GetWorld()->OverlapMultiByObjectType(Near, Here, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(static_cast<float>(FMath::Max(AloneCm, ThreatCm))), Query);
	bool bAlone = true, bThreat = false;
	for (const FOverlapResult& Hit : Near)
	{
		const AActor* Other = Hit.GetActor();
		if (!Other || Other == Was) continue;
		const UQRSurvivalComponent* Life = Other->FindComponentByClass<UQRSurvivalComponent>();
		if (Life && Life->bIsDead) continue;
		if (UQRRaidPartyAI::IsFoe(*Other)) bAlone &= Other->FindComponentByClass<UQRRaidPartyAI>()->State == EQRRaidPartyState::Retreat;
		else bThreat |= Other->IsA<AQRCharacter>() && FVector::Dist2D(Other->GetActorLocation(), Here) < ThreatCm;
	}
	if (!Considers(What, Tier, Share, bAlone, bThreat)) return false;
	Fighter.bThought = true;
	if (FMath::FRand() > Chance(What, Tier)) return false;

	FQRCaptiveSaveData Row;
	Row.Id       = FGuid::NewGuid();
	Row.Who      = static_cast<uint8>(What);
	Row.Called   = What == Who::Director ? FString(ANSI_TO_TCHAR(QRCampHome::ImrieName))
		: QRCaptives::Name(GetWorld(), Record, static_cast<uint32>(FMath::Rand()));
	Row.CampId   = Camp && Camp->Sim ? Camp->Sim->CampId : NAME_None;
	Row.CampName = Camp ? Camp->DisplayName.ToString() : FString();
	Row.bCapital = bCapital;
	Row.Tier     = static_cast<uint8>(Tier);
	Row.At       = Here;
	Row.Health   = Share;
	Row.Trust    = StartTrust(What);
	Row.Look     = Was->Appearance.Seed;
	Row.Body     = static_cast<uint8>(Was->Appearance.BodyType);
	Row.Kit      = static_cast<uint8>(Was->Appearance.Uniform);
	const float Yaw = static_cast<float>(Was->GetActorRotation().Yaw);

	// What they carried lies where they stood; whoever sent them has one less.
	Was->DropBodyLoot();
	Fighter.StepDown();
	Was->Destroy();
	++Record.Taken;
	Record.People.Add(Row);
	if (!Embody(Record.People.Last(), Yaw))
	{
		Remove(Row.Id);
		return true;
	}
	const FText Said = FText::FromString(FString::Printf(TEXT("%s has put the gun down    /    Talk to them"), ANSI_TO_TCHAR(QRCaptive::Name(What))));
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* Controller = It->Get();
		AQRCharacter* Player = Controller ? Cast<AQRCharacter>(Controller->GetPawn()) : nullptr;
		if (Player && FVector::Dist2D(Player->GetActorLocation(), Here) < QRCaptives::TellCm) Player->NotifyHUD(Said);
	}
	UE_LOG(LogTemp, Log, TEXT("[QRCaptive] %s of %s gave up at %.0f %%"), ANSI_TO_TCHAR(QRCaptive::Name(What)), *Row.CampId.ToString(), Share * 100.0f);
	return true;
}


void UQRCaptiveDirector::SetFree(const FVector& Where, int32 Many, uint32 Seed)
{
	if (!Game()) return;
	for (int32 I = 0; I < Many; ++I)
	{
		const uint32 Dice = QRCamp::Roll(Seed + static_cast<uint32>(I) * 977u);
		FQRCaptiveSaveData Row;
		Row.Id     = FGuid::NewGuid();
		Row.Who    = static_cast<uint8>(QRCaptive::Who::LockedUp);
		Row.Called = QRCaptives::Name(GetWorld(), Record, Dice);
		Row.Look   = QRAppearance::SeedForName(Row.Called);
		Row.Body   = static_cast<uint8>(QRAppearance::BodyTypeForName(Row.Called));
		Row.Health = 0.55f;
		const FVector Out = FRotator(0.0f, static_cast<float>(Dice % 360u), 0.0f).Vector();
		Row.At = Where + Out * (260.0 + 110.0 * I) + FVector(0.0, 0.0, 100.0);
		Record.People.Add(Row);
		Embody(Record.People.Last(), static_cast<float>(Out.Rotation().Yaw));
	}
}


// ─── The clock ───────────────────────────────────────────────────────

void UQRCaptiveDirector::Look()
{
	using namespace QRCaptive;
	AQRGameMode* Mode = Game();
	UWorld* World = GetWorld();
	if (!Mode || !World || Mode->IsWorldBuildActive()) return;
	if (LastDay >= 0 && Mode->DayNumber > LastDay) DayPasses(Mode->DayNumber - LastDay);
	LastDay = Mode->DayNumber;
	Bodies.RemoveAll([](const TWeakObjectPtr<AQRCaptive>& One) { return !One.IsValid(); });

	TArray<FGuid> Ids;
	for (const FQRCaptiveSaveData& Row : Record.People) Ids.Add(Row.Id);
	for (const FGuid& Id : Ids)
	{
		FQRCaptiveSaveData* Found = RowOf(Id);
		if (!Found) continue;
		FQRCaptiveSaveData& Row = *Found;
		AQRCaptive* Body = BodyOf(Id);
		if (Body)
		{
			Row.At = Body->GetActorLocation();
			if (Body->Survival) Row.Health = Body->Survival->Health / FMath::Max(1.0f, Body->Survival->MaxHealth);
		}
		double Cm = 0.0;
		const AQRCharacter* Player = QRCaptives::Nearest(World, Row.At, Cm);
		float& Alone = Waited.FindOrAdd(Id);
		const State Now = static_cast<State>(Row.State);
		if (!Body && Now != State::Leaving && Cm < QRCaptives::SeeCm)
		{
			Body = Embody(Row, static_cast<float>(FMath::FRandRange(0.0f, 360.0f)));
			if (Body && Now == State::Along && Body->Brain) Body->Brain->OrderFollow(const_cast<AQRCharacter*>(Player));
		}
		if (Body && Now == State::Held && Cm > QRCaptives::LeaveCm)
		{
			Body->Destroy();
			continue;
		}
		if (Body) Show(Row, *Body);
		switch (Now)
		{
		case State::Beaten:
		{
			// Nobody has said a word to them. Whoever was locked up waits longer,
			// and only while somebody could still come.
			const bool bLocked = Row.Who == static_cast<uint8>(Who::LockedUp);
			Alone += 1.0f;
			if (bLocked ? Alone > QRCaptives::LockedSeconds : Alone > WaitSeconds || Cm > WaitCm) SendHome(Row, false);
			break;
		}
		case State::Along:
			Alone = Cm > WaitCm ? Alone + 1.0f : 0.0f;
			if (AtHome(Row.At)) Stop(Row, true);
			else if (Alone > QRCaptives::LostSeconds)
			{
				if (Row.Who == static_cast<uint8>(Who::LockedUp)) Stop(Row, false);
				else
				{
					Tell(FString::Printf(TEXT("%s slipped away on the walk home."), *Row.Called));
					SendHome(Row, false);
				}
			}
			break;
		case State::Leaving:
			Alone += 1.0f;
			if (!Body || Alone > QRCaptives::GoneSeconds || Cm > WaitCm)
			{
				if (Body) Body->Destroy();
				Remove(Id);
			}
			break;
		default: break;
		}
	}
}


void UQRCaptiveDirector::DayPasses(int32 Days)
{
	using namespace QRCaptive;
	const AQRGameMode* Mode = Game();
	int32 Guards = 0;
	for (const AQRNPCColonist* Person : UQRColonyActorIndex::Colonists(GetWorld()))
		Guards += Person && Person->bRecruited && Person->ColonistRole == EQRNPCRole::Guard && !Person->IsColonistDead();
	const bool bFed = Mode->GetColonyFoodDays() > 0.0f;
	TArray<FGuid> Ids;
	for (const FQRCaptiveSaveData& Row : Record.People) if (Row.State == static_cast<uint8>(State::Held)) Ids.Add(Row.Id);
	for (const FGuid& Id : Ids)
	{
		FQRCaptiveSaveData& Row = *RowOf(Id);
		const Who W = static_cast<Who>(Row.Who);
		for (int32 D = 0; D < FMath::Min(Days, 7); ++D)
		{
			Row.Trust = FMath::Clamp(Row.Trust + PerDay(W, bFed, D == 0 && Row.AskedDay == LastDay), 0.0f, 100.0f);
			++Row.HeldDays;
			AQRFactionCamp* Camp = CampOf(Row);
			if (Camp && Camp->Sim && Camp->MayRaidColony()) Camp->Sim->ModifyHostility(W >= Who::Commander ? HeldLeaderHeat : HeldHeatPerDay);
			if (FMath::FRand() < EscapeChance(W, Guards, Row.Trust))
			{
				Tell(FString::Printf(TEXT("%s got away in the night. %s"), *Row.Called,
					Guards <= 0 ? TEXT("Nobody was on guard.") : TEXT("The guard saw it too late.")));
				if (AQRCaptive* Body = BodyOf(Id)) Body->Destroy();
				SendHome(Row, false);
				Remove(Id);
				break;
			}
		}
	}
	const bool bAny = Ids.Num() > 0;
	if (bAny && !bFed) Tell(TEXT("The prisoners went hungry too."));
}


// ─── What becomes of them ────────────────────────────────────────────

void UQRCaptiveDirector::Remove(const FGuid& Id)
{
	Record.People.RemoveAll([&Id](const FQRCaptiveSaveData& Row) { return Row.Id == Id; });
	Waited.Remove(Id);
}

// Back to where they came from, or away. bWeSaidSo = a player let them go.
void UQRCaptiveDirector::SendHome(FQRCaptiveSaveData& Row, bool bWeSaidSo)
{
	using namespace QRCaptive;
	const AQRGameMode* Mode = Game();
	const Who W = static_cast<Who>(Row.Who);
	const bool bWasHeld = Row.State == static_cast<uint8>(State::Held) || Row.State == static_cast<uint8>(State::Along);
	Row.State = static_cast<uint8>(State::Leaving);
	Waited.Add(Row.Id, 0.0f);
	AQRFactionCamp* Camp = CampOf(Row);
	if (Camp && Camp->Sim && !Camp->HasFallen())
	{
		if (W == Who::Leader || W == Who::Director)
		{
			if (bWasHeld) Camp->OnLeaderBack();
			else Camp->NoteLeaderLeftField();
		}
		else
		{
			++Camp->Sim->State.Population;
			++Camp->Sim->State.MilitaryStrength;
		}
		if (bWeSaidSo)
		{
			if (QRCamp::Talks(Camp->Kind())) Camp->ChangeTrust(LetGoTrust);
			else Camp->Sim->ModifyHostility(W >= Who::Commander ? LetGoLeaderHeat : LetGoHeat);
		}
	}
	if (bWeSaidSo) Mercy(CompassMercy);
	if (AQRCaptive* Body = BodyOf(Row.Id))
	{
		Show(Row, *Body);
		FVector Off = (Camp ? Camp->GetActorLocation() : FVector::ZeroVector) - Row.At;
		if (Mode && (!Camp || Off.Size2D() < 3000.0))
		{
			FVector Anchor = FVector::ZeroVector;
			Mode->GetColonyAnchor(Anchor);
			Off = Row.At - Anchor;
		}
		Off = Off.IsNearlyZero() ? FVector::ForwardVector : Off.GetSafeNormal2D();
		if (Body->Brain)
		{
			Body->Brain->WalkSpeed = 300.0f;
			Body->Brain->OrderHold(Row.At + Off * 40000.0);
		}
	}
}

// They stand still: at home for good, or somewhere on the way.
void UQRCaptiveDirector::Stop(FQRCaptiveSaveData& Row, bool bHome)
{
	using namespace QRCaptive;
	if (bHome && Row.Who == static_cast<uint8>(Who::LockedUp))
	{
		Join(Row);
		return;
	}
	Row.State = static_cast<uint8>(bHome ? State::Held : State::Beaten);
	Waited.Add(Row.Id, 0.0f);
	if (AQRCaptive* Body = BodyOf(Row.Id))
	{
		if (Body->Brain) Body->Brain->OrderHold(Body->GetActorLocation());
		Show(Row, *Body);
	}
	if (!bHome) return;
	Row.HeldDays = 0;
	Tell(FString::Printf(TEXT("%s is held in the camp    /    They need food every day and somebody on guard at night."), *Row.Called));
}

// One of us from now on.
void UQRCaptiveDirector::Join(FQRCaptiveSaveData& Row)
{
	using namespace QRCaptive;
	AQRGameMode* Mode = Game();
	AQRCaptive* Body = BodyOf(Row.Id);
	const Who W = static_cast<Who>(Row.Who);
	const bool bFreed = W == Who::LockedUp;
	const FTransform Pose(FRotator(0.0f, Body ? static_cast<float>(Body->GetActorRotation().Yaw) : 0.0f, 0.0f), Row.At);
	if (Body) Body->Destroy();
	AQRNPCColonist* Person = GetWorld()->SpawnActorDeferred<AQRNPCColonist>(AQRNPCColonist::StaticClass(), Pose, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Person) return;
	Person->DisplayName  = FText::FromString(Row.Called);
	Person->ColonistRole = bFreed ? static_cast<EQRNPCRole>(QRCamp::JobOf(QRCamp::Kind::Scavengers, static_cast<uint32>(Row.Look))) : EQRNPCRole::Guard;
	Person->bRecruited   = true;
	Person->SavedMorale  = bFreed ? 60.0f : QRCamp::NewcomerMorale;
	if (W == Who::Commander || W == Who::Leader)
	{
		// They have led people in a fight, which nobody forgets.
		Person->Career.Specialty = EQRNPCRole::Guard;
		Person->Career.JobXP.SetNumZeroed(int32(EQRNPCRole::Guard) + 1);
		Person->Career.JobXP[int32(EQRNPCRole::Guard)] = static_cast<int32>(CommanderXP);
	}
	FQRNPCAppearance Dress;
	Dress.Preset   = QRAppearance::SurvivorPreset();
	Dress.BodyType = static_cast<EQRBodyType>(Row.Body);
	Dress.Seed     = Row.Look;
	Person->SetAppearance(Dress);
	Person->FinishSpawning(Pose);
	if (Person->Survival) Person->Survival->DrainHealth(Person->Survival->MaxHealth * FMath::Clamp(1.0f - Row.Health, 0.0f, 0.9f));
	if (Mode->ColonyState) Mode->ColonyState->ApplyColonyMoraleEvent(bFreed ? FreedMorale : WonMorale);
	++(bFreed ? Record.Freed : Record.Won);
	if (!bFreed) UQRMissionDirector::Note(this, "Settled");
	Mercy(CompassMercy);
	Tell(bFreed ? FString::Printf(TEXT("%s has moved in    /    They need a bed."), *Row.Called)
		: FString::Printf(TEXT("%s has joined the colony as a guard."), *Row.Called));
	Remove(Row.Id);
}

// A question, once a day.
FString UQRCaptiveDirector::Ask(FQRCaptiveSaveData& Row)
{
	using namespace QRCaptive;
	const Who W = static_cast<Who>(Row.Who);
	const int32 Turn = FMath::Max(0, Game()->DayNumber);
	Row.AskedDay = Game()->DayNumber;
	if (W == Who::Director) return QRCaptives::Quote(DirectorSays[Turn % static_cast<int32>(UE_ARRAY_COUNT(DirectorSays))]);
	const bool bTalks = FMath::FRand() < TalkChance(W, Row.Trust);
	const FString Shrug = QRCaptives::Quote(Nothing[Turn % static_cast<int32>(UE_ARRAY_COUNT(Nothing))]);
	if (!bTalks) return Shrug;
	if (KnowsTheWay(W, Row.bCapital) && Record.Leads < MostLeads) return QRCaptives::Quote(Something[Record.Leads++]);
	const AQRFactionCamp* Camp = CampOf(Row);
	if (!Camp || !Camp->Sim || Camp->HasFallen()) return TEXT("\"They're all gone. You know that better than I do.\"");
	const FQRCampState& State = Camp->Sim->State;
	return FString::Printf(TEXT("\"There's %d of us, and %d who can shoot. %s\""), State.Population, State.MilitaryStrength,
		State.DeployedMilitary > 0 ? TEXT("Some of them set out for your place already.") :
		Camp->Sim->StoredDays(QRCamp::Food) < 2.0f ? TEXT("They're short of food, so I don't think they'll wait.") : TEXT("That's all I know. Can I sit down?"));
}


FString UQRCaptiveDirector::Answer(AQRCharacter* Player, AQRCaptive* To, int32 Action, bool& bDone)
{
	using namespace QRCaptive;
	bDone = false;
	FQRCaptiveSaveData* Found = To ? RowOf(To->Id) : nullptr;
	AQRGameMode* Mode = Game();
	if (!Player || !Mode || !Found) return TEXT("They are gone.");
	FQRCaptiveSaveData& Row = *Found;
	Row.At = To->GetActorLocation();
	const Who W = static_cast<Who>(Row.Who);
	const State Now = static_cast<State>(Row.State);
	if (Action < Go || Action > Here || !(Offers(W, Now, Row.AskedDay == Mode->DayNumber, AtHome(Row.At)) & Bit(Action)))
		return TEXT("Not now.");
	Waited.Add(Row.Id, 0.0f);
	AQRFactionCamp* Camp = CampOf(Row);
	switch (Action)
	{
	case Go:
		if (Now == State::Held) UQRMissionDirector::Note(this, "Settled");
		SendHome(Row, true);
		bDone = true;
		return W == Who::Director ? TEXT("\"Then get your people off my road.\"")
			: TEXT("\"You mean it? Which way did we come in?\"");
	case Question:
	{
		const FString Said = Ask(Row);
		UQRMissionDirector::Note(this, "Questioned");
		Show(Row, *To);
		return Said;
	}
	case Stay:
		if (Row.Trust < WonAt(W))
			return Row.Trust < WonAt(W) * 0.5f ? TEXT("\"With you? You had a gun on me.\"") : TEXT("\"Ask me in a day or two.\"");
		Join(Row);
		bDone = true;
		return TEXT("\"All right. Where do I sleep?\"");
	case Terms:
		if (Camp) Camp->SettleImrie(static_cast<uint8>(QRCampHome::Fate::Terms));
		if (Mode->VanguardConcordat) Mode->VanguardConcordat->RaiseHostility(-Mode->VanguardConcordat->HostilityScore);
		if (Now == State::Held) UQRMissionDirector::Note(this, "Settled");
		SendHome(Row, true);
		bDone = true;
		return TEXT("\"You have my word. Keep off the hill, and I'll keep mine off your fields.\"");
	case Here:
		Stop(Row, false);
		return TEXT("\"Here? Don't be long.\"");
	default: break;
	}

	// Come along, prisoner or free.
	FVector Anchor;
	if (!Mode->GetColonyAnchor(Anchor)) return TEXT("There is no camp to take them to yet.");
	if (W != Who::LockedUp)
	{
		int32 Many = 0;
		for (const FQRCaptiveSaveData& Other : Record.People)
			Many += Other.Who != static_cast<uint8>(Who::LockedUp) && (Other.State == static_cast<uint8>(State::Held) || Other.State == static_cast<uint8>(State::Along));
		if (Many >= MostHeld) return TEXT("There are four prisoners already. The camp cannot watch any more.");
		if (Camp && (W == Who::Leader || W == Who::Director) && !Row.bCounted)
		{
			Row.bCounted = true;
			Camp->OnLeaderTaken();
		}
	}
	Row.State = static_cast<uint8>(State::Along);
	if (To->Brain)
	{
		To->Brain->WalkSpeed = 330.0f;
		To->Brain->OrderFollow(Player);
	}
	Show(Row, *To);
	bDone = true;
	return W == Who::LockedUp ? TEXT("\"Go on, I'm behind you.\"") : W == Who::Director ? TEXT("\"They won't fire with me in front. Walk.\"")
		: TEXT("\"I'm coming. Slowly, all right?\"");
}


void UQRCaptiveDirector::Died(AQRCaptive& Body, AQRCharacter* By)
{
	using namespace QRCaptive;
	const FQRCaptiveSaveData* Found = RowOf(Body.Id);
	if (!Found) return;
	const FQRCaptiveSaveData Row = *Found;
	Remove(Row.Id);
	const AQRGameMode* Mode = Game();
	AQRFactionCamp* Camp = CampOf(Row);
	const Who W = static_cast<Who>(Row.Who);
	if (Camp && (W == Who::Leader || W == Who::Director))
	{
		if (Row.bCounted && W == Who::Director) Camp->SettleImrie(static_cast<uint8>(QRCampHome::Fate::Dead));
		else Camp->OnLeaderDied();
	}
	if (!By || !Mode) return;
	// Shot after they had put the gun down, and everybody heard of it.
	if (Mode->ColonyState) Mode->ColonyState->ApplyColonyMoraleEvent(KilledMorale);
	Mercy(CompassKilled);
	for (TActorIterator<AQRFactionCamp> It(GetWorld()); It; ++It)
		if (QRCamp::Talks(It->Kind()) && !It->HasFallen() && It->HasMet()) It->ChangeTrust(KilledTrust);
	Tell(FString::Printf(TEXT("%s is dead, killed after %s. The other camps have heard about it."), *Row.Called,
		W == Who::LockedUp ? TEXT("they were let out") : TEXT("they gave up")));
}
