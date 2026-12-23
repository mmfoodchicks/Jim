#include "Wildlife/QRWildlife_ColonyDog.h"
#include "QRWildlifeAIController.h"
#include "QRCharacter.h"
#include "QRDefenceDirector.h"
#include "QRGameMode.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMapRules.h"
#include "QRMountHusbandryComponent.h"
#include "QRNPCActor.h"
#include "QRSaveTypes.h"
#include "QRSurvivalComponent.h"
#include "QRFaunaPlacement.h"
#include "QRRaidPartyAI.h"
#include "QRWorldGenSubsystem.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Animation/AnimSequence.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"

namespace QRDogLocal
{
	static const FName Bandage(TEXT("MED_BANDAGE"));
	constexpr double WhistleCm = 8000.0;

	static const UQRItemInstance* HeldBy(const AQRCharacter& By)
	{
		const UQRItemInstance* Held = By.Inventory ? By.Inventory->HandSlot.Get() : nullptr;
		return Held && Held->IsValid() ? Held : nullptr;
	}

	static bool IsTreat(const UQRItemInstance* Held)
	{
		return Held && QRDogFight::IsTreat(TCHAR_TO_ANSI(*Held->Definition->ItemId.ToString()));
	}

	static bool RunsAway(const AActor& Who)
	{
		const AQRWildlifeBase* Beast = Cast<AQRWildlifeBase>(&Who);
		return Beast && (Beast->AIState == EQRWildlifeAIState::Fleeing || Beast->AIState == EQRWildlifeAIState::Fleeing_Injured);
	}

	// Dead, knocked down or gone inside.
	static bool IsSpent(const AActor& Who)
	{
		if (Who.IsHidden() || Who.IsActorBeingDestroyed()) return true;
		if (const AQRWildlifeBase* Beast = Cast<AQRWildlifeBase>(&Who)) return Beast->IsDead() || Beast->IsDown();
		const UQRSurvivalComponent* Vitals = Who.FindComponentByClass<UQRSurvivalComponent>();
		return Vitals && Vitals->bIsDead;
	}

	// Players, people who are not on a raid, kept animals and other dogs.
	static bool IsOurs(const AActor& Who)
	{
		if (Who.IsA<AQRCharacter>() || Who.IsA<AQRWildlife_ColonyDog>()) return true;
		if (Who.IsA<AQRNPCActor>()) return Who.FindComponentByClass<UQRRaidPartyAI>() == nullptr;
		const UQRMountHusbandryComponent* Care = Who.FindComponentByClass<UQRMountHusbandryComponent>();
		return Care && Care->IsKept();
	}

	// A hunter that is after one of ours, or on its way to the camp.
	static bool IsAfterUs(const AQRWildlifeBase& Animal)
	{
		const AQRWildlifeAIController* Brain = Cast<AQRWildlifeAIController>(Animal.GetController());
		if (!Brain) return false;
		const AQRWildlifeAIController::EErrand Errand = Brain->GetErrand();
		if (Errand == AQRWildlifeAIController::EErrand::Goal || Errand == AQRWildlifeAIController::EErrand::Prowl) return true;
		const bool bHunts = Animal.AIState == EQRWildlifeAIState::Stalking || Animal.AIState == EQRWildlifeAIState::Charging
			|| Animal.AIState == EQRWildlifeAIState::Attacking;
		const AActor* Prey = Brain->HuntTarget();
		return bHunts && Prey && IsOurs(*Prey);
	}

	// ", 120 m to the north-east" of From. Empty when it is near.
	static FString Off(const FVector& From, const FVector& To, double NearMetres)
	{
		const FVector Way = To - From;
		const double Metres = Way.Size2D() / 100.0;
		if (Metres < NearMetres) return FString();
		return FString::Printf(TEXT("%d m to the %s"), QRMap::SpokenMetres(Metres),
			ANSI_TO_TCHAR(QRMap::Compass(QRMap::BearingDeg(QRMap::EastOf(Way.X), QRMap::NorthOf(Way.Y)))));
	}
}

AQRWildlife_ColonyDog::AQRWildlife_ColonyDog()
{
	SpeciesId          = FName("ANM_ColonyDog");
	SpeciesDisplayName = FText::FromString("German Shepherd");
	BehaviorRole       = EQRWildlifeBehaviorRole::Ambient;
	PreferredBiome     = EQRBiomeType::Grassland;
	MaxHealth          = 110.0f;
	MassKg             = 32.0f;
	MoveSpeedWalk      = 220.0f;
	MoveSpeedFlee      = 850.0f;   // shepherds sprint ~45 km/h
	MoveSpeedCharge    = 700.0f;
	ThreatDetectionRadius = 1800.0f;
	NoiseFactor        = 0.5f;

	// Real-world shepherd proportions (nose-to-tail ~1.1 m, ~0.62 m at
	// the withers). What its bite does stands in QRDogFight.
	BodyLengthMeters   = 1.1f;
	BodyHeightMeters   = 0.62f;
	AttackDamage       = 0.0f;

	// The Fab pack ships mesh + loops on its own SKEL_Dogs_type1
	// skeleton, so the whole visual wires up in the constructor --
	// no Python stamping, no retarget, no AnimBP.
	DefaultBodyMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(
		TEXT("/Game/German_Shepherd_3D_Model/Models/SK_GermanShepherd_01.SK_GermanShepherd_01")));
	IdleAnim = TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(
		TEXT("/Game/German_Shepherd_3D_Model/Animations/A_type1_Idle_Playing_v01.A_type1_Idle_Playing_v01")));
	WalkAnim = TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(
		TEXT("/Game/German_Shepherd_3D_Model/Animations/A_type1_Walk_Loop_v01.A_type1_Walk_Loop_v01")));
	RunAnim = TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(
		TEXT("/Game/German_Shepherd_3D_Model/Animations/A_type1_Run_Loop_v01.A_type1_Run_Loop_v01")));
	// Pack ships no death anim; the base holds the last pose instead.

	// The pack's loops are authored around walking gait speeds --
	// swap to run earlier than the default so the sprint reads right.
	RunAnimSpeedThreshold = 400.0f;

	// Companion animal: no drops. The colony remembers.
	DeathDrops.Reset();
	HarvestDrops.Reset();
}

