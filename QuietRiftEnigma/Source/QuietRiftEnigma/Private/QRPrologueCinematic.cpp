#include "Prologue/QRPrologueCinematic.h"
#include "Prologue/QRCryoPodActor.h"
#include "Prologue/QRPrologueNPC.h"
#include "Prologue/QRPrologueRules.h"
#include "Prologue/QRScreenFX.h"
#include "Prologue/QRSpaceBackdrop.h"
#include "QRCharacter.h"
#include "QRMeshFit.h"
#include "QRNPCBrainComponent.h"
#include "QRPrologueData.h"
#include "QRSceneShapes.h"
#include "QRShipShapes.h"
#include "QRWreckage.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DataTable.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Particles/ParticleSystemComponent.h"
#include "ProceduralMeshComponent.h"

namespace QRCinema
{
	using namespace QRPrologueScene;

	static TAutoConsoleVariable<int32> CVarExterior(TEXT("qr.Prologue.ExteriorShots"), 1,
		TEXT("1 = two shots of the fall are seen from outside, 0 = the player stays in the pod."));

	static const FName Umeh(TEXT("PRO_NPC_CRW_UMEH")), Lina(TEXT("PRO_NPC_COL_ABREU_LINA"));
	static const FName UmehBack(TEXT("POD_UmehBack")), LidDown(TEXT("POD_LidDown")), Released(TEXT("FALL_Released"));
	static const FName FarFlash(TEXT("PRO_FarFlash")), Meteors(TEXT("POD_Meteors")), ForwardHalf(TEXT("F01_Forward"));

	static constexpr float UmehLeavesAt = 3.f, UmehGoneAfter = 2.6f;
	static constexpr float LidSeconds = 1.6f;
	static constexpr float BearUpAt = 14.8f, BearUpBy = 19.5f, BearBackAt = 34.f;
	static constexpr float LinaTurnsAt = 35.2f, LinaTurned = 36.4f;
	static constexpr float DarkAt = 57.f;
	static constexpr float AirSeconds = 2.6f;              // how long a bay takes to empty
	static constexpr float EngineAt = 18.f, DropAt = 26.f, InTubeAt = 26.3f, OutAt = 32.2f;
	static constexpr double TubeLampCm = 62.0;   // between two lamps of the launch tube
	static constexpr double StoneSpin = 47.0, StoneWideCm = 250.0;
	static constexpr double FarthestCm = 9.0e6;            // things further off are drawn here, as big as they would look
	static constexpr double EyesOfHeight = 0.93;

	// White on the screen, as a share of sunlit white outside.
	static constexpr float NightShare = 0.24f, RedShare = 0.34f, SpaceShare = 0.62f, SunShare = 1.f;

	static const FVector SpaceAway(-3600.0, 500000.0, -200.0), DescentAway(6.0e6, 0.0, -2.0e6);   // where the script puts the stages, from the bay

	static FLinearColor Nits(const FTone& T, double Share, double Alpha = 1.0)
	{
		const double N = QRSceneShapes::WhiteNits * Share;
		return FLinearColor(float(T.R * N), float(T.G * N), float(T.B * N), float(Alpha));
	}
	static FVector Back(const FVec& V) { return FVector(V.X, V.Y, V.Z); }
	static FQuat Turn(const FShotKey& K) { return FRotator(K.Pitch, K.Yaw, K.Roll).Quaternion(); }
	static void Show(USceneComponent* Part, bool bShown) { if (Part && Part->IsVisible() != bShown) Part->SetVisibility(bShown, true); }

	template <class T>
	static T* FirstOf(UWorld* World)
	{
		for (TActorIterator<T> It(World); It; ++It) return *It;
		return nullptr;
	}
	template <class T>
	static T* FirstOrNew(UWorld* World)
	{
		if (T* Found = FirstOf<T>(World)) return Found;
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<T>(T::StaticClass(), FTransform::Identity, Params);
	}
}

AQRPrologueCinematic::AQRPrologueCinematic()
{
	// The director drives it, so both share one clock.
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Outside = CreateDefaultSubobject<UCameraComponent>(TEXT("Outside"));
	Outside->SetupAttachment(RootComponent);
	Glare = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glare"));
	Glare->SetupAttachment(RootComponent);
	Glare->SetMobility(EComponentMobility::Movable);
	Glare->SetIntensityUnits(ELightUnits::Candelas);
	Glare->SetIntensity(0.f);
	Glare->SetAttenuationRadius(1600.f);
	Glare->SetCastShadows(false);
}

// ── Getting ready, while the title card is up ────────────────────

AQRPrologueCinematic* AQRPrologueCinematic::FindOrSpawn(UWorld* World)
{
	AQRPrologueCinematic* Found = World ? QRCinema::FirstOrNew<AQRPrologueCinematic>(World) : nullptr;
	if (Found) Found->Prepare();
	return Found;
}

AActor* AQRPrologueCinematic::Tagged(FName ActorTag) const
{
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(ActorTag)) return *It;
	}
	return nullptr;
}

