#include "QRCraftingBench.h"
#include "QRCraftingComponent.h"
#include "QRInventoryComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/PointLightComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Engine/StaticMesh.h"
#include "GameplayTagContainer.h"
#include "Net/UnrealNetwork.h"
#include "QRResearchComponent.h"
#include "QRItemDefinition.h"
#include "QRWorldItem.h"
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
		// No dedicated mesh yet: the machine bench body stands in.
		Out.Add(Make(TEXT("BLD_STATION_REMNANT_LATHE"),     TEXT("Station.RemnantLathe"),     TEXT("Remnant Lathe"),     TEXT("SM_ST_MACHINE_BENCH"),     TEXT("TN_REMNANT_INTERFACE_T2")));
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
			if (auto* Fire=LoadObject<UNiagaraSystem>(nullptr,TEXT("/Game/Vefects/Free_Fire/Shared/Particles/NS_Fire_Small.NS_Fire_Small")))
				UNiagaraFunctionLibrary::SpawnSystemAttached(Fire,GetRootComponent(),NAME_None,FVector(0,0,18),
					FRotator::ZeroRotator,EAttachLocation::KeepRelativeOffset,true);
		}
	}

	if (HasAuthority())
	{
		if (Crafting)
		{
			Crafting->OnOverflow.AddUObject(this, &AQRCraftingBench::HandleCraftOverflow);
		}
		SetActorTickEnabled(IsResearchBench());
	}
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
	UQRResearchComponent* Research = GetResearch();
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
		if (!Crafting->TryConsumeItems(Cost, OutReason)) return false;
		Research->MarkSupplyPaid(NodeId);
	}

	ResearchProjectId = NodeId;
	OutReason = FText::GetEmpty();
	return true;
}

void AQRCraftingBench::StopResearchProject()
{
	ResearchProjectId = NAME_None;
}

int32 AQRCraftingBench::StudyReferenceParts()
{
	UQRResearchComponent* Research = GetResearch();
	if (!Research || !Crafting) return 0;
	TSet<FName> Wanted;
	for (const FQRTechNodeRuntime& RT : Research->TechNodeStates)
	{
		if (RT.State == EQRTechNodeState::Unlocked) continue;
		for (const FName& Ref : Research->GetMissingReferences(RT.TechNodeId)) Wanted.Add(Ref);
	}
	int32 Learned = 0;
	for (const FName& Ref : Wanted)
	{
		if (Crafting->GetAvailableCount(Ref) > 0)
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
	if (ResearchProjectId.IsNone() || ResearchPointsPerSecond <= 0.0f) return;
	UQRResearchComponent* Research = GetResearch();
	if (!Research) return;

	const EQRTechNodeState State = Research->GetTechNodeState(ResearchProjectId);
	if (State == EQRTechNodeState::Unlocked || State == EQRTechNodeState::Locked)
	{
		// Finished (or the tree changed under it): free the bench.
		ResearchProjectId = NAME_None;
		return;
	}
	// AwaitingRefComp / points full: nothing to add until the parts are
	// studied, but the project stays on the bench.
	Research->AddPointsToNode(ResearchProjectId, ResearchPointsPerSecond * DeltaSeconds * (Crafting ? Crafting->CrewRate : 1.f));
}

void AQRCraftingBench::OnRep_StationPieceId()
{
	ConfigureStation(StationPieceId);
}
