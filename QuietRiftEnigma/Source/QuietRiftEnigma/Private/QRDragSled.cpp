#include "QRDragSled.h"
#include "QRCharacter.h"
#include "QRColonyActorIndex.h"
#include "QRColonyBoardComponent.h"
#include "QRDepotActor.h"
#include "QRHarvestableBase.h"
#include "QRInventoryComponent.h"
#include "QRItemCatalog.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMountHusbandryComponent.h"
#include "QRNPCColonist.h"
#include "QRWildlifeBase.h"
#include "QRSaveSnapshotLibrary.h"
#include "QRSaveTypes.h"
#include "QRSledRules.h"
#include "QRSurvivalComponent.h"
#include "QRWorldItem.h"
#include "CollisionQueryParams.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

namespace QRSledActor
{
	// Every sled in play. A listen host and an editor guest share the process,
	// so whoever asks compares pawns or worlds, never "the" sled.
	static TArray<TWeakObjectPtr<AQRDragSled>> InPlay;

	// The two models in their own space, cm: X forward, the origin in the
	// middle of the box. Measured on the FBX files.
	struct FModel
	{
		const TCHAR* Path;
		double HalfLength;    // another import size is scaled to this one
		FVector Drag;         // touches the ground: the rules' dragging point
		double LineDeg;       // slope of the line from the last runner to the first
		double MiddleCm;      // from Drag forward to the middle of the body
		FVector Eye;          // where the rope is tied
		FVector Bed;          // middle of the load's bed, on its surface
		double BedDeg, BedLength, BedWidth;
		FVector TouchHalf;    // half the box the crosshair finds
	};
	static const FModel& ModelOf(const QRSled::FKind& Kind)
	{
		static const FModel Poles = {TEXT("/Game/Meshes/Handheld/SM_EQP_TRAVOIS.SM_EQP_TRAVOIS"),
			130.6, FVector(-105.0, 0.0, -32.3), 14.8, 110.0, FVector(122.0, 0.0, 30.0),
			FVector(-60.0, 0.0, -22.4), 12.4, 90.0, 74.0, FVector(120.0, 50.0, 34.0)};
		static const FModel Boards = {TEXT("/Game/Meshes/Handheld/SM_EQP_DRAG_SLED.SM_EQP_DRAG_SLED"),
			80.3, FVector(-32.0, 0.0, -13.7), 0.0, 30.0, FVector(80.0, 0.0, -7.0),
			FVector(-32.0, 0.0, -12.0), 0.0, 97.0, 60.0, FVector(82.0, 34.0, 24.0)};
		// The sled's boards, larger, on two wheels, until there is a cart.
		static const FModel Cart = {TEXT("/Game/Meshes/Handheld/SM_EQP_DRAG_SLED.SM_EQP_DRAG_SLED"),
			105.0, FVector(-10.0, 0.0, -50.0), 17.1, 10.0, FVector(104.0, 0.0, -9.0),
			FVector(-20.0, 0.0, -15.7), 0.0, 127.0, 78.0, FVector(108.0, 46.0, 48.0)};
		return Kind.RearCm > 0.0f ? Boards : Kind.CarryCm > 60.0f ? Poles : Cart;
	}
	static const QRSled::FKind* KindOf(FName Id)
	{
		return Id.IsNone() ? nullptr : QRSled::Find(TCHAR_TO_ANSI(*Id.ToString()));
	}

	// The panel closes itself at 4.5 m; the rest is a guest's lag.
	constexpr double ReachCm = 600.0;
	constexpr double LooseCm = 400.0;    // "what lies around"
	constexpr double DepotCm = 800.0;    // a depot this near can be filled straight from the sled

	// The ball that feels for trees and walls (FKind::BallCm): low enough for a
	// trunk, high enough to pass over a kerb or a stone.
	constexpr double BallUpCm = 45.0;

	// What stops a sled is the world, not people or animals.
	static FCollisionResponseParams WorldOnly()
	{
		FCollisionResponseParams Only;
		Only.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
		Only.CollisionResponse.SetResponse(ECC_PhysicsBody, ECR_Ignore);
		return Only;
	}
	static bool GroundAt(const UWorld* World, const AActor* Self, const FVector& Point, double Above, double Below, double& OutZ)
	{
		FHitResult Hit;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(QRSledGround), /*bTraceComplex*/ false, Self);
		if (!World || !World->LineTraceSingleByChannel(Hit, Point + FVector(0.0, 0.0, Above), Point - FVector(0.0, 0.0, Below),
			ECC_Pawn, Query, WorldOnly()) || Hit.bStartPenetrating) return false;
		OutZ = Hit.ImpactPoint.Z;
		return true;
	}
	static bool Bump(const UWorld* World, const AActor* Self, const FVector& From, const FVector& To, float BallCm, FHitResult& Hit)
	{
		const FVector Up(0.0, 0.0, BallUpCm);
		FCollisionQueryParams Query(SCENE_QUERY_STAT(QRSledBump), /*bTraceComplex*/ false, Self);
		return World && World->SweepSingleByChannel(Hit, From + Up, To + Up, FQuat::Identity, ECC_Pawn,
			FCollisionShape::MakeSphere(BallCm), Query, WorldOnly());
	}

	// Stacks that are the same thing all through: no wear, nothing inside.
	static bool Plain(const UQRItemInstance* Item)
	{
		return Item->Definition->MaxDurability <= 0.0f && Item->Definition->LiquidCapacityML <= 0;
	}
	static FString NameOf(FName Id) { return FQRItemCatalog::DisplayNameOf(Id).ToString(); }

	// One line per kind of plain goods, one per anything with a state of its own.
	static void Group(const UQRInventoryComponent* Inv, TArray<TPair<UQRItemInstance*, int32>>& Out)
	{
		if (!Inv) return;
		for (UQRItemInstance* Item : Inv->GetLooseGoods())   // a log in the arms counts
		{
			TPair<UQRItemInstance*, int32>* Same = !Plain(Item) ? nullptr : Out.FindByPredicate(
				[Item](const TPair<UQRItemInstance*, int32>& Row) { return Row.Key->Definition == Item->Definition; });
			if (Same) Same->Value += Item->Quantity;
			else Out.Emplace(Item, Item->Quantity);
		}
	}

	// Logs, stone and planks have no model of their own yet; borrowed ones
	// stand in, cut to the size of the bed below.
	static UStaticMesh* MeshOf(FName Id, int32 Which)
	{
		const FString Name = Id.ToString();
		FString Path;
		if (Name.Contains(TEXT("_LOG")))
			Path = FString::Printf(TEXT("/Game/WoodenProps/StaticMeshes/SingleParts/SingleLog%d.SingleLog%d"), 1 + Which % 2, 1 + Which % 2);
		else if (Name.Contains(TEXT("_STONE_")) || Name.EndsWith(TEXT("_ORE")))
			Path = FString::Printf(TEXT("/Game/ScifiJungle/Models/Nature/Rocks/SM_Medium_Rock_%d.SM_Medium_Rock_%d"), 1 + Which % 9, 1 + Which % 9);
		UStaticMesh* Found = Path.IsEmpty() ? nullptr : LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (Found) return Found;
		if (const UQRItemDefinition* Def = UQRItemDefinition::FindById(Id)) Found = Def->WorldMesh.LoadSynchronous();
		if (!Found) Path = FQRItemCatalog::PreferredMeshPath(Id);
		if (!Found && !Path.IsEmpty()) Found = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Found) Found = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Meshes/Handheld/SM_MAT_RAW_HIDE.SM_MAT_RAW_HIDE"),
			nullptr, LOAD_NoWarn | LOAD_Quiet);
		return Found;
	}
}

