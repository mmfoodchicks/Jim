#include "QRWildlifeBase.h"
#include "QRCarcassSite.h"
#include "QRCarcassBody.h"
#include "QRMountHusbandryComponent.h"
#include "QRHUD.h"
#include "Sound/SoundBase.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "QRWildlifeMotionSet.h"
#include "QRWildlifeEcology.h"
#include "QRLocomotion.h"
#include "QRMeshFacing.h"
#include "Wildlife/QRWildlife_TrenchDiggers.h"
#include "Misc/PackageName.h"
#include "QRFaunaPlacement.h"
#include "QRWildlifeAIController.h"
#include "QRWorldItem.h"
#include "QRItemDefinition.h"
#include "QRMissionDirector.h"
#include "NavigationInvokerComponent.h"
#include "UObject/ObjectKey.h"
#include "UObject/SoftObjectPath.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/DamageEvents.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Animation/AnimSequence.h"
#include "QRResearchComponent.h"
#include "AIController.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "TimerManager.h"

AQRWildlifeBase::AQRWildlifeBase()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AQRWildlifeAIController::StaticClass();

	// Placeholder visible body. The species classes don't assign a
	// SkeletalMesh, so without this a spawned animal is an invisible
	// capsule that can still bite the player ("died to nothing"). Attach
	// to the capsule root; sized + shown/hidden in SetupFallbackVisual.
	// Runtime-nav invoker — wildlife AI paths via NavMesh MoveToLocation,
	// which silently fails without runtime tiles (animals stand inert).
	NavInvoker = CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("NavInvoker"));
	NavInvoker->SetGenerationRadii(5000.0f, 6500.0f);
	// Starts inactive (2026-12-11): ~400-700 worldgen animals all
	// registering at spawn flooded the invoker-only navmesh. The wildlife
	// controller activates it near a player (SetNavInvokerActive).
	NavInvoker->bAutoActivate = false;

	FallbackMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FallbackMesh"));
	FallbackMesh->SetupAttachment(GetCapsuleComponent());
	FallbackMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FallbackMesh->SetCastShadow(true);

	// Walk on the ground under gravity and conform to terrain. Without
	// this an animal dropped on a slope would slide/float along a flat
	// plane instead of following the hill. Movement mode is set to walking
	// so CharacterMovement keeps the capsule glued to the floor every tick.
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->GravityScale            = 1.0f;
		Move->DefaultLandMovementMode = MOVE_Walking;
		Move->bConstrainToPlane       = false;
		Move->SetWalkableFloorAngle(50.0f);   // climb fairly steep terrain
		Move->bUseRVOAvoidance        = false;
		Move->bOrientRotationToMovement = true; // face travel direction
		Move->RotationRate            = FRotator(0.0f, 360.0f, 0.0f);
	}

	// Let the controller, not the spawn rotation, drive facing.
	bUseControllerRotationYaw = false;

	// Animation LOD. ACharacter defaults its mesh to AlwaysTickPose, so
	// every skinned animal in the world evaluated its pose every frame,
	// on screen or not -- ~1,500 worldgen animals took PIE to ~2 fps.
	// Off-screen animals now skip the pose, and distant ones update at a
	// reduced rate (URO). No gameplay reads bone transforms: hits land on
	// the capsule + the FallbackMesh hull.
	if (USkeletalMeshComponent* SMC = GetMesh())
	{
		SMC->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
		SMC->bEnableUpdateRateOptimizations = true;
	}

	VoiceSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(
		TEXT("/Game/Free_Sounds_Pack/cue/Creature_1-21_Cue.Creature_1-21_Cue")));

	// NOTE: the capsule's ECC_Visibility response is set in BeginPlay, NOT
	// here. Setting it in the constructor gets wiped when the component
	// registers and re-applies the "Pawn" collision profile, which is why
	// bullets were still passing through. See SetupHitCollision().
}

void AQRWildlifeBase::SetupHitCollision()
{
	// The player's weapon line-traces on ECC_Visibility. ACharacter
	// capsules use the "Pawn" profile, which IGNORES Visibility -- so
	// weapon traces fly straight through animals and hit whatever's
	// behind them. Force the capsule (and the visible body mesh) to BLOCK
	// Visibility so shots land and route through TakeDamage. Done in
	// BeginPlay so it survives the profile being applied at registration.
	if (UCapsuleComponent* Cap = GetCapsuleComponent())
	{
		Cap->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	}
	// Also make the body itself shootable so hits register on the whole
	// silhouette, not just the small centre capsule. This runs whether
	// the FallbackMesh is the VISIBLE placeholder OR an invisible
	// body-sized hitbox behind a skinned mesh (see SetupFallbackVisual)
	// -- gate on "has a mesh", NOT on visibility, or skinned species end
	// up with only the capsule catching traces and a long/low animal's
	// head, tail and flanks take no damage. Query-only (no physics)
	// keeps it out of movement/overlap logic while catching weapon
	// traces on ECC_Visibility.
	if (FallbackMesh && FallbackMesh->GetStaticMesh())
	{
		FallbackMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		FallbackMesh->SetCollisionObjectType(ECC_WorldDynamic);
		FallbackMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
		FallbackMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	}
}

void AQRWildlifeBase::SetupSkinnedBody()
{
	USkeletalMeshComponent* SMC = GetMesh();
	if (!SMC) return;

	// The old Python importer wrote transient native class defaults.
	// Load a saved set by species and validate it before changing any slot.
	if (!SMC->GetSkeletalMeshAsset() && !SMC->GetAnimClass() && DefaultBodyMesh.IsNull() &&
		IdleAnim.IsNull() && WalkAnim.IsNull() && RunAnim.IsNull() && DeathAnim.IsNull() && !SpeciesId.IsNone())
	{
		const FString Id = KindId().ToString();
		const FString Package = FString::Printf(TEXT("/Game/Meshes/WildlifeRigged/%s/DA_QR_%s"),*Id,*Id);
		if (FPackageName::IsValidLongPackageName(Package) && FPackageName::DoesPackageExist(Package))
		{
			const FString Path = Package + TEXT(".DA_QR_") + Id;
			auto* Set = LoadObject<UQRWildlifeMotionSet>(nullptr,*Path);
			if (Set && Set->Body && Set->Body->GetSkeleton())
			{
				auto Valid = [Set](const UAnimSequence* Clip)
				{
					return Clip && Clip->GetSkeleton() == Set->Body->GetSkeleton() && Clip->GetPlayLength()>0;
				};
				if (Valid(Set->Idle) && Valid(Set->Walk) && Valid(Set->Run) && Valid(Set->Death))
				{
					MotionSet = Set;
					DefaultBodyMesh = Set->Body.Get();
					IdleAnim = Set->Idle.Get();
					WalkAnim = Set->Walk.Get();
					RunAnim = Set->Run.Get();
					DeathAnim = Set->Death.Get();
					// Body alignment is handled below in ApplyBodySizing.
				}
			}
			if (!MotionSet) UE_LOG(LogTemp,Warning,TEXT("[QRmotion] Incomplete set for %s"),*Id);
		}
	}

	// Respect a designer-assigned mesh; only fill an empty slot.
	if (!SMC->GetSkeletalMeshAsset())
	{
		if (USkeletalMesh* Body = DefaultBodyMesh.LoadSynchronous())
		{
			SMC->SetSkeletalMesh(Body);
		}
	}
	if (!SMC->GetSkeletalMeshAsset()) return;   // still nothing -- placeholder path

	// Single-node anims only when the species ships an idle and no
	// designer AnimBP is in charge of the mesh.
	UAnimSequence* Idle = IdleAnim.LoadSynchronous();
	if (!Idle || SMC->GetAnimClass()) return;

	SMC->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	SMC->PlayAnimation(Idle, /*bLooping*/ true);
	LastPlayedAnim = Idle;

	GetWorldTimerManager().SetTimer(AnimSwapTimer, this,
		&AQRWildlifeBase::TickAnimSwap, 0.15f, /*bLoop*/ true);
}

