#include "QRFarmPlotActor.h"
#include "QRCropRules.h"
#include "QRArrowEffects.h"
#include "QRFoodLore.h"
#include "QRFoodRules.h"
#include "QRNPCColonist.h"
#include "QRCharacter.h"
#include "QRInventoryComponent.h"
#include "QRItemCatalog.h"
#include "QRItemInstance.h"
#include "QRMath.h"
#include "QRResearchComponent.h"
#include "QRSaveTypes.h"
#include "QRSky.h"
#include "QRWeatherComponent.h"
#include "QRGameMode.h"
#include "QRMissionDirector.h"
#include "QRGameState.h"
#include "QRWaterSource.h"
#include "QRWorldGenSubsystem.h"
#include "Flora/QRFlora_MawcapBloom.h"
#include "GameFramework/GameStateBase.h"
#include "QRCodexSubsystem.h"
#include "QRItemDefinition.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"


AQRFarmPlotActor::AQRFarmPlotActor()
{
	PrimaryActorTick.bCanEverTick = false;
	// Guests read the bed's state for the prompt and the depot panel; it
	// changes over game hours.
	bReplicates = true;
	SetNetUpdateFrequency(1.0f);

	PlotMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlotMesh"));
	PlotMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	SetRootComponent(PlotMesh);

	// Visible default (S4-G1): the plot had no mesh on any code path, so
	// a placed or starter plot was invisible. A flat soil patch from the
	// ScifiJungle pack, scaled to a ~3 m bed; the engine cube flattened to
	// a slab if the pack is missing.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SoilAsset(
		TEXT("/Game/ScifiJungle/Models/Nature/Soil/SM_Soil_Flat2"));
	if (SoilAsset.Succeeded())
	{
		PlotMesh->SetStaticMesh(SoilAsset.Object);
		const FVector Ext = SoilAsset.Object->GetBounds().BoxExtent;
		const float Horiz = FMath::Max(Ext.X, Ext.Y);
		if (Horiz > 1.0f)
		{
			PlotMesh->SetRelativeScale3D(FVector(150.0f / Horiz));
		}
	}
	else
	{
		static ConstructorHelpers::FObjectFinder<UStaticMesh> SlabAsset(
			TEXT("/Engine/BasicShapes/Cube"));
		if (SlabAsset.Succeeded())
		{
			PlotMesh->SetStaticMesh(SlabAsset.Object);
			PlotMesh->SetRelativeScale3D(FVector(3.0f, 3.0f, 0.1f));
		}
	}

	// After PlotMesh: build mode takes a piece's first mesh for its ghost.
	// Centimetres whatever the soil is scaled to.
	auto Row = [this](const TCHAR* Name)
	{
		UInstancedStaticMeshComponent* Made = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Made->SetupAttachment(PlotMesh);
		Made->SetAbsolute(false, false, true);
		Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Made->SetCanEverAffectNavigation(false);
		return Made;
	};
	Plants = Row(TEXT("Plants"));
	Plants->SetCullDistances(9000, 11000);
	Produce = Row(TEXT("Produce"));
	Produce->SetCastShadow(false);
	Produce->SetCullDistances(3000, 4000);
}


void AQRFarmPlotActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRFarmPlotActor, ToxicSoil);
	DOREPLIFETIME(AQRFarmPlotActor, InfectedWater);
	DOREPLIFETIME(AQRFarmPlotActor, SporeLoad);
	DOREPLIFETIME(AQRFarmPlotActor, FarmerCrossContamScore);
	DOREPLIFETIME(AQRFarmPlotActor, PlantedSeedId);
	DOREPLIFETIME(AQRFarmPlotActor, CurrentYieldItemId);
	DOREPLIFETIME(AQRFarmPlotActor, GrowthProgressHours);
	DOREPLIFETIME(AQRFarmPlotActor, BaseState);
	DOREPLIFETIME(AQRFarmPlotActor, bHarvestable);
	DOREPLIFETIME(AQRFarmPlotActor, StormLoss);
	DOREPLIFETIME(AQRFarmPlotActor, bTrial);
	DOREPLIFETIME(AQRFarmPlotActor, RawSoil);
	DOREPLIFETIME(AQRFarmPlotActor, SoilBiome);
	DOREPLIFETIME(AQRFarmPlotActor, LimeHoursLeft);
	DOREPLIFETIME(AQRFarmPlotActor, WaterKind);
	DOREPLIFETIME(AQRFarmPlotActor, bWaterTreated);
	DOREPLIFETIME(AQRFarmPlotActor, CleanWaterHoursLeft);
	DOREPLIFETIME(AQRFarmPlotActor, ExposureSum);
	DOREPLIFETIME(AQRFarmPlotActor, ExposureHours);
}

namespace QRFarmPlot
{
	static QRCrop::Water WaterOf(uint8 Kind)
	{
		return Kind == static_cast<uint8>(QRCrop::Water::Brine) ? QRCrop::Water::Brine
			: Kind == static_cast<uint8>(QRCrop::Water::Pool) ? QRCrop::Water::Pool : QRCrop::Water::Rain;
	}

	// To the player who pressed F, wherever they play.
	static void Tell(AQRCharacter* Player, const FString& Message)
	{
		UE_LOG(LogTemp, Log, TEXT("[QRFarm] %s"), *Message);
		if (Player) Player->NotifyHUD(FText::FromString(Message));
	}

