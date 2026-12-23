#include "QRCave.h"
#include "QRCaveRules.h"
#include "QRBootLog.h"
#include "QRMeshFit.h"
#include "QRSaveTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "ProceduralMeshComponent.h"

// The rock: its plan, its skin, what hangs in it, the dark. The roof and what
// lives in there are in QRCaveRoof.cpp.
namespace QRCaveBuild
{
	static TArray<TWeakObjectPtr<AQRCave>> Everywhere;

	// How bright each sky light is when nobody stands in a cave. Only while one
	// does.
	static TMap<TWeakObjectPtr<USkyLightComponent>, float> FullSky;

	static constexpr double BeginCm = 70000.0;    // somebody this near: build it, a little every frame
	static constexpr double NowCm = 9000.0;       // this near: all at once
	static constexpr double SliceSeconds = 0.0015;
	static constexpr double DoorM = 2.0;          // the actor stands this far before the mouth
	static constexpr double LightLeft = 0.015;    // of the sky's light, where it is darkest

	static UMaterialInterface* Stone(FName Biome)
	{
		const FString Land = Biome.ToString();
		const TCHAR* Kind = Land.Contains(TEXT("Cold")) || Land.Contains(TEXT("Rims")) ? TEXT("RockGrey")
			: Land.Contains(TEXT("Wet")) || Land.Contains(TEXT("Moss")) || Land.Contains(TEXT("Fens")) ? TEXT("RockMossy") : TEXT("RockCliff");
		const FString Paths[] = {
			FString::Printf(TEXT("/Game/QuietRift/Materials/Scan/MI_QR_Scan_%s_x1p0.MI_QR_Scan_%s_x1p0"), Kind, Kind),
			TEXT("/Game/QuietRift/Materials/Scan/MI_QR_Scan_RockCliff_x1p0.MI_QR_Scan_RockCliff_x1p0"),
			TEXT("/Game/QuietRift/Materials/Ground/MI_QR_Ground_Basalt.MI_QR_Ground_Basalt"),
			TEXT("/Game/ScifiJungle/Materials/Nature/Ground/MI_Soil_Jungle.MI_Soil_Jungle"),
		};
		for (const FString& Path : Paths)
			if (UMaterialInterface* Found = LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet)) return Found;
		return nullptr;
	}
}

AQRCave::AQRCave()
{
	PrimaryActorTick.bCanEverTick = true;
	bAlwaysRelevant = true;                      // eight a world, and they seldom change
	SetReplicatingMovement(false);
	SetNetUpdateFrequency(4.0f);

	// Of the old marker only the place is left. Nothing here ever moves: what
	// stands on static rock is no moving base for a guest who walks on it.
	InteractSphere->SetMobility(EComponentMobility::Static);
	InteractSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	EntranceMesh->SetStaticMesh(nullptr);
	EntranceMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	InteriorGlow->SetVisibility(false);

	Rock = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Rock"));
	Rock->SetupAttachment(GetRootComponent());
	Rock->SetMobility(EComponentMobility::Static);
	Rock->SetCollisionProfileName(TEXT("BlockAll"));
	Rock->SetCollisionObjectType(ECC_WorldStatic);
	Rock->SetGenerateOverlapEvents(false);
	Rock->bCastShadowAsTwoSided = true;          // no sun through the back of a wall
	Rock->SetCanEverAffectNavigation(false);     // until there is something to walk on
	DisplayName = NSLOCTEXT("QRCave", "Name", "Cave");
}

void AQRCave::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRCave, Seed);
	DOREPLIFETIME(AQRCave, Index);
	DOREPLIFETIME(AQRCave, Biome);
}

