#include "QRPenPiece.h"
#include "QRPenDirector.h"
#include "QRCharacter.h"
#include "QRDefencePiece.h"
#include "QRDepotActor.h"
#include "QRHarvestableBase.h"
#include "QRInventoryComponent.h"
#include "QRItemCatalog.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMeshFit.h"
#include "QRSaveTypes.h"
#include "QRUISound.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Misc/Paths.h"
#include "Net/UnrealNetwork.h"

namespace QRPenLocal
{
	using QRPen::EPiece;
	using QRPen::FYard;

	static const FName PlankId(TEXT("MAT_GLASSBARK_PLANK"));

	// None of the seven has a model yet: posts, rails, boards and a roof from
	// meshes the project has, fitted to size.
	static const TCHAR* const Post  = TEXT("/Game/Meshes/walls_structures/SM_BLD_PILLAR");
	static const TCHAR* const Rail  = TEXT("/Game/WoodenProps/StaticMeshes/SingleParts/Beam1");
	static const TCHAR* const Board = TEXT("/Game/Meshes/walls_structures/SM_BLD_WALL_WOOD");
	static const TCHAR* const Lid   = TEXT("/Game/Meshes/walls_structures/SM_BLD_FLOOR_WOOD");
	static const TCHAR* const Roof  = TEXT("/Game/Meshes/walls_structures/SM_BLD_ROOF_FLAT");
	static const TCHAR* const Cask  = TEXT("/Game/WoodenProps/StaticMeshes/SingleParts/Barrel1");

	static double LeafHigh(EPiece What) { return What == EPiece::Corral ? 140.0 : 200.0; }

	// One thing in the making: a real piece, or the ghost (no collision, the
	// ground taken as flat, since the ghost moves).
	struct FMaking
	{
		AActor& Host;
		USceneComponent& Base;
		EPiece What;
		bool bGhost;

		UStaticMeshComponent* Put(const TCHAR* Path, const FVector& Middle, const FVector& Along, const FVector& Face,
			const FVector& LongWideThin, USceneComponent* On = nullptr) const
		{
			UStaticMesh* Shape = QRMeshFit::Mesh(Path);
			UStaticMeshComponent* Made = QRMeshFit::Bar(&Host, On ? On : &Base, Shape ? Shape : QRMeshFit::Cube(),
				Middle, Along, Face, LongWideThin);
			if (Made && !Shape) QRMeshFit::Paint(Made, FLinearColor(0.14f, 0.085f, 0.045f));
			if (Made && bGhost) Made->SetCastShadow(false);
			return Made;
		}

		UBoxComponent* Wall(const FVector& Middle, const FVector& Size, double Yaw = 0.0) const
		{
			if (bGhost) return nullptr;
			UBoxComponent* Box = NewObject<UBoxComponent>(&Host);
			Box->SetupAttachment(&Base);
			Box->SetCollisionProfileName(TEXT("BlockAll"));
			Box->SetCollisionObjectType(ECC_WorldStatic);
			Box->SetGenerateOverlapEvents(false);
			Box->SetBoxExtent(Size * 0.5);
			Box->SetRelativeLocationAndRotation(Middle, FRotator(0.0, Yaw, 0.0));
			Box->RegisterComponent();
			return Box;
		}

		// The same place on the ground, in the piece's own space.
		FVector Ground(double X, double Y) const
		{
			FVector Out(X, Y, 0.0);
			const UWorld* World = bGhost ? nullptr : Host.GetWorld();
			if (!World) return Out;
			const FTransform At = Host.GetActorTransform();
			const double Reach = QRPen::Yard(What).StepCm + 80.0;
			FHitResult Hit;
			const FCollisionQueryParams Query(SCENE_QUERY_STAT(QRPenGround), false, &Host);
			if (World->LineTraceSingleByObjectType(Hit, At.TransformPosition(Out + FVector(0, 0, Reach)),
				At.TransformPosition(Out - FVector(0, 0, Reach)), FCollisionObjectQueryParams(ECC_WorldStatic), Query))
				Out.Z = At.InverseTransformPosition(Hit.ImpactPoint).Z;
			return Out;
		}

		// Between two posts: three rails, or boards up to a height.
		void Panel(const FVector& A, const FVector& B, double High, bool bBoards, double TopZ) const
		{
			const FVector Run = B - A;
			const double Long = Run.Size2D();
			if (Long < 1.0) return;
			const FVector Flat = Run.GetSafeNormal2D();
			const FVector Out(Flat.Y, -Flat.X, 0.0);
			const FVector Mid = (A + B) * 0.5;
			const double Low = FMath::Min(A.Z, B.Z);
			if (bBoards)
				Put(Board, FVector(Mid.X, Mid.Y, (Low - 20.0 + TopZ) * 0.5), Flat, Out, FVector(Long, TopZ - Low + 20.0, 10.0));
			else for (const double Share : { 0.30, 0.62, 0.94 })
				Put(Rail, Mid + FVector(0, 0, High * Share), Run, Out, FVector(Run.Size() + 10.0, 15.0, 6.0));
			// Deep enough that nothing slips under it on a slope.
			Wall(FVector(Mid.X, Mid.Y, (Low - 120.0 + TopZ) * 0.5), FVector(Long, 24.0, TopZ - Low + 120.0),
				FMath::RadiansToDegrees(FMath::Atan2(Flat.Y, Flat.X)));
		}
	};

