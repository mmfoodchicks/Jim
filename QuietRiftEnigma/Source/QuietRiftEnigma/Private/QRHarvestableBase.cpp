#include "QRHarvestableBase.h"
#include "QRHarvestRules.h"
#include "QRMineralNode.h"
#include "QRMicroResearchRules.h"
#include "QRInventoryComponent.h"
#include "QRItemInstance.h"
#include "QRWorkTools.h"
#include "QRSaveSnapshotLibrary.h"
#include "QRCoreSettings.h"
#include "QRResearchComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"
#include "QRCodexArt.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "PhysicsEngine/BodySetup.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "QRUISound.h"
#include "TimerManager.h"

namespace
{
	// LoadSynchronous on a mesh that is not in the project logs a load
	// warning on every call, and the resource streamer spawns hundreds of
	// plants. Check once per path per world whether the package exists.
	UStaticMesh* LoadMeshIfPresent(const TSoftObjectPtr<UStaticMesh>& Soft, const UWorld* World)
	{
		if (Soft.IsNull()) return nullptr;
		if (UStaticMesh* Already = Soft.Get()) return Already;
		static TMap<FSoftObjectPath, bool> Exists;
		static TWeakObjectPtr<const UWorld> CacheWorld;
		if (CacheWorld.Get() != World)
		{
			Exists.Reset();          // re-check after an import between PIE runs
			CacheWorld = World;
		}
		const FSoftObjectPath Path = Soft.ToSoftObjectPath();
		const bool* Known = Exists.Find(Path);
		if (!Known)
		{
			Known = &Exists.Add(Path, FPackageName::DoesPackageExist(Path.GetLongPackageName()));
		}
		return *Known ? Soft.LoadSynchronous() : nullptr;
	}
}

AQRHarvestableBase::AQRHarvestableBase()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	// Same idea as AQRWorldItem / AQRCaveEntrance: a Visibility-only
	// sphere for the E-trace, a collision-free mesh. A BlockAll mesh made
	// every fern a wall, blocked the WorldStatic ground traces and
	// dirtied the dynamic navmesh on every spawn / stump.
	NodeRoot = CreateDefaultSubobject<USceneComponent>(TEXT("NodeRoot"));
	SetRootComponent(NodeRoot);

	InteractSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractSphere"));
	InteractSphere->SetupAttachment(NodeRoot);
	InteractSphere->InitSphereRadius(40.0f);
	InteractSphere->SetRelativeLocation(FVector(0.0f, 0.0f, 40.0f));
	InteractSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	// Only the interact channel: a Visibility-blocking sphere stopped
	// bullets and AI sight at every fern (Fable N1, slice 5 part 2).
	InteractSphere->SetCollisionResponseToChannel(InteractTraceChannel, ECR_Block);
	InteractSphere->SetGenerateOverlapEvents(false);
	InteractSphere->SetCanEverAffectNavigation(false);

	NodeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("NodeMesh"));
	NodeMesh->SetupAttachment(NodeRoot);
	NodeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	NodeMesh->SetGenerateOverlapEvents(false);
	NodeMesh->SetCanEverAffectNavigation(false);
}

