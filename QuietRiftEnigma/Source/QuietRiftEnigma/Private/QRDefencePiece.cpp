#include "QRDefencePiece.h"
#include "QRDefenceDirector.h"
#include "QRCharacter.h"
#include "QRColonyActorIndex.h"
#include "QRDepotActor.h"
#include "QREscapeRules.h"
#include "QRFieldEffects.h"
#include "QRGameMode.h"
#include "QRGameState.h"
#include "QRInventoryComponent.h"
#include "QRItemCatalog.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRNPCActor.h"
#include "QRNPCMovement.h"
#include "QRColonyBoardComponent.h"
#include "QRPowerPiece.h"
#include "QRSky.h"
#include "QRWildlifeAIController.h"
#include "QRSurvivalComponent.h"
#include "QRWeaponComponent.h"
#include "QRWorldItem.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"

namespace QRDefencePieceLocal
{
	using QRDefence::Place;
	using QRDefence::Good;

	static const FName WatchId(TEXT("BLD_WATCH_POST"));
	static const FName SafeId(TEXT("BLD_SAFE_ROOM"));
	static const FName RallyId(TEXT("BLD_RALLY_POINT"));
	static const FName LockerId(TEXT("PLACE_AMMUNITION_LOCKER"));   // the GDD's own id
	static const FName NestId(TEXT("BLD_GUN_NEST"));
	static const FName TurretId(TEXT("PL_SENTRY_TURRET_T4"));
	static const FName PistolRounds(TEXT("AMO_PISTOL"));
	static const FName RifleRounds(TEXT("AMO_RIFLE"));     // what both mounted guns fire
	static constexpr double MuzzleCm = 118.0;              // above the ground, nest and turret

	// The stairs of the watch post: eight steps up to the deck, at its back.
	static constexpr int32 Steps = 8;
	static constexpr double StepDeep = 33.0, HalfDeck = 150.0;
	static constexpr double StairsLong = Steps * StepDeep;

	// None of them has a model yet: each is put together from meshes the
	// project has. A box is filled exactly, whatever the mesh measures.
	struct FPart
	{
		const TCHAR* Path;
		FVector Foot;        // middle of its underside
		FVector Size;
		float Yaw = 0.0f;
		bool bKeepShape = false;   // scale evenly instead, standing on Foot
		bool bTurns = false;       // with the gun
	};

	static TArray<FPart> PartsOf(Place What)
	{
		static const TCHAR* Floor  = TEXT("/Game/Meshes/walls_structures/SM_BLD_FLOOR_WOOD.SM_BLD_FLOOR_WOOD");
		static const TCHAR* Post   = TEXT("/Game/Meshes/walls_structures/SM_BLD_PILLAR.SM_BLD_PILLAR");
		static const TCHAR* Rail   = TEXT("/Game/Meshes/walls_structures/SM_BLD_WALL_HALF.SM_BLD_WALL_HALF");
		static const TCHAR* Stairs = TEXT("/Game/Meshes/walls_structures/SM_BLD_STAIRS.SM_BLD_STAIRS");
		static const TCHAR* Stone  = TEXT("/Game/Meshes/walls_structures/SM_BLD_WALL_STONE.SM_BLD_WALL_STONE");
		static const TCHAR* Roof   = TEXT("/Game/Meshes/walls_structures/SM_BLD_ROOF_FLAT.SM_BLD_ROOF_FLAT");
		static const TCHAR* Door   = TEXT("/Game/Meshes/walls_structures/SM_BLD_DOOR_REINFORCED.SM_BLD_DOOR_REINFORCED");
		static const TCHAR* Crate  = TEXT("/Game/Construction_VOL1/Meshes/SM_Crate_01a.SM_Crate_01a");
		static const TCHAR* Flag   = TEXT("/Game/Construction_VOL1/Meshes/SM_Roadblock_Flag_03a.SM_Roadblock_Flag_03a");
		static const TCHAR* Boxes  = TEXT("/Game/IndustryPropsPack6/Meshes/SM_Box01.SM_Box01");
		static const TCHAR* Sacks  = TEXT("/Game/Meshes/vanguard_assets/SM_VAN_PRP_Barricade.SM_VAN_PRP_Barricade");
		static const TCHAR* Rifle  = TEXT("/Game/Meshes/weapons_assets/SM_WPN_DMR.SM_WPN_DMR");
		static const TCHAR* Eye    = TEXT("/Game/ModularSciFiStation/Environment/Props/WallAttachments/SM_camera_wall_01.SM_camera_wall_01");
		const double Deck = QRDefence::DeckCm;
		TArray<FPart> Out;
		switch (What)
		{
		case Place::WatchPost:
			Out.Add({ Floor, FVector(0, 0, Deck - 18), FVector(300, 300, 18) });
			for (double X : { -138.0, 138.0 })
				for (double Y : { -138.0, 138.0 })
					Out.Add({ Post, FVector(X, Y, -20), FVector(24, 24, Deck + 120) });
			Out.Add({ Rail, FVector(144, 0, Deck), FVector(12, 300, 105) });
			Out.Add({ Rail, FVector(0, 144, Deck), FVector(12, 300, 105), 90.0f });
			Out.Add({ Rail, FVector(0, -144, Deck), FVector(12, 300, 105), 90.0f });
			Out.Add({ Stairs, FVector(-HalfDeck - StairsLong * 0.5, 0, 0), FVector(StairsLong, 110, Deck) });
			break;
		case Place::SafeRoom:
			Out.Add({ Stone, FVector(172, 0, -10), FVector(24, 320, 240) });
			Out.Add({ Stone, FVector(-172, 0, -10), FVector(24, 320, 240) });
			Out.Add({ Stone, FVector(0, 148, -10), FVector(24, 368, 240), 90.0f });
			Out.Add({ Stone, FVector(0, -148, -10), FVector(24, 368, 240), 90.0f });
			Out.Add({ Roof, FVector(0, 0, 230), FVector(390, 340, 16) });
			Out.Add({ Door, FVector(186, 0, 0), FVector(8, 112, 208) });
			break;
		case Place::RallyPoint:
			Out.Add({ Flag, FVector(0, 0, 0), FVector(160, 160, 340), 0.0f, true });
			Out.Add({ Boxes, FVector(70, 30, 0), FVector(70, 70, 60), 20.0f, true });
			Out.Add({ Boxes, FVector(-30, 75, 0), FVector(60, 60, 50), 70.0f, true });
			break;
		case Place::Locker:
			Out.Add({ Crate, FVector(0, 0, 0), FVector(70, 120, 85), 0.0f, true });
			break;
		case Place::GunNest:
			// Sacks on three sides, the gun on a post behind the front ones.
			Out.Add({ Sacks, FVector(100, 0, -8), FVector(280, 55, 100), 90.0f });
			Out.Add({ Sacks, FVector(5, 118, -8), FVector(170, 50, 100) });
			Out.Add({ Sacks, FVector(5, -118, -8), FVector(170, 50, 100) });
			Out.Add({ Post, FVector(45, 0, -10), FVector(12, 12, 112) });
			Out.Add({ Rifle, FVector(25, 0, MuzzleCm - 18), FVector(190, 60, 60), 0.0f, true, true });
			break;
		case Place::Turret:
			Out.Add({ Floor, FVector(0, 0, -6), FVector(90, 90, 14) });
			Out.Add({ Post, FVector(0, 0, 0), FVector(34, 34, 96) });
			Out.Add({ Crate, FVector(-14, 0, 94), FVector(56, 56, 40), 0.0f, true, true });
			Out.Add({ Rifle, FVector(26, 0, MuzzleCm - 12), FVector(150, 60, 60), 0.0f, true, true });
			Out.Add({ Eye, FVector(6, 0, 134), FVector(26, 26, 26), 0.0f, true, true });
			break;
		default: break;
		}
		return Out;
	}

