#include "QRLookStage.h"
#include "QRLookRules.h"
#include "QRMeshFit.h"
#include "QRNPCAppearance.h"
#include "Animation/AnimSequence.h"
#include "Components/MeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

namespace QRLookStageLocal
{
	constexpr double HighUpCm = 400000.0;   // 4 km over the map
	constexpr int32 PictureW = 640, PictureH = 960;
	constexpr float LensDegrees = 20.f;     // across; a long lens keeps a face from bulging
	constexpr float FarCm = 430.f, NearCm = 105.f;
	constexpr float TurnPerSecond = 14.f;

	static TAutoConsoleVariable<float> LookLight(TEXT("qr.LookLight"), 1.0f,
		TEXT("Brightness of the person in the character creator (1 = as made)."));

	// The show flags of the picture that are off: the level's weather, sky and
	// screen effects have no business in it. Names the engine does not know are skipped.
	const TCHAR* const NotInThePicture[] = {
		TEXT("Atmosphere"), TEXT("Cloud"), TEXT("Fog"), TEXT("VolumetricFog"), TEXT("SkyLighting"),
		TEXT("MotionBlur"), TEXT("DepthOfField"), TEXT("LensFlares"), TEXT("Vignette"), TEXT("Grain"),
		TEXT("LumenGlobalIllumination"), TEXT("LumenReflections"), TEXT("ScreenSpaceReflections"),
	};
}

AQRLookStage::AQRLookStage()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	bReplicates = false;
	SetCanBeDamaged(false);

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Turntable = CreateDefaultSubobject<USceneComponent>(TEXT("Turntable"));
	Turntable->SetupAttachment(RootComponent);

	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Turntable);
	// The stock mannequins face +Y in their own space.
	Body->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetGenerateOverlapEvents(false);
	Body->SetCanEverAffectNavigation(false);
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	// The camera stands on +X. Strengths are for a camera with fixed exposure:
	// the skin comes out in the middle of the range.
	Lamp(TEXT("Key"), FVector(190.0, -150.0, 235.0), 14.f, FLinearColor(1.f, .94f, .86f), true);
	Lamp(TEXT("Fill"), FVector(200.0, 185.0, 140.0), 4.5f, FLinearColor(.66f, .82f, 1.f), false);
	Lamp(TEXT("Rim"), FVector(-190.0, 95.0, 225.0), 12.f, FLinearColor(.58f, .86f, 1.f), false);

	Camera = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Camera->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	Camera->CaptureSource = SCS_FinalColorLDR;
	Camera->bCaptureEveryFrame = true;
	Camera->bCaptureOnMovement = false;
	Camera->bAlwaysPersistRenderingState = true;
	Camera->FOVAngle = QRLookStageLocal::LensDegrees;
	TArray<FEngineShowFlagsSetting> Flags;
	for (const TCHAR* Name : QRLookStageLocal::NotInThePicture)
	{
		FEngineShowFlagsSetting Off;
		Off.ShowFlagName = Name;
		Off.Enabled = false;
		Flags.Add(Off);
	}
	Camera->SetShowFlagSettings(Flags);
	// The level's own exposure follows its daylight; this picture has a fixed one.
	FPostProcessSettings& Film = Camera->PostProcessSettings;
	Film.bOverride_AutoExposureMethod = true;
	Film.AutoExposureMethod = AEM_Manual;
	Film.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Film.AutoExposureApplyPhysicalCameraExposure = false;
	Film.bOverride_AutoExposureBias = true;
	Film.AutoExposureBias = 0.f;
	Film.bOverride_VignetteIntensity = true;
	Film.VignetteIntensity = 0.f;
	Camera->PostProcessBlendWeight = 1.f;
}

UPointLightComponent* AQRLookStage::Lamp(const TCHAR* LampName, const FVector& Where, float Candela,
	const FLinearColor& Tone, bool bShadow)
{
	UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(FName(LampName));
	Light->SetupAttachment(RootComponent);
	Light->SetRelativeLocation(Where);
	Light->SetMobility(EComponentMobility::Movable);
	Light->IntensityUnits = ELightUnits::Candelas;
	Light->SetIntensity(Candela);
	Light->SetLightColor(Tone);
	Light->SetAttenuationRadius(1200.f);
	Light->SetSourceRadius(18.f);
	Light->SetCastShadows(bShadow);
	Light->SetLightingChannels(false, true, false);
	Lamps.Add(Light);
	return Light;
}

