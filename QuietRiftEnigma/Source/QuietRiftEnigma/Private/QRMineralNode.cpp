#include "QRMineralNode.h"
#include "QRGameplayTags.h"
#include "Net/UnrealNetwork.h"
#include "Engine/StaticMesh.h"

namespace
{
	const TCHAR* QRRockDir   = TEXT("/Game/ScifiJungle/Models/Nature/Rocks/");
	const TCHAR* QRDebrisDir = TEXT("/Game/ScifiJungle/Models/Nature/Rocks/Debris/");
	const TCHAR* QRJungleDir = TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/");
	const TCHAR* QRWoodDir   = TEXT("/Game/WoodenProps/StaticMeshes/SingleParts/");

	FSoftObjectPath QRMeshPath(const TCHAR* Dir, const FString& Name)
	{
		return FSoftObjectPath(FString(Dir) + Name + TEXT(".") + Name);
	}

	// Size and blocking per kind. Pickaxe ore and boulders block pawns;
	// ground litter (grit, tar, crust, fiber, scrap) is walk-through.
	struct FQRKindBody { float HeightCm; bool bBlocks; int32 Charges; float RegrowHours; };

	FQRKindBody QRKindBody(EQRNodeKind K)
	{
		switch (K)
		{
		case EQRNodeKind::Stone:      return { 110.0f, true,  5,  96.0f };
		case EQRNodeKind::Razorstone: return { 140.0f, true,  4, 168.0f };
		case EQRNodeKind::ClearGrit:  return {  45.0f, false, 4,  48.0f };
		case EQRNodeKind::Fluxstone:  return { 100.0f, true,  4, 120.0f };
		case EQRNodeKind::Magnet:     return { 130.0f, true,  3, 240.0f };
		case EQRNodeKind::Sunwire:    return { 130.0f, true,  3, 240.0f };
		case EQRNodeKind::Frostspark: return { 120.0f, true,  3, 200.0f };
		case EQRNodeKind::Darkglass:  return { 170.0f, true,  3, 240.0f };
		case EQRNodeKind::Scrap:      return {  60.0f, false, 3, 720.0f };
		case EQRNodeKind::TarSeep:    return {  50.0f, false, 4,  72.0f };
		case EQRNodeKind::BrineCrust: return {  45.0f, false, 3,  96.0f };
		case EQRNodeKind::Vitrified:  return {  80.0f, false, 3, 168.0f };
		case EQRNodeKind::Fiber:      return {  80.0f, false, 4,  24.0f };
		// Lying litter: TargetHeightCm is the mesh's Z extent, so a log
		// mesh scaled to 9 cm thick reads as an arm-length stick.
		case EQRNodeKind::Sticks:     return {   9.0f, false, 2,  36.0f };
		case EQRNodeKind::Pebbles:    return {  22.0f, false, 2,  48.0f };
		}
		return { 100.0f, false, 3, 96.0f };
	}
}

AQRMineralNode::AQRMineralNode()
{
	PreferredBiome = EQRBiomeType::RockyHighland;
	HarvestResearchFamily = EQRResearchFamily::Materials;
}

void AQRMineralNode::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRMineralNode,Kind);
	DOREPLIFETIME(AQRMineralNode,Variant);
}