void AQRWildlifeBase::TickAnimSwap()
{
	USkeletalMeshComponent* SMC = GetMesh();
	if (!SMC || bIsDead || IsDown()) return;

	// Gait from velocity against the facing, with hysteresis: a body that
	// slides backward while it turns plays its walk reversed instead of a
	// forward walk against its travel, and never runs backward.
	const bool bRunState = AIState == EQRWildlifeAIState::Fleeing ||
		AIState == EQRWildlifeAIState::Fleeing_Injured || AIState == EQRWildlifeAIState::Charging;
	QRLocomotion::FGaitInput Gait;
	const FVector Vel = GetVelocity();
	const FVector Fwd = GetActorForwardVector();
	Gait.VelX = Vel.X; Gait.VelY = Vel.Y;
	Gait.FwdX = Fwd.X; Gait.FwdY = Fwd.Y;
	Gait.WalkAt = WalkAnimSpeedThreshold;
	Gait.RunAt = RunAnimSpeedThreshold;
	Gait.bRunWhenMoving = bRunState;
	const QRLocomotion::FGaitPick Pick = QRLocomotion::PickGait(Gait, QRLocomotion::EGait(LastGait));
	LastGait = uint8(Pick.Gait);
	const bool bStill = Pick.Gait == QRLocomotion::EGait::Idle;
	const float Speed = float(Pick.Speed);
	UAnimSequence* Want = nullptr;
	// In the authored Shellmaw rig A_Run is the hinged snap. Its actual
	// locomotion is the shoving creep in A_Walk, even during pursuit.
	const bool bTrapdoor = MotionSet && KindId() == TEXT("PRD_SHELLMAW_AMBUSHER");
	const auto* Digger = Cast<AQRWildlife_TrenchDiggers>(this);
	const bool bDig = Digger && Digger->bIsTunneling;
	if (MotionSet && (bStill || bDig))
	{
		if (bDig || AIState == EQRWildlifeAIState::Attacking)
			Want = bTrapdoor ? MotionSet->Run.Get() : MotionSet->Pounce.Get();
		else if (AIState == EQRWildlifeAIState::Grazing) Want = MotionSet->Graze;
		else if (AIState == EQRWildlifeAIState::Drinking) Want = MotionSet->Drink;
		else if (AIState == EQRWildlifeAIState::Resting) Want = MotionSet->Rest;
		else if (AIState == EQRWildlifeAIState::Sleeping) Want = MotionSet->Sleep;
		else if (AIState == EQRWildlifeAIState::Scavenging) Want = MotionSet->Feed;
		if (Want && (Want->GetSkeleton()!=MotionSet->Body->GetSkeleton() || Want->GetPlayLength()<=0)) Want = nullptr;
	}
	if (!Want && !bTrapdoor && Pick.Gait == QRLocomotion::EGait::Run)
	{
		Want = RunAnim.LoadSynchronous();
	}
	if (!Want && !bStill)
	{
		Want = WalkAnim.LoadSynchronous();
	}
	if (!Want)
	{
		Want = IdleAnim.LoadSynchronous();
	}
	if (!Want) return;
	if (LastPlayedAnim.Get() != Want)
	{
		SMC->PlayAnimation(Want, /*bLooping*/ true);
		SMC->SetPlayRate(1.f);
		LastPlayedAnim = Want;
	}
	// A Digger can change from contact to tunneling on the same clip.
	const bool bLocoClip = Want == WalkAnim.Get() || Want == RunAnim.Get();
	const float Sign = Pick.bBackward && bLocoClip ? -1.f : 1.f;
	if (MotionSet && (MotionSet->Pounce == Want || (bTrapdoor && MotionSet->Run == Want)))
	{
		const float Period = bDig ? Digger->DigCycleSeconds : AttackIntervalSeconds;
		SMC->SetPlayRate(Want->GetPlayLength()/FMath::Max(.25f,Period));
	}
	else if (MotionSet && !bTrapdoor && (MotionSet->Walk == Want || MotionSet->Run == Want))
	{
		const float Nominal = MotionSet->Walk == Want ? MoveSpeedWalk :
			(AIState == EQRWildlifeAIState::Charging ? MoveSpeedCharge : MoveSpeedFlee);
		SMC->SetPlayRate(Sign * QRWildlifeEcology::GaitRate(Speed, Nominal, bJuvenile));
	}
	else
	{
		// Fab bodies (the colony dog) play at authored speed, reversed when
		// backing up.
		SMC->SetPlayRate(Sign);
	}
	if (QRMeshFacing::DebugEnabled())
	{
		const UEnum* States = StaticEnum<EQRWildlifeAIState>();
		QRMeshFacing::DrawDebug(this, SMC, Want->GetName(), SMC->GetPlayRate(),
			States ? States->GetNameStringByValue(int64(AIState)) : FString());
	}
}