	// Posts round a pen, from one side of the gate to the other. The gate is
	// in the side that faces the builder (-X).
	static TArray<FVector> Ring(const FMaking& Make, const FYard& Yard)
	{
		const double Gate = QRPen::GateCm * 0.5;
		const FVector2D Corners[] = { {-Yard.HalfX, Gate}, {-Yard.HalfX, Yard.HalfY}, {Yard.HalfX, Yard.HalfY},
			{Yard.HalfX, -Yard.HalfY}, {-Yard.HalfX, -Yard.HalfY}, {-Yard.HalfX, -Gate} };
		TArray<FVector> Out;
		Out.Add(Make.Ground(Corners[0].X, Corners[0].Y));
		for (int32 I = 1; I < int32(UE_ARRAY_COUNT(Corners)); ++I)
		{
			const FVector2D From = Corners[I - 1], To = Corners[I];
			const int32 Many = FMath::Max(1, FMath::RoundToInt32((To - From).Size() / 300.0));
			for (int32 N = 1; N <= Many; ++N)
			{
				const FVector2D P = From + (To - From) * (double(N) / Many);
				Out.Add(Make.Ground(P.X, P.Y));
			}
		}
		return Out;
	}

	static void Trough(const FMaking& Make, double MidX, double Long, double Wide)
	{
		const FVector X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
		Make.Put(Lid, FVector(MidX, 0, 15), X, Z, FVector(Long, Wide, 5));
		for (const double S : { -1.0, 1.0 })
		{
			Make.Put(Rail, FVector(MidX, S * (Wide * 0.5 - 2.5), 34), X, Y, FVector(Long, 48, 5));
			Make.Put(Rail, FVector(MidX + S * (Long * 0.5 - 2.5), 0, 34), Y, X, FVector(Wide, 48, 5));
			Make.Put(Post, FVector(MidX + S * Long * 0.36, 0, 5), Y, Z, FVector(Wide + 14, 14, 14));
		}
		Make.Wall(FVector(MidX, 0, 28), FVector(Long, Wide, 56));
	}

	// How deep the trough is at 100 per cent, and where its bottom is.
	constexpr double Deep = 34.0, Bottom = 18.0;

	struct FCost { const TCHAR* Id; int32 Count; };

	static FQRBuildPieceRow Row(const TCHAR* Name, const TCHAR* Shape, const TCHAR* Node, std::initializer_list<FCost> Costs)
	{
		FQRBuildPieceRow Out;
		Out.DisplayName = FText::FromString(Name);
		Out.Category = EQRBuildCategory::Structural;
		const FString Path(Shape);
		Out.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(Path + TEXT(".") + FPaths::GetCleanFilename(Path)));
		Out.ActorClass = AQRPenPiece::StaticClass();
		Out.RequiredTechNodeId = FName(Node);
		for (const FCost& Cost : Costs) Out.MaterialCost.Add({ FName(Cost.Id), Cost.Count, false });
		return Out;
	}

	static int32 Fodder(const UQRItemInstance* Item)
	{
		return Item && Item->IsValid() && Item->Definition
			? QRPen::FodderOf(TCHAR_TO_ANSI(*Item->Definition->ItemId.ToString())) : -1;
	}

	static UQRItemInstance* HeldBy(const AQRCharacter* By)
	{
		return By && By->Inventory ? By->Inventory->HandSlot.Get() : nullptr;
	}
}


AQRPenPiece::AQRPenPiece()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(false);

	Anchor = CreateDefaultSubobject<USceneComponent>(TEXT("Anchor"));
	SetRootComponent(Anchor);
	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetupAttachment(Anchor);

	Stock = CreateDefaultSubobject<UQRInventoryComponent>(TEXT("Stock"));
	Stock->MaxSlots = Stock->BaseSlots = 6;
	Stock->MaxCarryWeightKg = Stock->BaseCarryWeightKg = 400.0f;   // meals are the limit
	Stock->MaxVolumeLiters = Stock->BaseVolumeLiters = 800.0f;
	Stock->InventoryGridW = 12;
	Stock->InventoryGridH = 6;
}


void AQRPenPiece::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRPenPiece, PieceId);
	DOREPLIFETIME(AQRPenPiece, bOpen);
	DOREPLIFETIME(AQRPenPiece, bBroken);
	DOREPLIFETIME(AQRPenPiece, Fill);
	DOREPLIFETIME(AQRPenPiece, Heads);
	DOREPLIFETIME(AQRPenPiece, PlacesTaken);
	DOREPLIFETIME(AQRPenPiece, Dirt);
	DOREPLIFETIME(AQRPenPiece, Worry);
}


