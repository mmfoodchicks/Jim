#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Prologue/QRPrologueSceneRules.h"
#include "QRSpaceBackdrop.generated.h"

class UDirectionalLightComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
class UTexture2D;

/**
 * Everything outside the ship's windows (PROLOGUE_DESIGN.md 3.3): stars, the
 * moon Semele, Jupiter and the sun, all as far away as the camera lets them be;
 * the ring ahead, close enough to shift as you walk; and for the way down the
 * sky, the cloud and the ground. While the ring spins the sky turns once in
 * 21.2 seconds, and the sun's light turns with it.
 *
 * Its frame has X out of the window, Y to the right, Z up to the hub. Pictures
 * are worked out a few rows per frame while the title card is up. Every part is
 * optional: with the engine's material missing the window is black and the
 * scene goes on.
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRSpaceBackdrop : public AActor
{
	GENERATED_BODY()

public:
	AQRSpaceBackdrop();

	// 1 = the ring at its 0.90 g, 0 = the stars stand still. Reached over so many seconds.
	void SetSpinRate(float Rate, float OverSeconds);
	// Kilometres to the middle of the moon: how big it hangs there.
	void SetRangeKm(float Kilometres, float OverSeconds = 0.f);
	// Ship (turning), NightSide, Space, Descent, Black.
	void SetStage(FName StageName);
	// The outside's own frame. In the bay it turns round the cradle; after the release it stands still.
	void SetFrame(const FTransform& Outside);
	FTransform GetFrame() const { return Frame; }
	// The window's frame before anything moves.
	static FTransform RestFrame(const FVector& Origin) { return FTransform(FRotator(0.f, 90.f, 0.f), Origin); }

	// The ring ahead is torn off and flies as wreckage from now on. Gives its place in the frame.
	void LoseTheRing();
	// Seconds of the fall, for the colours of the way down.
	void SetFallSeconds(float Seconds) { FallSeconds = Seconds; }
	// A dome of light behind the horizon, without a sound.
	void FarFlash(float Hold, float SoftRise, bool bReduced);

	// Direction the sunlight travels, in the frame.
	FVector SunTravels() const { return -SunWay; }

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	enum class EStage : uint8 { Ship, NightSide, Descent, Black };

	// A picture on its way, a few rows a frame.
	struct FPainting
	{
		int32 W = 0, H = 0, Row = 0;
		TArray<FLinearColor> Pixels;
		TFunction<FLinearColor(double, double)> Tone;   // across and down, 0..1
		TFunction<void(const FPainting&)> Done;
	};
	TArray<FPainting> Paintings;
	void Paint(int32 W, int32 H, TFunction<FLinearColor(double, double)> Tone, TFunction<void(const FPainting&)> Done);
	void TickPaintings();

	UPROPERTY() TObjectPtr<USceneComponent> Sky;        // follows the camera, turns with the frame and the spin
	UPROPERTY() TObjectPtr<USceneComponent> Level;      // follows the camera, turns with the frame only
	UPROPERTY() TObjectPtr<USceneComponent> Land;       // stands in the frame, under the pod
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> Fill;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Stars;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Moon;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Jupiter;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> SunDisc;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Dome;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Afterglow;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> RingAhead;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> SpineAhead;
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Ground;    // far, middle, near
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Cloud;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Growth;

	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> StarDyes;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> GroundDyes;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> CloudDyes;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MoonDye;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> JupiterDye;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> DomeDye;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> AfterglowDye;

	UPROPERTY() TObjectPtr<UTexture2D> MoonPicture;
	UPROPERTY() TObjectPtr<UTexture2D> JupiterPicture;
	UPROPERTY() TObjectPtr<UTexture2D> DomePicture;
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> Others;

	TArray<FLinearColor> MoonBare, JupiterBare;         // before the sun shines on them
	TArray<FLinearColor> StarTones;

	EStage Stage = EStage::Ship;
	FTransform Frame;
	QRPrologueScene::FRamp Spin, Range;
	double Turned = 0.0;                                // radians the sky has gone round
	double RingTurned = 0.0;
	FVector SunWay = FVector::ForwardVector, MoonWay = FVector::ForwardVector, JupiterWay = FVector::ForwardVector;
	float FallSeconds = 0.f;
	float DomeAir = -1.f;
	float FlashAge = -1.f, FlashHold = 0.f, FlashSoft = 0.f;
	bool bFlashReduced = false;
	bool bRingLost = false;
	bool bLandBuilt = false;

	void BuildStars();
	void BuildBalls();
	void BuildShipAhead();
	void BuildLand();
	void Shine();                                       // sunlight on the two balls
	void PlaceBalls();
	void RedoDome(float Air);
	void DimStars(float Share);
	static FVector Way(double Pitch, double Yaw);
	FVector CameraPlace() const;
};
