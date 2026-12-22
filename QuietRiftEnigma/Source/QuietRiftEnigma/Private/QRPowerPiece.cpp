#include "QRPowerPiece.h"
#include "QRCraftingBench.h"
#include "QRCraftingComponent.h"
#include "QRResearchComponent.h"
#include "QRSky.h"
#include "QRInventoryComponent.h"
#include "QRItemCatalog.h"
#include "QRFuelRules.h"
#include "QRFieldEffects.h"
#include "QRCharacter.h"
#include "QRColonyActorIndex.h"
#include "QRDepotActor.h"
#include "QRFoodStore.h"
#include "QRGameState.h"
#include "QRWeatherComponent.h"
#include "QRCoreSettings.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Net/UnrealNetwork.h"

namespace QRPowerLocal
{
	struct FLook
	{
		const TCHAR* Wanted;     // the mesh asked for in the audit report; used once it is imported
		const TCHAR* StandIn;    // what is in Content today
		FVector Scale;
	};

	// Stand-ins are meshes already in Content. The Wanted paths are where
	// the real ones go (Audits/2026-12-22/09_power_micro_research.md).
	static FLook LookOf(QRPower::Kind What)
	{
		switch (What)
		{
		case QRPower::Kind::Generator:
			return {TEXT("/Game/Meshes/Power/SM_PWR_FUEL_GEN.SM_PWR_FUEL_GEN"),
				TEXT("/Game/Meshes/stations/SM_ST_KILN_OVEN.SM_ST_KILN_OVEN"), FVector(1.0)};
		case QRPower::Kind::Solar:
			return {TEXT("/Game/Meshes/Power/SM_PWR_SOLAR_ARRAY.SM_PWR_SOLAR_ARRAY"),
				TEXT("/Game/Meshes/Building/SM_BLD_ROOF_PITCHED.SM_BLD_ROOF_PITCHED"), FVector(1.0)};
		case QRPower::Kind::Wind:
			return {TEXT("/Game/Meshes/Power/SM_PWR_WIND_SPIRE.SM_PWR_WIND_SPIRE"),
				TEXT("/Game/Meshes/Building/SM_BLD_PILLAR.SM_BLD_PILLAR"), FVector(1.0, 1.0, 2.0)};
		case QRPower::Kind::Battery:
			return {TEXT("/Game/Meshes/Power/SM_PWR_BATTERY_BANK.SM_PWR_BATTERY_BANK"),
				TEXT("/Game/Meshes/stations/SM_ST_DEPOT.SM_ST_DEPOT"), FVector(0.6)};
		case QRPower::Kind::Relay:
			return {TEXT("/Game/Meshes/Power/SM_PWR_RELAY.SM_PWR_RELAY"),
				TEXT("/Game/Meshes/Building/SM_BLD_PILLAR.SM_BLD_PILLAR"), FVector(0.5, 0.5, 1.0)};
		case QRPower::Kind::Floodlight:
			return {TEXT("/Game/Meshes/Power/SM_PWR_FLOODLIGHT_POST.SM_PWR_FLOODLIGHT_POST"),
				TEXT("/Game/DeepWaterStation/Meshes/SM_Lamp01.SM_Lamp01"), FVector(1.0)};
		case QRPower::Kind::Beacon:
			return {TEXT("/Game/Meshes/Power/SM_PWR_BEACON_ARRAY.SM_PWR_BEACON_ARRAY"),
				TEXT("/Game/Meshes/Building/SM_BLD_PILLAR.SM_BLD_PILLAR"), FVector(1.4, 1.4, 1.0)};
		default:
			return {TEXT("/Game/Meshes/Power/SM_PWR_HEATER.SM_PWR_HEATER"),
				TEXT("/Game/Meshes/stations/SM_ST_GRINDER.SM_ST_GRINDER"), FVector(0.7)};
		}
	}

	// Some stand-ins need more than one mesh. Each is fitted into a box, in
	// cm, that stands on At: the borrowed packs have their own units and
	// pivots.
	struct FExtra
	{
		const TCHAR* Path;
		FVector At;
		FVector Box;
	};

	static TArray<FExtra> ExtrasOf(QRPower::Kind What)
	{
		TArray<FExtra> Out;
		if (What == QRPower::Kind::Beacon)
		{
			// A mast with an aerial on top and a dish on either side.
			const TCHAR* Dish = TEXT("/Game/ModularSciFiStation/Environment/Props/Radar/SM_radar_01.SM_radar_01");
			Out.Add({TEXT("/Game/ModularSciFiStation/Environment/Props/Radar/SM_antenna_01.SM_antenna_01"),
				FVector(0.0, 0.0, 300.0), FVector(85.0, 85.0, 500.0)});
			Out.Add({Dish, FVector(0.0, 150.0, 0.0), FVector(170.0)});
			Out.Add({Dish, FVector(0.0, -150.0, 0.0), FVector(170.0)});
		}
		return Out;
	}