const TMap<FName, FQRBuildPieceRow>& AQRPenPiece::Plans()
{
	// Mirrored by PEN_PIECES in Tools/EditorScripts/qr_seed_data_tables.py
	// (Tools/Tests/test_progression.py compares the two). Costs are ours.
	static const TMap<FName, FQRBuildPieceRow> Made = []()
	{
		using namespace QRPenLocal;
		TMap<FName, FQRBuildPieceRow> Out;
		Out.Add(TEXT("PL_CORRAL_T1"), Row(TEXT("Corral"), Rail, TEXT("TN_HUSBANDRY_T1"),
			{{TEXT("MAT_GLASSBARK_LOG"), 8}, {TEXT("MAT_GLASSBARK_PLANK"), 16}, {TEXT("MAT_BINDING_ROPE"), 4}}));
		Out.Add(TEXT("PL_CHUTE_GATE_T1"), Row(TEXT("Chute gate"), Rail, TEXT("TN_HUSBANDRY_T1"),
			{{TEXT("MAT_GLASSBARK_LOG"), 4}, {TEXT("MAT_GLASSBARK_PLANK"), 8}, {TEXT("MAT_BINDING_ROPE"), 2}}));
		Out.Add(TEXT("PL_FEED_TROUGH_T1"), Row(TEXT("Feed trough"), Lid, TEXT("TN_HUSBANDRY_T1"),
			{{TEXT("MAT_GLASSBARK_PLANK"), 5}, {TEXT("CMP_FASTENER_SET"), 1}}));
		Out.Add(TEXT("PL_WATERER_T1"), Row(TEXT("Waterer"), Cask, TEXT("TN_HUSBANDRY_T1"),
			{{TEXT("MAT_GLASSBARK_PLANK"), 5}, {TEXT("MAT_SCRAP_METAL"), 2}, {TEXT("CMP_FASTENER_SET"), 1}}));
		Out.Add(TEXT("PL_SANITATION_PIT_T1"), Row(TEXT("Sanitation pit"), Lid, TEXT("TN_HUSBANDRY_T1"),
			{{TEXT("MAT_STONE_BLOCK"), 6}, {TEXT("MAT_GLASSBARK_PLANK"), 4}}));
		Out.Add(TEXT("PL_STABLE_T1"), Row(TEXT("Stable"), Roof, TEXT("TN_HUSBANDRY_T2"),
			{{TEXT("MAT_GLASSBARK_LOG"), 14}, {TEXT("MAT_GLASSBARK_PLANK"), 28}, {TEXT("CMP_FASTENER_SET"), 4}}));
		Out.Add(TEXT("PL_QUARANTINE_PEN_T1"), Row(TEXT("Quarantine pen"), Board, TEXT("TN_HUSBANDRY_T2"),
			{{TEXT("MAT_GLASSBARK_LOG"), 6}, {TEXT("MAT_GLASSBARK_PLANK"), 14}, {TEXT("CMP_FASTENER_SET"), 2}}));
		return Out;
	}();
	return Made;
}


QRPen::EPiece AQRPenPiece::KindOf(FName Id)
{
	using QRPen::EPiece;
	static const TMap<FName, EPiece> Known = {
		{ TEXT("PL_CORRAL_T1"), EPiece::Corral }, { TEXT("PL_STABLE_T1"), EPiece::Stable },
		{ TEXT("PL_QUARANTINE_PEN_T1"), EPiece::Quarantine }, { TEXT("PL_CHUTE_GATE_T1"), EPiece::Chute },
		{ TEXT("PL_FEED_TROUGH_T1"), EPiece::Trough }, { TEXT("PL_WATERER_T1"), EPiece::Waterer },
		{ TEXT("PL_SANITATION_PIT_T1"), EPiece::Pit } };
	const EPiece* Found = Known.Find(Id);
	return Found ? *Found : EPiece::None;
}


FString AQRPenPiece::Hint(FName Id)
{
	using QRPen::EPiece;
	switch (KindOf(Id))
	{
	case EPiece::Corral:     return FString::Printf(TEXT("%d places for animals   /   The gate faces you   /   Trough and waterer go inside or beside it"), QRPen::Places(EPiece::Corral));
	case EPiece::Stable:     return FString::Printf(TEXT("%d places under a roof: calmer animals, and hunters stay out   /   The gate faces you"), QRPen::Places(EPiece::Stable));
	case EPiece::Quarantine: return TEXT("For fresh catches and sick animals, so the others stay well   /   The gate faces you");
	case EPiece::Chute:      return TEXT("Put it in front of a pen's gate, the wide end outside: animals come in calmer");
	case EPiece::Trough:     return TEXT("In a pen or beside it   /   An open gate and a full trough draw wild animals at first and last light");
	case EPiece::Waterer:    return TEXT("In a pen or beside it   /   Fills itself when a pool is within 60 m");
	case EPiece::Pit:        return TEXT("Serves the pens within 60 m: half the dirt, and less smell for hunters");
	default: return FString();
	}
}


FBox AQRPenPiece::Footprint(FName Id)
{
	const QRPen::FYard Yard = QRPen::Yard(KindOf(Id));
	return FBox(FVector(-Yard.HalfX, -Yard.HalfY, 10.0), FVector(Yard.HalfX, Yard.HalfY, 10.0 + Yard.High));
}


bool AQRPenPiece::FitsInside(FName NewPen, const FTransform& At, const AActor& Other)
{
	using QRPen::EPiece;
	const AQRPenPiece* Small = Cast<AQRPenPiece>(&Other);
	if (!Small || !QRPen::IsPen(KindOf(NewPen))) return false;
	if (Small->GetKind() != EPiece::Trough && Small->GetKind() != EPiece::Waterer) return false;
	const QRPen::FYard Yard = QRPen::Yard(KindOf(NewPen));
	const FVector Local = At.InverseTransformPosition(Small->GetActorLocation());
	return FMath::Abs(Local.X) < Yard.HalfX - 160.0 && FMath::Abs(Local.Y) < Yard.HalfY - 160.0;
}


FText AQRPenPiece::PrettyName() const
{
	const FQRBuildPieceRow* Row = Plans().Find(PieceId);
	return Row ? Row->DisplayName : FText::FromString(TEXT("Pen"));
}