	struct FSolid
	{
		FVector Foot;
		FVector Size;
	};

	static TArray<FSolid> SolidsOf(Place What)
	{
		const double Deck = QRDefence::DeckCm;
		TArray<FSolid> Out;
		switch (What)
		{
		case Place::WatchPost:
			Out.Add({ FVector(0, 0, Deck - 18), FVector(300, 300, 18) });
			for (double X : { -138.0, 138.0 })
				for (double Y : { -138.0, 138.0 })
					Out.Add({ FVector(X, Y, -20), FVector(24, 24, Deck + 20) });
			Out.Add({ FVector(144, 0, Deck), FVector(12, 300, 105) });
			Out.Add({ FVector(0, 144, Deck), FVector(300, 12, 105) });
			Out.Add({ FVector(0, -144, Deck), FVector(300, 12, 105) });
			for (int32 I = 0; I < Steps; ++I)
			{
				const double Long = StairsLong - I * StepDeep;
				const double Low = Deck * I / Steps;
				Out.Add({ FVector(-HalfDeck - Long * 0.5, 0, Low), FVector(Long, 110, Deck / Steps) });
			}
			break;
		case Place::SafeRoom:
			Out.Add({ FVector(0, 0, -10), FVector(372, 320, 256) });
			break;
		case Place::RallyPoint:
			Out.Add({ FVector(0, 0, 0), FVector(24, 24, 300) });
			Out.Add({ FVector(70, 30, 0), FVector(60, 60, 50) });
			break;
		case Place::Locker:
			Out.Add({ FVector(0, 0, 0), FVector(70, 120, 80) });
			break;
		case Place::GunNest:
			Out.Add({ FVector(100, 0, -8), FVector(55, 280, 100) });
			Out.Add({ FVector(5, 118, -8), FVector(170, 50, 100) });
			Out.Add({ FVector(5, -118, -8), FVector(170, 50, 100) });
			break;
		case Place::Turret:
			Out.Add({ FVector(0, 0, -6), FVector(60, 60, 140) });
			break;
		default: break;
		}
		return Out;
	}

	static UStaticMeshComponent* Add(AActor& Host, USceneComponent& Base, const FPart& Part)
	{
		UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, Part.Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Shape) Shape = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!Shape) return nullptr;
		const FBox Bounds = Shape->GetBoundingBox();
		const FVector Raw = Bounds.GetSize().ComponentMax(FVector(0.01));
		FVector Scale = Part.Size / Raw;
		if (Part.bKeepShape) Scale = FVector(FMath::Min3(Scale.X, Scale.Y, Scale.Z));
		const FVector Middle = Bounds.GetCenter();
		const FQuat Turn = FRotator(0.0f, Part.Yaw, 0.0f).Quaternion();
		UStaticMeshComponent* Out = NewObject<UStaticMeshComponent>(&Host);
		Out->SetupAttachment(&Base);
		Out->SetMobility(EComponentMobility::Movable);
		Out->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Out->SetCanEverAffectNavigation(false);
		Out->SetStaticMesh(Shape);
		Out->SetRelativeTransform(FTransform(Turn,
			Part.Foot - Turn.RotateVector(FVector(Middle.X, Middle.Y, Bounds.Min.Z) * Scale), Scale));
		Out->RegisterComponent();
		return Out;
	}

	struct FCost
	{
		const TCHAR* Id;
		int32 Count;
	};

	static FQRBuildPieceRow Row(const TCHAR* Id, const TCHAR* Node, std::initializer_list<FCost> Costs)
	{
		FQRBuildPieceRow Out;
		const Place What = AQRDefencePiece::PlaceOf(FName(Id));
		Out.DisplayName = FText::FromString(What == Place::WatchPost ? TEXT("Watch post") : What == Place::SafeRoom ? TEXT("Safe room") :
			What == Place::RallyPoint ? TEXT("Rally point") : What == Place::GunNest ? TEXT("Gun nest") :
			What == Place::Turret ? TEXT("Sentry turret") : TEXT("Ammunition locker"));
		Out.Category = EQRBuildCategory::Structural;
		const TArray<FPart> Made = PartsOf(What);
		if (Made.Num() > 0) Out.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(Made[0].Path));
		Out.ActorClass = AQRDefencePiece::StaticClass();
		Out.RequiredTechNodeId = FName(Node);
		for (const FCost& Cost : Costs) Out.MaterialCost.Add({ FName(Cost.Id), Cost.Count, false });
		return Out;
	}

	static FString Counted(int32 Many, const TCHAR* What)
	{
		return FString::Printf(TEXT("%d %s"), Many, What);
	}
}


AQRDefencePiece::AQRDefencePiece()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;   // only while somebody climbs or a gun turns
	bReplicates = true;
	SetReplicatingMovement(false);

	Anchor = CreateDefaultSubobject<USceneComponent>(TEXT("Anchor"));
	SetRootComponent(Anchor);
	Swivel = CreateDefaultSubobject<USceneComponent>(TEXT("Swivel"));
	Swivel->SetupAttachment(Anchor);

	Stock = CreateDefaultSubobject<UQRInventoryComponent>(TEXT("Stock"));
	Stock->MaxVolumeLiters = Stock->BaseVolumeLiters = 400.0f;
	Stock->InventoryGridW = 12;
	Stock->InventoryGridH = 8;
}


void AQRDefencePiece::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRDefencePiece, PieceId);
	DOREPLIFETIME(AQRDefencePiece, HeldFood);
	DOREPLIFETIME(AQRDefencePiece, HeldDrink);
	DOREPLIFETIME(AQRDefencePiece, HeldMedicine);
	DOREPLIFETIME(AQRDefencePiece, HeldRounds);
	DOREPLIFETIME(AQRDefencePiece, PeopleInside);
	DOREPLIFETIME(AQRDefencePiece, WatcherName);
	DOREPLIFETIME(AQRDefencePiece, bSwitchedOn);
	DOREPLIFETIME(AQRDefencePiece, GunWord);
	DOREPLIFETIME(AQRDefencePiece, ConditionPercent);
	DOREPLIFETIME(AQRDefencePiece, AimYaw);
}