	static UStaticMeshComponent* AddExtra(AActor& Host, USceneComponent& Base, const FExtra& Part)
	{
		UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, Part.Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Shape) return nullptr;
		const FBox Bounds = Shape->GetBoundingBox();
		const FVector Size = Bounds.GetSize();
		double Fit = 0.0;
		for (int32 Axis = 0; Axis < 3; ++Axis)
			if (Size[Axis] > 0.01 && (Fit <= 0.0 || Part.Box[Axis] / Size[Axis] < Fit)) Fit = Part.Box[Axis] / Size[Axis];
		if (Fit <= 0.0) return nullptr;
		const FVector Middle = Bounds.GetCenter();
		const FVector Foot(Middle.X, Middle.Y, Bounds.Min.Z);
		// The piece is scaled itself: undo that for what hangs on it.
		const FVector Under = Base.GetRelativeScale3D();
		UStaticMeshComponent* Out = NewObject<UStaticMeshComponent>(&Host);
		Out->SetupAttachment(&Base);
		Out->SetMobility(EComponentMobility::Movable);
		Out->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Out->SetCanEverAffectNavigation(false);
		Out->SetStaticMesh(Shape);
		Out->SetRelativeTransform(FTransform(FQuat::Identity, (Part.At - Foot * Fit) / Under, FVector(Fit) / Under));
		Out->RegisterComponent();
		return Out;
	}

	static const QRPower::Piece* DefOf(FName Id)
	{
		return Id.IsNone() ? nullptr : QRPower::Find(std::string_view(TCHAR_TO_ANSI(*Id.ToString())));
	}

	// The real mesh when it has been imported, else the stand-in.
	static UStaticMesh* LoadLook(const FLook& Look, bool& bOutStandIn)
	{
		bOutStandIn = false;
		if (UStaticMesh* Real = LoadObject<UStaticMesh>(nullptr, Look.Wanted, nullptr, LOAD_NoWarn | LOAD_Quiet)) return Real;
		bOutStandIn = true;
		return LoadObject<UStaticMesh>(nullptr, Look.StandIn, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	struct FCost
	{
		const TCHAR* Id;
		int32 Count;
	};

	static FQRBuildPieceRow Row(const TCHAR* Id, const TCHAR* Node, std::initializer_list<FCost> Costs)
	{
		FQRBuildPieceRow Out;
		const QRPower::Piece* Def = DefOf(FName(Id));
		Out.DisplayName = FText::FromString(Def ? FString(ANSI_TO_TCHAR(Def->Name)) : FString(Id));
		Out.Category = EQRBuildCategory::Structural;
		Out.RequiredTechNodeId = FName(Node);
		// The ghost shows the stand-in until the real mesh is in the build table.
		if (Def) Out.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(LookOf(Def->What).StandIn));
		for (const FCost& Cost : Costs)
		{
			FQRRecipeIngredient& Entry = Out.MaterialCost.AddDefaulted_GetRef();
			Entry.ItemId = FName(Cost.Id);
			Entry.Quantity = Cost.Count;
		}
		return Out;
	}

	static QRPower::Sky SkyOf(EQRWeatherEvent Event)
	{
		switch (Event)
		{
		case EQRWeatherEvent::DustStorm:     return QRPower::Sky::DustStorm;
		case EQRWeatherEvent::AcidRain:      return QRPower::Sky::AcidRain;
		case EQRWeatherEvent::VentEruption:  return QRPower::Sky::VentEruption;
		case EQRWeatherEvent::HeatWave:      return QRPower::Sky::HeatWave;
		case EQRWeatherEvent::IceFog:        return QRPower::Sky::IceFog;
		case EQRWeatherEvent::MagneticStorm: return QRPower::Sky::MagneticStorm;
		default:                             return QRPower::Sky::Clear;
		}
	}

	// A step of the replicated figure, so a slow drain is not a packet a tick.
	static bool Stepped(float Exact, float Shown, float StepSize)
	{
		return (Exact > 0.0f) != (Shown > 0.0f) || FMath::Abs(Exact - Shown) >= StepSize;
	}
}

// ─── Piece ───────────────────────────────────────────────────────────

AQRPowerPiece::AQRPowerPiece()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(false);

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	SetRootComponent(Body);
	Body->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Body->SetCollisionObjectType(ECC_WorldStatic);
	Body->SetMobility(EComponentMobility::Static);

	Lamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("Lamp"));
	Lamp->SetupAttachment(Body);
	Lamp->SetMobility(EComponentMobility::Movable);
	Lamp->SetRelativeLocation(FVector(0.0, 0.0, 320.0));
	Lamp->SetIntensity(12000.0f);
	Lamp->SetAttenuationRadius(2200.0f);
	Lamp->SetLightColor(FLinearColor(1.0f, 0.93f, 0.80f));
	Lamp->SetCastShadows(false);
	Lamp->SetVisibility(false);
}

void AQRPowerPiece::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRPowerPiece, PieceId);
	DOREPLIFETIME(AQRPowerPiece, bSwitchedOn);
	DOREPLIFETIME(AQRPowerPiece, bLive);
	DOREPLIFETIME(AQRPowerPiece, bShocked);
	DOREPLIFETIME(AQRPowerPiece, GridState);
	DOREPLIFETIME(AQRPowerPiece, GridPercent);
	DOREPLIFETIME(AQRPowerPiece, GridSupplyTenths);
	DOREPLIFETIME(AQRPowerPiece, GridLoadTenths);
	DOREPLIFETIME(AQRPowerPiece, FuelSeconds);
	DOREPLIFETIME(AQRPowerPiece, StoredKWh);
}

