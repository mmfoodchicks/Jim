#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/UObjectGlobals.h"
#include "Engine/EngineTypes.h"
#include "Components/ActorComponent.h"
#include "Components/PrimitiveComponent.h"
struct FCollisionShape; class APhysicsVolume; class UPrimitiveComponent; class USceneComponent; struct FCollisionQueryParams; struct FCollisionResponseParams;
enum class EPlaneConstraintAxisSetting : uint8 { Custom, X, Y, Z, UseGlobalPhysicsSetting };
class UMovementComponent : public UActorComponent
{
	UE_STUB_CLASS(UMovementComponent, UActorComponent) UMovementComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() uint8 bAutoRegisterPhysicsVolumeUpdates:1; UPROPERTY() uint8 bAutoRegisterUpdatedComponent:1; UPROPERTY() uint8 bAutoUpdateTickRegistration:1; UPROPERTY() uint8 bComponentShouldUpdatePhysicsVolume:1; UPROPERTY() uint8 bConstrainToPlane:1; UPROPERTY() uint8 bSnapToPlaneAtStart:1; UPROPERTY() uint8 bTickBeforeOwner:1; UPROPERTY() uint8 bUpdateOnlyIfRendered:1; EMoveComponentFlags MoveComponentFlags;
	UPROPERTY() TObjectPtr<USceneComponent> UpdatedComponent; UPROPERTY() TObjectPtr<UPrimitiveComponent> UpdatedPrimitive; UPROPERTY() FVector Velocity;
private:
	bool bInInitializeComponent; bool bInOnRegister; UPROPERTY() EPlaneConstraintAxisSetting PlaneConstraintAxisSetting;
#if WITH_EDITORONLY_DATA
	uint8 bEditorWarnedStaticMobilityMove:1;
#endif
protected:
	UPROPERTY() FVector PlaneConstraintNormal; UPROPERTY() FVector PlaneConstraintOrigin;
public:
	virtual void AddRadialForce(const FVector& Origin, float Radius, float Strength, ERadialImpulseFalloff Falloff); virtual void AddRadialImpulse(const FVector& Origin, float Radius, float Strength, ERadialImpulseFalloff Falloff, bool bVelChange); virtual FVector ComputeSlideVector(const FVector& Delta, const float Time, const FVector& Normal, const FHitResult& Hit) const;
	UFUNCTION() virtual FVector ConstrainDirectionToPlane(FVector Direction) const; UFUNCTION() virtual FVector ConstrainLocationToPlane(FVector Location) const; UFUNCTION() virtual FVector ConstrainNormalToPlane(FVector Normal) const; UFUNCTION() virtual float GetGravityZ() const; UFUNCTION() virtual float GetMaxSpeed() const; virtual FVector GetPenetrationAdjustment(const FHitResult& Hit) const;
	UFUNCTION() virtual APhysicsVolume* GetPhysicsVolume() const; UFUNCTION() EPlaneConstraintAxisSetting GetPlaneConstraintAxisSetting() const; UFUNCTION() const FVector& GetPlaneConstraintNormal() const; UFUNCTION() const FVector& GetPlaneConstraintOrigin() const; virtual void HandleImpact(const FHitResult& Hit, float TimeSlice = 0.f, const FVector& MoveDelta = FVector::ZeroVector);
	virtual void InitCollisionParams(FCollisionQueryParams& OutParams, FCollisionResponseParams& OutResponseParam) const; UFUNCTION() virtual bool IsExceedingMaxSpeed(float MaxSpeed) const; virtual bool IsInWater() const; UFUNCTION() bool K2_MoveUpdatedComponent(FVector Delta, FRotator NewRotation, FHitResult& OutHit, bool bSweep = true, bool bTeleport = false);
	bool MoveUpdatedComponent(const FVector& Delta, const FRotator& NewRotation, bool bSweep, FHitResult* OutHit = nullptr, ETeleportType Teleport = ETeleportType::None); bool MoveUpdatedComponent(const FVector& Delta, const FQuat& NewRotation, bool bSweep, FHitResult* OutHit = nullptr, ETeleportType Teleport = ETeleportType::None); virtual void OnTeleported();
	virtual bool OverlapTest(const FVector& Location, const FQuat& RotationQuat, const ECollisionChannel CollisionChannel, const FCollisionShape& CollisionShape, const AActor* IgnoreActor) const; virtual void PhysicsVolumeChanged(APhysicsVolume* NewVolume); bool ResolvePenetration(const FVector& Adjustment, const FHitResult& Hit, const FRotator& NewRotation);
	bool ResolvePenetration(const FVector& Adjustment, const FHitResult& Hit, const FQuat& NewRotation); virtual bool SafeMoveUpdatedComponent(const FVector& Delta, const FQuat& NewRotation, bool bSweep, FHitResult& OutHit, ETeleportType Teleport = ETeleportType::None);
	bool SafeMoveUpdatedComponent(const FVector& Delta, const FRotator& NewRotation, bool bSweep, FHitResult& OutHit, ETeleportType Teleport = ETeleportType::None); UFUNCTION() virtual void SetPlaneConstraintAxisSetting(EPlaneConstraintAxisSetting NewAxisSetting); UFUNCTION() virtual void SetPlaneConstraintEnabled(bool bEnabled); UFUNCTION() virtual void SetPlaneConstraintFromVectors(FVector Forward, FVector Up);
	UFUNCTION() virtual void SetPlaneConstraintNormal(FVector PlaneNormal); UFUNCTION() virtual void SetPlaneConstraintOrigin(FVector PlaneOrigin); UFUNCTION() virtual void SetUpdatedComponent(USceneComponent* NewUpdatedComponent); virtual bool ShouldSkipUpdate(float DeltaTime) const; virtual float SlideAlongSurface(const FVector& Delta, float Time, const FVector& Normal, FHitResult& Hit, bool bHandleImpact = false);
	UFUNCTION() virtual void SnapUpdatedComponentToPlane(); UFUNCTION() virtual void StopMovementImmediately(); virtual void TwoWallAdjust(FVector& Delta, const FHitResult& Hit, const FVector& OldHitNormal) const; virtual void UpdateComponentVelocity(); virtual void UpdateTickRegistration(); virtual void Deactivate() override; virtual void InitializeComponent() override; virtual void OnRegister() override;
	virtual void RegisterComponentTickFunctions(bool bRegister) override; virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override; virtual void PostLoad() override; virtual void Serialize(FArchive& Ar) override;
#if WITH_EDITOR
	static void PhysicsLockedAxisSettingChanged(); virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
protected:
	FVector GetPlaneConstraintNormalFromAxisSetting(EPlaneConstraintAxisSetting AxisSetting) const; virtual bool MoveUpdatedComponentImpl(const FVector& Delta, const FQuat& NewRotation, bool bSweep, FHitResult* OutHit = nullptr, ETeleportType Teleport = ETeleportType::None); virtual bool ResolvePenetrationImpl(const FVector& Adjustment, const FHitResult& Hit, const FQuat& NewRotation);
};