void AQRHarvestableBase::ApplyBodyMesh()
{
	if (!NodeMesh) return;
	if (SceneRadiusCm>0.f)
	{
		InteractSphere->SetRelativeLocation(FVector::ZeroVector);
		InteractSphere->SetSphereRadius(SceneRadiusCm);
		ApplyDepletedVisual();
		return;
	}
	if (!NodeMesh->GetStaticMesh())
	{
		UStaticMesh* Loaded = PickBodyVariant();
		if (!Loaded)
		{
			Loaded = LoadMeshIfPresent(DefaultMesh, GetWorld());
		}
		if (!Loaded)
		{
			Loaded = LoadMeshIfPresent(FallbackMesh, GetWorld());
		}
		if (Loaded)
		{
			// Several ScifiJungle ores, including SM_Mineral1 and SM_Cave_Hexa4,
			// use a translucent dust layer. Choose the fallback before assigning
			// the mesh so streamed nodes never create an invalid Nanite proxy.
			static const FName DustSpots(TEXT("M_DustSpots"));
			const auto& Slots = Loaded->GetStaticMaterials();
			for (int32 Index = 0; Index < Slots.Num(); ++Index)
			{
				const UMaterialInterface* Mat = NodeMesh->GetMaterial(Index);
				if (!Mat) Mat = Slots[Index].MaterialInterface;
				if (Mat && Mat->GetFName() == DustSpots && Mat->GetBlendMode() == BLEND_Translucent)
				{
					NodeMesh->bDisallowNanite = true;
					break;
				}
			}
			NodeMesh->SetStaticMesh(Loaded);
		}
	}
	UStaticMesh* M = NodeMesh->GetStaticMesh();
	if (!M)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRHarvestable] %s has no mesh (DefaultMesh '%s', FallbackMesh '%s')"),
			*GetName(), *DefaultMesh.ToString(), *FallbackMesh.ToString());
		return;
	}

	// Uniform scale to TargetHeightCm (or TargetWidthCm for flat meshes:
	// a plane's Z extent is ~0, which clamped the height scale to 100x).
	// Idempotent: everything below is derived from the mesh bounds,
	// nothing accumulates.
	const FBoxSphereBounds B = M->GetBounds();
	const bool bByWidth = TargetWidthCm > 0.0f;
	if (bByWidth)
	{
		const float WidthCm = FMath::Max(1.0f, FMath::Max(B.BoxExtent.X, B.BoxExtent.Y) * 2.0f);
		GrownScale = FMath::Clamp(TargetWidthCm / WidthCm, 0.01f, 100.0f);
	}
	else
	{
		const float HeightCm = FMath::Max(1.0f, B.BoxExtent.Z * 2.0f);
		GrownScale = FMath::Clamp(TargetHeightCm / HeightCm, 0.01f, 100.0f);
	}
	MeshBaseLocalZ = B.Origin.Z - B.BoxExtent.Z;

	if (InteractSphere)
	{
		if (bByWidth)
		{
			// At the surface: a camera looking down at the pool hits its
			// upper half.
			InteractSphere->SetSphereRadius(90.0f);
			InteractSphere->SetRelativeLocation(FVector(0.0f, 0.0f, MeshZOffsetCm));
		}
		else
		{
			// Sphere on the lower body: covers the smaller half-width, capped.
			const float HalfW  = FMath::Min(B.BoxExtent.X, B.BoxExtent.Y) * GrownScale;
			const float Radius = FMath::Clamp(FMath::Min(HalfW, TargetHeightCm * 0.5f), 36.0f, 90.0f);
			InteractSphere->SetSphereRadius(Radius);
			InteractSphere->SetRelativeLocation(FVector(0.0f, 0.0f, FMath::Min(Radius, TargetHeightCm * 0.5f)));
		}
	}

	if (bBlocksPawns)
	{
		const UBodySetup* Body = M->GetBodySetup();
		const bool bHasHull = Body && (Body->AggGeom.GetElementCount() > 0 ||
			Body->CollisionTraceFlag == CTF_UseComplexAsSimple);
		if (bHasHull)
		{
			NodeMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			NodeMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
			NodeMesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
			NodeMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
			NodeMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
			NodeMesh->SetCanEverAffectNavigation(true);
		}
		else
		{
			// No hull (Codex Glassbark ships without UCX): the mesh stays
			// visual and a trunk capsule at the pivot blocks pawns, bullets
			// and the camera. ApplyDepletedVisual sizes its height.
			if (!TrunkCollision)
			{
				TrunkCollision = NewObject<UCapsuleComponent>(this, TEXT("TrunkCollision"));
				TrunkCollision->SetupAttachment(NodeRoot);
				TrunkCollision->SetCollisionObjectType(ECC_WorldStatic);
				TrunkCollision->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
				TrunkCollision->SetCollisionResponseToAllChannels(ECR_Ignore);
				TrunkCollision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
				TrunkCollision->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
				TrunkCollision->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
				TrunkCollision->SetGenerateOverlapEvents(false);
				TrunkCollision->SetCanEverAffectNavigation(true);
				TrunkCollision->RegisterComponent();
			}
			const float Radius = TrunkRadiusCm > 0.0f ? TrunkRadiusCm
				: FMath::Clamp(static_cast<float>(FMath::Min(B.BoxExtent.X, B.BoxExtent.Y)) * GrownScale * 0.1f, 12.0f, 40.0f);
			TrunkCollision->SetCapsuleRadius(Radius, false);
		}
	}
	ApplyDepletedVisual();
}