const TMap<FName, FQRBuildPieceRow>& AQRPowerPiece::Plans()
{
	// Costs: the generator, relay, floodlight and wind spire are made from
	// forge, kiln and machine-bench parts only, so power never needs a
	// powered bench first (Tools/Tests/test_progression.py fails if it does).
	// Solar, battery, heater and beacon take Electronics Bench parts: they
	// come after the first generator.
	static const TMap<FName, FQRBuildPieceRow> Made = []()
	{
		using namespace QRPowerLocal;
		TMap<FName, FQRBuildPieceRow> Out;
		Out.Add(FName(TEXT("PL_FUEL_GEN_T1")), Row(TEXT("PL_FUEL_GEN_T1"), TEXT("TN_POWER_T2"),
			{{TEXT("MAT_SCRAP_METAL"), 8}, {TEXT("MAT_MAGNET_INGOT"), 2}, {TEXT("MAT_SUNWIRE_INGOT"), 2}, {TEXT("CMP_FASTENER_SET"), 4}}));
		Out.Add(FName(TEXT("PL_POWER_RELAY_T0")), Row(TEXT("PL_POWER_RELAY_T0"), TEXT("TN_POWER_T2"),
			{{TEXT("MAT_GLASSBARK_PLANK"), 2}, {TEXT("MAT_SUNWIRE_INGOT"), 1}}));
		Out.Add(FName(TEXT("PL_FLOODLIGHT_POST_T1")), Row(TEXT("PL_FLOODLIGHT_POST_T1"), TEXT("TN_POWER_T2"),
			{{TEXT("MAT_GLASSBARK_PLANK"), 2}, {TEXT("MAT_SCRAP_METAL"), 2}, {TEXT("MAT_GLASS_SHEET"), 1}, {TEXT("MAT_SUNWIRE_INGOT"), 1}}));
		Out.Add(FName(TEXT("PL_WIND_SPIRE_T1")), Row(TEXT("PL_WIND_SPIRE_T1"), TEXT("TN_POWER_T2"),
			{{TEXT("MAT_GLASSBARK_LOG"), 4}, {TEXT("MAT_SCRAP_METAL"), 6}, {TEXT("MAT_MAGNET_INGOT"), 2}, {TEXT("MAT_SUNWIRE_INGOT"), 2}}));
		Out.Add(FName(TEXT("PL_SOLAR_ARRAY_T1")), Row(TEXT("PL_SOLAR_ARRAY_T1"), TEXT("TN_POWER_T2"),
			{{TEXT("MAT_GLASS_SHEET"), 4}, {TEXT("MAT_SUNWIRE_INGOT"), 4}, {TEXT("MAT_SCRAP_METAL"), 4}, {TEXT("CMP_CAPACITOR_BANK"), 1}}));
		Out.Add(FName(TEXT("PL_BATTERY_BANK_T1")), Row(TEXT("PL_BATTERY_BANK_T1"), TEXT("TN_POWER_T2"),
			{{TEXT("CON_BATTERY_CELL"), 4}, {TEXT("MAT_SCRAP_METAL"), 4}, {TEXT("MAT_SUNWIRE_INGOT"), 2}}));
		Out.Add(FName(TEXT("PL_HEATER_MODULE_T1")), Row(TEXT("PL_HEATER_MODULE_T1"), TEXT("TN_POWER_T2"),
			{{TEXT("MAT_SCRAP_METAL"), 4}, {TEXT("MAT_SUNWIRE_INGOT"), 2}, {TEXT("CMP_FUSE_PACK"), 1}}));
		Out.Add(FName(TEXT("PL_BEACON_ARRAY")), Row(TEXT("PL_BEACON_ARRAY"), TEXT("TN_COMMS_T3"),
			{{TEXT("MAT_SCRAP_METAL"), 12}, {TEXT("CMP_PLATE_PANEL"), 4}, {TEXT("CMP_WIRE_COIL"), 4}, {TEXT("CMP_CAPACITOR_BANK"), 4},
			 {TEXT("CMP_CIRCUIT_BOARD"), 2}, {TEXT("MAT_SUNWIRE_INGOT"), 4}}));
		return Out;
	}();
	return Made;
}

bool AQRPowerPiece::IsPowerPiece(FName Id)
{
	return QRPowerLocal::DefOf(Id) != nullptr;
}

FString AQRPowerPiece::Hint(FName Id)
{
	const QRPower::Piece* Def = QRPowerLocal::DefOf(Id);
	if (!Def) return FString();
	switch (Def->What)
	{
	case QRPower::Kind::Generator:
		return FString::Printf(TEXT("%.1f kW while it has fuel   /   Charcoal, branches or logs   /   Benches plug in within 12 m"), Def->OutputKW);
	case QRPower::Kind::Solar:
		return FString::Printf(TEXT("Up to %.1f kW by day, less in dust or fog   /   Place it under open sky"), Def->OutputKW);
	case QRPower::Kind::Wind:
		return FString::Printf(TEXT("%.1f to %.1f kW with the wind, day and night"), Def->OutputKW * 0.3f, Def->OutputKW);
	case QRPower::Kind::Battery:
		return FString::Printf(TEXT("Stores %.0f kWh of spare power for the night"), Def->CapacityKWh);
	case QRPower::Kind::Relay:
		return TEXT("Carries the line 30 m to the next power piece   /   Benches plug in within 12 m");
	case QRPower::Kind::Floodlight:
		return FString::Printf(TEXT("Lights the yard   /   %.2f kW   /   Within 12 m of a power piece"), Def->LoadKW);
	case QRPower::Kind::Beacon:
		return FString::Printf(TEXT("Calls for help while it gets its whole %.0f kW   /   A full day on the air and it is heard   /   Raiders hear it too"), Def->LoadKW);
	default:
		return FString::Printf(TEXT("Warms a room   /   %.2f kW   /   Within 12 m of a power piece"), Def->LoadKW);
	}
}

