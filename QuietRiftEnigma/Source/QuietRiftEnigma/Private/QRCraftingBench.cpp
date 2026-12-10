#include "QRCraftingBench.h"
#include "QRCraftingComponent.h"
#include "QRInventoryComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/StaticMesh.h"
#include "GameplayTagContainer.h"
#include "Net/UnrealNetwork.h"

AQRCraftingBench::AQRCraftingBench()
{
	PrimaryActorTick.bCanEverTick = false;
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
		Out.Add(Make(TEXT("BLD_STATION_COOKFIRE"),          TEXT("Station.Cookfire"),         TEXT("Cookfire"),          TEXT("SM_ST_COOKFIRE"),          TEXT("RS_COOKING_T0")));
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
		return Out;
	}();
	return Specs;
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
}

void AQRCraftingBench::OnRep_StationPieceId()
{
	ConfigureStation(StationPieceId);
}
