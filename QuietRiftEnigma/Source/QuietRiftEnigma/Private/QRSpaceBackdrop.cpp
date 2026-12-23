#include "Prologue/QRSpaceBackdrop.h"
#include "QRMeshFit.h"
#include "QRSceneShapes.h"
#include "QRShipShapes.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace QRBackdrop
{
	using namespace QRPrologueScene;

	// Shells round the camera, in centimetres: only their order matters.
	static constexpr double MoonAway = 1.2e7, JupiterAway = 1.4e7, SunAway = 1.5e7, StarsAway = 1.6e7, DomeAway = 1.75e7;
	static constexpr double BallMesh = 100.0;               // the balls are built this big and scaled
	static constexpr double PaintBudgetSeconds = 0.003;
	static const FVector RingPlace(26000.0, 0.0, QRShipShapes::RingRadius);   // from the eyes in the cradle: 260 m ahead, its rim level with ours
	static constexpr double LandDrop = 2000000.0;           // the ground, 20 km under where the way down begins
	static constexpr double FlashYaw = -42.0;
	static constexpr double GroundSize[3] = { 1.2e7, 1.2e6, 1.4e5 };
	static constexpr int32 GroundPixels[3] = { 256, 384, 384 };

	static FLinearColor Colour(const FTone& T, double Share = 1.0, double Alpha = 1.0)
	{
		return FLinearColor(float(T.R * Share), float(T.G * Share), float(T.B * Share), float(Alpha));
	}
	static FLinearColor Nits(const FLinearColor& Tone, float Share, float Alpha = 1.f)
	{
		const float N = QRSceneShapes::WhiteNits * Share;
		return FLinearColor(Tone.R * N, Tone.G * N, Tone.B * N, Alpha);
	}
	// The dome's rows crowd towards the horizon, where the colours change quickest.
	static double DomeElevation(double V) { const double S = 1.0 - 2.0 * V; return (S < 0.0 ? -90.0 : 90.0) * S * S; }

	static void Show(USceneComponent* Part, bool bShown) { if (Part) Part->SetVisibility(bShown, true); }
}

AQRSpaceBackdrop::AQRSpaceBackdrop()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	bReplicates = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Sky = CreateDefaultSubobject<USceneComponent>(TEXT("Sky"));
	Sky->SetupAttachment(RootComponent);
	Level = CreateDefaultSubobject<USceneComponent>(TEXT("Level"));
	Level->SetupAttachment(RootComponent);
	Land = CreateDefaultSubobject<USceneComponent>(TEXT("Land"));
	Land->SetupAttachment(RootComponent);

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(Sky);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetIntensity(QRSceneShapes::SunLux);
	Sun->SetCastShadows(true);
	Fill = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Fill"));
	Fill->SetupAttachment(Level);
	Fill->SetMobility(EComponentMobility::Movable);
	Fill->SetIntensity(2.f);
	Fill->SetCastShadows(false);
	Fill->SetForwardShadingPriority(-1);
	Spin.Set(1.0);
	Range.Set(QRPrologueScene::RangeFarKm);
}

FVector AQRSpaceBackdrop::Way(double Pitch, double Yaw)
{
	return FRotator(Pitch, Yaw, 0.0).Vector();
}

FVector AQRSpaceBackdrop::CameraPlace() const
{
	const APlayerController* Controller = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	return Controller && Controller->PlayerCameraManager ? Controller->PlayerCameraManager->GetCameraLocation() : GetActorLocation();
}

void AQRSpaceBackdrop::BeginPlay()
{
	Super::BeginPlay();
	if (Frame.Equals(FTransform::Identity)) Frame = RestFrame(GetActorLocation() + FVector(0.0, 330.0, 200.0));
	BuildStars();
	BuildBalls();
	BuildShipAhead();
	BuildLand();
	SetStage(FName(TEXT("Ship")));
}

// ── Pictures ─────────────────────────────────────────────────────

void AQRSpaceBackdrop::Paint(int32 W, int32 H, TFunction<FLinearColor(double, double)> Tone, TFunction<void(const FPainting&)> Done)
{
	FPainting& New = Paintings.AddDefaulted_GetRef();
	New.W = W;
	New.H = H;
	New.Pixels.SetNumUninitialized(W * H);
	New.Tone = MoveTemp(Tone);
	New.Done = MoveTemp(Done);
}

