#include "QRBuildModeComponent.h"
#include "QRBuildPieceTag.h"
#include "QRFieldShelter.h"
#include "QRWaterSource.h"
#include "QRCrashClearing.h"
#include "QRWildlands.h"
#include "QRGameMode.h"
#include "QRInventoryComponent.h"
#include "QRSaveTypes.h"
#include "QRSaveSnapshotLibrary.h"
#include "QRDepotActor.h"
#include "QRFarmPlotActor.h"
#include "QRArmoryRackActor.h"
#include "QRCraftingBench.h"
#include "QRCraftingComponent.h"
#include "QRResearchComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"

UQRBuildModeComponent::UQRBuildModeComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false; // ticks only while in build mode
	SetIsReplicatedByDefault(false); // local-only — the placement RPC is on the player character
}

void UQRBuildModeComponent::BeginPlay()
{
	Super::BeginPlay();
	if (!PieceCatalog) PieceCatalog = LoadDefaultPieceCatalog();
}

UDataTable* UQRBuildModeComponent::LoadDefaultPieceCatalog()
{
	// Lazy LoadObject, not a ConstructorHelpers finder: a missing asset at
	// CDO time spams load errors (the project backed away from
	// FObjectFinder for that reason).
	return LoadObject<UDataTable>(nullptr,
		TEXT("/Game/QuietRift/Data/Build/DT_BuildCatalog.DT_BuildCatalog"),
		nullptr, LOAD_NoWarn | LOAD_Quiet);
}

TArray<FName> UQRBuildModeComponent::GetPieceIds() const
{
	TArray<FName> Ids;
	if (PieceCatalog) Ids=PieceCatalog->GetRowNames();
	Ids.AddUnique(CookfireId());
	Ids.AddUnique(AQRFieldShelter::PieceId());
	return Ids;
}

const FQRBuildPieceRow* UQRBuildModeComponent::FindPieceRow(FName PieceId) const
{
	// Old build tables gate the fire behind a later cooking project.
	// Supply the day-one plans without changing the shared DataTable asset.
	if (PieceId==CookfireId() || PieceId==AQRFieldShelter::PieceId())
	{
		static const FQRBuildPieceRow Fire=[]()
		{
			FQRBuildPieceRow Row;
			Row.DisplayName=FText::FromString(TEXT("Cookfire"));
			Row.Category=EQRBuildCategory::Structural;
			Row.RequiredTechNodeId=TEXT("TN_PRIM_FIRE");
			Row.Mesh=TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/stations/SM_ST_COOKFIRE.SM_ST_COOKFIRE")));
			Row.MaterialCost.Add({FName(TEXT("MAT_STONE_CHUNK")),6,false});
			Row.MaterialCost.Add({FName(TEXT("MAT_BRANCH")),4,false});
			return Row;
		}();
		static const FQRBuildPieceRow Tent=[]()
		{
			FQRBuildPieceRow Row;
			Row.DisplayName=FText::FromString(TEXT("Field Shelter"));
			Row.Category=EQRBuildCategory::Structural;
			Row.RequiredTechNodeId=TEXT("TN_PRIM_CORDAGE");
			Row.Mesh=TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube")));
			Row.MaterialCost.Add({FName(TEXT("MAT_BRANCH")),6,false});
			Row.MaterialCost.Add({FName(TEXT("MAT_FIBER_BUNDLE")),4,false});
			Row.MaterialCost.Add({FName(TEXT("MAT_BINDING_ROPE")),1,false});
			return Row;
		}();
		return PieceId==CookfireId() ? &Fire : &Tent;
	}
	if (!PieceCatalog || PieceId.IsNone()) return nullptr;
	return PieceCatalog->FindRow<FQRBuildPieceRow>(PieceId, TEXT("QRBuild"), false);
}

UQRInventoryComponent* UQRBuildModeComponent::GetOwnerInventory() const
{
	if (AActor* O = GetOwner()) return O->FindComponentByClass<UQRInventoryComponent>();
	return nullptr;
}

