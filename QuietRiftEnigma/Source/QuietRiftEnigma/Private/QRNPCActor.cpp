#include "QRNPCActor.h"
#include "QRWorkdayRules.h"
#include "QRMeshFacing.h"
#include "QRDialogueComponent.h"
#include "QRFactionComponent.h"
#include "QRNPCBrainComponent.h"
#include "QRCivilianReactionComponent.h"
#include "QRSurvivalComponent.h"
#include "QRRaidPartyAI.h"
#include "QRFactionCamp.h"
#include "QRCampSimComponent.h"
#include "QRMissionDirector.h"
#include "QRHaulerComponent.h"
#include "QRArrowEffects.h"
#include "QRArmoryRules.h"
#include "QRWorldItem.h"
#include "QRItemDefinition.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NavigationInvokerComponent.h"
#include "EngineUtils.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Animation/AnimSequence.h"
#include "Engine/DamageEvents.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

AQRNPCActor::AQRNPCActor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	CapsuleComp = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Capsule"));
	SetRootComponent(CapsuleComp);
	CapsuleComp->InitCapsuleSize(40.0f, 90.0f);
	CapsuleComp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	CapsuleComp->SetCollisionProfileName(TEXT("Pawn"));
	// The stock Pawn profile IGNORES the Visibility trace, and the F-key
	// interact trace is Visibility + QRInteract -- so no villager could
	// ever be focused, talked to or recruited. Answer QRInteract
	// (ECC_GameTraceChannel1, AQRHarvestableBase::InteractTraceChannel)
	// only, so Visibility line-of-sight checks are unchanged.
	CapsuleComp->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Block);

	MeshComp = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	MeshComp->SetupAttachment(CapsuleComp);
	MeshComp->SetRelativeLocation(FVector(0, 0, -90.0f));
	MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Dialogue = CreateDefaultSubobject<UQRDialogueComponent>(TEXT("Dialogue"));
	Faction  = CreateDefaultSubobject<UQRFactionComponent>(TEXT("Faction"));
	Brain    = CreateDefaultSubobject<UQRNPCBrainComponent>(TEXT("Brain"));
	Reaction = CreateDefaultSubobject<UQRCivilianReactionComponent>(TEXT("Reaction"));
	Survival = CreateDefaultSubobject<UQRSurvivalComponent>(TEXT("Survival"));

	// Runtime-nav invoker so villagers get nav tiles wherever they live
	// (the editor-built navmesh never covers the play area — the world
	// populates at runtime, 25 km from the origin).
	NavInvoker = CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("NavInvoker"));
	NavInvoker->SetGenerationRadii(5000.0f, 6500.0f);
	// NPCs use Survival as a pure health pool — no self-feeding loop
	// exists yet, so metabolic drains would silently starve the whole
	// village over a long session.
	Survival->HungerDrainPerSecond  = 0.0f;
	Survival->ThirstDrainPerSecond  = 0.0f;
	Survival->FatigueDrainPerSecond = 0.0f;
	// Wounds close slowly by themselves; the medic is the quick way (2026-12-22).
	// A colonist asleep in a bunk mends faster (AQRNPCColonist::PassHours).
	Survival->HealthRegenPerSecond = QRWorkday::MendPerDay(false) / 1200.0f;

	DisplayName = FText::FromString(TEXT("Survivor"));
}