void AQRSpaceBackdrop::TickPaintings()
{
	const double Until = FPlatformTime::Seconds() + QRBackdrop::PaintBudgetSeconds;
	while (Paintings.Num() > 0 && FPlatformTime::Seconds() < Until)
	{
		FPainting& Now = Paintings[0];
		const double V = (Now.Row + 0.5) / Now.H;
		for (int32 X = 0; X < Now.W; ++X) Now.Pixels[Now.Row * Now.W + X] = Now.Tone((X + 0.5) / Now.W, V);
		if (++Now.Row < Now.H) continue;
		// Out of the list first: what follows may ask for another picture.
		const FPainting Finished = MoveTemp(Paintings[0]);
		Paintings.RemoveAt(0);
		if (Finished.Done) Finished.Done(Finished);
	}
}

// ── The sky ──────────────────────────────────────────────────────

void AQRSpaceBackdrop::BuildStars()
{
	using namespace QRBackdrop;
	struct FTier { int32 Count; double WideDeg; float Share; FLinearColor Tone; };
	const FTier Tiers[] = {
		{ 1500, 0.065, 0.16f, FLinearColor(0.80f, 0.86f, 1.f) },
		{ 380,  0.095, 0.50f, FLinearColor(0.95f, 0.96f, 1.f) },
		{ 70,   0.140, 1.40f, FLinearColor(1.f, 0.93f, 0.84f) } };
	Stars = QRSceneShapes::Component(this, Sky);
	uint32 Seed = 20571221u;
	for (const FTier& Tier : Tiers)
	{
		QRSceneShapes::FShape Points;
		for (int32 I = 0; I < Tier.Count; ++I, Seed += 5u)
		{
			// Every third one keeps to the band of the Milky Way.
			const double Up = (2.0 * Noise01(Seed) - 1.0) * (I % 3 == 0 ? 0.16 : 1.0), Round = 2.0 * Pi * Noise01(Seed + 1u);
			const double Flat = FMath::Sqrt(FMath::Max(0.0, 1.0 - Up * Up));
			const FVector N = FQuat(FVector(0.6, 0.8, 0.0), 1.05).RotateVector(FVector(Flat * FMath::Cos(Round), Flat * FMath::Sin(Round), Up));
			const FVector At = N * StarsAway;
			const double Half = StarsAway * Rad(Tier.WideDeg) * 0.5 * Mix(0.75, 1.25, Noise01(Seed + 2u));
			FVector U, V;
			N.FindBestAxisVectors(U, V);
			U *= Half;
			V *= Half;
			Points.Quad(At - U, At + V, At + U, At - V, -N);
		}
		UMaterialInstanceDynamic* Dye = QRSceneShapes::Glow(this, Nits(Tier.Tone, Tier.Share));
		QRSceneShapes::Add(Stars, Points, Dye);
		StarDyes.Add(Dye);
		StarTones.Add(Nits(Tier.Tone, Tier.Share));
	}
}

void AQRSpaceBackdrop::DimStars(float Share)
{
	QRBackdrop::Show(Stars, Share > 0.01f);
	for (int32 I = 0; I < StarDyes.Num(); ++I) QRSceneShapes::SetGlow(StarDyes[I], StarTones[I] * Share);
}

void AQRSpaceBackdrop::BuildBalls()
{
	using namespace QRBackdrop;
	QRSceneShapes::FShape Fine, Small;
	Fine.Ball(FVector::ZeroVector, BallMesh, 72, 144);
	Small.Ball(FVector::ZeroVector, BallMesh, 24, 40);
	MoonDye = QRSceneShapes::Glow(this, Nits(FLinearColor(0.05f, 0.06f, 0.08f), 1.f));
	JupiterDye = QRSceneShapes::Glow(this, Nits(FLinearColor(0.40f, 0.34f, 0.27f), 1.f));
	Moon = QRSceneShapes::Component(this, Sky);
	Jupiter = QRSceneShapes::Component(this, Sky);
	SunDisc = QRSceneShapes::Component(this, Sky);
	QRSceneShapes::Add(Moon, Fine, MoonDye);
	QRSceneShapes::Add(Jupiter, Small, JupiterDye);
	QRSceneShapes::Add(SunDisc, Small, QRSceneShapes::Glow(this, Nits(FLinearColor(1.f, 0.95f, 0.88f), 60.f)));

	const auto OnBall = [](double U, double V)
	{
		const double Down = Pi * V, Round = 2.0 * Pi * U;
		return FVec{ std::sin(Down) * std::cos(Round), std::sin(Down) * std::sin(Round), std::cos(Down) };
	};
	Paint(640, 320, [OnBall](double U, double V) { return Colour(MoonTone(OnBall(U, V))); },
		[this](const FPainting& Ready) { MoonBare = Ready.Pixels; Shine(); });
	Paint(160, 80, [OnBall](double U, double V) { return Colour(JupiterTone(OnBall(U, V))); },
		[this](const FPainting& Ready) { JupiterBare = Ready.Pixels; Shine(); });
}