void AQRWildlifeBase::ApplyBodySizing()
{
	const FQRFaunaCapsule Body = FQRFaunaCapsule::FromBody(BodyLengthMeters, BodyHeightMeters);
	const float HalfHeight = Body.HalfHeight;
	const float Radius = Body.Radius;
	const float HeightCm = HalfHeight * 2.0f;
	const float LengthCm = FMath::Max(BodyLengthMeters * 100.0f, 20.0f);

	// Auto crit zone. Default = the head (forward + up). Armoured-head
	// species put the weak point at the soft underbelly instead (lower,
	// slightly rear) so you have to flank them, not just aim for the face.
	if (bAutoCritFromBody)
	{
		if (bArmoredHead)
		{
			CritZoneCenterLocal = FVector(-LengthCm * 0.10f, 0.0f, -HeightCm * 0.28f);
			CritZoneRadiusCm = FMath::Max(HeightCm * 0.20f, 18.0f);
		}
		else
		{
			CritZoneCenterLocal = FVector(LengthCm * 0.42f, 0.0f, HeightCm * 0.30f);
			CritZoneRadiusCm = FMath::Max(HeightCm * 0.22f, 20.0f);
		}
	}

	UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (Capsule)
	{
		Capsule->SetCapsuleSize(Radius, HalfHeight);
	}

	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		// Bigger animals step over taller obstacles so they don't get
		// snagged on terrain bumps that are trivial relative to their size.
		Move->MaxStepHeight = FMath::Clamp(HeightCm * 0.25f, 45.0f, 400.0f);

		// Keep the *nav agent* footprint modest even for megafauna. The
		// project ships one default RecastNavMesh; a 2.5 m-radius agent would
		// have no matching nav data and the animal would never path. The
		// collision capsule above is still full size — only the pathfinding
		// footprint is capped so large animals keep moving.
		Move->NavAgentProps.AgentRadius = FMath::Min(Radius, 60.0f);
		Move->NavAgentProps.AgentHeight = FMath::Min(HeightCm, 200.0f);
	}

	USkeletalMeshComponent* MeshComp = GetMesh();
	if (!MeshComp || !MeshComp->GetSkeletalMeshAsset()) return;

	// ACharacter sets a default -90 deg yaw on GetMesh() for the Mannequin.
	// The Blender creatures are authored nose-forward (+X) and Fab animals
	// vary, so read the forward from the skeleton itself (falls back to
	// MeshYawFallback, 0 by default) rather than assume one axis.
	if (bAutoMeshFacing) QRMeshFacing::Apply(MeshComp, MeshYawFallback);
	else MeshComp->SetRelativeRotation(FRotator(0.f, MeshYawFallback, 0.f));
	MeshComp->SetRelativeLocation(FVector(0.0f, 0.0f, -HalfHeight));

	if (bAutoFitMeshToBody)
	{
		// Measure the mesh at unit scale, then rescale so its rendered
		// height matches BodyHeightMeters. The source FBX scale is then
		// irrelevant — the animal always shows at its canonical size.
		MeshComp->SetRelativeScale3D(FVector::OneVector);
		const FBoxSphereBounds B = MeshComp->CalcBounds(FTransform::Identity);
		const float MeshHeightCm = FMath::Max(B.BoxExtent.Z * 2.0f, 1.0f);
		const float Fit = HeightCm / MeshHeightCm;
		MeshComp->SetRelativeScale3D(FVector(Fit));
	}

	// Ground the mesh's ACTUAL bottom (not its pivot) to the capsule
	// bottom -- the static FallbackMesh path already does this, but the
	// skinned path skipped it, so any species whose skeletal pivot isn't
	// at its lowest vertex (a hip-pivoted Fab mesh like the German
	// Shepherd, or the hover-authored floaters) rendered above -- or sunk
	// into -- the ground even though the capsule is correctly grounded.
	// That mesh-vs-capsule offset is exactly the "animal floats, ignores
	// gravity" report. Skipped for canon floaters (bGroundBodyToFeet=false).
	if (bGroundBodyToFeet)
	{
		const FBoxSphereBounds GB = MeshComp->CalcBounds(MeshComp->GetRelativeTransform());
		const float MeshBottomZ = GB.Origin.Z - GB.BoxExtent.Z;
		MeshComp->AddLocalOffset(FVector(0.0f, 0.0f, -HalfHeight - MeshBottomZ));
	}

	// ACharacter cached the constructor's offset. Client-side smoothing
	// writes the cached one back every frame, so a co-op guest saw a body
	// with a measured facing walk sideways, at the wrong height.
	CacheInitialMeshOffset(MeshComp->GetRelativeLocation(), MeshComp->GetRelativeRotation());
}

namespace
{
	// SetupFallbackVisual's class-name mesh probe tries up to 12 asset
	// paths, and every spawned animal ran it again, failed loads included.
	// Cached per class (hit or miss) for the current world only, so a mesh
	// imported between PIE sessions is still picked up.
	struct FQRFallbackMeshProbeCache
	{
		TWeakObjectPtr<UWorld> World;
		TMap<FObjectKey, FSoftObjectPath> ByClass;   // empty path = no mesh
	};

	FQRFallbackMeshProbeCache& QRFallbackMeshProbeCache()
	{
		static FQRFallbackMeshProbeCache Cache;
		return Cache;
	}
}