// ── The thing itself ─────────────────────────────────────────────

AQRDragSled::AQRDragSled()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	PrimaryActorTick.TickGroup = TG_PostPhysics;   // after the puller has moved
	bReplicates = true;
	SetReplicatingMovement(false);

	Middle = CreateDefaultSubobject<USceneComponent>(TEXT("Middle"));
	SetRootComponent(Middle);
	Body = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
	Body->SetupAttachment(Middle);

	auto Look = [](UStaticMeshComponent* Part, USceneComponent* On)
	{
		Part->SetupAttachment(On);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
	};
	Frame = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Frame"));
	Look(Frame, Body);
	Rope = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Rope"));
	Look(Rope, Middle);
	Rope->SetVisibility(false);
	Rope->SetCastShadow(false);
	for (int32 I = 0; I < QRSled::Pieces; ++I)
	{
		UStaticMeshComponent* Piece = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Cargo%d"), I));
		Look(Piece, Body);
		Piece->SetVisibility(false);
		Cargo.Add(Piece);
	}

	for (int32 I = 0; I < 2; ++I)
	{
		UStaticMeshComponent* Wheel = CreateDefaultSubobject<UStaticMeshComponent>(I ? TEXT("WheelRight") : TEXT("WheelLeft"));
		Look(Wheel, Body);
		Wheel->SetVisibility(false);
		Wheels.Add(Wheel);
	}

	Touch = CreateDefaultSubobject<UBoxComponent>(TEXT("Touch"));
	Touch->SetupAttachment(Middle);
	Touch->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Touch->SetCollisionResponseToAllChannels(ECR_Ignore);
	// Only the F trace finds it. On Visibility a shot, a vault, the build ghost
	// and a dropped item would meet a solid box where nothing solid stands.
	Touch->SetCollisionResponseToChannel(AQRHarvestableBase::InteractTraceChannel, ECR_Block);
	Touch->SetGenerateOverlapEvents(false);
	Touch->SetCanEverAffectNavigation(false);

	Storage = CreateDefaultSubobject<UQRInventoryComponent>(TEXT("Storage"));
}

void AQRDragSled::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRDragSled, ItemId);
	DOREPLIFETIME(AQRDragSled, Puller);
	DOREPLIFETIME(AQRDragSled, Team);
	DOREPLIFETIME(AQRDragSled, Rest);
}

void AQRDragSled::BeginPlay()
{
	Super::BeginPlay();
	QRSledActor::InPlay.AddUnique(this);
	ApplyLook();
	Storage->OnInventoryChanged.AddUniqueDynamic(this, &AQRDragSled::ShowLoad);
	if (HasAuthority())
	{
		Rest.At = DragPoint();
		Rest.Yaw = float(GetActorRotation().Yaw);
	}
	OnRep_Puller();
	FindGround();
}

void AQRDragSled::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	QRSledActor::InPlay.RemoveAll([this](const TWeakObjectPtr<AQRDragSled>& Entry) { return !Entry.IsValid() || Entry.Get() == this; });
	GetWorldTimerManager().ClearTimer(GroundTimer);
	Super::EndPlay(EndPlayReason);
}

// After loading, the land under it may arrive later than the sled.
void AQRDragSled::FindGround()
{
	if (!Kind) return;
	bLaid = false;
	Lie(DragPoint(), GetActorRotation().Yaw, 0.0f);
	if (!bOnGround && ++GroundTries < 30)
		GetWorldTimerManager().SetTimer(GroundTimer, this, &AQRDragSled::FindGround, 2.0f, false);
}

void AQRDragSled::OnRep_ItemId()
{
	if (HasActorBegunPlay()) ApplyLook();
}