void AQRSpaceBackdrop::Shine()
{
	using namespace QRBackdrop;
	const auto Lit = [this](const TArray<FLinearColor>& Bare, int32 W, int32 H, const FVector& Place, double Softness,
		const FLinearColor& Night, const FLinearColor& Rim, const FLinearColor& Before)
	{
		TArray<FLinearColor> Out;
		Out.SetNumUninitialized(Bare.Num());
		for (int32 Y = 0; Y < H; ++Y)
		{
			const double Down = Pi * (Y + 0.5) / H, SinDown = FMath::Sin(Down), CosDown = FMath::Cos(Down);
			for (int32 X = 0; X < W; ++X)
			{
				const double Round = 2.0 * Pi * (X + 0.5) / W;
				const FVector N(SinDown * FMath::Cos(Round), SinDown * FMath::Sin(Round), CosDown);
				const FLinearColor& Tone = Bare[Y * W + X];
				const float Day = float(DayShare(FVector::DotProduct(N, SunWay), Softness));
				const double Edge = 1.0 - FMath::Clamp(FVector::DotProduct(N, -Place), 0.0, 1.0);
				const float Air = float(Edge * Edge * Edge) * (Day + 0.02f);
				Out[Y * W + X] = FLinearColor(Tone.R * (Day + Night.R) + Rim.R * Air + Before.R, Tone.G * (Day + Night.G) + Rim.G * Air + Before.G,
					Tone.B * (Day + Night.B) + Rim.B * Air + Before.B, 1.f);
			}
		}
		return Out;
	};
	if (MoonBare.Num() > 0 && MoonDye && Stage != EStage::Descent)
	{
		// The night side has Jupiter's light, about a hundredth of day.
		MoonPicture = QRSceneShapes::Picture(MoonPicture, 640, 320, Lit(MoonBare, 640, 320, MoonWay, 0.10,
			FLinearColor(0.014f, 0.013f, 0.011f), FLinearColor(0.16f, 0.34f, 0.72f), FLinearColor::Black));
		MoonDye->SetTextureParameterValue(TEXT("SlateUI"), MoonPicture);
		QRSceneShapes::SetGlow(MoonDye, Nits(FLinearColor::White, 1.f));
	}
	if (JupiterBare.Num() > 0 && JupiterDye)
	{
		// Seen through air, the dark part of it has the colour of the sky in front.
		const FVector Flat = JupiterWay;
		const FTone Front = Stage == EStage::Descent ? SkyTone(Deg(FMath::Asin(Flat.Z)),
			TurnBetween(Deg(FMath::Atan2(SunWay.Y, SunWay.X)), Deg(FMath::Atan2(Flat.Y, Flat.X))), DomeAir) : FTone{};
		JupiterPicture = QRSceneShapes::Picture(JupiterPicture, 160, 80, Lit(JupiterBare, 160, 80, JupiterWay, 0.02,
			FLinearColor(0.004f, 0.004f, 0.004f), FLinearColor::Black, Colour(Front)));
		JupiterDye->SetTextureParameterValue(TEXT("SlateUI"), JupiterPicture);
		QRSceneShapes::SetGlow(JupiterDye, Nits(FLinearColor::White, 1.f));
	}
}

void AQRSpaceBackdrop::PlaceBalls()
{
	using namespace QRBackdrop;
	if (Moon)
	{
		const double Half = AngularRadiusDeg(MoonRadiusKm, Range.Value());
		Moon->SetRelativeLocation(MoonWay * MoonAway);
		Moon->SetRelativeScale3D(FVector(MoonAway * FMath::Sin(Rad(Half)) / BallMesh));
	}
	if (Jupiter)
	{
		Jupiter->SetRelativeLocation(JupiterWay * JupiterAway);
		Jupiter->SetRelativeScale3D(FVector(JupiterAway * FMath::Sin(Rad(JupiterDegrees * 0.5)) / BallMesh));
	}
	if (SunDisc)
	{
		SunDisc->SetRelativeLocation(SunWay * SunAway);
		SunDisc->SetRelativeScale3D(FVector(SunAway * Rad(0.11) / BallMesh));
	}
}