void AQRNPCActor::BeginPlay()
{
	// Resolve the default skeletal mesh BEFORE Super::BeginPlay so the
	// brain's BeginPlay (which looks up the SMC and starts the idle
	// animation) sees the mesh already assigned. Otherwise the brain
	// would force single-node mode on an empty mesh and the first frame
	// after BeginPlay would T-pose until Tick caught up.
	if (MeshComp && !MeshComp->GetSkeletalMeshAsset() && !DefaultSkeletalMesh.IsNull())
	{
		if (USkeletalMesh* Mesh = DefaultSkeletalMesh.LoadSynchronous())
		{
			MeshComp->SetSkeletalMesh(Mesh);
		}
	}

	// The look (2026-12-18). A Blueprint body, a designer's
	// DefaultSkeletalMesh or a pilot look (Bram) is "authored" and kept;
	// everyone else is a survivor dressed in the photoreal kit. Body type
	// and seed persist (save v14); the uniform follows the job.
	if (HasAuthority())
	{
		const USkeletalMesh* Current = MeshComp ? MeshComp->GetSkeletalMeshAsset() : nullptr;
		const bool bAuthoredBody = Current && !QRAppearance::IsFallbackMannequin(Current);
		if (!Appearance.IsSet()) Appearance = MakeDefaultAppearance();
		if (Appearance.Seed == 0) Appearance.Seed = 1;
		Appearance.Preset = bAuthoredBody ? QRAppearance::AuthoredPreset() : QRAppearance::SurvivorPreset();
		Appearance.Uniform = ComputeUniform();
	}

	// Fallback body (S4-P1). Raiders, save-restored colonists and the
	// runtime village had no mesh: the appearance script only edits CDOs
	// in editor memory, and the old village stamp pointed at
	// /Game/Characters/..., which this project doesn't have. The
	// mannequins live in the ControlRig pack, with matching anims. When
	// the person is dressed this body stays as the hidden animation
	// leader the outfit follows.
	if (MeshComp && !MeshComp->GetSkeletalMeshAsset())
	{
		if (USkeletalMesh* Body = QRAppearance::LoadLeaderBody(Appearance.BodyType, GetWorld()))
		{
			MeshComp->SetSkeletalMesh(Body);
		}
	}
	// A class-default mannequin of the other body type: swap it now, so
	// the brain starts its idle on the final body.
	EnsureLeaderBody();
	// Face the body down the actor's +X. The movement code turns the actor
	// toward travel, but the UE mannequin is authored looking down +Y, so a
	// zero mesh yaw walked every villager and raider sideways.
	if (MeshComp) QRMeshFacing::Apply(MeshComp, MeshComp->GetRelativeRotation().Yaw);
	// Locomotion fallback on the same skeleton (only these three are in
	// the repo; death/attack stay empty -- the pose-freeze covers death).
	if (Brain)
	{
		auto Fallback = [](TSoftObjectPtr<UAnimSequence>& Slot, const TCHAR* Path)
		{
			if (Slot.IsNull()) Slot = TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(Path));
		};
		Fallback(Brain->IdleAnim, TEXT("/Game/ControlRig/Characters/Mannequins/Animations/Manny/MM_Idle.MM_Idle"));
		Fallback(Brain->WalkAnim, TEXT("/Game/ControlRig/Characters/Mannequins/Animations/Manny/MM_Walk_Fwd.MM_Walk_Fwd"));
		Fallback(Brain->RunAnim,  TEXT("/Game/ControlRig/Characters/Mannequins/Animations/Manny/MM_Run_Fwd.MM_Run_Fwd"));
	}
	Super::BeginPlay();

	if (Survival)
	{
		Survival->OnDeath.AddDynamic(this, &AQRNPCActor::HandleDied);
	}

	RefreshOutfit();
}


void AQRNPCActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRNPCActor, Appearance);
}


FQRNPCAppearance AQRNPCActor::MakeDefaultAppearance() const
{
	FQRNPCAppearance Look;
	Look.Preset   = QRAppearance::SurvivorPreset();
	Look.BodyType = EQRBodyType::Masculine;
	Look.Seed     = QRAppearance::SeedForName(GetName() + DisplayName.ToString());
	return Look;
}


EQRNPCUniform AQRNPCActor::ComputeUniform() const
{
	// A raid party member keeps the raider kit it was spawned with.
	return Appearance.Uniform == EQRNPCUniform::Raider ? EQRNPCUniform::Raider : EQRNPCUniform::Civilian;
}


void AQRNPCActor::SetAppearance(const FQRNPCAppearance& NewLook)
{
	if (!HasAuthority()) return;
	Appearance = NewLook;
	if (Appearance.Seed == 0) Appearance.Seed = 1;
	// Before BeginPlay the look is only recorded; BeginPlay settles the
	// preset from the body and dresses.
	if (HasActorBegunPlay()) RefreshOutfit();
}


