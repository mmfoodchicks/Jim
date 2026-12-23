#include "QRCraftingBench.h"
#include "QRCraftingComponent.h"
#include "QRInventoryComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/PointLightComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "NiagaraComponent.h"
#include "QRFuelRules.h"
#include "QRPowerPiece.h"
#include "QRColonyActorIndex.h"
#include "QRMicroResearchRules.h"
#include "QRItemCatalog.h"
#include "Engine/StaticMesh.h"
#include "GameplayTagContainer.h"
#include "Net/UnrealNetwork.h"
#include "QRResearchComponent.h"
#include "QRCampLife.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRWorldItem.h"
#include "QRDepotActor.h"
#include "QRSaveSnapshotLibrary.h"
#include "QRSaveTypes.h"
#include "QRBuildPieceTag.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Engine/HitResult.h"
#include "GameFramework/GameStateBase.h"

AQRCraftingBench::AQRCraftingBench()
{
	// Ticks only as a Research Bench, on the server (enabled in BeginPlay).
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	PrimaryActorTick.TickInterval = 1.0f;
	bReplicates = true;

	InteractSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractSphere"));
	SetRootComponent(InteractSphere);
	InteractSphere->InitSphereRadius(120.0f);
	InteractSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractSphere->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	InteractSphere->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);

	MeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	MeshComp->SetupAttachment(InteractSphere);
	MeshComp->SetCollisionEnabled(ECollisionEnabled::QueryOnly);

	Crafting = CreateDefaultSubobject<UQRCraftingComponent>(TEXT("Crafting"));
	Storage  = CreateDefaultSubobject<UQRInventoryComponent>(TEXT("Storage"));

	DisplayName = FText::FromString(TEXT("Workbench"));
}

const TArray<FQRStationSpec>& AQRCraftingBench::GetStationSpecs()
{
	// Function-local so the FNames are built on first use, not at static init.
	static const TArray<FQRStationSpec> Specs = []()
	{
		auto Make = [](const TCHAR* Id, const TCHAR* Tag, const TCHAR* Name, const TCHAR* Mesh, const TCHAR* Node)
		{
			FQRStationSpec S;
			S.PieceId            = FName(Id);
			S.StationTag         = FName(Tag);
			S.DisplayName        = Name;
			S.MeshPath           = FString::Printf(TEXT("/Game/Meshes/stations/%s.%s"), Mesh, Mesh);
			S.RequiredTechNodeId = (Node && *Node) ? FName(Node) : NAME_None;
			return S;
		};
		TArray<FQRStationSpec> Out;
		Out.Add(Make(TEXT("BLD_STATION_CAMP_WORKBENCH"),    TEXT("Station.Workbench"),        TEXT("Camp Workbench"),    TEXT("SM_ST_CAMP_WORKBENCH"),    TEXT("RS_CAMP_T0")));
		Out.Add(Make(TEXT("BLD_STATION_SAWBENCH"),          TEXT("Station.Sawbench"),         TEXT("Sawbench"),          TEXT("SM_ST_SAWBENCH"),          TEXT("RS_WOODWORK_T0")));
		// Firecraft (a Field Notes node: handle sparkstone, sticks, fiber),
		// not the Cooking research -- a fire is day-one survival. Cooking
		// still gates the cooked recipes.
		Out.Add(Make(TEXT("BLD_STATION_COOKFIRE"),          TEXT("Station.Cookfire"),         TEXT("Cookfire"),          TEXT("SM_ST_COOKFIRE"),          TEXT("TN_PRIM_FIRE")));
		Out.Add(Make(TEXT("BLD_STATION_ANVIL_FORGE"),       TEXT("Station.AnvilForge"),       TEXT("Anvil Forge"),       TEXT("SM_ST_ANVIL_FORGE"),       TEXT("RS_METALWORK_T0")));
		Out.Add(Make(TEXT("BLD_STATION_KILN_FURNACE"),      TEXT("Station.Kiln"),             TEXT("Kiln Furnace"),      TEXT("SM_ST_KILN_FURNACE"),      TEXT("RS_CERAMICS_T0")));
		Out.Add(Make(TEXT("BLD_STATION_KILN_OVEN"),         TEXT("Station.KilnOven"),         TEXT("Kiln Oven"),         TEXT("SM_ST_KILN_OVEN"),         TEXT("RS_CERAMICS_T0")));
		Out.Add(Make(TEXT("BLD_STATION_GRINDER"),           TEXT("Station.Grinder"),          TEXT("Grinder"),           TEXT("SM_ST_GRINDER"),           TEXT("RS_FINISHING_T0")));
		Out.Add(Make(TEXT("BLD_STATION_CHEM_BENCH"),        TEXT("Station.ChemBench"),        TEXT("Chem Bench"),        TEXT("SM_ST_CHEM_BENCH"),        TEXT("RS_CHEMISTRY_T0")));
		Out.Add(Make(TEXT("BLD_STATION_ARMORY_BENCH"),      TEXT("Station.ArmoryBench"),      TEXT("Armory Bench"),      TEXT("SM_ST_ARMORY_BENCH"),      TEXT("RS_ARMORY_T0")));
		Out.Add(Make(TEXT("BLD_STATION_MACHINE_BENCH"),     TEXT("Station.MachineBench"),     TEXT("Machine Bench"),     TEXT("SM_ST_MACHINE_BENCH"),     TEXT("RS_MACHINING_T1")));
		Out.Add(Make(TEXT("BLD_STATION_ELECTRONICS_BENCH"), TEXT("Station.ElectronicsBench"), TEXT("Electronics Bench"), TEXT("SM_ST_ELECTRONICS_BENCH"), TEXT("RS_ELECTRONICS_T1")));
		// No meshes of their own yet: the chem bench and the machine bench stand in.
		Out.Add(Make(TEXT("BLD_STATION_POLYMER_VAT"),       TEXT("Station.PolymerVat"),       TEXT("Polymer Vat"),       TEXT("SM_ST_CHEM_BENCH"),        TEXT("RS_POLYMERS_T0")));
		Out.Add(Make(TEXT("BLD_STATION_REMNANT_PRINTER"),   TEXT("Station.RemnantPrinter"),   TEXT("Remnant Printer"),   TEXT("SM_ST_MACHINE_BENCH"),     TEXT("RS_REMNANT_SYSTEMS_FAB_T4")));
		// No dedicated mesh yet: the electronics bench (terminal) stands in.
		Out.Add(Make(TEXT("BLD_STATION_RESEARCH_BENCH"),    TEXT("Station.ResearchBench"),    TEXT("Research Bench"),    TEXT("SM_ST_ELECTRONICS_BENCH"), TEXT("RS_CAMP_T0")));
		return Out;
	}();
	return Specs;
}