void UQRBuildModeComponent::EnterBuildMode()
{
	if (bBuildModeActive) return;
	bBuildModeActive = true;
	SetComponentTickEnabled(true);
	OnBuildModeEntered.Broadcast();
}

void UQRBuildModeComponent::ExitBuildMode()
{
	if (!bBuildModeActive) return;
	bBuildModeActive = false;
	CurrentPieceId   = NAME_None;
	DestroyGhost();
	SetComponentTickEnabled(false);
	OnBuildModeExited.Broadcast();
}

void UQRBuildModeComponent::SelectPiece(FName PieceId)
{
	if (!bBuildModeActive) return;
	const FQRBuildPieceRow* Row = FindPieceRow(PieceId);
	if (!Row) return;

	FText LockReason;
	if (!IsPieceUnlocked(PieceId, LockReason))
	{
		LastBlockerReason = LockReason;
		OnPlacementBlocked.Broadcast(LastBlockerReason);
		return;
	}

	CurrentPieceId   = PieceId;
	CurrentGhostYaw  = 0.0f;
	DestroyGhost();

	// Load the mesh synchronously for the ghost preview. Soft pointers
	// keep package references light when build mode is off, but we
	// need the actual UStaticMesh* to spawn the ghost mesh component.
	UStaticMesh* Mesh = Row->Mesh.LoadSynchronous();
	FVector GhostScale = FVector::OneVector;
	if (UClass* Cls = ResolvePieceClass(Row, PieceId))
	{
		// Gameplay pieces: preview the class's own mesh at its own scale
		// (the depot scales its crate), falling back to the row mesh.
		if (const AActor* CDO = Cls->GetDefaultObject<AActor>())
		{
			if (const UStaticMeshComponent* CDOMesh = CDO->FindComponentByClass<UStaticMeshComponent>())
			{
				if (CDOMesh->GetStaticMesh())
				{
					Mesh       = CDOMesh->GetStaticMesh();
					GhostScale = CDOMesh->GetRelativeScale3D();
				}
			}
		}
	}
	if (Mesh)
	{
		SpawnGhost(Mesh);
		if (GhostActor && GhostActor->GetRootComponent())
		{
			GhostActor->GetRootComponent()->SetRelativeScale3D(GhostScale);
		}
	}
}

void UQRBuildModeComponent::RotateGhost(float DeltaYawDeg)
{
	CurrentGhostYaw = FMath::Fmod(CurrentGhostYaw + DeltaYawDeg, 360.0f);
}

void UQRBuildModeComponent::SpawnGhost(UStaticMesh* Mesh)
{
	if (!Mesh) return;
	UWorld* W = GetWorld();
	if (!W) return;

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	GhostActor = W->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, Params);
	if (!GhostActor) return;

	UStaticMeshComponent* SMC = NewObject<UStaticMeshComponent>(GhostActor);
	SMC->SetStaticMesh(Mesh);
	SMC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SMC->SetMobility(EComponentMobility::Movable);
	GhostActor->SetRootComponent(SMC);
	SMC->SetCanEverAffectNavigation(false);
	SMC->RegisterComponent();
	if (CurrentPieceId==AQRFieldShelter::PieceId())
	{
		SMC->SetVisibility(false);
		AQRFieldShelter::Dress(GhostActor);
	}

	// Apply the valid-material as a default; UpdateGhost re-applies the
	// correct one each tick once validation runs.
	if (GhostMaterialValid)
	{
		const int32 NumSlots = SMC->GetNumMaterials();
		for (int32 i = 0; i < NumSlots; ++i)
			SMC->SetMaterial(i, GhostMaterialValid);
	}
}

void UQRBuildModeComponent::DestroyGhost()
{
	if (GhostActor)
	{
		GhostActor->Destroy();
		GhostActor = nullptr;
	}
	bCurrentPlacementValid = false;
}

void UQRBuildModeComponent::UpdateGhostMaterial(bool bValid)
{
	if (!GhostActor) return;
	UStaticMeshComponent* SMC = GhostActor->FindComponentByClass<UStaticMeshComponent>();
	if (!SMC) return;
	UMaterialInterface* Mat = bValid ? GhostMaterialValid.Get() : GhostMaterialInvalid.Get();
	if (!Mat) return;
	const int32 NumSlots = SMC->GetNumMaterials();
	for (int32 i = 0; i < NumSlots; ++i)
		SMC->SetMaterial(i, Mat);
}

void UQRBuildModeComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (bBuildModeActive && !CurrentPieceId.IsNone() && GhostActor)
		UpdateGhost();
}

void UQRBuildModeComponent::UpdateGhost()
{
	const FQRBuildPieceRow* Row = FindPieceRow(CurrentPieceId);
	if (!Row || !GhostActor) return;

	// Get camera location + forward from owner. Reflectively find a
	// UCameraComponent so we don't hard-link to AQRCharacter here.
	AActor* O = GetOwner();
	if (!O) return;
	UCameraComponent* Cam = O->FindComponentByClass<UCameraComponent>();
	if (!Cam) return;

	const FVector  Start   = Cam->GetComponentLocation();
	const FVector  Forward = Cam->GetForwardVector();
	const FVector  End     = Start + Forward * PlacementDistance;

	// Default placement: at PlacementDistance straight ahead, on whatever
	// the trace hits (ground / wall / existing piece).
	FHitResult Hit;
	FCollisionQueryParams P(SCENE_QUERY_STAT(QRBuildGhost), false, O);
	UWorld* W = GetWorld();
	if (!W) return;
	const bool bHit = W->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, P);

	FVector  TargetLoc = bHit ? Hit.ImpactPoint : End;
	FRotator TargetRot(0.0f, CurrentGhostYaw, 0.0f);

	// Try to snap to a nearby existing piece's SOCKET_Snap*.
	FVector  SnapLoc; FRotator SnapRot;
	const bool bCamp=CurrentPieceId==CookfireId() || CurrentPieceId==AQRFieldShelter::PieceId();
	if (!bCamp && FindSnapTransform(TargetLoc, SnapLoc, SnapRot))
	{
		TargetLoc = SnapLoc;
		TargetRot = SnapRot;
		TargetRot.Yaw += CurrentGhostYaw;
	}

	GhostActor->SetActorLocation(TargetLoc);
	GhostActor->SetActorRotation(TargetRot);

	// Validate (no overlap with other pieces, materials available).
	FText Reason;
	UStaticMesh* Mesh = Row->Mesh.LoadSynchronous();
	bool bGeomOK=ValidatePlacement(TargetLoc,TargetRot,Mesh,Reason);
	if (bCamp && (!bHit || Hit.ImpactNormal.Z<.93 || !Hit.GetComponent() ||
		Hit.GetComponent()->GetCollisionObjectType()!=ECC_WorldStatic))
	{
		bGeomOK=false;
		Reason=FText::FromString(TEXT("Aim at fairly level ground."));
	}
	const bool bMatsOK    = HasMaterialsFor(CurrentPieceId);
	if (!bMatsOK) Reason = FText::FromString(TEXT("Missing materials"));
	bCurrentPlacementValid = bGeomOK && bMatsOK;
	LastBlockerReason      = bCurrentPlacementValid ? FText::GetEmpty() : Reason;
	UpdateGhostMaterial(bCurrentPlacementValid);
}