void AQRNPCActor::RefreshUniform()
{
	if (!HasAuthority() || !HasActorBegunPlay() || !Appearance.IsSet()) return;
	if (Survival && Survival->bIsDead) return;   // a corpse keeps its clothes
	const EQRNPCUniform Want = ComputeUniform();
	if (Want == Appearance.Uniform) return;
	Appearance.Uniform = Want;
	RefreshOutfit();
}


void AQRNPCActor::OnRep_Appearance()
{
	// The first replication arrives before BeginPlay, which dresses.
	if (HasActorBegunPlay()) RefreshOutfit();
}


void AQRNPCActor::EnsureLeaderBody()
{
	if (!MeshComp) return;
	USkeletalMesh* Current = MeshComp->GetSkeletalMeshAsset();
	if (!QRAppearance::IsFallbackMannequin(Current)) return;
	USkeletalMesh* Want = QRAppearance::LoadLeaderBody(Appearance.BodyType, GetWorld());
	if (!Want || Want == Current) return;
	// Another pack's mannequin copy can be its own skeleton asset, and
	// clips assigned for it would not play on ours: keep it as leader
	// (the outfit only needs the bone names).
	if (Current && Want->GetSkeleton() != Current->GetSkeleton()) return;
	MeshComp->SetSkeletalMesh(Want);
	QRMeshFacing::Apply(MeshComp, MeshComp->GetRelativeRotation().Yaw);
	// The swap re-initialises the single-node player; restart the clip.
	if (Brain) Brain->RefreshAnimation();
}


void AQRNPCActor::RefreshOutfit()
{
	if (!MeshComp) return;
	EnsureLeaderBody();

	// Never over an authored body this machine actually has (a client
	// applies Bram's pilot body even when a dedicated server did not).
	const bool bWant = bUseModularAppearance
		&& Appearance.Preset == QRAppearance::SurvivorPreset()
		&& QRAppearance::IsFallbackMannequin(MeshComp->GetSkeletalMeshAsset())
		&& GetNetMode() != NM_DedicatedServer;
	if (bWant && bDressed && DressedAppearance == Appearance) return;

	ClearOutfit();
	if (!bWant) return;

	TArray<TObjectPtr<UPrimitiveComponent>> Parts;
	if (!QRAppearance::DressNPC(this, Appearance, Parts))
	{
		// Still on the mannequin: give a raider its red tell.
		if (Appearance.Uniform == EQRNPCUniform::Raider)
		{
			ApplyHostileTint(FLinearColor(0.55f, 0.06f, 0.04f));
		}
		return;
	}
	OutfitParts = MoveTemp(Parts);
	bDressed = true;
	DressedAppearance = Appearance;

	// The mannequin becomes the invisible animation leader. Hidden
	// skeletal meshes stop refreshing bones by default, which would
	// freeze every follower, and LOD 0 keeps every bone they read.
	SavedLeaderTickOption = static_cast<uint8>(MeshComp->VisibilityBasedAnimTickOption);
	MeshComp->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	MeshComp->SetForcedLOD(1);
	MeshComp->SetVisibility(false, /*bPropagateToChildren*/ false);

	UE_LOG(LogTemp, Log, TEXT("[QRCast] %s dressed as %s (%s, seed %d, %d pieces)"),
		*DisplayName.ToString(), *UEnum::GetDisplayValueAsText(Appearance.Uniform).ToString(),
		Appearance.BodyType == EQRBodyType::Feminine ? TEXT("feminine") : TEXT("masculine"),
		Appearance.Seed, OutfitParts.Num());
}


void AQRNPCActor::ClearOutfit()
{
	for (UPrimitiveComponent* Part : OutfitParts)
	{
		if (Part) Part->DestroyComponent();
	}
	OutfitParts.Reset();
	if (bDressed && MeshComp)
	{
		MeshComp->SetVisibility(true, /*bPropagateToChildren*/ false);
		MeshComp->SetForcedLOD(0);
		MeshComp->VisibilityBasedAnimTickOption =
			static_cast<EVisibilityBasedAnimTickOption>(SavedLeaderTickOption);
	}
	bDressed = false;
	DressedAppearance = FQRNPCAppearance();
}