void AQRWildlife_ColonyDog::BeginPlay()
{
	Super::BeginPlay();
	if (bDown) LieDown(true);   // a guest who joins while it lies there
}

void AQRWildlife_ColonyDog::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRWildlife_ColonyDog, DogName);
	DOREPLIFETIME(AQRWildlife_ColonyDog, Ward);
	DOREPLIFETIME(AQRWildlife_ColonyDog, bStays);
	DOREPLIFETIME(AQRWildlife_ColonyDog, bDown);
}

void AQRWildlife_ColonyDog::OnThreatDetected_Implementation(AActor* Threat)
{
	if (bFollowHost)
	{
		// The colony's dog does not run. It remembers who that was, and
		// Fight() decides.
		BittenBy = Threat;
		BittenAt = GetWorld()->GetTimeSeconds();
		NextLook = 0.0;
		return;
	}
	// Strays bolt for a moment and circle back once the reaction cooldown clears.
	SetAIState(EQRWildlifeAIState::Fleeing);
}

// Spawn and catch-up use the same ground and clearance rules. Do not put
// the companion on a roof above the player, under a ledge or inside a prop.
bool AQRWildlife_ColonyDog::FindCompanionSpot(UWorld* World, const FVector& Center, double Yaw,
	const AQRWildlife_ColonyDog* Existing, FVector& Out)
{
	if (!World) return false;
	const AQRWildlife_ColonyDog* Model = Existing ? Existing : GetDefault<AQRWildlife_ColonyDog>();
	const UCapsuleComponent* Cap = Model->GetCapsuleComponent();
	FQRFaunaCapsule Body = FQRFaunaCapsule::FromBody(Model->BodyLengthMeters, Model->BodyHeightMeters);
	Body.IncludeInitial(Cap->GetScaledCapsuleRadius(), Cap->GetScaledCapsuleHalfHeight());
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Body.Radius, Body.HalfHeight);
	const FCollisionObjectQueryParams StaticGround(ECC_WorldStatic);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(QRDogSpot), false, Existing);
	// Start in view, but rejoin from behind after long-distance travel.
	const double Preferred = Existing ? 145.0 : 32.0;
	for (double Turn : {Preferred, -Preferred, 180.0, 100.0, -100.0, 65.0, -65.0, 0.0})
	{
		const FVector At = Center + FRotator(0, Yaw + Turn, 0).Vector() * 360.0;
		FHitResult Ground;
		if (!World->LineTraceSingleByObjectType(Ground, At + FVector(0,0,80), At - FVector(0,0,330),
			StaticGround, Params) || Ground.ImpactNormal.Z < 0.75 || !Ground.GetComponent() ||
			Ground.GetComponent()->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block) continue;
		const FVector Spot = Ground.ImpactPoint + FVector(0,0,Body.LiftCm(Ground.ImpactNormal.Z));
		if (World->OverlapBlockingTestByChannel(Spot, FQuat::Identity, ECC_Pawn, Shape, Params)) continue;
		if (World->LineTraceTestByObjectType(Center, Spot, StaticGround, Params)) continue;
		Out = Spot;
		return true;
	}
	return false;
}

// ── What it does with its day ──────────────────────────────────

void AQRWildlife_ColonyDog::Rest(AQRWildlifeAIController& AI)
{
	if (AI.GetMoveStatus() != EPathFollowingStatus::Idle) AI.StopMovement();
	SetAIState(EQRWildlifeAIState::Idle);
	Follow = {};
	Foe.Reset();
}

void AQRWildlife_ColonyDog::PassHours(double GameHour)
{
	const double Passed = LastHour < 0.0 ? 0.0 : FMath::Max(0.0, GameHour - LastHour);
	LastHour = GameHour;
	if (!bDown)
	{
		if (CurrentHealth < MaxHealth) CurrentHealth = FMath::Min(MaxHealth, CurrentHealth + float(Passed * QRDogFight::HealPerHour));
		return;
	}
	DownFor -= Passed;
	if (DownFor > 0.0) return;
	GetUp(QRDogFight::UpAgainAt);
	Say(TEXT(" is on its feet again."));
}