const TMap<FName, FQRBuildPieceRow>& AQRDefencePiece::Plans()
{
	// Mirrored by DEFENCE_PIECES in Tools/EditorScripts/qr_seed_data_tables.py
	// (Tools/Tests/test_progression.py compares the two). Costs are ours.
	static const TMap<FName, FQRBuildPieceRow> Made = []()
	{
		using namespace QRDefencePieceLocal;
		TMap<FName, FQRBuildPieceRow> Out;
		Out.Add(WatchId, Row(TEXT("BLD_WATCH_POST"), TEXT("RS_WOODWORK_T0"),
			{{TEXT("MAT_GLASSBARK_LOG"), 8}, {TEXT("MAT_GLASSBARK_PLANK"), 6}, {TEXT("MAT_BINDING_ROPE"), 2}}));
		Out.Add(SafeId, Row(TEXT("BLD_SAFE_ROOM"), TEXT("RS_METALWORK_T0"),
			{{TEXT("MAT_STONE_BLOCK"), 12}, {TEXT("MAT_GLASSBARK_LOG"), 6}, {TEXT("MAT_SCRAP_METAL"), 6}}));
		Out.Add(RallyId, Row(TEXT("BLD_RALLY_POINT"), TEXT("RS_CAMP_T0"),
			{{TEXT("MAT_BRANCH"), 4}, {TEXT("MAT_FIBER_BUNDLE"), 6}, {TEXT("MAT_GLASSBARK_LOG"), 2}}));
		Out.Add(LockerId, Row(TEXT("PLACE_AMMUNITION_LOCKER"), TEXT("RS_ARMORY_T0"),
			{{TEXT("MAT_SCRAP_METAL"), 6}, {TEXT("MAT_GLASSBARK_PLANK"), 2}, {TEXT("CMP_FASTENER_SET"), 1}}));
		Out.Add(NestId, Row(TEXT("BLD_GUN_NEST"), TEXT("RS_FIREARMS_T2"),
			{{TEXT("MAT_FIBER_BUNDLE"), 12}, {TEXT("MAT_GLASSBARK_LOG"), 4}, {TEXT("MAT_STONE_BLOCK"), 6},
			{TEXT("CMP_RECEIVER_FRAME"), 1}, {TEXT("CMP_BARREL_ASSEMBLY"), 1}, {TEXT("CMP_BOLT_GROUP"), 1}}));
		// Seven different parts, as in the encyclopedia's worked example of a
		// tier 4 turret (26.3).
		Out.Add(TurretId, Row(TEXT("PL_SENTRY_TURRET_T4"), TEXT("TN_SENTRY_T4"),
			{{TEXT("CMP_PLATE_PANEL"), 6}, {TEXT("CMP_RECEIVER_FRAME"), 1}, {TEXT("CMP_BARREL_ASSEMBLY"), 1},
			{TEXT("CMP_GEAR_SET"), 2}, {TEXT("CMP_BEARING_SET"), 2}, {TEXT("CMP_CIRCUIT_BOARD"), 2}, {TEXT("CMP_OPTIC_LENS"), 1}}));
		return Out;
	}();
	return Made;
}


QRDefence::Place AQRDefencePiece::PlaceOf(FName Id)
{
	using namespace QRDefencePieceLocal;
	return Id == WatchId ? Place::WatchPost : Id == SafeId ? Place::SafeRoom :
		Id == RallyId ? Place::RallyPoint : Id == LockerId ? Place::Locker :
		Id == NestId ? Place::GunNest : Id == TurretId ? Place::Turret : Place::None;
}


FString AQRDefencePiece::Hint(FName Id)
{
	using QRDefence::Place;
	switch (PlaceOf(Id))
	{
	case Place::WatchPost:  return TEXT("A guard takes it by themselves: sees further, warns sooner, shoots better");
	case Place::SafeRoom:   return FString::Printf(TEXT("Room for %d who hide from a raid   /   Keeps medicine, food and water"), QRDefence::RoomFor);
	case Place::RallyPoint: return TEXT("Where people run to in a raid   /   Put it away from the side raiders come from");
	case Place::Locker:     return TEXT("Fighters draw their rounds here   /   Put it near the walls and the watch post");
	case Place::GunNest:    return FString::Printf(TEXT("Fires while a guard is in it, %.0f m out   /   Rifle rounds, best with a locker within %.0f m"),
		QRDefence::GunOf(Place::GunNest).ReachCm / 100.0f, QRDefence::FeedCm / 100.0f);
	case Place::Turret:     return FString::Printf(TEXT("Shoots raiders by itself, %.0f m out   /   Needs %.1f kW within %.0f m, rifle rounds and care"),
		QRDefence::GunOf(Place::Turret).ReachCm / 100.0f, QRDefence::GunOf(Place::Turret).DrawKW, QRPower::PlugMeters);
	default: return FString();
	}
}


void AQRDefencePiece::Preview(AActor& Ghost, FName Id)
{
	if (USceneComponent* Root = Ghost.GetRootComponent())
		for (const QRDefencePieceLocal::FPart& Part : QRDefencePieceLocal::PartsOf(PlaceOf(Id)))
			if (UStaticMeshComponent* Made = QRDefencePieceLocal::Add(Ghost, *Root, Part)) Made->SetCastShadow(false);
}


void AQRDefencePiece::Footprint(FName Id, FVector& OutCentre, FVector& OutHalf)
{
	using QRDefence::Place;
	OutCentre = FVector(0, 0, 60);
	OutHalf = FVector(80, 80, 50);
	switch (PlaceOf(Id))
	{
	case Place::WatchPost:
		OutCentre = FVector(-QRDefencePieceLocal::StairsLong * 0.5, 0, 180);
		OutHalf = FVector(QRDefencePieceLocal::HalfDeck + QRDefencePieceLocal::StairsLong * 0.5, 150, 160);
		break;
	case Place::SafeRoom:
		// With a step's room in front of the door.
		OutCentre = FVector(35, 0, 130);
		OutHalf = FVector(225, 160, 110);
		break;
	case Place::Locker:
		OutHalf = FVector(42, 66, 40);
		break;
	case Place::GunNest:
		// With the way in at the back.
		OutCentre = FVector(-40, 0, 70);
		OutHalf = FVector(170, 145, 55);
		break;
	case Place::Turret:
		OutHalf = FVector(46, 46, 50);
		break;
	default: break;
	}
}


void AQRDefencePiece::Configure(FName InPieceId)
{
	PieceId = InPieceId;
	ApplyLimits();
}


void AQRDefencePiece::ApplyLimits()
{
	const QRDefence::Place What = GetPlace();
	Stock->MaxSlots = Stock->BaseSlots = FMath::Max(1, QRDefence::HoldsStacks(What));
	Stock->MaxCarryWeightKg = Stock->BaseCarryWeightKg = FMath::Max(1.0f, QRDefence::HoldsKg(What));
}