void AQRPrologueCinematic::Prepare()
{
	if (bReady) return;
	bReady = true;
	UWorld* World = GetWorld();
	// Everything below is laid out in the world's own axes.
	SetActorTransform(FTransform::Identity);
	ClearPanes();

	for (TActorIterator<AQRCryoPodActor> It(World); It; ++It)
	{
		if (It->bIsPlayerCradle && !Pod) Pod = *It;
		else Others.Add(*It);
	}
	if (!Pod)
	{
		// A map built before the cradle existed: put a real one where the stand-in is.
		if (AActor* StandIn = Tagged(FName(QRPrologue::Tag_PlayerCradle)))
		{
			const FTransform Place(FRotator(0.f, 90.f, 0.f), FVector(StandIn->GetActorLocation()));
			AQRCryoPodActor* Made = World->SpawnActorDeferred<AQRCryoPodActor>(AQRCryoPodActor::StaticClass(), Place, nullptr, nullptr,
				ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (Made)
			{
				Made->CradleId = FName(TEXT("614"));
				Made->bIsPlayerCradle = true;
				Made->FinishSpawning(Place);
				StandIn->SetActorHiddenInGame(true);
				StandIn->SetActorEnableCollision(false);
				Pod = Made;
			}
		}
	}
	if (!Pod)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Prologue] no cradle 614 in this map: the pod and the fall play as sound and words"));
		return;
	}
	Home = FTransform(FRotator(0.0, Pod->GetActorRotation().Yaw, 0.0), Pod->EyePlace());
	Stage = Home;

	Backdrop = QRCinema::FirstOrNew<AQRSpaceBackdrop>(World);
	Effects = QRCinema::FirstOrNew<AQRScreenFX>(World);
	if (Backdrop) Backdrop->SetFrame(Home);
	Umeh = Cast<AQRPrologueNPC>(Tagged(QRCinema::Umeh));
	Lina = Cast<AQRPrologueNPC>(Tagged(QRCinema::Lina));
	LoadTables();
	BuildSets();
}

// The panes of the ship's windows stop people, not light. One whose glass
// material was never made would be a grey wall in front of the sky: that one is
// not drawn at all.
void AQRPrologueCinematic::ClearPanes() const
{
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
	{
		const bool bPane = It->Tags.ContainsByPredicate([](const FName& Tag)
			{ const FString Name = Tag.ToString(); return Name.StartsWith(TEXT("PRO_Window_")) || Name == TEXT("PRO_Cupola"); });
		UStaticMeshComponent* Sheet = bPane ? It->GetStaticMeshComponent() : nullptr;
		if (!Sheet) continue;
		Sheet->SetCastShadow(false);
		const UMaterialInterface* Glass = Sheet->GetMaterial(0);
		const EBlendMode Kind = Glass ? Glass->GetBlendMode() : BLEND_Opaque;
		if (Kind == BLEND_Opaque || Kind == BLEND_Masked) It->SetActorHiddenInGame(true);
	}
}

void AQRPrologueCinematic::LoadTables()
{
	using namespace QRPrologueScene;
	const UDataTable* ShotTable = QRPrologueData::LoadTable(QRPrologue::DT_Shots);
	const UDataTable* KeyTable = QRPrologueData::LoadTable(QRPrologue::DT_CameraKeys);
	if (ShotTable && ShotTable->GetRowStruct() == FQRCineShotRow::StaticStruct())
	{
		for (const TPair<FName, uint8*>& Pair : ShotTable->GetRowMap()) Shots.Add(*reinterpret_cast<const FQRCineShotRow*>(Pair.Value));
		Shots.StableSort([](const FQRCineShotRow& A, const FQRCineShotRow& B) { return A.StartTime < B.StartTime; });
		for (const FQRCineShotRow& Shot : Shots) ShotStarts.Add(Shot.StartTime);
	}
	if (KeyTable && KeyTable->GetRowStruct() == FQRCineKeyRow::StaticStruct())
	{
		for (const TPair<FName, uint8*>& Pair : KeyTable->GetRowMap())
		{
			const FQRCineKeyRow& Row = *reinterpret_cast<const FQRCineKeyRow*>(Pair.Value);
			FShotKey Key;
			Key.Time = Row.Time;
			Key.At = { Row.Location.X, Row.Location.Y, Row.Location.Z };
			Key.Pitch = Row.Rotation.Pitch;
			Key.Yaw = Row.Rotation.Yaw;
			Key.Roll = Row.Rotation.Roll;
			Key.Fov = Row.FOV;
			Key.Ease = static_cast<EEase>(static_cast<int>(Row.Interp));
			if (Row.Track.ToString().StartsWith(TEXT("POD_"))) PodKeys.Add(Key);
			else Tracks.FindOrAdd(Row.Track).Add(Key);
		}
		const auto Sooner = [](const FShotKey& A, const FShotKey& B) { return A.Time < B.Time; };
		PodKeys.StableSort(Sooner);
		for (TPair<FName, TArray<FShotKey>>& Track : Tracks) Track.Value.StableSort(Sooner);
	}
	Wreck = MakeShared<FQRWreckage>();
	Wreck->Load(this, QRPrologueData::LoadTable(QRPrologue::DT_Debris));
}