void AQRWildlifeBase::SetupFallbackVisual()
{
	if (!FallbackMesh) return;

	// If a real skeletal mesh is the visible body, the placeholder isn't
	// shown -- but keep the FallbackMesh as an INVISIBLE, body-sized
	// collision hull. The rigged wildlife import uses
	// create_physics_asset=False, so a simple ECC_Visibility weapon trace
	// cannot hit the skeletal mesh at all; without this hull only the thin
	// vertical capsule is shootable and most shots on a horizontal animal
	// pass straight through (this is why animals took no damage).
	USkeletalMeshComponent* SkelComp = GetMesh();
	if (SkelComp && SkelComp->GetSkeletalMeshAsset())
	{
		if (UStaticMesh* Hull = LoadObject<UStaticMesh>(
				nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
		{
			const float LenM = FMath::Max(BodyLengthMeters, 0.2f);
			const float HtM  = FMath::Max(BodyHeightMeters, 0.2f);
			const float WidM = FMath::Max(LenM * 0.45f, 0.15f);
			FallbackMesh->SetStaticMesh(Hull);
			FallbackMesh->SetRelativeRotation(FRotator::ZeroRotator);
			FallbackMesh->SetRelativeLocation(FVector::ZeroVector);  // centred on capsule
			FallbackMesh->SetRelativeScale3D(FVector(LenM, WidM, HtM));
		}
		FallbackMesh->SetVisibility(false);
		FallbackMesh->SetHiddenInGame(true);   // invisible, still collides
		FallbackMesh->SetCastShadow(false);
		return;                                // SetupHitCollision arms the hull
	}

	const float HalfHeightCm = GetCapsuleComponent()
		? GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()
		: BodyHeightMeters * 50.0f;
	const float TargetHeightCm = FMath::Max(BodyHeightMeters * 100.0f, 20.0f);

	// 1) Try the real species mesh. Order of attempts:
	//      a. FallbackMeshPath override (designer-set on a BP),
	//      b. Auto-derived path from the C++ class name. Subclasses are
	//         named "AQRWildlife_<Species>"; the static-mesh assets shipped
	//         from the Blender generator under /Game/Meshes/wildlife/ are
	//         SM_ANM_<Species> (older naming) or SM_ANI_<Species> (newer).
	//      Auto-derivation means every species class that has a mesh on
	//      disk gets it without any per-subclass wiring.
	// LOAD_NoWarn keeps the log clean when a species' FBX hasn't been
	// baked yet -- we're probing several candidate paths by design and the
	// "first hit wins" pattern would otherwise spam Warning entries for
	// every miss on every wildlife spawn.
	const uint32 QuietLoadFlags = LOAD_NoWarn | LOAD_Quiet;
	UStaticMesh* RealMesh = nullptr;
	if (!FallbackMeshPath.IsEmpty())
	{
		RealMesh = LoadObject<UStaticMesh>(nullptr, *FallbackMeshPath, nullptr, QuietLoadFlags);
	}
	FQRFallbackMeshProbeCache& ProbeCache = QRFallbackMeshProbeCache();
	if (ProbeCache.World.Get() != GetWorld())
	{
		ProbeCache.World = GetWorld();
		ProbeCache.ByClass.Reset();
	}
	const FObjectKey ProbeKey(GetClass());
	bool bProbeCached = false;
	if (!RealMesh)
	{
		if (const FSoftObjectPath* Known = ProbeCache.ByClass.Find(ProbeKey))
		{
			bProbeCached = true;
			if (Known->IsValid())
			{
				RealMesh = Cast<UStaticMesh>(Known->TryLoad());
			}
		}
	}
	if (!RealMesh && !bProbeCached)
	{
		// An elite looks up its parent's mesh.
		const UClass* Named = GetClass();
		if (IsElite())
		{
			for (const UClass* C = Named; C; C = C->GetSuperClass())
			{
				const AQRWildlifeBase* Kind = Cast<AQRWildlifeBase>(C->GetDefaultObject());
				if (!Kind) break;
				if (Kind->SpeciesId == BodyOfSpecies) { Named = C; break; }
			}
		}
		FString ClassName = Named->GetName(); // e.g. "QRWildlife_AshbackBoar"
		const FString Prefix = TEXT("QRWildlife_");
		if (ClassName.StartsWith(Prefix))
		{
			// Species suffix in the class's CamelCase form (e.g.
			// "NestweaverDrifter") and its UPPER_SNAKE EntityId form
			// ("NESTWEAVER_DRIFTER"). The legacy generator wrote
			// CamelCase filenames (SM_ANM_AshbackBoar) while the v15 pass
			// writes the EntityId verbatim (SM_ANI_NESTWEAVER_DRIFTER), so
			// we probe both.
			const FString SpeciesCamel = ClassName.RightChop(Prefix.Len());
			FString SpeciesSnake;
			for (int32 i = 0; i < SpeciesCamel.Len(); ++i)
			{
				const TCHAR Ch = SpeciesCamel[i];
				if (i > 0 && FChar::IsUpper(Ch)) SpeciesSnake.AppendChar(TEXT('_'));
				SpeciesSnake.AppendChar(FChar::ToUpper(Ch));
			}

			// Import path varies by tool: UE auto-import mirrors the disk
			// folder ("wildlife", lowercase); qr_seed_items.py buckets to
			// "Wildlife" (capital). Probe both. Prefixes ANM/ANI/PRD and
			// both name casings round out the matrix.
			const TCHAR* Folders[] = { TEXT("wildlife"), TEXT("Wildlife") };
			const TCHAR* Prefixes[] = { TEXT("SM_ANM_"), TEXT("SM_ANI_"), TEXT("SM_PRD_") };
			const FString Names[] = { SpeciesCamel, SpeciesSnake };

			for (const TCHAR* Folder : Folders)
			{
				for (const TCHAR* Pfx : Prefixes)
				{
					for (const FString& Nm : Names)
					{
						const FString Asset = FString::Printf(TEXT("%s%s"), Pfx, *Nm);
						const FString Path = FString::Printf(
							TEXT("/Game/Meshes/%s/%s.%s"), Folder, *Asset, *Asset);
						RealMesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, QuietLoadFlags);
						if (RealMesh) break;
					}
					if (RealMesh) break;
				}
				if (RealMesh) break;
			}
		}
		ProbeCache.ByClass.Add(ProbeKey, RealMesh ? FSoftObjectPath(RealMesh) : FSoftObjectPath());
	}

	if (RealMesh)
	{
		FallbackMesh->SetStaticMesh(RealMesh);
		FallbackMesh->SetVisibility(true);

		// Measure at unit scale, then rescale so the rendered height
		// matches BodyHeightMeters (matches the auto-fit logic on the
		// skeletal-mesh path). Align the mesh's bottom to the capsule
		// bottom, regardless of where the source FBX's pivot landed.
		FallbackMesh->SetRelativeRotation(FRotator::ZeroRotator);
		FallbackMesh->SetRelativeScale3D(FVector::OneVector);
		FallbackMesh->SetRelativeLocation(FVector::ZeroVector);
		const FBoxSphereBounds B = FallbackMesh->CalcBounds(FTransform::Identity);
		const float MeshHeightCm = FMath::Max(B.BoxExtent.Z * 2.0f, 1.0f);
		const float Fit = TargetHeightCm / MeshHeightCm;
		FallbackMesh->SetRelativeScale3D(FVector(Fit));

		// After scaling, recompute bounds to figure out the mesh-bottom
		// offset from its pivot, then drop it so its feet sit at the
		// capsule bottom.
		const FBoxSphereBounds B2 = FallbackMesh->CalcBounds(FallbackMesh->GetRelativeTransform());
		const float MeshBottomZ = B2.Origin.Z - B2.BoxExtent.Z;
		FallbackMesh->AddLocalOffset(FVector(0.0f, 0.0f, -HalfHeightCm - MeshBottomZ));
		return;
	}

	// 2) No real mesh available — shape-code by behaviour role so even a
	//    placeholder reads clearly: Cube = predator, Cylinder = prey,
	//    Sphere = everything else.
	const TCHAR* ShapePath = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	switch (BehaviorRole)
	{
	case EQRWildlifeBehaviorRole::Predator:
		ShapePath = TEXT("/Engine/BasicShapes/Cube.Cube");
		break;
	case EQRWildlifeBehaviorRole::Prey:
		ShapePath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
		break;
	default:
		ShapePath = TEXT("/Engine/BasicShapes/Sphere.Sphere");
		break;
	}

	UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, ShapePath);
	if (!Shape)
	{
		Shape = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	}
	if (!Shape)
	{
		FallbackMesh->SetVisibility(false);
		return;
	}

	FallbackMesh->SetStaticMesh(Shape);
	FallbackMesh->SetVisibility(true);

	// Engine basic shapes are 100 cm, so scale = body dimension in metres.
	// Length along X, narrower width along Y, height along Z. Centre it.
	const float LenM = FMath::Max(BodyLengthMeters, 0.2f);
	const float HtM  = FMath::Max(BodyHeightMeters, 0.2f);
	const float WidM = FMath::Max(LenM * 0.45f, 0.15f);
	FallbackMesh->SetRelativeRotation(FRotator::ZeroRotator);
	FallbackMesh->SetRelativeLocation(FVector::ZeroVector);
	FallbackMesh->SetRelativeScale3D(FVector(LenM, WidM, HtM));
}

void AQRWildlifeBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRWildlifeBase, CurrentHealth);
	DOREPLIFETIME(AQRWildlifeBase, AIState);
	DOREPLIFETIME(AQRWildlifeBase, bIsDead);
	DOREPLIFETIME(AQRWildlifeBase, HerdGroupId);
	DOREPLIFETIME(AQRWildlifeBase, bJuvenile);
}

void AQRWildlifeBase::BeginPlay()
{
	Super::BeginPlay();
	CurrentHealth = MaxHealth;

	// Assign the skinned body FIRST so the sizing / fallback / collision
	// passes below all see the real mesh instead of the placeholder.
	SetupSkinnedBody();
	// Size the capsule + mesh to the species' real-world dimensions, and
	// push the walk speed onto the movement component (subclass constructors
	// set MoveSpeedWalk after the base constructor ran).
	ApplyBodySizing();
	// Show a placeholder body so an animal without a skeletal mesh is
	// visible instead of an invisible biting capsule.
	SetupFallbackVisual();
	PaintBody();
	// Draw distance by body size. Every skinned body in view costs a
	// skinning pass and a shadow even as a few pixels; a 1 m animal is
	// that past ~400 m. Pillarback-size bodies stay visible to 2 km.
	{
		const float BodyM  = FMath::Max(BodyLengthMeters, BodyHeightMeters);
		const float CullCm = FMath::Clamp(BodyM * 25000.0f, 40000.0f, 200000.0f);
		if (USkeletalMeshComponent* SMC = GetMesh()) SMC->SetCullDistance(CullCm);
		if (FallbackMesh) FallbackMesh->SetCullDistance(CullCm);
	}
	// Make the animal shootable (must run after registration + after the
	// visible mesh is set up).
	SetupHitCollision();
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
		Move->MaxWalkSpeed = MoveSpeedWalk;

	if (HasAuthority() && !bIsDead)
	{
		// Launch behavior tree via AI controller
		if (AAIController* AIC = Cast<AAIController>(GetController()))
		{
			if (BehaviorTree)
				AIC->RunBehaviorTree(BehaviorTree);
		}

		// The invoker spawned inactive. AQRWildlifeAIController's dormancy
		// LOD switches it on near a player; anything that controller does
		// not drive (a designer BT, another controller class) keeps the old
		// always-on invoker.
		if (BehaviorTree || !Cast<AQRWildlifeAIController>(GetController()))
		{
			SetNavInvokerActive(true);
		}
	}
	// Joined after it died: the flag arrived before the body was set up. Or a
	// body out of a save.
	if (bIsDead) ShowDeath(true);
}