FString AQRPenPiece::Called() const
{
	return TEXT("the ") + PrettyName().ToString().ToLower();
}


// ── Being built ──────────────────────────────────────────────────────

void AQRPenPiece::Configure(FName InPieceId)
{
	PieceId = InPieceId;
}


void AQRPenPiece::BeginPlay()
{
	Super::BeginPlay();
	ApplyLook();
	if (HasAuthority())
		if (UQRPenDirector* Director = UQRPenDirector::Get(this)) Director->Enter(this);
}


void AQRPenPiece::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority())
		if (UQRPenDirector* Director = UQRPenDirector::Get(this)) Director->Leave(this);
	Super::EndPlay(EndPlayReason);
}


namespace QRPenLocal
{
	// Everything that doesn't move. Returns where the hinge goes.
	static FVector Dress(const FMaking& Make, USceneComponent* Hinge)
	{
		const FYard Yard = QRPen::Yard(Make.What);
		const FVector X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
		switch (Make.What)
		{
		case EPiece::Corral:
		case EPiece::Stable:
		case EPiece::Quarantine:
		{
			const TArray<FVector> Posts = Ring(Make, Yard);
			double Highest = Posts[0].Z;
			for (const FVector& P : Posts) Highest = FMath::Max(Highest, P.Z);
			const bool bRoofed = Make.What == EPiece::Stable;
			for (int32 I = 0; I < Posts.Num(); ++I)
			{
				const FVector& P = Posts[I];
				const double Top = bRoofed ? Highest + Yard.High : P.Z + Yard.High + 10.0;
				Make.Put(Post, FVector(P.X, P.Y, (P.Z - 35.0 + Top) * 0.5), Z, X, FVector(Top - P.Z + 35.0, 22, 22));
				if (I + 1 < Posts.Num())
					Make.Panel(P, Posts[I + 1], Yard.High, Make.What != EPiece::Corral,
						bRoofed ? Highest + Yard.High : FMath::Max(P.Z, Posts[I + 1].Z) + Yard.High);
			}
			if (bRoofed)
			{
				Make.Put(Roof, FVector(0, 0, Highest + Yard.High + 8.0), X, Z, FVector(Yard.HalfX * 2 + 80, Yard.HalfY * 2 + 80, 16));
				Make.Wall(FVector(0, 0, Highest + Yard.High + 8.0), FVector(Yard.HalfX * 2 + 80, Yard.HalfY * 2 + 80, 16));
			}
			// The gate's leaf hangs from the first post and reaches to the last.
			const FVector Hang = Posts[0];
			const double High = LeafHigh(Make.What), Wide = QRPen::GateCm - 14.0;
			const FVector Off = Hinge ? FVector::ZeroVector : Hang;
			if (Make.What == EPiece::Corral)
			{
				for (const double Share : { 0.22, 0.55, 0.90 })
					Make.Put(Rail, Off + FVector(0, -QRPen::GateCm * 0.5, High * Share), Y, X, FVector(Wide, 15, 6), Hinge);
				Make.Put(Rail, Off + FVector(3, -QRPen::GateCm * 0.5, High * 0.55), FVector(0, -Wide, High * 0.6), X,
					FVector(FMath::Sqrt(Wide * Wide + High * High * 0.36), 13, 5), Hinge);
			}
			else Make.Put(Board, Off + FVector(0, -QRPen::GateCm * 0.5, High * 0.5 + 6.0), Y, X, FVector(Wide, High, 8), Hinge);
			return Hang;
		}
		case EPiece::Chute:
			for (const double S : { -1.0, 1.0 })
			{
				const FVector A = Make.Ground(-Yard.HalfX, S * Yard.HalfY);
				const FVector B = Make.Ground(0, S * (Yard.HalfY + QRPen::GateCm * 0.5) * 0.5);
				const FVector C = Make.Ground(Yard.HalfX, S * QRPen::GateCm * 0.5);
				for (const FVector& P : { A, B, C })
					Make.Put(Post, P + FVector(0, 0, Yard.High * 0.5 - 12), Z, X, FVector(Yard.High + 45, 22, 22));
				Make.Panel(A, B, Yard.High, false, FMath::Max(A.Z, B.Z) + Yard.High);
				Make.Panel(B, C, Yard.High, false, FMath::Max(B.Z, C.Z) + Yard.High);
			}
			break;
		case EPiece::Trough:
			Trough(Make, 0, Yard.HalfX * 2, Yard.HalfY * 2);
			break;
		case EPiece::Waterer:
			Trough(Make, 40, 210, 66);
			Make.Put(Cask, FVector(-108, 0, 48), Z, X, FVector(95, 74, 74));
			Make.Wall(FVector(-108, 0, 48), FVector(72, 72, 95));
			break;
		case EPiece::Pit:
			for (const double S : { -1.0, 1.0 })
			{
				Make.Put(Lid, FVector(0, S * 144, 25), X, Y, FVector(300, 90, 10));
				Make.Put(Lid, FVector(S * 144, 0, 25), Y, X, FVector(300, 90, 10));
			}
			// Half of it is covered; the other half is a dark hole.
			Make.Put(Lid, FVector(0, 72, 68), X, Z, FVector(296, 146, 7));
			if (UStaticMeshComponent* Hole = QRMeshFit::Bar(&Make.Host, &Make.Base, QRMeshFit::Cube(), FVector(0, 0, 20), X, Z,
				FVector(280, 280, 20))) QRMeshFit::Paint(Hole, FLinearColor(0.012f, 0.009f, 0.006f));
			Make.Wall(FVector(0, 0, 20), FVector(300, 300, 100));
			break;
		default: break;
		}
		return FVector::ZeroVector;
	}
}