// ── What is close ────────────────────────────────────────────────

void AQRSpaceBackdrop::BuildShipAhead()
{
	RingAhead = QRShipShapes::RingAhead(this, RootComponent, true);
	SpineAhead = QRShipShapes::ForeSpine(this, RootComponent, true);
	SetFrame(Frame);
}

void AQRSpaceBackdrop::LoseTheRing()
{
	if (bRingLost) return;
	bRingLost = true;
	QRBackdrop::Show(RingAhead, false);
	QRBackdrop::Show(SpineAhead, false);
}

void AQRSpaceBackdrop::SetFrame(const FTransform& Outside)
{
	Frame = Outside;
	Land->SetWorldLocationAndRotation(Frame.TransformPosition(FVector(0.0, 0.0, -QRBackdrop::LandDrop)), Frame.GetRotation());
}

// ── The way down ─────────────────────────────────────────────────

void AQRSpaceBackdrop::RedoDome(float Air)
{
	using namespace QRBackdrop;
	if (!Dome)
	{
		QRSceneShapes::FShape Inside;
		Inside.Ball(FVector::ZeroVector, DomeAway, 64, 72, true);
		for (int32 I = 0; I < Inside.Points.Num(); ++I)
		{
			const double Up = Rad(DomeElevation(Inside.UV[I].Y)), Round = 2.0 * Pi * Inside.UV[I].X;
			const FVector N(FMath::Cos(Up) * FMath::Cos(Round), FMath::Cos(Up) * FMath::Sin(Round), FMath::Sin(Up));
			Inside.Points[I] = N * DomeAway;
			Inside.Normals[I] = -N;
		}
		DomeDye = QRSceneShapes::Glow(this, FLinearColor::Black);
		Dome = QRSceneShapes::Component(this, Level);
		QRSceneShapes::Add(Dome, Inside, DomeDye);
	}
	DomeAir = Air;
	constexpr int32 W = 72, H = 64;
	TArray<FLinearColor> Pixels;
	Pixels.SetNumUninitialized(W * H);
	const double SunYaw = Deg(FMath::Atan2(SunWay.Y, SunWay.X));
	for (int32 Y = 0; Y < H; ++Y)
	{
		const double Up = DomeElevation((Y + 0.5) / H);
		for (int32 X = 0; X < W; ++X) Pixels[Y * W + X] = Colour(SkyTone(Up, TurnBetween(SunYaw, 360.0 * (X + 0.5) / W), Air));
	}
	DomePicture = QRSceneShapes::Picture(DomePicture, W, H, Pixels);
	if (DomeDye)
	{
		DomeDye->SetTextureParameterValue(TEXT("SlateUI"), DomePicture);
		QRSceneShapes::SetGlow(DomeDye, Nits(FLinearColor::White, 1.f));
	}
	// Morning puts the stars out.
	DimStars(FMath::Square(1.f - FMath::Clamp(Air * 1.3f, 0.f, 1.f)));
	Shine();
}

