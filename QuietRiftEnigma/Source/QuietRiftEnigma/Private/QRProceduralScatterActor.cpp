#include "QRProceduralScatterActor.h"
#include "QRRemnantSite.h"
#include "QRCave.h"
#include "QRBiomeProfile.h"
#include "QRCrashClearing.h"
#include "QRWildlands.h"
#include "QRWorldGenSubsystem.h"
#include "QRBootLog.h"
#include "QRGameMode.h"
#include "QRHarvestableBase.h"
#include "QRCodexArt.h"
#include "Components/BoxComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "CollisionQueryParams.h"
#include "EngineUtils.h"
#include "Math/RandomStream.h"

AQRProceduralScatterActor::AQRProceduralScatterActor()
{
	PrimaryActorTick.bCanEverTick = false;

	Bounds = CreateDefaultSubobject<UBoxComponent>(TEXT("Bounds"));
	SetRootComponent(Bounds);
	Bounds->InitBoxExtent(FVector(2000.f, 2000.f, 1000.f));
	Bounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bounds->SetHiddenInGame(true);
}

void AQRProceduralScatterActor::BeginPlay()
{
	Super::BeginPlay();
	if (bAutoGenerateOnBeginPlay)
	{
		// A running loading-screen world build generates this after
		// worldgen (GenerateAfterWorldBuild), one scatter per frame.
		const AQRGameMode* BuildGM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
		if (BuildGM && BuildGM->IsWorldBuildActive())
		{
			bAwaitingWorldBuild = true;
			return;
		}
		// Level-placed dressing generates during the map's BeginPlay pass
		// (streamer tiles turn this off and are timed by their streamer).
		FQRBootScope Boot(FString::Printf(TEXT("level scatter %s Generate (%d target)"),
			*GetName(), TargetCount));
		Generate();
	}
}

void AQRProceduralScatterActor::GenerateAfterWorldBuild()
{
	if (!bAwaitingWorldBuild) return;
	bAwaitingWorldBuild = false;
	FQRBootScope Boot(FString::Printf(TEXT("level scatter %s Generate (%d target, world build)"),
		*GetName(), TargetCount));
	Generate();
}

void AQRProceduralScatterActor::ClearGenerated()
{
	for (auto& Pair : MeshInstances)
	{
		if (UHierarchicalInstancedStaticMeshComponent* HISM = Pair.Value)
		{
			HISM->ClearInstances();
		}
	}
	for (TWeakObjectPtr<AActor>& W : SpawnedActors)
	{
		if (AActor* A = W.Get()) A->Destroy();
	}
	SpawnedActors.Reset();
}

void AQRProceduralScatterActor::Generate()
{
	UWorld* W = GetWorld();
	if (!W || !Bounds) return;

	// Pull palette from BiomeProfile when set so the actor's inline
	// Palette field can stay empty in the typical case.
	const TArray<FQRScatterEntry>* EffectivePalettePtr =
		BiomeProfile && BiomeProfile->Palette.Num() > 0
			? &BiomeProfile->Palette
			: &Palette;

	// WorldGen mode swaps to the cell's mapped profile per placement, so
	// an empty inline palette is the NORMAL configuration there -- the
	// base only covers positions the subsystem can't resolve. Borrow the
	// first mapped profile as that fallback; without this every worldgen
	// tile dies on the empty-gate below and dresses nothing.
	if (EffectivePalettePtr->Num() == 0 && bUseWorldGenSubsystem)
	{
		for (const TPair<FName, TObjectPtr<UQRBiomeProfile>>& Pair : BiomeProfileMap)
		{
			if (Pair.Value && Pair.Value->Palette.Num() > 0)
			{
				EffectivePalettePtr = &Pair.Value->Palette;
				break;
			}
		}
	}

	const TArray<FQRScatterEntry>& EffectivePalette = *EffectivePalettePtr;
	if (EffectivePalette.Num() == 0) return;

	ClearGenerated();

	FRandomStream Rng(Seed);
	const FBox WorldBox = Bounds->GetScaledBoxExtent().IsZero()
		? FBox(GetActorLocation() - FVector(1000), GetActorLocation() + FVector(1000))
		: FBox::BuildAABB(GetActorLocation(), Bounds->GetScaledBoxExtent());

	TArray<FVector> Placed;
	Placed.Reserve(TargetCount);

	int32 Attempts = 0;
	const int32 MaxAttempts = TargetCount * 20;  // give up after 20x to spare CPU on impossible volumes

	while (Placed.Num() < TargetCount && Attempts < MaxAttempts)
	{
		++Attempts;
		TryPlaceOne(EffectivePalette, Rng, WorldBox, Placed);
	}

	// Paint the ground under this scatter with the biome's authored
	// landscape material. This is what closes the "LandscapeMaterial
	// field defined but never consumed" gap from the audit — the data
	// asset already knows what soil/rock should look like; the scatter
	// actor is the natural site to apply it because it's the only
	// thing that knows both the biome profile AND the world footprint.
	if (BiomeProfile)
	{
		if (UMaterialInterface* Mat = BiomeProfile->LandscapeMaterial.LoadSynchronous())
		{
			const FBox Footprint = WorldBox;
			int32 Painted = 0;
			for (TActorIterator<AStaticMeshActor> It(W); It; ++It)
			{
				AStaticMeshActor* SMA = *It;
				if (!SMA || static_cast<AActor*>(SMA) == static_cast<AActor*>(this)) continue;
				// Only paint actors that sit underneath our footprint —
				// hill domes, ground planes, terrain tiles.
				if (!Footprint.IsInsideXY(SMA->GetActorLocation())) continue;
				UStaticMeshComponent* SMC = SMA->GetStaticMeshComponent();
				if (!SMC || !SMC->GetStaticMesh()) continue;
				const int32 Slots = SMC->GetStaticMesh()->GetStaticMaterials().Num();
				for (int32 i = 0; i < FMath::Max(1, Slots); ++i)
				{
					SMC->SetMaterial(i, Mat);
				}
				++Painted;
			}
			UE_LOG(LogTemp, Log, TEXT("[ProcScatter] %s painted %d ground actors with %s"),
				*GetName(), Painted, *Mat->GetName());
		}
	}

	UE_LOG(LogTemp, Log, TEXT("[ProcScatter] %s placed %d / %d (attempts=%d)"),
		*GetName(), Placed.Num(), TargetCount, Attempts);
}