FVector AQRPowerPiece::GhostScale(FName Id)
{
	const QRPower::Piece* Def = QRPowerLocal::DefOf(Id);
	return Def ? QRPowerLocal::LookOf(Def->What).Scale : FVector::OneVector;
}

const QRPower::Piece* AQRPowerPiece::GetDef() const
{
	return QRPowerLocal::DefOf(PieceId);
}

QRPower::Kind AQRPowerPiece::GetKind() const
{
	const QRPower::Piece* Def = GetDef();
	return Def ? Def->What : QRPower::Kind::None;
}

void AQRPowerPiece::Configure(FName InPieceId)
{
	PieceId = InPieceId;
	ApplyLook();
}

void AQRPowerPiece::ApplyLook()
{
	const QRPower::Piece* Def = GetDef();
	if (!Def || !Body) return;
	const QRPowerLocal::FLook Look = QRPowerLocal::LookOf(Def->What);
	bool bStandIn = false;
	UStaticMesh* Shape = QRPowerLocal::LoadLook(Look, bStandIn);
	if (Shape && Body->GetStaticMesh() != Shape)
	{
		// A registered Static component refuses a new mesh in a live world.
		const bool bLiveSwap = Body->IsRegistered();
		if (bLiveSwap) Body->SetMobility(EComponentMobility::Movable);
		Body->SetStaticMesh(Shape);
		// Only a stand-in is resized: the real mesh is built to size.
		Body->SetRelativeScale3D(bStandIn ? Look.Scale : FVector(1.0));
		if (bLiveSwap) Body->SetMobility(EComponentMobility::Static);
	}
	if (bStandIn && Extras.IsEmpty() && HasActorBegunPlay() && GetNetMode() != NM_DedicatedServer)
		for (const QRPowerLocal::FExtra& Part : QRPowerLocal::ExtrasOf(Def->What))
			if (UStaticMeshComponent* Added = QRPowerLocal::AddExtra(*this, *Body, Part)) Extras.Add(Added);
	if (!Lamp) return;
	const bool bBeacon = Def->What == QRPower::Kind::Beacon;
	if (bBeacon)
	{
		// The red light at the masthead: on the air.
		Lamp->SetRelativeLocation(FVector(0.0, 0.0, 780.0));
		Lamp->SetLightColor(FLinearColor(1.0f, 0.16f, 0.08f));
		Lamp->SetIntensity(6000.0f);
		Lamp->SetAttenuationRadius(1500.0f);
	}
	Lamp->SetVisibility((bBeacon || Def->What == QRPower::Kind::Floodlight) && bLive && bSwitchedOn);
}

void AQRPowerPiece::BeginPlay()
{
	Super::BeginPlay();
	ApplyLook();
	if (UQRPowerGridSubsystem* Grid = UQRPowerGridSubsystem::Get(this)) Grid->RegisterPiece(this);
}

void AQRPowerPiece::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UQRPowerGridSubsystem* Grid = UQRPowerGridSubsystem::Get(this)) Grid->UnregisterPiece(this);
	Super::EndPlay(EndPlayReason);
}

void AQRPowerPiece::OnRep_PieceId()
{
	ApplyLook();
}

void AQRPowerPiece::OnRep_Live()
{
	ApplyLook();
}

void AQRPowerPiece::SetFuel(float Seconds)
{
	if (!HasAuthority()) return;
	FuelExact = FMath::Clamp(Seconds, 0.0f, QRFuel::MaxSeconds + 300.0f);
	if (QRPowerLocal::Stepped(FuelExact, FuelSeconds, 5.0f)) FuelSeconds = FuelExact;
}

void AQRPowerPiece::SetStored(float KWh)
{
	if (!HasAuthority()) return;
	const QRPower::Piece* Def = GetDef();
	StoredExact = FMath::Clamp(KWh, 0.0f, Def ? Def->CapacityKWh : 0.0f);
	if (QRPowerLocal::Stepped(StoredExact, StoredKWh, 0.1f)) StoredKWh = StoredExact;
}

void AQRPowerPiece::SetSwitchedOn(bool bOn)
{
	if (!HasAuthority() || bSwitchedOn == bOn) return;
	bSwitchedOn = bOn;
	if (!bOn) bLive = false;
	ApplyLook();
	if (UQRPowerGridSubsystem* Grid = UQRPowerGridSubsystem::Get(this))
	{
		if (GetKind() == QRPower::Kind::Relay) Grid->MarkDirty();   // the line parts or joins here
		Grid->Step();
	}
}