void AQRSpaceBackdrop::BuildLand()
{
	using namespace QRBackdrop;
	if (bLandBuilt) return;
	bLandBuilt = true;

	const auto Sheet = [this](double Size, double High, bool bBothSides, UMaterialInstanceDynamic* Dye, int32 Order)
	{
		const double H = Size * 0.5;
		QRSceneShapes::FShape Flat;
		const FVector A(-H, -H, High), B(H, -H, High), C(H, H, High), D(-H, H, High);
		Flat.Quad(A, B, C, D, FVector::UpVector);
		if (bBothSides) Flat.Quad(A, B, C, D, FVector::DownVector);
		UProceduralMeshComponent* Part = QRSceneShapes::Component(this, Land);
		QRSceneShapes::Add(Part, Flat, Dye);
		Part->SetTranslucentSortPriority(Order);
		return Part;
	};

	for (int32 I = 0; I < 3; ++I)
	{
		UMaterialInstanceDynamic* Dye = QRSceneShapes::Glow(this, FLinearColor::Transparent, nullptr, true);
		GroundDyes.Add(Dye);
		Ground.Add(Sheet(GroundSize[I], -900.0 + 300.0 * I, false, Dye, -10 + I));
		Show(Ground.Last(), false);
		const double Metres = GroundSize[I] / 100.0;
		Paint(GroundPixels[I], GroundPixels[I], [Metres](double U, double V)
			{
				const double X = (U - 0.5) * Metres, Y = (V - 0.5) * Metres;
				return Colour(GroundTone(X, Y), 1.0, 1.0 - Step(2.0 * std::hypot(U - 0.5, V - 0.5), 0.55, 0.97));
			},
			[this, I](const FPainting& Ready)
			{
				UTexture2D* Made = QRSceneShapes::Picture(nullptr, Ready.W, Ready.H, Ready.Pixels, false);
				Others.Add(Made);
				if (GroundDyes[I] && Made) GroundDyes[I]->SetTextureParameterValue(TEXT("SlateUI"), Made);
			});
	}

	// Two decks of broken cloud where the pod comes through.
	const double CloudHigh = LandDrop - (1180000.0 + (CloudAt - 72.0) / 5.0 * 320000.0);   // DT_PrologueCameraKeys, POD_F09
	for (int32 I = 0; I < 2; ++I)
	{
		UMaterialInstanceDynamic* Dye = QRSceneShapes::Glow(this, FLinearColor::Transparent, nullptr, true);
		CloudDyes.Add(Dye);
		Cloud.Add(Sheet(6.0e6, CloudHigh + 14000.0 * I, true, Dye, 5 + I));
		Show(Cloud.Last(), false);
		Paint(256, 256, [I](double U, double V)
			{
				const double Thick = Fractal(U * 22.0 + 7.0 * I, V * 22.0, 0.7 + I, 5, 211u);
				const double Tone = Mix(0.55, 1.0, Unit(1.6 * Thick - 0.3));
				return FLinearColor(float(Tone), float(Tone * 0.97), float(Tone * 0.95),
					float(0.94 * Step(Thick, 0.40, 0.56) * (1.0 - Step(2.0 * std::hypot(U - 0.5, V - 0.5), 0.6, 0.97))));
			},
			[this, I](const FPainting& Ready)
			{
				UTexture2D* Made = QRSceneShapes::Picture(nullptr, Ready.W, Ready.H, Ready.Pixels, false);
				Others.Add(Made);
				if (CloudDyes[I] && Made) CloudDyes[I]->SetTextureParameterValue(TEXT("SlateUI"), Made);
			});
	}

	// Trees and rocks for the last few hundred metres.
	struct FKind { const TCHAR* Path; int32 Count; double Small, Big; };
	const FKind Kinds[] = {
		{ TEXT("/Game/Meshes/Flora/Trees/SM_TRE_GLASSBARK"), 130, 0.8, 1.5 },
		{ TEXT("/Game/Meshes/Flora/Trees/SM_TRE_ASTERBARK"), 90, 0.8, 1.4 },
		{ TEXT("/Game/Rock_Collection_04/Meshes/Rock_01/StaticMeshes/SM_Rock_01"), 80, 1.5, 5.0 } };
	uint32 Seed = 614u;
	for (const FKind& Kind : Kinds)
	{
		UStaticMesh* Shape = QRMeshFit::Mesh(Kind.Path);
		if (!Shape) continue;
		UInstancedStaticMeshComponent* Many = NewObject<UInstancedStaticMeshComponent>(this);
		Many->SetupAttachment(Land);
		Many->SetMobility(EComponentMobility::Movable);
		Many->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Many->SetCanEverAffectNavigation(false);
		Many->SetStaticMesh(Shape);
		Many->RegisterComponent();
		for (int32 I = 0; I < Kind.Count; ++I, Seed += 9u)
		{
			const double Out = 3500.0 + 62000.0 * FMath::Sqrt(Noise01(Seed)), Round = 2.0 * Pi * Noise01(Seed + 1u);
			Many->AddInstance(FTransform(FRotator(0.0, 360.0 * Noise01(Seed + 2u), 0.0),
				FVector(Out * FMath::Cos(Round), Out * FMath::Sin(Round), -20.0), FVector(Mix(Kind.Small, Kind.Big, Noise01(Seed + 3u)))));
		}
		Many->SetVisibility(false);
		Growth.Add(Many);
	}

	QRSceneShapes::FShape Pane;
	const FVector At = Way(-0.6, FlashYaw) * (DomeAway * 0.97);
	FVector Across, Over;
	At.GetSafeNormal().FindBestAxisVectors(Across, Over);
	const double Half = DomeAway * Rad(11.0);
	Pane.Quad(At - Across * Half - Over * Half, At + Across * Half - Over * Half, At + Across * Half + Over * Half, At - Across * Half + Over * Half, -At);
	TArray<FLinearColor> Soft;
	constexpr int32 N = 48;
	Soft.SetNumUninitialized(N * N);
	for (int32 I = 0; I < N * N; ++I)
	{
		const double Out = 2.0 * std::hypot((I % N + 0.5) / N - 0.5, (I / N + 0.5) / N - 0.5);
		Soft[I] = FLinearColor(1.f, 0.93f, 0.80f, float(FMath::Square(1.0 - Unit(Out))));
	}
	UTexture2D* Round = QRSceneShapes::Picture(nullptr, N, N, Soft, false);
	Others.Add(Round);
	AfterglowDye = QRSceneShapes::Glow(this, FLinearColor::Transparent, Round, true);
	Afterglow = QRSceneShapes::Component(this, Level);
	QRSceneShapes::Add(Afterglow, Pane, AfterglowDye);
	Afterglow->SetTranslucentSortPriority(-20);
	Show(Afterglow, false);
}