	// The first of these models that this checkout has.
	static UStaticMesh* FirstMesh(std::initializer_list<const TCHAR*> Paths)
	{
		for (const TCHAR* Path : Paths)
		{
			if (UStaticMesh* Found = LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet)) return Found;
		}
		return nullptr;
	}

	// Twenty plants to a bed, so the lighter of each pair comes first. There
	// is no potato model: a green leafy plant from the pack the biomes use
	// stands in, and its red-yellow twin is the mutant. Only the potato can
	// mutate today; a native mutant would keep its shape, crooked and overgrown.
	static UStaticMesh* PlantModel(QRCrop::Plant Kind, bool bMutated)
	{
		switch (Kind)
		{
		case QRCrop::Plant::Bulb:
			return FirstMesh({TEXT("/Game/Meshes/Flora/Flora/SM_PLT_LATTICE_BULB_LOD1.SM_PLT_LATTICE_BULB_LOD1"),
				TEXT("/Game/Meshes/Flora/Flora/SM_PLT_LATTICE_BULB.SM_PLT_LATTICE_BULB")});
		case QRCrop::Plant::Reed:
			return FirstMesh({TEXT("/Game/Meshes/Flora/Flora/SM_PLT_SPIRAL_REED_LOD1.SM_PLT_SPIRAL_REED_LOD1"),
				TEXT("/Game/Meshes/Flora/Flora/SM_PLT_SPIRAL_REED.SM_PLT_SPIRAL_REED")});
		case QRCrop::Plant::Cap:
			return FirstMesh({TEXT("/Game/Meshes/Flora/Flora/SM_PLT_MAWCAP_BLOOM_LOD1.SM_PLT_MAWCAP_BLOOM_LOD1"),
				TEXT("/Game/Meshes/Flora/Flora/SM_PLT_MAWCAP_BLOOM.SM_PLT_MAWCAP_BLOOM")});
		case QRCrop::Plant::Cup:
			return FirstMesh({TEXT("/Game/Meshes/Flora/Flora/SM_PLT_IRONBRINE_CUPS_LOD1.SM_PLT_IRONBRINE_CUPS_LOD1"),
				TEXT("/Game/Meshes/Flora/Flora/SM_PLT_IRONBRINE_CUPS.SM_PLT_IRONBRINE_CUPS")});
		case QRCrop::Plant::Thorn:
			return FirstMesh({TEXT("/Game/Meshes/Flora/Flora/SM_PLT_CINDER_THORN_LOD1.SM_PLT_CINDER_THORN_LOD1"),
				TEXT("/Game/Meshes/Flora/Flora/SM_PLT_CINDER_THORN.SM_PLT_CINDER_THORN")});
		default:
			return bMutated
				? FirstMesh({TEXT("/Game/OWD_Plants_Pack/Plants/Meshes/Variation/SM_Plant_01_2_RY.SM_Plant_01_2_RY"),
					TEXT("/Game/Meshes/Flora/Flora/SM_PLT_CINDER_THORN_LOD1.SM_PLT_CINDER_THORN_LOD1"),
					TEXT("/Game/Meshes/Flora/Flora/SM_PLT_CINDER_THORN.SM_PLT_CINDER_THORN")})
				: FirstMesh({TEXT("/Game/OWD_Plants_Pack/Plants/Meshes/SM_Plant_01_2_G.SM_Plant_01_2_G"),
					TEXT("/Game/Meshes/Flora/Flora/SM_PLT_SPIRAL_REED_LOD1.SM_PLT_SPIRAL_REED_LOD1"),
					TEXT("/Game/Meshes/Flora/Flora/SM_PLT_SPIRAL_REED.SM_PLT_SPIRAL_REED")});
		}
	}

	// What lies at the foot of a ripe plant: the item itself. The potato has
	// no model of its own and borrows the tuber's.
	static UStaticMesh* ProduceModel(FName Crop, QRCrop::Plant Kind)
	{
		const UQRItemDefinition* Def = UQRItemDefinition::FindById(Crop);
		if (UStaticMesh* Own = Def ? Def->WorldMesh.LoadSynchronous() : nullptr) return Own;
		return Kind == QRCrop::Plant::Leaf || Kind == QRCrop::Plant::Bulb
			? FirstMesh({TEXT("/Game/Meshes/Food/SM_FOD_LATTICE_TUBER.SM_FOD_LATTICE_TUBER")}) : nullptr;
	}
}


void AQRFarmPlotActor::BeginPlay()
{
	Super::BeginPlay();
	ShowCrop();
}

void AQRFarmPlotActor::OnRep_Crop()
{
	// The first values arrive before the soil is in the world; BeginPlay follows.
	if (HasActorBegunPlay()) ShowCrop();
}