EQRNPCRole AQRCraftingBench::CrewRole() const
{
	if (IsResearchBench()) return EQRNPCRole::Researcher;
	if (StationPieceId==TEXT("BLD_STATION_COOKFIRE") || StationPieceId==TEXT("BLD_STATION_KILN_OVEN"))
		return EQRNPCRole::Cook;
	if (StationPieceId==TEXT("BLD_STATION_SAWBENCH")) return EQRNPCRole::Gatherer;
	if (StationPieceId==TEXT("BLD_STATION_KILN_FURNACE")) return EQRNPCRole::Miner;
	if (StationPieceId==TEXT("BLD_STATION_CAMP_WORKBENCH")) return EQRNPCRole::Builder;
	return EQRNPCRole::Engineer;
}

bool AQRCraftingBench::HasOpenFire() const
{
	return HasFirebox() && Crafting && Crafting->IsLit();
}

void AQRCraftingBench::RestoreFuel(float Seconds)
{
	bFuelRestored = true;
	if (Crafting) Crafting->SetFuel(Seconds);
}

void AQRCraftingBench::RefreshFire()
{
	const bool bLit = Crafting && Crafting->IsLit();
	if (FireGlow) FireGlow->SetVisibility(bLit);
	if (FireFlames)
	{
		if (bLit && !FireFlames->IsActive()) FireFlames->Activate(true);
		else if (!bLit && FireFlames->IsActive()) FireFlames->Deactivate();
		FireFlames->SetVisibility(bLit);
	}
}

bool AQRCraftingBench::HasFirebox() const
{
	static const FName Fires[] = {
		FName(TEXT("BLD_STATION_COOKFIRE")),
		FName(TEXT("BLD_STATION_KILN_OVEN")),
		FName(TEXT("BLD_STATION_KILN_FURNACE")),
		FName(TEXT("BLD_STATION_ANVIL_FORGE")),
	};
	for (const FName& F : Fires)
	{
		if (StationPieceId == F) return true;
	}
	return false;
}

