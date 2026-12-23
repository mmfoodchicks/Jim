#include "Prologue/QRScreenFX.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace QRScreenFXLook
{
	static constexpr int32 Layer = 30;                 // above the HUD, below objective, subtitles and menus
	static constexpr float RestingVignette = 0.4f;     // the engine's own
	static const FLinearColor Warning(1.f, 0.16f, 0.10f, 1.f);
}

int32 UQRScreenFXWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 Top = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	const float W = float(Size.X), H = float(Size.Y);
	if (W < 1.f || H < 1.f) return Top;
	const FSlateBrush* Flat = FCoreStyle::Get().GetBrush("WhiteBrush");
	const auto Block = [&](float X, float Y, float Wide, float High, const FLinearColor& Tone)
	{
		if (Wide <= 0.f || High <= 0.f || Tone.A <= 0.001f) return;
		FSlateDrawElement::MakeBox(OutDrawElements, Top, AllottedGeometry.ToPaintGeometry(FVector2f(Wide, High),
			FSlateLayoutTransform(FVector2f(X, Y))), Flat, ESlateDrawEffect::None, Tone);
	};

	++Top;
	if (bTrackSeen && !Track.IsEmpty())
	{
		// Four corners round the thing, the numbers to their right.
		const float Half = FMath::Clamp(TrackHalf * H, 22.f, 0.42f * H), Arm = 0.42f * Half, Pen = 2.f;
		const FVector2f At(float(TrackAt.X) * W, float(TrackAt.Y) * H);
		for (const float SX : { -1.f, 1.f })
		{
			for (const float SY : { -1.f, 1.f })
			{
				const float X = At.X + SX * Half, Y = At.Y + SY * Half;
				Block(SX < 0.f ? X : X - Arm, Y - 0.5f * Pen, Arm, Pen, QRScreenFXLook::Warning);
				Block(X - 0.5f * Pen, SY < 0.f ? Y : Y - Arm, Pen, Arm, QRScreenFXLook::Warning);
			}
		}
		FSlateDrawElement::MakeText(OutDrawElements, Top, AllottedGeometry.ToPaintGeometry(FVector2f(520.f, 24.f),
			FSlateLayoutTransform(FVector2f(At.X + Half + 12.f, At.Y - Half - 4.f))), Track,
			FCoreStyle::GetDefaultFontStyle("Mono", 13), ESlateDrawEffect::None, QRScreenFXLook::Warning);
	}
	++Top;
	Block(0.f, 0.f, W, H, Veil);
	Block(0.f, 0.f, W, H, FLinearColor(1.f, 1.f, 1.f, White));
	++Top;
	if (LidsShut > 0.f)
	{
		// The upper lid does most of the way.
		const float Shut = LidsShut * H;
		Block(0.f, 0.f, W, 0.62f * Shut, FLinearColor::Black);
		Block(0.f, H - 0.38f * Shut - 1.f, W, 0.38f * Shut + 1.f, FLinearColor::Black);
	}
	return Top;
}

AQRScreenFX::AQRScreenFX()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	bReplicates = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

bool AQRScreenFX::Play(const FQRPrologueBeatRow& Row)
{
	// Read each time: the settings can be changed from the pause menu in the middle of it.
	bLessShake = FQRPrologueSettings::GetBool(TEXT("ReduceCameraShake"), false);
	bLessFlash = FQRPrologueSettings::GetBool(TEXT("ReduceFlashing"), false);
	switch (Row.Action)
	{
	case EQRBeatAction::Blur:      Blur.Go(Row.A, Row.B); return true;
	case EQRBeatAction::Vignette:  Dark.Go(Row.A, Row.B); return true;
	case EQRBeatAction::Chromatic: Fringe.Go(Row.A, Row.B); return true;
	case EQRBeatAction::Blink:
		BlinkAge = 0.f;
		BlinkShut = Row.A; BlinkBlack = Row.B; BlinkOpen = Row.C;
		return true;
	case EQRBeatAction::Flash:
		FlashAge = 0.f;
		FlashHold = Row.A; FlashSoft = Row.C;
		return true;
	case EQRBeatAction::Shake:
		ShakeAge = 0.f;
		ShakeStrength = Row.A; ShakeSeconds = Row.B;
		return true;
	case EQRBeatAction::FovPulse:
		BreathAge = Row.A > 0.f ? 0.f : -1.f;
		BreathDegrees = Row.A; BreathHz = Row.B; BreathSeconds = Row.C;
		return true;
	default:
		return false;
	}
}