bool UQRBuildModeComponent::FindSnapTransform(const FVector& AroundLocation,
	FVector& OutLocation, FRotator& OutRotation) const
{
	UWorld* W = GetWorld();
	if (!W) return false;

	// Overlap query for actors with UQRBuildPieceTag within snap radius.
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(QRBuildSnap), false, GetOwner());
	// Static AND dynamic: legacy placed pieces (pre-object-type fix) and
	// designer-placed dynamic actors both need to be snappable.
	FCollisionObjectQueryParams SnapObjTypes;
	SnapObjTypes.AddObjectTypesToQuery(ECC_WorldStatic);
	SnapObjTypes.AddObjectTypesToQuery(ECC_WorldDynamic);
	W->OverlapMultiByObjectType(
		Overlaps, AroundLocation, FQuat::Identity,
		SnapObjTypes,
		FCollisionShape::MakeSphere(SnapSearchRadius), Params);

	const TArray<FName> SnapSocketNames = {
		FName("SOCKET_SnapN"),     FName("SOCKET_SnapS"),
		FName("SOCKET_SnapE"),     FName("SOCKET_SnapW"),
		FName("SOCKET_SnapLeft"),  FName("SOCKET_SnapRight"),
		FName("SOCKET_SnapTop"),   FName("SOCKET_SnapBottom"),
		FName("SnapN"), FName("SnapS"), FName("SnapE"), FName("SnapW"),
		FName("SnapLeft"), FName("SnapRight"), FName("SnapTop"), FName("SnapBottom"),
	};

	float BestDistSq = FLT_MAX;
	bool  bFound     = false;
	for (const FOverlapResult& O : Overlaps)
	{
		AActor* Other = O.GetActor();
		if (!Other) continue;
		if (!Other->FindComponentByClass<UQRBuildPieceTag>()) continue;

		UStaticMeshComponent* SMC = Other->FindComponentByClass<UStaticMeshComponent>();
		if (!SMC) continue;

		for (FName Sock : SnapSocketNames)
		{
			if (!SMC->DoesSocketExist(Sock)) continue;
			const FTransform T = SMC->GetSocketTransform(Sock, RTS_World);
			const float D = FVector::DistSquared(T.GetLocation(), AroundLocation);
			if (D < BestDistSq)
			{
				BestDistSq  = D;
				OutLocation = T.GetLocation();
				OutRotation = T.GetRotation().Rotator();
				bFound      = true;
			}
		}
	}
	return bFound;
}

bool UQRBuildModeComponent::ValidatePlacement(const FVector& Location, const FRotator& Rotation,
	UStaticMesh* Mesh, FText& OutReason) const
{
	if (!Mesh)
	{
		OutReason = FText::FromString(TEXT("Missing mesh"));
		return false;
	}

	// Compute the mesh's AABB at the proposed transform and overlap-test
	// for other build pieces. A perfect-precision test would use a
	// component sweep; AABB is good enough for v1 placement validation
	// (false negatives mean designer-painful corner cases, not crashes).
	UWorld* W = GetWorld();
	if (!W) return false;

	const bool bTent=CurrentPieceId==AQRFieldShelter::PieceId();
	const bool bFire=CurrentPieceId==CookfireId();
	const FBox LocalBounds = bTent ? FBox(FVector(-132,-101,0),FVector(132,101,155)) :
		bFire ? FBox(FVector(-60,-60,0),FVector(60,60,90)) : Mesh->GetBoundingBox();
	// Slightly shrink so face-to-face snapping doesn't false-overlap.
	const FVector  Extent   = LocalBounds.GetExtent() * 0.92f;
	const FVector  Center   = LocalBounds.GetCenter();
	const FTransform Xform(Rotation, Location + Rotation.RotateVector(Center));

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(QRBuildValidate), false, GetOwner());
	if (GhostActor) Params.AddIgnoredActor(GhostActor);
	FCollisionObjectQueryParams ValidateObjTypes;
	ValidateObjTypes.AddObjectTypesToQuery(ECC_WorldStatic);
	ValidateObjTypes.AddObjectTypesToQuery(ECC_WorldDynamic);
	if (bTent || bFire)
	{
		const FVector Foot=bTent ? FVector(105,87,0) : FVector(38,38,0);
		for (double X : {-1.,1.})
		for (double Y : {-1.,1.})
		{
			const FVector Corner=Location+Rotation.RotateVector(FVector(X*Foot.X,Y*Foot.Y,0));
			FHitResult Ground;
			if (!W->LineTraceSingleByObjectType(Ground,Corner+FVector(0,0,40),Corner-FVector(0,0,40),
				FCollisionObjectQueryParams(ECC_WorldStatic),Params) ||
				FMath::Abs(Ground.ImpactPoint.Z-Location.Z)>(bTent ? 20. : 10.))
			{
				OutReason=FText::FromString(TEXT("The whole base needs level ground."));
				return false;
			}
			if (const auto* Site=Cast<AQRCrashClearing>(Ground.GetActor()))
			{
				const FVector Local=(Corner-Site->GetActorLocation())*.01;
				if (!Site->IsTerrain(Ground.GetComponent()) ||
					(Site->HasWildlands() && QRWildlands::Bank(Site->LayoutSeed,Local.X,Local.Y)<.5))
				{
					OutReason=FText::FromString(TEXT("Move the camp clear of the creek and wreckage."));
					return false;
				}
			}
		}
	}
	W->OverlapMultiByObjectType(
		Overlaps, Xform.GetLocation(), Xform.GetRotation(),
		ValidateObjTypes,
		FCollisionShape::MakeBox(Extent), Params);

	for (const FOverlapResult& O : Overlaps)
	{
		AActor* Other = O.GetActor();
		if (!Other) continue;
		if ((bTent || bFire) && Other->IsA<AQRWaterSource>())
		{
			OutReason=FText::FromString(TEXT("Choose a dry patch away from the water."));
			return false;
		}
		if (Other->FindComponentByClass<UQRBuildPieceTag>())
		{
			OutReason = FText::FromString(TEXT("Overlapping existing build piece"));
			return false;
		}
	}
	return true;
}