void AQRPrologueCinematic::BuildSets()
{
	using namespace QRCinema;
	using QRSceneShapes::FShape;

	// The stone: a point of light first, a rock at the end.
	FShape Round;
	Round.Ball(FVector::ZeroVector, 50.0, 8, 12);
	StonePoint = QRSceneShapes::Component(this, nullptr);
	QRSceneShapes::Add(StonePoint, Round, QRSceneShapes::Glow(this, Nits(FTone{ 1.0, 0.95, 0.88 }, 2.2)));
	UStaticMesh* Rock = QRMeshFit::Mesh(TEXT("/Game/Rock_Collection_04/Meshes/Rock_01/StaticMeshes/SM_Rock_01"));
	const bool bRock = Rock != nullptr;
	if (!Rock) Rock = QRMeshFit::Mesh(TEXT("/Engine/BasicShapes/Sphere"));
	StoneBody = QRMeshFit::Bar(this, nullptr, Rock, FVector::ZeroVector, FVector::ForwardVector, FVector::UpVector, FVector(100.0, 78.0, 66.0));
	if (StoneBody)
	{
		StoneBody->SetCastShadow(false);
		if (!bRock) QRMeshFit::Paint(StoneBody, FLinearColor(0.10f, 0.09f, 0.085f));
	}

	// Lina's capybara: fifteen centimetres of brown cloth.
	FShape Cloth, Dark;
	Cloth.Ball(FVector(0.0, 0.0, 0.0), 5.4, 8, 12);
	Cloth.Ball(FVector(0.0, 0.0, 4.2), 4.9, 8, 12);
	Cloth.Ball(FVector(2.6, 0.0, 8.8), 3.6, 8, 12);
	Cloth.Ball(FVector(5.6, 0.0, 8.2), 2.4, 6, 10);
	for (const double S : { -1.0, 1.0 })
	{
		Cloth.Ball(FVector(1.0, S * 2.3, 12.0), 1.0, 5, 8);
		Cloth.Ball(FVector(3.6, S * 3.4, -3.6), 1.8, 5, 8);
		Cloth.Ball(FVector(3.8, S * 3.6, 3.4), 1.5, 5, 8);
		Dark.Ball(FVector(4.8, S * 2.4, 10.0), 0.55, 5, 6);
	}
	Capybara = QRSceneShapes::Component(this, nullptr);
	QRSceneShapes::Add(Capybara, Cloth, QRSceneShapes::Paint(this, FLinearColor(0.33f, 0.19f, 0.09f)));
	QRSceneShapes::Add(Capybara, Dark, QRSceneShapes::Paint(this, FLinearColor(0.01f, 0.01f, 0.01f)));

	// The launch tube under the bay, seen from inside.
	FShape Walls, Lamps, Rails;
	const FVector Low(-90.0, -72.0, -170.0), Top(140.0, 72.0, 170.0);
	const auto At = [&](int32 I, int32 J, int32 K) { return FVector(I ? Top.X : Low.X, J ? Top.Y : Low.Y, K ? Top.Z : Low.Z); };
	Walls.Quad(At(1, 0, 0), At(1, 1, 0), At(1, 1, 1), At(1, 0, 1), FVector::BackwardVector);
	Walls.Quad(At(0, 0, 0), At(0, 1, 0), At(0, 1, 1), At(0, 0, 1), FVector::ForwardVector);
	Walls.Quad(At(0, 0, 0), At(1, 0, 0), At(1, 0, 1), At(0, 0, 1), FVector::RightVector);
	Walls.Quad(At(0, 1, 0), At(1, 1, 0), At(1, 1, 1), At(0, 1, 1), FVector::LeftVector);
	Walls.Quad(At(0, 0, 0), At(1, 0, 0), At(1, 1, 0), At(0, 1, 0), FVector::UpVector);
	Walls.Quad(At(0, 0, 1), At(1, 0, 1), At(1, 1, 1), At(0, 1, 1), FVector::DownVector);
	for (int32 I = 0; I < 5; ++I)
	{
		const double High = -124.0 + QRCinema::TubeLampCm * I;
		for (const double S : { -1.0, 1.0 }) Lamps.Box(FVector(136.0, S * 52.0, High), FVector(3.0, 5.0, 16.0));
		Rails.Box(FVector(137.0, 0.0, High + 28.0), FVector(5.0, 144.0, 7.0));
	}
	for (const double S : { -1.0, 1.0 }) Rails.Box(FVector(135.0, S * 30.0, 0.0), FVector(8.0, 6.0, 340.0));
	Tube = QRSceneShapes::Component(this, nullptr);
	QRSceneShapes::Add(Tube, Walls, QRSceneShapes::Paint(this, FLinearColor(0.05f, 0.055f, 0.06f)));
	QRSceneShapes::Add(Tube, Rails, QRSceneShapes::Paint(this, FLinearColor(0.16f, 0.17f, 0.18f)));
	QRSceneShapes::Add(Tube, Lamps, QRSceneShapes::Glow(this, Nits(FTone{ 1.0, 0.45, 0.06 }, 0.9)));

	// The entry's fire: three open cones, each blown upwards past the glass and begun again below.
	constexpr int32 W = 128, H = 48;
	TArray<FLinearColor> Threads;
	Threads.SetNumUninitialized(W * H);
	for (int32 Y = 0; Y < H; ++Y)
	{
		for (int32 X = 0; X < W; ++X)
		{
			const double Way = 2.0 * Pi * (X + 0.5) / W, V = (Y + 0.5) / H;
			const double Thread = Fractal(9.0 * FMath::Cos(Way) + 20.0, 9.0 * FMath::Sin(Way) + 20.0, 2.6 * V, 5, 311u);
			const double Lit = FMath::Square(Unit(2.6 * Thread - 0.75)), Ends = Smooth(V / 0.35) * Smooth((1.0 - V) / 0.35);
			Threads[Y * W + X] = FLinearColor(float(0.5 + 0.5 * Lit), float(0.35 + 0.65 * Lit), float(0.25 + 0.75 * Lit), float(Unit(0.25 + Lit) * Ends));
		}
	}
	UTexture2D* Threaded = QRSceneShapes::Picture(nullptr, W, H, Threads);
	for (int32 I = 0; I < 3; ++I)
	{
		FShape Cone;
		Cone.Pipe(FVector(0.0, 0.0, -300.0), FVector(0.0, 0.0, 300.0), 150.0 + 12.0 * I, 240.0 + 12.0 * I, 32, true);
		UMaterialInstanceDynamic* Dye = QRSceneShapes::Glow(this, FLinearColor::Transparent, Threaded, true);
		PlasmaDyes.Add(Dye);
		UProceduralMeshComponent* Part = QRSceneShapes::Component(this, nullptr);
		QRSceneShapes::Add(Part, Cone, Dye);
		Part->SetTranslucentSortPriority(20 + I);
		Plasma.Add(Part);
	}
	Chute = QRShipShapes::Drogue(this, nullptr);

	for (USceneComponent* Part : TArray<USceneComponent*>{ StonePoint, StoneBody, Capybara, Tube, Chute, Plasma[0], Plasma[1], Plasma[2] }) Show(Part, false);
}