void AQRDefencePiece::BeginPlay()
{
	Super::BeginPlay();
	ApplyLook();
	if (HasAuthority())
	{
		ApplyLimits();
		if (UQRDefenceDirector* Director = UQRDefenceDirector::Get(this)) Director->Enter(this);
	}
}


void AQRDefencePiece::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority())
	{
		// Nobody stays locked in, or standing on air.
		const TArray<TWeakObjectPtr<AQRNPCActor>> Were = Inside;
		for (const TWeakObjectPtr<AQRNPCActor>& Who : Were) ComeOut(Who.Get());
		StepDown();
	}
	Super::EndPlay(EndPlayReason);
}


void AQRDefencePiece::OnRep_PieceId()
{
	ApplyLook();
}


void AQRDefencePiece::ApplyLook()
{
	if (bLooked || PieceId.IsNone()) return;
	bLooked = true;
	const QRDefence::Place What = GetPlace();
	for (const QRDefencePieceLocal::FPart& Part : QRDefencePieceLocal::PartsOf(What))
		if (UStaticMeshComponent* Made = QRDefencePieceLocal::Add(*this, Part.bTurns ? *Swivel : *Anchor, Part)) Parts.Add(Made);
	for (const QRDefencePieceLocal::FSolid& Solid : QRDefencePieceLocal::SolidsOf(What))
	{
		UBoxComponent* Box = NewObject<UBoxComponent>(this);
		Box->SetupAttachment(Anchor);
		Box->SetCollisionProfileName(TEXT("BlockAll"));
		Box->SetCollisionObjectType(ECC_WorldStatic);
		Box->SetGenerateOverlapEvents(false);
		Box->SetBoxExtent(Solid.Size * 0.5);
		Box->SetRelativeLocation(Solid.Foot + FVector(0, 0, Solid.Size.Z * 0.5));
		Box->RegisterComponent();
		Solids.Add(Box);
	}
}


FText AQRDefencePiece::PrettyName() const
{
	const FQRBuildPieceRow* Plan = Plans().Find(PieceId);
	return Plan ? Plan->DisplayName : FText::GetEmpty();
}


// ─── Stock ────────────────────────────────────────────

QRDefence::Good AQRDefencePiece::GoodOf(const UQRItemDefinition* Def)
{
	using QRDefence::Good;
	if (!Def) return Good::None;
	if (Def->LiquidCapacityML > 0) return Good::Drink;
	// A world holds each part of the ship once. They bring raiders sooner, but
	// nobody carries one off for good.
	if (QREscape::Find(TCHAR_TO_UTF8(*Def->ItemId.ToString())) >= 0) return Good::None;
	switch (Def->Category)
	{
	case EQRItemCategory::Food:
		return Def->ItemId == TEXT("FOD_HERDLING_MILK") || Def->ItemId == TEXT("FOD_MELTPOD_GEL") ? Good::Drink : Good::Food;
	case EQRItemCategory::Medicine:      return Good::Medicine;
	case EQRItemCategory::Ammo:          return Good::Rounds;
	case EQRItemCategory::ReferenceComp: return Good::Remnant;
	default: break;
	}
	const FString Id = Def->ItemId.ToString();
	if (Id.StartsWith(TEXT("KIT_MILITIA"))) return Good::Kit;
	return Id.StartsWith(TEXT("REF_")) || Id.Contains(TEXT("REMNANT")) ? Good::Remnant : Good::None;
}


int32 AQRDefencePiece::CountOf(QRDefence::Good What) const
{
	int32 Total = 0;
	for (const UQRItemInstance* Item : Stock->Items)
	{
		if (!Item || !Item->IsValid() || GoodOf(Item->Definition) != What || Item->IsSpoiled()) continue;
		// A canteen is worth what is in it.
		Total += Item->Definition->LiquidCapacityML > 0 ? Item->LiquidML / 250 : Item->Quantity;
	}
	return Total;
}


bool AQRDefencePiece::Supplied() const
{
	using QRDefence::Good;
	return CountOf(Good::Food) + CountOf(Good::Drink) + CountOf(Good::Medicine) > 0;
}


int32 AQRDefencePiece::RoundsOf(FName Rounds) const
{
	return Stock->CountItem(Rounds);
}


void AQRDefencePiece::NoteStock()
{
	using QRDefence::Good;
	auto Small = [this](Good What) { return static_cast<uint16>(FMath::Clamp(CountOf(What), 0, 65535)); };
	HeldFood = Small(Good::Food);
	HeldDrink = Small(Good::Drink);
	HeldMedicine = Small(Good::Medicine);
	HeldRounds = Small(Good::Rounds);
}


UQRItemInstance* AQRDefencePiece::FirstStack(QRDefence::Good What) const
{
	for (UQRItemInstance* Item : Stock->Items)
		if (Item && Item->IsValid() && GoodOf(Item->Definition) == What) return Item;
	return nullptr;
}


bool AQRDefencePiece::TopUp()
{
	using QRDefence::Good;
	if (!HasAuthority()) return false;
	const QRDefence::Place What = GetPlace();
	if (IsGun()) return FillBelt(QRDefence::StoreReachCm, QRDefence::Armful(Good::Rounds)) || SeesToItself();
	const UQRDefenceDirector* Plan = What == QRDefence::Place::Locker ? UQRDefenceDirector::Get(this) : nullptr;
	const bool bFeedsGun = Plan && Plan->GunWithin(GetActorLocation(), QRDefence::FeedCm);
	// What has gone off is thrown out, or it would take the room of fresh food.
	const TArray<TObjectPtr<UQRItemInstance>> Were = Stock->Items;
	for (UQRItemInstance* Item : Were)
		if (Item && Item->IsValid() && Item->IsSpoiled()) Stock->ConsumeInstance(Item, Item->Quantity);
	for (const Good Need : { Good::Medicine, Good::Rounds, Good::Food, Good::Drink })
	{
		const int32 Short = QRDefence::Wants(What, Need) - CountOf(Need);
		if (Short <= 0) continue;
		// The militia's pistols first; what is left over is for other guns.
		const int32 Pistol = RoundsOf(QRDefencePieceLocal::PistolRounds);
		const bool bPistolOnly = Need == Good::Rounds
			&& (What != QRDefence::Place::Locker || Pistol < QRDefence::Wants(What, Need) * 3 / 5);
		UQRItemInstance* Best = nullptr;
		UQRInventoryComponent* From = nullptr;
		double Near = FMath::Square(double(QRDefence::StoreReachCm));
		for (const bool bOther : { false, true })
		{
			if (bOther && (Best || Need != Good::Rounds || What != QRDefence::Place::Locker)) break;
			for (const AQRDepotActor* Depot : UQRColonyActorIndex::Depots(this))
			{
				if (!Depot || !Depot->Storage) continue;
				const double Away = FVector::DistSquared(Depot->GetActorLocation(), GetActorLocation());
				if (Away > Near) continue;
				for (UQRItemInstance* Item : Depot->Storage->Items)
				{
					if (!Item || !Item->IsValid() || GoodOf(Item->Definition) != Need || Item->SpoilProgress > 0.7f) continue;
					const FString Id = Item->Definition->ItemId.ToString();
					if (Need == Good::Drink && Item->Definition->LiquidCapacityML > 0 && (Item->LiquidML < 250 || !Item->bLiquidSafe)) continue;
					if (Need == Good::Rounds && (Id.Contains(TEXT("ARROW")) || Id.Contains(TEXT("BOLT")))) continue;
					// Match rounds are dear: they wait in the depot for whoever wants them.
					if (Need == Good::Rounds && Item->GetLoad() == FName(TEXT("LOAD_MATCH"))) continue;
					if (bPistolOnly && !bOther && Item->Definition->ItemId != QRDefencePieceLocal::PistolRounds) continue;
					// Beside a nest or turret the rest of the room is for its rounds.
					if (bFeedsGun && (bOther || !bPistolOnly) && Need == Good::Rounds && Item->Definition->ItemId != QRDefencePieceLocal::RifleRounds) continue;
					Best = Item;
					From = Depot->Storage;
					Near = Away;
					break;
				}
			}
		}
		if (!Best || !From) continue;
		if (From->TransferStackTo(Stock, Best, FMath::Min(Short, QRDefence::Armful(Need))) <= 0) continue;
		NoteStock();
		return true;
	}
	return false;
}