AQRWildlifeBase* AQRWildlifeBase::LayDown(UWorld* World, UClass* Kind, const FVector& At, float Yaw, bool bYoung)
{
	if (!World || !Kind || !Kind->IsChildOf(StaticClass())) return nullptr;
	const FTransform Where(FRotator(0.0f, Yaw, 0.0f), At, FVector(bYoung ? QRWildlifeEcology::YoungScale : 1.0f));
	AQRWildlifeBase* Body = World->SpawnActorDeferred<AQRWildlifeBase>(Kind, Where, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Body) return nullptr;
	Body->AutoPossessAI = EAutoPossessAI::Disabled;
	Body->bIsDead = true;
	Body->bJuvenile = bYoung;
	Body->FinishSpawning(Where);
	Body->CurrentHealth = 0.0f;
	Body->SetAIState(EQRWildlifeAIState::Dead);
	if (UQRMountHusbandryComponent* Care = Body->FindComponentByClass<UQRMountHusbandryComponent>()) Care->NotifyOwnerDied();
	return Body;
}

float AQRWildlifeBase::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent,
	AController* EventInstigator, AActor* DamageCauser)
{
	const float Actual = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);

	if (HasAuthority() && DamageAmount > 0.0f)
	{
		float FinalDamage = DamageAmount;

		// Headshot / crit zone: point-damage events carry the hit location.
		// Transform it into actor-local space and check the distance to the
		// species' crit zone; a hit inside multiplies the damage.
		if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
		{
			const FPointDamageEvent& Pt = static_cast<const FPointDamageEvent&>(DamageEvent);
			const FVector LocalHit = GetActorTransform().InverseTransformPosition(Pt.HitInfo.ImpactPoint);
			const float DistToCrit = FVector::Dist(LocalHit, CritZoneCenterLocal);
			if (DistToCrit <= CritZoneRadiusCm)
			{
				FinalDamage *= CritDamageMultiplier;
				UE_LOG(LogTemp, Log, TEXT("[Wildlife] %s CRIT HIT x%.1f (%.0f -> %.0f)"),
					*GetName(), CritDamageMultiplier, DamageAmount, FinalDamage);
			}
		}

		AActor* Causer = DamageCauser;
		if (!Causer && EventInstigator)
		{
			Causer = EventInstigator->GetPawn();
		}
		TakeDamage_Wildlife(FinalDamage, Causer);
	}
	return Actual;
}

void AQRWildlifeBase::TakeDamage_Wildlife(float Amount, AActor* DamageCauser)
{
	UE_LOG(LogTemp, Log, TEXT("[Wildlife] %s TakeDamage_Wildlife amt=%.1f hp=%.1f/%.1f"),
		*GetName(), Amount, CurrentHealth, MaxHealth);
	if (!HasAuthority() || bIsDead || Amount <= 0.0f) return;
	Amount = HurtFrom(DamageCauser, Amount);
	if (Amount <= 0.0f) return;

	UQRMountHusbandryComponent* Care = FindComponentByClass<UQRMountHusbandryComponent>();
	Amount *= (1.0f - FMath::Clamp(HideArmour, 0.0f, 0.9f)) * (Care ? Care->HurtScale() : 1.0f);
	CurrentHealth = FMath::Max(0.0f, CurrentHealth - Amount);

	if (CurrentHealth <= 0.0f)
	{
		if (!GoesDown(DamageCauser)) OnDied(DamageCauser);
		return;
	}
	// A wounded mount throws its rider sooner.
	if (Care) Care->NotifyDamaged(Amount);

	// Being hurt is noticing a threat. Before this, damage only changed
	// state below 30% HP, so a shot animal kept grazing and predators
	// never retaliated. Skip null / self / same-herd causers (Ironstag's
	// swipe hits mates), throttle to 1 s, and stamp BEFORE dispatch so a
	// species that deals damage from its override can't loop.
	if (DamageCauser && DamageCauser != this && !bInThreatDispatch && GetWorld())
	{
		const AQRWildlifeBase* CauserWildlife = Cast<AQRWildlifeBase>(DamageCauser);
		const bool bSameHerd = CauserWildlife && HerdGroupId > 0 &&
			CauserWildlife->HerdGroupId == HerdGroupId;
		if (!bSameHerd)
		{
			if (AQRWildlifeAIController* AIC = Cast<AQRWildlifeAIController>(GetController()))
				AIC->NoteHurtBy(DamageCauser);
		}
		const double Now = GetWorld()->GetTimeSeconds();
		if (!bSameHerd && Now - LastDamageNotifyTime >= 1.0)
		{
			LastDamageNotifyTime = Now;
			if (bDormant) SetDormant(false);
			NotifyThreat(DamageCauser);
		}
	}

	// Badly hurt: run, whatever the override chose (an Attacking override
	// must not cancel Fleeing_Injured).
	if (!bIsDead && AIState != EQRWildlifeAIState::Fleeing_Injured && CurrentHealth / MaxHealth < 0.3f)
		SetAIState(EQRWildlifeAIState::Fleeing_Injured);
}

void AQRWildlifeBase::OnThreatDetected_Implementation(AActor* Threat)
{
	// Default for species without an override.
	switch (BehaviorRole)
	{
	case EQRWildlifeBehaviorRole::Predator:
		// Don't cancel an injured / bigger-fish flee with a herd alert.
		if (AIState != EQRWildlifeAIState::Fleeing &&
			AIState != EQRWildlifeAIState::Fleeing_Injured)
		{
			SetAIState(EQRWildlifeAIState::Stalking);
		}
		break;
	case EQRWildlifeBehaviorRole::Prey:
	case EQRWildlifeBehaviorRole::Scavenger:
		if (AIState != EQRWildlifeAIState::Fleeing &&
			AIState != EQRWildlifeAIState::Fleeing_Injured)
		{
			SetAIState(EQRWildlifeAIState::Alert);
		}
		break;
	default:
		break;   // ambient / hazard: no reaction
	}
}