// The long window: where it was struck, the cracks from there to the frame, the
// teeth that stay in the frame, and what flies out.
void AQRPrologueCinematic::BuildGlass(const FVector& Struck)
{
	using namespace QRCinema;
	using QRSceneShapes::FShape;
	if (Cracks) return;
	const FVector Out = Home.GetRotation().GetForwardVector(), Side = Home.GetRotation().GetRightVector(), Up = FVector::UpVector;
	const double Wide = FMath::Max(WindowHalf.X, WindowHalf.Y), High = WindowHalf.Z;
	const auto Within = [&](double S, double U) { return FMath::Abs(S) <= Wide && FMath::Abs(U) <= High; };
	const auto On = [&](double S, double U, double Off) { return WindowMiddle + Side * S + Up * U - Out * Off; };
	const double HitS = FVector::DotProduct(Struck - WindowMiddle, Side), HitU = FVector::DotProduct(Struck - WindowMiddle, Up);

	FShape Lines;
	for (uint32 Ray = 0; Ray < 22u; ++Ray)
	{
		double S = HitS, U = HitU, Heading = 360.0 * (Ray + 0.6 * Noise01(Ray + 40u)) / 22.0;
		for (uint32 Leg = 0; Leg < 9u && Within(S, U); ++Leg)
		{
			const double Long = Mix(18.0, 70.0, Noise01(Ray * 17u + Leg)) * (1.0 + 0.35 * Leg);
			const double NextS = S + Long * FMath::Cos(Rad(Heading)), NextU = U + Long * FMath::Sin(Rad(Heading));
			Lines.Beam(On(S, FMath::Clamp(U, -High, High), 4.0), On(FMath::Clamp(NextS, -Wide, Wide), FMath::Clamp(NextU, -High, High), 4.0), Leg == 0 ? 1.1 : 0.6);
			S = NextS;
			U = NextU;
			Heading += 34.0 * (Noise01(Ray * 23u + Leg + 7u) - 0.5);
		}
	}
	Cracks = QRSceneShapes::Component(this, nullptr);
	QRSceneShapes::Add(Cracks, Lines, QRSceneShapes::Glow(this, Nits(FTone{ 0.80, 0.90, 1.0 }, 0.16)));

	FShape Left, Gone;
	for (uint32 I = 0; I < 90u; ++I)
	{
		const double Share = 2.0 * Noise01(I * 3u + 500u) - 1.0, Base = Mix(4.0, 14.0, Noise01(I * 3u + 501u)), Long = Mix(5.0, 34.0, FMath::Square(Noise01(I * 3u + 502u)));
		const bool bLevel = I % 5 != 0;      // along the sill and the head, or up the sides
		const double Edge = I % 2 ? 1.0 : -1.0;
		const FVector Foot = bLevel ? On(Share * Wide, Edge * High, 0.0) : On(Edge * Wide, Share * High, 0.0);
		const FVector Along = bLevel ? Side : Up, In = bLevel ? Up * -Edge : Side * -Edge;
		const FVector Tip = Foot + In * Long + Along * (Base * (Noise01(I + 700u) - 0.5));
		for (const double Face : { -1.0, 1.0 }) Left.Quad(Foot - Along * Base, Foot + Along * Base, Tip, Tip, Out * Face);
	}
	for (uint32 I = 0; I < 260u; ++I)
	{
		const FVector At = Side * (Wide * (2.0 * Noise01(I * 4u + 900u) - 1.0)) + Up * (High * (2.0 * Noise01(I * 4u + 901u) - 1.0)) + Out * (120.0 * Noise01(I * 4u + 902u));
		const FQuat Facing = FRotator(180.0 * Noise01(I + 1900u), 360.0 * Noise01(I + 2300u), 0.0).Quaternion();
		const double Half = Mix(1.5, 9.0, FMath::Square(Noise01(I * 4u + 903u)));
		const FVector A = Facing.RotateVector(FVector(Half, 0.0, 0.0)), B = Facing.RotateVector(FVector(-0.4 * Half, 0.8 * Half, 0.0)), C = Facing.RotateVector(FVector(-0.5 * Half, -0.6 * Half, 0.0));
		for (const double Face : { -1.0, 1.0 }) Gone.Quad(At + A, At + B, At + C, At + C, Facing.GetUpVector() * Face);
	}
	UMaterialInstanceDynamic* Pale = QRSceneShapes::Paint(this, FLinearColor(0.62f, 0.76f, 0.84f));
	Teeth = QRSceneShapes::Component(this, nullptr);
	QRSceneShapes::Add(Teeth, Left, Pale);
	Shards = QRSceneShapes::Component(this, nullptr);
	QRSceneShapes::Add(Shards, Gone, Pale);
	Show(Cracks, false);
	Show(Teeth, false);
	Show(Shards, false);
}

// ── Beginning and end ────────────────────────────────────────────