UStaticMesh* AQRHarvestableBase::PickBodyVariant()
{
	if (BodyVariants.IsEmpty()) return nullptr;
	int32 Index = INDEX_NONE;
	if (HasAuthority())
	{
		BodyPick = 0;
		if (!QRCodexArt::Enabled()) return nullptr;
		TArray<int32, TInlineAllocator<4>> Present;
		float Total = 0.0f;
		for (int32 i = 0; i < BodyVariants.Num() && i < 255; ++i)
		{
			const FQRHarvestBodyVariant& V = BodyVariants[i];
			if (V.Weight > 0.0f && LoadMeshIfPresent(V.Mesh, GetWorld()))
			{
				Present.Add(i);
				Total += V.Weight;
			}
		}
		if (Present.IsEmpty()) return nullptr;

		// The ground position on a 1 m grid, so a re-streamed slot keeps
		// its look. Only the host hashes: clients get BodyPick, because a
		// replicated spawn location is rounded and can cross a cell edge.
		const FVector P = GetActorLocation();
		uint32 H = HashCombine(GetTypeHash(FMath::FloorToInt32(P.X / 100.0)),
			GetTypeHash(FMath::FloorToInt32(P.Y / 100.0)));
		H ^= H >> 13; H *= 0x5bd1e995u; H ^= H >> 15;
		float Pick = static_cast<float>(H % 10007u) / 10007.0f * Total;
		Index = Present.Last();
		for (const int32 i : Present)
		{
			Pick -= BodyVariants[i].Weight;
			if (Pick < 0.0f)
			{
				Index = i;
				break;
			}
		}
		BodyPick = static_cast<uint8>(Index + 1);
	}
	else
	{
		// The host's pick, whatever this machine's qr.CodexArt says, so
		// bodies and trunk capsules match everywhere.
		Index = static_cast<int32>(BodyPick) - 1;
	}
	if (!BodyVariants.IsValidIndex(Index)) return nullptr;
	const FQRHarvestBodyVariant& V = BodyVariants[Index];
	UStaticMesh* Mesh = LoadMeshIfPresent(V.Mesh, GetWorld());
	if (Mesh && V.TargetHeightCm > 0.0f)
	{
		TargetHeightCm = V.TargetHeightCm;
	}
	return Mesh;
}

void AQRHarvestableBase::OnRep_BodyPick()
{
	// Spawned nodes receive the pick before BeginPlay. Level-placed ones
	// can begin play on their own fallback first; swap to the host's body.
	if (!HasActorBegunPlay() || !NodeMesh || SceneRadiusCm > 0.0f) return;
	UStaticMesh* Mesh = PickBodyVariant();
	if (Mesh && NodeMesh->GetStaticMesh() != Mesh)
	{
		NodeMesh->SetStaticMesh(Mesh);
		ApplyBodyMesh();
	}
}

void AQRHarvestableBase::ApplyDepletedVisual()
{
	if (!NodeMesh) return;
	if (SceneRadiusCm>0.f)
	{
		InteractSphere->SetCollisionEnabled(bIsDepleted ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);
		return;
	}
	const float S = bIsDepleted ? GrownScale * DepletedScale : GrownScale;
	NodeMesh->SetRelativeScale3D(FVector(S));
	NodeMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -MeshBaseLocalZ * S + MeshZOffsetCm));
	if (TrunkCollision)
	{
		// The trunk shrinks with the stump.
		const float Radius = TrunkCollision->GetUnscaledCapsuleRadius();
		const float Half = FMath::Max(Radius, TargetHeightCm * 0.5f * (bIsDepleted ? DepletedScale : 1.0f));
		TrunkCollision->SetCapsuleHalfHeight(Half, true);
		TrunkCollision->SetRelativeLocation(FVector(0.0f, 0.0f, Half + MeshZOffsetCm));
	}
}

void AQRHarvestableBase::RestoreCharges(int32 Charges)
{
	if (!HasAuthority()) return;
	GetWorldTimerManager().ClearTimer(RegrowthTimerHandle);
	WorkDone = 0;
	RemainingCharges = FMath::Clamp(Charges, 0, MaxHarvestCharges);
	bIsDepleted = RemainingCharges <= 0;
	RegrowthTimeRemaining = bIsDepleted ? RegrowthTimeHours : 0.0f;
	ApplyDepletedVisual();
}

int32 AQRHarvestableBase::GetWorkToFell() const
{
	if (WorkToFell > 0) return WorkToFell;
	// About one hit per 2.5 m of tree, at least four.
	return FMath::Clamp(FMath::RoundToInt(TargetHeightCm / 250.0f), 4, 9);
}