int32 AQRDefencePiece::TakeRounds(FName Rounds, int32 Count, FName* OutLoad)
{
	if (!HasAuthority()) return 0;
	const int32 Got = OutLoad ? Stock->TakeRounds(Rounds, Count, *OutLoad) : Stock->TakeLoad(Rounds, NAME_None, Count);
	if (Got > 0) NoteStock();
	return Got;
}


bool AQRDefencePiece::Use(QRDefence::Good What)
{
	if (!HasAuthority()) return false;
	for (UQRItemInstance* Item : Stock->Items)
	{
		if (!Item || !Item->IsValid() || GoodOf(Item->Definition) != What || Item->IsSpoiled()) continue;
		if (Item->Definition->LiquidCapacityML > 0)
		{
			if (Item->LiquidML < 250) continue;
			Item->LiquidML -= 250;
		}
		else if (!Stock->ConsumeInstance(Item, 1)) continue;
		NoteStock();
		return true;
	}
	return false;
}


void AQRDefencePiece::Spill()
{
	if (!HasAuthority()) return;
	Scatter(Stock, GetActorLocation() + FVector(0, 0, 45));
	NoteStock();
}


void AQRDefencePiece::Scatter(UQRInventoryComponent* From, const FVector& Around, TMap<FName, int32>* OutWhat)
{
	UWorld* World = From ? From->GetWorld() : nullptr;
	if (!World || !From->GetOwner() || !From->GetOwner()->HasAuthority()) return;
	int32 Number = 0;
	const TArray<TObjectPtr<UQRItemInstance>> Were = From->Items;
	for (UQRItemInstance* Item : Were)
	{
		if (!Item || !Item->IsValid()) continue;
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const float Turn = static_cast<float>(Number++) * 1.1f;
		const FVector At = Around + FVector(FMath::Cos(Turn), FMath::Sin(Turn), 0.0) * 70.0;
		AQRWorldItem* Drop = World->SpawnActor<AQRWorldItem>(AQRWorldItem::StaticClass(), At, FRotator::ZeroRotator, Params);
		if (!Drop) continue;
		Drop->InitializeFrom(Item->Definition, Item->Quantity);
		Drop->CaptureInstanceState(Item);
		if (OutWhat) OutWhat->FindOrAdd(Item->Definition->ItemId) += Item->Quantity;
		From->ConsumeInstance(Item, Item->Quantity);
	}
}


// ─── Safe room ────────────────────────────────────────

FVector AQRDefencePiece::DoorAt() const
{
	return GetActorTransform().TransformPosition(FVector(255, 0, 95));
}


bool AQRDefencePiece::Holds(const AActor* Who) const
{
	return Who && Inside.ContainsByPredicate([Who](const TWeakObjectPtr<AQRNPCActor>& One) { return One.Get() == Who; });
}


bool AQRDefencePiece::GoIn(AQRNPCActor* Who)
{
	if (!HasAuthority() || !Who || GetPlace() != QRDefence::Place::SafeRoom || IsActorBeingDestroyed()) return false;
	if (Holds(Who)) return true;
	Inside.RemoveAll([](const TWeakObjectPtr<AQRNPCActor>& One) { return !One.IsValid(); });
	if (!HasRoom()) return false;
	Inside.Add(Who);
	PeopleInside = static_cast<uint8>(Inside.Num());
	// They stay at the door as far as the world is concerned, out of sight and
	// out of reach: raiders and animals pass over anybody who is hidden.
	Who->SetActorLocation(DoorAt());
	Who->SetActorHiddenInGame(true);
	Who->SetActorEnableCollision(false);
	return true;
}


void AQRDefencePiece::ComeOut(AQRNPCActor* Who)
{
	if (!HasAuthority()) return;
	const int32 Was = Inside.Num();
	Inside.RemoveAll([Who](const TWeakObjectPtr<AQRNPCActor>& One) { return !One.IsValid() || One.Get() == Who; });
	PeopleInside = static_cast<uint8>(Inside.Num());
	if (!Who || Inside.Num() == Was) return;
	Who->SetActorHiddenInGame(false);
	Who->SetActorEnableCollision(true);
	// Side by side in front of the door, not all on one spot.
	const double Beside = (Inside.Num() % 3 - 1) * 90.0;
	Who->SetActorLocation(DoorAt() + GetActorRightVector() * Beside);
	FQRNPCMovement::SnapToGround(Who);
}


// ─── Watch post ───────────────────────────────────────

FVector AQRDefencePiece::FootAt() const
{
	if (GetPlace() == QRDefence::Place::GunNest) return GetActorTransform().TransformPosition(FVector(-190, 0, 95));
	return GetActorTransform().TransformPosition(
		FVector(-QRDefencePieceLocal::HalfDeck - QRDefencePieceLocal::StairsLong - 60.0, 0, 95));
}


FVector AQRDefencePiece::DeckAt() const
{
	if (GetPlace() == QRDefence::Place::GunNest) return GetActorTransform().TransformPosition(FVector(-35, 0, 93));
	// Capsule centre of somebody standing at the front rail.
	return GetActorTransform().TransformPosition(FVector(70, 0, QRDefence::DeckCm + 93.0));
}


bool AQRDefencePiece::StepUp(AQRNPCActor* Who, bool bUpThere)
{
	if (!HasAuthority() || !Who || !IsPost() || IsActorBeingDestroyed()) return false;
	if (Watcher.Get() == Who) return true;
	if (Watcher.IsValid()) return false;
	Watcher = Who;
	WatcherName = Who->DisplayName;
	Climb = bUpThere ? 0.9f : 0.0f;
	SetActorTickEnabled(true);
	return true;
}


