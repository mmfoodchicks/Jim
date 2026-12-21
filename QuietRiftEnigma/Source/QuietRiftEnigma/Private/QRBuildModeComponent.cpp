#include "QRBuildModeComponent.h"
#include "QRBuildPieceTag.h"
#include "QRRemovalRules.h"
#include "QRHaulerComponent.h"
#include "QRItemInstance.h"
#include "QRFramePiece.h"
#include "InputCoreTypes.h"
#include "QRWorldItem.h"
#include "QRItemDefinition.h"
#include "QRItemCatalog.h"
#include "QRHUD.h"
#include "QRCharacter.h"
#include "QRNPCColonist.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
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
#include "Components/MeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"

// Dismantling camp stations. The decisions are QRRemoval's (QRRemovalRules.h);
// this reads the live actor into them and carries out the result.
namespace QRBuildRemoval
{
	static QRRemoval::Kind KindOf(const AActor* Piece)
	{
		if (!Piece) return QRRemoval::Kind::None;
		if (Piece->IsA<AQRDepotActor>()) return QRRemoval::Kind::Depot;
		if (Piece->IsA<AQRCraftingBench>()) return QRRemoval::Kind::Bench;   // the cookfire is a bench
		if (Piece->IsA<AQRFarmPlotActor>()) return QRRemoval::Kind::Plot;
		if (Piece->IsA<AQRArmoryRackActor>()) return QRRemoval::Kind::Rack;
		return QRRemoval::Kind::None;
	}

	static int32 UnitsIn(const UQRInventoryComponent* Inv)
	{
		int32 Units=0;
		if (Inv)
			for (const UQRItemInstance* Item : Inv->Items)
				if (Item && Item->IsValid()) Units+=FMath::Max(0,Item->Quantity);
		return Units;
	}

	static FString Blocker(const AActor* Piece,QRRemoval::Kind Station)
	{
		QRRemoval::State Now;
		if (const AQRDepotActor* Depot=Cast<AQRDepotActor>(Piece)) Now.StoredUnits=UnitsIn(Depot->Storage);
		else if (const AQRCraftingBench* Bench=Cast<AQRCraftingBench>(Piece))
		{
			Now.StoredUnits=UnitsIn(Bench->Storage);
			if (const UQRCraftingComponent* Craft=Bench->Crafting)
			{
				Now.bCrafting=!Craft->CurrentRecipeId.IsNone();
				Now.Queued=Craft->RecipeQueue.Num();
			}
			Now.bResearching=!Bench->ResearchProjectId.IsNone();
		}
		else if (const AQRArmoryRackActor* Rack=Cast<AQRArmoryRackActor>(Piece))
			Now.KitsOut=FMath::Max(0,Rack->MaxKits-Rack->GetKitsAvailable());
		const char* Why=QRRemoval::Blocker(Station,Now);
		return Why ? FString(ANSI_TO_TCHAR(Why)) : FString();
	}

	// Shown with the first press, so the second is an informed one.
	static FString Warning(const AActor* Piece)
	{
		if (const AQRFarmPlotActor* Plot=Cast<AQRFarmPlotActor>(Piece))
		{
			if (Plot->bHarvestable) return TEXT("   /   The ripe crop is left on the ground");
			if (!Plot->PlantedSeedId.IsNone())
				return FString::Printf(TEXT("   /   The crop (%d%% grown) is lost"),
					FMath::RoundToInt(100.f*FMath::Clamp(Plot->GrowthProgressHours/FMath::Max(Plot->GrowthHours,1.f),0.f,1.f)));
		}
		else if (const AQRCraftingBench* Bench=Cast<AQRCraftingBench>(Piece))
		{
			if (UnitsIn(Bench->Storage)>0) return TEXT("   /   Supplies inside are left on the ground");
		}
		return FString();
	}