void AQRFarmPlotActor::ShowCrop()
{
	if (!Plants || !Produce || !PlotMesh || GetNetMode() == NM_DedicatedServer) return;
	const QRCrop::Stage At = QRCrop::StageOf(!PlantedSeedId.IsNone(), bHarvestable, GrowthProgressHours, CycleHours());
	const bool bBare = At == QRCrop::Stage::Bare;
	const FName Crop = bBare ? FName() : CurrentYieldItemId;
	const uint8 How = bBare ? uint8(0) : static_cast<uint8>(BaseState);
	const uint8 Gaps = bBare ? uint8(0) : static_cast<uint8>(FMath::FloorToInt32(StormLoss * 10.0f));
	if (Crop == ShownCrop && static_cast<uint8>(At) == ShownStage && How == ShownState && Gaps == ShownGaps) return;
	ShownGaps  = Gaps;
	ShownCrop  = Crop;
	ShownStage = static_cast<uint8>(At);
	ShownState = How;

	Plants->ClearInstances();
	Produce->ClearInstances();
	if (bBare) return;

	const QRCrop::State State = BaseState == EQREarthCropBaseState::Mutated ? QRCrop::State::Mutated
		: BaseState == EQREarthCropBaseState::Contaminated ? QRCrop::State::Contaminated : QRCrop::State::Stable;
	const FString CropName = Crop.ToString();
	const QRCrop::Plant Kind = QRCrop::PlantOf(TCHAR_TO_ANSI(*CropName));
	UStaticMesh* Model = QRFarmPlot::PlantModel(Kind, State == QRCrop::State::Mutated);
	if (!Model) return;
	const FBoxSphereBounds Box = Model->GetBounds();
	const float Size = QRCrop::Fit(QRCrop::RoomFor(Kind), float(2.0 * Box.BoxExtent.Z),
		float(2.0 * FMath::Max(Box.BoxExtent.X, Box.BoxExtent.Y)));
	if (Size <= 0.0f) return;
	Plants->SetStaticMesh(Model);

	// The surface of the soil under a point of the bed, X and Y as shares of
	// its half size. False off the patch: its outline is not a square.
	const UStaticMesh* Ground = PlotMesh->GetStaticMesh();
	const FBoxSphereBounds Patch = Ground ? Ground->GetBounds()
		: FBoxSphereBounds(FVector::ZeroVector, FVector(150.0, 150.0, 1.0), 212.0);
	const FTransform Bed = PlotMesh->GetComponentTransform();
	const FTransform Home = Plants->GetComponentTransform();
	const FVector Up = Bed.GetUnitAxis(EAxis::Z);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(QRCropSoil), /*bTraceComplex*/ true);
	auto SoilAt = [&](double X, double Y, FVector& Out)
	{
		const FVector Top = Bed.TransformPosition(Patch.Origin
			+ FVector(Patch.BoxExtent.X * X, Patch.BoxExtent.Y * Y, Patch.BoxExtent.Z));
		FHitResult Hit;
		const bool bSoil = PlotMesh->LineTraceComponent(Hit, Top + Up * 30.0, Top - Up * 200.0, Query);
		Out = Home.InverseTransformPosition(bSoil ? FVector(Hit.ImpactPoint) : Top);
		return bSoil;
	};
	// Same dice on every machine, different on every bed.
	const FVector Here = GetActorLocation();
	const unsigned Seed = unsigned(FMath::RoundToInt32(Here.X / 100.0)) * 73856093u
		^ unsigned(FMath::RoundToInt32(Here.Y / 100.0)) * 19349663u;

	FVector Spot[QRCrop::BedPlants];
	bool bOnSoil[QRCrop::BedPlants];
	bool bAnySoil = false;
	for (int32 I = 0; I < QRCrop::BedPlants; ++I)
	{
		bOnSoil[I] = SoilAt(QRCrop::RowX(I), QRCrop::RowY(I), Spot[I]);
		bAnySoil |= bOnSoil[I];
	}

	UStaticMesh* Fruit = At == QRCrop::Stage::Ripe ? QRFarmPlot::ProduceModel(Crop, Kind) : nullptr;
	const FBoxSphereBounds FruitBox = Fruit ? Fruit->GetBounds() : FBoxSphereBounds(ForceInit);
	const double FruitScale = Fruit
		? QRCrop::ProduceCm(State) / FMath::Max(2.0 * FruitBox.BoxExtent.GetMax(), 0.1) : 0.0;
	if (Fruit) Produce->SetStaticMesh(Fruit);

	for (int32 I = 0; I < QRCrop::BedPlants; ++I)
	{
		const QRCrop::FStem Stem = QRCrop::StemAt(At, State, Seed, I);
		// A soil mesh without collision data answers nothing: plant on its top.
		if (!Stem.bUp || (bAnySoil && !bOnSoil[I])) continue;
		// Beaten down by a storm: gone from the row.
		if (QRCrop::Dice(Seed, I, 9) < 0.1f * Gaps) continue;
		const double Turn = FMath::DegreesToRadians(double(Stem.TurnDeg));
		const FVector LeanAxis(FMath::Cos(Turn * 3.0), FMath::Sin(Turn * 3.0), 0.0);
		const FQuat Pose = FQuat(LeanAxis, FMath::DegreesToRadians(double(Stem.LeanDeg)))
			* FQuat(FVector::UpVector, Turn);
		const FVector Scale(Size * Stem.Width, Size * Stem.Width, Size * Stem.Height);
		// The foot of the model on the soil, whatever its pivot.
		const FVector Foot = FVector(Box.Origin.X, Box.Origin.Y, Box.Origin.Z - Box.BoxExtent.Z) * Scale;
		Plants->AddInstance(FTransform(Pose, Spot[I] - Pose.RotateVector(Foot) - FVector(0.0, 0.0, 1.5), Scale));

		if (!Fruit) continue;
		FVector Beside;
		const double Side = (I / QRCrop::RowPlants) % 2 == 0 ? 0.17 : -0.17;
		if (!SoilAt(QRCrop::RowX(I) + 0.09 * FMath::Cos(Turn), QRCrop::RowY(I) + Side, Beside) && bAnySoil) continue;
		// A long one lies down, across the bed at its own angle.
		const bool bLong = FruitBox.BoxExtent.Z > FMath::Max(FruitBox.BoxExtent.X, FruitBox.BoxExtent.Y);
		const FQuat Lie = FQuat(FVector::UpVector, Turn * 2.0)
			* (bLong ? FQuat(FVector::ForwardVector, double(UE_HALF_PI)) : FQuat::Identity);
		const double Rise = FruitScale * (bLong ? FruitBox.BoxExtent.Y : FruitBox.BoxExtent.Z);
		Produce->AddInstance(FTransform(Lie,
			Beside + FVector(0.0, 0.0, Rise - 1.0) - Lie.RotateVector(FruitBox.Origin * FruitScale), FVector(FruitScale)));
	}
}