void AQRPowerPiece::ApplyGrid(QRPower::State Now, float Ratio, float SupplyKW, float LoadKW, bool bNowLive)
{
	GridState = uint8(Now);
	GridPercent = uint8(FMath::Clamp(FMath::RoundToInt(Ratio * 100.0f), 0, 100));
	GridSupplyTenths = int16(FMath::Clamp(FMath::RoundToInt(SupplyKW * 10.0f), 0, 30000));
	GridLoadTenths = int16(FMath::Clamp(FMath::RoundToInt(LoadKW * 10.0f), 0, 30000));
	if (bLive != bNowLive)
	{
		bLive = bNowLive;
		ApplyLook();
	}
}

FName AQRPowerPiece::BestFuelIn(const UQRInventoryComponent* Pack) const
{
	if (!Pack) return NAME_None;
	const QRFuel::List Order = QRFuel::HandOrder(QRFuel::Fire::Hot);
	for (int32 Index = 0; Index < Order.Num; ++Index)
	{
		const FName Id(ANSI_TO_TCHAR(Order.Ids[Index]));
		if (Pack->CountItem(Id) > 0) return Id;
	}
	return NAME_None;
}

bool AQRPowerPiece::AddFuelFrom(UQRInventoryComponent* Pack, FText& OutMessage)
{
	if (!HasAuthority() || GetKind() != QRPower::Kind::Generator) return false;
	if (!QRFuel::CanAdd(FuelExact))
	{
		OutMessage = NSLOCTEXT("QR", "GenFull", "The generator's firebox is full.");
		return false;
	}
	const FName ItemId = BestFuelIn(Pack);
	if (ItemId.IsNone())
	{
		OutMessage = NSLOCTEXT("QR", "GenNoFuel", "You carry nothing that burns. Charcoal is best; branches and logs give half.");
		return false;
	}
	// A generator burns like a forge: charcoal at full worth, wood at half.
	const float Worth = QRFuel::Seconds(std::string_view(TCHAR_TO_ANSI(*ItemId.ToString())), QRFuel::Fire::Hot);
	if (Worth <= 0.0f || !Pack->TryRemoveItem(ItemId, 1)) return false;
	SetFuel(FuelExact + Worth);
	FuelSeconds = FuelExact;
	OutMessage = FText::Format(NSLOCTEXT("QR", "GenFuelled", "Added {0}."), FQRItemCatalog::DisplayNameOf(ItemId));
	if (UQRPowerGridSubsystem* Grid = UQRPowerGridSubsystem::Get(this)) Grid->Step();
	return true;
}

bool AQRPowerPiece::TryAutoRefuel()
{
	if (!HasAuthority() || GetKind() != QRPower::Kind::Generator) return false;
	TArray<UQRInventoryComponent*> Stores;
	AQRDepotActor::StoragesServing(GetWorld(), GetActorLocation(), Stores);
	const QRFuel::List Order = QRFuel::AutoOrder(QRFuel::Fire::Hot);
	for (int32 Index = 0; Index < Order.Num; ++Index)
	{
		const FName Id(ANSI_TO_TCHAR(Order.Ids[Index]));
		for (UQRInventoryComponent* Store : Stores)
		{
			if (!Store || Store->CountItem(Id) <= 0 || !Store->TryRemoveItem(Id, 1)) continue;
			SetFuel(FuelExact + QRFuel::Seconds(std::string_view(Order.Ids[Index]), QRFuel::Fire::Hot));
			return true;
		}
	}
	return false;
}

bool AQRPowerPiece::HeaterNear(const UObject* WorldContext, const FVector& At, float RadiusCm)
{
	const UQRPowerGridSubsystem* Grid = UQRPowerGridSubsystem::Get(WorldContext);
	if (!Grid) return false;
	for (const TWeakObjectPtr<AQRPowerPiece>& Entry : Grid->GetPieces())
	{
		const AQRPowerPiece* Piece = Entry.Get();
		if (Piece && Piece->bLive && Piece->GetKind() == QRPower::Kind::Heater
			&& FVector::DistSquared(Piece->GetActorLocation(), At) <= FMath::Square(RadiusCm)) return true;
	}
	return false;
}

bool AQRPowerPiece::BeaconOnAir(const UObject* WorldContext)
{
	const UQRPowerGridSubsystem* Grid = UQRPowerGridSubsystem::Get(WorldContext);
	if (!Grid) return false;
	for (const TWeakObjectPtr<AQRPowerPiece>& Entry : Grid->GetPieces())
	{
		const AQRPowerPiece* Piece = Entry.Get();
		if (Piece && Piece->bLive && Piece->GetKind() == QRPower::Kind::Beacon) return true;
	}
	return false;
}

FString AQRPowerPiece::RemovalWarning() const
{
	if (GetKind() == QRPower::Kind::Generator && GetFuel() > 0.0f) return TEXT("   /   The fuel in it is lost");
	if (GetKind() == QRPower::Kind::Battery && GetStored() > 0.05f) return TEXT("   /   Its charge is lost");
	if (GetKind() == QRPower::Kind::Beacon && GetStored() >= 1.0f && !QRPower::Heard(GetStored())) return TEXT("   /   The hours it has sent are lost");
	return FString();
}

