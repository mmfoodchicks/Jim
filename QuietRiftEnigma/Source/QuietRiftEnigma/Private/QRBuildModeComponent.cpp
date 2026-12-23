#include "QRBuildModeComponent.h"
#include "QRBuildPieceTag.h"
#include "QRRemovalRules.h"
#include "QRBuildSupplyRules.h"
#include "QRBuildPieceActor.h"
#include "QRGameState.h"
#include "QRHaulerComponent.h"
#include "QRItemInstance.h"
#include "QRFramePiece.h"
#include "QRArrowEffects.h"
#include "QRDefencePiece.h"
#include "QRPenPiece.h"
#include "QRCampPiece.h"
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
#include "QRCartographyBoard.h"
#include "QRWashStand.h"
#include "QREscapeCraft.h"
#include "QRFoodStore.h"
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
#include "QRPowerPiece.h"
#include "QRCraftingBench.h"
#include "QRCraftingComponent.h"
#include "QRResearchComponent.h"
#include "QRKeys.h"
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
		if (Piece->IsA<AQRCartographyBoard>()) return QRRemoval::Kind::Board;   // the map itself is kept elsewhere
		if (Piece->IsA<AQRWashStand>()) return QRRemoval::Kind::Board;          // holds nothing either
		if (Piece->IsA<AQRDefencePiece>()) return QRRemoval::Kind::Defence;
		if (Piece->IsA<AQRPenPiece>()) return QRRemoval::Kind::Pen;
		if (Piece->IsA<AQRCampPiece>()) return QRRemoval::Kind::Board;   // the water in it runs away, the first press says so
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
			Now.KitsOut=Rack->GetKitsCheckedOut();
		else if (const AQRDefencePiece* Place=Cast<AQRDefencePiece>(Piece)) Now.PeopleIn=Place->PeopleIn();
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
					FMath::RoundToInt(100.f*FMath::Clamp(Plot->GrowthProgressHours/Plot->CycleHours(),0.f,1.f)));
		}
		else if (const AQRCraftingBench* Bench=Cast<AQRCraftingBench>(Piece))
		{
			if (UnitsIn(Bench->Storage)>0) return TEXT("   /   Supplies inside are left on the ground");
			if (Bench->Crafting && Bench->Crafting->bStabilizerFitted) return TEXT("   /   The stabilizer is left on the ground");
		}
		else if (const AQRArmoryRackActor* Rack=Cast<AQRArmoryRackActor>(Piece))
		{
			if (Rack->GetKitsAvailable()>0) return TEXT("   /   The kits on it are left on the ground");
		}
		else if (const AQRDefencePiece* Place=Cast<AQRDefencePiece>(Piece))
		{
			const FString Said=Place->RemovalWarning();
			if (!Said.IsEmpty()) return TEXT("   /   ")+Said;
		}
		else if (const AQRPenPiece* Pen=Cast<AQRPenPiece>(Piece))
		{
			const FString Said=Pen->RemovalWarning();
			if (!Said.IsEmpty()) return TEXT("   /   ")+Said;
		}
		else if (const AQRCampPiece* Thing=Cast<AQRCampPiece>(Piece))
		{
			const FString Said=Thing->RemovalWarning();
			if (!Said.IsEmpty()) return TEXT("   /   ")+Said;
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
			Bench->SpillWork();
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
					FMath::Max(1,FMath::FloorToInt32(Plot->Pieces(float(GetDefault<AQRNPCColonist>()->HarvestYieldPerPlot)))));
		}
		else if (AQRArmoryRackActor* Rack=Cast<AQRArmoryRackActor>(Piece))
		{
			const int32 Kits=Rack->CaptureStock();
			Rack->ApplyStock(0);
			DropAt(World,At,UQRItemDefinition::FindById(AQRArmoryRackActor::KitItemId()),Kits);
		}
		else if (AQRDefencePiece* Place=Cast<AQRDefencePiece>(Piece)) Place->Spill();
		else if (AQRPenPiece* Pen=Cast<AQRPenPiece>(Piece)) Pen->Spill();
		for (TActorIterator<AQRNPCColonist> It(World); It; ++It)
			if (UQRHaulerComponent* Route=It->FindComponentByClass<UQRHaulerComponent>())
				Route->ReleaseFrom(Piece);
	}
}

