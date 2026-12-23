#include "Prologue/QRCryoPodActor.h"
#include "Prologue/QRPrologueSceneRules.h"
#include "Prologue/QRPrologueSubsystem.h"
#include "Prologue/QRPrologueTypes.h"
#include "Prologue/QRScreenFX.h"
#include "QRAmmoHUDWidget.h"
#include "QRBuildModeComponent.h"
#include "QRCharacter.h"
#include "QRHotbarHUDWidget.h"
#include "QRMissionHUDWidget.h"
#include "QRPrologueData.h"
#include "QRSceneShapes.h"
#include "QRVitalsHUDWidget.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

#define LOCTEXT_NAMESPACE "QRCryoPod"

namespace QRCradleShape
{
	// In the cradle's own frame, centimetres: head at -X, feet at +X, the rim at
	// 76, the glass above it. The same measures as the wreck's cradle 614.
	static constexpr double End = 123.0, Side = 51.5, Rim = 76.0, Roof = 118.0;
	static constexpr double GlassHead = -116.0, GlassFoot = -14.0;
	static const FVector Eyes(-86.0, 0.0, 84.0), SleeperEyes(-84.0, 0.0, 54.0);
	static const FVector HingeAt(-End, 0.0, Rim);
	static constexpr double LeanDegrees = 60.0;            // from lying flat towards standing: reclined 30
	static constexpr double Size = 0.9, FootLift = 103.0;
	static constexpr double OpenDegrees = 68.0;            // the lid stands out over the head like an awning
	static const FVector ClockAt(-76.0, -19.0, 117.0);

	static FTransform Lean() { return FTransform(FRotator(-LeanDegrees, 0.0, 0.0), FVector(0.0, 0.0, FootLift), FVector(Size)); }

	static const FLinearColor Shell(0.52f, 0.55f, 0.57f), Mine(0.05f, 0.36f, 0.37f), Pad(0.09f, 0.10f, 0.12f),
		Edge(0.28f, 0.29f, 0.30f), Frost(0.62f, 0.72f, 0.78f), Ready(1.f, 0.62f, 0.18f), Asleep(0.25f, 0.65f, 1.f);

	static UTextRenderComponent* Sign(AActor* Host, USceneComponent* On, const FString& Copy, const FVector& At,
		const FVector& Towards, const FVector& Up, float High, const FColor& Tone)
	{
		UTextRenderComponent* Made = NewObject<UTextRenderComponent>(Host);
		if (On) Made->SetupAttachment(On);
		Made->SetMobility(EComponentMobility::Movable);
		Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Made->SetRelativeLocationAndRotation(At, FRotationMatrix::MakeFromXZ(Towards, Up).ToQuat());
		Made->SetHorizontalAlignment(EHTA_Center);
		Made->SetVerticalAlignment(EVRTA_TextCenter);
		Made->SetWorldSize(High);
		Made->SetTextRenderColor(Tone);
		Made->SetText(FText::FromString(Copy));
		Made->SetCastShadow(false);
		Made->RegisterComponent();
		return Made;
	}
}

AQRCryoPodActor::AQRCryoPodActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	bReplicates = false;
	using namespace QRCradleShape;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Block = CreateDefaultSubobject<UBoxComponent>(TEXT("Block"));
	Block->SetupAttachment(RootComponent);
	Block->SetRelativeLocation(FVector(30.0, 0.0, 117.0));
	Block->SetBoxExtent(FVector(85.0, 47.0, 117.0));
	Block->SetCollisionProfileName(TEXT("BlockAll"));

	Inside = CreateDefaultSubobject<USceneComponent>(TEXT("Inside"));
	Inside->SetupAttachment(RootComponent);
	Inside->SetRelativeTransform(Lean());
	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetupAttachment(Inside);
	Hinge->SetRelativeLocation(HingeAt);

	// Level, whatever the cradle's lean: straight ahead is out of the window.
	Eye = CreateDefaultSubobject<UCameraComponent>(TEXT("Eye"));
	Eye->SetupAttachment(RootComponent);
	Eye->SetRelativeLocation(Lean().TransformPosition(Eyes));

	Reading = CreateDefaultSubobject<UPointLightComponent>(TEXT("Reading"));
	Reading->SetupAttachment(Inside);
	Reading->SetRelativeLocation(FVector(-58.0, -8.0, 100.0));
	Reading->SetIntensityUnits(ELightUnits::Candelas);
	Reading->SetIntensity(0.f);
	Reading->SetAttenuationRadius(120.f);
	Reading->SetLightColor(FLinearColor(0.70f, 0.90f, 1.f));
	Reading->SetCastShadows(false);

	Fire = CreateDefaultSubobject<UPointLightComponent>(TEXT("Fire"));
	Fire->SetupAttachment(RootComponent);
	Fire->SetRelativeLocation(FVector(150.0, 0.0, 130.0));
	Fire->SetIntensityUnits(ELightUnits::Candelas);
	Fire->SetIntensity(0.f);
	Fire->SetAttenuationRadius(500.f);
	Fire->SetCastShadows(false);
}

