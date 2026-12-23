#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/Actor.h"
#include "Prologue/QRPrologueSceneRules.h"
#include "Prologue/QRPrologueTypes.h"
#include "QRScreenFX.generated.h"

class UCameraComponent;

// What lies over the whole picture: eyelids, a flash, cloud, and the window's
// collision bracket with its line of numbers. Below the subtitles (Z 30).
UCLASS()
class QUIETRIFTENIGMA_API UQRScreenFXWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	float LidsShut = 0.f;                               // 0 open .. 1 shut
	float White = 0.f;
	FLinearColor Veil = FLinearColor::Transparent;
	FString Track;                                      // the bracket's text; empty = no bracket
	bool bTrackSeen = false;
	FVector2D TrackAt = FVector2D::ZeroVector;          // share of the screen, 0..1
	float TrackHalf = 0.f;                              // half the bracket, as a share of the screen's height

	void Redraw() { Invalidate(EInvalidateWidgetReason::Paint); }

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
};

/**
 * The prologue's screen effects: blur, vignette, colour fringe, blink, flash,
 * breathing field of view, shaking. The cinematic owns one, hands it the
 * table's beats and lets it work on whichever camera is live. It obeys the
 * settings ReduceCameraShake (a quarter of the shaking, no breathing) and
 * ReduceFlashing (one slow, weaker swell). When it goes, the screen is clean.
 */
UCLASS(NotPlaceable)
class QUIETRIFTENIGMA_API AQRScreenFX : public AActor
{
	GENERATED_BODY()

public:
	AQRScreenFX();

	// True when the beat was one of its own.
	bool Play(const FQRPrologueBeatRow& Row);
	// Everything off at once.
	void Clear();

	// Fixed exposure (EV100), reached over so many seconds; the camera's own until this is called.
	void HoldExposure(float EV, float OverSeconds);

	void SetVeil(const FLinearColor& Tone, float Alpha);
	void SetBracket(const FString& Text) { Bracket = Text; }
	// Where the thing in the bracket is, and how big.
	void SetBracketAt(const FVector& World, double Radius) { BracketAt = World; BracketRadius = Radius; }

	// Writes this frame's look into the camera: lens, exposure, and Facing (its
	// rotation in its parent) with the shaking on top.
	void Apply(UCameraComponent* Eye, float Fov, const FRotator& Facing, const FVector& Place);

	bool IsShakeReduced() const { return bLessShake; }

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY() TObjectPtr<UQRScreenFXWidget> Over;

	QRPrologueScene::FRamp Blur, Dark, Fringe, Exposure;
	bool bExposureHeld = false;
	bool bLessShake = false, bLessFlash = false;
	float Clock = 0.f;

	float BlinkAge = -1.f, BlinkShut = 0.f, BlinkBlack = 0.f, BlinkOpen = 0.f;
	float FlashAge = -1.f, FlashHold = 0.f, FlashSoft = 0.f;
	float ShakeAge = -1.f, ShakeSeconds = 0.f, ShakeStrength = 0.f;
	float BreathAge = -1.f, BreathDegrees = 0.f, BreathHz = 0.f, BreathSeconds = 0.f;

	FLinearColor VeilTone = FLinearColor::Transparent;
	FString Bracket;
	FVector BracketAt = FVector::ZeroVector;
	double BracketRadius = 0.0;

	void EnsureOverlay();
};