bool AQRPrologueCinematic::Begin(EQRPrologueSequence Sequence, float FromSeconds, AQRCharacter* Who)
{
	if (!Pod || !Backdrop || PodKeys.Num() == 0 || Shots.Num() == 0) return false;
	Playing = Sequence;
	Seconds = Before = FromSeconds;
	if (Sequence == EQRPrologueSequence::Fall && FromSeconds >= QRPrologueRules::BridgeStartSeconds)
	{
		// Skipped to the end: black, and only to be heard.
		GoBlack();
		return true;
	}
	if (!Pod->Occupy(Who)) return false;
	bPlaying = true;
	if (Sequence == EQRPrologueSequence::Pod)
	{
		// Read now: the settings may have been changed since the title card.
		Backdrop->SetRangeKm(float(QRPrologueScene::RangeAtClock(20.87)));
		for (AQRCryoPodActor* Other : Others)
		{
			if (!Other) continue;
			Other->SetLid(true, 0.f);
			// Lina's stays clear: she and the player can see each other.
			if (Lina && Other->CradleId == FName(TEXT("613"))) Other->SetGlass(true);
		}
		StagePeople();
		Pod->SetLid(false, 0.f);
		return true;
	}
	// The fall begun by itself (a jump in development): the scene as the pod left it.
	if (!bWindowGone)
	{
		Backdrop->SetStage(FName(TEXT("NightSide")));
		Pod->SetLid(true, 0.f);
		SetWindow(TEXT("Intact"));
		SetWindow(TEXT("Gone"));
		Backdrop->LoseTheRing();
		Wreck->Start(QRCinema::ForwardHalf, Clock, FVector::ZeroVector, false);
	}
	Backdrop->SetRangeKm(15500.f, 30.f);
	Wreck->Start(QRCinema::Meteors, Clock, FVector::ZeroVector, false);
	if (Effects) Effects->HoldExposure(QRSceneShapes::ExposureFor(QRCinema::SpaceShare), 4.f);
	return true;
}

void AQRPrologueCinematic::GoBlack()
{
	bPlaying = false;
	if (Wreck) Wreck->StopAll();
	if (Backdrop) Backdrop->SetStage(FName(TEXT("Black")));
	if (Effects) Effects->Clear();
	if (Pod) Pod->SetFire(FLinearColor::Black, 0.f);
	Glare->SetIntensity(0.f);
	for (USceneComponent* Part : TArray<USceneComponent*>{ StonePoint, StoneBody, Tube, Chute }) QRCinema::Show(Part, false);
	for (UProceduralMeshComponent* Part : Plasma) QRCinema::Show(Part, false);
}

void AQRPrologueCinematic::End()
{
	if (!bReady) return;
	bPlaying = false;
	if (IsValid(Pod)) Pod->Release();
	if (IsValid(Effects)) Effects->Clear();
}

void AQRPrologueCinematic::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	End();
	Super::EndPlay(EndPlayReason);
}

// ── The beats of the picture ─────────────────────────────────────

void AQRPrologueCinematic::Beat(FName BeatId, const FQRPrologueBeatRow& Row)
{
	using namespace QRCinema;
	if (!bPlaying) return;
	if (Row.Action == EQRBeatAction::Flash && Row.Target == FarFlash)
	{
		Backdrop->FarFlash(Row.A, Row.C, FQRPrologueSettings::GetBool(TEXT("ReduceFlashing"), false));
		return;
	}
	if (Effects && Effects->Play(Row)) return;
	switch (Row.Action)
	{
	case EQRBeatAction::BackdropSpin: Backdrop->SetSpinRate(Row.A, Row.B); break;
	case EQRBeatAction::Stage:        SetStage(Row.Param, BeatId); break;
	case EQRBeatAction::WindowState:  SetWindow(Row.Param); break;
	case EQRBeatAction::WindowOverlay:
		if (Effects) Effects->SetBracket(Row.A > 0.f ? Row.Param : FString());
		break;
	case EQRBeatAction::SpawnDebris:
	{
		const FName Group(*Row.Param);
		if (Group == FName(TEXT("POD_Impactor")))
		{
			bStone = true;
			StoneClock = 0.0;
			break;
		}
		if (Group == ForwardHalf) Backdrop->LoseTheRing();
		Wreck->Start(Group, Clock, PodInFrame, FQRPrologueSettings::GetBool(TEXT("ReduceGraphicContent"), false));
		break;
	}
	case EQRBeatAction::TimeDilation:
		SlowShare = FMath::Clamp(Row.A, 0.05f, 1.f);
		SlowSeconds = FMath::Max(0.1f, Row.B);
		SlowFrom = Seconds;
		break;
	case EQRBeatAction::LookAssist:
		// Being turned by somebody else's hand is camera motion too.
		if (const AActor* At = Tagged(Row.Target); At && !FQRPrologueSettings::GetBool(TEXT("ReduceCameraShake"), false))
		{
			Pod->TurnHeadTo(At->GetActorLocation() + At->GetActorUpVector() * 45.0, Row.A, Row.B);
		}
		break;
	case EQRBeatAction::Mark:
		if (BeatId == LidDown) Pod->SetLid(true, LidSeconds);
		else if (BeatId == UmehBack && Umeh) Umeh->SetActorRotation(FRotator(0.0, Home.GetRotation().Rotator().Yaw + 82.0, 0.0));
		break;
	default:
		break;
	}
}

void AQRPrologueCinematic::SetStage(const FString& Name, FName BeatId)
{
	using namespace QRCinema;
	if (Name == TEXT("Black"))
	{
		GoBlack();
		return;
	}
	if (Name == TEXT("NightSide"))
	{
		Backdrop->SetStage(FName(TEXT("NightSide")));
		Backdrop->SetRangeKm(float(RangeNearKm));
		if (Effects) Effects->HoldExposure(QRSceneShapes::ExposureFor(NightShare), 0.f);
		return;
	}
	const bool bDown = Name == TEXT("Descent");
	if (!bDown && BeatId != Released) return;    // still in the bay: the sky it woke to stays

	// Out there: the outside stands still from now on and the pod moves in it.
	const AActor* Marker = Tagged(FName(bDown ? TEXT("PRO_Stage_Descent") : TEXT("PRO_Stage_Space")));
	const FVector Bay(Home.GetLocation().X, Home.GetLocation().Y, 0.0);
	Stage = AQRSpaceBackdrop::RestFrame(Marker ? Marker->GetActorLocation() : Bay + (bDown ? DescentAway : SpaceAway));
	bReleased = true;
	bDescent = bDown;
	Show(Tube, false);
	Show(Capybara, false);
	Glare->SetIntensity(0.f);
	if (bDown)
	{
		Wreck->StopAll();
		Backdrop->SetFrame(Stage);
		Backdrop->SetStage(FName(TEXT("Descent")));
	}
	if (Effects) Effects->HoldExposure(QRSceneShapes::ExposureFor(SunShare), bDown ? 0.4f : 0.1f);
	QRPrologueScene::FShotKey Now;
	if (SampleKeys(PodKeys.GetData(), PodKeys.Num(), Seconds, Now)) PodInFrame = Back(Now.At);
}