float AQRNPCActor::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent,
	AController* EventInstigator, AActor* DamageCauser)
{
	const float Applied = Super::TakeDamage(DamageAmount, DamageEvent,
		EventInstigator, DamageCauser);
	if (HasAuthority() && Survival && DamageAmount > 0.0f)
	{
		// Whoever did it is paid when this ends a mission.
		const FQRMissionDoer Credit(EventInstigator && EventInstigator->GetPawn() ? static_cast<AActor*>(EventInstigator->GetPawn()) : DamageCauser);
		// With the causer: a raider shot by the militia (or caught in a
		// blast) turns on whoever did it instead of marching on.
		Survival->ApplyDamage(DamageAmount, EQRInjuryType::None,
			DamageCauser ? DamageCauser : (EventInstigator ? EventInstigator->GetPawn() : nullptr));
	}
	return Applied;
}

void AQRNPCActor::DropBodyLoot()
{
	UWorld* W = GetWorld();
	const UQRRaidPartyAI* RaidAI = FindComponentByClass<UQRRaidPartyAI>();
	if (!W || !HasAuthority() || bBodyLootDropped || !RaidAI) return;
	bBodyLootDropped = true;

	const QRArmoryRules::FLoot Loot = QRArmoryRules::RaiderLoot(static_cast<int>(RaidAI->ExperienceTier),
		FMath::FRand(), FMath::FRand(), FMath::FRand(), FMath::FRand(), FMath::FRand(), FMath::FRand());

	// Spread the stacks around the body so each can be picked on its own.
	int32 Placed = 0;
	auto Drop = [this, W, &Placed](const char* Id, int32 Count) -> AQRWorldItem*
	{
		if (!Id || Count <= 0 || Placed >= QRArmoryRules::MaxBodyStacks) return nullptr;
		const float Angle = GetActorRotation().Yaw + 120.0f * static_cast<float>(Placed) + 40.0f;
		const FVector Offset = FRotator(0.0f, Angle, 0.0f).Vector() * 70.0f;
		AQRWorldItem* Item = UQRArrowEffects::DropOnGround(W, FName(ANSI_TO_TCHAR(Id)), Count,
			GetActorLocation() + Offset, this);
		if (Item) ++Placed;
		return Item;
	};

	if (AQRWorldItem* Carried = Drop(Loot.WeaponId, 1))
	{
		// Worn from use, and a gun keeps only the rounds left in it.
		const UQRItemDefinition* Def = UQRItemDefinition::FindById(Carried->ItemId);
		if (Def && Def->MaxDurability > 0.0f)
		{
			Carried->bHasInstanceState = true;
			Carried->Durability        = Def->MaxDurability * FMath::Clamp(Loot.WeaponCondition, 0.05f, 1.0f);
			Carried->LoadedRounds      = Loot.LoadedRounds;
		}
		else if (Loot.LoadedRounds >= 0)
		{
			Carried->bHasInstanceState = true;
			Carried->LoadedRounds      = Loot.LoadedRounds;
		}
		if (Loot.AmmoLoad) Carried->FittedParts.Add(FName(Loot.AmmoLoad));   // what is in its magazine
	}
	if (AQRWorldItem* Loose = Drop(Loot.AmmoId, Loot.AmmoCount); Loose && Loot.AmmoLoad)
	{
		Loose->bHasInstanceState = true;
		Loose->FittedParts.Add(FName(Loot.AmmoLoad));
	}
	Drop(Loot.ExtraId, Loot.ExtraCount);
}

void AQRNPCActor::ApplyHostileTint(const FLinearColor& Color)
{
	if (!MeshComp) return;
	// The mannequin material's colour parameter name can't be checked
	// outside the editor, so try the usual ones and say so when none of
	// them exist (then raiders stay grey -- report the log line).
	static const TCHAR* ParamNames[] = {
		TEXT("Tint"), TEXT("BaseColor"), TEXT("Color"), TEXT("Paint Tint"),
	};
	bool bAnyParam = false;
	for (int32 i = 0; i < MeshComp->GetNumMaterials(); ++i)
	{
		if (UMaterialInstanceDynamic* MID = MeshComp->CreateDynamicMaterialInstance(i))
		{
			for (const TCHAR* Name : ParamNames)
			{
				FLinearColor Existing;
				if (MID->GetVectorParameterValue(FHashedMaterialParameterInfo(FName(Name)), Existing))
				{
					bAnyParam = true;
				}
				MID->SetVectorParameterValue(FName(Name), Color);
			}
		}
	}
	if (!bAnyParam)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[QRNPC] ApplyHostileTint: none of Tint/BaseColor/Color/Paint Tint exist on %s's materials -- raiders will look like villagers"),
			*GetName());
	}
}