void AQRCryoPodActor::BeginPlay()
{
	Super::BeginPlay();
	Home = GetActorTransform();
	Build();

	// Whoever is up has left theirs open.
	bool bUp = bIsPlayerCradle;
	const UDataTable* People = bUp ? nullptr : QRPrologueData::LoadTable(QRPrologue::DT_Passengers);
	if (People && People->GetRowStruct() == FQRPassengerRow::StaticStruct())
	{
		for (const TPair<FName, uint8*>& Pair : People->GetRowMap())
		{
			bUp |= !CradleId.IsNone() && reinterpret_cast<const FQRPassengerRow*>(Pair.Value)->CradleId == CradleId;
		}
	}
	SetGlass(bIsPlayerCradle);
	SetLid(!bUp, 0.f);
}

void AQRCryoPodActor::Build()
{
	using namespace QRCradleShape;
	using QRSceneShapes::FShape;
	const FVector X = FVector::ForwardVector, Z = FVector::UpVector;

	// The bed: a tub with a mattress, a headrest and pads either side of the head.
	FShape Tub, Soft, Rims, Lamps;
	Tub.Box(FVector(0.0, 0.0, 4.0), FVector(2.0 * End, 2.0 * Side, 8.0));
	for (const double S : { -1.0, 1.0 })
	{
		Tub.Box(FVector(0.0, S * (Side - 1.75), Rim * 0.5), FVector(2.0 * End, 3.5, Rim));
		Tub.Box(FVector(S * (End - 1.75), 0.0, Rim * 0.5), FVector(3.5, 2.0 * Side, Rim));
		Rims.Box(FVector(0.0, S * (Side - 1.5), Rim), FVector(2.0 * End, 6.0, 2.4));
		Soft.Box(FVector(-96.0, S * 17.0, 46.0), FVector(26.0, 9.0, 22.0));
		Lamps.Box(FVector(20.0, S * (Side + 0.2), Rim - 9.0), FVector(120.0, 0.8, 1.6));
	}
	Soft.Box(FVector(-3.0, 0.0, 22.0), FVector(228.0, 90.0, 26.0));
	Soft.Box(FVector(-98.0, 0.0, 38.0), FVector(24.0, 40.0, 9.0));
	Lamps.Box(FVector(-104.0, 0.0, -0.4), FVector(1.6, 60.0, 0.8));
	UProceduralMeshComponent* Bed = QRSceneShapes::Component(this, Inside, true);
	QRSceneShapes::Add(Bed, Tub, QRSceneShapes::Paint(this, bIsPlayerCradle ? Mine : Shell));
	QRSceneShapes::Add(Bed, Soft, QRSceneShapes::Paint(this, Pad));
	QRSceneShapes::Add(Bed, Rims, QRSceneShapes::Paint(this, Edge));
	QRSceneShapes::Add(Bed, Lamps, QRSceneShapes::Glow(this, (bIsPlayerCradle ? Ready : Asleep) * 60.f));

	// The stand it leans on stays level.
	FShape Stand;
	Stand.Box(FVector(6.0, 0.0, 9.0), FVector(150.0, 78.0, 18.0));
	for (const double S : { -1.0, 1.0 }) Stand.Beam(FVector(-52.0, S * 34.0, 12.0), FVector(-30.0, S * 34.0, 150.0), 9.0);
	QRSceneShapes::Add(QRSceneShapes::Component(this, RootComponent, true), Stand, QRSceneShapes::Paint(this, Edge));

	// The lid: solid over the legs, all glass from the chest up, so whoever lies
	// here sees the window ahead and the neighbours to either side.
	FShape Cover, Bars, Glass;
	const auto On = [](double PX, double PY, double PZ) { return FVector(PX, PY, PZ) - HingeAt; };
	const double High = Roof - Rim, Mid = (Roof + Rim) * 0.5, Long = End - GlassFoot, Legs = (End + GlassFoot) * 0.5;
	Cover.Box(On(Legs, 0.0, Roof), FVector(Long, 2.0 * Side, 3.0));
	Cover.Box(On(End - 1.5, 0.0, Mid), FVector(3.0, 2.0 * Side, High));
	Cover.Box(On(-End + 1.5, 0.0, Mid), FVector(3.0, 2.0 * Side, High));
	for (const double S : { -1.0, 1.0 })
	{
		Cover.Box(On(Legs, S * (Side - 1.5), Mid), FVector(Long, 3.0, High));
		Bars.Box(On(0.5 * (GlassHead + GlassFoot), S * (Side - 2.0), Roof - 1.0), FVector(GlassFoot - GlassHead + 6.0, 3.6, 3.6));
		Glass.Box(On(0.5 * (GlassHead + GlassFoot), S * (Side - 1.2), Mid - 1.0), FVector(GlassFoot - GlassHead, 0.6, High - 3.0));
	}
	Bars.Box(On(GlassFoot, 0.0, Roof - 1.0), FVector(4.0, 2.0 * Side - 2.0, 5.0));
	Bars.Box(On(GlassHead - 2.0, 0.0, Roof - 1.0), FVector(5.0, 2.0 * Side - 2.0, 4.0));
	Glass.Box(On(0.5 * (GlassHead + GlassFoot), 0.0, Roof + 0.4), FVector(GlassFoot - GlassHead, 2.0 * Side - 5.0, 0.6));
	UProceduralMeshComponent* Lid = QRSceneShapes::Component(this, Hinge, true);
	QRSceneShapes::Add(Lid, Cover, QRSceneShapes::Paint(this, bIsPlayerCradle ? Mine : Shell));
	QRSceneShapes::Add(Lid, Bars, QRSceneShapes::Paint(this, Edge));
	Pane = QRSceneShapes::Component(this, Hinge);
	QRSceneShapes::Add(Pane, Glass, QRSceneShapes::Paint(this, Frost));

	// Its number, for people behind it and in front of it.
	const FColor Ink = bIsPlayerCradle ? FColor(255, 196, 92) : FColor(196, 226, 240);
	if (!CradleId.IsNone())
	{
		Sign(this, Inside, CradleId.ToString(), FVector(-66.0, 0.0, -0.8), -Z, -X, 24.f, Ink);
		Sign(this, Hinge, CradleId.ToString(), On(40.0, 0.0, Roof + 1.8), Z, -X, 24.f, Ink);
	}
	if (!bIsPlayerCradle) return;

	// The clock on the glass, on an actor of its own: the hub writes on every sign of whoever wears the tag.
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	GlassClock = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), GetActorTransform(), Params);
	if (!GlassClock) return;
	USceneComponent* Stem = NewObject<USceneComponent>(GlassClock);
	Stem->SetMobility(EComponentMobility::Movable);
	GlassClock->SetRootComponent(Stem);
	Stem->RegisterComponent();
	GlassClock->AttachToComponent(Hinge, FAttachmentTransformRules::SnapToTargetIncludingScale);
	GlassClock->Tags.Add(FName(TEXT("PRO_LidHUD")));
	Sign(GlassClock, Stem, FString(), ClockAt - HingeAt, Eyes - ClockAt, -X, 1.5f, FColor(150, 236, 255));
	GlassClock->SetActorHiddenInGame(true);
}