FName AQRFarmPlotActor::PotatoId()       { return FName(TEXT("FOD_POTATO_EARTH")); }
FName AQRFarmPlotActor::MutantPotatoId() { return FName(TEXT("FOD_POTATO_MUTATED")); }


// ── Crops ───────────────────────────────────────────────────────────────

namespace QRFarmPlot
{
	static const QRCrop::FCrop* CropOf(FName Food)
	{
		return Food.IsNone() ? nullptr : QRCrop::FindCrop(TCHAR_TO_ANSI(*Food.ToString().ToUpper()));
	}
}

bool AQRFarmPlotActor::CanSow(FName Food) { return QRFarmPlot::CropOf(Food) != nullptr; }

bool AQRFarmPlotActor::IsUnproven(const UObject* WorldContext, FName Food)
{
	const QRCrop::FCrop* Crop = QRFarmPlot::CropOf(Food);
	const UQRFoodLore* Lore = Crop && Crop->bWild && !AQRGameState::IsCreativeMode(WorldContext) ? UQRFoodLore::Get(WorldContext) : nullptr;
	return Lore && Lore->KnownOf(Food) < static_cast<uint8>(QRFood::EKnown::Tasted);
}

float AQRFarmPlotActor::CycleHours() const
{
	const QRCrop::FCrop* Crop = QRFarmPlot::CropOf(PlantedSeedId);
	return FMath::Max(1.0f, Crop && Crop->bWild ? Crop->Hours : GrowthHours);
}

bool AQRFarmPlotActor::IsThirsty() const
{
	const QRCrop::FCrop* Crop = QRFarmPlot::CropOf(PlantedSeedId);
	return Crop && Crop->bThirsty;
}

float AQRFarmPlotActor::Pieces(float Full) const
{
	if (bTrial) return 1.0f;
	const QRCrop::FCrop* Crop = QRFarmPlot::CropOf(PlantedSeedId);
	return Full * (Crop ? Crop->Times : 1.0f) * YieldShare();
}

FString AQRFarmPlotActor::SownLine() const
{
	const FString Name = FQRItemCatalog::DisplayNameOf(PlantedSeedId).ToString();
	const int32 Hours = FMath::CeilToInt32(CycleHours() / QRCrop::Pace(IsThirsty(), WaterKind != 0));
	FString Out = FString::Printf(TEXT("Sown with %s. Ripe in about %d h."), *Name, Hours);
	if (bTrial) Out += TEXT(" It is a trial: one piece, and then you know what it does to people.");
	if (IsVulnerable()) Out += TEXT(" Keep it clear of raw water and of hands that worked the native rows.");
	else if (IsThirsty() && WaterKind == 0) Out += TEXT(" It would grow quicker beside water.");
	return Out;
}

void AQRFarmPlotActor::SettleTrial()
{
	UQRFoodLore* Lore = UQRFoodLore::Get(this);
	if (!bTrial || !Lore) return;
	const FString Where = Lore->Prove(PlantedSeedId, TEXT("Trial bed"));
	const QRFood::EPoison Poison = QRFood::EPoison(Lore->PoisonOf(PlantedSeedId));
	const bool bKeep = Poison == QRFood::EPoison::None || QRFood::CookingHelps(Poison);
	if (const AQRGameMode* Mode = GetWorld()->GetAuthGameMode<AQRGameMode>(); Mode && Mode->MissionDirector)
		Mode->MissionDirector->TellAll(FText::FromString(Where + (bKeep ? TEXT(" The bed goes on growing it.")
			: TEXT(" The bed goes back to the usual crop after this."))));
	// Harvest() reads it: an empty seed leaves the bed to the farmers.
	if (!bKeep) bDropAfter = true;
}


void AQRFarmPlotActor::Plant(FName SeedId)
{
	bTrial              = !SeedId.IsNone() && IsUnproven(this, SeedId);
	bDropAfter          = false;
	PlantedSeedId       = SeedId;
	CurrentYieldItemId  = SeedId.IsNone() ? DefaultYieldItemId : SeedId;
	GrowthProgressHours = 0.0f;
	BaseState           = EQREarthCropBaseState::Stable;
	bHarvestable        = false;
	ExposureSum         = 0.0f;
	ExposureHours       = 0.0f;
	StormLoss           = 0.0f;
	ShowCrop();
}


void AQRFarmPlotActor::Harvest()
{
	if (!bHarvestable || CurrentYieldItemId.IsNone()) return;
	OnCropHarvested.Broadcast(CurrentYieldItemId);
	if (bDropAfter)
	{
		Plant(NAME_None);
		return;
	}
	bTrial = false;

	// Soft-reset: same seed, cleared progress. Mutation carries forward
	// in CurrentYieldItemId until the player gives the burn order. A row
	// that was only Contaminated starts its next cycle with a clean count.
	GrowthProgressHours = 0.0f;
	bHarvestable        = false;
	ExposureSum         = 0.0f;
	ExposureHours       = 0.0f;
	StormLoss           = 0.0f;
	if (BaseState != EQREarthCropBaseState::Mutated) BaseState = EQREarthCropBaseState::Stable;
	ShowCrop();
}


void AQRFarmPlotActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}