void AQRDragSled::ApplyLook()
{
	Kind = QRSledActor::KindOf(ItemId);
	if (!Kind) return;
	const QRSledActor::FModel& Model = QRSledActor::ModelOf(*Kind);

	// An open bed: weight and the number of stacks are its limits, not litres.
	Storage->MaxSlots = Storage->BaseSlots = Kind->Stacks;
	Storage->InventoryGridW = 8;
	Storage->InventoryGridH = FMath::DivideAndRoundUp(Kind->Stacks, 8);
	Storage->MaxCarryWeightKg = Storage->BaseCarryWeightKg = Kind->CapacityKg;
	Storage->MaxVolumeLiters = Storage->BaseVolumeLiters = 1000.0f;

	Touch->SetBoxExtent(Model.TouchHalf);
	Touch->SetRelativeLocation(FVector(0.0, 0.0, Model.TouchHalf.Z));
	if (GetNetMode() == NM_DedicatedServer) return;

	const UQRItemDefinition* Def = UQRItemDefinition::FindById(ItemId);
	UStaticMesh* Shape = Def ? Def->WorldMesh.LoadSynchronous() : nullptr;
	if (!Shape) Shape = LoadObject<UStaticMesh>(nullptr, Model.Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (Shape)
	{
		Frame->SetStaticMesh(Shape);
		const double Half = Shape->GetBounds().BoxExtent.X;
		Frame->SetRelativeScale3D(FVector(Half > 1.0 ? Model.HalfLength / Half : 1.0));
	}
	if (UStaticMesh* Line = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")))
	{
		Rope->SetStaticMesh(Line);
		UMaterialInterface* Skin = Frame->GetMaterial(0);
		if (Skin) Rope->SetMaterial(0, Skin);
		if (Kind->Climb > 0.0f)
			for (int32 I = 0; I < Wheels.Num(); ++I)
			{
				// 80 cm high, 7 wide, on the axle that drags.
				Wheels[I]->SetStaticMesh(Line);
				Wheels[I]->SetRelativeLocationAndRotation(FVector(Model.Drag.X, (I ? 1.0 : -1.0) * double(Kind->HalfWidthCm), Model.Drag.Z + 40.0),
					FRotator(0.0, 0.0, 90.0));
				Wheels[I]->SetRelativeScale3D(FVector(0.8, 0.8, 0.07));
				if (Skin) Wheels[I]->SetMaterial(0, Skin);
				Wheels[I]->SetVisibility(true);
			}
	}
	ShowLoad();
}

float AQRDragSled::Share() const
{
	return Kind ? QRSled::ShareOf(Storage->GetCurrentWeightKg(), Kind->CapacityKg) : 0.0f;
}

// Up to six pieces for what is on it, more the heavier it is. The kinds that
// weigh most are the ones you see.
void AQRDragSled::ShowLoad()
{
	if (!Kind || GetNetMode() == NM_DedicatedServer) return;
	TMap<FName, float> Weights;
	float Total = 0.0f;
	for (const UQRItemInstance* Item : Storage->Items)
	{
		if (!Item || !Item->IsValid()) continue;
		const float Kg = FMath::Max(Item->Definition->MassKg, 0.01f) * float(Item->Quantity);
		Weights.FindOrAdd(Item->Definition->ItemId) += Kg;
		Total += Kg;
	}
	Weights.ValueSort([](float A, float B) { return A > B; });
	TArray<FName> Want;
	const int32 Count = QRSled::Shown(Share());
	for (int32 I = 0; I < Count; ++I)
	{
		// The kind that covers this part of the load.
		float Left = Total * (float(I) + 0.5f) / float(Count);
		FName Id;
		for (const TPair<FName, float>& Entry : Weights)
		{
			Id = Entry.Key;
			if ((Left -= Entry.Value) <= 0.0f) break;
		}
		Want.Add(Id);
	}
	if (Want == ShownLoad) return;
	ShownLoad = Want;

	const QRSledActor::FModel& Model = QRSledActor::ModelOf(*Kind);
	const FQuat Bed = FRotator(Model.BedDeg, 0.0, 0.0).Quaternion();
	const double Third = Model.BedWidth / 3.0;
	double Floor = 0.0, Top = 0.0;
	int32 Layer = 0;
	for (int32 I = 0; I < Cargo.Num(); ++I)
	{
		UStaticMesh* Shape = Want.IsValidIndex(I) ? QRSledActor::MeshOf(Want[I], I) : nullptr;
		Cargo[I]->SetStaticMesh(Shape);
		Cargo[I]->SetVisibility(Shape != nullptr);
		if (!Shape) continue;
		const QRSled::FSpot Spot = QRSled::SpotOf(I);
		if (Spot.Layer != Layer)
		{
			Layer = Spot.Layer;
			Floor = Top * 0.8;   // the next row sinks between the ones below
		}
		// Its longest side along the bed, no wider than a third of it.
		const FVector Size = Shape->GetBoundingBox().GetSize();
		FRotator Turn(0.0, double((I * 7) % 5 - 2) * 2.5, 0.0);
		if (Size.Z > Size.X && Size.Z > Size.Y) Turn.Pitch = 90.0;
		else if (Size.Y > Size.X) Turn.Yaw += 90.0;
		const double Long = FMath::Max(Size.GetMax(), 1.0);
		const double Wide = FMath::Max(Size.X + Size.Y + Size.Z - Size.GetMax() - Size.GetMin(), 1.0);
		const double Scale = FMath::Min3(1.0, Model.BedLength * 1.4 / Long, Third * 1.25 / Wide);
		const FBox Lying = Shape->GetBoundingBox().TransformBy(FTransform(Turn, FVector::ZeroVector, FVector(Scale)));
		const FVector At(double((I * 5) % 3 - 1) * 4.0, double(Spot.Side) * Third, Floor);
		const FVector Foot(Lying.GetCenter().X, Lying.GetCenter().Y, Lying.Min.Z);
		Cargo[I]->SetRelativeTransform(FTransform(Bed * Turn.Quaternion(), Model.Bed + Bed.RotateVector(At - Foot), FVector(Scale)));
		Top = FMath::Max(Top, Floor + Lying.GetSize().Z);
	}
}

// ── On the ground ────────────────────────────────────────────────

FVector AQRDragSled::DragPoint() const
{
	return Kind ? GetActorLocation() - GetActorForwardVector() * QRSledActor::ModelOf(*Kind).MiddleCm : GetActorLocation();
}

// Lays the body on what is under its runners, front end up while it is
// carried, and moves the actor there.
void AQRDragSled::Lie(const FVector& Drag, double YawDeg, float DeltaTime)
{
	const QRSledActor::FModel& Model = QRSledActor::ModelOf(*Kind);
	const FVector Ahead = FRotator(0.0, YawDeg, 0.0).Vector();
	const FVector Across(-Ahead.Y, Ahead.X, 0.0);

	double Here = Drag.Z;
	bOnGround = QRSledActor::GroundAt(GetWorld(), this, Drag, 60.0, 2000.0, Here);
	const AActor* Holder = Tug();
	if (Holder)
	{
		// It cut a corner and slid in under the floor its puller walks on: up again.
		const double Feet = Holder->GetActorLocation().Z - Holder->GetSimpleCollisionHalfHeight();
		double Floor = Here;
		if (Feet - Here > 100.0 && QRSledActor::GroundAt(GetWorld(), this, FVector(Drag.X, Drag.Y, Feet), 60.0, 60.0, Floor))
		{
			Here = Floor;
			bOnGround = true;
		}
	}
	const FVector Base(Drag.X, Drag.Y, Here);
	auto Under = [this, &Base, Here](const FVector& Offset)
	{
		// As far up and down as a steep slope takes it over this distance.
		const double Room = 40.0 + 0.8 * Offset.Size2D();
		double Z = Here;
		QRSledActor::GroundAt(GetWorld(), this, Base + Offset, Room, Room, Z);
		return Z;
	};
	const double Back = double(Kind->RearCm), Run = Back + double(Kind->ForeCm);
	const double Rear = Back > 0.0 ? Under(Ahead * -Back) : Here;
	const double Fore = Under(Ahead * double(Kind->ForeCm)) + (Holder ? double(Kind->CarryCm) : 0.0);
	const double Side = double(Kind->HalfWidthCm);
	const double Right = Under(Across * Side), Left = Under(Across * -Side);

	const double WantSlope = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(Fore - Rear, Run)), -40.0, 40.0);
	const double WantBank = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(Left - Right, 2.0 * Side)), -30.0, 30.0);
	// Over a hump it rides on its middle.
	const double WantHeight = FMath::Max(Here, Rear + (Fore - Rear) * Back / Run);

	const double Ease = bLaid && DeltaTime > 0.0f ? 1.0 - FMath::Exp(-12.0 * double(DeltaTime)) : 1.0;
	bLaid = true;
	Height += (WantHeight - Height) * Ease;
	SlopeDeg += (WantSlope - SlopeDeg) * Ease;
	BankDeg += (WantBank - BankDeg) * Ease;
	bSettled = FMath::Abs(WantHeight - Height) < 0.2 && FMath::Abs(WantSlope - SlopeDeg) < 0.1
		&& FMath::Abs(WantBank - BankDeg) < 0.1;

	SetActorLocationAndRotation(FVector(Drag.X, Drag.Y, Height) + Ahead * Model.MiddleCm, FRotator(0.0, YawDeg, 0.0),
		/*bSweep*/ false, nullptr, ETeleportType::TeleportPhysics);
	const FQuat Tilt = FRotator(SlopeDeg - Model.LineDeg, 0.0, BankDeg).Quaternion();
	Body->SetRelativeLocationAndRotation(FVector(-Model.MiddleCm, 0.0, 0.0) - Tilt.RotateVector(Model.Drag), Tilt);
}