bool AQRPowerPiece::CanInteract_Implementation(AQRCharacter* By) const
{
	return By != nullptr && GetDef() != nullptr;
}

FText AQRPowerPiece::GetInteractPrompt_Implementation(AQRCharacter* By) const
{
	const QRPower::Piece* Def = GetDef();
	if (!Def) return FText::GetEmpty();
	const QRPower::State Now = QRPower::State(GridState);
	const FString Grid = FString::Printf(TEXT("Grid: %s, %.1f kW of %.1f kW wanted"),
		ANSI_TO_TCHAR(QRPower::StateWord(Now)), float(GridSupplyTenths) / 10.0f, float(GridLoadTenths) / 10.0f);
	FString Line = FString(ANSI_TO_TCHAR(Def->Name));
	FString Key = bSwitchedOn ? TEXT("F: switch off") : TEXT("F: switch on");
	if (bShocked) return FText::FromString(Line + TEXT(": shocked. It comes back in a few seconds\n") + Grid + TEXT("\n") + Key);
	switch (Def->What)
	{
	case QRPower::Kind::Generator:
	{
		const float Day = GetDefault<UQRCoreSettings>()->DayLengthSeconds;
		const int32 Minutes = FMath::RoundToInt(QRFuel::GameMinutes(GetFuel(), Day));
		Line += !bSwitchedOn ? TEXT(": off") : GetFuel() <= 0.0f ? TEXT(": out of fuel") : bLive ? TEXT(": running") : TEXT(": idle, nothing needs it");
		Line += FString::Printf(TEXT("   /   %.1f kW   /   fuel for %d h %02d min at full load"), Def->OutputKW, Minutes / 60, Minutes % 60);
		const AQRCharacter* Player = By;
		const FName Fuel = Player ? BestFuelIn(Player->Inventory) : NAME_None;
		if (!Fuel.IsNone() && QRFuel::CanAdd(GetFuel()))
			Key = FString::Printf(TEXT("F: add %s"), *FQRItemCatalog::DisplayNameOf(Fuel).ToString());
		else if (GetFuel() <= 0.0f) Key += TEXT("   /   Bring charcoal (best), branches or logs");
		break;
	}
	case QRPower::Kind::Solar:
	case QRPower::Kind::Wind:
		Line += !bSwitchedOn ? TEXT(": off") : bLive ? TEXT(": making power") :
			Def->What == QRPower::Kind::Solar ? TEXT(": no sun") : TEXT(": no wind");
		Line += FString::Printf(TEXT("   /   up to %.1f kW"), Def->OutputKW);
		break;
	case QRPower::Kind::Battery:
		Line += FString::Printf(TEXT(": %.1f of %.0f kWh%s"), GetStored(), Def->CapacityKWh, bSwitchedOn ? TEXT("") : TEXT(", off"));
		break;
	case QRPower::Kind::Relay:
		Line += bSwitchedOn ? TEXT(": carries the line 30 m, benches plug in within 12 m") : TEXT(": off");
		break;
	case QRPower::Kind::Beacon:
		if (!bSwitchedOn) Line += TEXT(": off");
		else if (bLive) Line += TEXT(": on the air");
		else if (Now == QRPower::State::Unplugged) Line += TEXT(": not connected. Build a generator, battery or relay within 12 m");
		else Line += FString::Printf(TEXT(": off the air. It needs its whole %.0f kW"), Def->LoadKW);
		if (QRPower::Heard(GetStored())) Line += TEXT("   /   somebody has answered");
		else Line += FString::Printf(TEXT("   /   %d of %d hours sent"), FMath::FloorToInt(GetStored()), FMath::RoundToInt(QRPower::SignalHours));
		break;
	default:
		Line += !bSwitchedOn ? TEXT(": off") : bLive ? TEXT(": on") :
			Now == QRPower::State::Unplugged ? TEXT(": not connected. Build a generator, battery or relay within 12 m") :
			TEXT(": no power. The grid is short or down");
		break;
	}
	return FText::FromString(Line + TEXT("\n") + Grid + TEXT("\n") + Key);
}

void AQRPowerPiece::Interact_Implementation(AQRCharacter* By)
{
	// The host decides. A guest's F reaches here through the character's
	// server interact call; a local-only call on a guest does nothing.
	if (!HasAuthority() || !By || !GetDef()) return;
	if (FVector::DistSquared(By->GetActorLocation(), GetActorLocation()) > FMath::Square(500.0)) return;
	if (GetKind() == QRPower::Kind::Generator && QRFuel::CanAdd(FuelExact) && !BestFuelIn(By->Inventory).IsNone())
	{
		FText Said;
		AddFuelFrom(By->Inventory, Said);
		By->NotifyHUD(Said);
		return;
	}
	SetSwitchedOn(!bSwitchedOn);
}

// ─── Grid ────────────────────────────────────────────────────────────

UQRPowerGridSubsystem* UQRPowerGridSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UQRPowerGridSubsystem>() : nullptr;
}

bool UQRPowerGridSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UQRPowerGridSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.GetNetMode() == NM_Client) return;
	InWorld.GetTimerManager().SetTimer(StepTimer, this, &UQRPowerGridSubsystem::Step, StepSeconds, true);
}

