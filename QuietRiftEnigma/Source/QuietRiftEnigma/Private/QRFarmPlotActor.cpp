#include "QRFarmPlotActor.h"
#include "QRCropRules.h"
#include "QRCharacter.h"
#include "QRInventoryComponent.h"
#include "QRItemCatalog.h"
#include "QRItemInstance.h"
#include "QRMath.h"
#include "QRResearchComponent.h"
#include "QRSaveTypes.h"
#include "QRWaterSource.h"
#include "QRWorldGenSubsystem.h"
#include "GameFramework/GameStateBase.h"
#include "QRCodexSubsystem.h"
#include "QRItemDefinition.h"
#include "Components/StaticMeshComponent.h"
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
}


FName AQRFarmPlotActor::PotatoId()       { return FName(TEXT("FOD_POTATO_EARTH")); }
FName AQRFarmPlotActor::MutantPotatoId() { return FName(TEXT("FOD_POTATO_MUTATED")); }


void AQRFarmPlotActor::Plant(FName SeedId)
{
	PlantedSeedId       = SeedId;
	CurrentYieldItemId  = SeedId.IsNone() ? DefaultYieldItemId : SeedId;
	GrowthProgressHours = 0.0f;
	BaseState           = EQREarthCropBaseState::Stable;
	bHarvestable        = false;
	ExposureSum         = 0.0f;
	ExposureHours       = 0.0f;
}


void AQRFarmPlotActor::Harvest()
{
	if (!bHarvestable || CurrentYieldItemId.IsNone()) return;
	OnCropHarvested.Broadcast(CurrentYieldItemId);

	// Soft-reset: same seed, cleared progress. Mutation carries forward
	// in CurrentYieldItemId until the player gives the burn order. A row
	// that was only Contaminated starts its next cycle with a clean count.
	GrowthProgressHours = 0.0f;
	bHarvestable        = false;
	ExposureSum         = 0.0f;
	ExposureHours       = 0.0f;
	if (BaseState != EQREarthCropBaseState::Mutated) BaseState = EQREarthCropBaseState::Stable;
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

	if (PlantedSeedId.IsNone() || bHarvestable) return;

	const bool  bVulnerable = IsVulnerable();
	const float Step        = FMath::Min(DeltaGameHours, FMath::Max(0.0f, GrowthHours - GrowthProgressHours));
	ExposureSum   += PressureNow() * Step;
	ExposureHours += Step;

	// Contaminated follows the running mean both ways: fix the cause in
	// time and the row recovers. A Mutated row has already branched.
	const QRCrop::State Reading = QRCrop::Growing(bVulnerable,
		BaseState == EQREarthCropBaseState::Mutated, MeanPressure(), ExposureHours, CropMutationThreshold);
	BaseState = Reading == QRCrop::State::Mutated ? EQREarthCropBaseState::Mutated
		: Reading == QRCrop::State::Contaminated ? EQREarthCropBaseState::Contaminated
		: EQREarthCropBaseState::Stable;

	GrowthProgressHours += DeltaGameHours;
	if (GrowthProgressHours < GrowthHours) return;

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
}


void AQRFarmPlotActor::RefreshSurroundings()
{
	UWorld* W = GetWorld();
	if (!W) return;
	const FVector Here = GetActorLocation();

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
		if (Other->BaseState != EQREarthCropBaseState::Mutated) continue;
		if (FVector::DistSquared(MyLoc, Other->GetActorLocation()) > R2) continue;
		// Each nearby mutated plot adds 1.0 for as long as it stands.
		Load += 1.0f;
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
	const FString Growth = bHarvestable ? FString(TEXT("ready"))
		: FString::Printf(TEXT("%d%%"), FMath::FloorToInt(100.0f * GrowthProgressHours / FMath::Max(GrowthHours, 1.0f)));
	if (BaseState == EQREarthCropBaseState::Mutated)
		return FString::Printf(TEXT("%s   %s   /   MUTATED, spreading spores to beds within %d m"),
			*Crop, *Growth, FMath::RoundToInt(SporePressureRadiusCm / 100.0f));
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
	if (!IsVulnerable()) return Out;

	// Each live term with its number, then the fix for the largest.
	TArray<FString> Terms;
	if (ToxicSoil > 0.0f)
		Terms.Add(FString::Printf(TEXT("%s soil %.1f%s"), *SoilBiome.ToString(), ToxicSoil, IsLimed() ? TEXT(" (limed)") : TEXT("")));
	if (InfectedWater > 0.0f)
		Terms.Add(FString::Printf(TEXT("%s %.1f"),
			WaterKind == static_cast<uint8>(QRCrop::Water::Brine) ? TEXT("brine water") : TEXT("raw pool water"), InfectedWater));
	if (SporeLoad > 0.0f) Terms.Add(FString::Printf(TEXT("spores from mutated beds %.1f"), SporeLoad));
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
		Out += TEXT("\nBurn the mutated beds nearby from the depot panel.");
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
			It->SurveyClock            = 1.0f;   // re-read the surroundings on the next tick
			break;
		}
	}
}