void AQRWildlife_ColonyDog::ThinkCompanion(AQRWildlifeAIController* AI, double Now)
{
	UWorld* World = GetWorld();
	const AQRGameMode* GM = World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (!AI || !Move) return;
	if (!GM || GM->IsWorldBuildActive())
	{
		Rest(*AI);
		return;
	}
	if (!IsValid(Ward)) Ward = GM->GetHostCharacter();
	if (DogName.IsEmpty())
	{
		const UQRWorldGenSubsystem* Gen = World->GetSubsystem<UQRWorldGenSubsystem>();
		DogName = ANSI_TO_TCHAR(QRDogFight::NameFor(uint32(Gen ? Gen->WorldSeed : 0)));
	}
	ExpireSlow(Now);
	PassHours(GM->GetTotalGameHours());
	const AQRCharacter* With = IsValid(Ward) && !(Ward->Survival && Ward->Survival->bIsDead) ? Ward.Get() : nullptr;
	if (bDown || (!With && !bStays))
	{
		Rest(*AI);
		return;
	}

	if (IsDormant()) SetDormant(false);
	SetNavInvokerActive(true);
	const FVector Ground = bStays ? Post : With->GetActorLocation();
	if (Fight(*AI, Ground, With, Now)) return;
	// Nose first. While it points at something it holds still, unless its
	// person is leaving it behind.
	if (Sniff(With, Now) || (Now < PointUntil && (bStays || GetDistanceTo(With) < 900.f)))
	{
		if (AI->GetMoveStatus() != EPathFollowingStatus::Idle) AI->StopMovement();
		SetAIState(EQRWildlifeAIState::Alert);
		return;
	}
	const FVector Here = GetActorLocation();
	const double Gap = FVector::Dist(Here, Ground);
	Follow.Update(Gap, GetVelocity().Size2D(), Now);
	if (!Follow.Moving || Now < HoldStillUntil)
	{
		if (AI->GetMoveStatus() != EPathFollowingStatus::Idle) AI->StopMovement();
		SetAIState(EQRWildlifeAIState::Idle);
		Move->MaxWalkSpeed = MoveSpeedWalk;
		return;
	}

	const FRotator Facing(0, (bStays ? GetActorRotation() : With->GetActorRotation()).Yaw, 0);
	if (Now >= NextRecovery && Follow.NeedsRecovery(Gap, Now) &&
		(bStays || With->GetCharacterMovement()->IsMovingOnGround()))
	{
		NextRecovery = Now + 3.0;
		FVector Spot;
		if (FindCompanionSpot(World, Ground, Facing.Yaw, this, Spot) &&
			TeleportTo(Spot, Facing, false, false))
		{
			Rest(*AI);
			Move->StopMovementImmediately();
			UE_LOG(LogTemp, Log, TEXT("[QRDog] Back at its %s after %.1f m separation"),
				bStays ? TEXT("post") : TEXT("person"), Gap / 100.0);
			return;
		}
	}

	SetAIState(EQRWildlifeAIState::Wandering);
	Move->MaxWalkSpeed = Follow.Running ? MoveSpeedCharge : MoveSpeedWalk;
	if (Now < NextMove || !Move->IsMovingOnGround()) return;
	NextMove = Now + 0.5;
	// Aim for the trailing shoulder. Avoid restarting movement every AI
	// tick when the player is standing still or moving only slightly.
	const FVector Goal = bStays ? Post : Ground + Facing.RotateVector(FVector(-170,120,0));
	if (AI->GetMoveStatus() == EPathFollowingStatus::Moving &&
		FVector::DistSquared(Goal, LastGoal) < 120.0 * 120.0) return;
	LastGoal = Goal;
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(World);
	FNavLocation Projected;
	if (Nav && Nav->ProjectPointToNavigation(Goal, Projected, FVector(130,130,250)) &&
		AI->MoveToLocation(Projected.Location, 45.f, false, true, false, false, nullptr, false)
			!= EPathFollowingRequestResult::Failed) return;

	// A tree, wall or narrow door can block the shoulder position.
	// Approach on the player's path and leave enough room to turn.
	if (!bStays && AI->MoveToActor(Ward, 190.f, false, true, false, nullptr, true)
		!= EPathFollowingRequestResult::Failed) return;
	ShortStep(*AI, Ground, 200.0);
}