const FQRStationSpec* AQRCraftingBench::FindStationSpec(FName PieceId)
{
	if (PieceId.IsNone()) return nullptr;
	for (const FQRStationSpec& S : GetStationSpecs())
	{
		if (S.PieceId == PieceId) return &S;
	}
	// Built before the Remnant Printer existed. It still loads, and works as a
	// printer; it is not in the list, so nobody can build another.
	if (PieceId == RemnantLathePieceId())
	{
		static const FQRStationSpec Lathe = []()
		{
			FQRStationSpec S;
			S.PieceId            = RemnantLathePieceId();
			S.StationTag         = FName(TEXT("Station.RemnantPrinter"));
			S.DisplayName        = TEXT("Remnant Lathe");
			S.MeshPath           = TEXT("/Game/Meshes/stations/SM_ST_MACHINE_BENCH.SM_ST_MACHINE_BENCH");
			S.RequiredTechNodeId = FName(TEXT("TN_REMNANT_INTERFACE_T2"));
			return S;
		}();
		return &Lathe;
	}
	return nullptr;
}

void AQRCraftingBench::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRCraftingBench, StationPieceId);
	DOREPLIFETIME(AQRCraftingBench, ResearchProjectId);
}

void AQRCraftingBench::ConfigureStation(FName PieceId)
{
	const FQRStationSpec* Spec = FindStationSpec(PieceId);
	if (!Spec) return;
	StationPieceId = PieceId;
	if (Crafting)
	{
		Crafting->StationTag = FGameplayTag::RequestGameplayTag(Spec->StationTag, /*ErrorIfNotFound*/ false);
		// Encyclopedia station table: these four run on fuel.
		const QRFuel::Fire Kind =
			PieceId == TEXT("BLD_STATION_COOKFIRE") ? QRFuel::Fire::Open :
			PieceId == TEXT("BLD_STATION_KILN_OVEN") ? QRFuel::Fire::Oven :
			(PieceId == TEXT("BLD_STATION_ANVIL_FORGE") || PieceId == TEXT("BLD_STATION_KILN_FURNACE")) ? QRFuel::Fire::Hot :
			QRFuel::Fire::None;
		Crafting->FireKind = int32(Kind);
		// Agreed canon (QRPowerRules.h): which stations use electric power.
		const FString TagText = Spec->StationTag.ToString();
		Crafting->PowerNeed = int32(QRPower::StationNeed(std::string_view(TCHAR_TO_ANSI(*TagText))));
		Crafting->PowerLoadKW = QRPower::StationLoadKW(std::string_view(TCHAR_TO_ANSI(*TagText)));
		Crafting->WearADay = QRUpkeep::BenchADay(std::string_view(TCHAR_TO_ANSI(*TagText)));
		Crafting->SparePart = FName(ANSI_TO_TCHAR(QRUpkeep::BenchWants(std::string_view(TCHAR_TO_ANSI(*TagText)))));
		// A lathe from an old save runs as it did: no stabilizer, and its old
		// node still opens what it makes.
		const bool bOldLathe = PieceId == RemnantLathePieceId();
		Crafting->bNeedsStabilizer = !bOldLathe && QRPower::NeedsStabilizer(std::string_view(TCHAR_TO_ANSI(*TagText)));
		Crafting->AlsoOpenedByNode = bOldLathe ? Spec->RequiredTechNodeId : NAME_None;
	}
	DisplayName = FText::FromString(Spec->DisplayName);
	if (MeshComp && !MeshComp->GetStaticMesh())
	{
		if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Spec->MeshPath, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			MeshComp->SetStaticMesh(Mesh);
		}
	}
}