void AQRMineralNode::GetKindMeshPaths(EQRNodeKind InKind, TArray<FSoftObjectPath>& Out)
{
	// Prefix + number (FString::Printf needs a literal format).
	auto Range = [&Out](const TCHAR* Dir, const TCHAR* Prefix, int32 From, int32 To)
	{
		for (int32 i = From; i <= To; ++i)
		{
			Out.Add(QRMeshPath(Dir, FString(Prefix) + FString::FromInt(i)));
		}
	};
	switch (InKind)
	{
	case EQRNodeKind::Stone:      Range(QRRockDir, TEXT("SM_Rock_Boulder_"), 1, 10); break;
	case EQRNodeKind::Razorstone: Range(QRRockDir, TEXT("SM_Cave_Hexa"), 1, 4); break;
	case EQRNodeKind::Frostspark: Range(QRRockDir, TEXT("SM_Cave_Hexa"), 5, 8); break;
	case EQRNodeKind::Fluxstone:  Range(QRRockDir, TEXT("SM_Medium_Rock_"), 1, 9); break;
	case EQRNodeKind::Magnet:
	case EQRNodeKind::Sunwire:    Out.Add(QRMeshPath(QRRockDir, TEXT("SM_Mineral1"))); break;
	case EQRNodeKind::Darkglass:
		Out.Add(QRMeshPath(QRRockDir, TEXT("SM_Cave_Spike3")));
		Out.Add(QRMeshPath(QRRockDir, TEXT("SM_Cave_Spike5")));
		Out.Add(QRMeshPath(QRRockDir, TEXT("SM_Cave_Spike6")));
		break;
	case EQRNodeKind::ClearGrit:
		// Irregular names on disk: "Rocks1" but "Rocks_2".."Rocks_4".
		Out.Add(QRMeshPath(QRDebrisDir, TEXT("SM_Debris_Dry_Rocks1")));
		Range(QRDebrisDir, TEXT("SM_Debris_Dry_Rocks_"), 2, 4);
		break;
	case EQRNodeKind::Scrap:      Range(QRDebrisDir, TEXT("SM_Debris_Shore_Rocks_"), 1, 4); break;
	case EQRNodeKind::TarSeep:    Range(QRDebrisDir, TEXT("SM_Debris_Jungle_Rocks_"), 1, 2); break;
	case EQRNodeKind::BrineCrust: Range(QRRockDir, TEXT("SM_Rock_Flake"), 1, 3); break;
	case EQRNodeKind::Vitrified:  Range(QRRockDir, TEXT("SM_Rock_Shard_"), 1, 5); break;
	case EQRNodeKind::Fiber:      Out.Add(QRMeshPath(QRJungleDir, TEXT("SM_Jungle_BushGrass1"))); break;
	case EQRNodeKind::Sticks:
		Out.Add(QRMeshPath(QRWoodDir, TEXT("SingleLog1")));
		Out.Add(QRMeshPath(QRWoodDir, TEXT("SingleLog2")));
		break;
	case EQRNodeKind::Pebbles:
		Out.Add(QRMeshPath(QRDebrisDir, TEXT("SM_Debris_Dry_Rocks1")));
		Range(QRDebrisDir, TEXT("SM_Debris_Dry_Rocks_"), 2, 4);
		break;
	}
}

void AQRMineralNode::GetKindBodyVariants(EQRNodeKind InKind, TArray<FQRHarvestBodyVariant>& Out)
{
	// Real size, a touch larger so a pickup reads on the forest floor.
	// TargetHeightCm is the mesh's Z extent (manifest size_cm[2]).
	auto Add = [&Out](const TCHAR* Bucket, const TCHAR* Name, float HeightCm, float Weight)
	{
		const FString Path = FString::Printf(TEXT("/Game/Meshes/%s/SM_QR_%s.SM_QR_%s"), Bucket, Name, Name);
		Out.Add({ TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(Path)), HeightCm, Weight });
	};
	switch (InKind)
	{
	case EQRNodeKind::Sticks:
		Add(TEXT("Flora"), TEXT("ForkedStick"), 5.5f, 1.0f);    // 39 x 22 x 4.4 cm -> ~48 cm long
		break;
	case EQRNodeKind::Pebbles:
		Add(TEXT("Flora"), TEXT("BasaltChip"), 10.0f, 2.0f);    // 15 x 11 x 8.5 cm
		Add(TEXT("Rocks"), TEXT("ShelfCobble"), 18.0f, 2.0f);   // 25 x 25 x 20 cm
		Add(TEXT("Rocks"), TEXT("VesicleChip"), 7.5f, 1.0f);    // 10 x 7 x 6 cm
		break;
	default:
		break;
	}
}