void AQRSpaceBackdrop::FarFlash(float Hold, float SoftRise, bool bReduced)
{
	FlashAge = 0.f;
	FlashHold = Hold;
	FlashSoft = SoftRise;
	bFlashReduced = bReduced;
}

// ── Stages ───────────────────────────────────────────────────────

void AQRSpaceBackdrop::SetSpinRate(float Rate, float OverSeconds)
{
	Spin.Go(Rate, OverSeconds);
}

void AQRSpaceBackdrop::SetRangeKm(float Kilometres, float OverSeconds)
{
	Range.Go(FMath::Max(Kilometres, 6500.f), OverSeconds);
}

void AQRSpaceBackdrop::SetStage(FName StageName)
{
	using namespace QRBackdrop;
	const EStage Next = StageName == FName(TEXT("Descent")) ? EStage::Descent : StageName == FName(TEXT("Black")) ? EStage::Black
		: StageName == FName(TEXT("Ship")) ? EStage::Ship : EStage::NightSide;   // Space is the sky the cradle woke to
	Stage = Next;
	const bool bSpace = Next == EStage::Ship || Next == EStage::NightSide;
	switch (Next)
	{
	case EStage::Ship:
		// Off the axis the ring turns round: each comes past the windows and the floor cupola once a lap.
		SunWay = Way(62.0, 0.0);
		MoonWay = Way(-46.0, 0.0);
		JupiterWay = FVector(FMath::Cos(Rad(75.0)), FMath::Sin(Rad(75.0)), 0.0);
		Sun->SetIntensity(QRSceneShapes::SunLux);
		Sun->SetLightColor(FLinearColor(1.f, 0.96f, 0.90f));
		Fill->SetIntensity(1.f);
		break;
	case EStage::NightSide:
		// The moon's dark side under the window, a thin day on its left; the sun low
		// on that side, Jupiter opposite, so more than half of it is lit.
		SunWay = Way(-32.0, -66.0);
		MoonWay = Way(-21.5, -6.0);
		JupiterWay = Way(11.0, 31.0);
		Turned = 0.0;
		Spin.Set(0.0);
		Sun->SetIntensity(QRSceneShapes::SunLux * 0.8f);
		Sun->SetLightColor(FLinearColor(1.f, 0.96f, 0.90f));
		Fill->SetIntensity(2.f);
		break;
	case EStage::Descent:
		// Sunrise out of the picture on the left, its light along the horizon; Jupiter straight ahead, half lit.
		SunWay = Way(1.5, -98.0);
		JupiterWay = Way(5.0, -9.0);
		Turned = 0.0;
		Spin.Set(0.0);
		BuildLand();
		RedoDome(0.f);
		Sun->SetIntensity(QRSceneShapes::SunLux * 0.5f);
		Sun->SetLightColor(FLinearColor(1.f, 0.74f, 0.48f));
		Fill->SetIntensity(QRSceneShapes::SunLux * 0.12f);
		break;
	default:
		break;
	}
	// On the way down the light comes a little from above, so the ground has some.
	Sun->SetRelativeRotation((Next == EStage::Descent ? -Way(7.0, -98.0) : -SunWay).Rotation());
	Fill->SetRelativeRotation((Next == EStage::Descent ? FVector(0.35, 0.2, -1.0) : -JupiterWay).Rotation());
	Fill->SetLightColor(Next == EStage::Descent ? FLinearColor(0.55f, 0.70f, 1.f) : FLinearColor(1.f, 0.90f, 0.75f));

	if (Next != EStage::Descent) DimStars(Next == EStage::Black ? 0.f : 1.f);
	Show(Moon, bSpace);
	Show(Jupiter, Next != EStage::Black);
	Show(SunDisc, Next != EStage::Black);
	Show(Dome, Next == EStage::Descent);
	Show(RingAhead, bSpace && !bRingLost);
	Show(SpineAhead, bSpace && !bRingLost);
	for (UProceduralMeshComponent* Part : Ground) Show(Part, false);
	for (UProceduralMeshComponent* Part : Cloud) Show(Part, false);
	for (UInstancedStaticMeshComponent* Part : Growth) Show(Part, false);
	Show(Afterglow, false);
	Sun->SetVisibility(Next != EStage::Black);
	Fill->SetVisibility(Next != EStage::Black);
	PlaceBalls();
	Shine();
}