void AQRCraftingBench::BeginPlay()
{
	Super::BeginPlay();
	UQRColonyActorIndex::Enter(this);
	// Level-placed benches and anything spawned without a stamp: default
	// to the Camp Workbench rather than a station-less bench that lists
	// nothing.
	if (!Crafting || !Crafting->StationTag.IsValid())
	{
		ConfigureStation(StationPieceId.IsNone() ? CampWorkbenchPieceId() : StationPieceId);
	}

	if (StationPieceId==TEXT("BLD_STATION_COOKFIRE"))
	{
		InteractSphere->SetSphereRadius(70.f);
		if (GetNetMode()!=NM_DedicatedServer)
		{
			auto* Glow=NewObject<UPointLightComponent>(this);
			Glow->SetupAttachment(GetRootComponent());
			Glow->SetRelativeLocation(FVector(0,0,55));
			Glow->SetLightColor(FLinearColor(1.f,.33f,.085f));
			Glow->SetIntensity(1350.f);
			Glow->SetAttenuationRadius(510.f);
			Glow->SetCastShadows(false);
			Glow->RegisterComponent();
			FireGlow=Glow;
			// Not auto-destroyed: the flames go out with the fuel and come
			// back when someone feeds the fire.
			if (auto* Fire=LoadObject<UNiagaraSystem>(nullptr,TEXT("/Game/Vefects/Free_Fire/Shared/Particles/NS_Fire_Small.NS_Fire_Small")))
				FireFlames=UNiagaraFunctionLibrary::SpawnSystemAttached(Fire,GetRootComponent(),NAME_None,FVector(0,0,18),
					FRotator::ZeroRotator,EAttachLocation::KeepRelativeOffset,false);
		}
	}
	if (Crafting && HasFirebox())
	{
		// A newly laid cookfire burns the four sticks it was built from,
		// so a first meal needs nothing more. A loaded one keeps its own.
		if (HasAuthority() && !bFuelRestored && StationPieceId==TEXT("BLD_STATION_COOKFIRE"))
			Crafting->SetFuel(QRFuel::CookfireStartSeconds);
		Crafting->OnFuelChanged.AddUObject(this,&AQRCraftingBench::RefreshFire);
		RefreshFire();
	}

	// Host and guest both: the have/need column counts the depots too.
	if (Crafting)
	{
		Crafting->CollectStockpiles.BindUObject(this, &AQRCraftingBench::CollectDepotStorage);
	}
	if (HasAuthority())
	{
		if (Crafting)
		{
			Crafting->OnOverflow.AddUObject(this, &AQRCraftingBench::HandleCraftOverflow);
			Crafting->OnSpill.BindUObject(this, &AQRCraftingBench::HandleSpill);
			Crafting->OnBenchCommand.BindUObject(this, &AQRCraftingBench::HandleBenchCommand);
		}
		SetActorTickEnabled(IsResearchBench());
		// A station that uses electric power joins the grid's list (a
		// destroyed bench drops out of it by itself).
		if (Crafting && Crafting->PowerNeed != 0)
		{
			if (UQRPowerGridSubsystem* Grid = UQRPowerGridSubsystem::Get(this)) Grid->RegisterBench(this);
		}
	}
}

void AQRCraftingBench::CaptureWork(FQRBuildableSaveData& Out) const
{
	if (!Crafting) return;
	Out.bStabilizer = Crafting->bStabilizerFitted;
	Out.MachineWear = Crafting->Upkeep.Exact;
	Out.bBrokenDown = Crafting->Upkeep.bBroken;
	if (Crafting->BenchThings.IsEmpty()) return;
	// What lies here to be taken apart, written the way a pack is written, so
	// it keeps everything a pack would keep.
	UQRInventoryComponent* Tray = NewObject<UQRInventoryComponent>();
	Tray->Items = Crafting->BenchThings;
	FQRInventorySaveData Things;
	FQRSaveSnapshot::CaptureInventory(Tray, Things);
	Out.WorkItems = MoveTemp(Things.Items);
}

void AQRCraftingBench::RestoreWork(const FQRBuildableSaveData& Saved)
{
	if (!Crafting) return;
	Crafting->bStabilizerFitted = Saved.bStabilizer;
	Crafting->Upkeep.Set(Saved.MachineWear, Saved.bBrokenDown);
	// With nothing saved too: a job without its thing must not stay queued.
	UQRInventoryComponent* Tray = NewObject<UQRInventoryComponent>();
	FQRInventorySaveData Things;
	Things.Items = Saved.WorkItems;
	FQRSaveSnapshot::ApplyInventory(Tray, Things);
	Crafting->RestoreBenchThings(Tray->Items);
}

void AQRCraftingBench::SpillWork()
{
	if (!Crafting || !HasAuthority()) return;
	Crafting->SpillBenchThings();
	if (Crafting->bStabilizerFitted)
	{
		Crafting->bStabilizerFitted = false;
		HandleCraftOverflow(UQRCraftingComponent::StabilizerItemId(), 1);
	}
}