void AQRWildlifeBase::NotifyThreat(AActor* Threat)
{
	if (!HasAuthority() || bIsDead || !Threat || Threat == this) return;
	if (bInThreatDispatch) return;
	// Someone it trusts is holding it. Its stress decides when that ends.
	const UQRMountHusbandryComponent* Care = FindComponentByClass<UQRMountHusbandryComponent>();
	if (Care && Care->OnLead()) return;
	TGuardValue<bool> DispatchGuard(bInThreatDispatch, true);

	OnThreatDetected(Threat);
	if (bIsDead) return;   // an override's synchronous attack can end badly

	// Hand the threat to the FSM only if the reaction actually uses a
	// target. Before this, overrides set a state with no target and the
	// controller dropped straight back to Wandering on its next think.
	switch (AIState)
	{
	case EQRWildlifeAIState::Alert:
	case EQRWildlifeAIState::Fleeing:
	case EQRWildlifeAIState::Fleeing_Injured:
	case EQRWildlifeAIState::Stalking:
	case EQRWildlifeAIState::Charging:
	case EQRWildlifeAIState::Attacking:
		if (AQRWildlifeAIController* AIC = Cast<AQRWildlifeAIController>(GetController()))
		{
			AIC->SetThreatTarget(Threat);
		}
		break;
	default:
		break;
	}

	// Warn the herd. Cooldown-gated, so this is a no-op if the override
	// already called it; keeps the herd alert for species whose override
	// doesn't (Glasshorn, Pillarback, Boar), which the controller used to
	// send on the flee edge.
	AlertHerd(Threat);
}

void AQRWildlifeBase::SetDormant(bool bNewDormant)
{
	if (bDormant == bNewDormant || bIsDead) return;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (bNewDormant)
	{
		// Only sleep on the ground: disabling movement mid-fall would
		// leave the animal hanging in the air.
		if (Move && !Move->IsMovingOnGround()) return;
		bDormant = true;
		if (Move)
		{
			Move->StopMovementImmediately();
			Move->DisableMovement();
		}
		SetNavInvokerActive(false);
		GetWorldTimerManager().PauseTimer(AnimSwapTimer);
		// A sleeping animal (> DormantDistance from every player) costs
		// nothing per frame: no movement tick, no pose (it holds its last
		// frame -- at 350 m+ a standing animal reads the same).
		if (Move) Move->SetComponentTickEnabled(false);
		if (USkeletalMeshComponent* SMC = GetMesh()) SMC->SetComponentTickEnabled(false);
	}
	else
	{
		bDormant = false;
		if (USkeletalMeshComponent* SMC = GetMesh()) SMC->SetComponentTickEnabled(true);
		if (Move)
		{
			Move->SetComponentTickEnabled(true);
			Move->SetMovementMode(MOVE_Walking);
		}
		SetNavInvokerActive(true);
		GetWorldTimerManager().UnPauseTimer(AnimSwapTimer);
	}
}

void AQRWildlifeBase::SetNavInvokerActive(bool bActive)
{
	if (!NavInvoker || NavInvoker->IsActive() == bActive) return;
	if (bActive)
	{
		NavInvoker->Activate();
	}
	else
	{
		NavInvoker->Deactivate();
	}
}

void AQRWildlifeBase::SetAIState(EQRWildlifeAIState NewState)
{
	if (AIState == NewState) return;
	AIState = NewState;

	float NewSpeed = MoveSpeedWalk;
	switch (NewState)
	{
	case EQRWildlifeAIState::Fleeing:
	case EQRWildlifeAIState::Fleeing_Injured:
		NewSpeed = MoveSpeedFlee;
		break;
	case EQRWildlifeAIState::Charging:
	case EQRWildlifeAIState::Attacking:
		NewSpeed = MoveSpeedCharge;
		break;
	default:
		NewSpeed = MoveSpeedWalk;
		break;
	}
	GetCharacterMovement()->MaxWalkSpeed = NewSpeed * SlowScale;

	// Propagate to BT blackboard via AI controller
	if (AAIController* AIC = Cast<AAIController>(GetController()))
	{
		if (UBlackboardComponent* BB = AIC->GetBlackboardComponent())
			BB->SetValueAsEnum(FName("AIState"), static_cast<uint8>(NewState));
	}
}

void AQRWildlifeBase::Slow(float Scale, float Seconds)
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (!HasAuthority() || bIsDead || !Move || !GetWorld() || Seconds <= 0.0f) return;
	const float Wanted = FMath::Clamp(Scale, 0.2f, 1.0f);
	Move->MaxWalkSpeed *= Wanted / SlowScale;
	SlowScale = Wanted;
	SlowUntil = GetWorld()->GetTimeSeconds() + Seconds;
}

void AQRWildlifeBase::ExpireSlow(double Now)
{
	if (SlowScale >= 1.0f || Now < SlowUntil) return;
	if (UCharacterMovementComponent* Move = GetCharacterMovement()) Move->MaxWalkSpeed /= SlowScale;
	SlowScale = 1.0f;
}

void AQRWildlifeBase::JoinHerd(int32 Group, int32 Member)
{
	HerdGroupId = Group;
	HerdMember = Member;
	bHerdLead = Group != 0 && Member == 0;
	static const TSet<FName> WithYoung = { TEXT("ANM_RidgebackGrazer"), TEXT("ANM_GlasshornRunner"),
		TEXT("ANI_SHARDBACK_GRAZER"), TEXT("ANI_BASIN_TREADER"), TEXT("ANI_MILKBLADDER_HERDLING"),
		TEXT("ANI_RIDGE_COURSER"), TEXT("ANI_VAULTBACK_DRAY"), TEXT("ANI_TETHERBACK_PACKGRAZER"),
		TEXT("ANI_NESTWEAVER_DRIFTER") };
	if (Group && Member == 2 && WithYoung.Contains(SpeciesId))
	{
		bJuvenile = true;
		OnRep_Juvenile();
	}
}

void AQRWildlifeBase::OnRep_Juvenile()
{
	// Scale the capsule and the authored body together, including on join-in-progress.
	SetActorScale3D(FVector(bJuvenile ? QRWildlifeEcology::YoungScale : 1.f));
}

void AQRWildlifeBase::AlertHerd(AActor* Threat)
{
	if (HerdGroupId == 0 || !GetWorld()) return;

	// Cooldown gate. Grazer/pack species call AlertHerd from inside
	// OnThreatDetected, and this function calls OnThreatDetected on every
	// herd-mate — with no gate two herd-mates ping-pong alerts until the
	// stack overflows (2026-08-13 crash report).
	// Clamp in code: the 0.5 s floor is editor metadata only, and at 0 the
	// gate below is never true and the 99081833 recursion comes back.
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - LastHerdAlertTime < FMath::Max(0.5f, HerdAlertCooldownSeconds)) return;
	LastHerdAlertTime = Now;

	// Find all wildlife in same herd group and alert them
	for (TActorIterator<AQRWildlifeBase> It(GetWorld()); It; ++It)
	{
		AQRWildlifeBase* Other = *It;
		if (!Other || Other == this || Other->HerdGroupId != HerdGroupId || Other->bIsDead ||
			Other->SpeciesId != SpeciesId || Other->IsDormant() ||
			FVector::DistSquared(GetActorLocation(), Other->GetActorLocation()) > 6000.*6000.)
			continue;
		// Skip mates already alerted this wave, and stamp BEFORE notifying
		// so the receiver's own NotifyThreat → AlertHerd is a no-op
		// instead of a recursive wave. Keep this order.
		if (Now - Other->LastHerdAlertTime < FMath::Max(0.5f, Other->HerdAlertCooldownSeconds))
			continue;
		Other->LastHerdAlertTime = Now;
		Other->NotifyThreat(Threat);
	}
}