FName AQRFarmPlotActor::MutantId() const
{
	if (PlantedSeedId.IsNone()) return NAME_None;
	if (CachedMutantFor != PlantedSeedId)
	{
		CachedMutantFor = PlantedSeedId;
		const FString Seed = PlantedSeedId.ToString();
		const std::string_view Named = QRCrop::MutantOf(TCHAR_TO_ANSI(*Seed));
		const FName Candidate = Named.empty() ? FName(*(FString(TEXT("MUT_")) + Seed))
			: FName(ANSI_TO_TCHAR(Named.data()));   // a literal, so terminated
		// Only a cultivar the item table really has: a yield id with no
		// definition can never be harvested and would hold the plot for good.
		CachedMutant = UQRItemDefinition::FindById(Candidate) ? Candidate : NAME_None;
	}
	return CachedMutant;
}

bool AQRFarmPlotActor::IsVulnerable() const
{
	return !MutantId().IsNone();
}

float AQRFarmPlotActor::PressureNow() const
{
	return UQRMath::CrossContamExposure(ToxicSoil, InfectedWater, SporeLoad, FarmerCrossContamScore);
}

float AQRFarmPlotActor::MeanPressure() const
{
	return QRCrop::Mean(ExposureSum, ExposureHours);
}


void AQRFarmPlotActor::TickGameHours(float DeltaGameHours)
{
	if (DeltaGameHours <= 0.0f) return;
	// Here and not after growing: a load writes the state straight into the bed.
	ShowCrop();

	// The remedies run down and a dirty visit fades whether or not
	// anything is growing.
	LimeHoursLeft          = FMath::Max(0.0f, LimeHoursLeft - DeltaGameHours);
	CleanWaterHoursLeft    = FMath::Max(0.0f, CleanWaterHoursLeft - DeltaGameHours);
	FarmerCrossContamScore = QRCrop::HandsDecay(FarmerCrossContamScore, DeltaGameHours);

	SurveyClock += DeltaGameHours;
	if (SurveyClock >= 0.25f)
	{
		SurveyClock = 0.0f;
		RefreshSurroundings();
	}
	// These two follow their timers between surveys so pouring water or
	// liming reads at once.
	ToxicSoil     = QRCrop::SoilNow(RawSoil, LimeHoursLeft);
	InfectedWater = QRCrop::WaterRisk(QRFarmPlot::WaterOf(WaterKind), bWaterTreated, CleanWaterHoursLeft);

	TakeWeather();
	if (PlantedSeedId.IsNone() || bHarvestable) return;

	const bool  bVulnerable = IsVulnerable();
	const float Step        = FMath::Min(DeltaGameHours, FMath::Max(0.0f, CycleHours() - GrowthProgressHours));
	ExposureSum   += PressureNow() * Step;
	ExposureHours += Step;

	// Contaminated follows the running mean both ways: fix the cause in
	// time and the row recovers. A Mutated row has already branched.
	const QRCrop::State Reading = QRCrop::Growing(bVulnerable,
		BaseState == EQREarthCropBaseState::Mutated, MeanPressure(), ExposureHours, CropMutationThreshold);
	BaseState = Reading == QRCrop::State::Mutated ? EQREarthCropBaseState::Mutated
		: Reading == QRCrop::State::Contaminated ? EQREarthCropBaseState::Contaminated
		: EQREarthCropBaseState::Stable;

	GrowthProgressHours += DeltaGameHours * QRCrop::Pace(IsThirsty(), WaterKind != 0);
	if (GrowthProgressHours < CycleHours()) return;

	// Growth complete -- the mutation check, once per cycle.
	const FName MutId = MutantId();
	if (BaseState != EQREarthCropBaseState::Mutated
		&& QRCrop::Mutates(bVulnerable, MeanPressure(), CropMutationThreshold))
	{
		BaseState = EQREarthCropBaseState::Mutated;
		CurrentYieldItemId = MutId;

		// Codex registers the mutated cultivar as Observed -- player
		// has to research it to clear the "safe to eat" gate per the
		// food-safety pipeline.
		if (UWorld* W = GetWorld())
		{
			if (UQRCodexSubsystem* Codex = W->GetSubsystem<UQRCodexSubsystem>())
			{
				Codex->Record(MutId, TEXT("Flora"), FQRItemCatalog::DisplayNameOf(MutId),
					EQRCodexDiscoveryState::Observed);
			}
		}

		OnCropMutated.Broadcast(MutId);
		UE_LOG(LogTemp, Log,
			TEXT("[QRFarm] %s mutated -> %s (mean pressure %.2f >= %.2f)"),
			*PlantedSeedId.ToString(), *MutId.ToString(),
			MeanPressure(), CropMutationThreshold);
	}

	bHarvestable = true;
	SettleTrial();
}


void AQRFarmPlotActor::TakeWeather()
{
	const UQRWeatherComponent* Sky = QRSky::Over(this);
	if (!Sky || PlantedSeedId.IsNone() || AQRGameState::IsCreativeMode(this)) return;
	const UQRWeatherComponent::FPassed& Storm = Sky->GetPassed();
	// Nothing to beat down before anything is up.
	if (Storm.Hours <= 0.0f || QRCrop::StageOf(true, bHarvestable, GrowthProgressHours, CycleHours()) == QRCrop::Stage::Bare) return;
	const bool bWatered = CleanWaterHoursLeft > 0.0f || WaterKind != 0;
	// Pest Watching (colony study): somebody sees it coming and ties the rows down.
	const float Loss = QRWeather::CropHarm(QRWeather::ESky(uint8(Storm.Kind)), Storm.Strength, !IsVulnerable(), bWatered)
		* Storm.Hours * (1.0f - Overhead) * UQRResearchComponent::ColonyBonus(this, FName(TEXT("CropStormReduction")));
	if (Loss <= 0.0f) return;
	StormLoss = FMath::Min(QRWeather::WorstCropLoss, StormLoss + Loss);
}


