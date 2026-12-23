#include "QRFPViewComponent.h"
#include "QRAimRules.h"
#include "QRCharacter.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "Components/CapsuleComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "UObject/UnrealType.h"

UQRFPViewComponent::UQRFPViewComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	// Tick after the camera has updated so our writes win for the frame.
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UQRFPViewComponent::BeginPlay()
{
	Super::BeginPlay();

	OwnerCharacter = Cast<ACharacter>(GetOwner());

	// If the character has only one camera component, auto-grab it. Caller
	// can still override via SetCameraTarget for multi-camera setups.
	if (!CameraTarget && OwnerCharacter)
	{
		CameraTarget = OwnerCharacter->FindComponentByClass<UCameraComponent>();
	}
	if (CameraTarget)
	{
		BaseCameraRelLocation = CameraTarget->GetRelativeLocation();
		CurrentEyeZ = BaseCameraRelLocation.Z;
	}
}

void UQRFPViewComponent::SetCameraTarget(UCameraComponent* InCamera)
{
	CameraTarget = InCamera;
	if (CameraTarget)
	{
		BaseCameraRelLocation = CameraTarget->GetRelativeLocation();
		CurrentEyeZ = BaseCameraRelLocation.Z;
	}
}

void UQRFPViewComponent::SetADS(bool bAiming)
{
	bIsADS = bAiming;
}

void UQRFPViewComponent::SetAimStyle(float InZoom, float InSecondsUp)
{
	// A swap or a drop lowers the old weapon first; the view keeps its zoom
	// until it is down, or it would jump out in one frame.
	NextZoom = InZoom;
	if (AimAlpha <= 0.0f) StyleZoom = InZoom;
	StyleSecondsUp = FMath::Clamp(InSecondsUp, 0.05f, 2.0f);
}

bool UQRFPViewComponent::IsAimSteady() const
{
	return bIsADS && AimAlpha >= QRAimRules::AimedFrom;
}

bool UQRFPViewComponent::IsScopedIn() const
{
	return bIsADS && bScopeAvailable && AimAlpha >= QRAimRules::ScopeFrom;
}

float UQRFPViewComponent::GetLookScale() const
{
	if (AimAlpha <= 0.0f || !CameraTarget) return 1.0f;
	return QRAimRules::LookScale(CameraTarget->FieldOfView, BaseFOV)
		* FMath::Lerp(1.0f, ADSLookSensitivityMult, AimAlpha);
}

void UQRFPViewComponent::SetLeanInput(float Direction)
{
	LeanInput = FMath::Clamp(Direction, -1.0f, 1.0f);
}

float UQRFPViewComponent::ComputeLeanWallClamp(float DesiredLean) const
{
	if (!bClampLeanAgainstWalls || !CameraTarget || FMath::IsNearlyZero(DesiredLean))
	{
		return FMath::Abs(DesiredLean);
	}

	// Trace sideways for the full lean reach -- from the UNLEANED camera
	// base position, not the current (already-leaned) one. Tracing from
	// the leaned position creates a feedback loop: clamp pulls the camera
	// back -> next frame's trace starts further from the wall -> clamp
	// releases -> camera leans into the wall again -> rapid shake.
	FVector Origin = CameraTarget->GetComponentLocation();
	if (USceneComponent* Parent = CameraTarget->GetAttachParent())
	{
		Origin = Parent->GetComponentTransform().TransformPosition(BaseCameraRelLocation);
	}
	const FVector Right  = CameraTarget->GetRightVector();
	const float   Reach  = MaxLeanOffsetY + 6.0f; // small skin margin
	const FVector End    = Origin + Right * (DesiredLean > 0.0f ? Reach : -Reach);

	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(QRLeanClamp), false);
	if (OwnerCharacter) Params.AddIgnoredActor(OwnerCharacter);

	if (GetWorld() && GetWorld()->LineTraceSingleByChannel(Hit, Origin, End, ECC_Visibility, Params))
	{
		// Only clamp against WALL-LIKE surfaces (near-vertical normals).
		// On open terrain the sideways trace grazes sloped ground/hills,
		// and clamping against that made the lean flicker on/off every
		// frame -- the "leaning shakes the gun rapidly" bug. A near-
		// horizontal hit normal means a wall; a vertical-ish normal means
		// ground/slope, which we ignore so the lean stays smooth.
		if (FMath::Abs(Hit.Normal.Z) < 0.5f)
		{
			const float Allowed = FMath::Max(0.0f, Hit.Distance - 4.0f) / FMath::Max(Reach, 1.0f);
			return FMath::Min(FMath::Abs(DesiredLean), Allowed);
		}
	}
	return FMath::Abs(DesiredLean);
}