int32 AQRHarvestableBase::AddWork(int32 Amount)
{
	if (HasAuthority() && Amount > 0) WorkDone += Amount;
	return WorkDone;
}

TArray<FQRHarvestYield> AQRHarvestableBase::Fell(FGameplayTag ToolTag, FVector Direction)
{
	TArray<FQRHarvestYield> Out;
	if (!HasAuthority() || !CanBeHarvested()) return Out;

	// Every charge the tree still had comes down with it, in one batch.
	const int32 Charges = FMath::Max(1, RemainingCharges);
	Out = Harvest(ToolTag, FMath::Max(1.0f, 0.6f * Charges));
	if (!bIsDepleted)
	{
		RemainingCharges      = 0;
		bIsDepleted           = true;
		RegrowthTimeRemaining = RegrowthTimeHours;
		OnDepleted();
	}
	WorkDone = 0;

	FVector Dir = Direction.GetSafeNormal2D();
	if (Dir.IsNearlyZero()) Dir = GetActorForwardVector().GetSafeNormal2D();
	Multicast_Topple(Dir);
	return Out;
}

void AQRHarvestableBase::Multicast_Topple_Implementation(FVector_NetQuantizeNormal Direction)
{
	// Forest-instance nodes have no body of their own; dedicated servers
	// draw nothing.
	if (SceneRadiusCm > 0.f || !NodeMesh || !NodeMesh->GetStaticMesh() || IsNetMode(NM_DedicatedServer)) return;
	UWorld* W = GetWorld();
	if (!W) return;

	if (!FallingTrunk)
	{
		FallingTrunk = NewObject<UStaticMeshComponent>(this, TEXT("FallingTrunk"), RF_Transient);
		FallingTrunk->SetupAttachment(NodeRoot);
		FallingTrunk->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		FallingTrunk->SetCanEverAffectNavigation(false);
		FallingTrunk->SetGenerateOverlapEvents(false);
		FallingTrunk->RegisterComponent();
	}
	FallingTrunk->SetStaticMesh(NodeMesh->GetStaticMesh());
	for (int32 i = 0; i < NodeMesh->GetNumMaterials(); ++i)
	{
		FallingTrunk->SetMaterial(i, NodeMesh->GetMaterial(i));
	}
	FallingTrunk->SetRelativeScale3D(FVector(GrownScale));
	ToppleBaseOffset = FVector(0.0f, 0.0f, -MeshBaseLocalZ * GrownScale + MeshZOffsetCm);
	FallingTrunk->SetRelativeLocationAndRotation(ToppleBaseOffset, FRotator::ZeroRotator);
	FallingTrunk->SetVisibility(true);

	// Tip toward Direction: rotate about the horizontal axis across it.
	const FVector LocalDir = GetActorTransform().InverseTransformVectorNoScale(FVector(Direction)).GetSafeNormal2D();
	ToppleAxisLocal = FVector::CrossProduct(FVector::UpVector, LocalDir.IsNearlyZero() ? FVector::ForwardVector : LocalDir);
	ToppleStart = W->GetTimeSeconds();
	bToppleLanded = false;
	W->GetTimerManager().SetTimer(ToppleTimer, this, &AQRHarvestableBase::TickTopple, 1.0f / 30.0f, true);
}

void AQRHarvestableBase::TickTopple()
{
	UWorld* W = GetWorld();
	if (!W || !FallingTrunk)
	{
		if (W) W->GetTimerManager().ClearTimer(ToppleTimer);
		return;
	}
	constexpr float FallSeconds = 1.7f;
	constexpr float RestSeconds = 2.5f;
	constexpr float SinkSeconds = 1.5f;
	const float T = float(W->GetTimeSeconds() - ToppleStart);

	// Slow lean, then gravity takes it (quadratic), with a small bounce.
	const float F = FMath::Clamp(T / FallSeconds, 0.0f, 1.0f);
	float Angle = 88.0f * F * F;
	if (T > FallSeconds) Angle = 88.0f - 4.0f * FMath::Sin(FMath::Clamp((T - FallSeconds) / 0.35f, 0.0f, 1.0f) * PI);
	const FQuat Q(ToppleAxisLocal, FMath::DegreesToRadians(Angle));
	float Sink = 0.0f;
	if (T > FallSeconds + RestSeconds)
	{
		Sink = 120.0f * FMath::Clamp((T - FallSeconds - RestSeconds) / SinkSeconds, 0.0f, 1.0f);
	}
	FallingTrunk->SetRelativeLocationAndRotation(Q.RotateVector(ToppleBaseOffset) - FVector(0, 0, Sink), Q);

	if (!bToppleLanded && T >= FallSeconds)
	{
		bToppleLanded = true;
		const FVector Tip = GetActorTransform().TransformVectorNoScale(
			FVector::CrossProduct(ToppleAxisLocal, FVector::UpVector) * 0.5f * TargetHeightCm);
		QRUISound::PlayGather(this, GetActorLocation() + Tip, EQRFootSurface::Wood, true);
	}
	if (T > FallSeconds + RestSeconds + SinkSeconds)
	{
		FallingTrunk->SetVisibility(false);
		W->GetTimerManager().ClearTimer(ToppleTimer);
	}
}