void AQRMineralNode::ConfigureFromKind()
{
	const FGameplayTag Pick(QRGameplayTags::Tool_Pickaxe);
	const FGameplayTag Hand;   // empty = bare hands
	auto Y = [this](const TCHAR* Id, int32 Min, int32 Max, float Chance, const FGameplayTag& Tool)
	{
		FQRHarvestYield E;
		E.ItemId = FName(Id);
		E.MinQuantity = Min;
		E.MaxQuantity = Max;
		E.DropChance = Chance;
		E.RequiredToolTag = Tool;
		HarvestYields.Add(E);
	};

	HarvestYields.Reset();
	switch (Kind)
	{
	case EQRNodeKind::Stone:
		Y(TEXT("MAT_STONE_CHUNK"),  1, 2, 1.0f,  Hand);
		Y(TEXT("MAT_SAND_GRIT"),    1, 2, 0.5f,  Hand);
		Y(TEXT("MAT_CLAY_BINDING"), 1, 1, 0.3f,  Hand);
		Y(TEXT("MAT_SPARKSTONE_SHARD"), 1, 1, 0.15f, Hand);   // "Stone outcrop: stone, flint chance"
		Y(TEXT("MAT_STONE_CHUNK"),  2, 4, 1.0f,  Pick);
		Y(TEXT("MAT_GRAVEL_SHARP"), 1, 2, 0.6f,  Pick);
		break;
	case EQRNodeKind::Razorstone:
		Y(TEXT("MAT_RAZOR_SHARD"),      1, 1, 0.6f,  Hand);
		Y(TEXT("MAT_SPARKSTONE_SHARD"), 1, 1, 0.3f,  Hand);   // loose chips at the base
		Y(TEXT("MAT_RAZOR_SHARD"),      1, 3, 1.0f,  Pick);
		Y(TEXT("MAT_STRIKE_CHIP"),      1, 2, 0.8f,  Pick);
		Y(TEXT("MAT_SPARKSTONE_SHARD"), 1, 1, 0.4f,  Pick);
		Y(TEXT("MAT_SPARKSTONE_CORE"),  1, 1, 0.08f, Pick);
		break;
	case EQRNodeKind::ClearGrit:
		Y(TEXT("MAT_CLEAR_GRIT"), 1, 3, 1.0f, Hand);
		Y(TEXT("MAT_SAND_GRIT"),  1, 2, 0.7f, Hand);
		Y(TEXT("MAT_SILICA_SAND"), 1, 2, 0.6f, Hand);   // Ceramic Insulator input
		break;
	case EQRNodeKind::Fluxstone:
		Y(TEXT("MAT_FLUX_PEBBLE"), 1, 1, 0.5f, Hand);
		Y(TEXT("MAT_FLUX_PEBBLE"), 1, 3, 1.0f, Pick);
		break;
	case EQRNodeKind::Magnet:
		Y(TEXT("MAT_STONE_CHUNK"),  1, 1, 0.5f, Hand);
		Y(TEXT("MAT_MAGNET_GRAIN"), 1, 2, 1.0f, Pick);
		break;
	case EQRNodeKind::Sunwire:
		Y(TEXT("MAT_STONE_CHUNK"),  1, 1, 0.5f, Hand);
		Y(TEXT("MAT_SUNWIRE_VEIN"), 1, 2, 1.0f, Pick);
		break;
	case EQRNodeKind::Frostspark:
		Y(TEXT("MAT_STONE_CHUNK"),       1, 1, 0.5f, Hand);
		Y(TEXT("MAT_FROSTSPARK_NODULE"), 1, 2, 1.0f, Pick);
		break;
	case EQRNodeKind::Darkglass:
		Y(TEXT("MAT_DARKGLASS_CHUNK"),  1, 1, 0.3f,  Hand);
		Y(TEXT("MAT_DARKGLASS_CHUNK"),  1, 2, 1.0f,  Pick);
		Y(TEXT("MAT_BLACKGLASS_PLATE"), 1, 1, 0.25f, Pick);
		break;
	case EQRNodeKind::Scrap:
		Y(TEXT("MAT_SCRAP_METAL"), 1, 3, 1.0f, Hand);
		break;
	case EQRNodeKind::TarSeep:
		Y(TEXT("MAT_TAR_GLOB"), 1, 2, 1.0f, Hand);
		break;
	case EQRNodeKind::BrineCrust:
		Y(TEXT("MAT_BITTER_CRYSTAL"), 1, 2, 1.0f, Hand);
		break;
	case EQRNodeKind::Vitrified:
		Y(TEXT("MAT_VITRIFIED_NODULE"), 1, 1, 0.6f, Hand);
		Y(TEXT("MAT_VITRIFIED_NODULE"), 1, 2, 1.0f, Pick);
		Y(TEXT("MAT_GLASS_SHARD"),      1, 2, 0.6f, Pick);   // glass dust, lenses, vials
		break;
	case EQRNodeKind::Fiber:
		Y(TEXT("MAT_FIBER_BUNDLE"), 1, 3, 1.0f, Hand);
		break;
	case EQRNodeKind::Sticks:
		Y(TEXT("MAT_BRANCH"),       2, 4, 1.0f, Hand);
		Y(TEXT("MAT_FIBER_BUNDLE"), 1, 1, 0.25f, Hand);   // dry bark strips
		break;
	case EQRNodeKind::Pebbles:
		Y(TEXT("MAT_STONE_CHUNK"),      1, 2, 1.0f,  Hand);
		Y(TEXT("MAT_SPARKSTONE_SHARD"), 1, 1, bStarterShard ? 1.f : 0.45f, Hand);   // the knapping stone
		break;
	}

	const FQRKindBody Body = QRKindBody(Kind);
	MaxHarvestCharges = Body.Charges;
	RegrowthTimeHours = Body.RegrowHours;
	bBlocksPawns      = Body.bBlocks;

	// Deterministic size jitter from the variant (golden-ratio spread).
	const uint32 V = static_cast<uint32>(FMath::Abs(Variant));
	const float Frac = FMath::Frac(static_cast<float>(V) * 0.6180339f);
	TargetHeightCm = Body.HeightCm * (0.85f + 0.3f * Frac);
	BodyVariants.Reset();
	GetKindBodyVariants(Kind, BodyVariants);
	for (FQRHarvestBodyVariant& B : BodyVariants)
	{
		B.TargetHeightCm *= 0.9f + 0.2f * Frac;
	}

	TArray<FSoftObjectPath> Paths;
	GetKindMeshPaths(Kind, Paths);
	if (Paths.Num() > 0)
	{
		DefaultMesh = TSoftObjectPtr<UStaticMesh>(Paths[V % static_cast<uint32>(Paths.Num())]);
	}

	const UEnum* KE = StaticEnum<EQRNodeKind>();
	DisplayName = KE->GetDisplayNameTextByValue(static_cast<int64>(Kind));
	SpeciesId   = FName(*(TEXT("NODE_") + KE->GetNameStringByValue(static_cast<int64>(Kind)).ToUpper()));
}

void AQRMineralNode::BeginPlay()
{
	// Before Super: the base sets RemainingCharges from MaxHarvestCharges
	// and loads DefaultMesh in its BeginPlay.
	if (bAutoConfigure)
	{
		ConfigureFromKind();
	}
	Super::BeginPlay();
}

FText AQRMineralNode::GetInteractVerb() const
{
	switch (Kind)
	{
	case EQRNodeKind::Scrap:      return NSLOCTEXT("QR", "VerbSalvage", "Salvage");
	case EQRNodeKind::ClearGrit:
	case EQRNodeKind::TarSeep:
	case EQRNodeKind::BrineCrust:
	case EQRNodeKind::Fiber:      return NSLOCTEXT("QR", "VerbGather", "Gather");
	case EQRNodeKind::Sticks:
	case EQRNodeKind::Pebbles:    return NSLOCTEXT("QR", "VerbPickUp", "Pick up");
	default:                      return NSLOCTEXT("QR", "VerbMine", "Mine");
	}
}