void AQRDefencePiece::StepDown()
{
	if (!HasAuthority()) return;
	AQRNPCActor* Who = Watcher.Get();
	Watcher = nullptr;
	WatcherName = FText::GetEmpty();
	SetActorTickEnabled(false);
	if (!Who || (Who->Survival && Who->Survival->bIsDead)) return;
	Who->SetActorLocation(FootAt());
	FQRNPCMovement::SnapToGround(Who, this);
}


void AQRDefencePiece::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const bool bTurning = IsGun() && TurnGun(DeltaSeconds);
	AQRNPCActor* Who = Watcher.Get();
	if (!HasAuthority() || !Who || Climb >= 1.0f || (Who->Survival && Who->Survival->bIsDead))
	{
		SetActorTickEnabled(bTurning);
		return;
	}
	if (GetPlace() == QRDefence::Place::GunNest)
	{
		// Two steps in from the back.
		Climb = FMath::Min(1.0f, Climb + DeltaSeconds);
		Who->SetActorLocationAndRotation(FMath::Lerp(FootAt(), DeckAt(), Climb), FRotator(0.0f, GetActorRotation().Yaw, 0.0f));
		return;
	}
	Climb = FMath::Min(1.0f, Climb + DeltaSeconds / 3.0f);
	// Up the stairs in the first two thirds, then across the deck.
	const FTransform Here = GetActorTransform();
	const FVector Top = Here.TransformPosition(FVector(-QRDefencePieceLocal::HalfDeck + 30.0, 0, QRDefence::DeckCm + 93.0));
	const float Up = FMath::Min(1.0f, Climb / 0.66f);
	const FVector At = Climb < 0.66f ? FMath::Lerp(FootAt(), Top, Up) : FMath::Lerp(Top, DeckAt(), (Climb - 0.66f) / 0.34f);
	Who->SetActorLocationAndRotation(At, FRotator(0.0f, GetActorRotation().Yaw, 0.0f));
	if (Climb >= 1.0f) SetActorTickEnabled(bTurning);
}


bool AQRDefencePiece::Manned() const
{
	const AQRNPCActor* Who = Watcher.Get();
	return Who && Climb >= 1.0f && !(Who->Survival && Who->Survival->bIsDead);
}


bool AQRDefencePiece::WatchPassed(float Seconds)
{
	WatchSeconds += Seconds;
	if (WatchSeconds < QRDefence::WatchCreditSeconds) return false;
	WatchSeconds = 0.0f;
	return true;
}


AQRDefencePiece* AQRDefencePiece::PostUnder(const AActor* Who)
{
	const UQRDefenceDirector* Director = Who ? UQRDefenceDirector::Get(Who) : nullptr;
	return Director ? Director->PostHeldBy(Who) : nullptr;
}


// ─── Gun nest and turret ──────────────────────────────

bool AQRDefencePiece::TurnGun(float DeltaSeconds)
{
	const float Left = FMath::FindDeltaAngleDegrees(static_cast<float>(Swivel->GetRelativeRotation().Yaw), AimYaw);
	const float Step = FMath::Clamp(Left, -240.0f * DeltaSeconds, 240.0f * DeltaSeconds);
	Swivel->AddRelativeRotation(FRotator(0.0f, Step, 0.0f));
	return FMath::Abs(Left - Step) > 0.5f;
}


void AQRDefencePiece::OnRep_Aim()
{
	SetActorTickEnabled(true);
}


void AQRDefencePiece::RestoreGun(float InCondition, bool bOn)
{
	if (!HasAuthority() || !IsGun()) return;
	Condition = FMath::Clamp(InCondition, 0.0f, 1.0f);
	bSwitchedOn = bOn;
	WornAt = -1.0;
	NoteGun(HasPower());
}


float AQRDefencePiece::GetLoadKW() const
{
	return GetPlace() == QRDefence::Place::Turret && bSwitchedOn && Condition > 0.0f ? QRDefence::GunOf(QRDefence::Place::Turret).DrawKW : 0.0f;
}


bool AQRDefencePiece::HasPower() const
{
	const UQRPowerGridSubsystem* Grid = GetPlace() == QRDefence::Place::Turret ? UQRPowerGridSubsystem::Get(this) : nullptr;
	return Grid && UQRPowerGridSubsystem::Feeds(Grid->PlugFor(GetActorLocation())) && !UQRFieldEffects::IsDark(this, GetActorLocation());
}


void AQRDefencePiece::NoteGun(bool bPower)
{
	// Creative counts no rounds, as with everybody else's gun.
	const int32 Rounds = AQRGameState::IsCreativeMode(this) ? 1 : RoundsOf(QRDefencePieceLocal::RifleRounds);
	GunWord = static_cast<uint8>(QRDefence::StateOf(GetPlace(), bSwitchedOn, Condition, bPower, Rounds, Manned()));
	// Rounded up: 0 % is a wreck and nothing else.
	ConditionPercent = static_cast<uint8>(FMath::Clamp(FMath::CeilToInt32(Condition * 100.0f), 0, 100));
}


bool AQRDefencePiece::FillBelt(float WithinCm, int32 Most)
{
	using QRDefencePieceLocal::RifleRounds;
	const UQRDefenceDirector* Plan = UQRDefenceDirector::Get(this);
	const UQRItemDefinition* Def = UQRItemDefinition::FindById(RifleRounds);
	const int32 Short = FMath::Min(QRDefence::Wants(GetPlace(), QRDefence::Good::Rounds) - RoundsOf(RifleRounds), Most);
	AActor* Source = Plan && Def && Short > 0 ? Plan->RoundsNear(RifleRounds, GetActorLocation(), WithinCm) : nullptr;
	if (!Source) return false;
	FName Load;
	const int32 Got = Plan->DrawRounds(Source, RifleRounds, Short, &Load);
	const int32 Left = Got > 0 ? Stock->AddLoad(Def, Got, Load) : 0;
	if (Left > 0) Plan->PutBackRounds(RifleRounds, Left, GetActorLocation(), Load);
	NoteStock();
	return Got > Left;
}


bool AQRDefencePiece::Care(UQRInventoryComponent* From)
{
	if (!HasAuthority() || !IsGun() || !From || !QRDefence::NeedsCare(Condition)
		|| !From->TryRemoveItem(FName(QRDefence::CareItem(Condition)), 1)) return false;
	Condition = QRDefence::Cared(Condition);
	NoteGun(HasPower());
	return true;
}


bool AQRDefencePiece::SeesToItself()
{
	if (Condition > QRDefence::CrewCaresAt) return false;
	const FName Part(QRDefence::CareItem(Condition));
	for (const AQRDepotActor* Depot : UQRColonyActorIndex::Depots(this))
	{
		if (Depot && Depot->Storage && Depot->Storage->CountItem(Part) > 0
			&& FVector::DistSquared(Depot->GetActorLocation(), GetActorLocation()) <= FMath::Square(double(QRDefence::StoreReachCm)))
			return Care(Depot->Storage);
	}
	return false;
}


