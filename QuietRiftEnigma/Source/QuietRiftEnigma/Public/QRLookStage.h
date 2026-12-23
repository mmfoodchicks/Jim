#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRTypes.h"
#include "QRLookStage.generated.h"

class UPointLightComponent;
class UPrimitiveComponent;
class USceneCaptureComponent2D;
class USkeletalMeshComponent;
class UTextureRenderTarget2D;

/**
 * The turning person in the character creator: a body, three lamps and a camera
 * far above the map, on this machine only. The lamps shine on nothing else (a
 * lighting channel of their own), nothing else is in the picture, and the world
 * cannot see any of it, so it looks the same in the menu, at noon and at night.
 *
 * qr.LookLight 1.0 makes the picture brighter or darker.
 */
UCLASS(NotPlaceable, NotBlueprintable)
class QUIETRIFTENIGMA_API AQRLookStage : public AActor
{
	GENERATED_BODY()

public:
	AQRLookStage();
	static AQRLookStage* Open(const UObject* WorldContext);

	void Show(const FQRCharacterAppearance& Look);
	// By hand: the person stops turning by itself for a while.
	void Turn(float Degrees);
	// 0 the whole person, 1 the face. The camera moves there by itself.
	void GoCloser(float To);
	float Closeness() const { return WantClose; }

	UTextureRenderTarget2D* Picture() const { return Target; }
	// False: not even a mannequin in this project, so there is nothing to look at.
	bool HasBody() const { return bHasBody; }

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<USceneComponent> Turntable;
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> Body;
	UPROPERTY() TObjectPtr<USceneCaptureComponent2D> Camera;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lamps;
	UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> Target;
	UPROPERTY(Transient) TArray<TObjectPtr<UPrimitiveComponent>> Parts;

	UPointLightComponent* Lamp(const TCHAR* LampName, const FVector& Where, float Candela, const FLinearColor& Tone, bool bShadow);
	void OnlyHere(UPrimitiveComponent* Part) const;
	void PlaceCamera();

	bool bHasBody = false;
	float HeightCm = 175.f;
	float Yaw = 25.f;
	float Close = 0.f;
	float WantClose = 0.f;
	float ByHandFor = 0.f;   // seconds left of not turning by itself
	float Clock = 0.f;
};