void UQRPowerGridSubsystem::RegisterPiece(AQRPowerPiece* Piece)
{
	if (!Piece) return;
	Pieces.AddUnique(Piece);
	bDirty = true;
}

void UQRPowerGridSubsystem::UnregisterPiece(AQRPowerPiece* Piece)
{
	Pieces.Remove(Piece);
	bDirty = true;
}

void UQRPowerGridSubsystem::RegisterBench(AQRCraftingBench* Bench)
{
	if (!Bench) return;
	Benches.AddUnique(Bench);
	bDirty = true;
}

void UQRPowerGridSubsystem::UnregisterBench(AQRCraftingBench* Bench)
{
	Benches.Remove(Bench);
	DarkBenches.Remove(Bench);
	bDirty = true;
}

void UQRPowerGridSubsystem::Relink()
{
	Pieces.RemoveAll([](const TWeakObjectPtr<AQRPowerPiece>& Entry) { return !Entry.IsValid(); });
	Benches.RemoveAll([](const TWeakObjectPtr<AQRCraftingBench>& Entry) { return !Entry.IsValid(); });

	std::vector<QRPower::Point> Points;
	Points.reserve(std::size_t(Pieces.Num() + Benches.Num()));
	auto Add = [&Points](const FVector& At, float Reach)
	{
		QRPower::Point P;
		P.X = float(At.X) / 100.0f;
		P.Y = float(At.Y) / 100.0f;
		P.Z = float(At.Z) / 100.0f;
		P.Reach = Reach;
		Points.push_back(P);
	};
	for (const TWeakObjectPtr<AQRPowerPiece>& Entry : Pieces)
	{
		const QRPower::Piece* Def = Entry->GetDef();
		Add(Entry->GetActorLocation(), Def ? QRPower::ReachNow(*Def, Entry->bSwitchedOn) : 0.0f);
	}
	for (const TWeakObjectPtr<AQRCraftingBench>& Entry : Benches) Add(Entry->GetActorLocation(), 0.0f);

	GridCount = QRPower::Link(std::span<QRPower::Point>(Points));
	PieceGrid.SetNum(Pieces.Num());
	BenchGrid.SetNum(Benches.Num());
	for (int32 Index = 0; Index < Pieces.Num(); ++Index) PieceGrid[Index] = Points[std::size_t(Index)].Grid;
	for (int32 Index = 0; Index < Benches.Num(); ++Index) BenchGrid[Index] = Points[std::size_t(Pieces.Num() + Index)].Grid;
	bDirty = false;
}

int32 UQRPowerGridSubsystem::Shock()
{
	WentDark = 0;
	Step();
	return WentDark;
}