AQRCave* AQRCave::Raise(UWorld* World, int32 InIndex, int32 WorldSeed, const FVector& Middle, double YawDeg, FName InBiome)
{
	if (!World || InIndex < 0) return nullptr;
	// The same number for the same world and place, never 0.
	const int32 Number = FMath::Max(1, int32(QRCave::Rand(uint32(WorldSeed), 0xCA7Eu, uint32(InIndex)) * 2147483000.0));
	const QRCave::FPlan Shape = QRCave::Make(uint32(Number), QRCave::Wanted[InIndex % QRCave::Count].Size);
	const FRotator Turn(0.0, YawDeg, 0.0);
	const FTransform Door(Turn, Middle + Turn.RotateVector(FVector(Shape.Mouth.X - QRCaveBuild::DoorM, Shape.Mouth.Y, 0.0) * 100.0));
	AQRCave* Cave = World->SpawnActorDeferred<AQRCave>(StaticClass(), Door, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Cave) return nullptr;
	Cave->Seed = Number;
	Cave->Index = uint8(InIndex);
	Cave->Biome = InBiome;
	Cave->FinishSpawning(Door);
	return Cave;
}

void AQRCave::BeginPlay()
{
	Super::BeginPlay();
	QRCaveBuild::Everywhere.AddUnique(this);
	MakePlan();
}

void AQRCave::EndPlay(const EEndPlayReason::Type Reason)
{
	QRCaveBuild::Everywhere.Remove(this);
	if (USkyLightComponent* Light = Dim > 0.0 ? Sky.Get() : nullptr)
	{
		if (const float* Full = QRCaveBuild::FullSky.Find(Sky)) Light->SetIntensity(*Full);
		QRCaveBuild::FullSky.Remove(Sky);
	}
	Super::EndPlay(Reason);
}

bool AQRCave::MakePlan()
{
	if (Plan) return true;
	if (Seed == 0) return false;                 // a guest has not been told yet
	const QRCave::ESize Size = QRCave::Wanted[Index % QRCave::Count].Size;
	Plan = MakeShared<QRCave::FPlan>(QRCave::Make(uint32(Seed), Size));
	Shift = FVector(QRCaveBuild::DoorM - Plan->Mouth.X, -Plan->Mouth.Y, 0.0) * 100.0;
	if (Strain.Num() != int32(Plan->Rooms.size())) Strain.Init(0.0, int32(Plan->Rooms.size()));
	DisplayName = Size == QRCave::ESize::Den ? NSLOCTEXT("QRCave", "Den", "Shallow Cave")
		: Size == QRCave::ESize::Vein ? NSLOCTEXT("QRCave", "Vein", "Deep Cave") : NSLOCTEXT("QRCave", "Name", "Cave");
	return true;
}

// ── Which one ───────────────────────────────────────────────────────
void AQRCave::All(const UWorld* World, TArray<AQRCave*>& Out)
{
	Out.Reset();
	for (const TWeakObjectPtr<AQRCave>& Entry : QRCaveBuild::Everywhere)
		if (AQRCave* Cave = Entry.Get(); Cave && World && Cave->GetWorld() == World) Out.Add(Cave);
	Out.Sort([](const AQRCave& A, const AQRCave& B) { return A.Index < B.Index; });
}

AQRCave* AQRCave::At(const UWorld* World, const FVector& Where)
{
	for (const TWeakObjectPtr<AQRCave>& Entry : QRCaveBuild::Everywhere)
	{
		AQRCave* Cave = Entry.Get();
		if (!Cave || !World || Cave->GetWorld() != World || !Cave->Plan) continue;
		QRCave::FPoint P = Cave->ToRock(Where);
		if (QRCave::Flat(P, {}) > QRCave::ReachM) continue;
		P.Z = 1.0;                               // the footprint, however high up one asks
		if (QRCave::Rock(*Cave->Plan, P) < 2.0) return Cave;
		// The way in stays free too.
		if (P.X < Cave->Plan->Sill.X && P.X > Cave->Plan->Mouth.X - 9.0 && FMath::Abs(P.Y - Cave->Plan->Mouth.Y) < 5.0) return Cave;
	}
	return nullptr;
}

bool AQRCave::Covers(const UWorld* World, const FVector& Where)
{
	return At(World, Where) != nullptr;
}

void AQRCave::MakeSure(const UWorld* World, const FVector& Where)
{
	if (AQRCave* Cave = At(World, Where)) Cave->BuildSkin(0.0);
}

// ── Where in it ─────────────────────────────────────────────────────
QRCave::FPoint AQRCave::ToRock(const FVector& Where) const
{
	const FVector P = (GetActorTransform().InverseTransformPositionNoScale(Where) - Shift) * 0.01;
	return {P.X, P.Y, P.Z};
}