	static void DropAt(UWorld* World,const FVector& At,const UQRItemDefinition* Def,int32 Count)
	{
		if (!World || !Def || Count<=0) return;
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AQRWorldItem* Drop=World->SpawnActor<AQRWorldItem>(AQRWorldItem::StaticClass(),At,FRotator::ZeroRotator,Params))
			Drop->InitializeFrom(Def,Count);
	}

	static void Vacate(AActor* Piece)
	{
		UWorld* World=Piece ? Piece->GetWorld() : nullptr;
		if (!World) return;
		const FVector At=Piece->GetActorLocation()+FVector(0,0,45);
		if (AQRCraftingBench* Bench=Cast<AQRCraftingBench>(Piece))
		{
			// Hauler-delivered inputs: nothing else can take them back out.
			if (UQRInventoryComponent* Store=Bench->Storage)
			{
				TMap<FName,int32> Held;
				for (const UQRItemInstance* Item : Store->Items)
					if (Item && Item->IsValid()) Held.FindOrAdd(Item->Definition->ItemId)+=Item->Quantity;
				for (const TPair<FName,int32>& Pair : Held)
					if (Store->TryRemoveItem(Pair.Key,Pair.Value))
						DropAt(World,At,UQRItemDefinition::FindById(Pair.Key),Pair.Value);
			}
		}
		else if (AQRFarmPlotActor* Plot=Cast<AQRFarmPlotActor>(Piece))
		{
			// A ripe crop is the farmer's usual harvest, set down where it grew.
			if (Plot->bHarvestable)
				DropAt(World,At,UQRItemDefinition::FindById(Plot->CurrentYieldItemId),
					GetDefault<AQRNPCColonist>()->HarvestYieldPerPlot);
		}
		for (TActorIterator<AQRNPCColonist> It(World); It; ++It)
			if (UQRHaulerComponent* Route=It->FindComponentByClass<UQRHaulerComponent>())
				Route->ReleaseFrom(Piece);
	}
}

UQRBuildModeComponent::UQRBuildModeComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false; // ticks only while in build mode
	SetIsReplicatedByDefault(false); // local preview, host-only placement
}

void UQRBuildModeComponent::BeginPlay()
{
	Super::BeginPlay();
	if (!PieceCatalog) PieceCatalog = LoadDefaultPieceCatalog();
	FrameRows=AQRFramePiece::Plans();
	if (PieceCatalog)
	{
		for (auto& Pair : FrameRows)
		{
			const auto* Row=PieceCatalog->FindRow<FQRBuildPieceRow>(Pair.Key,TEXT("FramePlans"),false);
			if (!Row) continue;
			Pair.Value.RequiredTechNodeId=Row->RequiredTechNodeId;
			if (!Row->Mesh.IsNull()) Pair.Value.Mesh=Row->Mesh;
			if (!Row->MaterialCost.IsEmpty()) Pair.Value.MaterialCost=Row->MaterialCost;
		}
	}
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
	for (const auto& Pair : AQRFramePiece::Plans()) Ids.AddUnique(Pair.Key);
	Ids.AddUnique(AQRBedroll::BedrollId());
	Ids.AddUnique(CookfireId());
	Ids.AddUnique(AQRFieldShelter::PieceId());
	return Ids;
}

const FQRBuildPieceRow* UQRBuildModeComponent::FindPieceRow(FName PieceId) const
{
	if (const auto* Plan=FrameRows.Find(PieceId)) return Plan;
	if (PieceId==AQRBedroll::BedrollId())
	{
		static const FQRBuildPieceRow Bed=[]()
		{
			FQRBuildPieceRow Row;
			Row.DisplayName=FText::FromString(TEXT("Woven bedroll"));
			Row.Category=EQRBuildCategory::Structural;
			Row.RequiredTechNodeId=TEXT("TN_PRIM_CORDAGE");
			Row.Mesh=TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube")));
			Row.MaterialCost.Add({FName(TEXT("MAT_FIBER_BUNDLE")),3,false});
			Row.MaterialCost.Add({FName(TEXT("MAT_BINDING_ROPE")),1,false});
			return Row;
		}();
		return &Bed;
	}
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
	PlanFilter=0;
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
	UStaticMesh* Mesh = AQRFramePiece::MeshFor(PieceId,Row);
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
			UpdateGhost();
		}
	}
	if (!GhostActor)
	{
		LastBlockerReason=FText::FromString(TEXT("Preview unavailable. Check the mesh import."));
		CurrentPieceId=NAME_None;
		OnPlacementBlocked.Broadcast(LastBlockerReason);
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
	SMC->SetCastShadow(false);
	GhostActor->SetRootComponent(SMC);
	SMC->SetCanEverAffectNavigation(false);
	SMC->RegisterComponent();
	if (AQRFramePiece::Plans().Contains(CurrentPieceId))
	{
		SMC->SetVisibility(false);
		AQRFramePiece::Preview(GhostActor,Mesh,CurrentPieceId);
	}
	else if (CurrentPieceId==AQRFieldShelter::PieceId() || CurrentPieceId==AQRBedroll::BedrollId())
	{
		SMC->SetVisibility(false);
		AQRFieldShelter::Dress(GhostActor,CurrentPieceId==AQRBedroll::BedrollId());
	}

	if (!GhostMaterialValid || !GhostMaterialInvalid)
	{
		if (auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
			PreviewTint=UMaterialInstanceDynamic::Create(Base,this);
	}
	UpdateGhostMaterial(false);
}

void UQRBuildModeComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	DestroyGhost();
	Super::EndPlay(Reason);
}