void UQRPowerGridSubsystem::Step()
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client) return;

	// A destroyed actor unregisters itself, but be safe about order.
	for (const TWeakObjectPtr<AQRPowerPiece>& Entry : Pieces) if (!Entry.IsValid()) bDirty = true;
	for (const TWeakObjectPtr<AQRCraftingBench>& Entry : Benches) if (!Entry.IsValid()) bDirty = true;
	if (bDirty) Relink();

	const double Now = World->GetTimeSeconds();
	const float Seconds = LastStep < 0.0 ? 0.0f : float(FMath::Min(Now - LastStep, 10.0));
	LastStep = Now;
	const float Day = FMath::Max(GetDefault<UQRCoreSettings>()->DayLengthSeconds, 1.0f);
	const float Hours = Seconds * 24.0f / Day;

	const AQRGameState* Clock = World->GetGameState<AQRGameState>();
	const QRPower::Sky Sky = (Clock && Clock->Weather) ? QRPowerLocal::SkyOf(Clock->Weather->ActiveWeatherEvent) : QRPower::Sky::Clear;
	const float Sun = Clock ? QRPower::SolarFactor(Clock->GetDayProgress(), Sky) : 1.0f;
	const float Wind = QRPower::WindFactor(Clock ? Clock->GetWorldClockSeconds() * 24.0f / Day : 0.0f, Sky);
	// Generator Fuel Efficiency (colony study).
	const float FuelScale = UQRResearchComponent::ColonyBonus(this, FName(TEXT("FuelConsumptionReduction")));

	// What an EMP arrow has put out neither gives nor takes. The line itself
	// still carries: a cable has no breaker.
	WentDark = 0;
	TArray<QRPower::GridIn> In;
	In.SetNum(GridCount);
	for (int32 Index = 0; Index < Pieces.Num(); ++Index)
	{
		AQRPowerPiece* Piece = Pieces[Index].Get();
		const int32 Grid = PieceGrid[Index];
		const QRPower::Piece* Def = Piece->GetDef();
		const bool bDark = UQRFieldEffects::IsDark(World, Piece->GetActorLocation());
		if (bDark && !Piece->bShocked && Piece->bLive) ++WentDark;
		Piece->bShocked = bDark;
		if (Grid < 0 || !Def) continue;
		QRPower::GridIn& G = In[Grid];
		if (QRPower::IsNode(Def->What)) G.HasNode = true;
		if (Piece->GridState == uint8(QRPower::State::NoPower)) G.Tripped = true;
		if (!Piece->bSwitchedOn || bDark) continue;
		switch (Def->What)
		{
		case QRPower::Kind::Generator:
			if (Piece->GetFuel() <= 0.0f) Piece->TryAutoRefuel();
			if (Piece->GetFuel() > 0.0f) G.GeneratorKW += Def->OutputKW;
			break;
		case QRPower::Kind::Solar:   G.RenewableKW += Def->OutputKW * Sun; break;
		case QRPower::Kind::Wind:    G.RenewableKW += Def->OutputKW * Wind; break;
		case QRPower::Kind::Battery:
			G.StoredKWh += Piece->GetStored();
			G.CapacityKWh += Def->CapacityKWh;
			++G.Batteries;
			break;
		default: G.LoadKW += Def->LoadKW; break;
		}
	}
	for (int32 Index = 0; Index < Benches.Num(); ++Index)
	{
		AQRCraftingBench* Bench = Benches[Index].Get();
		if (!Bench->Crafting) continue;
		if (Bench->Crafting->PowerNeed != 0 && UQRFieldEffects::IsDark(World, Bench->GetActorLocation()))
		{
			bool bKnown = false;
			DarkBenches.Add(Bench, &bKnown);
			if (!bKnown && BenchGrid[Index] >= 0) ++WentDark;
			continue;
		}
		if (!DarkBenches.IsEmpty()) DarkBenches.Remove(Bench);
		if (BenchGrid[Index] >= 0) In[BenchGrid[Index]].LoadKW += Bench->Crafting->GetPowerDrawKW();
	}
	// A cold store hangs on the nearest piece that carries the line.
	for (AQRDepotActor* Depot : UQRColonyActorIndex::Depots(World))
	{
		const AQRFoodStore* Cold = Cast<AQRFoodStore>(Depot);
		AQRPowerPiece* Plug = Cold ? Cold->GetPlug() : nullptr;
		const int32 At = Plug ? Pieces.Find(Plug) : INDEX_NONE;
		if (At != INDEX_NONE && PieceGrid[At] >= 0) In[PieceGrid[At]].LoadKW += Cold->GetLoadKW();
	}

	// A magnetic storm drives currents through every wire: more to carry.
	const float Strain = QRSky::GridLoad(this);
	if (Strain > 1.0f) for (QRPower::GridIn& G : In) G.LoadKW *= Strain;

	TArray<QRPower::GridOut> Out;
	Out.SetNum(GridCount);
	for (int32 Grid = 0; Grid < GridCount; ++Grid) Out[Grid] = QRPower::Solve(In[Grid], Hours);

	for (int32 Index = 0; Index < Pieces.Num(); ++Index)
	{
		AQRPowerPiece* Piece = Pieces[Index].Get();
		const int32 Grid = PieceGrid[Index];
		const QRPower::Piece* Def = Piece->GetDef();
		const bool bBeacon = Def && Def->What == QRPower::Kind::Beacon;
		if (Grid < 0 || !Def)
		{
			if (bBeacon) Piece->SetStored(QRPower::Signal(Piece->GetStored(), false, Hours));
			Piece->ApplyGrid(QRPower::State::Unplugged, 0.0f, 0.0f, 0.0f, false);
			continue;
		}
		const QRPower::GridOut& G = Out[Grid];
		bool bNowLive = false;
		if (Piece->bSwitchedOn && !Piece->bShocked)
		{
			switch (Def->What)
			{
			case QRPower::Kind::Generator:
				bNowLive = G.GeneratorShare > 0.0f && Piece->GetFuel() > 0.0f;
				if (bNowLive) Piece->SetFuel(Piece->GetFuel() - Seconds * G.GeneratorShare * FuelScale);
				break;
			case QRPower::Kind::Solar:   bNowLive = Sun > 0.01f; break;
			case QRPower::Kind::Wind:    bNowLive = Wind > 0.01f; break;
			case QRPower::Kind::Battery:
				// Every bank on a grid sits at the same level.
				Piece->SetStored(In[Grid].CapacityKWh > 0.0f ? G.StoredKWh * Def->CapacityKWh / In[Grid].CapacityKWh : 0.0f);
				bNowLive = FMath::Abs(G.BatteryKW) > 0.001f;
				break;
			case QRPower::Kind::Relay:   bNowLive = G.Now == QRPower::State::Powered || G.Now == QRPower::State::Brownout; break;
			case QRPower::Kind::Beacon:  bNowLive = QRPower::OnAir(G.Now); break;
			default:                     bNowLive = G.Lights; break;
			}
		}
		if (bBeacon) Piece->SetStored(QRPower::Signal(Piece->GetStored(), bNowLive, Hours));
		Piece->ApplyGrid(G.Now, G.Ratio, G.SupplyKW, In[Grid].LoadKW, bNowLive);
	}
	for (int32 Index = 0; Index < Benches.Num(); ++Index)
	{
		AQRCraftingBench* Bench = Benches[Index].Get();
		if (!Bench->Crafting) continue;
		const int32 Grid = BenchGrid[Index];
		if (DarkBenches.Contains(Bench)) Bench->Crafting->SetPower(uint8(QRPower::State::NoPower), 0.0f);
		else if (Grid < 0) Bench->Crafting->SetPower(uint8(QRPower::State::Unplugged), 0.0f);
		else Bench->Crafting->SetPower(uint8(Out[Grid].Now), Out[Grid].Ratio);
	}
}