FVector AQRCave::ToWorld(const QRCave::FPoint& P) const
{
	return GetActorTransform().TransformPositionNoScale(FVector(P.X, P.Y, P.Z) * 100.0 + Shift);
}

int32 AQRCave::RoomCount() const { return Plan ? int32(Plan->Rooms.size()) : 0; }

int32 AQRCave::RoomOf(const FVector& Where) const
{
	if (!Plan) return -1;
	const QRCave::FPoint P = ToRock(Where);
	return QRCave::Flat(P, {}) > QRCave::ReachM ? -1 : QRCave::RoomAt(*Plan, P);
}

double AQRCave::DarkAt(const FVector& Where) const
{
	return Plan ? QRCave::Dark(*Plan, ToRock(Where)) : 0.0;
}

double AQRCave::NearestPlayerCm() const
{
	const FVector Middle = ToWorld({0.0, 0.0, 1.5});
	double Best = 1.0e12;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		if (const APawn* Body = PC ? PC->GetPawn() : nullptr) Best = FMath::Min(Best, FVector::Dist2D(Body->GetActorLocation(), Middle));
	}
	return Best;
}

void AQRCave::ListOre(TArray<FOre>& Out) const
{
	Out.Reset();
	if (!Plan) return;
	static constexpr EQRNodeKind Kinds[] = {EQRNodeKind::Stone, EQRNodeKind::Fluxstone, EQRNodeKind::Razorstone, EQRNodeKind::Vitrified,
		EQRNodeKind::Frostspark, EQRNodeKind::Magnet, EQRNodeKind::Sunwire, EQRNodeKind::Darkglass};
	const bool bCold = Biome.ToString().Contains(TEXT("Cold"));
	int32 Room = -1, Nth = 0;
	for (const QRCave::FSpot& S : QRCave::Ore(*Plan))
	{
		Nth = S.Room == Room ? Nth + 1 : 0;
		Room = S.Room;
		FOre& One = Out.AddDefaulted_GetRef();
		// A hand's breadth down: floors are a little uneven.
		One.Where = ToWorld({S.At.X, S.At.Y, S.At.Z - 0.08});
		One.Yaw = GetActorRotation().Yaw + S.Yaw;
		One.Kind = Kinds[int32(QRCave::Find(Plan->Seed, Plan->Rooms[size_t(S.Room)].What, Nth, bCold))];
		One.Nth = Out.Num() - 1;
	}
}

void AQRCave::ListGrowth(TArray<FOre>& Out) const
{
	Out.Reset();
	if (!Plan) return;
	const FString Land = Biome.ToString();
	for (const QRCave::FGrowth& G : QRCave::Growth(*Plan, Land.Contains(TEXT("Cold")) || Land.Contains(TEXT("Rims"))))
	{
		FOre& One = Out.AddDefaulted_GetRef();
		One.Where = ToWorld({G.Spot.At.X, G.Spot.At.Y, G.Spot.At.Z});
		One.Yaw = GetActorRotation().Yaw + G.Spot.Yaw;
		One.Nth = Out.Num() - 1;
		One.bLichen = G.bLichen;
	}
}