// Slides along what it touches.
FVector AQRDragSled::PastWalls(const FVector& Drag, FVector Step) const
{
	FVector Done = FVector::ZeroVector;
	for (int32 Try = 0; Try < 2 && Step.SizeSquared2D() > 0.01; ++Try)
	{
		FHitResult Hit;
		if (!QRSledActor::Bump(GetWorld(), this, Drag + Done, Drag + Done + Step, Kind->BallCm, Hit) || Hit.bStartPenetrating) return Done + Step;
		const FVector Went = Step * FMath::Max(0.0, double(Hit.Time) - 0.02);
		const FVector Wall = Hit.ImpactNormal.GetSafeNormal2D();
		Done += Went;
		Step -= Went;
		Step -= Wall * FMath::Min(0.0, FVector::DotProduct(Step, Wall));
	}
	return Done;
}

void AQRDragSled::Trail(const AActor* Person, FVector& Drag, double& YawDeg, float DeltaTime)
{
	const FVector Hand = Person->GetActorLocation();
	const QRSled::FPoint To{Hand.X, Hand.Y};
	const QRSled::FTrail Was{{Drag.X, Drag.Y}, FMath::DegreesToRadians(YawDeg)};
	QRSled::FKind Line = *Kind;
	Line.RopeCm += float(RopeAdd());
	Extra = FMath::Clamp(QRSled::Strain(Was, To, Line), 0.0, Extra);
	Line.RopeCm += float(Extra);
	const QRSled::FTrail Now = QRSled::Follow(Was, To, Line, double(DeltaTime));
	FVector Step(Now.At.X - Was.At.X, Now.At.Y - Was.At.Y, 0.0);
	if (QRSled::Strain(Was, To, Line) < QRSled::SnagCm) Step = PastWalls(Drag, Step);
	Drag += Step;
	YawDeg = FMath::RadiansToDegrees(Now.Yaw);
}

void AQRDragSled::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!Kind)
	{
		SetActorTickEnabled(false);
		return;
	}
	FVector Drag = DragPoint();
	double YawDeg = GetActorRotation().Yaw;
	if (HasAuthority() && bPulled && !(Team ? CanDraw(Team) : CanHold(Puller))) LetGo();
	const AActor* Person = Tug();
	bool bThere = true;
	if (Person) Trail(Person, Drag, YawDeg, DeltaTime);
	else if (!HasAuthority())
	{
		// Let go, or pulled by someone this machine cannot see: ease to where
		// the host says it lies.
		const double Ease = 1.0 - FMath::Exp(-10.0 * double(DeltaTime));
		Drag += (Rest.At - Drag) * Ease;
		YawDeg += FRotator::NormalizeAxis(double(Rest.Yaw) - YawDeg) * Ease;
		bThere = FVector::DistSquared2D(Drag, Rest.At) < 1.0;
	}
	Lie(Drag, YawDeg, DeltaTime);
	DrawRope();

	const double Now = GetWorld()->GetTimeSeconds();
	if (HasAuthority() && Person && Now >= NextCheckAt)
	{
		NextCheckAt = Now + 1.0;
		Rest.At = DragPoint();
		Rest.Yaw = float(YawDeg);
	}
	if (!Person && bThere && bSettled) SetActorTickEnabled(false);
}

void AQRDragSled::OnRep_Rest()
{
	if (!HasActorBegunPlay() || !Kind) return;
	// The guest's own pawn runs a little ahead of the host's, so some distance
	// is normal while it is pulled.
	if (Tug() && FVector::DistSquared(DragPoint(), Rest.At) > FMath::Square(300.0))
	{
		bLaid = false;
		Lie(Rest.At, double(Rest.Yaw), 0.0f);
	}
	SetActorTickEnabled(true);
}

void AQRDragSled::DrawRope()
{
	const AActor* Holder = Tug();
	const bool bShow = Holder && GetNetMode() != NM_DedicatedServer && Rope->GetStaticMesh();
	Rope->SetVisibility(bShow);
	if (!bShow) return;
	const FVector From = Body->GetComponentTransform().TransformPosition(QRSledActor::ModelOf(*Kind).Eye);
	const FVector To = Holder->GetActorLocation() - Holder->GetActorForwardVector() * (14.0 + 0.8 * RopeAdd()) + FVector(0.0, 0.0, 6.0);
	const FVector Line = To - From;
	const double Long = FMath::Max(Line.Size(), 1.0);
	Rope->SetWorldLocationAndRotation((From + To) * 0.5, FRotationMatrix::MakeFromZ(Line / Long).ToQuat());
	Rope->SetWorldScale3D(FVector(0.022, 0.022, Long / 100.0));   // the engine's cylinder is 100 cm
}