int32 UQRBuildModeComponent::CountAvailable(FName ItemId) const
{
	if (UQRInventoryComponent* Inv = GetOwnerInventory()) return Inv->CountItem(ItemId);
	return 0;
}

bool UQRBuildModeComponent::HasMaterialsFor(FName PieceId) const
{
	const FQRBuildPieceRow* Row = FindPieceRow(PieceId);
	if (!Row) return false;
	for (const FQRRecipeIngredient& Cost : Row->MaterialCost)
	{
		if (Cost.bIsReusable) continue;
		if (CountAvailable(Cost.ItemId) < Cost.Quantity) return false;
	}
	return true;
}

bool UQRBuildModeComponent::ConsumeMaterials(const TArray<FQRRecipeIngredient>& Cost)
{
	UQRInventoryComponent* Inv = GetOwnerInventory();
	if (!Inv) return false;
	// First pass: verify everything is present so we don't half-consume.
	for (const FQRRecipeIngredient& C : Cost)
	{
		if (C.bIsReusable) continue;
		if (Inv->CountItem(C.ItemId) < C.Quantity) return false;
	}
	// Second pass: actually consume.
	for (const FQRRecipeIngredient& C : Cost)
	{
		if (C.bIsReusable) continue;
		Inv->TryRemoveItem(C.ItemId, C.Quantity);
	}
	return true;
}

bool UQRBuildModeComponent::TryConfirmPlacement()
{
	if (!bBuildModeActive || !GhostActor || !GetOwner()) return false;
	const bool bCamp=CurrentPieceId==CookfireId() || CurrentPieceId==AQRFieldShelter::PieceId();
	if (bCamp && !GetOwner()->HasAuthority())
	{
		LastBlockerReason=FText::FromString(TEXT("Only the host can place camp equipment."));
		return false;
	}
	UpdateGhost();
	if (!bCurrentPlacementValid) { OnPlacementBlocked.Broadcast(LastBlockerReason); return false; }

	const FQRBuildPieceRow* Row = FindPieceRow(CurrentPieceId);
	if (!Row) return false;

	UStaticMesh* Mesh = Row->Mesh.LoadSynchronous();
	UClass* PieceClass = ResolvePieceClass(Row, CurrentPieceId);
	if (!Mesh && !PieceClass) return false;

	FText LockReason;
	if (!IsPieceUnlocked(CurrentPieceId, LockReason))
	{
		LastBlockerReason = LockReason;
		OnPlacementBlocked.Broadcast(LastBlockerReason);
		return false;
	}

	// Check, spawn, THEN consume: materials used to be taken before the
	// spawn, and a failed spawn refunded nothing.
	if (!HasMaterialsFor(CurrentPieceId))
	{
		LastBlockerReason = FText::FromString(TEXT("Missing materials at confirm time"));
		OnPlacementBlocked.Broadcast(LastBlockerReason);
		return false;
	}

	UWorld* W = GetWorld();
	if (!W) return false;

	const FTransform Xform(GhostActor->GetActorRotation(), GhostActor->GetActorLocation());
	AActor* Piece = SpawnPlacedPiece(W, Mesh, CurrentPieceId, Xform, FGuid::NewGuid(), PieceClass);
	if (!Piece) return false;

	if (!ConsumeMaterials(Row->MaterialCost))
	{
		Piece->Destroy();
		LastBlockerReason = FText::FromString(TEXT("Missing materials at confirm time"));
		OnPlacementBlocked.Broadcast(LastBlockerReason);
		return false;
	}

	if (bCamp)
	{
		if (auto* GM=W->GetAuthGameMode<AQRGameMode>(); GM && !GM->bCreativeMode)
			GM->CompleteMission(CurrentPieceId==CookfireId() ? TEXT("FIELD_FIRE") : TEXT("FIELD_SHELTER"));
	}
	OnPiecePlaced.Broadcast(Piece);
	if (bCamp) ExitBuildMode();

	// Structural pieces keep their preview for repeated placement.
	return true;
}