// ── F on it ──────────────────────────────────────────────────────

bool AQRCryoPodActor::CanInteract_Implementation(AQRCharacter* By) const
{
	const UQRPrologueSubsystem* Hub = UQRPrologueSubsystem::Get(this);
	return bIsPlayerCradle && !bOccupied && By && Hub && Hub->GetState() == EQRPrologueState::PostAssessment;
}

FText AQRCryoPodActor::GetInteractPrompt_Implementation(AQRCharacter* By) const
{
	if (!bIsPlayerCradle || bOccupied) return FText::GetEmpty();
	return CanInteract_Implementation(By) ? LOCTEXT("Climb", "Climb into cradle 614")
		: LOCTEXT("NotYet", "Your cradle. The assessment comes first.");
}

void AQRCryoPodActor::Interact_Implementation(AQRCharacter* By)
{
	UQRPrologueSubsystem* Hub = UQRPrologueSubsystem::Get(this);
	// The director hears it and begins the scene; the scene lies the player down.
	if (Hub && CanInteract_Implementation(By)) Hub->ReportBeat(FName(QRPrologue::Beat_PodEntered));
}

// ── Lying in it ──────────────────────────────────────────────────

void AQRCryoPodActor::HideHud(bool bHide)
{
	const AQRCharacter* Who = Sleeper.Get();
	if (!Who) return;
	const float Shown = bHide ? 0.f : 1.f;
	if (Who->HotbarHUD) Who->HotbarHUD->SetRenderOpacity(Shown);
	if (Who->VitalsHUD) Who->VitalsHUD->SetRenderOpacity(Shown);
	if (Who->AmmoHUD) Who->AmmoHUD->SetRenderOpacity(Shown);
	if (Who->MissionHUD) Who->MissionHUD->SetRenderOpacity(Shown);
	const APlayerController* Controller = Cast<APlayerController>(Who->GetController());
	if (AHUD* Canvas = Controller ? Controller->GetHUD() : nullptr)
	{
		if (bHide) bHudWasShown = Canvas->bShowHUD;
		Canvas->bShowHUD = bHide ? false : bHudWasShown;
	}
}