void AQRNPCActor::HandleDied()
{
	// Freeze every AI layer so the corpse stops wandering / raiding /
	// working. The colonist's own Tick (farm / guard / medic duties) and
	// a hauler kept running on the corpse for the despawn window: a dead
	// medic healed, a dead farmer planted (M3).
	if (Brain)    Brain->SetComponentTickEnabled(false);
	if (Reaction)
	{
		// A fighter's weapon kit goes back on the rack (S4-P6).
		Reaction->ReleaseArmoryKit();
		Reaction->SetComponentTickEnabled(false);
	}
	if (UQRHaulerComponent* Hauler = FindComponentByClass<UQRHaulerComponent>())
	{
		// Drop the real cargo here before this body despawns.
		Hauler->DropCargo();
		Hauler->SetComponentTickEnabled(false);
	}
	SetActorTickEnabled(false);
	if (UQRRaidPartyAI* RaidAI = FindComponentByClass<UQRRaidPartyAI>())
	{
		// Puts the FSM in Dead (every "is it alive" test saw a corpse as
		// Marching/Engage before -- M2) and reports the loss to the
		// source camp exactly once.
		RaidAI->NotifyOwnerDied();
	}
	DropBodyLoot();

	// KillTarget mission progress — directive missions can target a
	// faction, and NPC deaths previously reported nothing.
	if (Faction)
	{
		UQRMissionDirector::ReportSpeciesKilled(GetWorld(),
			Faction->FactionTag.GetTagName(), 1);
	}

	// Corpse: keep it targetable by the interact trace but stop it from
	// standing as an invisible pawn-blocking wall.
	if (CapsuleComp)
	{
		CapsuleComp->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		// Movement sweeps are queries too: QueryOnly alone still stopped
		// the player and villagers on a corpse for 30 s (M7).
		CapsuleComp->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	}

	// Death pose from the brain's authored slot; freeze the current pose
	// when no clip is assigned.
	if (MeshComp)
	{
		UAnimSequence* Death = (Brain ? Brain->DeathAnim.LoadSynchronous() : nullptr);
		if (Death)
		{
			MeshComp->PlayAnimation(Death, /*bLooping*/ false);
		}
		else
		{
			MeshComp->bPauseAnims = true;
		}
	}

	if (UWorld* W = GetWorld())
	{
		FTimerHandle H;
		W->GetTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (IsValid(this)) Destroy();
		}), FMath::Max(CorpseDespawnSeconds, 1.0f), false);
	}

	OnNPCDied();
}


AQRNPCSpawner::AQRNPCSpawner()
{
	PrimaryActorTick.bCanEverTick = false;
	NPCClass = AQRNPCActor::StaticClass();
}

void AQRNPCSpawner::BeginPlay()
{
	Super::BeginPlay();

	if (!HasAuthority() || !NPCClass) return;

	UWorld* W = GetWorld();
	if (!W) return;

	const FVector Center = GetActorLocation();

	for (int32 i = 0; i < NumToSpawn; ++i)
	{
		const float Angle = FMath::FRandRange(0.0f, 2.0f * PI);
		const float Dist  = FMath::FRandRange(0.0f, Radius);
		const FVector Loc = Center + FVector(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, 0);

		// Deferred: the name must be set before BeginPlay picks the
		// person's look from it.
		const FTransform Xf(GetActorRotation(), Loc);
		AQRNPCActor* NPC = W->SpawnActorDeferred<AQRNPCActor>(NPCClass, Xf, this, nullptr,
			ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!NPC) continue;
		if (DisplayNames.IsValidIndex(i))
		{
			NPC->DisplayName = DisplayNames[i];
			if (NPC->Dialogue) NPC->Dialogue->DefaultSpeakerName = DisplayNames[i];
		}
		NPC->FinishSpawning(Xf);
	}
}