UQRBuildModeComponent::UQRBuildModeComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false; // ticks only while in build mode
	// No replicated state: the preview is local. Replicated so a guest's
	// placement and dismantle requests (server RPCs) have a channel.
	SetIsReplicatedByDefault(true);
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
	for (const auto& Pair : AQRPowerPiece::Plans()) Ids.AddUnique(Pair.Key);
	Ids.AddUnique(AQRCartographyBoard::PieceId());
	Ids.AddUnique(AQRWashStand::PieceId());
	Ids.AddUnique(AQREscapeCraft::PieceId());
	for (const auto& Pair : AQRFoodStore::Plans()) Ids.AddUnique(Pair.Key);
	for (const auto& Pair : AQRDefencePiece::Plans()) Ids.AddUnique(Pair.Key);
	for (const auto& Pair : AQRPenPiece::Plans()) Ids.AddUnique(Pair.Key);
	for (const auto& Pair : AQRCampPiece::Plans()) Ids.AddUnique(Pair.Key);
	// A catalogue seeded before the Remnant Printer still lists the lathe.
	Ids.Remove(AQRCraftingBench::RemnantLathePieceId());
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
	if (PieceId.IsNone()) return nullptr;
	const FQRBuildPieceRow* Authored = PieceCatalog ? PieceCatalog->FindRow<FQRBuildPieceRow>(PieceId, TEXT("QRBuild"), false) : nullptr;
	// Power pieces, the map board and the escape craft work before the build
	// table is seeded again: a table row wins, the native plan stands in.
	if (Authored) return Authored;
	if (PieceId==AQREscapeCraft::PieceId()) return &AQREscapeCraft::Plan();
	if (PieceId==AQRWashStand::PieceId()) return &AQRWashStand::Plan();
	if (AQRFoodStore::IsFoodPiece(PieceId)) return AQRFoodStore::Plans().Find(PieceId);
	if (AQRDefencePiece::IsDefencePiece(PieceId)) return AQRDefencePiece::Plans().Find(PieceId);
	if (AQRPenPiece::IsPenPiece(PieceId)) return AQRPenPiece::Plans().Find(PieceId);
	if (AQRCampPiece::IsCampThing(PieceId)) return AQRCampPiece::Plans().Find(PieceId);
	return PieceId==AQRCartographyBoard::PieceId() ? &AQRCartographyBoard::Plan() : AQRPowerPiece::Plans().Find(PieceId);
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
	else if (CurrentPieceId==AQRCartographyBoard::PieceId())
	{
		SMC->SetVisibility(false);
		AQRCartographyBoard::Dress(GhostActor);
	}
	else if (CurrentPieceId==AQRWashStand::PieceId())
	{
		SMC->SetVisibility(false);
		AQRWashStand::Dress(GhostActor);
	}
	else if (CurrentPieceId==AQREscapeCraft::PieceId())
	{
		SMC->SetVisibility(false);
		AQREscapeCraft::Dress(GhostActor);
	}
	else if (AQRFoodStore::IsFoodPiece(CurrentPieceId))
	{
		SMC->SetVisibility(false);
		AQRFoodStore::Dress(GhostActor,CurrentPieceId);
	}
	else if (AQRDefencePiece::IsDefencePiece(CurrentPieceId))
	{
		SMC->SetVisibility(false);
		AQRDefencePiece::Preview(*GhostActor,CurrentPieceId);
	}
	else if (AQRPenPiece::IsPenPiece(CurrentPieceId))
	{
		SMC->SetVisibility(false);
		AQRPenPiece::Preview(*GhostActor,CurrentPieceId);
	}
	else if (AQRCampPiece::IsCampThing(CurrentPieceId))
	{
		SMC->SetVisibility(false);
		AQRCampPiece::Preview(*GhostActor,CurrentPieceId);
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
		if (!Cost.bIsReusable) Costs.Add(CostLine(Cost));
	}
	FString Title=Row->DisplayName.IsEmpty() ? FQRItemCatalog::PrettyName(CurrentPieceId) : Row->DisplayName.ToString();
	FString Status=!bCurrentPlacementValid ? LastBlockerReason.ToString() :
		AQRDefencePiece::IsDefencePiece(CurrentPieceId) ? AQRDefencePiece::Hint(CurrentPieceId) :
		AQRPenPiece::IsPenPiece(CurrentPieceId) ? AQRPenPiece::Hint(CurrentPieceId) :
		AQRCampPiece::IsCampThing(CurrentPieceId) ? AQRCampPiece::Hint(CurrentPieceId) : AQRFramePiece::Hint(CurrentPieceId);
	if (bCurrentPlacementValid && GhostActor)
		if (const AQRFramePiece* Old=AQRFramePiece::Replaced(GetWorld(),CurrentPieceId,GhostActor->GetActorLocation()))
			if (const FQRBuildPieceRow* Was=AQRFramePiece::Plans().Find(Old->PlanId()))
				Status=FString::Printf(TEXT("Takes the place of the %s   /   Half of it comes back"),*Was->DisplayName.ToString().ToLower());
	if (Status.IsEmpty()) Status=TEXT("Ready to place");
	if (bCurrentPlacementValid && AQRFramePiece::CrewBuildable(CurrentPieceId)) Status+=TEXT("   /   Shift + click to assign crew");
	HUD->SetBuildReadout(Title,QRKeys::Say(Status),FString::Join(Costs,TEXT("    /    ")),bCurrentPlacementValid);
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

	FVector  TargetLoc = FVector::ZeroVector;
	FRotator TargetRot = FRotator::ZeroRotator;
	FText Reason;
	const bool bGeomOK=SolvePlacement(CurrentPieceId,Cam->GetComponentLocation(),Cam->GetForwardVector(),
		CurrentGhostYaw,TargetLoc,TargetRot,Reason);
	GhostActor->SetActorLocation(TargetLoc);
	GhostActor->SetActorRotation(TargetRot);

	// The cost is counted at the ghost: the pack plus the depots that
	// reach this spot. Host and guest run the same check; the host runs it
	// again when a guest asks to place.
	const bool bMatsOK=HasMaterialsFor(CurrentPieceId);
	if (!bMatsOK) Reason=MissingMaterialText(CurrentPieceId);
	bCurrentPlacementValid = bGeomOK && bMatsOK;
	LastBlockerReason      = bCurrentPlacementValid ? FText::GetEmpty() : Reason;
	UpdateGhostMaterial(bCurrentPlacementValid);
}

bool UQRBuildModeComponent::IsCampPiece(FName PieceId)
{
	return PieceId==CookfireId() || PieceId==AQRFieldShelter::PieceId() || PieceId==AQRBedroll::BedrollId();
}