void AQRCraftingBench::CaptureLevelBenches(UWorld* W, TArray<FQRWorldItemSaveData>& Out)
{
	if (!W) return;
	for (TActorIterator<AQRCraftingBench> It(W); It; ++It)
	{
		if (It->FindComponentByClass<UQRBuildPieceTag>()) continue;
		FQRBuildableSaveData Work;
		It->CaptureWork(Work);
		if (Work.WorkItems.IsEmpty()) continue;

		// A load puts ground items exactly where they were saved, so this has
		// to be the ground and not the air above it.
		FVector Spot = It->GetActorLocation() + It->GetActorForwardVector() * 120.0f + FVector(0, 0, 40.0f);
		FHitResult Ground;
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(QRLevelBenchDrop), /*bTraceComplex*/ false, *It);
		if (W->LineTraceSingleByChannel(Ground, Spot, Spot - FVector(0, 0, 250.0f), ECC_Pawn, Query))
		{
			Spot = Ground.ImpactPoint;
		}
		for (const FQRItemSaveData& Item : Work.WorkItems)
		{
			FQRWorldItemSaveData& Drop = Out.AddDefaulted_GetRef();
			Drop.Item = Item;
			Drop.bHasInstanceState = true;
			Drop.Location = Spot;
		}
	}
}

void AQRCraftingBench::ClearLevelBenches(UWorld* W)
{
	if (!W) return;
	for (TActorIterator<AQRCraftingBench> It(W); It; ++It)
	{
		if (It->Crafting && !It->FindComponentByClass<UQRBuildPieceTag>()) It->Crafting->ForgetWork();
	}
}

void AQRCraftingBench::CollectDepotStorage(TArray<UQRInventoryComponent*>& Out) const
{
	AQRDepotActor::StoragesServing(GetWorld(), GetActorLocation(), Out);
}

FText AQRCraftingBench::HandleBenchCommand(FName Command, FName Arg, UQRInventoryComponent* Requester, bool& bOutOk)
{
	bOutOk = false;
	if (!HasAuthority() || !IsResearchBench())
	{
		return NSLOCTEXT("QR", "BenchNoCommand", "This station can't do that.");
	}
	if (Command == CmdResearchStart())
	{
		FText Reason;
		bOutOk = StartProjectFor(Arg, Requester, Reason);
		if (bOutOk && UQRResearchComponent::IsMicroResearch(Arg))
		{
			return NSLOCTEXT("QR", "StudyStarted", "Study started. The whole colony gets the bonus when this level is done.");
		}
		return bOutOk ? NSLOCTEXT("QR", "ResearchStarted", "Project started. Progress is shared with the colony.") : Reason;
	}
	if (Command == CmdResearchStop())
	{
		StopResearchProject();
		bOutOk = true;
		return NSLOCTEXT("QR", "ResearchStopped", "Project stopped. You can resume without paying again.");
	}
	if (Command == CmdResearchStudy())
	{
		const int32 Learned = StudyPartsFor(Requester);
		bOutOk = Learned > 0;
		return bOutOk
			? FText::Format(NSLOCTEXT("QR", "ResearchStudied",
				"Studied {0} reference part(s). The colony knows them now. You keep the parts."), FText::AsNumber(Learned))
			: NSLOCTEXT("QR", "ResearchNoParts",
				"No needed reference parts on you, in the bench or in a depot in reach. Wrecks and remnant sites hold them.");
	}
	if (Command == CmdResearchOthers())
	{
		UQRCampLife* Life = UQRCampLife::Get(this);
		bOutOk = Life && Life->OtherStudies();
		return bOutOk ? NSLOCTEXT("QR", "StudyOthers", "The list has changed.")
			: NSLOCTEXT("QR", "StudyNoOthers", "The list can't be changed again today.");
	}
	return NSLOCTEXT("QR", "BenchNoCommand", "This station can't do that.");
}