TArray<FQRWildlifeDrop> AQRWildlifeBase::Harvest()
{
	TArray<FQRWildlifeDrop> Result;
	// Death is a single roll. Further interactions use the diminishing pickups.
	if (bIsDead && bDeathLootRolled) return Result;
	if (bIsDead) bDeathLootRolled=true;
	const auto& Source = bIsDead ? DeathDrops : HarvestDrops;

	for (const FQRWildlifeDrop& Drop : Source)
	{
		if (FMath::FRand() <= Drop.DropChance)
		{
			FQRWildlifeDrop Actual = Drop;
			Actual.MinQuantity = FMath::RandRange(Drop.MinQuantity, Drop.MaxQuantity);
			// Colony studies: cleaner cuts. The fraction is a chance of one more.
			const FString Cut = Drop.ItemId.ToString();
			if (const bool bHide = Cut.EndsWith(TEXT("_HIDE")); bHide || Cut.Contains(TEXT("MEAT")))
				Actual.MinQuantity = FMath::FloorToInt32(float(Actual.MinQuantity) * UQRResearchComponent::ColonyBonus(this,
					FName(bHide ? TEXT("HideYield") : TEXT("MeatYield"))) + FMath::FRand() * 0.999f);
			Actual.MaxQuantity = Actual.MinQuantity;
			Result.Add(Actual);
		}
	}

	return Result;
}

FBox AQRWildlifeBase::FieldStudyBounds() const
{
	// The toppled static body can be well outside the old capsule.
	if (FallbackMesh && FallbackMesh->IsVisible() && FallbackMesh->GetStaticMesh())
		return FallbackMesh->Bounds.GetBox();
	if (GetMesh() && GetMesh()->GetSkeletalMeshAsset())
		return GetMesh()->Bounds.GetBox();
	return GetCapsuleComponent()->Bounds.GetBox();
}

void AQRWildlifeBase::OnRep_IsDead()
{
	if (bIsDead && HasActorBegunPlay()) ShowDeath();
}

void AQRWildlifeBase::ShowDeath(bool bLong)
{
	if (bDeathShown) return;
	bDeathShown = true;

	// Disable collision + movement so the corpse doesn't bump the player.
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
		Move->DisableMovement();
	}

	// Skinned species: stop the swap loop and hold the death pose.
	GetWorldTimerManager().ClearTimer(AnimSwapTimer);
	bool bPlayedDeathAnim = false;
	if (USkeletalMeshComponent* SMC = GetMesh())
	{
		// A tool swung at the body must reach the carcass, not the hide.
		SMC->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
		if (SMC->GetSkeletalMeshAsset())
		{
			if (UAnimSequence* Death = DeathAnim.LoadSynchronous())
			{
				SMC->PlayAnimation(Death, /*bLooping*/ false);
				SMC->SetPlayRate(1.f);
				if (bLong) SMC->SetPosition(Death->GetPlayLength(), false);
				bPlayedDeathAnim = true;
			}
		}
	}

	// Topple the visible body. GetMesh() ragdolls only work if a real
	// skeletal mesh is assigned -- the v15 species don't ship one, so
	// the body is on FallbackMesh. Flip it onto its side so death reads
	// clearly even without an animated death.
	if (FallbackMesh) FallbackMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (FallbackMesh && FallbackMesh->IsVisible())
	{
		// Local Z points sideways after the roll. Match the new bounds
		// to the previous foot plane in world space, including offset pivots.
		const double GroundZ=FallbackMesh->Bounds.GetBox().Min.Z;
		FRotator R = FallbackMesh->GetRelativeRotation();
		R.Roll = 80.0f;
		FallbackMesh->SetRelativeRotation(R);
		const FVector Correction=GetActorLocation()-FallbackMesh->Bounds.Origin;
		FallbackMesh->AddWorldOffset(FVector(Correction.X,Correction.Y,
			GroundZ-FallbackMesh->Bounds.GetBox().Min.Z));
	}
	// Real skeletal mesh path -- ragdoll, but only when no DeathAnim is
	// holding the pose: SetSimulatePhysics takes the mesh out of
	// animation-driven pose the same frame, so a configured death anim
	// would never visibly play. Anim wins when authored; physics is the
	// fallback for meshes that ship a PhysicsAsset but no death clip.
	if (!bPlayedDeathAnim)
	{
		if (USkeletalMeshComponent* SkelComp = GetMesh())
		{
			if (SkelComp->GetSkeletalMeshAsset())
			{
				SkelComp->SetSimulatePhysics(true);
			}
		}
	}
}

void AQRWildlifeBase::OnDied_Implementation(AActor* Killer)
{
	// A long shot can kill a sleeping animal: tick its mesh again so the
	// death anim / ragdoll actually plays.
	if (bDormant)
	{
		bDormant = false;
		if (USkeletalMeshComponent* SMC = GetMesh()) SMC->SetComponentTickEnabled(true);
	}
	if (bIsDead) return;
	// Put the rider down before the body stops being a seat.
	if (UQRMountHusbandryComponent* Care = FindComponentByClass<UQRMountHusbandryComponent>())
	{
		Care->NotifyOwnerDied();
	}
	bIsDead = true;
	SetNavInvokerActive(false);
	SetAIState(EQRWildlifeAIState::Dead);
	if (HasAuthority())
	{
		if (Killer && Killer != this && Killer->IsA<APawn>()) AlertHerd(Killer);
		AQRWildlifeAIController::ReportDisturbance(GetWorld(), Killer, GetActorLocation(), 2600.f, true);
	}

	UE_LOG(LogTemp, Log, TEXT("[Wildlife] %s died (killer=%s)"),
		*GetName(), Killer ? *Killer->GetName() : TEXT("<none>"));

	ShowDeath();

	// Detach AI controller so the corpse doesn't keep ticking decisions,
	// and get rid of it -- an unpossessed controller was left behind for
	// every kill. Lifespan (not Destroy) because this can run inside that
	// controller's own Think via a synchronous retaliation chain.
	if (AAIController* AIC = Cast<AAIController>(GetController()))
	{
		AIC->UnPossess();
		AIC->SetLifeSpan(0.5f);
	}

	// Roll the death drop table and scatter the loot as pickupable world
	// items. The tables existed but nothing ever rolled them — killing
	// any animal yielded literally nothing before the corpse despawned.
	if (HasAuthority() && GetWorld())
	{
		auto* Site=AQRCarcassSite::Start(this,SpeciesId,Killer);
		int32 SpawnedStacks = 0;
		TArray<FQRWildlifeDrop> Rolled = Harvest();
		// A real body is butchered where it fell (AQRCarcassBody). Swarms and
		// other handfuls still spill: there is nothing to put a knife into.
		if (MassKg >= ButcherMinMassKg)
		{
			if (AQRCarcassBody* Cuts = AQRCarcassBody::Lay(this, Rolled, Site))
			{
				if (Site) Site->Attach(Cuts);
				Rolled.Reset();
			}
		}
		for (const FQRWildlifeDrop& Drop : Rolled)
		{
			if (Drop.ItemId.IsNone() || Drop.MinQuantity <= 0) continue;

			FActorSpawnParameters SP;
			SP.SpawnCollisionHandlingOverride =
				ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
			FVector Loc = GetActorLocation()
				+ FVector(FMath::FRandRange(-40.0f, 40.0f),
				          FMath::FRandRange(-40.0f, 40.0f), 20.0f);
			// Drop onto the ground: the actor location is the capsule
			// centre, so a big animal's loot used to float in mid-air.
			{
				FHitResult GroundHit;
				FCollisionQueryParams GQ(SCENE_QUERY_STAT(QRWildlifeDropGround), false, this);
				const FVector TraceFrom = Loc + FVector(0.0f, 0.0f, 100.0f);
				const FVector TraceTo   = Loc - FVector(0.0f, 0.0f, 1500.0f);
				if (GetWorld()->LineTraceSingleByChannel(GroundHit, TraceFrom, TraceTo, ECC_Visibility, GQ))
				{
					Loc = GroundHit.ImpactPoint + FVector(0.0f, 0.0f, 10.0f);
				}
			}
			AQRWorldItem* Item = GetWorld()->SpawnActor<AQRWorldItem>(
				AQRWorldItem::StaticClass(), Loc, FRotator::ZeroRotator, SP);
			if (!Item) continue;

			// Harvest() collapses the roll into MinQuantity.
			Item->ItemId   = Drop.ItemId;
			Item->Quantity = Drop.MinQuantity;

			// Use the same seeded or synthesized definition as pickup. Several
			// species cuts only have runtime catalog entries on a fresh install.
			if (const auto* Def=UQRItemDefinition::FindById(Drop.ItemId))
				Item->InitializeFrom(Def,Item->Quantity);
			if (Site) Site->Track(Item);
			++SpawnedStacks;
		}
		UE_LOG(LogTemp, Log, TEXT("[Wildlife] %s death drops: %d stacks"),
			*GetName(), SpawnedStacks);

		// KillTarget mission progress — the director's static hook was only
		// reachable from the legacy AQRWildlifeActor path before.
		// (SpeciesId is stamped by every species subclass ctor; a None id
		// simply matches no mission.)
		UQRMissionDirector::ReportSpeciesKilled(GetWorld(), SpeciesId, 1, Killer);
		// An elite counts as one of its parent's kind too.
		if (IsElite()) UQRMissionDirector::ReportSpeciesKilled(GetWorld(), BodyOfSpecies, 1, Killer);
	}
}