// ── The rope ─────────────────────────────────────────────────────

AQRDragSled* AQRDragSled::DraggedBy(const AActor* Person)
{
	if (!Person) return nullptr;
	for (const TWeakObjectPtr<AQRDragSled>& Entry : QRSledActor::InPlay)
	{
		AQRDragSled* Sled = Entry.Get();
		if (Sled && (Sled->Puller.Get() == Person || Sled->Team.Get() == Person)) return Sled;
	}
	return nullptr;
}

float AQRDragSled::PaceFor(const AActor* Person, float PackPace)
{
	const AQRDragSled* Sled = DraggedBy(Person);
	if (!Sled || !Sled->Kind) return PackPace;
	// On the level its poles or shafts are what stands at an angle, not the ground.
	const float Slope = float(Sled->SlopeDeg - (Sled->Kind->CarryCm > 0.0f
		? FMath::RadiansToDegrees(FMath::Atan2(double(Sled->Kind->CarryCm), double(Sled->Kind->ForeCm))) : 0.0));
	if (const UQRMountHusbandryComponent* Care = Person->FindComponentByClass<UQRMountHusbandryComponent>())
		return PackPace * QRSled::TeamPace(*Sled->Kind, Sled->Storage->GetCurrentWeightKg(), QRSled::PullsKg(Care->Beast()), Slope);
	return QRSled::Pace(PackPace, QRSled::Drag(*Sled->Kind, Sled->Share(), Slope));
}

bool AQRDragSled::HandleInteractKey(AQRCharacter* Person, const AActor* Prompted)
{
	AQRDragSled* Sled = DraggedBy(Person);
	if (!Sled || Sled->Puller.Get() != Person || (Prompted && !Prompted->IsA<AQRDragSled>())) return false;
	if (Sled->HasAuthority()) Sled->LetGo();
	else Sled->Server_LetGo();
	return true;
}

void AQRDragSled::Server_LetGo_Implementation()
{
	LetGo();
}

AActor* AQRDragSled::Tug() const
{
	return IsValid(Puller) ? static_cast<AActor*>(Puller.Get()) : IsValid(Team) ? Team.Get() : nullptr;
}

// From the middle of a broad animal to its tail.
double AQRDragSled::RopeAdd() const
{
	return IsValid(Team) && !Team->IsA<AQRNPCColonist>() ? double(Team->GetSimpleCollisionRadius()) + 40.0 : 0.0;
}

bool AQRDragSled::CanDraw(const AActor* Who) const
{
	if (!IsValid(Who) || !Kind) return false;
	if (const AQRNPCColonist* Person = Cast<AQRNPCColonist>(Who))
	{
		if (Person->IsColonistDead() || Person->bAway) return false;
	}
	else
	{
		const AQRWildlifeBase* Animal = Cast<AQRWildlifeBase>(Who);
		const UQRMountHusbandryComponent* Care = Animal ? Animal->FindComponentByClass<UQRMountHusbandryComponent>() : nullptr;
		if (!Care || Animal->IsDead() || Animal->bJuvenile || !Care->bIsTamed || Care->bPenned || Care->bPanicking
			|| Care->Wears(QRPen::EPlace::Back) != QRPen::EGear::Harness || QRSled::PullsKg(Care->Beast()) <= 0.0f) return false;
	}
	const FVector Hand = Who->GetActorLocation(), Drag = DragPoint();
	return FMath::Abs(Hand.Z - Drag.Z) < QRSled::LostCm && !QRSled::Lost(
		{{Drag.X, Drag.Y}, FMath::DegreesToRadians(GetActorRotation().Yaw)}, {Hand.X, Hand.Y}, *Kind);
}

bool AQRDragSled::Hitch(AActor* To)
{
	if (!HasAuthority() || Tug() || DraggedBy(To) || !CanDraw(To)) return false;
	Team = To;
	OnRep_Puller();
	ForceNetUpdate();
	return true;
}

float AQRDragSled::CapacityKg() const { return Kind ? Kind->CapacityKg : 0.0f; }

void AQRDragSled::SetGone(bool bNow)
{
	if (!HasAuthority() || IsHidden() == bNow) return;
	if (bNow) LetGo();
	SetActorHiddenInGame(bNow);
	SetActorEnableCollision(!bNow);
	ForceNetUpdate();
}

void AQRDragSled::CarryTo(const FVector& At, double YawDeg)
{
	if (!HasAuthority() || !Kind) return;
	bLaid = false;
	Lie(At, YawDeg, 0.0f);
	Rest.At = DragPoint();
	Rest.Yaw = float(YawDeg);
	ForceNetUpdate();
}

TArray<AQRDragSled*> AQRDragSled::All(const UWorld* World)
{
	TArray<AQRDragSled*> Out;
	for (const TWeakObjectPtr<AQRDragSled>& Entry : QRSledActor::InPlay)
		if (Entry.IsValid() && Entry->GetWorld() == World) Out.Add(Entry.Get());
	return Out;
}

bool AQRDragSled::CanHold(const AQRCharacter* Person) const
{
	if (!IsValid(Person) || !Kind || (Person->Survival && Person->Survival->bIsDead)
		|| UQRMountHusbandryComponent::RiddenBy(Person)) return false;
	const FVector Hand = Person->GetActorLocation();
	const FVector Drag = DragPoint();
	return FMath::Abs(Hand.Z - Drag.Z) < QRSled::LostCm && !QRSled::Lost(
		{{Drag.X, Drag.Y}, FMath::DegreesToRadians(GetActorRotation().Yaw)}, {Hand.X, Hand.Y}, *Kind);
}

void AQRDragSled::TakeRope(AQRCharacter* Person)
{
	if (!HasAuthority() || Team || !CanHold(Person) || DraggedBy(Person)) return;
	Puller = Person;
	SetOwner(Person->GetController());   // their machine may now ask to let go
	OnRep_Puller();
	ForceNetUpdate();
	Person->NotifyHUD(FText::FromString(FString::Printf(TEXT("You take the rope of the %s. F lets go."), *Title().ToString())));
}

void AQRDragSled::LetGo()
{
	if (!HasAuthority() || !bPulled) return;
	Puller = nullptr;
	Team = nullptr;
	SetOwner(nullptr);
	Rest.At = DragPoint();
	Rest.Yaw = float(GetActorRotation().Yaw);
	OnRep_Puller();
	ForceNetUpdate();
}

