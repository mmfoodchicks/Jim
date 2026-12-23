#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "QRProneRules.h"
#include "QRFPViewComponent.generated.h"

class UCameraComponent;
class ACharacter;

/**
 * First-person camera polish component. Drop on AQRCharacter (or any
 * ACharacter subclass) and point CameraTarget at the FirstPersonCamera.
 * Adds the four bits the base camera doesn't:
 *
 *   1. Sprint FOV punch — FOV widens when sprinting, returns when stopping.
 *   2. Aiming — how far the weapon is raised (GetAimAlpha), the narrower
 *      FOV, the scope picture and the drift of a held aim. The character
 *      brings the weapon model to the eye with the same alpha.
 *   3. Crouch view-height blend — eye height interpolates instead of snapping.
 *   4. Head bob — gentle vertical + lateral camera offset while moving.
 *
 * State inputs the component reads:
 *   - Owner ACharacter velocity (for head bob amplitude)
 *   - Owner's crouch state (ACharacter::bIsCrouched)
 *   - bIsSprinting, polled via reflection so we don't need to hard-link
 *     to AQRCharacter
 *   - SetADS(bAiming) called by weapon code when the player aims
 *
 * The component does NOT modify input bindings or movement speed —
 * AQRCharacter already handles those. This component only paints the
 * camera; the rest of the character is unaffected.
 */