int32 AQRProceduralScatterActor::PickPaletteIndex(
	const TArray<FQRScatterEntry>& Pool, FRandomStream& Rng) const
{
	float TotalWeight = 0.0f;
	for (const FQRScatterEntry& E : Pool) TotalWeight += FMath::Max(0.0f, E.Weight);
	if (TotalWeight <= 0.0f) return -1;

	const float Pick = Rng.FRandRange(0.0f, TotalWeight);
	float Acc = 0.0f;
	for (int32 i = 0; i < Pool.Num(); ++i)
	{
		Acc += FMath::Max(0.0f, Pool[i].Weight);
		if (Pick <= Acc) return i;
	}
	return Pool.Num() - 1;
}

bool AQRProceduralScatterActor::TryPlaceOne(
	const TArray<FQRScatterEntry>& BasePalette,
	FRandomStream& Rng, const FBox& WorldBox,
	TArray<FVector>& AlreadyPlaced)
{
	UWorld* W = GetWorld();
	if (!W) return false;

	// Random (X, Y) inside the box footprint, trace from above the box top.
	const FVector Min = WorldBox.Min;
	const FVector Max = WorldBox.Max;
	const FVector RandXY(
		Rng.FRandRange(Min.X, Max.X),
		Rng.FRandRange(Min.Y, Max.Y),
		0.0f);
	const FVector TraceStart(RandXY.X, RandXY.Y, Max.Z + 100.0f);
	const FVector TraceEnd  (RandXY.X, RandXY.Y, Min.Z - 100.0f);

	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(QRProcScatter), /*bComplex*/ false);
	Params.AddIgnoredActor(this);
	if (!W->LineTraceSingleByChannel(Hit, TraceStart, TraceEnd, ECC_WorldStatic, Params))
	{
		return false;
	}

	// Leave the designed opening and wreck clear when the optional
	// editor preview streamer is present. Reject hits on the ship itself.
	if (const AQRCrashClearing* Site = Cast<AQRCrashClearing>(Hit.GetActor()))
	{
		const FVector M = (Hit.ImpactPoint - Site->GetActorLocation())*.01;
		if (Site->HasWildlands() && (QRWildlands::Bank(Site->LayoutSeed,M.X,M.Y) < 4 ||
			QRWildlands::CreekPath(M.X,M.Y))) return false;
		if (!Site->IsTerrain(Hit.GetComponent()) ||
			FVector::DistSquared2D(Hit.ImpactPoint, Site->GetActorLocation()) < 6900.0 * 6900.0)
			return false;
	}

	if (AQRRemnantSite::Covers(W, Hit.ImpactPoint) || AQRCave::Covers(W, Hit.ImpactPoint)) return false;

	// WorldGen integration — once the XY is known, ask the subsystem
	// what biome owns the cell and swap to that biome's palette.
	// Falls back to BasePalette when the subsystem hasn't generated
	// yet or the cell biome isn't in our map.
	const TArray<FQRScatterEntry>* ActivePalette = &BasePalette;
	if (bUseWorldGenSubsystem)
	{
		if (UQRWorldGenSubsystem* Sub = W->GetSubsystem<UQRWorldGenSubsystem>())
		{
			if (Sub->bGenerated)
			{
				const FName Biome = Sub->GetBiomeAt(Hit.ImpactPoint);
				if (TObjectPtr<UQRBiomeProfile>* Found = BiomeProfileMap.Find(Biome))
				{
					if (UQRBiomeProfile* Profile = *Found)
					{
						if (Profile->Palette.Num() > 0)
						{
							ActivePalette = &Profile->Palette;
						}
					}
				}
			}
		}
	}

	const int32 EntryIdx = PickPaletteIndex(*ActivePalette, Rng);
	if (EntryIdx == INDEX_NONE) return false;
	const FQRScatterEntry& Entry = (*ActivePalette)[EntryIdx];

	// qr.CodexArt 0 leaves Codex's SM_QR_* alternates out (comparison);
	// the attempt loop refills the count from the rest of the palette.
	if (!QRCodexArt::Enabled() && QRCodexArt::IsCodexAsset(Entry.Mesh.ToSoftObjectPath()))
	{
		return false;
	}

	if (bSkipHarvestableSpecies)
	{
		const FString MeshName = Entry.Mesh.ToSoftObjectPath().GetAssetName();
		// SM_FLR_* are the photoreal species meshes; only their *_SAPLING
		// dressing variants may be scattered (qr_flora_catalog.py).
		const bool bFlrSpecies = MeshName.StartsWith(TEXT("SM_FLR_")) && !MeshName.Contains(TEXT("_SAPLING"));
		if (MeshName.StartsWith(TEXT("SM_TRE_")) || MeshName.StartsWith(TEXT("SM_PLT_")) || bFlrSpecies)
		{
			return false;
		}
	}

	// Slope check.
	const float SlopeDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Hit.ImpactNormal.Z, -1.f, 1.f)));
	if (SlopeDeg > MaxSlopeDeg) return false;

	// Spacing check.
	const FVector Loc = Hit.ImpactPoint + FVector(0, 0, Entry.ZOffset);
	for (const FVector& Other : AlreadyPlaced)
	{
		if (FVector::DistSquared(Loc, Other) < MinSpacing * MinSpacing) return false;
	}

	// Rotation. Yaw is random; pitch/roll either zero or aligned to surface.
	FRotator Rot = FRotator::ZeroRotator;
	if (Entry.bRandomYaw) Rot.Yaw = Rng.FRandRange(0.0f, 360.0f);
	if (Entry.bAlignToSurface)
	{
		const FQuat AlignQuat = FQuat::FindBetweenNormals(FVector::UpVector, Hit.ImpactNormal);
		Rot = (AlignQuat * Rot.Quaternion()).Rotator();
	}
	const float Scale = Rng.FRandRange(Entry.MinScale, Entry.MaxScale);

	// Mesh path: HISM instance.
	if (UStaticMesh* Mesh = Entry.Mesh.LoadSynchronous())
	{
		TObjectPtr<UHierarchicalInstancedStaticMeshComponent>* Found = MeshInstances.Find(Mesh);
		UHierarchicalInstancedStaticMeshComponent* HISM = Found ? Found->Get() : nullptr;
		if (!HISM)
		{
			HISM = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
			HISM->RegisterComponent();
			HISM->AttachToComponent(GetRootComponent(), FAttachmentTransformRules::KeepRelativeTransform);
			if (Mesh->GetName().StartsWith(TEXT("SM_Jungle_Waterlily")))
				HISM->bDisallowNanite=true;
			HISM->SetStaticMesh(Mesh);
			HISM->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			// Per-instance distance culling — the FPS lifeline for large
			// worlds. Instances fade out between Start..End so a 64 km map
			// only renders the vegetation bubble around the player. 0 on
			// either knob disables that bound.
			// Scaled by the mesh's size (bounds radius / 1 m, clamped
			// 0.2-4): a 10 cm pebble vanishes long before 300 m, a 20 m
			// basalt shelf must not pop out there. ~2 m meshes keep the
			// knobs as set.
			const float SizeK = FMath::Clamp(Mesh->GetBounds().SphereRadius / 100.0f, 0.2f, 4.0f);
			HISM->SetCullDistances(
				FMath::RoundToInt(CullStartDistance * SizeK),
				FMath::RoundToInt(CullEndDistance * SizeK));
			MeshInstances.Add(Mesh, HISM);
		}
		const FTransform InstanceXform(Rot, Loc, FVector(Scale));
		HISM->AddInstance(InstanceXform, /*bWorldSpace*/ true);

		AlreadyPlaced.Add(Loc);
		return true;
	}

	// Actor path: SpawnActor.
	if (UClass* Cls = Entry.ActorClass.LoadSynchronous())
	{
		if (bSkipHarvestableSpecies && Cls->IsChildOf(AQRHarvestableBase::StaticClass()))
		{
			return false;
		}
		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = this;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		AActor* Spawned = W->SpawnActor<AActor>(Cls, Loc, Rot, SpawnParams);
		if (Spawned)
		{
			Spawned->SetActorScale3D(FVector(Scale));
			SpawnedActors.Add(Spawned);
			AlreadyPlaced.Add(Loc);
			return true;
		}
	}
	return false;
}