AQRLookStage* AQRLookStage::Open(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_DedicatedServer) return nullptr;
	FActorSpawnParameters How;
	How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	How.ObjectFlags |= RF_Transient;
	return World->SpawnActor<AQRLookStage>(AQRLookStage::StaticClass(),
		FVector(0.0, 0.0, QRLookStageLocal::HighUpCm), FRotator::ZeroRotator, How);
}

void AQRLookStage::OnlyHere(UPrimitiveComponent* Part) const
{
	if (!Part) return;
	Part->SetLightingChannels(false, true, false);
	Part->SetVisibleInSceneCaptureOnly(true);
}

void AQRLookStage::BeginPlay()
{
	Super::BeginPlay();
	Target = NewObject<UTextureRenderTarget2D>(this);
	Target->RenderTargetFormat = RTF_RGBA16f;
	Target->ClearColor = FLinearColor::Black;
	Target->InitAutoFormat(QRLookStageLocal::PictureW, QRLookStageLocal::PictureH);
	Target->UpdateResourceImmediate(true);
	Camera->TextureTarget = Target;
	Camera->ShowOnlyActors.Add(this);

	// Something to stand on.
	if (UStaticMesh* Disc = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")))
	{
		if (UStaticMeshComponent* Floor = QRMeshFit::Bar(this, RootComponent, Disc, FVector(0.0, 0.0, -2.0),
			FVector::ForwardVector, FVector::UpVector, FVector(130.0, 130.0, 4.0)))
		{
			QRMeshFit::Paint(Floor, FLinearColor(.035f, .05f, .065f));
			OnlyHere(Floor);
		}
	}
	OnlyHere(Body);
	PlaceCamera();
}

void AQRLookStage::Show(const FQRCharacterAppearance& Look)
{
	HeightCm = float(QRAppearance::ChoiceOf(Look).HeightCm);
	const QRAppearance::FWorn Worn = QRAppearance::WearLook(this, Body, Look, Parts);
	bHasBody = Body->GetSkeletalMeshAsset() != nullptr;
	if (Worn.bNewBody)
	{
		UAnimSequence* Idle = LoadObject<UAnimSequence>(nullptr,
			TEXT("/Game/ControlRig/Characters/Mannequins/Animations/Manny/MM_Idle.MM_Idle"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (Idle) Body->PlayAnimation(Idle, /*bLooping*/ true);
	}
	// Nobody else asks for these textures: the picture is not a player's view.
	Body->PrestreamTextures(600.f, true);
	for (UPrimitiveComponent* Part : Parts)
	{
		OnlyHere(Part);
		if (UMeshComponent* Skin = Cast<UMeshComponent>(Part)) Skin->PrestreamTextures(600.f, true);
	}
}

void AQRLookStage::Turn(float Degrees)
{
	Yaw = FRotator::NormalizeAxis(Yaw + Degrees);
	ByHandFor = 8.f;
}

void AQRLookStage::GoCloser(float To)
{
	WantClose = FMath::Clamp(To, 0.f, 1.f);
}

void AQRLookStage::PlaceCamera()
{
	// The whole person with some room, or head and shoulders.
	const float Away = FMath::Lerp(QRLookStageLocal::FarCm, QRLookStageLocal::NearCm, Close);
	const float Up = HeightCm * FMath::Lerp(.5f, .925f, Close);
	Camera->SetRelativeLocationAndRotation(FVector(Away, 0.0, Up), FRotator(0.0, 180.0, 0.0));
	Turntable->SetRelativeRotation(FRotator(0.0, Yaw, 0.0));
}

void AQRLookStage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Clock += DeltaSeconds;
	Close = FMath::FInterpTo(Close, WantClose, DeltaSeconds, 4.f);
	ByHandFor = FMath::Max(0.f, ByHandFor - DeltaSeconds);
	if (ByHandFor <= 0.f)
	{
		// The whole person goes round; a face only looks a little to both sides.
		if (WantClose < .5f) Yaw = FRotator::NormalizeAxis(Yaw + QRLookStageLocal::TurnPerSecond * DeltaSeconds);
		else Yaw = FMath::FInterpTo(Yaw, 24.f * FMath::Sin(Clock * .55f), DeltaSeconds, 2.5f);
	}
	const float Light = FMath::Clamp(QRLookStageLocal::LookLight.GetValueOnGameThread(), 0.f, 20.f);
	Camera->PostProcessSettings.AutoExposureBias = Light > 0.f ? FMath::Log2(Light) : -10.f;
	PlaceCamera();
}