UCLASS(ClassGroup=(QuietRift), meta=(BlueprintSpawnableComponent))
class QUIETRIFTENIGMA_API UQRFPViewComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRFPViewComponent();

	// ── Tuning ───────────────────────────────
	// Base FOV when standing/walking, not aiming.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FP View",
		meta = (ClampMin = "60", ClampMax = "120"))
	float BaseFOV = 90.0f;

	// FOV while sprinting — small widening sells speed.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FP View",
		meta = (ClampMin = "60", ClampMax = "130"))
	float SprintFOV = 100.0f;

	// FOV while aiming down iron sights, or a red dot, for a player whose
	// base FOV is 90: the eye leaning in, not a magnifier. Another base FOV
	// narrows by the same factor.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FP View",
		meta = (ClampMin = "20", ClampMax = "90"))
	float ADSFOV = 60.0f;

	// FOV when ADSing with a long-range scope equipped (~4× magnification).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FP View",
		meta = (ClampMin = "5", ClampMax = "60"))
	float ScopeFOV = 20.0f;

	// True while the held weapon carries a scope attachment. Set by
	// AQRCharacter when the active hand-slot item changes. ADS while
	// this is true uses ScopeFOV / ScopeZoomMultiplier + shows the scope
	// overlay widget.
	UPROPERTY(BlueprintReadOnly, Category = "FP View")
	bool bScopeAvailable = false;

	// Magnification multiplier for the currently-equipped scope. 1.0 is
	// the baseline (uses ScopeFOV as-is); a 16× optic narrows further by
	// dividing ScopeFOV by the multiplier above 4× (the v8 patch's 8X
	// and 16X scopes). Set by AQRCharacter when the held weapon or its
	// optic changes.
	UPROPERTY(BlueprintReadOnly, Category = "FP View")
	float ScopeZoomMultiplier = 1.0f;

	UFUNCTION(BlueprintCallable, Category = "FP View")
	void SetScopeAvailable(bool bHasScope);

	UFUNCTION(BlueprintCallable, Category = "FP View")
	void SetScopeZoomMultiplier(float Mult);

	// How fast FOV interpolates between states (units = lerp speed; ~6 is snappy).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FP View",
		meta = (ClampMin = "0.5", ClampMax = "30"))
	float FOVInterpSpeed = 6.0f;

	// ── Eye height (relative to capsule center, +Z up) ─
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FP View")
	float StandingEyeHeight = 64.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FP View")
	float CrouchedEyeHeight = 30.0f;

	// Lying flat: against the middle of the capsule as well, a little below it.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FP View")
	float ProneEyeHeight = QRProne::EyeHeight();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FP View",
		meta = (ClampMin = "0.5", ClampMax = "30"))
	float CrouchInterpSpeed = 8.0f;

	// ── Head bob ────────────────────────────
	// Vertical bob amplitude in cm at full sprint speed.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FP View|HeadBob",
		meta = (ClampMin = "0", ClampMax = "5"))
	float BobAmplitudeZ = 0.9f;

	// Lateral bob amplitude in cm.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FP View|HeadBob",
		meta = (ClampMin = "0", ClampMax = "5"))
	float BobAmplitudeY = 0.5f;

	// Bob frequency at full sprint speed (Hz). Slower than a real footstep
	// rhythm so the camera doesn't read as "twitchy."
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FP View|HeadBob",
		meta = (ClampMin = "0.5", ClampMax = "8"))
	float BobFrequency = 1.4f;

	// Disable bob entirely (e.g. cinematics).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FP View|HeadBob")
	bool bHeadBobEnabled = true;

	// ── Aiming ────────────────────────────────
	// Camera-local shift at full aim. Zero: the weapon comes to the eye, the
	// eye does not go to the weapon (it used to slide 9 cm to the right,
	// weapon and all, and the shot with it).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FP View")
	FVector ADSCameraOffset = FVector::ZeroVector;

	// Mouse-look multiplier while aiming, on top of the slowdown that comes
	// with the narrower view (GetLookScale).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FP View",
		meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float ADSLookSensitivityMult = 0.9f;

	// ── Lean ─────────────────────────────────
	// Camera roll when fully leaned. Positive value = camera rolls toward
	// the lean side (right lean rolls camera clockwise from player POV).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FP View|Lean",
		meta = (ClampMin = "0", ClampMax = "45"))
	float MaxLeanRollDeg = 16.0f;

	// Lateral camera offset (cm) when fully leaned — lets the player
	// physically peek past cover instead of just rotating the camera.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FP View|Lean",
		meta = (ClampMin = "0", ClampMax = "60"))
	float MaxLeanOffsetY = 22.0f;

	// Forward dip — small forward shift to mimic the player tilting their
	// head out from cover. Mostly cosmetic.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FP View|Lean",
		meta = (ClampMin = "0", ClampMax = "10"))
	float MaxLeanOffsetX = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FP View|Lean",
		meta = (ClampMin = "0.5", ClampMax = "30"))
	float LeanInterpSpeed = 10.0f;

	// If true, a sideways trace from the camera detects walls and caps the
	// effective lean so the camera doesn't clip through geometry.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FP View|Lean")
	bool bClampLeanAgainstWalls = true;

	// ── Runtime API ──────────────────────────

	// Tell the component which camera to drive. Usually called from BeginPlay
	// after the parent character has constructed its FirstPersonCamera.
	UFUNCTION(BlueprintCallable, Category = "FP View")
	void SetCameraTarget(UCameraComponent* InCamera);

	// Toggle aiming-down-sights state (called by weapon code).
	UFUNCTION(BlueprintCallable, Category = "FP View")
	void SetADS(bool bAiming);

	// The player holds aim. The weapon may still be on its way up.
	UFUNCTION(BlueprintPure, Category = "FP View")
	bool IsADS() const { return bIsADS; }

	// 0 = at the hip, 1 = at the eye.
	UFUNCTION(BlueprintPure, Category = "FP View")
	float GetAimAlpha() const { return AimAlpha; }

	// The weapon is up: shots count as aimed.
	UFUNCTION(BlueprintPure, Category = "FP View")
	bool IsAimSteady() const;

	// Looking through a scope: the overlay is on and the model is hidden.
	UFUNCTION(BlueprintPure, Category = "FP View")
	bool IsScopedIn() const;

	// What the held item does when it is raised. Zoom 0 = iron sights (ADSFOV).
	void SetAimStyle(float InZoom, float InSecondsUp);

	// Degrees the aim drifts right now; the local player's character sets it.
	void SetSwayDegrees(float Degrees) { SwayDegrees = Degrees; }

	// How much slower the mouse turns at the present zoom (1 = not at all).
	float GetLookScale() const;

	// Set the desired lean direction: -1 = left, 0 = center, +1 = right.
	// Held-key handlers should call this with +/-1 on press and 0 on release.
	UFUNCTION(BlueprintCallable, Category = "FP View|Lean")
	void SetLeanInput(float Direction);

	UFUNCTION(BlueprintPure, Category = "FP View|Lean")
	float GetCurrentLean() const { return CurrentLean; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                            FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY()
	TObjectPtr<UCameraComponent> CameraTarget = nullptr;

	UPROPERTY()
	TObjectPtr<ACharacter> OwnerCharacter = nullptr;

	// Cached default location of the camera relative to its parent — we
	// add ADS offset to this, never overwrite the authored transform.
	FVector BaseCameraRelLocation = FVector::ZeroVector;

	bool  bIsADS = false;
	float AimAlpha = 0.0f;
	float StyleZoom = 0.0f;         // 0 = iron sights
	float NextZoom = 0.0f;          // taken once the weapon is down
	float HipFOV = 0.0f;            // the view when the raise began; 0 = not measured yet
	float StyleSecondsUp = 0.24f;
	bool  bWasScopedIn = false;

	// Drift of the aim. The last offset is remembered so only the change is
	// added to the view and nothing is left behind afterwards.
	float SwayDegrees = 0.0f;
	float SwaySeconds = 0.0f;
	FVector2D LastSway = FVector2D::ZeroVector;

	// Internal state for time-driven head bob phase.
	float BobPhase = 0.0f;

	// Target lean (-1..+1) set by input; CurrentLean is interpolated toward it.
	float LeanInput = 0.0f;
	float CurrentLean = 0.0f;

	// Wall-clamp smoothing state (anti-shake) -- see TickComponent.
	float SmoothedLeanClamp = 0.0f;

	// Smoothed camera state. Kept here, never read back from the camera:
	// reading the camera's own relative location as the interp base fed
	// last frame's lean/bob/ADS offsets back in, so they accumulated to
	// offset/k (about 1 m of lean at 60 fps, 2 m at 120 fps).
	float CurrentEyeZ = 0.0f;

	// Capsule half-height last frame. Crouch snaps the capsule centre (and
	// the camera attached to it) down instantly; the delta is folded into
	// CurrentEyeZ so the eye eases instead of popping.
	float LastCapsuleHalfHeight = -1.0f;

	// Read bIsSprinting reflectively so we don't have a hard dep on AQRCharacter.
	bool QueryIsSprinting() const;

	// Cast a short trace from the camera in the lean direction and return
	// the clamped lean magnitude (1.0 = full lean allowed, 0.0 = blocked).
	float ComputeLeanWallClamp(float DesiredLean) const;
};