void AQRDragSled::OnRep_Puller()
{
	if (!Kind) return;
	bPulled = Puller != nullptr || Team != nullptr;
	Extra = 0.0;
	if (const AActor* Holder = Tug())
	{
		// Taken from the side or the back: enough line that nothing jerks until
		// they walk.
		const FVector Drag = DragPoint(), Hand = Holder->GetActorLocation();
		Extra = FMath::Max(0.0, QRSled::Strain({{Drag.X, Drag.Y}, FMath::DegreesToRadians(GetActorRotation().Yaw)},
			{Hand.X, Hand.Y}, *Kind) - RopeAdd());
	}
	DrawRope();
	SetActorTickEnabled(true);   // it stops itself once everything lies still
}

// ── F ────────────────────────────────────────────────────────────

FText AQRDragSled::Title() const
{
	return FQRItemCatalog::DisplayNameOf(ItemId);
}

bool AQRDragSled::CanInteract_Implementation(AQRCharacter* By) const
{
	return By && Kind && (!IsValid(Puller) || Puller.Get() == By) && !(Team && Team->IsA<AQRNPCColonist>());
}

FText AQRDragSled::GetInteractPrompt_Implementation(AQRCharacter* By) const
{
	if (!Kind) return FText::GetEmpty();
	if (By && Puller.Get() == By) return FText::FromString(TEXT("Let go of the rope"));
	const FString What = FString::Printf(TEXT("%s   /   %.0f of %.0f kg"), *Title().ToString(),
		Storage->GetCurrentWeightKg(), Kind->CapacityKg);
	if (IsValid(Puller)) return FText::FromString(What + TEXT("   /   someone has the rope"));
	const UQRMountHusbandryComponent* Beast = Team ? Team->FindComponentByClass<UQRMountHusbandryComponent>() : nullptr;
	const UQRMountHusbandryComponent* Led = Beast ? nullptr : UQRMountHusbandryComponent::LedBy(By);
	if (Led && !CanDraw(Led->GetOwner())) Led = nullptr;
	const FString Deed = Beast ? TEXT("nhitch ") + Beast->Called() : Led ? TEXT("itch ") + Led->Called() + TEXT(" to it") : FString(TEXT("ake the rope"));
	const TCHAR* const First = Beast ? TEXT("U") : Led ? TEXT("H") : TEXT("T");
	return FText::FromString((By && By->bIsCrouched ? First + Deed + TEXT("   ")
		: TEXT("Open   (crouch to ") + FString(First).ToLower() + Deed + TEXT(")   ")) + What);
}

void AQRDragSled::Interact_Implementation(AQRCharacter* By)
{
	// Standing up, F opens the panel on the player's own machine and never
	// gets here.
	if (!HasAuthority() || !By) return;
	if (Puller.Get() == By) LetGo();
	else if (Team)
	{
		if (!Team->IsA<AQRNPCColonist>()) LetGo();   // unhitched
	}
	else if (!IsValid(Puller))
	{
		const UQRMountHusbandryComponent* Led = UQRMountHusbandryComponent::LedBy(By);
		if (Led && Hitch(Led->GetOwner())) By->NotifyHUD(FText::FromString(Led->Called(true) + TEXT(" pulls the ") + Title().ToString() + TEXT(" now.")));
		else TakeRope(By);
	}
}

// ── The panel ────────────────────────────────────────────────────

AQRDepotActor* AQRDragSled::DepotNear() const
{
	AQRDepotActor* Best = nullptr;
	double Nearest = FMath::Square(QRSledActor::DepotCm);
	for (AQRDepotActor* Depot : UQRColonyActorIndex::Depots(this))
	{
		const double Far = FVector::DistSquared(Depot->GetActorLocation(), GetActorLocation());
		if (!Depot->Storage || Far > Nearest) continue;
		Nearest = Far;
		Best = Depot;
	}
	return Best;
}

TArray<AQRDragSled::FRow> AQRDragSled::Rows(const AQRCharacter* Player) const
{
	TArray<FRow> Out;
	if (!Kind) return Out;
	auto Say = [&Out](const FString& Text, bool bAccent)
	{
		FRow& Row = Out.AddDefaulted_GetRef();
		Row.Text = Text;
		Row.bAccent = bAccent;
	};
	auto Offer = [&Out](const FString& Text, int32 Action, UQRItemInstance* Item)
	{
		FRow& Row = Out.AddDefaulted_GetRef();
		Row.Text = Text;
		Row.Action = Action;
		Row.Item = Item;
	};
	Say(FString::Printf(TEXT("%.0f of %.0f kg    /    %d of %d stacks\nPulling it, you walk at %.0f%% of your pace and cannot run. Crouch and F takes the rope, or hitches an animal in harness that you lead."),
		Storage->GetCurrentWeightKg(), Kind->CapacityKg, Storage->Items.Num(), Kind->Stacks, 100.0f * QRSled::Drag(*Kind, Share())), false);

	int32 Loose = 0;
	for (TActorIterator<AQRWorldItem> It(GetWorld()); It; ++It)
		if (It->GetClass() == AQRWorldItem::StaticClass()
			&& FVector::DistSquared(It->GetActorLocation(), GetActorLocation()) <= FMath::Square(QRSledActor::LooseCm)) ++Loose;
	if (Loose) Offer(FString::Printf(TEXT("Load what lies around    /    %d on the ground within 4 m"), Loose), LoadAround, nullptr);
	const bool bEmpty = Storage->Items.IsEmpty();
	if (const AQRDepotActor* Depot = bEmpty ? nullptr : DepotNear())
		Offer(FString::Printf(TEXT("Unload everything    /    Into the %s"), *Depot->DisplayName.ToString()), Unload, nullptr);
	if (bEmpty) Offer(TEXT("Pack it up    /    Back into your pack or hands"), PackUp, nullptr);

	for (int32 Side = 0; Side < 2; ++Side)
	{
		TArray<TPair<UQRItemInstance*, int32>> Goods;
		QRSledActor::Group(Side ? Storage.Get() : Player ? Player->Inventory.Get() : nullptr, Goods);
		Say(Side ? TEXT("ON IT    /    Take") : TEXT("PACK    /    Load"), true);
		if (Goods.IsEmpty()) Say(TEXT("Empty"), false);
		for (const TPair<UQRItemInstance*, int32>& Row : Goods)
			Offer(FString::Printf(TEXT("%s    × %d    /    %.1f kg"), *QRSledActor::NameOf(Row.Key->Definition->ItemId), Row.Value,
				Row.Key->Definition->MassKg * float(Row.Value)), Side ? int32(QRSettlement::Take) : int32(QRSettlement::Store), Row.Key);
	}
	return Out;
}