void UQRBuildModeComponent::DestroyGhost()
{
	Readout(nullptr);
	RemovalTarget.Reset();
	PreviewState=-1;
	ReadoutDelay=0.f;
	PreviewTint=nullptr;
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
	if (PreviewState==int32(bValid)) return;
	PreviewState=int32(bValid);
	UMaterialInterface* Mat=bValid ? GhostMaterialValid.Get() : GhostMaterialInvalid.Get();
	if (!Mat && PreviewTint)
	{
		PreviewTint->SetVectorParameterValue(TEXT("Color"),bValid ?
			FLinearColor(.05f,.76f,.65f) : FLinearColor(.96f,.24f,.11f));
		Mat=PreviewTint;
	}
	if (!Mat) return;
	TInlineComponentArray<UMeshComponent*> Views(GhostActor.Get());
	for (auto* View : Views)
		for (int32 I=0; I<View->GetNumMaterials(); ++I) View->SetMaterial(I,Mat);
}

void UQRBuildModeComponent::Readout(const FQRBuildPieceRow* Row)
{
	auto* Character=Cast<AQRCharacter>(GetOwner());
	auto* PC=Character ? Cast<APlayerController>(Character->GetController()) : nullptr;
	auto* HUD=PC && PC->IsLocalController() ? Cast<AQRHUD>(PC->GetHUD()) : nullptr;
	if (!HUD) return;
	if (!Row || Character->GetTopOpenModal())
	{
		HUD->SetBuildReadout(TEXT(""),TEXT(""),TEXT(""),false);
		return;
	}
	TArray<FString> Costs;
	if (IsCreative()) Costs.Add(TEXT("Creative   /   Unlimited materials"));
	else for (const auto& Cost : Row->MaterialCost)
	{
		if (!Cost.bIsReusable) Costs.Add(FString::Printf(TEXT("%s  %d/%d"),
			*FQRItemCatalog::DisplayNameOf(Cost.ItemId).ToString(),CountAvailable(Cost.ItemId),Cost.Quantity));
	}
	FString Title=Row->DisplayName.IsEmpty() ? FQRItemCatalog::PrettyName(CurrentPieceId) : Row->DisplayName.ToString();
	FString Status=bCurrentPlacementValid ? AQRFramePiece::Hint(CurrentPieceId) : LastBlockerReason.ToString();
	if (Status.IsEmpty()) Status=TEXT("Ready to place");
	if (bCurrentPlacementValid && AQRFramePiece::CrewBuildable(CurrentPieceId)) Status+=TEXT("   /   Shift + click to assign crew");
	HUD->SetBuildReadout(Title,Status,FString::Join(Costs,TEXT("    /    ")),bCurrentPlacementValid);
}

void UQRBuildModeComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (bBuildModeActive && !CurrentPieceId.IsNone() && GhostActor)
	{
		UpdateGhost();
		ReadoutDelay-=DeltaTime;
		if (ReadoutDelay<=0.f || LastBlockerReason.ToString()!=PreviousStatus)
		{
			PreviousStatus=LastBlockerReason.ToString();
			ReadoutDelay=.12f;
			Readout(FindPieceRow(CurrentPieceId));
		}
	}
}