// Invoker tiles may still be arriving. Only allow a short direct step on
// continuous, level ground. CharacterMovement sweeps it. Too near, and the
// step would point away from where it wants to go.
void AQRWildlife_ColonyDog::ShortStep(AQRWildlifeAIController& AI, const FVector& Toward, double KeepOff)
{
	UWorld* World = GetWorld();
	const FVector Here = GetActorLocation();
	const double Gap = FVector::Dist(Here, Toward);
	if (Gap > 1500.0 || Gap < KeepOff + 60.0 || FMath::Abs(Toward.Z - Here.Z) > 180.0) return;
	const FVector Along = (Toward - Here).GetSafeNormal2D();
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(QRDogStep), false, this);
	const FVector Step = Here + Along * FMath::Min(180.0, Gap - KeepOff);
	const double FeetZ = Here.Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (World->LineTraceTestByChannel(Here, Step, ECC_Pawn, Params)) return;
	for (double T : {0.33, 0.66, 1.0})
	{
		const FVector XY = Here + (Step - Here) * T;
		FHitResult Under;
		if (!World->LineTraceSingleByObjectType(Under, XY + FVector(0,0,40), XY - FVector(0,0,130),
			FCollisionObjectQueryParams(ECC_WorldStatic), Params) || !Under.GetComponent() ||
			Under.GetComponent()->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block ||
			Under.ImpactNormal.Z < 0.75 || FMath::Abs(Under.ImpactPoint.Z - FeetZ) > 35.0) return;
	}
	AI.MoveToLocation(Step, 20.f, false, false, false);
}

// ── Warning ────────────────────────────────────────────────────

bool AQRWildlife_ColonyDog::Sniff(const AQRCharacter* With, double Now)
{
	if (Now < NextSniff) return false;
	NextSniff = Now + 1.5;
	UWorld* World = GetWorld();
	const FVector Nose = GetActorLocation();
	AActor* Danger = nullptr;
	double Best = TNumericLimits<double>::Max();
	bool bRaiders = false;
	for (TActorIterator<AQRWildlifeBase> It(World); It; ++It)
	{
		// Dormant animals are 300 m off. Buried ones still smell.
		if (It->IsDead() || It->IsDormant() || It->BehaviorRole != EQRWildlifeBehaviorRole::Predator) continue;
		const double D = FVector::Dist(Nose, It->GetActorLocation());
		const bool bHunting = It->AIState == EQRWildlifeAIState::Stalking ||
			It->AIState == EQRWildlifeAIState::Charging || It->AIState == EQRWildlifeAIState::Attacking;
		if (D < Best && QRDogWarn::Smells(D, bHunting, false))
		{
			Best = D;
			Danger = *It;
		}
	}
	// Raiders outrank an animal: they are coming for the camp.
	for (TActorIterator<APawn> It(World); It; ++It)
	{
		const double D = FVector::Dist(Nose, It->GetActorLocation());
		if (!QRDogWarn::Smells(D, true, true) || It->IsA<AQRWildlifeBase>()) continue;
		if (!It->FindComponentByClass<UQRRaidPartyAI>()) continue;
		const UQRSurvivalComponent* Vitals = It->FindComponentByClass<UQRSurvivalComponent>();
		if (Vitals && Vitals->bIsDead) continue;
		if (!bRaiders || D < Best)
		{
			Best = D;
			Danger = *It;
			bRaiders = true;
		}
	}
	if (!Danger)
	{
		LastDanger.Reset();
		return false;
	}
	if (!QRDogWarn::ShouldWarn(LastDanger.Get() == Danger, Now, LastWarnAt)) return false;
	LastDanger = Danger;
	LastWarnAt = Now;
	PointUntil = Now + 3.0;

	const FVector ToDanger = Danger->GetActorLocation() - Nose;
	SetActorRotation(FRotator(0.0, ToDanger.Rotation().Yaw, 0.0));
	Voice(EVoice::Warn);
	UE_LOG(LogTemp, Log, TEXT("[QRDog] warned of %s at %.0f m"), *Danger->GetName(), Best / 100.0);
	// Out of earshot, nobody hears it growl.
	if (!With || FVector::Dist(Nose, With->GetActorLocation()) > 6000.0) return true;
	const FVector Ahead = With->GetActorForwardVector();
	const FVector FromThem = Danger->GetActorLocation() - With->GetActorLocation();
	static const TCHAR* const Sides[] = { TEXT("ahead of you"), TEXT("to your right"),
		TEXT("behind you"), TEXT("to your left") };
	const int32 Side = QRDogWarn::Side(Ahead.X, Ahead.Y, FromThem.X, FromThem.Y);
	Tell(With, FText::FromString(FString::Printf(TEXT("%s growls at %s %s, about %d m."), *DogName,
		bRaiders ? TEXT("people") : TEXT("something"), Sides[Side],
		FMath::Max(5, FMath::RoundToInt(float(FromThem.Size2D()) / 500.0f) * 5))));
	return true;
}

// ── Defending ──────────────────────────────────────────────────

double AQRWildlife_ColonyDog::RankOf(const AActor& Who, const FVector& Ground, const AQRCharacter* With, double Now) const
{
	const AQRWildlifeBase* Beast = Cast<AQRWildlifeBase>(&Who);
	if (QRDogLocal::IsSpent(Who) || QRDogLocal::IsOurs(Who) || (Beast && Beast->IsConcealed())) return 0.0;
	if (!Beast && !Who.FindComponentByClass<UQRRaidPartyAI>()) return 0.0;
	if (&Who == Shunned.Get() && QRDogFight::Shuns(Now - ShunnedAt, FVector::Dist2D(Who.GetActorLocation(), ShunnedFrom))) return 0.0;
	QRDogFight::FFoe F;
	F.bRaider = !Beast;
	F.MassKg = Beast ? Beast->MassKg : 70.0;
	F.FromGround = FVector::Dist2D(Who.GetActorLocation(), Ground);
	F.FromDog = FVector::Dist2D(Who.GetActorLocation(), GetActorLocation());
	F.bHurtPerson = With && With->HurtLately(QRDogFight::GrudgeSeconds) == &Who;
	F.bHurtDog = BittenBy.Get() == &Who && Now - BittenAt < QRDogFight::GrudgeSeconds;
	if (!F.bHurtPerson && QRDogLocal::RunsAway(Who)) return 0.0;
	return QRDogFight::Rank(F);
}