void AQRPrologueCinematic::SetWindow(const FString& State)
{
	using namespace QRCinema;
	static const FName Panes(TEXT("PRO_Window_BayC"));
	const bool bGone = State == TEXT("Gone");
	FBox Frame(ForceInit);
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (!It->ActorHasTag(Panes)) continue;
		Frame += It->GetComponentsBoundingBox(true);
		if (bGone) It->SetActorHiddenInGame(true);
	}
	if (Frame.IsValid)
	{
		WindowMiddle = Frame.GetCenter();
		WindowHalf = Frame.GetExtent();
	}
	else WindowMiddle = Home.TransformPosition(FVector(273.0, 0.0, -28.0));
	if (State == TEXT("Intact")) BuildGlass(FVector(Home.GetLocation().X + 40.0, WindowMiddle.Y, Home.GetLocation().Z + 6.0));
	Show(Cracks, State == TEXT("Cracked"));
	Show(Teeth, bGone);
	if (!bGone || bWindowGone) return;

	bWindowGone = true;
	GoneClock = Clock;
	Show(Shards, true);
	// The air leaves with everything in it.
	const FRotator OutWay = Home.GetRotation().Rotator();
	for (const TCHAR* Cloud : { TEXT("P_Snow_Burst"), TEXT("P_Steam") })
	{
		if (UParticleSystemComponent* Puff = QRMeshFit::Emit(RootComponent, Cloud, WindowMiddle - OutWay.Vector() * 60.0, OutWay, 4.0)) Air.Add(Puff);
	}
}

// ── People ───────────────────────────────────────────────────────

void AQRPrologueCinematic::StagePeople()
{
	using namespace QRCinema;
	const FVector Ahead = Home.GetRotation().GetForwardVector(), Right = Home.GetRotation().GetRightVector();
	const FVector Floor(Home.GetLocation().X, Home.GetLocation().Y, Pod->GetActorLocation().Z);
	if (Umeh)
	{
		// At the rail, a step to the right, looking up at the player.
		Umeh->HoldStill(true);
		Umeh->SetActorHiddenInGame(false);
		const FVector Feet = Floor + Ahead * 118.0 + Right * 60.0;
		Umeh->StandAt(Feet, float((Home.GetLocation() - Feet).Rotation().Yaw));
		Umeh->SetActorEnableCollision(false);
	}
	if (Lina)
	{
		Lina->HoldStill(true);
		Lina->SetActorHiddenInGame(false);
		Lina->SetActorEnableCollision(false);
	}
	TickPeople();
}

void AQRPrologueCinematic::TickPeople()
{
	using namespace QRCinema;
	if (Umeh && !Umeh->IsHidden() && Seconds >= UmehLeavesAt)
	{
		const FVector Right = Home.GetRotation().GetRightVector(), Ahead = Home.GetRotation().GetForwardVector();
		const float Dt = Seconds - Before;
		Umeh->SetActorLocation(Umeh->GetActorLocation() + (Right * 118.0 + Ahead * 12.0) * Dt, false, nullptr, ETeleportType::TeleportPhysics);
		if (Seconds >= UmehLeavesAt + UmehGoneAfter) Umeh->SetActorHiddenInGame(true);
	}

	const AQRCryoPodActor* Bed = nullptr;
	for (const AQRCryoPodActor* Other : Others)
	{
		if (Other && Other->CradleId == FName(TEXT("613"))) Bed = Other;
	}
	if (!Lina || !Bed || Lina->IsHidden()) return;
	const double Half = Lina->CapsuleComp ? Lina->CapsuleComp->GetScaledCapsuleHalfHeight() : 60.0, EyesUp = 2.0 * Half * EyesOfHeight;
	const FTransform Seat = Bed->Seat(EyesUp);
	const FVector Up = Seat.GetRotation().GetUpVector(), Ahead = Seat.GetRotation().GetForwardVector(), Eyes = Seat.GetLocation() + Up * EyesUp;
	// Awake: she turns to the glass between them.
	const FVector To = Seat.GetRotation().UnrotateVector(Home.GetLocation() - Eyes);
	const double Turned = FMath::Clamp(To.Rotation().Yaw, -75.0, 75.0) * Step(Seconds, LinaTurnsAt, LinaTurned);
	const FQuat Facing = Seat.GetRotation() * FQuat(FVector::UpVector, Rad(Turned));
	Lina->SetActorLocationAndRotation(Seat.GetLocation() + Up * Half, Facing, false, nullptr, ETeleportType::TeleportPhysics);
	if (Passed(LinaTurnsAt) && Lina->Brain && Lina->MeshComp)
	{
		UAnimSequence* Reach = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/FreeAnimsMixPack/Animation/AS_ReachingForward.AS_ReachingForward"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		const USkeletalMesh* Body = Lina->MeshComp->GetSkeletalMeshAsset();
		// Both palms on the glass, if her bones know the pose.
		if (Reach && Body && Reach->GetSkeleton() == Body->GetSkeleton()) Lina->Brain->FlashAnim(Reach, 60.f);
	}

	// The capybara goes up when the ring lets go of it, rests against her lid, and is back in her arm when she wakes.
	const FQuat Held = Seat.GetRotation() * FQuat(FVector::UpVector, Rad(Turned));
	const FVector Chest = Eyes - Up * (0.24 * EyesUp) + Held.GetForwardVector() * 15.0;
	const double Away = Seconds < BearBackAt ? Step(Seconds, BearUpAt, BearUpBy) : 0.0;
	const double Nudge = Away * 1.2 * FMath::Sin(0.9 * Seconds);
	Capybara->SetWorldLocationAndRotation(Chest + (Ahead * 31.0 + Up * (13.0 + Nudge)) * Away,
		Held * FRotator(50.0 * Away, 25.0 * Away, 20.0 * Away).Quaternion());
	Show(Capybara, true);
}