bool AQRCryoPodActor::Occupy(AQRCharacter* Who)
{
	APlayerController* Controller = Who ? Cast<APlayerController>(Who->GetController()) : nullptr;
	if (bOccupied || !Controller) return bOccupied;
	// The clock can lie the player down with the pack still open.
	if (Who->Build && Who->Build->bBuildModeActive) Who->Build->ExitBuildMode();
	for (int32 Screens = 0; Screens < 4 && Who->GetTopOpenModal(); ++Screens) Who->CloseTopScreen();
	bOccupied = true;
	Sleeper = Who;
	bWasDamageable = Who->CanBeDamaged();
	Who->SetCanBeDamaged(false);
	Who->SetActorHiddenInGame(true);
	HideHud(true);

	Block->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (const UCameraComponent* Own = Who->FirstPersonCamera)
	{
		// The same eyes: field of view and exposure.
		OwnFov = Own->FieldOfView;
		Eye->SetFieldOfView(OwnFov);
		Eye->PostProcessSettings = Own->PostProcessSettings;
		Eye->PostProcessBlendWeight = Own->PostProcessBlendWeight;
	}
	BaseYaw = GetActorRotation().Yaw;
	HeadWas = FRotator(0.0, BaseYaw, 0.0);
	HeadShift = FVector::ZeroVector;
	bAssist = false;
	Controller->SetControlRotation(HeadWas);
	Controller->SetViewTargetWithBlend(this, 0.f);
	Reading->SetIntensity(0.35f);
	if (GlassClock) GlassClock->SetActorHiddenInGame(false);
	return true;
}

void AQRCryoPodActor::Release()
{
	if (!bOccupied) return;
	bOccupied = false;
	if (GlassClock) GlassClock->SetActorHiddenInGame(true);
	if (AQRCharacter* Who = Sleeper.Get())
	{
		HideHud(false);
		Who->SetActorHiddenInGame(false);
		Who->SetCanBeDamaged(bWasDamageable);
		if (APlayerController* Controller = Cast<APlayerController>(Who->GetController()))
		{
			Controller->SetControlRotation(FRotator(0.0, Who->GetActorRotation().Yaw, 0.0));
			Controller->SetViewTargetWithBlend(Who, 0.f);
		}
	}
	Sleeper.Reset();
	Reading->SetIntensity(0.f);
	Fire->SetIntensity(0.f);
	Block->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	SetActorTransform(Home, false, nullptr, ETeleportType::TeleportPhysics);
}

void AQRCryoPodActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Release();
	if (GlassClock) GlassClock->Destroy();
	GlassClock = nullptr;
	Super::EndPlay(EndPlayReason);
}

FVector AQRCryoPodActor::EyePlace() const
{
	return GetActorTransform().TransformPosition(QRCradleShape::Lean().TransformPosition(QRCradleShape::Eyes));
}

void AQRCryoPodActor::PlaceEyes(const FVector& Eyes, const FQuat& Facing)
{
	const FVector Hang = QRCradleShape::Lean().TransformPosition(QRCradleShape::Eyes);
	SetActorLocationAndRotation(Eyes - Facing.RotateVector(Hang), Facing, false, nullptr, ETeleportType::TeleportPhysics);
}