bool UQRBuildModeComponent::SolvePlacement(FName PieceId, const FVector& Eye, const FVector& Aim, float Yaw,
	FVector& OutLocation, FRotator& OutRotation, FText& OutReason) const
{
	const FQRBuildPieceRow* Row=FindPieceRow(PieceId);
	AActor* Builder=GetOwner();
	UWorld* W=GetWorld();
	OutLocation=Eye;
	OutRotation=FRotator(0.0f,Yaw,0.0f);
	if (!Row || !Builder || !W)
	{
		OutReason=FText::FromString(TEXT("Unknown plan."));
		return false;
	}
	const bool bFrame=AQRFramePiece::Plans().Contains(PieceId);
	// A pen's middle lies well ahead of its builder.
	const float Ahead=float(QRPen::Yard(AQRPenPiece::KindOf(PieceId)).AheadCm);
	const FVector End=Eye+Aim*(bFrame ? FMath::Max(750.f,PlacementDistance) : FMath::Max(Ahead,PlacementDistance));

	// Default placement: at PlacementDistance straight ahead, on whatever
	// the trace hits (ground / wall / existing piece).
	FHitResult Hit;
	FCollisionQueryParams P(SCENE_QUERY_STAT(QRBuildGhost), false, Builder);
	const bool bHit=W->LineTraceSingleByChannel(Hit,Eye,End,ECC_Visibility,P);
	OutLocation=bHit ? Hit.ImpactPoint : End;

	const bool bCamp=IsCampPiece(PieceId) || AQRDefencePiece::IsDefencePiece(PieceId) || AQRPenPiece::IsPenPiece(PieceId) || AQRCampPiece::IsCampThing(PieceId);   // level ground, no snapping
	bool bGeomOK=false;
	if (bFrame)
		bGeomOK=AQRFramePiece::Solve(W,PieceId,Eye,Hit,OutLocation,OutRotation,OutReason);
	else
	{
		// Try to snap to a nearby existing piece's SOCKET_Snap*.
		FVector SnapLoc; FRotator SnapRot;
		if (!bCamp && FindSnapTransform(OutLocation,SnapLoc,SnapRot))
		{
			OutLocation=SnapLoc;
			OutRotation=SnapRot;
			OutRotation.Yaw+=Yaw;
		}
		if (!bHit) OutReason=FText::FromString(TEXT("Aim at a solid surface."));
		else bGeomOK=ValidatePlacement(PieceId,OutLocation,OutRotation,Row->Mesh.LoadSynchronous(),OutReason);
	}
	if (bCamp && (!bHit || Hit.ImpactNormal.Z<.93 || !Hit.GetComponent() ||
		Hit.GetComponent()->GetCollisionObjectType()!=ECC_WorldStatic))
	{
		bGeomOK=false;
		OutReason=FText::FromString(TEXT("Aim at fairly level ground."));
	}
	return bGeomOK;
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

bool UQRBuildModeComponent::ValidatePlacement(FName PieceId, const FVector& Location, const FRotator& Rotation,
	UStaticMesh* Mesh, FText& OutReason) const
{
	const bool bBed=PieceId==AQRBedroll::BedrollId();
	const bool bTent=PieceId==AQRFieldShelter::PieceId();
	const bool bFire=PieceId==CookfireId();
	const bool bBoard=PieceId==AQRCartographyBoard::PieceId();
	const bool bWash=PieceId==AQRWashStand::PieceId();
	const bool bCraft=PieceId==AQREscapeCraft::PieceId();
	const bool bFood=AQRFoodStore::IsFoodPiece(PieceId);
	const bool bDefence=AQRDefencePiece::IsDefencePiece(PieceId);
	const bool bPen=AQRPenPiece::IsPenPiece(PieceId);
	const bool bThing=AQRCampPiece::IsCampThing(PieceId);
	const QRPen::FYard Yard=QRPen::Yard(AQRPenPiece::KindOf(PieceId));
	FVector DefenceAt=FVector::ZeroVector, DefenceHalf=FVector::ZeroVector;
	if (bDefence) AQRDefencePiece::Footprint(PieceId,DefenceAt,DefenceHalf);
	// The camp pieces use fixed footprints below; only the rest need a mesh
	// to measure (stations placed by class may have no row mesh at all).
	if (!Mesh && !bBed && !bTent && !bFire && !bBoard && !bWash && !bCraft && !bFood && !bDefence && !bPen && !bThing)
	{
		if (UClass* PieceClass=ResolvePieceClass(FindPieceRow(PieceId),PieceId))
			if (const AActor* CDO=PieceClass->GetDefaultObject<AActor>())
				if (const UStaticMeshComponent* Body=CDO->FindComponentByClass<UStaticMeshComponent>())
					Mesh=Body->GetStaticMesh();
	}
	if (!Mesh && !bBed && !bTent && !bFire && !bBoard && !bWash && !bCraft && !bFood && !bDefence && !bPen && !bThing)
	{
		OutReason = FText::FromString(TEXT("This plan has no model yet. Check the mesh import."));
		return false;
	}

	// Compute the mesh's AABB at the proposed transform and overlap-test
	// for other build pieces. A perfect-precision test would use a
	// component sweep; AABB is good enough for v1 placement validation
	// (false negatives mean designer-painful corner cases, not crashes).
	UWorld* W = GetWorld();
	if (!W) return false;

	const FBox LocalBounds = bBed ? FBox(FVector(-103,-46,0),FVector(103,46,20)) :
		bTent ? FBox(FVector(-132,-101,0),FVector(132,101,155)) :
		bFire ? FBox(FVector(-60,-60,0),FVector(60,60,90)) :
		bBoard ? FBox(FVector(-20,-92,0),FVector(12,92,200)) :
		bWash ? AQRWashStand::Footprint() :
		bFood ? AQRFoodStore::Footprint(PieceId) :
		bDefence ? FBox(DefenceAt-DefenceHalf,DefenceAt+DefenceHalf) :
		bPen ? AQRPenPiece::Footprint(PieceId) :
		bThing ? AQRCampPiece::Footprint(PieceId) :
		bCraft ? FBox(FVector(-QREscape::HalfWidthCm,-QREscape::HalfWidthCm,0),
			FVector(QREscape::HalfWidthCm,QREscape::HalfWidthCm,QREscape::HeightCm)) : Mesh->GetBoundingBox();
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
	if (bCraft)
	{
		// It has to get out of the yard again.
		FHitResult Above;
		if (W->LineTraceSingleByChannel(Above,Location+FVector(0,0,QREscape::HeightCm),Location+FVector(0,0,QREscape::HeightCm+3000.),
			ECC_Visibility,Params))
		{
			OutReason=FText::FromString(TEXT("The craft needs open sky above it."));
			return false;
		}
	}
	if (bTent || bFire || bBed || bCraft || bDefence || bPen || bThing)
	{
		const FVector Foot=bBed ? FVector(98,42,0) : bTent ? FVector(105,87,0) :
			bCraft ? FVector(QREscape::HalfWidthCm-25.,QREscape::HalfWidthCm-25.,0) :
			bDefence ? FVector(DefenceHalf.X-15.,DefenceHalf.Y-15.,0) :
			bPen ? FVector(Yard.HalfX-15.,Yard.HalfY-15.,0) :
			bThing ? FVector(LocalBounds.Max.X-12.,LocalBounds.Max.Y-12.,0) : FVector(38,38,0);
		const FVector FootAt=bDefence ? FVector(DefenceAt.X,DefenceAt.Y,0) : FVector::ZeroVector;
		const double Slope=bCraft ? QREscape::StepCm : bDefence ? AQRDefencePiece::GroundStepCm : bPen ? Yard.StepCm : bTent || bThing ? 20. : 10.;
		const double Probe=bCraft || bDefence || bPen ? Slope+30. : 40.;
		for (double X : {-1.,1.})
		for (double Y : {-1.,1.})
		{
			const FVector Corner=Location+Rotation.RotateVector(FootAt+FVector(X*Foot.X,Y*Foot.Y,0));
			FHitResult Ground;
			if (!W->LineTraceSingleByObjectType(Ground,Corner+FVector(0,0,Probe),Corner-FVector(0,0,Probe),
				FCollisionObjectQueryParams(ECC_WorldStatic),Params) ||
				FMath::Abs(Ground.ImpactPoint.Z-Location.Z)>Slope)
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
		if ((bTent || bFire || bBed || bCraft || bDefence || bPen || bThing) && Other->IsA<AQRWaterSource>())
		{
			OutReason=FText::FromString(TEXT("Choose a dry patch away from the water."));
			return false;
		}
		// Flowers and pebbles are fine, a tree in the fence is not.
		if (bPen && Other->IsA<AQRHarvestableBase>() && Other->GetComponentsBoundingBox(false).GetSize().Z>150.)
		{
			OutReason=FText::FromString(TEXT("Clear the trees and rocks away first."));
			return false;
		}
		if (bPen && AQRPenPiece::FitsInside(PieceId,FTransform(Rotation,Location),*Other)) continue;
		if (Other->FindComponentByClass<UQRBuildPieceTag>())
		{
			OutReason = FText::FromString(TEXT("Too close to another piece. Move it or rotate with R."));
			return false;
		}
	}
	return true;
}

int32 UQRBuildModeComponent::CountInPack(FName ItemId) const
{
	if (UQRInventoryComponent* Inv = GetOwnerInventory()) return Inv->CountItem(ItemId);
	return 0;
}

FVector UQRBuildModeComponent::SupplySite() const
{
	if (GhostActor) return GhostActor->GetActorLocation();
	return GetOwner() ? GetOwner()->GetActorLocation() : FVector::ZeroVector;
}

const TArray<TWeakObjectPtr<UQRInventoryComponent>>& UQRBuildModeComponent::DepotsFor(const FVector& Site) const
{
	// The picker asks once per material per plan; one depot walk a frame.
	if (DepotCacheFrame!=GFrameCounter || !DepotCacheSite.Equals(Site,1.0))
	{
		DepotCacheFrame=GFrameCounter;
		DepotCacheSite=Site;
		DepotCache.Reset();
		TArray<UQRInventoryComponent*> Found;
		AQRDepotActor::StoragesServing(GetWorld(),Site,Found);
		// Nearest first, and no more than a payment can draw from: the cost
		// readout and the check must not count a depot the payment skips.
		for (UQRInventoryComponent* Store : Found)
			if (DepotCache.Num()<QRBuildSupply::MaxDepots) DepotCache.Add(Store);
	}
	return DepotCache;
}

int32 UQRBuildModeComponent::CountInDepots(FName ItemId) const
{
	int32 Total=0;
	for (const TWeakObjectPtr<UQRInventoryComponent>& Store : DepotsFor(SupplySite()))
		if (Store.IsValid()) Total+=Store->CountItem(ItemId);
	return Total;
}

int32 UQRBuildModeComponent::CountAvailable(FName ItemId) const
{
	return QRBuildSupply::Shown(CountInPack(ItemId),CountInDepots(ItemId));
}

FString UQRBuildModeComponent::CostLine(const FQRRecipeIngredient& Cost) const
{
	const int32 Pack=CountInPack(Cost.ItemId);
	const int32 Stock=CountInDepots(Cost.ItemId);
	FString Line=FString::Printf(TEXT("%s  %d/%d"),*FQRItemCatalog::DisplayNameOf(Cost.ItemId).ToString(),
		QRBuildSupply::Shown(Pack,Stock),Cost.Quantity);
	// Say where it comes from once a depot is paying part of it.
	if (Stock>0 && Pack<Cost.Quantity)
		Line+=FString::Printf(TEXT("  (%d carried + %d depot)"),Pack,Stock);
	return Line;
}

bool UQRBuildModeComponent::IsCreative() const
{
	// The game state, not the game mode: a guest has no game mode.
	return AQRGameState::IsCreativeMode(this);
}

namespace QRBuildCost
{
	static TMap<FName,int32> Totals(const TArray<FQRRecipeIngredient>& Cost)
	{
		TMap<FName,int32> Out;
		for (const auto& C : Cost)
			if (!C.bIsReusable && C.Quantity>0) Out.FindOrAdd(C.ItemId)+=C.Quantity;
		return Out;
	}
}

bool UQRBuildModeComponent::HasMaterialsAt(FName PieceId, const FVector& Site) const
{
	const FQRBuildPieceRow* Row=FindPieceRow(PieceId);
	if (!Row) return false;
	if (IsCreative()) return true;
	const auto& Depots=DepotsFor(Site);
	for (const auto& Entry : QRBuildCost::Totals(Row->MaterialCost))
	{
		int32 Have=CountInPack(Entry.Key);
		for (const TWeakObjectPtr<UQRInventoryComponent>& Store : Depots)
			if (Store.IsValid()) Have+=Store->CountItem(Entry.Key);
		if (Have<Entry.Value) return false;
	}
	return true;
}

bool UQRBuildModeComponent::HasMaterialsFor(FName PieceId) const
{
	return HasMaterialsAt(PieceId,SupplySite());
}

FText UQRBuildModeComponent::MissingMaterialText(FName PieceId) const
{
	const FQRBuildPieceRow* Row=FindPieceRow(PieceId);
	if (Row && !IsCreative())
		for (const auto& Entry : QRBuildCost::Totals(Row->MaterialCost))
		{
			const int32 Have=CountAvailable(Entry.Key);
			if (Have<Entry.Value)
				return FText::FromString(FString::Printf(TEXT("Missing %d x %s (carried or in a depot within reach)"),
					Entry.Value-Have,*FQRItemCatalog::DisplayNameOf(Entry.Key).ToString()));
		}
	return FText::FromString(TEXT("Missing materials"));
}

bool UQRBuildModeComponent::ConsumeMaterials(const TArray<FQRRecipeIngredient>& Cost, const FVector& Site)
{
	if (IsCreative()) return true;
	UQRInventoryComponent* Pack=GetOwnerInventory();
	// Hold the depots for the whole payment: the plan and the take must
	// read the same list in the same order.
	TArray<UQRInventoryComponent*> Depots;
	for (const TWeakObjectPtr<UQRInventoryComponent>& Store : DepotsFor(Site))
		if (Store.IsValid() && Depots.Num()<QRBuildSupply::MaxDepots) Depots.Add(Store.Get());

	struct FDraw { FName ItemId; QRBuildSupply::Split From; };
	TArray<FDraw> Draws;
	for (const auto& Entry : QRBuildCost::Totals(Cost))
	{
		int Stock[QRBuildSupply::MaxDepots]={};
		for (int32 I=0; I<Depots.Num(); ++I) Stock[I]=Depots[I]->CountItem(Entry.Key);
		const QRBuildSupply::Split From=QRBuildSupply::Plan(Entry.Value,Pack ? Pack->CountItem(Entry.Key) : 0,
			Stock,Depots.Num());
		if (!From.Paid()) return false;      // nothing has been taken yet
		Draws.Add({Entry.Key,From});
	}
	bool bAll=true;
	for (const FDraw& Draw : Draws)
	{
		if (Draw.From.FromPack>0 && !(Pack && Pack->TryRemoveItem(Draw.ItemId,Draw.From.FromPack))) bAll=false;
		for (int32 I=0; I<Depots.Num(); ++I)
			if (Draw.From.FromDepot[I]>0 && !Depots[I]->TryRemoveItem(Draw.ItemId,Draw.From.FromDepot[I])) bAll=false;
	}
	return bAll;
}

void UQRBuildModeComponent::ShowNotice(const FText& Message) const
{
	if (Message.IsEmpty()) return;
	const APawn* Builder=Cast<APawn>(GetOwner());
	const APlayerController* PC=Builder ? Cast<APlayerController>(Builder->GetController()) : nullptr;
	if (AQRHUD* HUD=PC && PC->IsLocalController() ? Cast<AQRHUD>(PC->GetHUD()) : nullptr)
		HUD->PushNotification(Message,5.0f,false);
}

bool UQRBuildModeComponent::TryConfirmPlacement()
{
	AActor* Builder=GetOwner();
	if (!bBuildModeActive || !GhostActor || !Builder) return false;
	UpdateGhost();
	if (!bCurrentPlacementValid) { OnPlacementBlocked.Broadcast(LastBlockerReason); return false; }

	const FName PieceId=CurrentPieceId;
	const APawn* BuilderPawn=Cast<APawn>(Builder);
	const APlayerController* BuilderPC=BuilderPawn ? Cast<APlayerController>(BuilderPawn->GetController()) : nullptr;
	const bool bCrewBuild=BuilderPC && AQRFramePiece::CrewBuildable(PieceId) &&
		(BuilderPC->IsInputKeyDown(QRKeys::Of(EQRKey::Sprint)) || BuilderPC->IsInputKeyDown(EKeys::RightShift) || BuilderPC->IsInputKeyDown(EKeys::Gamepad_LeftThumbstick));

	if (!Builder->HasAuthority())
	{
		// Guest: the ghost passed here; the host solves it again and decides.
		const UCameraComponent* Cam=Builder->FindComponentByClass<UCameraComponent>();
		UWorld* W=GetWorld();
		if (!Cam || !W) return false;
		const double Now=W->GetTimeSeconds();
		if (Now<PlacePendingUntil) return true;      // one request at a time
		PlacePendingUntil=Now+3.;
		Server_RequestPlace(PieceId,Cam->GetComponentLocation(),Cam->GetForwardVector(),CurrentGhostYaw,bCrewBuild);
		return true;
	}

	FText Reason;
	const FTransform Pose(GhostActor->GetActorRotation(),GhostActor->GetActorLocation());
	if (!PlaceSolved(PieceId,Pose,bCrewBuild,Reason))
	{
		LastBlockerReason=Reason;
		OnPlacementBlocked.Broadcast(LastBlockerReason);
		return false;
	}
	RemovalTarget.Reset();
	if (IsCampPiece(PieceId)) ExitBuildMode();
	else UpdateGhost();

	// Structural pieces keep their preview for repeated placement.
	return true;
}

AActor* UQRBuildModeComponent::PlaceSolved(FName PieceId, const FTransform& Pose, bool bCrewBuild, FText& OutReason)
{
	UWorld* W=GetWorld();
	const FQRBuildPieceRow* Row=FindPieceRow(PieceId);
	if (!W || !Row || !GetOwner() || !GetOwner()->HasAuthority())
	{
		OutReason=FText::FromString(TEXT("Unknown plan."));
		return nullptr;
	}
	UStaticMesh* PieceMesh=AQRFramePiece::MeshFor(PieceId,Row);
	UClass* PieceClass=ResolvePieceClass(Row,PieceId);
	if (!PieceMesh && !PieceClass)
	{
		OutReason=FText::FromString(TEXT("This plan has no model yet. Check the mesh import."));
		return nullptr;
	}
	if (!IsPieceUnlocked(PieceId,OutReason)) return nullptr;

	// Check, spawn, THEN consume: materials used to be taken before the
	// spawn, and a failed spawn refunded nothing.
	const FVector Site=Pose.GetLocation();
	const FText Short=FText::FromString(TEXT("The materials are no longer there."));
	if (!HasMaterialsAt(PieceId,Site)) { OutReason=Short; return nullptr; }

	// A better wall, door or floor where a weaker one stands: same slot, same id.
	AQRFramePiece* Old=AQRFramePiece::Replaced(W,PieceId,Site);
	AActor* Piece=AQRFramePiece::Plans().Contains(PieceId)
		? AQRFramePiece::Place(W,PieceMesh,PieceId,Pose,Old ? Old->Guid() : FGuid::NewGuid(),Old && Old->IsOpen())
		: SpawnPlacedPiece(W,PieceMesh,PieceId,Pose,FGuid::NewGuid(),PieceClass);
	if (!Piece)
	{
		OutReason=FText::FromString(TEXT("Could not place that here."));
		return nullptr;
	}
	if (!ConsumeMaterials(Row->MaterialCost,Site))
	{
		Piece->Destroy();
		OutReason=Short;
		return nullptr;
	}
	if (Old)
	{
		const auto* Paid=Old->FindComponentByClass<UQRBuildPieceTag>();
		const TMap<FName,int32> Half=Paid ? Paid->Salvage : TMap<FName,int32>();
		Old->Destroy();
		GiveBack(Half);
	}

	if (IsCampPiece(PieceId))
	{
		if (auto* GM=W->GetAuthGameMode<AQRGameMode>(); GM && !GM->bCreativeMode)
			GM->CompleteMission(PieceId==CookfireId() ? TEXT("FIELD_FIRE") : TEXT("FIELD_SHELTER"));
	}
	if (auto* Frame=Cast<AQRFramePiece>(Piece))
	{
		if (bCrewBuild && AQRFramePiece::CrewBuildable(PieceId)) Frame->RestoreWall(0.f,1.f,0.f);
		else
		{
			Frame->Assemble();
			if (AQRFramePiece::CrewBuildable(PieceId))
				if (auto* Mode=W->GetAuthGameMode<AQRGameMode>()) Mode->RecordWall(Frame->Guid());
		}
	}
	// Camp stations and power pieces salvage by the same half-cost rule as
	// frame pieces.
	if (!IsCreative() && (Piece->IsA<AQRFramePiece>() || Piece->IsA<AQRFieldShelter>() || Piece->IsA<AQRPowerPiece>() ||
		Piece->IsA<AQREscapeCraft>() ||
		QRBuildRemoval::KindOf(Piece)!=QRRemoval::Kind::None))
		if (auto* Paid=Piece->FindComponentByClass<UQRBuildPieceTag>())
			for (const auto& Cost : QRBuildCost::Totals(Row->MaterialCost))
				if (Cost.Value>=2) Paid->Salvage.Add(Cost.Key,Cost.Value/2);
	if (Piece->IsA<AQRCraftingBench>() || Piece->IsA<AQRFarmPlotActor>())
		for (TActorIterator<AQRNPCColonist> It(W); It; ++It)
			if (It->CanWorkJob()) It->RefreshWorkPost();
	OnPiecePlaced.Broadcast(Piece);
	return Piece;
}

void UQRBuildModeComponent::Server_RequestPlace_Implementation(FName PieceId, FVector Eye, FVector Aim, float Yaw, bool bCrewBuild)
{
	// Nothing from the guest is trusted but the intent. The eye must be the
	// pawn's own (within lag slack), and the placement is solved here from
	// that eye, so reach, surface, snap, supports and overlap are the
	// host's answers. Research and cost are checked in PlaceSolved.
	FText Reason=FText::FromString(TEXT("Unknown plan."));
	AActor* Piece=nullptr;
	const APawn* Builder=Cast<APawn>(GetOwner());
	if (Builder && AQRCharacter::MayAct(Builder) && FindPieceRow(PieceId) && !Eye.ContainsNaN() && !Aim.ContainsNaN() && FMath::IsFinite(Yaw))
	{
		const FVector PawnEye=Builder->GetPawnViewLocation();
		const FVector TrustedEye=QRBuildSupply::EyeTrusted(FVector::Dist(Eye,PawnEye)) ? Eye : PawnEye;
		FVector Location=FVector::ZeroVector;
		FRotator Rotation=FRotator::ZeroRotator;
		if (SolvePlacement(PieceId,TrustedEye,Aim.GetSafeNormal(),FMath::Fmod(Yaw,360.f),Location,Rotation,Reason))
			Piece=PlaceSolved(PieceId,FTransform(Rotation,Location),bCrewBuild,Reason);
	}
	Client_PlaceResult(PieceId,Piece!=nullptr,Piece ? FText::GetEmpty() : Reason);
}

void UQRBuildModeComponent::Client_PlaceResult_Implementation(FName PieceId, bool bPlaced, const FText& Reason)
{
	PlacePendingUntil=0.;
	if (bPlaced)
	{
		RemovalTarget.Reset();
		if (bBuildModeActive && CurrentPieceId==PieceId && IsCampPiece(PieceId)) ExitBuildMode();
		return;
	}
	LastBlockerReason=Reason;
	OnPlacementBlocked.Broadcast(Reason);
	ShowNotice(Reason);
}

void UQRBuildModeComponent::Server_RequestRemoval_Implementation(AActor* Piece)
{
	// Same reach as the F prompt, with slack for lag.
	const AActor* Builder=GetOwner();
	if (!Builder || !AQRCharacter::MayAct(Builder) || !IsValid(Piece) ||
		FVector::DistSquared(Builder->GetActorLocation(),Piece->GetActorLocation())>FMath::Square(900.))
	{
		Client_Notice(FText::FromString(TEXT("Aim at a nearby cabin piece.")));
		return;
	}
	Client_Notice(RemovePiece(Piece));
}

void UQRBuildModeComponent::Client_Notice_Implementation(const FText& Message)
{
	ShowNotice(Message);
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
	if (AQRPowerPiece::IsPowerPiece(PieceId)) return AQRPowerPiece::StaticClass();
	if (PieceId==AQRCartographyBoard::PieceId()) return AQRCartographyBoard::StaticClass();
	if (PieceId==AQRWashStand::PieceId()) return AQRWashStand::StaticClass();
	if (PieceId==AQREscapeCraft::PieceId()) return AQREscapeCraft::StaticClass();
	if (AQRFoodStore::IsFoodPiece(PieceId)) return AQRFoodStore::StaticClass();
	if (AQRDefencePiece::IsDefencePiece(PieceId)) return AQRDefencePiece::StaticClass();
	if (AQRPenPiece::IsPenPiece(PieceId)) return AQRPenPiece::StaticClass();
	if (AQRCampPiece::IsCampThing(PieceId)) return AQRCampPiece::StaticClass();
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
		if (AQRPowerPiece* Power = Cast<AQRPowerPiece>(Piece))
		{
			Power->Configure(PieceId);
		}
		if (AQRFoodStore* Food = Cast<AQRFoodStore>(Piece)) Food->Configure(PieceId);
		if (AQRDefencePiece* Place = Cast<AQRDefencePiece>(Piece)) Place->Configure(PieceId);
		if (AQRPenPiece* Pen = Cast<AQRPenPiece>(Piece)) Pen->Configure(PieceId);
		if (AQRCampPiece* Thing = Cast<AQRCampPiece>(Piece)) Thing->Configure(PieceId);
		Piece->FinishSpawning(Xform);
		UQRBuildPieceTag* Tag = NewObject<UQRBuildPieceTag>(Piece);
		Tag->PieceId   = PieceId;
		Tag->PieceGuid = Guid;
		Tag->RegisterComponent();
		return Piece;
	}

	if (!Mesh) return nullptr;

	// A mesh-only piece: AQRBuildPieceActor, a small replicated actor, so
	// a co-op guest sees it and collides with it (it used to be a bare
	// AActor that existed on the host alone). The mesh goes on before the
	// actor finishes spawning: its Static component would refuse it after.
	AQRBuildPieceActor* Piece = World->SpawnActorDeferred<AQRBuildPieceActor>(AQRBuildPieceActor::StaticClass(),
		Xform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Piece) return nullptr;
	Piece->InitPiece(Mesh, PieceId);
	Piece->FinishSpawning(Xform);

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
		Out.bLampOff=Frame->LampOff() && !UQRArrowEffects::WillRelight(Frame);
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
		Out.DepotKind = Depot->DepotKind;
		if (const AQRFoodStore* Food = Cast<AQRFoodStore>(Depot)) Food->CaptureState(Out.DryingHours, Out.ColdHours);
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
			Out.RoastSpoil         = C->RoastSpoil;
			C->CapturePaid(Out.CraftPaid);
			Out.FuelSeconds        = C->NeedsFuel() ? C->GetFuelSeconds() : -1.0f;
		}
		Out.ResearchProjectId = Bench->ResearchProjectId;
		Bench->CaptureWork(Out);
	}
	else if (const AQRFarmPlotActor* Plot = Cast<AQRFarmPlotActor>(Piece))
	{
		Out.CropSeedId       = Plot->PlantedSeedId;
		Out.CropYieldId      = Plot->CurrentYieldItemId;
		Out.CropGrowthHours  = Plot->GrowthProgressHours;
		Out.CropState        = static_cast<uint8>(Plot->BaseState);
		Out.bCropHarvestable = Plot->bHarvestable;
	}
	else if (const AQRPowerPiece* Power = Cast<AQRPowerPiece>(Piece))
	{
		// v16: generator fuel, battery charge and the switch.
		Out.FuelSeconds = Power->GetKind() == QRPower::Kind::Generator ? Power->GetFuel() : -1.0f;
		Out.StoredKWh   = Power->GetStored();
		Out.bPowerOff   = !Power->bSwitchedOn;
		Out.MachineWear = Power->Upkeep.Exact;
		Out.bBrokenDown = Power->Upkeep.bBroken;
		Power->CaptureLaid(Out.StoredItems);   // what comes back out when it is taken down
	}
	else if (const AQRArmoryRackActor* Rack = Cast<AQRArmoryRackActor>(Piece))
	{
		// v16: the militia kits on the rack, as stored items.
		if (const int32 Kits = Rack->CaptureStock())
		{
			FQRItemSaveData Stock;
			Stock.ItemId   = AQRArmoryRackActor::KitItemId();
			Stock.Quantity = Kits;
			Out.StoredItems.Add(Stock);
			// What is left in their magazines; no such row means full.
			Stock.ItemId   = AQRArmoryRackActor::KitRoundsId();
			Stock.Quantity = Rack->CaptureRounds();
			Out.StoredItems.Add(Stock);
		}
	}
	else if (const AQRDefencePiece* Place = Cast<AQRDefencePiece>(Piece))
	{
		// v16: supplies of a safe room or rally point, rounds in a locker, in a
		// nest or a turret, how worn that gun is and whether it is on.
		FQRInventorySaveData Inv;
		FQRSaveSnapshot::CaptureInventory(Place->Stock, Inv);
		Out.StoredItems = MoveTemp(Inv.Items);
		if (Place->IsGun())
		{
			Out.Health    = Place->GetCondition();
			Out.bPowerOff = !Place->IsSwitchedOn();
		}
	}
	else if (const AQRPenPiece* Pen = Cast<AQRPenPiece>(Piece))
	{
		FQRInventorySaveData Inv;
		if (Pen->Stock) FQRSaveSnapshot::CaptureInventory(Pen->Stock, Inv);
		Out.StoredItems = MoveTemp(Inv.Items);
		Pen->Capture(Out.Pen);
	}
	else if (const AQRCampPiece* Thing = Cast<AQRCampPiece>(Piece)) Thing->Capture(Out.Camp);
	else if (const AQREscapeCraft* Craft = Cast<AQREscapeCraft>(Piece)) Craft->Capture(Out);
}