UClass* UQRBuildModeComponent::ResolvePieceClass(const FQRBuildPieceRow* Row, FName PieceId)
{
	if (PieceId==AQRFieldShelter::PieceId()) return AQRFieldShelter::StaticClass();
	if (PieceId==CookfireId()) return AQRCraftingBench::StaticClass();
	if (Row && !Row->ActorClass.IsNull())
	{
		if (UClass* Cls = Row->ActorClass.LoadSynchronous()) return Cls;
	}
	if (PieceId == StorageDepotPieceId()) return AQRDepotActor::StaticClass();
	if (PieceId == FarmPlotPieceId())     return AQRFarmPlotActor::StaticClass();
	if (PieceId == WeaponRackPieceId())   return AQRArmoryRackActor::StaticClass();
	if (AQRCraftingBench::FindStationSpec(PieceId)) return AQRCraftingBench::StaticClass();
	return nullptr;
}

FName UQRBuildModeComponent::RequiredResearchFor(FName PieceId) const
{
	FName NodeId = NAME_None;
	if (const FQRBuildPieceRow* Row = FindPieceRow(PieceId))
	{
		NodeId = Row->RequiredTechNodeId;
	}
	if (NodeId.IsNone())
	{
		if (const FQRStationSpec* Spec = AQRCraftingBench::FindStationSpec(PieceId))
		{
			NodeId = Spec->RequiredTechNodeId;
		}
	}
	return NodeId;
}

bool UQRBuildModeComponent::IsPieceUnlocked(FName PieceId, FText& OutReason) const
{
	OutReason = FText::GetEmpty();
	const FName NodeId = RequiredResearchFor(PieceId);
	if (NodeId.IsNone()) return true;

	const AGameStateBase* GS = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	const UQRResearchComponent* Research = GS ? GS->FindComponentByClass<UQRResearchComponent>() : nullptr;
	if (!Research || Research->IsTechUnlocked(NodeId)) return true;

	const UQRTechNode* Node = Research->GetNodeDefinition(NodeId);
	OutReason = FText::FromString(FString::Printf(TEXT("Requires research: %s"),
		Node ? *Node->DisplayName.ToString() : *NodeId.ToString()));
	return false;
}