void AQRFarmPlotActor::RefreshSurroundings()
{
	UWorld* W = GetWorld();
	if (!W) return;
	const FVector Here = GetActorLocation();
	Overhead = QRSky::Cover(W, Here + FVector(0.0, 0.0, 40.0), this);

	// Soil: the biome does not change, but worldgen may not have run the
	// first time a starter bed asks.
	if (SoilBiome.IsNone())
	{
		if (const UQRWorldGenSubsystem* Gen = W->GetSubsystem<UQRWorldGenSubsystem>())
		{
			SoilBiome = Gen->GetBiomeAt(Here);
			RawSoil   = QRCrop::Soil(TCHAR_TO_ANSI(*SoilBiome.ToString()));
		}
	}

	// Water: the worst source a farmer would draw from. Pools stream in
	// and out with the player, so a source once seen is remembered.
	for (TActorIterator<AQRWaterSource> It(W); It; ++It)
	{
		const AQRWaterSource_Runoff* Creek = Cast<AQRWaterSource_Runoff>(*It);
		const bool bInReach = Creek ? Creek->WithinReach(Here, WaterReachCm)
			: FVector::DistSquared(Here, It->GetActorLocation()) <= WaterReachCm * WaterReachCm;
		if (!bInReach) continue;
		const uint8 Kind = static_cast<uint8>(It->bBrine ? QRCrop::Water::Brine : QRCrop::Water::Pool);
		WaterKind = FMath::Max(WaterKind, Kind);
	}

	bWaterTreated = false;
	if (const AGameStateBase* GS = W->GetGameState())
	{
		if (const UQRResearchComponent* Research = GS->FindComponentByClass<UQRResearchComponent>())
		{
			bWaterTreated = Research->IsTechUnlocked(FName(TEXT("TN_WATER_SAFETY")));
		}
	}

	RecomputeSporeLoad();
}


void AQRFarmPlotActor::RecomputeSporeLoad()
{
	UWorld* W = GetWorld();
	if (!W) return;

	const FVector MyLoc = GetActorLocation();
	const float R2 = SporePressureRadiusCm * SporePressureRadiusCm;

	float Load = 0.0f;
	for (TActorIterator<AQRFarmPlotActor> It(W); It; ++It)
	{
		AQRFarmPlotActor* Other = *It;
		if (!Other || Other == this) continue;
		const bool bTurned = Other->BaseState == EQREarthCropBaseState::Mutated;
		if (!bTurned && !Other->bTrial) continue;
		if (FVector::DistSquared(MyLoc, Other->GetActorLocation()) > R2) continue;
		if (!bTurned) { Load += QRCrop::TrialSpores; continue; }
		// Each nearby mutated plot adds 1.0 for as long as it stands.
		Load += 1.0f;
	}
	// A Mawcap Prime's fog reaches farther than a mutated bed's dust (bible
	// SporePressureLocal +0.18).
	for (TActorIterator<AQRFlora_MawcapBloomPrime> It(W); It; ++It)
	{
		if (!It->bIsDepleted && FVector::DistSquared(MyLoc, It->GetActorLocation()) < FMath::Square(4000.0f)) Load += 0.18f;
	}
	SporeLoad = FMath::Min(Load, 5.0f);
}


void AQRFarmPlotActor::NoteCareVisit(float FarmerScore)
{
	FarmerCrossContamScore = FMath::Clamp(FMath::Max(FarmerCrossContamScore, FarmerScore), 0.0f, QRCrop::HandsCap);
}

void AQRFarmPlotActor::BurnAndReplant()
{
	const FName Seed = PlantedSeedId;
	Plant(Seed);
	// The ash of the burn does not carry the last farmer's hands with it.
	FarmerCrossContamScore = 0.0f;
}

void AQRFarmPlotActor::Resow(FName SeedId)
{
	if (SeedId.IsNone()) return;
	Plant(SeedId);
	FarmerCrossContamScore = 0.0f;
}

bool AQRFarmPlotActor::Lime()
{
	if (RawSoil <= 0.0f || LimeHoursLeft > 0.0f) return false;
	LimeHoursLeft = QRCrop::LimeHours;
	ToxicSoil     = QRCrop::SoilNow(RawSoil, LimeHoursLeft);
	return true;
}

int32 AQRFarmPlotActor::PourCleanWater(int32 AvailableML)
{
	const int32 Used = QRCrop::PourML(CleanWaterHoursLeft, AvailableML);
	if (Used <= 0) return 0;
	CleanWaterHoursLeft = QRCrop::CarriedHours(CleanWaterHoursLeft, Used);
	InfectedWater = QRCrop::WaterRisk(QRFarmPlot::WaterOf(WaterKind), bWaterTreated, CleanWaterHoursLeft);
	return Used;
}


FText AQRFarmPlotActor::GetPromptName() const
{
	if (PlantedSeedId.IsNone()) return NSLOCTEXT("QR", "PlotFallow", "Fallow bed");
	return FQRItemCatalog::DisplayNameOf(CurrentYieldItemId);
}