// ── Voice and messages ─────────────────────────────────────────

void AQRWildlifeBase::Voice(EVoice Kind)
{
	if (!HasAuthority() || bIsDead || !GetWorld()) return;
	// One call per animal every few seconds, so a pack is a chorus and not
	// a wall of sound.
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < NextVoiceAt) return;
	NextVoiceAt = Now + (Kind == EVoice::Charge ? 2.5 : 5.0);
	Multicast_Voice(uint8(Kind));
}

void AQRWildlifeBase::Multicast_Voice_Implementation(uint8 Kind)
{
	if (GetNetMode() == NM_DedicatedServer) return;
	USoundBase* Sound = VoiceSound.LoadSynchronous();
	if (!Sound) return;   // pack not installed: silent, the posture still reads
	const float Base = QRWildlifeEcology::VoicePitch(MassKg);
	// Stalk: low and quiet. Charge: full voice. Warn (the dog): short, high.
	const float Pitch = Kind == uint8(EVoice::Charge) ? Base * 1.12f : Kind == uint8(EVoice::Warn) ? 1.6f : Base * 0.9f;
	const float Volume = Kind == uint8(EVoice::Charge) ? 1.0f : Kind == uint8(EVoice::Warn) ? 0.7f : 0.55f;
	UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation(), Volume, Pitch);
}

void AQRWildlifeBase::PaintBody()
{
	if (SkinTint == FLinearColor::White && SkinGlow == FLinearColor::Black) return;
	UMeshComponent* Skinned = GetMesh() && GetMesh()->GetSkeletalMeshAsset() ? Cast<UMeshComponent>(GetMesh()) : nullptr;
	UMeshComponent* Shown = Skinned ? Skinned : Cast<UMeshComponent>(FallbackMesh);
	if (!Shown) return;
	for (int32 I = 0; I < Shown->GetNumMaterials(); ++I)
	{
		// M_QR_PBR's parameters (qr_apply_pbr_manifest.py); Color is the
		// engine shapes' own.
		UMaterialInstanceDynamic* Skin = Shown->CreateDynamicMaterialInstance(I);
		if (!Skin) continue;
		Skin->SetVectorParameterValue(TEXT("Tint"), SkinTint);
		Skin->SetVectorParameterValue(TEXT("Color"), SkinTint);
		Skin->SetVectorParameterValue(TEXT("Emissive"), SkinGlow);
	}
}

void AQRWildlifeBase::ShowItself(double Now)
{
	if (SightLine.IsEmpty() || bIsDead || Now < NextSightAt || !GetWorld()) return;
	NextSightAt = Now + 1.0;
	if (HerdGroupId != 0 && !bHerdLead) return;   // one speaks for the pack
	constexpr double Near = 9000.0;
	for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		APawn* Person = PC ? PC->GetPawn() : nullptr;
		if (!Person || SeenBy.Contains(Person)) continue;
		if (FVector::DistSquared(Person->GetActorLocation(), GetActorLocation()) > Near * Near || !PC->LineOfSightTo(this)) continue;
		SeenBy.Add(Person);
		Tell(Person, SightLine);
	}
}

void AQRWildlifeBase::Tell(const APawn* For, const FText& Line)
{
	if (!HasAuthority() || !For || Line.IsEmpty()) return;
	Multicast_Tell(const_cast<APawn*>(For), Line);
}

void AQRWildlifeBase::Multicast_Tell_Implementation(APawn* For, const FText& Line)
{
	// Everyone receives it; only the named player's own screen shows it.
	if (!For || !For->IsLocallyControlled()) return;
	const APlayerController* PC = Cast<APlayerController>(For->GetController());
	if (AQRHUD* HUD = PC ? Cast<AQRHUD>(PC->GetHUD()) : nullptr)
	{
		HUD->PushNotification(Line, 5.0f, false);
	}
	UE_LOG(LogTemp, Log, TEXT("[QR HUD] %s"), *Line.ToString());
}

// ── F on a tameable animal ─────────────────────────────────────

bool AQRWildlifeBase::CanInteract_Implementation(AQRCharacter* By) const
{
	const UQRMountHusbandryComponent* Care = FindComponentByClass<UQRMountHusbandryComponent>();
	return Care && Care->CanInteract(By);
}

FText AQRWildlifeBase::GetInteractPrompt_Implementation(AQRCharacter* By) const
{
	const UQRMountHusbandryComponent* Care = FindComponentByClass<UQRMountHusbandryComponent>();
	return Care ? Care->Prompt(By) : FText::GetEmpty();
}

void AQRWildlifeBase::Interact_Implementation(AQRCharacter* By)
{
	if (UQRMountHusbandryComponent* Care = FindComponentByClass<UQRMountHusbandryComponent>())
	{
		Care->Interact(By);
	}
}

FText AQRWildlifeBase::InteractName() const
{
	const UQRMountHusbandryComponent* Care = FindComponentByClass<UQRMountHusbandryComponent>();
	const FString Kind = SpeciesDisplayName.ToString();
	if (!Care) return SpeciesDisplayName;
	return FText::FromString((Care->MountName.IsEmpty() ? Kind : FString::Printf(TEXT("%s (%s)"), *Care->MountName, *Kind))
		+ Care->Wanting());
}