void AQRCraftingBench::HandleCraftOverflow(FName ItemId, int32 Quantity)
{
	UWorld* W = GetWorld();
	const UQRItemDefinition* Def = UQRItemDefinition::FindById(ItemId);
	if (!W || !Def || Quantity <= 0) return;
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	const FVector At = GetActorLocation() + GetActorForwardVector() * 120.0f + FVector(0, 0, 40.0f);
	if (AQRWorldItem* Drop = W->SpawnActor<AQRWorldItem>(AQRWorldItem::StaticClass(), At, FRotator::ZeroRotator, SP))
	{
		Drop->InitializeFrom(Def, Quantity);
		// On the ground as in the pack.
		if (Crafting && Crafting->OutputIsSpecial(Def)) Drop->CaptureInstanceState(Crafting->NewOutput(this, Def, Quantity));
	}
}

void AQRCraftingBench::HandleSpill(const UQRItemInstance* Thing)
{
	UWorld* W = GetWorld();
	if (!W || !Thing || !Thing->IsValid()) return;
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	const FVector At = GetActorLocation() + GetActorForwardVector() * 120.0f + FVector(0, 0, 40.0f);
	if (AQRWorldItem* Drop = W->SpawnActor<AQRWorldItem>(AQRWorldItem::StaticClass(), At, FRotator::ZeroRotator, SP))
	{
		Drop->InitializeFrom(Thing->Definition, Thing->Quantity);
		Drop->CaptureInstanceState(Thing);
	}
}

UQRResearchComponent* AQRCraftingBench::GetResearch() const
{
	const UWorld* W = GetWorld();
	const AGameStateBase* GS = W ? W->GetGameState() : nullptr;
	return GS ? GS->FindComponentByClass<UQRResearchComponent>() : nullptr;
}

bool AQRCraftingBench::StartResearchProject(FName NodeId, FText& OutReason)
{
	return StartProjectFor(NodeId, nullptr, OutReason);
}

bool AQRCraftingBench::StartProjectFor(FName NodeId, UQRInventoryComponent* Requester, FText& OutReason)
{
	if (!HasAuthority())
	{
		OutReason = NSLOCTEXT("QR", "ResearchHostOnly", "Only the host can use this.");
		return false;
	}
	UQRResearchComponent* Research = GetResearch();
	if (Research && UQRResearchComponent::IsMicroResearch(NodeId))
	{
		return StartStudyFor(NodeId, Requester, OutReason);
	}
	const UQRTechNode* Node = Research ? Research->GetNodeDefinition(NodeId) : nullptr;
	const FQRTechNodeRuntime* RT = Research ? Research->FindNodeRuntime(NodeId) : nullptr;
	if (!Node || !RT)
	{
		OutReason = NSLOCTEXT("QR", "ResearchNoNode", "Unknown research.");
		return false;
	}
	if (RT->State == EQRTechNodeState::Unlocked)
	{
		OutReason = NSLOCTEXT("QR", "ResearchDone", "Already researched.");
		return false;
	}
	if (RT->State == EQRTechNodeState::Locked)
	{
		OutReason = NSLOCTEXT("QR", "ResearchLocked", "Research the prerequisites first.");
		return false;
	}

	// Pay the supply cost once; it stays paid if the project is stopped.
	if (Node->SupplyCost.Num() > 0 && !RT->bSupplyPaid)
	{
		if (!Crafting)
		{
			OutReason = NSLOCTEXT("QR", "ResearchNoPool", "This bench can't take supplies.");
			return false;
		}
		TArray<FQRRecipeIngredient> Cost;
		for (const FQRResearchSupply& S : Node->SupplyCost)
		{
			FQRRecipeIngredient& I = Cost.AddDefaulted_GetRef();
			I.ItemId   = S.ItemId;
			I.Quantity = S.Quantity;
		}
		if (!Crafting->TryConsumeItems(Cost, OutReason, Requester)) return false;
		Research->MarkSupplyPaid(NodeId);
	}

	ResearchProjectId = NodeId;
	OutReason = FText::GetEmpty();
	return true;
}