void AQRScreenFX::Clear()
{
	Blur.Set(0.0);
	Dark.Set(0.0);
	Fringe.Set(0.0);
	BlinkAge = FlashAge = ShakeAge = BreathAge = -1.f;
	VeilTone = FLinearColor::Transparent;
	Bracket.Reset();
	bExposureHeld = false;
	if (Over)
	{
		Over->LidsShut = Over->White = 0.f;
		Over->Veil = FLinearColor::Transparent;
		Over->Track.Reset();
		Over->bTrackSeen = false;
		Over->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void AQRScreenFX::HoldExposure(float EV, float OverSeconds)
{
	if (bExposureHeld) Exposure.Go(EV, OverSeconds);
	else Exposure.Set(EV);
	bExposureHeld = true;
}

void AQRScreenFX::SetVeil(const FLinearColor& Tone, float Alpha)
{
	VeilTone = FLinearColor(Tone.R, Tone.G, Tone.B, FMath::Clamp(Alpha, 0.f, 1.f));
}

void AQRScreenFX::EnsureOverlay()
{
	if (Over) return;
	APlayerController* Controller = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!Controller) return;
	Over = CreateWidget<UQRScreenFXWidget>(Controller, UQRScreenFXWidget::StaticClass());
	if (Over) Over->AddToViewport(QRScreenFXLook::Layer);
}

void AQRScreenFX::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	using namespace QRPrologueScene;
	Clock += DeltaSeconds;
	for (FRamp* One : { &Blur, &Dark, &Fringe, &Exposure }) One->Tick(DeltaSeconds);
	for (float* Age : { &BlinkAge, &FlashAge, &ShakeAge, &BreathAge })
	{
		if (*Age >= 0.f) *Age += DeltaSeconds;
	}

	const float Shut = BlinkAge < 0.f ? 0.f : float(Lids(BlinkAge, BlinkShut, BlinkBlack, BlinkOpen));
	const float Glare = FlashAge < 0.f ? 0.f : float(FlashWhite(FlashAge, FlashHold, FlashSoft, bLessFlash));
	const bool bShown = Shut > 0.f || Glare > 0.001f || VeilTone.A > 0.001f || !Bracket.IsEmpty();
	if (!bShown)
	{
		if (Over) Over->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	EnsureOverlay();
	if (!Over) return;
	Over->SetVisibility(ESlateVisibility::HitTestInvisible);
	Over->LidsShut = Shut;
	Over->White = Glare;
	Over->Veil = VeilTone;
	Over->Track = Bracket;
	Over->bTrackSeen = false;
	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	int32 PixelsX = 0, PixelsY = 0;
	if (!Bracket.IsEmpty() && Controller) Controller->GetViewportSize(PixelsX, PixelsY);
	if (PixelsX > 0 && PixelsY > 0)
	{
		FVector Eye;
		FRotator Look;
		Controller->GetPlayerViewPoint(Eye, Look);
		FVector2D Pixel;
		// Behind the eyes there is nothing to frame.
		if (FVector::DotProduct(BracketAt - Eye, Look.Vector()) > 0.0 && Controller->ProjectWorldLocationToScreen(BracketAt, Pixel, true))
		{
			Over->bTrackSeen = true;
			Over->TrackAt = FVector2D(Pixel.X / PixelsX, Pixel.Y / PixelsY);
			// Half the angle it fills, against the half angle of a picture 90 degrees wide.
			const double Reach = FMath::Max(1.0, FVector::Dist(Eye, BracketAt));
			Over->TrackHalf = float(0.5 * 1.35 * (BracketRadius / Reach) * PixelsX / PixelsY);
		}
	}
	Over->Redraw();
}

void AQRScreenFX::Apply(UCameraComponent* Eye, float Fov, const FRotator& Facing, const FVector& Place)
{
	if (!Eye) return;
	using namespace QRPrologueScene;
	const double Force = ShakeAge < 0.f ? 0.0 : ShakeStrength * ShakeNow(ShakeAge, ShakeSeconds) * (bLessShake ? ReducedShake : 1.0);
	const FShake Jolt = ShakeAt(Clock, Force);
	const double Breath = BreathAge < 0.f || bLessShake ? 0.0 : BreathFov(BreathAge, BreathDegrees, BreathHz, BreathSeconds);
	Eye->SetFieldOfView(float(Fov + Breath));
	// The eyes' own turn first, the shaking inside it.
	const FQuat Turned = Facing.Quaternion() * FRotator(Jolt.Pitch, Jolt.Yaw, Jolt.Roll).Quaternion();
	Eye->SetRelativeLocationAndRotation(Place + FVector(0.0, 0.0, Jolt.Up), Turned);

	FPostProcessSettings& Sight = Eye->PostProcessSettings;
	Sight.bOverride_VignetteIntensity = true;
	Sight.VignetteIntensity = QRScreenFXLook::RestingVignette + 1.4f * float(Dark.Value());
	Sight.bOverride_SceneFringeIntensity = true;
	Sight.SceneFringeIntensity = 5.f * float(Fringe.Value());

	// Eyes out of focus: the lens looks at something a hand's breadth away.
	const double Soft = Blur.Value();
	const bool bSoft = Soft > 0.01;
	Sight.bOverride_DepthOfFieldFocalDistance = bSoft;
	Sight.bOverride_DepthOfFieldFstop = bSoft;
	Sight.bOverride_DepthOfFieldMinFstop = bSoft;
	Sight.bOverride_DepthOfFieldSensorWidth = bSoft;
	if (bSoft)
	{
		Sight.DepthOfFieldFocalDistance = 20.f;
		Sight.DepthOfFieldFstop = float(BlurFStop(Soft));
		Sight.DepthOfFieldMinFstop = 0.f;
		Sight.DepthOfFieldSensorWidth = 24.576f;
	}

	if (bExposureHeld)
	{
		Sight.bOverride_AutoExposureMinBrightness = true;
		Sight.bOverride_AutoExposureMaxBrightness = true;
		Sight.bOverride_AutoExposureBias = true;
		Sight.AutoExposureMinBrightness = Sight.AutoExposureMaxBrightness = float(Exposure.Value());
		Sight.AutoExposureBias = 0.f;
	}
}

void AQRScreenFX::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Clear();
	if (Over) Over->RemoveFromParent();
	Over = nullptr;
	Super::EndPlay(EndPlayReason);
}
