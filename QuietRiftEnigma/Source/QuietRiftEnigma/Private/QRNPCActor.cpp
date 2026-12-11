#include "QRNPCActor.h"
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
#include "Materials/MaterialInstanceDynamic.h"
#include "NavigationInvokerComponent.h"
#include "EngineUtils.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Animation/AnimSequence.h"
#include "Engine/DamageEvents.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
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

	// Fallback body (S4-P1). Raiders, save-restored colonists and the
	// runtime village had no mesh: the appearance script only edits CDOs
	// in editor memory, and the old village stamp pointed at
	// /Game/Characters/..., which this project doesn't have. The
	// mannequins live in the ControlRig pack, with matching anims.
	if (MeshComp && !MeshComp->GetSkeletalMeshAsset())
	{
		static const TCHAR* MeshPaths[] = {
			TEXT("/Game/ControlRig/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple"),
			TEXT("/Game/ControlRig/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"),
			TEXT("/Game/ControlRig/Characters/Mannequins/Meshes/SKM_Quinn.SKM_Quinn"),
			TEXT("/Game/ControlRig/Characters/Mannequins/Meshes/SKM_Manny.SKM_Manny"),
		};
		for (const TCHAR* P : MeshPaths)
		{
			if (USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, P, nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				MeshComp->SetSkeletalMesh(Mesh);
				break;
			}
		}
	}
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
}

float AQRNPCActor::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent,
	AController* EventInstigator, AActor* DamageCauser)
{
	const float Applied = Super::TakeDamage(DamageAmount, DamageEvent,
		EventInstigator, DamageCauser);
	if (HasAuthority() && Survival && DamageAmount > 0.0f)
	{
		Survival->ApplyDamage(DamageAmount);
	}
	return Applied;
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
		// Carried cargo goes back to its depot, not into the grave.
		Hauler->AbortRun();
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

		FActorSpawnParameters Params;
		Params.Owner = this;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		AQRNPCActor* NPC = W->SpawnActor<AQRNPCActor>(NPCClass, Loc, GetActorRotation(), Params);
		if (NPC && DisplayNames.IsValidIndex(i))
		{
			NPC->DisplayName = DisplayNames[i];
			if (NPC->Dialogue) NPC->Dialogue->DefaultSpeakerName = DisplayNames[i];
		}
	}
}