bool AQRCraftingBench::StartStudyFor(FName StudyId, UQRInventoryComponent* Requester, FText& OutReason)
{
	// A colony study (micro-research): one level per payment, worked on
	// this bench like a project. A paid level that was stopped resumes free.
	UQRResearchComponent* Research = GetResearch();
	const QRMicro::Def* Def = QRMicro::Find(std::string_view(TCHAR_TO_UTF8(*StudyId.ToString())));
	if (!HasAuthority() || !Research || !Def)
	{
		OutReason = NSLOCTEXT("QR", "ResearchNoNode", "Unknown research.");
		return false;
	}
	if (!Research->IsMicroPaid(StudyId))
	{
		if (Def->Live && !Research->IsStudyOffered(StudyId) && Research->GetMicroResearchStacks(StudyId) < Def->MaxLevels)
		{
			OutReason = NSLOCTEXT("QR", "StudyNotListed", "This study is not on the list now.");
			return false;
		}
		if (!Def->Live)
		{
			OutReason = NSLOCTEXT("QR", "StudyNotLive", "This study has no effect yet.");
			return false;
		}
		if (Research->GetMicroResearchStacks(StudyId) >= Def->MaxLevels)
		{
			OutReason = NSLOCTEXT("QR", "StudyComplete", "This study is complete.");
			return false;
		}
		if (!Crafting)
		{
			OutReason = NSLOCTEXT("QR", "ResearchNoPool", "This bench can't take supplies.");
			return false;
		}
		TArray<FQRRecipeIngredient> Price;
		for (const QRMicro::Cost& Part : Def->Costs)
		{
			if (!Part.Item) continue;
			const FName ItemId(Part.Item);
			if (Part.Count <= 0)
			{
				// A reference part: must be here, is kept.
				if (Crafting->GetAvailableCountFor(ItemId, Requester) <= 0)
				{
					OutReason = FText::Format(NSLOCTEXT("QR", "StudyNeedsPart",
						"Bring a {0} to the bench. It is not used up."), FQRItemCatalog::DisplayNameOf(ItemId));
					return false;
				}
				continue;
			}
			FQRRecipeIngredient& Entry = Price.AddDefaulted_GetRef();
			Entry.ItemId   = ItemId;
			Entry.Quantity = Part.Count;
		}
		if (!Crafting->TryConsumeItems(Price, OutReason, Requester)) return false;
		Research->MarkMicroPaid(StudyId);
	}
	ResearchProjectId = StudyId;
	OutReason = FText::GetEmpty();
	return true;
}

void AQRCraftingBench::StopResearchProject()
{
	ResearchProjectId = NAME_None;
}

int32 AQRCraftingBench::StudyReferenceParts()
{
	return StudyPartsFor(nullptr);
}

int32 AQRCraftingBench::StudyPartsFor(UQRInventoryComponent* Requester)
{
	UQRResearchComponent* Research = GetResearch();
	if (!HasAuthority() || !Research || !Crafting) return 0;
	TSet<FName> Wanted;
	for (const FQRTechNodeRuntime& RT : Research->TechNodeStates)
	{
		if (RT.State == EQRTechNodeState::Unlocked) continue;
		for (const FName& Ref : Research->GetMissingReferences(RT.TechNodeId)) Wanted.Add(Ref);
	}
	int32 Learned = 0;
	for (const FName& Ref : Wanted)
	{
		if (Crafting->GetAvailableCountFor(Ref, Requester) > 0)
		{
			Research->LearnReference(Ref);
			++Learned;
		}
	}
	return Learned;
}

void AQRCraftingBench::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority() || ResearchProjectId.IsNone() || ResearchPointsPerSecond <= 0.0f) return;
	UQRResearchComponent* Research = GetResearch();
	if (!Research) return;

	// Research Throughput (micro-research) speeds every bench.
	const float Points = (ResearchPointsPerSecond + LabRate) * DeltaSeconds
		* Research->StatScalar(FName(TEXT("ResearchPointsPerSecond")));
	if (UQRResearchComponent::IsMicroResearch(ResearchProjectId))
	{
		// False = the level finished: free the bench.
		if (!Research->AddPointsToMicro(ResearchProjectId, Points)) ResearchProjectId = NAME_None;
		return;
	}

	const EQRTechNodeState State = Research->GetTechNodeState(ResearchProjectId);
	if (State == EQRTechNodeState::Unlocked || State == EQRTechNodeState::Locked)
	{
		// Finished (or the tree changed under it): free the bench.
		ResearchProjectId = NAME_None;
		return;
	}
	// AwaitingRefComp / points full: nothing to add until the parts are
	// studied, but the project stays on the bench.
	Research->AddPointsToNode(ResearchProjectId, Points);
}

void AQRCraftingBench::OnRep_StationPieceId()
{
	ConfigureStation(StationPieceId);
}