// ── Every frame ──────────────────────────────────────────────────

FVector AQRPrologueCinematic::ViewPlace() const
{
	if (bSeenFromOutside) return Outside->GetComponentLocation();
	return Pod ? Pod->GetEye()->GetComponentLocation() : GetActorLocation();
}

void AQRPrologueCinematic::Advance(float ToSeconds, float DeltaSeconds)
{
	if (!bPlaying) return;
	Before = Seconds;
	Seconds = ToSeconds;
	Clock += DeltaSeconds;
	if (Playing == EQRPrologueSequence::Pod) TickPod();
	else TickFall();
	LookFrom(DeltaSeconds);
	Wreck->Tick(Clock, Backdrop->GetFrame(), ViewPlace());
	TickStone(DeltaSeconds);
	TickPlasma();

	if (Air.Num() > 0 && Clock - GoneClock > QRCinema::AirSeconds)
	{
		for (UParticleSystemComponent* Puff : Air) if (Puff) Puff->Deactivate();
		Air.Reset();
	}
	// What the air took with it: outward, and apart.
	if (bWindowGone && Shards && Shards->IsVisible())
	{
		const double Age = Clock - GoneClock;
		Shards->SetWorldTransform(FTransform(FQuat::Identity, WindowMiddle + Home.GetRotation().GetForwardVector() * (1300.0 * Age), FVector(1.0 + 0.5 * Age)));
		if (Age > 9.0 || bReleased) Shards->SetVisibility(false);
	}
}

void AQRPrologueCinematic::TickPod()
{
	TickPeople();
	if (Effects && Passed(QRCinema::DarkAt)) Effects->HoldExposure(QRSceneShapes::ExposureFor(QRCinema::RedShare), 2.f);
}

void AQRPrologueCinematic::TickFall()
{
	using namespace QRCinema;
	FShotKey Now;
	if (!SampleKeys(PodKeys.GetData(), PodKeys.Num(), Seconds, Now)) return;
	const FQuat Facing = Turn(Now);
	if (bReleased)
	{
		PodInFrame = Back(Now.At);
		Pod->PressHead(FVector::ZeroVector);
		Pod->PlaceEyes(Stage.TransformPosition(PodInFrame), Stage.GetRotation() * Facing);
		Backdrop->SetFrame(Stage);
		Backdrop->SetFallSeconds(Seconds);
		if (Effects && bDescent)
		{
			const FTone Grey{ 0.62, 0.60, 0.62 };
			Effects->SetVeil(FLinearColor(float(Grey.R), float(Grey.G), float(Grey.B)), float(CloudVeil(Seconds)));
		}
		// The small chute, from its snap until it is torn off with the big one.
		const bool bOut = Seconds >= 64.4f;
		Show(Chute, bOut);
		if (bOut)
		{
			const double Snap = Step(Seconds, 64.4, 64.9), Swing = 5.0 * FMath::Sin(1.7 * Seconds);
			Chute->SetWorldTransform(FTransform(Stage.GetRotation() * FRotator(Swing, 23.0 * Seconds, 0.7 * Swing).Quaternion(),
				Pod->GetActorLocation() + FVector(0.0, 0.0, 120.0), FVector(FMath::Max(0.05, Snap))));
		}
		return;
	}

	// Still in the bay. The keys' turning is the ship's: the bay stays and the outside goes round.
	PodInFrame = FVector::ZeroVector;
	Pod->PressHead(FVector(Now.At.X, Now.At.Y, 0.0));
	Pod->PlaceEyes(Home.GetLocation() + FVector(0.0, 0.0, Now.At.Z), Home.GetRotation());
	Backdrop->SetFrame(FTransform(Home.GetRotation() * Facing.Inverse(), Pod->EyePlace()));

	const FVector Ahead = Home.GetRotation().GetForwardVector();
	if (Seconds >= EngineAt && Seconds < InTubeAt)
	{
		// The engine, behind and above: through the door, over every cradle.
		const float Flicker = 1.f + 0.10f * FMath::Sin(31.f * Seconds) + 0.07f * FMath::Sin(53.f * Seconds);
		Glare->SetWorldLocation(Home.GetLocation() - Ahead * 420.0 + FVector(0.0, 0.0, 70.0));
		Glare->SetLightColor(FLinearColor(1.f, 0.45f, 0.13f));
		Glare->SetIntensity(3200.f * Flicker * float(Step(Seconds, EngineAt, EngineAt + 1.6f)));
	}
	if (Seconds >= InTubeAt)
	{
		if (!Tube->IsVisible())
		{
			TubeRun = 0.0;
			Show(Tube, true);
			Show(Capybara, false);
			// Nobody sees the bay again; its cradles would stand in the tube.
			for (AQRCryoPodActor* Other : Others) if (Other) Other->SetActorHiddenInGame(true);
			if (Lina) Lina->SetActorHiddenInGame(true);
			Glare->SetLightColor(FLinearColor(1.f, 0.45f, 0.08f));
			Glare->SetIntensity(14.f);
		}
		// Two hundred metres of tube: the short piece goes with the pod, its lamps run up past the glass.
		// The pace stays under what the eye would take for flicker.
		const double Fastest = FQRPrologueSettings::GetBool(TEXT("ReduceFlashing"), false) ? 120.0 : 900.0;
		TubeRun += Fastest * (Seconds - Before) * Step(Seconds, InTubeAt, 27.6);
		Tube->SetWorldLocationAndRotation(Pod->EyePlace() + FVector(0.0, 0.0, FMath::Fmod(TubeRun, TubeLampCm) - 0.5 * TubeLampCm), Home.GetRotation());
		Glare->SetWorldLocation(Pod->EyePlace() + Ahead * 95.0 + FVector(0.0, 0.0, 40.0));
	}
}