FTransform AQRCryoPodActor::Seat(double EyesAboveFeet) const
{
	const FTransform Bed = QRCradleShape::Lean() * GetActorTransform();
	const FQuat Facing = GetActorQuat() * FRotator(90.0 - QRCradleShape::LeanDegrees, 0.0, 0.0).Quaternion();
	return FTransform(Facing, Bed.TransformPosition(QRCradleShape::SleeperEyes) - Facing.GetUpVector() * EyesAboveFeet);
}

void AQRCryoPodActor::SetFire(const FLinearColor& Tone, float Candela)
{
	Fire->SetLightColor(Tone);
	Fire->SetIntensity(Candela);
}

void AQRCryoPodActor::TurnHeadTo(const FVector& Point, float TableDegrees, float OverSeconds)
{
	const FVector To = GetActorQuat().UnrotateVector(Point - EyePlace());
	AssistFrom = QRPrologueScene::TurnBetween(BaseYaw, HeadWas.Yaw);
	AssistPitchFrom = FRotator::NormalizeAxis(HeadWas.Pitch);
	AssistTo = QRPrologueScene::AssistYaw(To.Rotation().Yaw, TableDegrees);
	AssistAge = 0.f;
	AssistOver = FMath::Max(0.1f, OverSeconds);
	bAssist = true;
}

void AQRCryoPodActor::Look(AQRScreenFX* Effects, float DeltaSeconds)
{
	using namespace QRPrologueScene;
	const AQRCharacter* Who = Sleeper.Get();
	APlayerController* Controller = Who ? Cast<APlayerController>(Who->GetController()) : nullptr;
	if (!Controller) return;

	const FRotator Asked = Controller->GetControlRotation();
	double Turn = TurnBetween(BaseYaw, Asked.Yaw), Up = FRotator::NormalizeAxis(Asked.Pitch);
	if (bAssist)
	{
		// A hand on the mouse is the player's answer: no more help.
		if (FMath::Abs(TurnBetween(HeadWas.Yaw, Asked.Yaw)) > 0.2 || FMath::Abs(TurnBetween(HeadWas.Pitch, Asked.Pitch)) > 0.2) bAssist = false;
		else
		{
			AssistAge += DeltaSeconds;
			const double T = Smooth(AssistAge / AssistOver);
			Turn = Mix(AssistFrom, AssistTo, T);
			Up = Mix(AssistPitchFrom, -4.0, T);
			if (AssistAge >= AssistOver) bAssist = false;
		}
	}
	Turn = ClampYaw(Turn);
	Up = ClampPitch(Up);
	HeadWas = FRotator(Up, BaseYaw + Turn, 0.0);
	if (!HeadWas.Equals(Asked, 0.001f)) Controller->SetControlRotation(HeadWas);

	const FVector Place = QRCradleShape::Lean().TransformPosition(QRCradleShape::Eyes) + HeadShift;
	const FRotator Facing(Up, Turn, 0.0);
	if (Effects) Effects->Apply(Eye, OwnFov, Facing, Place);
	else Eye->SetRelativeLocationAndRotation(Place, Facing);
}

// ── Lid ──────────────────────────────────────────────────────────

void AQRCryoPodActor::SetLid(bool bShut, float OverSeconds)
{
	LidFrom = LidOpen;
	LidTo = bShut ? 0.f : 1.f;
	LidAge = 0.f;
	LidOver = OverSeconds;
	if (OverSeconds > 0.f)
	{
		SetActorTickEnabled(true);
		return;
	}
	LidOpen = LidTo;
	Hinge->SetRelativeRotation(FRotator(QRCradleShape::OpenDegrees * LidOpen, 0.0, 0.0));
}

void AQRCryoPodActor::SetGlass(bool bClear)
{
	if (Pane) Pane->SetVisibility(!bClear);
}

void AQRCryoPodActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	LidAge += DeltaSeconds;
	const float T = LidOver > 0.f ? FMath::Clamp(LidAge / LidOver, 0.f, 1.f) : 1.f;
	LidOpen = FMath::Lerp(LidFrom, LidTo, float(QRPrologueScene::Smooth(T)));
	Hinge->SetRelativeRotation(FRotator(QRCradleShape::OpenDegrees * LidOpen, 0.0, 0.0));
	if (T >= 1.f) SetActorTickEnabled(false);
}

#undef LOCTEXT_NAMESPACE