// ── The skin ────────────────────────────────────────────────────────
void AQRCave::BuildSkin(double Seconds)
{
	if (bBuilt || !MakePlan()) return;
	if (!Skin) Skin = MakeShared<QRCave::FSkin>(*Plan);
	const double Until = Seconds > 0.0 ? FPlatformTime::Seconds() + Seconds : 0.0;
	if (!Skin->Work([Until] { return Until > 0.0 && FPlatformTime::Seconds() >= Until; })) return;

	// The scanned rock is laid on from the side a face looks to; where that
	// changes a point is there twice.
	const int32 Count = int32(Skin->Points.size());
	TArray<FVector> Points, Normals;
	TArray<FVector2D> UV;
	TArray<FProcMeshTangent> Tangents;
	TArray<int32> Triangles, Known;
	Known.Init(-1, Count * 3);
	Points.Reserve(Count + Count / 3);
	Triangles.Reserve(int32(Skin->Triangles.size()));
	for (size_t T = 0; T + 2 < Skin->Triangles.size(); T += 3)
	{
		FVector Face = FVector::ZeroVector;
		for (size_t N = 0; N < 3; ++N)
		{
			const QRCave::FPoint& Out = Skin->Out[size_t(Skin->Triangles[T + N])];
			Face += FVector(Out.X, Out.Y, Out.Z);
		}
		const FVector Size = Face.GetAbs();
		const int32 Axis = Size.Z >= Size.X && Size.Z >= Size.Y ? 2 : Size.X >= Size.Y ? 0 : 1;
		for (size_t N = 0; N < 3; ++N)
		{
			const int32 From = Skin->Triangles[T + N];
			int32& Here = Known[From * 3 + Axis];
			if (Here < 0)
			{
				const QRCave::FPoint& P = Skin->Points[size_t(From)];
				const QRCave::FPoint& Out = Skin->Out[size_t(From)];
				Here = Points.Add(FVector(P.X, P.Y, P.Z) * 100.0 + Shift);
				Normals.Emplace(Out.X, Out.Y, Out.Z);
				UV.Add(Axis == 2 ? FVector2D(P.X, P.Y) * 0.25 : Axis == 0 ? FVector2D(P.Y, -P.Z) * 0.25 : FVector2D(P.X, -P.Z) * 0.25);
				Tangents.Emplace(Axis == 0 ? FVector::RightVector : FVector::ForwardVector, false);
			}
			Triangles.Add(Here);
		}
	}
	Skin.Reset();
	bBuilt = true;

	if (UMaterialInterface* Look = QRCaveBuild::Stone(Biome)) Rock->SetMaterial(0, Look);
	else UE_LOG(LogTemp, Warning, TEXT("[QRCave] no scanned rock found. Check the scan import."));
	// Built bit by bit while somebody walks up to it, the collision is cooked
	// beside the game. Built all at once, somebody stands in it already.
	Rock->bUseAsyncCooking = Seconds > 0.0;
	Rock->CreateMeshSection_LinearColor(0, Points, Triangles, Normals, UV, TArray<FLinearColor>(), Tangents, true, false);
	Rock->SetCanEverAffectNavigation(true);
	DressSkin();
	UE_LOG(LogTemp, Log, TEXT("[QRCave] %s stands at %s: %d rooms, %d triangles"), *SiteId().ToString(),
		*GetActorLocation().ToCompactString(), RoomCount(), Triangles.Num() / 3);
}

// Dripstones under the roofs, and what they left on the floor. For the eye
// only; the same on every machine.
void AQRCave::DressSkin()
{
	using namespace QRCave;
	for (int32 Room = 0; Room < RoomCount(); ++Room)
	{
		const FRoom& R = Plan->Rooms[size_t(Room)];
		const int32 Many = R.What == ERoom::Deep ? 6 : R.What == ERoom::Hall ? 4 : 3;
		for (int32 N = 0; N < Many; ++N)
		{
			const auto Roll = [&](uint32 What) { return Rand(Plan->Seed, 9000u + What, uint32(Room), uint32(N)); };
			const double Turned = Roll(0) * UE_DOUBLE_TWO_PI, Far = (0.25 + 0.5 * Roll(1)) * R.Round;
			FPoint P{R.At.X + Far * FMath::Cos(Turned), R.At.Y + Far * FMath::Sin(Turned), R.At.Z + 1.0};
			while (P.Z < R.At.Z + 8.0 && Air(*Plan, P) < 0.0) P.Z += 0.08;
			const double Room3 = P.Z - R.At.Z;
			// Nobody knocks their head: 2.1 m stay free.
			const double Long = FMath::Min(0.35 + 0.9 * Roll(2), Room3 - 2.1);
			if (Long < 0.25) continue;
			UStaticMesh* Drip = QRMeshFit::Mesh(*FString::Printf(TEXT("/Game/ScifiJungle/Models/Nature/Rocks/SM_Cave_Dripstone%d"), 2 + int32(Roll(3) * 8.999)));
			if (!Drip) return;                   // the pack is not here
			P.Z += 0.12 - Long * 0.5;
			const FVector Middle = FVector(P.X, P.Y, P.Z) * 100.0 + Shift;
			if (UStaticMeshComponent* Part = QRMeshFit::Bar(this, nullptr, Drip, Middle, -FVector::UpVector,
				FVector(FMath::Cos(Turned), FMath::Sin(Turned), 0.0), FVector(Long * 100.0, Long * 42.0, Long * 38.0)))
			{
				Part->SetCullDistance(6000.0f);
			}
		}
	}
}