AActor* AQRWildlife_ColonyDog::PickFoe(const FVector& Ground, const AQRCharacter* With, double Now) const
{
	AActor* Best = Foe.Get();
	double Top = Best ? RankOf(*Best, Ground, With, Now) + QRDogFight::HoldOn : 0.0;
	const auto Weigh = [&](AActor* Who)
	{
		if (!Who || Who == Best) return;
		const double Rank = RankOf(*Who, Ground, With, Now);
		if (Rank <= Top) return;
		Top = Rank;
		Best = Who;
	};
	if (With) Weigh(With->HurtLately(QRDogFight::GrudgeSeconds));
	Weigh(BittenBy.Get());
	for (TActorIterator<AQRWildlifeBase> It(GetWorld()); It; ++It)
	{
		if (It->BehaviorRole != EQRWildlifeBehaviorRole::Predator || It->IsDead() || It->IsDormant()) continue;
		const double Away = FVector::Dist2D(It->GetActorLocation(), Ground);
		if (Away > QRDogFight::GuardCm) continue;
		// Beside its person it leaves a hunter alone that has noticed nobody.
		if (QRDogLocal::IsAfterUs(**It) || (bStays && Away <= QRDogFight::PostCm)) Weigh(*It);
	}
	if (const UQRDefenceDirector* Plan = UQRDefenceDirector::Get(this))
		Weigh(Plan->NearestRaider(Ground, float(QRDogFight::GuardCm)));
	return Best;
}

void AQRWildlife_ColonyDog::LetGo(AQRWildlifeAIController& AI)
{
	Foe.Reset();
	NextMove = 0.0;
	if (AI.GetMoveStatus() != EPathFollowingStatus::Idle) AI.StopMovement();
}

bool AQRWildlife_ColonyDog::Fight(AQRWildlifeAIController& AI, const FVector& Ground, const AQRCharacter* With, double Now)
{
	const bool bBefore = bFallsBack;
	bFallsBack = QRDogFight::FallsBack(bFallsBack, GetHealthPercent());
	if (AActor* Enemy = Foe.Get())
	{
		const double FromDog = FVector::Dist2D(Enemy->GetActorLocation(), GetActorLocation());
		const bool bNoBite = Now - BitAt > QRDogFight::GiveUpSeconds;
		if (bFallsBack || QRDogLocal::IsSpent(*Enemy) || QRDogFight::LetsGo(FVector::Dist2D(Enemy->GetActorLocation(), Ground),
			Now - BitAt, QRDogLocal::RunsAway(*Enemy), FromDog))
		{
			if (bNoBite)
			{
				Shunned = Enemy;
				ShunnedAt = Now;
				ShunnedFrom = Enemy->GetActorLocation();
			}
			LetGo(AI);
			if (bFallsBack && !bBefore) Say(TEXT(" is badly hurt and falls back."));
		}
	}
	if (!bFallsBack && Now >= NextLook && Now >= HeelUntil)
	{
		NextLook = Now + 0.5;
		AActor* Worse = PickFoe(Ground, With, Now);
		if (Worse && Worse != Foe.Get())
		{
			Foe = Worse;
			BitAt = Now;
			NextMove = 0.0;
			Voice(EVoice::Charge);
			const AQRWildlifeBase* Beast = Cast<AQRWildlifeBase>(Worse);
			if (Now >= NextWord && Worse != Shunned.Get()) Say(Beast ? TEXT(" goes for the ") + Beast->SpeciesDisplayName.ToString() + TEXT(".") : FString(TEXT(" goes for a raider.")));
			NextWord = Now + 6.0;
			UE_LOG(LogTemp, Log, TEXT("[QRDog] goes for %s"), *Worse->GetName());
		}
	}
	AActor* Enemy = Foe.Get();
	if (!Enemy) return false;

	const FVector Here = GetActorLocation();
	const FVector There = Enemy->GetActorLocation();
	const ACharacter* Other = Cast<ACharacter>(Enemy);
	const UCapsuleComponent* Theirs = Other ? Other->GetCapsuleComponent() : nullptr;
	const double Wide = Theirs ? Theirs->GetScaledCapsuleRadius() : 40.0;
	const double Tall = Theirs ? Theirs->GetScaledCapsuleHalfHeight() : 90.0;
	if (FVector::Dist2D(Here, There) <= QRDogFight::BiteCm + Wide && FMath::Abs(Here.Z - There.Z) <= Tall + 90.0
		&& AI.LineOfSightTo(Enemy))
	{
		if (AI.GetMoveStatus() != EPathFollowingStatus::Idle) AI.StopMovement();
		SetAIState(EQRWildlifeAIState::Attacking);
		SetActorRotation(FRotator(0.0, (There - Here).Rotation().Yaw, 0.0));
		if (Now >= NextBite)
		{
			NextBite = Now + QRDogFight::BiteEvery;
			BitAt = Now;
			Bite(*Enemy);
		}
		return true;
	}
	SetAIState(EQRWildlifeAIState::Charging);
	if (Now < NextMove || !GetCharacterMovement()->IsMovingOnGround()) return true;
	NextMove = Now + 0.4;
	if (AI.GetMoveStatus() == EPathFollowingStatus::Moving && FVector::DistSquared(There, LastGoal) < 100.0 * 100.0) return true;
	LastGoal = There;
	// Body to body, with a hand's breadth to spare.
	const double Stop = Wide + GetCapsuleComponent()->GetScaledCapsuleRadius() + 25.0;
	if (AI.MoveToActor(Enemy, float(Stop), false, true, false, nullptr, true) == EPathFollowingRequestResult::Failed)
		ShortStep(AI, There, Stop);
	return true;
}