void UQRBuildModeComponent::UpdateGhost()
{
	bCurrentPlacementValid=false;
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
	const bool bFrame=AQRFramePiece::Plans().Contains(CurrentPieceId);
	const FVector End=Start+Forward*(bFrame ? FMath::Max(750.f,PlacementDistance) : PlacementDistance);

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
	const bool bCamp=CurrentPieceId==CookfireId() || CurrentPieceId==AQRFieldShelter::PieceId() ||
		CurrentPieceId==AQRBedroll::BedrollId();
	FText Reason;
	bool bGeomOK=false;
	if (bFrame)
		bGeomOK=AQRFramePiece::Solve(W,CurrentPieceId,Start,Hit,TargetLoc,TargetRot,Reason);
	else if (!bCamp && FindSnapTransform(TargetLoc, SnapLoc, SnapRot))
	{
		TargetLoc = SnapLoc;
		TargetRot = SnapRot;
		TargetRot.Yaw += CurrentGhostYaw;
	}

	GhostActor->SetActorLocation(TargetLoc);
	GhostActor->SetActorRotation(TargetRot);

	// Validate (no overlap with other pieces, materials available).
	if (!bFrame)
	{
		if (!bHit) Reason=FText::FromString(TEXT("Aim at a solid surface."));
		else bGeomOK=ValidatePlacement(TargetLoc,TargetRot,Row->Mesh.LoadSynchronous(),Reason);
	}
	if (bCamp && (!bHit || Hit.ImpactNormal.Z<.93 || !Hit.GetComponent() ||
		Hit.GetComponent()->GetCollisionObjectType()!=ECC_WorldStatic))
	{
		bGeomOK=false;
		Reason=FText::FromString(TEXT("Aim at fairly level ground."));
	}
	const bool bMatsOK    = HasMaterialsFor(CurrentPieceId);
	if (!bMatsOK) Reason = FText::FromString(TEXT("Missing materials"));
	if (!O->HasAuthority()) Reason=FText::FromString(TEXT("Only the host can build."));
	bCurrentPlacementValid = bGeomOK && bMatsOK && O->HasAuthority();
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

	const bool bBed=CurrentPieceId==AQRBedroll::BedrollId();
	const bool bTent=CurrentPieceId==AQRFieldShelter::PieceId();
	const bool bFire=CurrentPieceId==CookfireId();
	const FBox LocalBounds = bBed ? FBox(FVector(-103,-46,0),FVector(103,46,20)) :
		bTent ? FBox(FVector(-132,-101,0),FVector(132,101,155)) :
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
	if (bBed)
	{
		FHitResult Roof;
		W->LineTraceSingleByChannel(Roof,Location+FVector(0,0,25),Location+FVector(0,0,335),ECC_Visibility,Params);
		const auto* Cover=Cast<AQRFramePiece>(Roof.GetActor());
		if (!Cover || !Cover->ProvidesCover())
		{
			OutReason=FText::FromString(TEXT("Place your bedroll beneath a cabin roof."));
			return false;
		}
	}
	if (bTent || bFire || bBed)
	{
		const FVector Foot=bBed ? FVector(98,42,0) : bTent ? FVector(105,87,0) : FVector(38,38,0);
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
		if ((bTent || bFire || bBed) && Other->IsA<AQRWaterSource>())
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

bool UQRBuildModeComponent::IsCreative() const
{
	const auto* GM=GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	return GM && GM->bCreativeMode;
}

static TMap<FName,int32> QRBuildTotals(const TArray<FQRRecipeIngredient>& Cost)
{
	TMap<FName,int32> Totals;
	for (const auto& C : Cost)
		if (!C.bIsReusable && C.Quantity>0) Totals.FindOrAdd(C.ItemId)+=C.Quantity;
	return Totals;
}

bool UQRBuildModeComponent::HasMaterialsFor(FName PieceId) const
{
	const FQRBuildPieceRow* Row=FindPieceRow(PieceId);
	if (!Row) return false;
	if (IsCreative()) return true;
	for (const auto& Entry : QRBuildTotals(Row->MaterialCost))
		if (CountAvailable(Entry.Key)<Entry.Value) return false;
	return true;
}

bool UQRBuildModeComponent::ConsumeMaterials(const TArray<FQRRecipeIngredient>& Cost)
{
	if (IsCreative()) return true;
	auto* Inv=GetOwnerInventory();
	if (!Inv) return false;
	const auto Totals=QRBuildTotals(Cost);
	for (const auto& Entry : Totals)
		if (Inv->CountItem(Entry.Key)<Entry.Value) return false;
	for (const auto& Entry : Totals)
		if (!Inv->TryRemoveItem(Entry.Key,Entry.Value)) return false;
	return true;
}

bool UQRBuildModeComponent::TryConfirmPlacement()
{
	if (!bBuildModeActive || !GhostActor || !GetOwner()) return false;
	const bool bCamp=CurrentPieceId==CookfireId() || CurrentPieceId==AQRFieldShelter::PieceId() ||
		CurrentPieceId==AQRBedroll::BedrollId();
	if (!GetOwner()->HasAuthority())
	{
		LastBlockerReason=FText::FromString(TEXT("Only the host can build."));
		return false;
	}
	UpdateGhost();
	if (!bCurrentPlacementValid) { OnPlacementBlocked.Broadcast(LastBlockerReason); return false; }

	const FQRBuildPieceRow* Row = FindPieceRow(CurrentPieceId);
	if (!Row) return false;

	UStaticMesh* Mesh = AQRFramePiece::MeshFor(CurrentPieceId,Row);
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
	AActor* Piece=AQRFramePiece::Plans().Contains(CurrentPieceId)
		? AQRFramePiece::Place(W,Mesh,CurrentPieceId,Xform,FGuid::NewGuid())
		: SpawnPlacedPiece(W,Mesh,CurrentPieceId,Xform,FGuid::NewGuid(),PieceClass);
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
	if (auto* Frame=Cast<AQRFramePiece>(Piece))
	{
		const auto* BuilderPawn=Cast<APawn>(GetOwner());
		const auto* BuilderPC=BuilderPawn ? Cast<APlayerController>(BuilderPawn->GetController()) : nullptr;
		if (BuilderPC && AQRFramePiece::CrewBuildable(CurrentPieceId) &&
			(BuilderPC->IsInputKeyDown(EKeys::LeftShift) || BuilderPC->IsInputKeyDown(EKeys::RightShift)))
			Frame->RestoreWall(0.f,1.f,0.f);
		else
		{
			Frame->Assemble();
			if (AQRFramePiece::CrewBuildable(CurrentPieceId))
				if (auto* Mode=W->GetAuthGameMode<AQRGameMode>()) Mode->RecordWall(Frame->Guid());
		}
	}
	// Camp stations salvage by the same half-cost rule as frame pieces.
	if (!IsCreative() && (Piece->IsA<AQRFramePiece>() || Piece->IsA<AQRFieldShelter>() ||
		QRBuildRemoval::KindOf(Piece)!=QRRemoval::Kind::None))
		if (auto* Paid=Piece->FindComponentByClass<UQRBuildPieceTag>())
			for (const auto& Cost : QRBuildTotals(Row->MaterialCost))
				if (Cost.Value>=2) Paid->Salvage.Add(Cost.Key,Cost.Value/2);
	RemovalTarget.Reset();
	if (Piece->IsA<AQRCraftingBench>() || Piece->IsA<AQRFarmPlotActor>())
		for (TActorIterator<AQRNPCColonist> It(W); It; ++It)
			if (It->CanWorkJob()) It->RefreshWorkPost();
	OnPiecePlaced.Broadcast(Piece);
	if (bCamp) ExitBuildMode();
	else UpdateGhost();

	// Structural pieces keep their preview for repeated placement.
	return true;
}

UClass* UQRBuildModeComponent::ResolvePieceClass(const FQRBuildPieceRow* Row, FName PieceId)
{
	if (PieceId==AQRBedroll::BedrollId()) return AQRBedroll::StaticClass();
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
	if (IsCreative()) return true;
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
	if (const auto* Frame=Cast<AQRFramePiece>(Piece))
	{
		Out.bFramed=true;
		Out.bDoorOpen=Frame->IsOpen();
		Out.bLampOff=Frame->LampOff();
		Out.WallProgress=Frame->Completion();
		Out.ExposureHours=Frame->WeatherHours();
		Out.Health=Frame->Integrity();
	}
	if (const auto* Paid=Piece->FindComponentByClass<UQRBuildPieceTag>()) Out.Salvage=Paid->Salvage;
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
		UStaticMesh* Mesh = AQRFramePiece::MeshFor(S.PieceId,Row);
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
		const FGuid Guid=S.BuildableGuid.IsValid() ? S.BuildableGuid : FGuid::NewGuid();
		AActor* Piece=S.bFramed
			? AQRFramePiece::Place(World,Mesh,S.PieceId,Xform,Guid,S.bDoorOpen)
			: SpawnPlacedPiece(World,Mesh,S.PieceId,Xform,Guid,PieceClass);
		if (Piece)
		{
			if (auto* Frame=Cast<AQRFramePiece>(Piece))
			{
				Frame->SetLampOff(S.bLampOff);
				Frame->RestoreWall(S.WallProgress,S.Health,S.ExposureHours);
			}
			if (auto* Paid=Piece->FindComponentByClass<UQRBuildPieceTag>()) Paid->Salvage=S.Salvage;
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

FText UQRBuildModeComponent::RequestRemoval(AActor* Piece)
{
	if (!bBuildModeActive || !GetOwner() || !GetOwner()->HasAuthority() || !IsValid(Piece))
	{
		RemovalTarget.Reset();
		return FText::FromString(TEXT("Aim at a nearby cabin piece."));
	}
	const auto* Paid=Piece->FindComponentByClass<UQRBuildPieceTag>();
	const auto* Frame=Cast<AQRFramePiece>(Piece);
	const QRRemoval::Kind Station=QRBuildRemoval::KindOf(Piece);
	if (!Paid || (!Frame && !Piece->IsA<AQRFieldShelter>() && Station==QRRemoval::Kind::None))
	{
		RemovalTarget.Reset();
		return FText::FromString(TEXT("Only camp structures you built can be dismantled."));
	}
	const FString Reason=Frame ? Frame->RemovalBlocker() :
		Station!=QRRemoval::Kind::None ? QRBuildRemoval::Blocker(Piece,Station) : FString();
	if (!Reason.IsEmpty()) { RemovalTarget.Reset(); return FText::FromString(Reason); }
	const double Now=GetWorld()->GetTimeSeconds();
	if (RemovalTarget.Get()!=Piece || Now>RemovalUntil)
	{
		RemovalTarget=Piece;
		RemovalUntil=Now+4.;
		TArray<FString> Refund;
		for (const auto& Pair : Paid->Salvage)
			Refund.Add(FString::Printf(TEXT("%d %s"),Pair.Value,*FQRItemCatalog::DisplayNameOf(Pair.Key).ToString()));
		const auto* Plan=FindPieceRow(Paid->PieceId);
		// What goes with the station is said before the second press.
		const FString Warning=Station!=QRRemoval::Kind::None ? QRBuildRemoval::Warning(Piece) : FString();
		return FText::FromString(FString::Printf(TEXT("F again to dismantle %s   /   %s%s"),
			Plan ? *Plan->DisplayName.ToString() : TEXT("piece"),
			Refund.IsEmpty() ? TEXT("No salvage") : *FString::Join(Refund,TEXT(", ")),*Warning));
	}
	RemovalTarget.Reset();
	const auto Refund=Paid->Salvage;
	// Before the actor goes: set its loose contents on the ground and let
	// go of anyone working at it, so nothing and nobody is left pointing
	// at a destroyed station.
	if (Station!=QRRemoval::Kind::None) QRBuildRemoval::Vacate(Piece);
	const bool bWorkSite=Piece->IsA<AQRCraftingBench>() || Piece->IsA<AQRFarmPlotActor>();
	if (!Piece->Destroy()) return FText::FromString(TEXT("Cannot remove this piece."));
	// The same refresh a new bench or plot gets: workers posted here find
	// the next one, or go home. Raids re-read the colony anchor on arrival,
	// so a dismantled depot hands the anchor to the next depot, the
	// colonists or the nearest build piece by itself.
	if (bWorkSite)
		for (TActorIterator<AQRNPCColonist> It(GetWorld()); It; ++It)
			if (It->CanWorkJob()) It->RefreshWorkPost();
	for (const auto& Pair : Refund)
	{
		const auto* Def=UQRItemDefinition::FindById(Pair.Key);
		if (!Def) continue;
		int32 Left=Pair.Value;
		if (auto* Inv=GetOwnerInventory()) Inv->TryAddByDefinition(Def,Pair.Value,Left);
		if (Left>0)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			const FVector At=GetOwner()->GetActorLocation()+GetOwner()->GetActorForwardVector()*65.;
			if (auto* Drop=GetWorld()->SpawnActor<AQRWorldItem>(AQRWorldItem::StaticClass(),At,FRotator::ZeroRotator,Params))
				Drop->InitializeFrom(Def,Left);
		}
	}
	return FText::FromString(TEXT("Piece dismantled."));
}