void AQRSpaceBackdrop::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	using namespace QRBackdrop;
	TickPaintings();
	if (Stage == EStage::Black) return;

	Spin.Tick(DeltaSeconds);
	Range.Tick(DeltaSeconds);
	const double Step1 = Spin.Value() * SpinRadPerSecond * DeltaSeconds;
	Turned = FMath::Fmod(Turned - Step1, 2.0 * Pi);
	RingTurned = FMath::Fmod(RingTurned - 2.0 * Step1, 2.0 * Pi);

	const FVector Eye = CameraPlace();
	const FQuat Facing = Frame.GetRotation();
	Sky->SetWorldLocationAndRotation(Eye, Facing * FQuat(FVector::ForwardVector, Turned));
	Level->SetWorldLocationAndRotation(Eye, Facing);
	if (Stage != EStage::Descent)
	{
		PlaceBalls();
		if (!bRingLost && RingAhead && SpineAhead)
		{
			// Ring A runs against ours: from here it turns twice as fast as the sky. Its nose points away.
			const FVector At = Frame.TransformPosition(RingPlace);
			RingAhead->SetWorldLocationAndRotation(At, Facing * FQuat(FVector::ForwardVector, RingTurned));
			SpineAhead->SetWorldLocationAndRotation(At, Facing * FQuat(FVector::ForwardVector, Turned));
		}
		return;
	}

	const float Air = float(QRPrologueScene::Air(FallSeconds));
	if (FMath::Abs(Air - DomeAir) > 0.012f || (Air >= 0.999f && DomeAir < 0.999f)) RedoDome(Air);
	const auto Fade = [](UProceduralMeshComponent* Part, UMaterialInstanceDynamic* Dye, const FLinearColor& Tone)
	{
		Show(Part, Tone.A > 0.01f && Dye);
		QRSceneShapes::SetGlow(Dye, Tone);
	};
	const FLinearColor Morning(0.92f, 0.95f, 1.f);
	const double Seen[3] = { Mix(0.0, 0.94, Step(FallSeconds, 58.0, 77.5)), Step(FallSeconds, 72.0, 78.5), Step(FallSeconds, 80.0, 86.0) };
	for (int32 I = 0; I < Ground.Num(); ++I) Fade(Ground[I], GroundDyes[I], Nits(Morning, 0.9f, float(Seen[I])));
	for (int32 I = 0; I < Cloud.Num(); ++I) Fade(Cloud[I], CloudDyes[I], Nits(FLinearColor(0.62f, 0.60f, 0.62f), 0.55f, float(Step(FallSeconds, 58.0, 68.0))));
	const bool bNear = FallSeconds > 79.0;
	for (UInstancedStaticMeshComponent* Part : Growth)
	{
		if (Part && Part->IsVisible() != bNear) Part->SetVisibility(bNear);
	}
	if (FlashAge >= 0.f)
	{
		FlashAge += DeltaSeconds;
		const float White = float(FlashWhite(FlashAge, FlashHold, FlashSoft, bFlashReduced));
		Fade(Afterglow, AfterglowDye, Nits(FLinearColor::White, 1.6f, White));
		if (FlashAge > FlashSeconds) { FlashAge = -1.f; Show(Afterglow, false); }
	}
}