AActor* UQRBuildModeComponent::SpawnPlacedPiece(UWorld* World, UStaticMesh* Mesh,
	FName PieceId, const FTransform& Xform, const FGuid& Guid, UClass* ActorClass)
{
	if (!World) return nullptr;

	if (ActorClass)
	{
		// Gameplay piece: the class owns its visuals and collision. Tag it
		// like any other piece so saves, restores and guard patrols see it.
		AActor* Piece = World->SpawnActorDeferred<AActor>(ActorClass, Xform, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Piece) return nullptr;
		// One bench class serves every crafting station: stamp which one
		// before BeginPlay runs (new placement and save restore both come
		// through here).
		if (AQRCraftingBench* Bench = Cast<AQRCraftingBench>(Piece))
		{
			Bench->ConfigureStation(PieceId);
		}
		Piece->FinishSpawning(Xform);
		UQRBuildPieceTag* Tag = NewObject<UQRBuildPieceTag>(Piece);
		Tag->PieceId   = PieceId;
		Tag->PieceGuid = Guid;
		Tag->RegisterComponent();
		return Piece;
	}

	if (!Mesh) return nullptr;

	// Spawn the placed piece as a generic AActor + mesh component +
	// UQRBuildPieceTag. Keeps the actor class simple while letting the
	// build system find pieces later via the tag component.
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AActor* Piece = World->SpawnActor<AActor>(AActor::StaticClass(), Xform, Params);
	if (!Piece) return nullptr;

	// Configure everything, root it and place it BEFORE registering. A bare
	// AActor has no root, so the spawn transform was dropped; the old order
	// then registered the component as Static and called SetWorldTransform,
	// which the engine refuses for a registered Static component in a live
	// world ("Mobility ... has to be 'Movable'") -- every piece landed at the
	// world origin. Mesh before mobility: a registered Static component also
	// refuses SetStaticMesh, should this ever be reordered.
	UStaticMeshComponent* SMC = NewObject<UStaticMeshComponent>(Piece);
	SMC->SetStaticMesh(Mesh);
	SMC->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	// Match the object type to the mobility — a runtime StaticMeshComponent
	// defaults to WorldDynamic, which the snap/overlap queries (and this
	// class's own AllStaticObjects searches) never saw.
	SMC->SetCollisionObjectType(ECC_WorldStatic);
	SMC->SetMobility(EComponentMobility::Static);
	Piece->SetRootComponent(SMC);
	SMC->SetWorldTransform(Xform);
	SMC->RegisterComponent();

	UQRBuildPieceTag* Tag = NewObject<UQRBuildPieceTag>(Piece);
	Tag->PieceId   = PieceId;
	Tag->PieceGuid = Guid;
	Tag->RegisterComponent();

	return Piece;
}

void UQRBuildModeComponent::CapturePieceState(const AActor* Piece, FQRBuildableSaveData& Out)
{
	if (const AQRDepotActor* Depot = Cast<AQRDepotActor>(Piece))
	{
		// Depot contents: the colony stockpile (harvests, mission rewards)
		// used to vanish on every load.
		FQRInventorySaveData Inv;
		FQRSaveSnapshot::CaptureInventory(Depot->Storage, Inv);
		Out.StoredItems = MoveTemp(Inv.Items);
	}
	else if (const AQRCraftingBench* Bench = Cast<AQRCraftingBench>(Piece))
	{
		if (Bench->Storage)
		{
			FQRInventorySaveData Inv;
			FQRSaveSnapshot::CaptureInventory(Bench->Storage, Inv);
			Out.StoredItems = MoveTemp(Inv.Items);
		}
		if (const UQRCraftingComponent* C = Bench->Crafting)
		{
			Out.CraftQueue         = C->RecipeQueue;
			Out.CraftRecipeId      = C->CurrentRecipeId;
			Out.CraftTimeRemaining = C->CurrentTaskTimeRemaining;
			Out.CraftTotalTime     = C->CurrentTaskTotalTime;
		}
		Out.ResearchProjectId = Bench->ResearchProjectId;
	}
	else if (const AQRFarmPlotActor* Plot = Cast<AQRFarmPlotActor>(Piece))
	{
		Out.CropSeedId       = Plot->PlantedSeedId;
		Out.CropYieldId      = Plot->CurrentYieldItemId;
		Out.CropGrowthHours  = Plot->GrowthProgressHours;
		Out.CropState        = static_cast<uint8>(Plot->BaseState);
		Out.bCropHarvestable = Plot->bHarvestable;
	}
}