void AQRWildlife_ColonyDog::Bite(AActor& Enemy)
{
	// The pack has no bite clip: a short leap at them reads as one.
	const FVector To = (Enemy.GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	LaunchCharacter(To * 230.0 + FVector(0.0, 0.0, 150.0), true, true);
	if (AQRWildlifeBase* Beast = Cast<AQRWildlifeBase>(&Enemy))
	{
		if (Beast->MassKg <= QRDogFight::HangsOnKg) Beast->Slow(0.7f, 1.6f);
		Beast->TakeDamage_Wildlife(float(QRDogFight::BiteDamage), this);
	}
	else if (UQRSurvivalComponent* Vitals = Enemy.FindComponentByClass<UQRSurvivalComponent>())
	{
		Vitals->ApplyDamage(float(QRDogFight::BiteDamage), EQRInjuryType::Bleeding, this);
	}
}

float AQRWildlife_ColonyDog::HurtFrom(const AActor* Causer, float Amount) const
{
	if (!bFollowHost) return Amount;
	if (bDown) return 0.0f;   // everybody lets go of it
	const APawn* Who = Cast<APawn>(Causer);
	return Who && Who->IsPlayerControlled() ? Amount * float(QRDogFight::StrayBlowShare) : Amount;
}

bool AQRWildlife_ColonyDog::GoesDown(AActor* Causer)
{
	if (!bFollowHost) return false;
	CurrentHealth = 1.0f;
	if (bDown) return true;
	bDown = true;
	DownFor = QRDogFight::DownHours;
	if (AQRWildlifeAIController* AI = Cast<AQRWildlifeAIController>(GetController())) Rest(*AI);
	LieDown(true);
	ForceNetUpdate();
	const FString Where = IsValid(Ward) ? QRDogLocal::Off(Ward->GetActorLocation(), GetActorLocation(), 30.0) : FString();
	Say(TEXT(" is down") + (Where.IsEmpty() ? FString() : TEXT(", ") + Where) + TEXT(". A bandage gets it up again. So does a quarter of a day's rest."));
	UE_LOG(LogTemp, Log, TEXT("[QRDog] knocked down by %s"), *GetNameSafe(Causer));
	return true;
}

void AQRWildlife_ColonyDog::GetUp(double Share)
{
	if (!bDown) return;
	bDown = false;
	DownFor = 0.0;
	CurrentHealth = FMath::Max(CurrentHealth, float(MaxHealth * Share));
	bFallsBack = true;   // until it has its strength back
	LieDown(false);
	ForceNetUpdate();
}

void AQRWildlife_ColonyDog::OnRep_Down()
{
	if (HasActorBegunPlay()) LieDown(bDown);
}

// On its side, where it fell. People step over it.
void AQRWildlife_ColonyDog::LieDown(bool bLie)
{
	if (bLie == bLying) return;
	bLying = bLie;
	USkeletalMeshComponent* Skin = GetMesh() && GetMesh()->GetSkeletalMeshAsset() ? GetMesh() : nullptr;
	USceneComponent* Shown = Skin ? static_cast<USceneComponent*>(Skin) : static_cast<USceneComponent*>(FallbackMesh.Get());
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, bLie ? ECR_Ignore : ECR_Block);
	if (!Shown) return;
	if (!bLie)
	{
		Shown->SetRelativeTransform(Upright);
		if (Skin) Skin->SetPlayRate(1.0f);
		LastPlayedAnim.Reset();
		return;
	}
	Upright = Shown->GetRelativeTransform();
	const double Tall = BodyHeightMeters * 100.0;
	FTransform Flat = Upright;
	Flat.SetRotation(FQuat(FVector::ForwardVector, FMath::DegreesToRadians(84.0)) * Upright.GetRotation());
	// Tipped over its feet it would lie beside its own capsule, half sunk in.
	if (Skin) Flat.SetLocation(Upright.GetLocation() + FVector(0.0, Tall * 0.45, Tall * 0.2));
	Shown->SetRelativeTransform(Flat);
	if (Skin)
	{
		if (UAnimSequence* Still = IdleAnim.Get()) Skin->PlayAnimation(Still, true);
		Skin->SetPlayRate(0.15f);   // it breathes
	}
}