FText AQRHarvestableBase::GetInteractVerb() const
{
	// Named by the main tool the node asks for: logs need an axe ("Chop"),
	// ore a pickaxe ("Mine"); everything else is picked by hand.
	const FGameplayTag Pick(QRGameplayTags::Tool_Pickaxe);
	for (const FQRHarvestYield& Y : HarvestYields)
	{
		if (QRIsAxeTag(Y.RequiredToolTag)) return NSLOCTEXT("QR", "VerbChop", "Chop");
		if (Y.RequiredToolTag == Pick)     return NSLOCTEXT("QR", "VerbMine", "Mine");
	}
	return NSLOCTEXT("QR", "VerbGather", "Gather");
}

void AQRHarvestableBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRHarvestableBase, SceneRadiusCm);
	DOREPLIFETIME(AQRHarvestableBase, RemainingCharges);
	DOREPLIFETIME(AQRHarvestableBase, RegrowthTimeRemaining);
	DOREPLIFETIME(AQRHarvestableBase, bIsDepleted);
	DOREPLIFETIME_CONDITION(AQRHarvestableBase, BodyPick, COND_InitialOnly);
}

void AQRHarvestableBase::BeginPlay()
{
	Super::BeginPlay();
	if (SceneRadiusCm>0.f && !bBlocksPawns) MaxHarvestCharges=1;
	RemainingCharges = MaxHarvestCharges;
	// Re-apply the custom channel after component profile registration.
	InteractSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractSphere->SetCollisionResponseToChannel(InteractTraceChannel,ECR_Block);
	if (NodeId.IsNone())
	{
		NodeId = FName(*FGuid::NewGuid().ToString());
	}
	ApplyBodyMesh();
}

TArray<FQRHarvestYield> AQRHarvestableBase::Harvest(FGameplayTag ToolTag, float EfficiencyMultiplier)
{
	TArray<FQRHarvestYield> Results;
	if (!CanBeHarvested()) return Results;

	// Did the tool qualify for at least one yield? Punching a tree that
	// needs an axe used to burn a charge for nothing.
	bool bAnyToolMatch = false;
	for (const FQRHarvestYield& Yield : HarvestYields)
	{
		// Check tool requirement
		if (Yield.RequiredToolTag.IsValid() && !ToolTag.MatchesTag(Yield.RequiredToolTag))
			continue;
		bAnyToolMatch = true;

		if (FMath::FRand() > Yield.DropChance)
			continue;

		FQRHarvestYield Result = Yield;
		int32 BaseQty = FMath::RandRange(Yield.MinQuantity, Yield.MaxQuantity);
		int32 Granted = FMath::RoundToInt(BaseQty * EfficiencyMultiplier);
		// Colony studies: more wood from a tree, more stone from a rock.
		const FString YieldId = Yield.ItemId.ToString();
		const bool bWood = YieldId.EndsWith(TEXT("_LOG")) || YieldId == TEXT("MAT_BRANCH");
		if (bWood || (IsA<AQRMineralNode>() && !YieldId.Contains(TEXT("FIBER"))))
		{
			Granted = QRMicro::ScaleCount(Granted, UQRResearchComponent::ColonyBonus(this,
				FName(bWood ? TEXT("HarvestYield_Wood") : TEXT("HarvestYield_Stone"))), StudyCarry);
		}
		Result.MinQuantity = Granted;
		Result.MaxQuantity = Result.MinQuantity;
		Results.Add(Result);
	}

	if (!bAnyToolMatch)
	{
		return Results;   // wrong tool: nothing taken, nothing spent
	}

	--RemainingCharges;

	if (Results.Num() > 0 && ResearchPointsPerHarvest > 0.0f && HasAuthority())
	{
		const AGameStateBase* GS = GetWorld() ? GetWorld()->GetGameState() : nullptr;
		if (UQRResearchComponent* Research = GS ? GS->FindComponentByClass<UQRResearchComponent>() : nullptr)
		{
			Research->AddResearchPoints(ResearchPointsPerHarvest, HarvestResearchFamily);
		}
	}

	if (RemainingCharges <= 0)
	{
		bIsDepleted = true;
		RegrowthTimeRemaining = RegrowthTimeHours;
		OnDepleted();
	}

	OnHarvested.Broadcast(this, Results);
	return Results;
}