bool UQRFPViewComponent::QueryIsSprinting() const
{
	// Reflective bIsSprinting lookup so we don't hard-link to AQRCharacter.
	if (!OwnerCharacter) return false;
	const FBoolProperty* Prop = FindFProperty<FBoolProperty>(OwnerCharacter->GetClass(), TEXT("bIsSprinting"));
	if (!Prop) return false;
	return Prop->GetPropertyValue_InContainer(OwnerCharacter);
}

void UQRFPViewComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                        FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!CameraTarget || !OwnerCharacter) return;

	const bool bSprinting = QueryIsSprinting();
	const bool bCrouched  = OwnerCharacter->bIsCrouched;

	// ── 1. Raising the weapon, and the FOV with it ─
	// Runs on the server's copy too, so a guest's shot counts as aimed there
	// when it does here.
	AimAlpha = QRAimRules::StepAim(AimAlpha, bIsADS, StyleSecondsUp, DeltaTime);
	const bool bScopedIn = IsScopedIn();
	if (AimAlpha <= 0.0f) StyleZoom = NextZoom;

	const float Zoom = StyleZoom > 0.0f ? StyleZoom
		: 1.0f / FMath::Max(FMath::Tan(FMath::DegreesToRadians(ADSFOV * 0.5f)), 0.05f);
	const float RaisedFOV = QRAimRules::RaisedFov(BaseFOV, Zoom);
	float NewFOV;
	if (bScopedIn)
	{
		// The scope picture replaces the view at once, like an eye reaching
		// the ocular. 4x is the baseline; 8x halves it, 16x quarters it (the
		// v8 patch optics).
		NewFOV = FMath::Clamp(ScopeFOV / FMath::Max(ScopeZoomMultiplier, 1.0f), 2.0f, ScopeFOV);
	}
	else if (bWasScopedIn)
	{
		NewFOV = RaisedFOV;   // out of the ocular: back to the raised view
	}
	else if (AimAlpha > 0.0f)
	{
		// From the view the eye had at the hip: a raise out of a sprint
		// starts from the wider sprint view, not with a jump.
		HipFOV = FMath::FInterpTo(HipFOV > 0.0f ? HipFOV : BaseFOV, BaseFOV, DeltaTime, FOVInterpSpeed);
		NewFOV = FMath::Lerp(HipFOV, RaisedFOV, QRAimRules::Smooth(AimAlpha));
	}
	else
	{
		NewFOV = FMath::FInterpTo(CameraTarget->FieldOfView, bSprinting ? SprintFOV : BaseFOV,
		                          DeltaTime, FOVInterpSpeed);
		HipFOV = NewFOV;
	}
	bWasScopedIn = bScopedIn;
	CameraTarget->SetFieldOfView(NewFOV);

	// ── 2. Eye-height blend (crouch) ────────────
	// Member state only -- never read back from the camera (see header).
	if (const UCapsuleComponent* Cap = OwnerCharacter->GetCapsuleComponent())
	{
		const float HH = Cap->GetScaledCapsuleHalfHeight();
		if (LastCapsuleHalfHeight > 0.0f && !FMath::IsNearlyEqual(HH, LastCapsuleHalfHeight))
		{
			// Capsule shrank (crouch) or grew (stand): its centre -- and
			// the attached camera -- just jumped by the difference. Hold
			// the eye's world height and let the interp below ease it.
			CurrentEyeZ += (LastCapsuleHalfHeight - HH);
		}
		LastCapsuleHalfHeight = HH;
	}
	const AQRCharacter* Person = Cast<AQRCharacter>(OwnerCharacter);
	const float TargetEyeZ = Person && Person->IsProne() ? ProneEyeHeight : bCrouched ? CrouchedEyeHeight : StandingEyeHeight;
	CurrentEyeZ = FMath::FInterpTo(CurrentEyeZ, TargetEyeZ, DeltaTime, CrouchInterpSpeed);

	// ── 3. Aim camera offset ────────────────────
	// Rebuilt from the base every frame; bob and lean below add on top
	// and are gone again next frame.
	const FVector AimOffset = ADSCameraOffset * QRAimRules::Smooth(AimAlpha);
	FVector RelLoc = BaseCameraRelLocation + AimOffset;
	RelLoc.Z = CurrentEyeZ + AimOffset.Z;

	// ── 4. Head bob ─────────────────────────────
	// It fades as the weapon comes up instead of stopping dead.
	const float BobScale = 1.0f - AimAlpha;
	if (bHeadBobEnabled && BobScale > 0.0f)
	{
		// Amplitude scales with speed, frequency stays constant.
		const float Speed = OwnerCharacter->GetVelocity().Size2D();
		const float MaxSpeed = OwnerCharacter->GetCharacterMovement()
		                       ? OwnerCharacter->GetCharacterMovement()->MaxWalkSpeed * 1.5f
		                       : 600.0f;
		const float SpeedFactor = FMath::Clamp(Speed / FMath::Max(MaxSpeed, 1.0f), 0.0f, 1.0f);
		// Don't bob when essentially still.
		if (SpeedFactor > 0.05f)
		{
			BobPhase += DeltaTime * BobFrequency * (1.0f + SpeedFactor) * (2.0f * PI);
			const float BobZ = FMath::Sin(BobPhase * 2.0f) * BobAmplitudeZ * SpeedFactor;
			const float BobY = FMath::Sin(BobPhase)        * BobAmplitudeY * SpeedFactor;
			RelLoc.Z += BobZ * BobScale;
			RelLoc.Y += BobY * BobScale;
		}
	}
	else
	{
		// Reset phase when not bobbing so resuming starts at zero.
		BobPhase = 0.0f;
	}

	// ── 5. Lean ────────────────────────────────
	// Interp toward target, clamp against walls so the camera can't poke
	// through cover, then apply lateral + forward offset (relative location)
	// plus camera roll via the controller's control rotation. Roll goes
	// through the controller because FirstPersonCamera uses pawn control
	// rotation — anything we write to the camera's relative rotation gets
	// overwritten by GetCameraView each frame. Roll on the controller is
	// safe: ACharacter's bUseControllerRotationYaw only reads Yaw, so the
	// body's facing isn't affected.
	CurrentLean = FMath::FInterpTo(CurrentLean, LeanInput, DeltaTime, LeanInterpSpeed);

	float EffectiveLean = 0.0f;
	if (FMath::Abs(CurrentLean) > KINDA_SMALL_NUMBER)
	{
		const float Sign = FMath::Sign(CurrentLean);
		// Smooth the wall clamp so a moving obstruction (or trace noise)
		// eases the camera instead of snapping it -- the second half of
		// the lean-shake fix.
		const float RawClamp = ComputeLeanWallClamp(CurrentLean);
		SmoothedLeanClamp = FMath::FInterpTo(SmoothedLeanClamp, RawClamp, DeltaTime, 8.0f);
		EffectiveLean = Sign * SmoothedLeanClamp;
		RelLoc.Y += EffectiveLean * MaxLeanOffsetY;
		RelLoc.X += -FMath::Abs(EffectiveLean) * MaxLeanOffsetX;
	}
	else
	{
		SmoothedLeanClamp = 0.0f;
	}

	if (AController* C = OwnerCharacter->GetController())
	{
		FRotator CR = C->GetControlRotation();
		CR.Roll = EffectiveLean * MaxLeanRollDeg;

		// ── 6. Drift of the aim ─────────────────
		// It moves the view itself, so the shot goes where the sights are.
		if (OwnerCharacter->IsLocallyControlled())
		{
			SwaySeconds = AimAlpha > 0.0f ? SwaySeconds + DeltaTime : 0.0f;
			float Yaw = 0.0f, PitchUp = 0.0f;
			QRAimRules::SwayAt(SwaySeconds, Yaw, PitchUp);
			// From nothing at the start, so raising a gun never jolts the view.
			const float Size = SwayDegrees * AimAlpha * FMath::Min(SwaySeconds, 1.0f);
			const FVector2D Sway(Yaw * Size, PitchUp * Size);
			CR.Yaw   += Sway.X - LastSway.X;
			CR.Pitch += Sway.Y - LastSway.Y;
			LastSway = Sway;
		}
		C->SetControlRotation(CR);
	}

	CameraTarget->SetRelativeLocation(RelLoc);
}


void UQRFPViewComponent::SetScopeAvailable(bool bHasScope)
{
	bScopeAvailable = bHasScope;
}


void UQRFPViewComponent::SetScopeZoomMultiplier(float Mult)
{
	ScopeZoomMultiplier = FMath::Clamp(Mult, 1.0f, 16.0f);
}