// ── People ─────────────────────────────────────────────────────

void AQRWildlife_ColonyDog::Say(const FString& What) const
{
	if (IsValid(Ward)) Ward->NotifyHUD(FText::FromString(DogName + What), EQRNote::Plain);
}

FText AQRWildlife_ColonyDog::InteractName() const
{
	return DogName.IsEmpty() ? Super::InteractName() : FText::GetEmpty();   // it stands in the prompt
}

AQRWildlife_ColonyDog::EDeed AQRWildlife_ColonyDog::NextDeed(const AQRCharacter& By) const
{
	if (DogName.IsEmpty() || IsDead()) return EDeed::Nothing;
	if (bDown) return By.Inventory && By.Inventory->HasItem(QRDogLocal::Bandage, 1) ? EDeed::Tend : EDeed::NoBandage;
	if (GetHealthPercent() < 0.95f)
	{
		const UQRItemInstance* Held = QRDogLocal::HeldBy(By);
		if (QRDogLocal::IsTreat(Held)) return EDeed::Treat;
		if (Held && Held->Definition->ItemId == QRDogLocal::Bandage) return EDeed::Dress;
	}
	if (By.bIsCrouched) return EDeed::Pet;
	return Ward.Get() == &By && !bStays ? EDeed::Stay : EDeed::Call;
}

bool AQRWildlife_ColonyDog::CanInteract_Implementation(AQRCharacter* By) const
{
	const EDeed What = By ? NextDeed(*By) : EDeed::Nothing;
	return What != EDeed::Nothing && What != EDeed::NoBandage;
}

FText AQRWildlife_ColonyDog::GetInteractPrompt_Implementation(AQRCharacter* By) const
{
	FString Line;
	const int32 Health = FMath::RoundToInt32(GetHealthPercent() * 100.0f);
	switch (By ? NextDeed(*By) : EDeed::Nothing)
	{
	case EDeed::Tend:      Line = FString::Printf(TEXT("Bandage %s"), *DogName); break;
	case EDeed::NoBandage: Line = FString::Printf(TEXT("%s can't get up. A bandage would help."), *DogName); break;
	case EDeed::Treat:     Line = FString::Printf(TEXT("Feed %s  (health %d%%)"), *DogName, Health); break;
	case EDeed::Dress:     Line = FString::Printf(TEXT("Bandage %s  (health %d%%)"), *DogName, Health); break;
	case EDeed::Pet:       Line = FString::Printf(TEXT("Pet %s"), *DogName); break;
	case EDeed::Stay:      Line = FString::Printf(TEXT("Tell %s to guard this spot"), *DogName); break;
	case EDeed::Call:      Line = FString::Printf(TEXT("Call %s to your side"), *DogName); break;
	default: break;
	}
	return FText::FromString(Line);
}

void AQRWildlife_ColonyDog::Interact_Implementation(AQRCharacter* By)
{
	if (!HasAuthority() || !By || !By->Inventory || !By->Survival || By->Survival->bIsDead) return;
	const double Now = GetWorld()->GetTimeSeconds();
	const auto Line = [this, By](const TCHAR* What) { By->NotifyHUD(FText::FromString(DogName + What), EQRNote::Plain); };
	switch (NextDeed(*By))
	{
	case EDeed::Tend:
		if (!By->Inventory->TryRemoveItem(QRDogLocal::Bandage, 1)) break;
		GetUp(QRDogFight::UpAgainAt);
		Line(TEXT(" is on its feet again. It needs rest before it can fight."));
		break;
	case EDeed::Treat:
	case EDeed::Dress:
	{
		UQRItemInstance* Held = By->Inventory->HandSlot;
		const bool bFood = QRDogLocal::IsTreat(Held);
		if (!By->Inventory->ConsumeInstance(Held, 1)) break;
		CurrentHealth = FMath::Min(MaxHealth, CurrentHealth + float(bFood ? QRDogFight::TreatHeals : QRDogFight::BandageHeals));
		HoldStillUntil = Now + 3.0;
		Line(bFood ? TEXT(" eats out of your hand.") : TEXT(" holds still for the bandage."));
		break;
	}
	case EDeed::Pet:
		HoldStillUntil = Now + 4.0;
		SetActorRotation(FRotator(0.0, (By->GetActorLocation() - GetActorLocation()).Rotation().Yaw, 0.0));
		Line(TEXT(" leans against your hand."));
		break;
	case EDeed::Stay:
		bStays = true;
		Post = GetActorLocation();
		Follow = {};
		Line(TEXT(" guards this spot. Whistle (H) or call it to take it along."));
		break;
	case EDeed::Call:
		Ward = By;
		bStays = false;
		Follow = {};
		HoldStillUntil = 0.0;
		Line(TEXT(" comes with you."));
		break;
	default:
		return;
	}
	ForceNetUpdate();
}