void AQRPrologueCinematic::TickStone(float DeltaSeconds)
{
	using namespace QRCinema;
	const bool bHere = bStone && Playing == EQRPrologueSequence::Pod && Seconds < StoneHitsAt;
	if (!bHere)
	{
		Show(StonePoint, false);
		Show(StoneBody, false);
		return;
	}
	const bool bSlow = SlowFrom >= 0.f && Seconds >= SlowFrom;
	StoneClock += DeltaSeconds;
	StoneTurn += DeltaSeconds * Rad(StoneSpin) * (bSlow ? SlowShare : 1.0);
	const double Off = 100.0 * StoneDrawnM(Seconds, SlowFrom >= 0.f ? SlowFrom : StoneSlowAt, SlowSeconds);
	// Its own size against the least a point of light is drawn with.
	const double Own = Deg(StoneWideCm / FMath::Max(1.0, Off)), Drawn = FMath::Max(Own, StonePointDeg(Seconds));
	const double Near = FMath::Min(Off, FarthestCm), Wide = Near * Rad(Drawn);
	const FVector At = Backdrop->GetFrame().TransformPosition(FVector(Near, 0.0, 0.0));
	const bool bResolved = Own >= Drawn;
	Show(StonePoint, !bResolved);
	Show(StoneBody, bResolved);
	StonePoint->SetWorldLocation(At);
	StonePoint->SetWorldScale3D(FVector(Wide / 100.0));
	if (StoneBody && bResolved)
	{
		// The mesh was fitted to a metre; its pivot need not be its middle.
		StoneBody->SetWorldRotation(FQuat(FVector(0.62, 0.68, 0.39).GetSafeNormal(), StoneTurn));
		const double Size = Wide / 100.0;
		if (UStaticMesh* Shape = StoneBody->GetStaticMesh())
		{
			const FBox Box = Shape->GetBoundingBox();
			const FVector Fit(Size * 100.0 / FMath::Max(1.0, Box.GetSize().GetMax()));
			StoneBody->SetWorldScale3D(Fit);
			StoneBody->SetWorldLocation(At - StoneBody->GetComponentQuat().RotateVector(Box.GetCenter() * Fit));
		}
	}
	if (Effects) Effects->SetBracketAt(At, 0.5 * Wide);
}

void AQRPrologueCinematic::TickPlasma()
{
	using namespace QRCinema;
	const double Hot = bDescent ? Heat(Seconds) : 0.0;
	const FTone Tone = HeatTone(Hot);
	for (int32 I = 0; I < Plasma.Num(); ++I)
	{
		Show(Plasma[I], Hot > 0.01);
		if (Hot <= 0.01) continue;
		// Blown up past the glass, gone, and begun again below, a third of a turn apart.
		const double Phase = FMath::Frac(1.9 * Seconds + I / 3.0);
		Plasma[I]->SetWorldLocationAndRotation(Pod->EyePlace() + FVector(0.0, 0.0, Mix(-190.0, 190.0, Phase)), FQuat(FVector::UpVector, 2.1 * I + 0.35 * Seconds));
		QRSceneShapes::SetGlow(PlasmaDyes[I], Nits(Tone, 1.9 * Hot, FMath::Sin(Pi * Phase) * Unit(1.4 * Hot)));
	}
	if (bDescent) Pod->SetFire(FLinearColor(float(Tone.R), float(Tone.G), float(Tone.B)), float(55.0 * Hot * (1.0 + 0.18 * FMath::Sin(39.0 * Seconds) + 0.10 * FMath::Sin(67.0 * Seconds))));
}

void AQRPrologueCinematic::LookFrom(float DeltaSeconds)
{
	using namespace QRCinema;
	const TArray<FShotKey>* Track = nullptr;
	if (Playing == EQRPrologueSequence::Fall && bReleased && bExteriorShots && CVarExterior.GetValueOnGameThread() != 0)
	{
		const int32 Shot = ShotAt(ShotStarts.GetData(), ShotStarts.Num(), Seconds);
		if (Shots.IsValidIndex(Shot) && Shots[Shot].Mode == EQRCineCameraMode::Exterior) Track = Tracks.Find(Shots[Shot].KeyTrack);
	}
	FShotKey View;
	const bool bOut = Track && SampleKeys(Track->GetData(), Track->Num(), Seconds, View);
	if (bOut != bSeenFromOutside)
	{
		bSeenFromOutside = bOut;
		if (APlayerController* Controller = GetWorld()->GetFirstPlayerController())
		{
			Controller->SetViewTargetWithBlend(bOut ? static_cast<AActor*>(this) : static_cast<AActor*>(Pod.Get()), 0.f);
			if (Controller->PlayerCameraManager) Controller->PlayerCameraManager->SetGameCameraCutThisFrame();
		}
		Outside->PostProcessSettings = Pod->GetEye()->PostProcessSettings;
	}
	if (!bOut)
	{
		Pod->Look(Effects, DeltaSeconds);
		return;
	}
	const FRotator Facing = (Stage.GetRotation() * Turn(View)).Rotator();
	const FVector Place = Stage.TransformPosition(Back(View.At));
	if (Effects) Effects->Apply(Outside, float(View.Fov), Facing, Place);
	else Outside->SetWorldLocationAndRotation(Place, Facing);
}