void UQRBuildModeComponent::ApplyPieceState(AActor* Piece, const FQRBuildableSaveData& Saved)
{
	if (AQRDepotActor* Depot = Cast<AQRDepotActor>(Piece))
	{
		if (AQRFoodStore* Food = Cast<AQRFoodStore>(Depot)) Food->RestoreState(Saved.DryingHours, Saved.ColdHours);
		else if (Saved.DepotKind) Depot->SetKind(QRDepot::Kind(Saved.DepotKind));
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
			C->RoastSpoil               = Saved.RoastSpoil;
			C->RestorePaid(Saved.CraftPaid);
		}
		if (Saved.FuelSeconds >= 0.0f) Bench->RestoreFuel(Saved.FuelSeconds);
		Bench->ResearchProjectId = Saved.ResearchProjectId;
		Bench->RestoreWork(Saved);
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
	else if (AQRPowerPiece* Power = Cast<AQRPowerPiece>(Piece))
	{
		if (Saved.FuelSeconds >= 0.0f) Power->SetFuel(Saved.FuelSeconds);
		Power->RestoreLaid(Saved.StoredItems);
		Power->SetStored(Saved.StoredKWh);
		Power->Upkeep.Set(Saved.MachineWear, Saved.bBrokenDown);
		Power->SetSwitchedOn(!Saved.bPowerOff);
	}
	else if (AQRArmoryRackActor* Rack = Cast<AQRArmoryRackActor>(Piece))
	{
		int32 Kits = 0;
		int32 Rounds = -1;
		for (const FQRItemSaveData& Stock : Saved.StoredItems)
		{
			if (Stock.ItemId == AQRArmoryRackActor::KitItemId()) Kits += Stock.Quantity;
			else if (Stock.ItemId == AQRArmoryRackActor::KitRoundsId()) Rounds = Stock.Quantity;
		}
		Rack->ApplyStock(Kits);
		if (Rounds >= 0) Rack->SetRoundsIn(Rounds);
	}
	else if (AQRDefencePiece* Place = Cast<AQRDefencePiece>(Piece))
	{
		if (Place->Stock && Saved.StoredItems.Num() > 0)
		{
			FQRInventorySaveData Inv;
			Inv.Items = Saved.StoredItems;
			FQRSaveSnapshot::ApplyInventory(Place->Stock, Inv);
		}
		Place->NoteStock();
		Place->RestoreGun(Saved.Health, !Saved.bPowerOff);
	}
	else if (AQRPenPiece* Pen = Cast<AQRPenPiece>(Piece))
	{
		if (Pen->Stock && Saved.StoredItems.Num() > 0)
		{
			FQRInventorySaveData Inv;
			Inv.Items = Saved.StoredItems;
			FQRSaveSnapshot::ApplyInventory(Pen->Stock, Inv);
		}
		Pen->Restore(Saved.Pen);
	}
	else if (AQRCampPiece* Thing = Cast<AQRCampPiece>(Piece)) Thing->Restore(Saved.Camp);
	else if (AQREscapeCraft* Craft = Cast<AQREscapeCraft>(Piece)) Craft->Restore(Saved);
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
	if (!bBuildModeActive || !GetOwner() || !IsValid(Piece))
	{
		RemovalTarget.Reset();
		return FText::FromString(TEXT("Aim at a nearby cabin piece."));
	}
	if (!GetOwner()->HasAuthority())
	{
		// Guest: the host holds the salvage record and runs both presses;
		// its answer comes back as a HUD line (Client_Notice).
		Server_RequestRemoval(Piece);
		return FText::GetEmpty();
	}
	return RemovePiece(Piece);
}