void AQRPenPiece::Preview(AActor& Ghost, FName Id)
{
	if (USceneComponent* Root = Ghost.GetRootComponent())
		QRPenLocal::Dress({ Ghost, *Root, KindOf(Id), true }, nullptr);
}


void AQRPenPiece::ApplyLook()
{
	if (bLooked || PieceId.IsNone()) return;
	bLooked = true;
	const QRPen::EPiece What = GetKind();
	const FVector Hang = QRPenLocal::Dress({ *this, *Anchor, What, false }, Hinge);
	if (IsPen())
	{
		Hinge->SetRelativeLocation(Hang);
		const double High = QRPenLocal::LeafHigh(What);
		GateGround = FVector(Hang.X, 0.0, Hang.Z);
		auto Box = [this](USceneComponent* On, const FVector& At, const FVector& Size)
		{
			UBoxComponent* Made = NewObject<UBoxComponent>(this);
			Made->SetupAttachment(On);
			Made->SetGenerateOverlapEvents(false);
			Made->SetBoxExtent(Size * 0.5);
			Made->SetRelativeLocation(At);
			return Made;
		};
		GateSolid = Box(Anchor, GateGround + FVector(0, 0, High * 0.5 - 40.0), FVector(24, QRPen::GateCm, High + 80.0));
		GateSolid->SetCollisionProfileName(TEXT("BlockAll"));
		GateSolid->SetCollisionObjectType(ECC_WorldStatic);
		GateSolid->RegisterComponent();
		// The leaf itself only answers looks, so an open gate can be shut
		// again without ever standing in anybody's way.
		UBoxComponent* Handle = Box(Hinge, FVector(0, -QRPen::GateCm * 0.5, High * 0.5), FVector(14, QRPen::GateCm, High));
		Handle->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Handle->SetCollisionResponseToAllChannels(ECR_Ignore);
		Handle->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Handle->SetCollisionResponseToChannel(AQRHarvestableBase::InteractTraceChannel, ECR_Block);
		Handle->SetCanEverAffectNavigation(false);
		Handle->RegisterComponent();
		RefreshGate();
	}
	else if (What == QRPen::EPiece::Trough || What == QRPen::EPiece::Waterer)
	{
		const bool bWater = What == QRPen::EPiece::Waterer;
		Filling = QRMeshFit::Bar(this, Anchor, QRMeshFit::Cube(), FVector(bWater ? 40.0 : 0.0, 0.0, QRPenLocal::Bottom),
			FVector(1, 0, 0), FVector(0, 0, 1), bWater ? FVector(198, 54, 1) : FVector(228, 64, 1));
		QRMeshFit::Paint(Filling, bWater ? FLinearColor(0.015f, 0.05f, 0.06f) : FLinearColor(0.42f, 0.30f, 0.11f));
		OnRep_Fill();
	}
}


void AQRPenPiece::OnRep_PieceId() { ApplyLook(); }


void AQRPenPiece::OnRep_Gate()
{
	RefreshGate();
	if (HasActorBegunPlay()) QRUISound::PlayCue(this, GetActorTransform().TransformPosition(GateGround),
		bBroken ? TEXT("Wood_Chop_1-4") : TEXT("Door_Open_4-1"), 0.8f, 0.9f);
}


void AQRPenPiece::OnRep_Fill()
{
	if (!Filling) return;
	Filling->SetVisibility(Fill > 0);
	FVector At = Filling->GetRelativeLocation();
	At.Z = QRPenLocal::Bottom + QRPenLocal::Deep * Fill / 100.0;
	Filling->SetRelativeLocation(At);
}