FString AQRDragSled::Order(AQRCharacter* Player, int32 Action, const FGuid& Stack, bool& bDone)
{
	bDone = false;
	UQRInventoryComponent* Pack = Player ? Player->Inventory.Get() : nullptr;
	if (!HasAuthority() || !Kind || !Pack || IsActorBeingDestroyed()) return TEXT("It is gone.");
	if (GetDistanceTo(Player) > QRSledActor::ReachCm) return TEXT("Step up to it first.");
	switch (Action)
	{
	case QRSettlement::Store: return Move(Pack, Storage, Stack, /*bToPack*/ false, bDone);
	case QRSettlement::Take:  return Move(Storage, Pack, Stack, /*bToPack*/ true, bDone);
	case LoadAround:          return LoadLoose(Player, bDone);
	case Unload:              return UnloadNearby(bDone);
	case PackUp:              return PackUpFor(Player, bDone);
	default:                  return TEXT("That cannot be done here.");
	}
}

// Plain goods move as a kind: ten logs are one press, not ten.
FString AQRDragSled::Move(UQRInventoryComponent* From, UQRInventoryComponent* To, const FGuid& Stack, bool bToPack, bool& bDone)
{
	UQRItemInstance* First = nullptr;
	const TArray<UQRItemInstance*> Goods = From->GetLooseGoods();
	for (UQRItemInstance* Item : Goods)
		if (Item->InstanceGuid == Stack) First = Item;
	if (!First || !Stack.IsValid()) return TEXT("That stack has changed.");
	TArray<UQRItemInstance*> Batch;
	Batch.Add(First);
	if (QRSledActor::Plain(First))
		for (UQRItemInstance* Item : Goods)
			if (Item != First && Item->Definition == First->Definition) Batch.Add(Item);

	int32 Moved = 0;
	bool bHeavy = false, bFull = false;
	for (UQRItemInstance* Item : Batch)
	{
		const int32 Count = Item->Quantity;
		// Into the pack only as much as still lets them run; the next press
		// takes one stack more.
		if (bToPack && Moved > 0 && To->GetCurrentWeightKg() + Item->Definition->MassKg * float(Count)
			>= To->MaxCarryWeightKg * To->SprintEncumbranceRatio)
		{
			bHeavy = true;
			break;
		}
		const int32 Went = From->TransferStackTo(To, Item);
		Moved += Went;
		if (Went < Count)
		{
			bFull = true;
			break;
		}
	}
	bDone = Moved > 0;
	if (!bDone) return bToPack ? TEXT("Your pack has no room for that.") : TEXT("It cannot hold any more of that.");
	if (bHeavy) return FString::Printf(TEXT("Took %d. More would slow you down: press again for one more."), Moved);
	return bFull ? FString::Printf(TEXT("Moved %d. The rest did not fit."), Moved) : FString::Printf(TEXT("Moved %d."), Moved);
}

FString AQRDragSled::LoadLoose(AQRCharacter* Player, bool& bDone)
{
	TArray<AQRWorldItem*> Around;
	for (TActorIterator<AQRWorldItem> It(GetWorld()); It; ++It)
		if (It->GetClass() == AQRWorldItem::StaticClass()
			&& FVector::DistSquared(It->GetActorLocation(), GetActorLocation()) <= FMath::Square(QRSledActor::LooseCm)) Around.Add(*It);
	int32 Loaded = 0, Left = 0;
	for (AQRWorldItem* Item : Around)
	{
		const FName What = Item->ItemId;
		Item->TryPickup(this);
		Loaded += Item->LastTaken;
		Left += Item->LastLeft;
		// Gathered by the player all the same: field notes and "bring me" missions
		// count it here, because a later move into the pack does not.
		if (Item->LastTaken > 0) Player->Inventory->OnItemQuantityAdded.Broadcast(What, Item->LastTaken);
	}
	bDone = Loaded > 0;
	if (!Loaded) return Left ? TEXT("It cannot hold any more.") : TEXT("Nothing loose within 4 m.");
	return Left ? FString::Printf(TEXT("Loaded %d. %d did not fit."), Loaded, Left) : FString::Printf(TEXT("Loaded %d."), Loaded);
}

FString AQRDragSled::UnloadNearby(bool& bDone)
{
	const AQRDepotActor* Depot = DepotNear();
	if (!Depot) return TEXT("Bring it within 8 m of a depot.");
	TArray<UQRItemInstance*> Batch;
	for (UQRItemInstance* Item : Storage->Items) if (Item && Item->IsValid()) Batch.Add(Item);
	int32 Moved = 0, Left = 0;
	for (UQRItemInstance* Item : Batch)
	{
		const int32 Count = Item->Quantity;
		const int32 Went = Storage->TransferStackTo(Depot->Storage, Item);
		Moved += Went;
		Left += Count - Went;
	}
	bDone = Moved > 0;
	if (!Moved) return Left ? TEXT("The stockpile has no room for that.") : TEXT("There is nothing on it.");
	return Left ? FString::Printf(TEXT("Unloaded %d. The stockpile had no room for %d."), Moved, Left)
		: FString::Printf(TEXT("Unloaded %d."), Moved);
}

FString AQRDragSled::PackUpFor(AQRCharacter* Player, bool& bDone)
{
	if (IsValid(Puller)) return TEXT("Someone has the rope.");
	if (!Storage->Items.IsEmpty()) return TEXT("Take everything off it first.");
	int32 Left = 1;
	const EQRInventoryResult Result = Player->Inventory->TryAddByDefinition(UQRItemDefinition::FindById(ItemId), 1, Left);
	if (Left > 0) return Result == EQRInventoryResult::TooHeavy ? TEXT("Too heavy to carry with what you have on you.")
		: TEXT("No room for it: free some space or your hands.");
	bDone = true;
	Player->NotifyHUD(FText::FromString(FString::Printf(TEXT("Packed up the %s."), *Title().ToString())), EQRNote::PickedUp);
	Destroy();
	return FString();
}

// ── Setting down, saving ─────────────────────────────────────────

bool AQRDragSled::IsSledItem(FName Id)
{
	return QRSledActor::KindOf(Id) != nullptr;
}