FText UQRBuildModeComponent::RemovePiece(AActor* Piece)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !IsValid(Piece))
	{
		RemovalTarget.Reset();
		return FText::FromString(TEXT("Aim at a nearby cabin piece."));
	}
	const auto* Paid=Piece->FindComponentByClass<UQRBuildPieceTag>();
	const auto* Frame=Cast<AQRFramePiece>(Piece);
	const QRRemoval::Kind Station=QRBuildRemoval::KindOf(Piece);
	AQRPowerPiece* Power=Cast<AQRPowerPiece>(Piece);
	const AQREscapeCraft* Craft=Cast<AQREscapeCraft>(Piece);
	if (!Paid || (!Frame && !Power && !Craft && !Piece->IsA<AQRFieldShelter>() && Station==QRRemoval::Kind::None))
	{
		RemovalTarget.Reset();
		return FText::FromString(TEXT("Only camp structures you built can be dismantled."));
	}
	const FString Reason=Frame ? Frame->RemovalBlocker() : Craft ? Craft->RemovalBlocker() :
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
		const FString Warning=Power ? Power->RemovalWarning() :
			Station!=QRRemoval::Kind::None ? QRBuildRemoval::Warning(Piece) : FString();
		return FText::FromString(FString::Printf(TEXT("F again to dismantle %s   /   %s%s"),
			Plan ? *Plan->DisplayName.ToString() : TEXT("piece"),
			Refund.IsEmpty() ? TEXT("No salvage") : *FString::Join(Refund,TEXT(", ")),*Warning));
	}
	RemovalTarget.Reset();
	auto Refund=Paid->Salvage;
	if (Power) Power->TakeOut(Refund);   // fuel that is not lit comes along, charge goes to the other banks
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
	GiveBack(Refund);
	return FText::FromString(TEXT("Piece dismantled."));
}

void UQRBuildModeComponent::GiveBack(const TMap<FName,int32>& Refund)
{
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
}