FText AQRFarmPlotActor::GetInteractVerb(const UQRItemInstance* Held) const
{
	const UQRItemDefinition* Def = (Held && Held->IsValid()) ? Held->Definition.Get() : nullptr;
	if (bHarvestable) return NSLOCTEXT("QR", "PlotPick", "Pick the crop");
	if (Def && Def->ItemId != PlantedSeedId && CanSow(Def->ItemId))
	{
		const bool bBare = QRCrop::StageOf(!PlantedSeedId.IsNone(), false, GrowthProgressHours, CycleHours()) == QRCrop::Stage::Bare;
		return FText::Format(bBare ? NSLOCTEXT("QR", "PlotSow", "Sow {0}") : NSLOCTEXT("QR", "PlotSowOver", "Inspect   (crouch to sow {0} instead)"),
			FQRItemCatalog::DisplayNameOf(Def->ItemId));
	}
	if (Def && Def->LiquidCapacityML > 0 && Held->LiquidML > 0 && Held->bLiquidSafe && DrawsRawWater())
		return NSLOCTEXT("QR", "PlotWater", "Water with clean water");
	if (Def && Def->ItemId == WoodAshId() && SoilIsToxic() && !IsLimed())
		return NSLOCTEXT("QR", "PlotLime", "Lime the soil");
	return AtRisk() ? NSLOCTEXT("QR", "PlotInspectRisk", "Inspect (at risk)") : NSLOCTEXT("QR", "PlotInspect", "Inspect");
}

FString AQRFarmPlotActor::StatusLine() const
{
	if (PlantedSeedId.IsNone()) return TEXT("Fallow bed");
	const FString Crop = FQRItemCatalog::DisplayNameOf(CurrentYieldItemId).ToString();
	FString Growth = bHarvestable ? FString(TEXT("ready"))
		: FString::Printf(TEXT("%d%%"), FMath::FloorToInt(100.0f * GrowthProgressHours / CycleHours()));
	if (StormLoss >= 0.05f) Growth += FString::Printf(TEXT(", storms took %d%%"), FMath::RoundToInt32(100.0f * StormLoss));
	if (BaseState == EQREarthCropBaseState::Mutated)
		return FString::Printf(TEXT("%s   %s   /   MUTATED, spreading spores to beds within %d m"),
			*Crop, *Growth, FMath::RoundToInt(SporePressureRadiusCm / 100.0f));
	if (bTrial && !bHarvestable)
		return FString::Printf(TEXT("%s   %s   /   TRIAL, effect on people unknown"), *Crop, *Growth);
	if (!IsVulnerable())
		return FString::Printf(TEXT("%s   %s   /   native crop, does not mutate"), *Crop, *Growth);
	return FString::Printf(TEXT("%s   %s   /   %s   /   pressure %.1f of %.1f this cycle"), *Crop, *Growth,
		BaseState == EQREarthCropBaseState::Contaminated ? TEXT("CONTAMINATED") : TEXT("clean"),
		MeanPressure(), CropMutationThreshold);
}

FString AQRFarmPlotActor::RiskReport() const
{
	FString Out = StatusLine();
	if (PlantedSeedId.IsNone()) return Out;
	if (BaseState == EQREarthCropBaseState::Mutated)
		return Out + TEXT("\nThe cultivar has turned and will not turn back. Give the burn order at the depot to re-sow clean seed.");
	if (StormLoss >= 0.05f) Out += TEXT("\nWhat a storm beats down is gone. A roof over the bed keeps the next one off.");
	if (bTrial && !bHarvestable) Out += FString::Printf(TEXT("\nIts dust drifts %d m. Keep Earth crops further away than that."), FMath::RoundToInt32(SporePressureRadiusCm / 100.0f));
	if (IsThirsty() && WaterKind == 0) Out += TEXT("\nIt grows slowly here: no pool or creek within reach.");
	if (!IsVulnerable()) return Out;

	// Each live term with its number, then the fix for the largest.
	TArray<FString> Terms;
	if (ToxicSoil > 0.0f)
		Terms.Add(FString::Printf(TEXT("%s soil %.1f%s"), *SoilBiome.ToString(), ToxicSoil, IsLimed() ? TEXT(" (limed)") : TEXT("")));
	if (InfectedWater > 0.0f)
		Terms.Add(FString::Printf(TEXT("%s %.1f"),
			WaterKind == static_cast<uint8>(QRCrop::Water::Brine) ? TEXT("brine water") : TEXT("raw pool water"), InfectedWater));
	if (SporeLoad > 0.0f) Terms.Add(FString::Printf(TEXT("spores from mutated and trial beds %.1f"), SporeLoad));
	if (FarmerCrossContamScore >= 0.05f) Terms.Add(FString::Printf(TEXT("farmer's hands %.1f"), FarmerCrossContamScore));
	if (Terms.IsEmpty())
	{
		Out += TEXT("\nNothing is pressing on this bed now.");
		if (CleanWaterHoursLeft > 0.0f) Out += FString::Printf(TEXT(" Clean water lasts %d h."), FMath::CeilToInt(CleanWaterHoursLeft));
		return Out;
	}
	Out += FString::Printf(TEXT("\nNow %.1f:   "), PressureNow()) + FString::Join(Terms, TEXT("   +   "));
	Out += FString::Printf(TEXT("\nContaminated at a mean of %.1f, mutates at %.1f when the crop ripens."),
		CropMutationThreshold * 0.5f, CropMutationThreshold);
	switch (QRCrop::Worst(ToxicSoil, InfectedWater, SporeLoad, FarmerCrossContamScore))
	{
	case QRCrop::Cause::Soil:
		Out += IsLimed() ? TEXT("\nThe ash has done what it can. Move the bed off this ground.")
			: TEXT("\nLime it: F with a Wood Ash Bag in hand, or from the depot panel. Lasts a week.");
		break;
	case QRCrop::Cause::Water:
		Out += bWaterTreated ? TEXT("\nPour safe canteen water on the bed (F), or move it away from the water.")
			: TEXT("\nPour safe canteen water on the bed (F), or research Water Safety so the crew treats what it draws.");
		break;
	case QRCrop::Cause::Spores:
		Out += TEXT("\nBurn the mutated beds nearby from the depot panel, and sow trials further off.");
		break;
	case QRCrop::Cause::Hands:
		Out += TEXT("\nHave the farmers scrub up at the depot panel (one Wood Ash Bag), and keep native rows apart from Earth crops.");
		break;
	default: break;
	}
	return Out;
}