void AQRPenPiece::RefreshGate()
{
	if (!IsPen()) return;
	// Shut, swung outwards, or torn off and lying in front of the gateway.
	Hinge->SetRelativeRotation(bBroken ? FRotator(84.0, 0.0, 0.0) : bOpen ? FRotator(0.0, -100.0, 0.0) : FRotator::ZeroRotator);
	if (GateSolid) GateSolid->SetCollisionEnabled(IsShut() ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
}


// ── Where ────────────────────────────────────────────────────────────

double AQRPenPiece::AwayFrom(const FVector& At) const
{
	const QRPen::FYard Yard = QRPen::Yard(GetKind());
	const FVector Local = GetActorTransform().InverseTransformPosition(At);
	const double X = FMath::Max(0.0, FMath::Abs(Local.X) - Yard.HalfX), Y = FMath::Max(0.0, FMath::Abs(Local.Y) - Yard.HalfY);
	return FMath::Sqrt(X * X + Y * Y);
}


bool AQRPenPiece::Contains(const FVector& At, double Margin) const
{
	if (!IsPen()) return false;
	const QRPen::FYard Yard = QRPen::Yard(GetKind());
	const FVector Local = GetActorTransform().InverseTransformPosition(At);
	return FMath::Abs(Local.X) <= Yard.HalfX + Margin && FMath::Abs(Local.Y) <= Yard.HalfY + Margin
		&& Local.Z > -Yard.StepCm - 100.0 && Local.Z < Yard.High + 250.0;
}


FVector AQRPenPiece::MiddleAt() const { return GetActorLocation(); }


FVector AQRPenPiece::GateAt() const
{
	return GetActorTransform().TransformPosition(GateGround - FVector(150.0, 0.0, 0.0));
}


FVector AQRPenPiece::WorkAt(const FVector& From) const
{
	if (IsPen()) return GateAt();
	// The nearer long side.
	const QRPen::FYard Yard = QRPen::Yard(GetKind());
	const FVector Local = GetActorTransform().InverseTransformPosition(From);
	return GetActorTransform().TransformPosition(FVector(0.0, (Local.Y < 0.0 ? -1.0 : 1.0) * (Yard.HalfY + 60.0), 0.0));
}


bool AQRPenPiece::NearGate(const AActor& Who) const
{
	return FVector::DistSquared2D(Who.GetActorLocation(), GetActorTransform().TransformPosition(GateGround)) < FMath::Square(420.0);
}


// ── The gate ─────────────────────────────────────────────────────────

bool AQRPenPiece::SetGate(bool bNowOpen)
{
	if (!HasAuthority() || !IsPen() || bBroken) return false;
	if (bOpen == bNowOpen) return true;
	if (!bNowOpen && GateSolid && GetWorld())
	{
		TArray<FOverlapResult> Hits;
		if (GetWorld()->OverlapMultiByObjectType(Hits, GateSolid->GetComponentLocation(), GateSolid->GetComponentQuat(),
			FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeBox(GateSolid->GetScaledBoxExtent() * FVector(1, 0.95, 1)),
			FCollisionQueryParams(SCENE_QUERY_STAT(QRPenGate), false, this))) return false;
	}
	bOpen = bNowOpen;
	OnRep_Gate();
	ForceNetUpdate();
	return true;
}


void AQRPenPiece::BreakGate()
{
	if (!HasAuthority() || !IsPen() || bBroken) return;
	bBroken = true;
	bOpen = true;
	OnRep_Gate();
	ForceNetUpdate();
}


bool AQRPenPiece::Mend(UQRInventoryComponent* Pack)
{
	if (!HasAuthority() || !bBroken) return false;
	bool bPaid = Pack && Pack->HasItem(QRPenLocal::PlankId, MendPlanks) && Pack->TryRemoveItem(QRPenLocal::PlankId, MendPlanks);
	if (!bPaid)
		for (AQRDepotActor* Depot : AQRDepotActor::Within(this, GetActorLocation(), float(DepotCm)))
		{
			if (!Depot || !Depot->Storage || !Depot->Storage->HasItem(QRPenLocal::PlankId, MendPlanks)) continue;
			bPaid = Depot->Storage->TryRemoveItem(QRPenLocal::PlankId, MendPlanks);
			if (bPaid) break;
		}
	if (!bPaid) return false;
	bBroken = false;
	OnRep_Gate();   // it hangs again, and stands open
	ForceNetUpdate();
	return true;
}


// ── Dirt, fodder and water ───────────────────────────────────────────

bool AQRPenPiece::Muck()
{
	if (!IsPen() || Filth < 0.08) return false;
	Filth = FMath::Max(0.0, Filth - QRPen::MuckStep);
	Dirt = uint8(FMath::RoundToInt(Filth * 100.0));
	return true;
}


void AQRPenPiece::Show(int32 InHeads, int32 InPlaces, QRPen::EWorry Worst)
{
	Heads = uint8(FMath::Clamp(InHeads, 0, 255));
	PlacesTaken = uint8(FMath::Clamp(InPlaces, 0, 255));
	Dirt = uint8(FMath::Clamp(FMath::RoundToInt32(Filth * 100.0), 0, 100));
	Worry = uint8(Worst);
}


double AQRPenPiece::MealsLeft() const
{
	double Sum = 0.0;
	for (const UQRItemInstance* Item : Stock->Items)
	{
		const int32 I = QRPenLocal::Fodder(Item);
		if (I >= 0) Sum += QRPen::Fodders[I].Meals * Item->Quantity;
	}
	return FMath::Max(0.0, Sum - Eaten);
}


double AQRPenPiece::Eat(double Meals, double& OutQuality)
{
	OutQuality = 0.0;
	double Got = 0.0, Good = 0.0;
	while (Meals - Got > 1e-6)
	{
		UQRItemInstance* First = nullptr;
		int32 Kind = -1;
		for (UQRItemInstance* Item : Stock->Items)
		{
			Kind = QRPenLocal::Fodder(Item);
			if (Kind >= 0) { First = Item; break; }
		}
		if (!First) { Eaten = 0.0; break; }
		const double Unit = QRPen::Fodders[Kind].Meals;
		// All whole units at once, then a bite of the next.
		const double Here = Unit * First->Quantity - FMath::Min(Eaten, Unit);
		const double Bite = FMath::Min(Here, Meals - Got);
		Got += Bite;
		Good += Bite * QRPen::Fodders[Kind].Quality * (First->IsSpoiled() ? 0.6 : 1.0);
		const double Upto = FMath::Min(Eaten, Unit) + Bite;
		const int32 Gone = FMath::Min(First->Quantity, FMath::FloorToInt32(Upto / Unit + 1e-9));
		Eaten = FMath::Max(0.0, Upto - Gone * Unit);
		if (Gone > 0) Stock->ConsumeInstance(First, Gone);
		if (Bite <= 0.0 && Gone <= 0) break;
	}
	if (Got > 0.0) OutQuality = Good / Got;
	NoteFill();
	return Got;
}


bool AQRPenPiece::TopUp(bool bPeoplesFoodToo)
{
	if (!HasAuthority() || GetKind() != QRPen::EPiece::Trough) return false;
	const TArray<AQRDepotActor*> Depots = AQRDepotActor::Within(this, GetActorLocation(), float(DepotCm));
	for (const QRPen::FFodder& Kind : QRPen::Fodders)
	{
		if (Kind.bPeopleEatIt && !bPeoplesFoodToo) continue;
		const int32 Room = FMath::FloorToInt((QRPen::TroughMeals - MealsLeft()) / Kind.Meals);
		if (Room < 1) continue;
		for (const AQRDepotActor* Depot : Depots)
		{
			if (!Depot || !Depot->Storage) continue;
			for (UQRItemInstance* Item : Depot->Storage->Items)
			{
				if (!Item || !Item->IsValid() || Item->Definition->ItemId != FName(Kind.Id)) continue;
				if (Depot->Storage->TransferStackTo(Stock, Item, FMath::Min(Room, Item->Quantity)) <= 0) break;
				NoteFill();
				return true;
			}
		}
	}
	return false;
}


void AQRPenPiece::Pour(double More)
{
	Litres = FMath::Clamp(Litres + More, 0.0, QRPen::WatererLitres);
	NoteFill();
}


double AQRPenPiece::Drink(double Want)
{
	const double Got = FMath::Clamp(Want, 0.0, Litres);
	Pour(-Got);
	return Got;
}


void AQRPenPiece::NoteFill()
{
	const bool bWater = GetKind() == QRPen::EPiece::Waterer;
	const double Share = bWater ? Litres / QRPen::WatererLitres : MealsLeft() / QRPen::TroughMeals;
	const uint8 Now = uint8(FMath::Clamp(Share > 0.0 ? FMath::CeilToInt32(Share * 100.0) : 0, 0, 100));
	if (Now == Fill) return;
	Fill = Now;
	OnRep_Fill();
}


void AQRPenPiece::Spill()
{
	if (HasAuthority()) AQRDefencePiece::Scatter(Stock, GetActorLocation() + FVector(0, 0, 60));
}


FString AQRPenPiece::RemovalWarning() const
{
	if (IsPen() && Heads > 0) return TEXT("The animals in it will stand in the open");
	return Stock && !Stock->Items.IsEmpty() ? FString(TEXT("What is in it is left on the ground")) : FString();
}


void AQRPenPiece::Capture(FQRPenSaveData& Out) const
{
	Out.Filth = float(Filth);
	Out.Sickening = float(Sickening);
	Out.Litres = float(Litres);
	Out.Eaten = float(Eaten);
	Out.bBroken = bBroken;
	Out.bOpen = bOpen;
	Out.Courting.Reset();
	for (const double Share : Courting) Out.Courting.Add(float(Share));
}


void AQRPenPiece::Restore(const FQRPenSaveData& In)
{
	Filth = FMath::Clamp(double(In.Filth), 0.0, 1.0);
	Sickening = FMath::Clamp(double(In.Sickening), 0.0, 1.0);
	Litres = FMath::Clamp(double(In.Litres), 0.0, QRPen::WatererLitres);
	Eaten = FMath::Max(0.0, double(In.Eaten));
	bBroken = In.bBroken;
	bOpen = In.bOpen || In.bBroken;
	for (int32 I = 0; I < QRPen::BeastCount; ++I)
		Courting[I] = In.Courting.IsValidIndex(I) ? FMath::Max(0.0, double(In.Courting[I])) : 0.0;
	RefreshGate();
	NoteFill();
}


// ── F ────────────────────────────────────────────────────────────────

FString AQRPenPiece::StateLine() const
{
	const QRPen::EPiece What = GetKind();
	const FString Name = PrettyName().ToString();
	if (What == QRPen::EPiece::Trough) return FString::Printf(TEXT("%s %d%% full"), *Name, Fill);
	if (What == QRPen::EPiece::Waterer) return FString::Printf(TEXT("%s %d of %d L"), *Name,
		FMath::RoundToInt(Fill * QRPen::WatererLitres / 100.0), FMath::RoundToInt(QRPen::WatererLitres));
	if (What == QRPen::EPiece::Pit) return Name + TEXT(": keeps the pens within 60 m cleaner");
	if (What == QRPen::EPiece::Chute) return Name + TEXT(": animals led through it come in calmer");
	FString Out = Heads == 0 ? Name + TEXT(": empty") : FString::Printf(TEXT("%s: %d animal%s, %d of %d places"), *Name,
		Heads, Heads == 1 ? TEXT("") : TEXT("s"), PlacesTaken, QRPen::Places(What));
	if (Dirt >= 75) Out += TEXT(", foul");
	else if (Dirt >= 40) Out += TEXT(", dirty");
	const QRPen::EWorry Worst = QRPen::EWorry(Worry);
	if (Worst != QRPen::EWorry::None && Worst != QRPen::EWorry::Dirty && Worst != QRPen::EWorry::Open && Worst != QRPen::EWorry::Broken)
		Out += FString::Printf(TEXT(", %s %s"), Heads == 1 ? TEXT("it is") : TEXT("one is"), ANSI_TO_TCHAR(QRPen::Said(Worst)));
	return Out;
}


bool AQRPenPiece::CanInteract_Implementation(AQRCharacter* By) const
{
	if (!By) return false;
	if (IsPen()) return (By->bIsCrouched && Dirt >= 10) || NearGate(*By);
	if (GetKind() == QRPen::EPiece::Waterer)
	{
		const UQRItemInstance* Held = QRPenLocal::HeldBy(By);
		return Held && Held->LiquidML > 0;
	}
	return GetKind() == QRPen::EPiece::Trough;
}


FText AQRPenPiece::GetInteractPrompt_Implementation(AQRCharacter* By) const
{
	const FString State = StateLine();
	if (!By || !CanInteract_Implementation(By)) return FText::FromString(State);
	const TCHAR* Verb = TEXT("Pour water in");
	if (IsPen())
		Verb = By->bIsCrouched && Dirt >= 10 ? TEXT("Muck out") : bBroken ? TEXT("Mend the gate with 2 planks")
			: bOpen ? TEXT("Shut the gate") : TEXT("Open the gate");
	else if (GetKind() == QRPen::EPiece::Trough)
		Verb = By->bIsCrouched ? TEXT("Take fodder out") : TEXT("Put fodder in");
	return FText::FromString(FString::Printf(TEXT("%s  (%s)"), Verb, *State));
}


void AQRPenPiece::Interact_Implementation(AQRCharacter* By)
{
	if (!HasAuthority() || !By || !By->Inventory || !CanInteract_Implementation(By) || !GetWorld()) return;
	auto Say = [By](const FString& Line, EQRNote Note) { By->NotifyHUD(FText::FromString(Line), Note); };
	if (IsPen())
	{
		if (AwayFrom(By->GetActorLocation()) > 600.0) return;
		if (By->bIsCrouched && Dirt >= 10)
		{
			const double Now = GetWorld()->GetTimeSeconds();
			if (Now - MuckedAt < 1.5) return;
			MuckedAt = Now;
			Muck();
			Say(Filth < 0.08 ? TEXT("Clean.") : TEXT("You fork out some of the dirt."), EQRNote::Good);
			return;
		}
		if (bBroken)
		{
			if (Mend(By->Inventory)) Say(TEXT("The gate hangs again. Shut it when they are in."), EQRNote::Good);
			else Say(TEXT("It takes two planks."), EQRNote::Refused);
			return;
		}
		if (!SetGate(!bOpen)) Say(TEXT("Something stands in the gateway."), EQRNote::Refused);
		return;
	}
	if (FVector::DistSquared(By->GetActorLocation(), GetActorLocation()) > FMath::Square(600.0)) return;
	UQRItemInstance* Held = QRPenLocal::HeldBy(By);
	if (GetKind() == QRPen::EPiece::Waterer)
	{
		if (!Held || Held->LiquidML <= 0) return;
		if (Litres >= QRPen::WatererLitres - 0.1) { Say(TEXT("It is full."), EQRNote::Refused); return; }
		const int32 Went = FMath::Min(Held->LiquidML, FMath::CeilToInt32((QRPen::WatererLitres - Litres) * 1000.0));
		Pour(Went * 0.001);
		Held->LiquidML -= Went;
		By->Inventory->OnInventoryChanged.Broadcast();
		Say(FString::Printf(TEXT("Poured in %.1f L."), Went * 0.001), EQRNote::Good);
		return;
	}
	if (By->bIsCrouched)
	{
		UQRItemInstance* Out = Stock->Items.Num() > 0 ? Stock->Items[0].Get() : nullptr;
		if (!Out || !Out->IsValid()) { Say(TEXT("There is nothing in it."), EQRNote::Refused); return; }
		const FString Name = FQRItemCatalog::DisplayNameOf(Out->Definition->ItemId).ToString();
		const int32 Moved = Stock->TransferStackTo(By->Inventory, Out);
		if (Stock->Items.IsEmpty()) Eaten = 0.0;
		NoteFill();
		if (Moved > 0) Say(FString::Printf(TEXT("+%d %s"), Moved, *Name), EQRNote::PickedUp);
		else Say(TEXT("Your pack has no room for that."), EQRNote::Refused);
		return;
	}
	const int32 Kind = QRPenLocal::Fodder(Held);
	if (Kind >= 0)
	{
		const int32 Room = FMath::FloorToInt((QRPen::TroughMeals - MealsLeft()) / QRPen::Fodders[Kind].Meals);
		const FString Name = FQRItemCatalog::DisplayNameOf(Held->Definition->ItemId).ToString();
		const int32 Moved = Room > 0 ? By->Inventory->TransferStackTo(Stock, Held, FMath::Min(Room, Held->Quantity)) : 0;
		NoteFill();
		if (Moved > 0) Say(FString::Printf(TEXT("Put in %d %s."), Moved, *Name), EQRNote::Good);
		else Say(TEXT("It is full."), EQRNote::Refused);
		return;
	}
	int32 Trips = 0;
	while (Trips < 12 && TopUp(true)) ++Trips;
	if (Trips > 0) Say(TEXT("Filled up from the depots."), EQRNote::Good);
	else if (MealsLeft() > QRPen::TroughMeals - 1.0) Say(TEXT("It is full."), EQRNote::Plain);
	else Say(TEXT("Fodder is reed fibre, fibre bundles, tubers, potatoes, aroma pods or a grain sack."), EQRNote::Plain);
}