// ── The dark ────────────────────────────────────────────────────────
// Light of the sky reaches everywhere, also under a roof. In here it goes, for
// whoever looks from here and for nobody else.
void AQRCave::ShowDark(float DeltaTime)
{
	double Wanted = 0.0;
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (PC && PC->IsLocalController() && PC->PlayerCameraManager) Wanted = DarkAt(PC->PlayerCameraManager->GetCameraLocation());
	if (Wanted <= 0.0 && Dim <= 0.0) return;
	Dim = FMath::FInterpConstantTo(Dim, Wanted, double(DeltaTime), 1.4);
	if (!Sky.IsValid())
	{
		for (TActorIterator<ASkyLight> It(GetWorld()); It; ++It) { Sky = It->GetLightComponent(); break; }
		if (!Sky.IsValid()) return;
	}
	const float Full = QRCaveBuild::FullSky.FindOrAdd(Sky, Sky->Intensity);
	Sky->SetIntensity(Full * float(FMath::Lerp(1.0, QRCaveBuild::LightLeft, Dim)));
	if (Dim <= 0.0) QRCaveBuild::FullSky.Remove(Sky);
}

void AQRCave::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!Plan && !MakePlan()) return;
	LookBeat -= DeltaTime;
	if (LookBeat <= 0.0f)
	{
		LookBeat = 0.3f;
		NearCm = NearestPlayerCm();
		SetActorTickInterval(NearCm > QRCaveBuild::BeginCm * 1.3 ? 0.8f : 0.0f);
	}
	if (!bBuilt && NearCm < QRCaveBuild::BeginCm) BuildSkin(NearCm < QRCaveBuild::NowCm ? 0.0 : QRCaveBuild::SliceSeconds);
	if (!bBuilt) return;
	ShowDark(DeltaTime);
	MoveStones(DeltaTime);
	if (HasAuthority()) Live(DeltaTime);
}

// ── For the play test ───────────────────────────────────────────────
// qr.Cave        a list of them, with their places
// qr.Cave 3      before the mouth of the third
// qr.Cave fall   the roof over the head of whoever is in one comes down
static FAutoConsoleCommandWithWorldAndArgs QRCaveCommand(TEXT("qr.Cave"),
	TEXT("List the caves, go to one (qr.Cave 1), or bring down the roof one stands under (qr.Cave fall)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		TArray<AQRCave*> Caves;
		AQRCave::All(World, Caves);
		const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		APawn* Body = PC ? PC->GetPawn() : nullptr;
		if (Args.Num() == 0 || !Body || !Body->HasAuthority())
		{
			for (int32 I = 0; I < Caves.Num(); ++I)
				UE_LOG(LogTemp, Display, TEXT("[QRCave] %d: %s, %d rooms, at %s"), I + 1, *Caves[I]->DisplayName.ToString(), Caves[I]->RoomCount(),
					*Caves[I]->GetActorLocation().ToCompactString());
			if (Caves.IsEmpty()) UE_LOG(LogTemp, Display, TEXT("[QRCave] none in this world (worlds made before version 5 have only marked mouths)"));
			return;
		}
		if (Args[0] == TEXT("fall"))
		{
			if (AQRCave* Here = AQRCave::At(World, Body->GetActorLocation())) Here->BringDown(Here->RoomOf(Body->GetActorLocation()));
			return;
		}
		const int32 Which = FCString::Atoi(*Args[0]) - 1;
		if (!Caves.IsValidIndex(Which)) return;
		const FVector Before = Caves[Which]->GetActorLocation() - Caves[Which]->GetActorForwardVector() * 700.0 + FVector(0.0, 0.0, 200.0);
		Body->TeleportTo(Before, Caves[Which]->GetActorRotation(), false, true);
	}));