void AQRFarmPlotActor::UseBy(AQRCharacter* Player)
{
	if (!Player || !HasAuthority()) return;

	UQRInventoryComponent* Pack = Player->Inventory;
	UQRItemInstance* Held = Pack ? Pack->HandSlot.Get() : nullptr;
	const UQRItemDefinition* HeldDef = (Held && Held->IsValid()) ? Held->Definition.Get() : nullptr;

	if (bHarvestable && Pack)
	{
		const FName Picked = CurrentYieldItemId;
		const UQRItemDefinition* Def = UQRItemDefinition::FindById(Picked);
		const int32 Count = FMath::Max(1, FMath::FloorToInt32(Pieces(float(GetDefault<AQRNPCColonist>()->HarvestYieldPerPlot))));
		int32 Left = Count;
		if (Def) Pack->TryAddByDefinition(Def, Count, Left);
		if (Left == Count)
		{
			QRFarmPlot::Tell(Player, TEXT("Your pack has no room for it."));
			return;
		}
		if (Left > 0) UQRArrowEffects::DropOnGround(GetWorld(), Picked, Left, GetActorLocation(), this);
		Harvest();
		return;
	}
	const bool bCanSow = HeldDef && HeldDef->ItemId != PlantedSeedId && CanSow(HeldDef->ItemId);
	if (bCanSow && (Player->bIsCrouched || QRCrop::StageOf(!PlantedSeedId.IsNone(), false, GrowthProgressHours, CycleHours()) == QRCrop::Stage::Bare))
	{
		const FName Seed = HeldDef->ItemId;
		if (!Pack->ConsumeInstance(Held, 1)) return;
		Resow(Seed);
		QRFarmPlot::Tell(Player, SownLine());
		return;
	}

	if (HeldDef && HeldDef->LiquidCapacityML > 0 && Held->LiquidML > 0 && DrawsRawWater())
	{
		if (!Held->bLiquidSafe)
		{
			QRFarmPlot::Tell(Player, TEXT("That water is raw: it is what is making the bed sick. Boil it or use a pellet first."));
			return;
		}
		const int32 Used = PourCleanWater(Held->LiquidML);
		if (Used > 0)
		{
			Held->LiquidML -= Used;
			if (Held->LiquidML <= 0) Held->bLiquidSafe = false;   // an empty vessel holds nothing safe
			Pack->OnInventoryChanged.Broadcast();
			QRFarmPlot::Tell(Player, FString::Printf(TEXT("Poured %d mL. Clean water for %d h on this bed."),
				Used, FMath::CeilToInt(CleanWaterHoursLeft)));
			return;
		}
	}
	else if (HeldDef && HeldDef->ItemId == WoodAshId() && SoilIsToxic())
	{
		if (IsLimed())
		{
			QRFarmPlot::Tell(Player, FString::Printf(TEXT("Already limed: %d h left."), FMath::CeilToInt(LimeHoursLeft)));
			return;
		}
		if (Pack->ConsumeInstance(Held, 1) && Lime())
		{
			QRFarmPlot::Tell(Player, FString::Printf(TEXT("Limed with wood ash. Soil pressure %.1f for a week."), ToxicSoil));
			return;
		}
	}
	QRFarmPlot::Tell(Player, RiskReport());
}


void AQRFarmPlotActor::CaptureAll(UWorld* World, TArray<FQRPlotHygieneSaveData>& Out)
{
	Out.Reset();
	if (!World) return;
	for (TActorIterator<AQRFarmPlotActor> It(World); It; ++It)
	{
		FQRPlotHygieneSaveData Row;
		Row.Location        = It->GetActorLocation();
		Row.ExposureSum     = It->ExposureSum;
		Row.ExposureHours   = It->ExposureHours;
		Row.FarmerScore     = It->FarmerCrossContamScore;
		Row.LimeHours       = It->LimeHoursLeft;
		Row.CleanWaterHours = It->CleanWaterHoursLeft;
		Row.WaterKind       = It->WaterKind;
		Row.StormLoss       = It->StormLoss;
		Row.bTrial          = It->bTrial;
		Row.bDropAfter      = It->bDropAfter;
		Out.Add(Row);
	}
}

void AQRFarmPlotActor::ApplyAll(UWorld* World, const TArray<FQRPlotHygieneSaveData>& Saved)
{
	if (!World) return;
	for (TActorIterator<AQRFarmPlotActor> It(World); It; ++It)
	{
		for (const FQRPlotHygieneSaveData& Row : Saved)
		{
			if (FVector::DistSquared(Row.Location, It->GetActorLocation()) > FMath::Square(50.0f)) continue;
			It->ExposureSum            = Row.ExposureSum;
			It->ExposureHours          = Row.ExposureHours;
			It->FarmerCrossContamScore = Row.FarmerScore;
			It->LimeHoursLeft          = Row.LimeHours;
			It->CleanWaterHoursLeft    = Row.CleanWaterHours;
			It->WaterKind              = Row.WaterKind;
			It->bTrial                 = Row.bTrial;
			It->bDropAfter             = Row.bDropAfter;
			It->StormLoss              = FMath::Clamp(Row.StormLoss, 0.0f, QRWeather::WorstCropLoss);
			It->SurveyClock            = 1.0f;   // re-read the surroundings on the next tick
			break;
		}
		It->ShowCrop();   // the crop itself came back with the build piece
	}
}