bool AQRDefencePiece::TakeBlow(float Damage, const AActor* By)
{
	if (!HasAuthority() || !CanBeHit() || Damage <= 0.0f) return false;
	Condition = QRDefence::Battered(Condition, QRDefence::TurretHp, Damage);
	NoteGun(HasPower());
	UQRColonyBoardComponent::Noise(this, GetActorLocation(), Condition > 0.0f ? QRDefence::Sound::Blow : QRDefence::Sound::Breach);
	if (Condition > 0.0f) return false;
	if (UQRDefenceDirector* Plan = UQRDefenceDirector::Get(this)) Plan->NoteWrecked(*this, By);
	return true;
}


int32 AQRDefencePiece::WorkGun(UQRDefenceDirector& Plan, double GameHours, bool& bOutWanted)
{
	using namespace QRDefencePieceLocal;
	bOutWanted = false;
	const Place What = GetPlace();
	UWorld* World = GetWorld();
	if (!HasAuthority() || !World || !QRDefence::IsGun(What)) return 0;
	const QRDefence::Gun Kind = QRDefence::GunOf(What);
	if (WornAt >= 0.0 && GameHours > WornAt) Condition = QRDefence::AfterUse(Kind, Condition, 0.0f, static_cast<float>((GameHours - WornAt) / 24.0));
	WornAt = GameHours;
	const bool bFree = AQRGameState::IsCreativeMode(this);
	// A locker beside it feeds it in the middle of a fight as well.
	if (!bFree && RoundsOf(RifleRounds) < Kind.Burst && (What == Place::Turret || Manned())) FillBelt(QRDefence::FeedCm, QRDefence::FeedRounds);
	NoteGun(HasPower());
	JamLeft = FMath::Max(0.0f, JamLeft - 1.0f);
	const QRDefence::GunState Now = GunNow();
	if (Now != QRDefence::GunState::Ready && !QRDefence::Neglected(Now)) return 0;

	const FVector Muzzle = GetActorLocation() + FVector(0, 0, MuzzleCm);
	AActor* Target = Plan.RaiderFor(*this, Muzzle);
	if (!Target) return 0;
	bOutWanted = true;
	if (Now != QRDefence::GunState::Ready) return 0;
	AimYaw = FMath::FindDeltaAngleDegrees(static_cast<float>(GetActorRotation().Yaw), static_cast<float>((Target->GetActorLocation() - Muzzle).Rotation().Yaw));
	SetActorTickEnabled(true);
	if (JamLeft > 0.0f) return 0;

	FName Load;
	const int32 Shots = bFree ? Kind.Burst : TakeRounds(RifleRounds, Kind.Burst, &Load);
	if (Shots <= 0) return 0;
	FiredAt = World->GetTimeSeconds();
	if (FMath::FRand() < UQRItemInstance::CrewJam(Load) * static_cast<float>(Shots)) JamLeft = UQRItemInstance::CrewJamSeconds();
	const AQRGameMode* Mode = World->GetAuthGameMode<AQRGameMode>();
	// The turret's eye is no better than a guard's: night, fog and dust.
	const bool bBlind = QRSky::Sight(this) < QRWeather::Blind;
	const float Hit = QRDefence::GunHit(Kind, Condition, bBlind || (Mode && Mode->IsCurrentlyNight()),
		!bBlind && Plan.IsLit(Target->GetActorLocation())) * UQRItemInstance::CrewHit(Load);
	float Damage = 0.0f;
	for (int32 I = 0; I < Shots; ++I) if (FMath::FRand() < Hit) Damage += Kind.Damage;
	Condition = QRDefence::AfterUse(Kind, Condition, static_cast<float>(Shots) * (Load == FName(TEXT("LOAD_ROUGH")) ? QRDefence::RoughWear : 1.0f), 0.0f);

	AQRNPCActor* Gunner = Watcher.Get();
	AActor* Shooter = Gunner ? static_cast<AActor*>(Gunner) : this;
	UQRColonyBoardComponent::Noise(this, Muzzle, QRDefence::Sound::Shot);
	AQRWildlifeAIController::ReportDisturbance(World, Shooter, Muzzle, QRDefence::GunNoiseCm, false);
	// Whoever is hit turns on the gunner, or on the turret.
	if (Damage > 0.0f) UGameplayStatics::ApplyDamage(Target, Damage, Gunner ? Gunner->GetInstigatorController() : nullptr, Shooter, nullptr);
	return Shots;
}


bool AQRDefencePiece::Firing() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() - FiredAt < 1.6;
}


// ─── The key ──────────────────────────────────────────

UQRItemInstance* AQRDefencePiece::Offered(const AQRCharacter* By) const
{
	UQRItemInstance* Held = By && By->Inventory ? By->Inventory->HandSlot.Get() : nullptr;
	if (!Held || !Held->IsValid() || !QRDefence::Takes(GetPlace(), GoodOf(Held->Definition))) return nullptr;
	return IsGun() && Held->Definition->ItemId != QRDefencePieceLocal::RifleRounds ? nullptr : Held;
}


bool AQRDefencePiece::HasCarePart(const AQRCharacter* By, float InCondition)
{
	return By && By->Inventory && By->Inventory->CountItem(FName(QRDefence::CareItem(InCondition))) > 0;
}


FName AQRDefencePiece::RoundsForHand(const AQRCharacter* By)
{
	const UQRItemInstance* Held = By && By->Inventory ? By->Inventory->HandSlot.Get() : nullptr;
	if (!Held || !Held->IsValid() || !Held->Definition || Held->Definition->Category != EQRItemCategory::Weapon || !By->Weapon) return NAME_None;
	return By->Weapon->UsesAmmo() ? By->Weapon->AmmoItemId : NAME_None;
}


bool AQRDefencePiece::CanInteract_Implementation(AQRCharacter* By) const
{
	return By && GetPlace() != QRDefence::Place::None && GetPlace() != QRDefence::Place::WatchPost;
}