void AQRHarvestableBase::ForceRegrow()
{
	GetWorldTimerManager().ClearTimer(RegrowthTimerHandle);
	OnRegrowthTimerFired();
}

void AQRHarvestableBase::OnRegrowthTimerFired()
{
	if (!HasAuthority()) return;
	WorkDone              = 0;
	bIsDepleted           = false;
	RemainingCharges      = MaxHarvestCharges;
	RegrowthTimeRemaining = 0.0f;
	ApplyDepletedVisual();
	OnRegrown();
}

void AQRHarvestableBase::OnDepleted_Implementation()
{
	OnNodeDepleted.Broadcast(this);
	ApplyDepletedVisual();   // stump; the sphere stays so E answers "Picked clean"

	// Schedule automatic regrowth using real-world seconds derived from
	// settings day length -- unless an owner clocks it in game hours.
	if (HasAuthority() && RegrowthTimeHours > 0.0f && !bClockedExternally)
	{
		const UQRCoreSettings* S = GetDefault<UQRCoreSettings>();
		const float DayLenSec    = S ? S->DayLengthSeconds : 1200.0f;
		const float RegrowthSec  = RegrowthTimeHours * DayLenSec / 24.0f;
		GetWorldTimerManager().SetTimer(RegrowthTimerHandle, this,
			&AQRHarvestableBase::OnRegrowthTimerFired, RegrowthSec, /*bLoop=*/false);
		RegrowthTimeRemaining = RegrowthTimeHours;
	}
	// Blueprint subclass handles visual state change (stump mesh, etc.)
}

void AQRHarvestableBase::OnRegrown_Implementation()
{
	OnNodeRegrown.Broadcast(this);
	// Blueprint subclass restores visual state
}

bool AQRHarvestableBase::TakeCrewUnit(int32 Index,UQRInventoryComponent* Pack)
{
	if (!HasAuthority() || !Pack || !Pack->GetOwner() || Pack->GetOwner()->GetDistanceTo(this)>300.f ||
		!CanBeHarvested() || !HarvestYields.IsValidIndex(Index)) return false;
	FQRHarvestYield Unit=HarvestYields[Index];
	if (Unit.DropChance<1.f || Unit.MinQuantity<1) return false;
	UQRItemInstance* Tool=nullptr;
	if (Unit.RequiredToolTag.IsValid())
	{
		for (const auto& I : Pack->Items)
		{
			if (!I || !I->IsValid() || I->IsBroken()) continue;
			TArray<FGameplayTag> ToolTags;   // not Tags: AActor::Tags (C4458)
			QRHeldToolTags(I->Definition,ToolTags);
			if (ToolTags.ContainsByPredicate([&](const FGameplayTag& T){ return T.MatchesTag(Unit.RequiredToolTag); }))
			{
				Tool=I.Get();
				break;
			}
		}
		if (!Tool) return false;
	}
	const auto* Def=FQRSaveSnapshot::ResolveItemDefinition(Unit.ItemId);
	if (!Def) return false;
	int32 Left=1;
	Pack->TryAddByDefinition(Def,1,Left);
	if (Left!=0) return false;
	if (Tool) Tool->ApplyDurabilityDamage(1.f);
	if (--RemainingCharges<=0)
	{
		bIsDepleted=true;
		RegrowthTimeRemaining=RegrowthTimeHours;
		OnDepleted();
	}
	Unit.MinQuantity=Unit.MaxQuantity=1;
	TArray<FQRHarvestYield> Taken;
	Taken.Add(Unit);
	OnHarvested.Broadcast(this,Taken);
	return true;
}