void UQRBuildModeComponent::ApplyPieceState(AActor* Piece, const FQRBuildableSaveData& Saved)
{
	if (AQRDepotActor* Depot = Cast<AQRDepotActor>(Piece))
	{
		if (Depot->Storage && Saved.StoredItems.Num() > 0)
		{
			FQRInventorySaveData Inv;
			Inv.Items = Saved.StoredItems;
			FQRSaveSnapshot::ApplyInventory(Depot->Storage, Inv);
		}
	}
	else if (AQRCraftingBench* Bench = Cast<AQRCraftingBench>(Piece))
	{
		if (Bench->Storage && Saved.StoredItems.Num() > 0)
		{
			FQRInventorySaveData Inv;
			Inv.Items = Saved.StoredItems;
			FQRSaveSnapshot::ApplyInventory(Bench->Storage, Inv);
		}
		if (UQRCraftingComponent* C = Bench->Crafting)
		{
			C->RecipeQueue              = Saved.CraftQueue;
			C->CurrentRecipeId          = Saved.CraftRecipeId;
			C->CurrentTaskTotalTime     = FMath::Max(0.0f, Saved.CraftTotalTime);
			C->CurrentTaskTimeRemaining = FMath::Clamp(Saved.CraftTimeRemaining, 0.0f, C->CurrentTaskTotalTime);
		}
		Bench->ResearchProjectId = Saved.ResearchProjectId;
	}
	else if (AQRFarmPlotActor* Plot = Cast<AQRFarmPlotActor>(Piece))
	{
		Plot->PlantedSeedId       = Saved.CropSeedId;
		Plot->CurrentYieldItemId  = Saved.CropYieldId;
		Plot->GrowthProgressHours = Saved.CropGrowthHours;
		Plot->BaseState           = static_cast<EQREarthCropBaseState>(
			FMath::Min<uint8>(Saved.CropState, static_cast<uint8>(EQREarthCropBaseState::Mutated)));
		Plot->bHarvestable        = Saved.bCropHarvestable;
	}
}

int32 UQRBuildModeComponent::RestoreFromSave(UWorld* World, UDataTable* Catalog,
	const TArray<FQRBuildableSaveData>& Saved,
	TArray<FQRBuildableSaveData>* OutUnrestored)
{
	if (OutUnrestored) OutUnrestored->Reset();
	if (!World)
	{
		// Can't restore anything — everything is "unrestored" so the
		// caller keeps the data instead of losing the whole base.
		if (OutUnrestored) *OutUnrestored = Saved;
		return 0;
	}
	// No catalog is survivable now: the gameplay pieces (depot, farm plot,
	// weapon rack) resolve their class by id. Mesh pieces without a row
	// land in OutUnrestored as before.

	// Tear down whatever tagged pieces already exist — loading mid-session
	// must not duplicate the base.
	TArray<AActor*> ToDestroy;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->FindComponentByClass<UQRBuildPieceTag>())
		{
			ToDestroy.Add(*It);
		}
	}
	for (AActor* A : ToDestroy) A->Destroy();

	int32 Restored = 0;
	for (const FQRBuildableSaveData& S : Saved)
	{
		if (S.PieceId.IsNone()) continue;
		const FQRBuildPieceRow* Row = Catalog
			? Catalog->FindRow<FQRBuildPieceRow>(S.PieceId, TEXT("QRBuildRestore"), false) : nullptr;
		UStaticMesh* Mesh = Row ? Row->Mesh.LoadSynchronous() : nullptr;
		UClass* PieceClass = ResolvePieceClass(Row, S.PieceId);
		if (!Mesh && !PieceClass)
		{
			// Unresolvable today (catalog row missing / mesh not imported
			// yet). Hand it back so the next autosave RETAINS it — the old
			// silent skip meant one bad catalog reimport permanently
			// erased those pieces from the save.
			UE_LOG(LogTemp, Warning, TEXT("[QRBuild] Saved piece '%s' unresolvable — carried forward"),
				*S.PieceId.ToString());
			if (OutUnrestored) OutUnrestored->Add(S);
			continue;
		}

		const FTransform Xform(S.Rotation, S.Location);
		if (AActor* Piece = SpawnPlacedPiece(World, Mesh, S.PieceId, Xform,
			S.BuildableGuid.IsValid() ? S.BuildableGuid : FGuid::NewGuid(), PieceClass))
		{
			ApplyPieceState(Piece, S);
			++Restored;
		}
		else if (OutUnrestored)
		{
			OutUnrestored->Add(S);
		}
	}
	return Restored;
}