FText AQRDefencePiece::GetInteractPrompt_Implementation(AQRCharacter* By) const
{
	using QRDefence::Place;
	using namespace QRDefencePieceLocal;
	const Place What = GetPlace();
	FString Line = PrettyName().ToString();
	if (What == Place::WatchPost)
	{
		Line += WatcherName.IsEmpty()
			? FString(TEXT(": nobody is up there. Any guard takes it by themselves"))
			: FString::Printf(TEXT(": %s stands watch"), *WatcherName.ToString());
		return FText::FromString(Line);
	}
	if (IsGun())
	{
		// Everything a guest needs is replicated in steps.
		const float Shown = static_cast<float>(ConditionPercent) / 100.0f;
		Line += FString::Printf(TEXT(": %s   /   %s   /   condition %d %%"), ANSI_TO_TCHAR(QRDefence::GunWord(GunNow())),
			*Counted(HeldRounds, TEXT("rifle rounds")), ConditionPercent);
		if (!WatcherName.IsEmpty()) Line += FString::Printf(TEXT("   /   %s is at the gun"), *WatcherName.ToString());
		if (GunNow() == QRDefence::GunState::NoPower)
			Line += FString::Printf(TEXT("\nIt needs %.1f kW from a generator, battery or relay within %.0f m"), QRDefence::GunOf(What).DrawKW, QRPower::PlugMeters);
		const FString Part = FQRItemCatalog::DisplayNameOf(FName(QRDefence::CareItem(Shown))).ToString();
		FString Press;
		if (By && By->bIsCrouched) Press = TEXT("F: take the rounds out");
		else if (const UQRItemInstance* Held = Offered(By)) Press = FString::Printf(TEXT("F: put in %d rifle rounds"), Held->Quantity);
		else if (QRDefence::NeedsCare(Shown) && HasCarePart(By, Shown)) Press = FString::Printf(TEXT("F: mend it with 1 %s"), *Part);
		else
		{
			Press = What == Place::GunNest ? TEXT("F: fill it from the depots") : bSwitchedOn ? TEXT("F: switch off") : TEXT("F: switch on");
			if (QRDefence::NeedsCare(Shown)) Press += FString::Printf(TEXT("   /   Bring 1 %s to mend it"), *Part);
		}
		return FText::FromString(Line + TEXT("\n") + Press);
	}
	if (What == Place::Locker) Line += FString::Printf(TEXT(": %s"), *Counted(HeldRounds, TEXT("rounds")));
	else
	{
		Line += FString::Printf(TEXT(": %s, %s, %s"), *Counted(HeldFood, TEXT("food")),
			*Counted(HeldDrink, TEXT("water")), *Counted(HeldMedicine, TEXT("medicine")));
		if (What == Place::SafeRoom && PeopleInside > 0) Line += FString::Printf(TEXT("   /   %d inside"), PeopleInside);
	}
	FString Key;
	if (By && By->bIsCrouched) Key = TEXT("F: take something out");
	else if (const UQRItemInstance* Held = Offered(By))
		Key = FString::Printf(TEXT("F: put in %d %s"), Held->Quantity, *FQRItemCatalog::DisplayNameOf(Held->Definition->ItemId).ToString());
	else if (const FName Rounds = What == Place::Locker ? RoundsForHand(By) : FName(); !Rounds.IsNone())
		Key = FString::Printf(TEXT("F: take %s"), *FQRItemCatalog::DisplayNameOf(Rounds).ToString());
	else Key = TEXT("F: fill it from the depots");
	return FText::FromString(Line + TEXT("\n") + Key);
}


void AQRDefencePiece::Interact_Implementation(AQRCharacter* By)
{
	using QRDefence::Good;
	using QRDefence::Place;
	if (!HasAuthority() || !By || !By->Inventory || !CanInteract_Implementation(By)) return;
	if (FVector::DistSquared(By->GetActorLocation(), GetActorLocation()) > FMath::Square(600.0)) return;
	auto Say = [By](const FString& Line, EQRNote Note) { By->NotifyHUD(FText::FromString(Line), Note); };
	const auto NameOf = [](FName Id) { return FQRItemCatalog::DisplayNameOf(Id).ToString(); };

	if (By->bIsCrouched)
	{
		UQRItemInstance* Out = nullptr;
		for (const Good Kind : { Good::Medicine, Good::Rounds, Good::Food, Good::Drink })
			if (!Out) Out = FirstStack(Kind);
		if (!Out) { Say(TEXT("There is nothing in it."), EQRNote::Refused); return; }
		const FName Id = Out->Definition->ItemId;
		const int32 Moved = Stock->TransferStackTo(By->Inventory, Out);
		NoteStock();
		if (Moved > 0) Say(FString::Printf(TEXT("+%d %s"), Moved, *NameOf(Id)), EQRNote::PickedUp);
		else Say(TEXT("Your pack has no room for that."), EQRNote::Refused);
		return;
	}
	if (UQRItemInstance* Held = Offered(By))
	{
		const FName Id = Held->Definition->ItemId;
		const int32 Moved = By->Inventory->TransferStackTo(Stock, Held);
		NoteStock();
		if (Moved > 0) Say(FString::Printf(TEXT("Put in %d %s."), Moved, *NameOf(Id)), EQRNote::Good);
		else Say(TEXT("It is full."), EQRNote::Refused);
		return;
	}
	if (IsGun() && QRDefence::NeedsCare(Condition) && HasCarePart(By, Condition))
	{
		if (Care(By->Inventory)) Say(FString::Printf(TEXT("%s: condition %d %% now."), *PrettyName().ToString(), ConditionPercent), EQRNote::Good);
		return;
	}
	if (GetPlace() == Place::Turret)
	{
		bSwitchedOn = !bSwitchedOn;
		NoteGun(HasPower());
		if (!bSwitchedOn) { Say(TEXT("The turret is off. It draws no power."), EQRNote::Plain); return; }
		Say(FString::Printf(TEXT("The turret is on: %s."), ANSI_TO_TCHAR(QRDefence::GunWord(GunNow()))),
			GunNow() == QRDefence::GunState::Ready ? EQRNote::Good : EQRNote::Refused);
		return;
	}
	const FName Rounds = GetPlace() == Place::Locker ? RoundsForHand(By) : FName();
	if (!Rounds.IsNone())
	{
		UQRItemInstance* Pile = nullptr;
		for (UQRItemInstance* Item : Stock->Items)
			if (Item && Item->IsValid() && Item->Definition->ItemId == Rounds) { Pile = Item; break; }
		const int32 Moved = Pile ? Stock->TransferStackTo(By->Inventory, Pile, QRDefence::DrawRounds) : 0;
		NoteStock();
		if (Moved > 0) Say(FString::Printf(TEXT("+%d %s"), Moved, *NameOf(Rounds)), EQRNote::PickedUp);
		else Say(Pile ? FString(TEXT("Your pack has no room for that.")) : FString::Printf(TEXT("No %s in here."), *NameOf(Rounds)), EQRNote::Refused);
		return;
	}
	int32 Trips = 0;
	while (Trips < 12 && TopUp()) ++Trips;
	if (IsGun()) NoteGun(HasPower());
	if (Trips > 0) { Say(TEXT("Filled up from the depots."), EQRNote::Good); return; }
	bool bShort = false;
	for (const Good Kind : { Good::Medicine, Good::Rounds, Good::Food, Good::Drink })
		bShort |= CountOf(Kind) < QRDefence::Wants(GetPlace(), Kind);
	Say(bShort ? TEXT("No depot within 60 m has what is missing.") : TEXT("It has all it needs."), EQRNote::Plain);
}


FString AQRDefencePiece::RemovalWarning() const
{
	if (Stock && !Stock->Items.IsEmpty()) return TEXT("What is in it is left on the ground");
	return Watcher.IsValid() ? FString(IsGun() ? TEXT("A guard is at the gun") : TEXT("A guard is on watch up there")) : FString();
}