bool AQRWildlife_ColonyDog::Heed(AQRCharacter& By)
{
	UWorld* World = By.HasAuthority() ? By.GetWorld() : nullptr;
	if (!World) return false;
	for (TActorIterator<AQRWildlife_ColonyDog> It(World); It; ++It)
	{
		AQRWildlife_ColonyDog* Dog = *It;
		if (!Dog->bFollowHost || Dog->IsDead() || Dog->bDown || Dog->Ward.Get() != &By || Dog->GetDistanceTo(&By) > QRDogLocal::WhistleCm) continue;
		const bool bBusy = Dog->Foe.IsValid();
		if (!bBusy && !Dog->bStays) continue;
		if (AQRWildlifeAIController* AI = Cast<AQRWildlifeAIController>(Dog->GetController())) Dog->LetGo(*AI);
		// Off a fight it goes back to where it was; the next whistle fetches
		// it from its post.
		if (bBusy) Dog->HeelUntil = World->GetTimeSeconds() + QRDogFight::HeelSeconds;
		else
		{
			Dog->bStays = false;
			Dog->Follow = {};
		}
		Dog->Say(bBusy ? TEXT(" lets go and comes back.") : TEXT(" is coming."));
		Dog->ForceNetUpdate();
		return true;
	}
	return false;
}

bool AQRWildlife_ColonyDog::Describe(const UObject* WorldContext, FString& OutName, FString& OutKind, FString& OutLine)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const AQRGameMode* GM = World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!GM) return false;
	for (TActorIterator<AQRWildlife_ColonyDog> It(World); It; ++It)
	{
		const AQRWildlife_ColonyDog* Dog = *It;
		if (!Dog->bFollowHost || Dog->IsDead() || Dog->DogName.IsEmpty()) continue;
		OutName = Dog->DogName;
		OutKind = Dog->SpeciesDisplayName.ToString();
		FVector Camp;
		FString Where;
		if ((Dog->bStays || Dog->bDown) && GM->GetColonyAnchor(Camp)) Where = QRDogLocal::Off(Camp, Dog->GetActorLocation(), 40.0);
		Where = Where.IsEmpty() ? FString(TEXT("at the camp")) : Where + TEXT(" of the camp");
		const APlayerState* Player = World->GetNumPlayerControllers() > 1 && IsValid(Dog->Ward) ? Dog->Ward->GetPlayerState() : nullptr;
		OutLine = Dog->bDown ? TEXT("down, ") + Where + TEXT("    /    needs a bandage, or rest")
			: Dog->bStays ? TEXT("on guard ") + Where
			: Player ? TEXT("goes with ") + Player->GetPlayerName() : FString(TEXT("at your side"));
		const int32 Health = FMath::RoundToInt32(Dog->GetHealthPercent() * 20.0f) * 5;
		if (!Dog->bDown && Health < 95) OutLine += FString::Printf(TEXT("    /    health %d %%"), Health);
		return true;
	}
	return false;
}

// ── Saving ─────────────────────────────────────────────────────

void AQRWildlife_ColonyDog::Capture(UWorld* World, FQRDogSaveData& Out)
{
	Out = FQRDogSaveData();
	if (!World) return;
	for (TActorIterator<AQRWildlife_ColonyDog> It(World); It; ++It)
	{
		if (!It->bFollowHost || It->IsDead()) continue;
		Out.Name = It->DogName;
		Out.Health = It->GetHealthPercent();
		Out.DownHours = It->bDown ? FMath::Max(0.01f, float(It->DownFor)) : 0.0f;
		Out.bStays = It->bStays;
		Out.Place = It->bStays && !It->bDown ? It->Post : It->GetActorLocation();
		Out.Post = It->bStays ? It->Post : FVector::ZeroVector;
		Out.Yaw = float(It->GetActorRotation().Yaw);
		return;
	}
}

// After AQRGameMode::EnsureColonyDog has put it beside the host. A guest's
// dog goes with the host again until the guest calls it.
void AQRWildlife_ColonyDog::Restore(UWorld* World, const FQRDogSaveData& In)
{
	if (!World || In.Name.IsEmpty()) return;   // an older save
	for (TActorIterator<AQRWildlife_ColonyDog> It(World); It; ++It)
	{
		AQRWildlife_ColonyDog* Dog = *It;
		if (!Dog->bFollowHost || Dog->IsDead()) continue;
		Dog->DogName = In.Name;
		Dog->CurrentHealth = FMath::Clamp(In.Health, 0.01f, 1.0f) * Dog->MaxHealth;
		Dog->bFallsBack = QRDogFight::FallsBack(false, In.Health);
		Dog->bStays = In.bStays;
		Dog->LastHour = -1.0;
		if (In.bStays || In.DownHours > 0.0f)
		{
			Dog->SetActorLocationAndRotation(In.Place, FRotator(0.0, In.Yaw, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
			Dog->Post = In.Post.IsZero() ? In.Place : In.Post;
		}
		if (In.DownHours > 0.0f && !Dog->bDown)
		{
			Dog->bDown = true;
			Dog->DownFor = In.DownHours;
			Dog->LieDown(true);
		}
		else if (In.DownHours <= 0.0f && Dog->bDown)
		{
			// Knocked down after this save was made.
			Dog->bDown = false;
			Dog->DownFor = 0;
			Dog->LieDown(false);
		}
		return;
	}
}