AQRDragSled* AQRDragSled::Place(UWorld* World, FName Id, const FVector& Drag, double YawDeg)
{
	const QRSled::FKind* Type = QRSledActor::KindOf(Id);
	if (!World || !Type) return nullptr;
	const FRotator Facing(0.0, YawDeg, 0.0);
	const FTransform Spot(Facing, Drag + Facing.Vector() * QRSledActor::ModelOf(*Type).MiddleCm);
	AQRDragSled* Sled = World->SpawnActorDeferred<AQRDragSled>(AQRDragSled::StaticClass(), Spot, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Sled) return nullptr;
	Sled->ItemId = Id;
	Sled->FinishSpawning(Spot);
	return Sled;
}

AQRDragSled* AQRDragSled::SetDown(UWorld* World, FName Id, const FVector& Near)
{
	const QRSled::FKind* Type = QRSledActor::KindOf(Id);
	if (!World || !Type || World->GetNetMode() == NM_Client) return nullptr;

	// Whoever put it down is the nearest player: it ends up in front of them
	// with the rope end at their feet.
	const APawn* By = nullptr;
	double Nearest = FMath::Square(300.0);
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* Who = It->Get();
		const APawn* Pawn = Who ? Who->GetPawn() : nullptr;
		const double Far = Pawn ? FVector::DistSquared(Pawn->GetActorLocation(), Near) : Nearest;
		if (Far >= Nearest) continue;
		Nearest = Far;
		By = Pawn;
	}
	const FVector Stand = By ? By->GetActorLocation() : Near;
	const double Front = By ? By->GetActorRotation().Yaw : 0.0;
	const double Away = By ? double(Type->TowCm) + 70.0 : 0.0;

	FVector First = FVector::ZeroVector;
	double FirstYaw = 0.0;
	for (int32 Try = 0; Try < int32(UE_ARRAY_COUNT(QRSled::Turns)); ++Try)
	{
		const double Out = Front + double(QRSled::Turns[Try]);
		const FVector Dir = FRotator(0.0, Out, 0.0).Vector();
		FVector Drag = Stand + Dir * Away;
		const bool bGround = QRSledActor::GroundAt(World, By, Drag, 120.0, 400.0, Drag.Z);
		const double Yaw = FRotator::NormalizeAxis(Out + 180.0);
		if (Try == 0)
		{
			First = Drag;
			FirstYaw = Yaw;
		}
		if (!bGround) continue;
		// Room along its whole length, and nothing between it and the person.
		FVector Tip = Stand + Dir * FMath::Max(0.0, Away - double(Type->TowCm));
		FHitResult Hit;
		if (!QRSledActor::GroundAt(World, By, Tip, 120.0, 400.0, Tip.Z) || QRSledActor::Bump(World, By, Tip, Drag, Type->BallCm, Hit)) continue;
		return Place(World, Id, Drag, Yaw);
	}
	return Place(World, Id, First, FirstYaw);
}

void AQRDragSled::CaptureAll(UWorld* World, TArray<FQRSledSaveData>& Out)
{
	Out.Reset();
	for (const TWeakObjectPtr<AQRDragSled>& Entry : QRSledActor::InPlay)
	{
		const AQRDragSled* Sled = Entry.Get();
		if (!Sled || Sled->GetWorld() != World || !Sled->Kind || Sled->IsActorBeingDestroyed()) continue;
		FQRSledSaveData& Saved = Out.AddDefaulted_GetRef();
		Saved.ItemId = Sled->ItemId;
		Saved.Location = Sled->DragPoint();
		Saved.Yaw = float(Sled->GetActorRotation().Yaw);
		FQRSaveSnapshot::CaptureInventory(Sled->Storage, Saved.Load);
	}
}

int32 AQRDragSled::RestoreAll(UWorld* World, const TArray<FQRSledSaveData>& Saved)
{
	// The save is the truth: a quick load must not double what stands there.
	TArray<AQRDragSled*> Old;
	for (const TWeakObjectPtr<AQRDragSled>& Entry : QRSledActor::InPlay)
		if (AQRDragSled* Sled = Entry.Get(); Sled && Sled->GetWorld() == World) Old.Add(Sled);
	for (AQRDragSled* Sled : Old) Sled->Destroy();

	int32 Placed = 0;
	for (const FQRSledSaveData& One : Saved)
	{
		AQRDragSled* Sled = Place(World, One.ItemId, One.Location, double(One.Yaw));
		if (!Sled)
		{
			UE_LOG(LogTemp, Warning, TEXT("[QR] Saved sled '%s' is not one the game knows: dropped"), *One.ItemId.ToString());
			continue;
		}
		FQRSaveSnapshot::ApplyInventory(Sled->Storage, One.Load);
		++Placed;
	}
	return Placed;
}

// ── Loose items that are sleds ───────────────────────────────────

bool UQRSledDrops::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UQRSledDrops::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.GetNetMode() == NM_Client) return;
	SpawnedHandle = InWorld.AddOnActorSpawnedHandler(TDelegate<void(AActor*)>::CreateUObject(this, &UQRSledDrops::HandleSpawned));
}

void UQRSledDrops::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		if (SpawnedHandle.IsValid()) World->RemoveOnActorSpawnedHandler(SpawnedHandle);
		World->GetTimerManager().ClearTimer(NextFrame);
	}
	Super::Deinitialize();
}

void UQRSledDrops::HandleSpawned(AActor* Thing)
{
	if (!Thing || Thing->GetClass() != AQRWorldItem::StaticClass()) return;
	// It does not know what it is yet: its spawner tells it a moment later.
	Fresh.Add(CastChecked<AQRWorldItem>(Thing));
	UWorld* World = GetWorld();
	if (World && !NextFrame.IsValid())
		NextFrame = World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this, &UQRSledDrops::SetDownFresh));
}

void UQRSledDrops::SetDownFresh()
{
	NextFrame.Invalidate();
	TArray<TWeakObjectPtr<AQRWorldItem>> Batch = MoveTemp(Fresh);
	Fresh.Reset();
	for (const TWeakObjectPtr<AQRWorldItem>& Entry : Batch)
	{
		AQRWorldItem* Item = Entry.Get();
		if (!Item || Item->IsActorBeingDestroyed() || !AQRDragSled::IsSledItem(Item->ItemId)) continue;
		int32 Left = Item->Quantity;
		while (Left > 0 && AQRDragSled::SetDown(GetWorld(), Item->ItemId, Item->GetActorLocation())) --Left;
		if (Left <= 0) Item->Destroy();
		else Item->Quantity = Left;
	}
}
