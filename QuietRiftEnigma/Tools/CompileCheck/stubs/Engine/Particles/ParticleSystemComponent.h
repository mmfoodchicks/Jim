#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Components/PrimitiveComponent.h"
#include "Particles/ParticleSystem.h"
#include "Particles/WorldPSCPool.h"
class AActor; class UAnimNotifyState; class ULevel; class UMaterialInterface; class UParticleSystem; class UFXSystemAsset; class UFXSystemComponent; class UParticleSystemComponent; class USkeletalMeshComponent; struct FParticleSysParam;
enum EParticleSysParamType : int { PSPT_None, PSPT_Scalar, PSPT_ScalarRand, PSPT_Vector, PSPT_VectorRand, PSPT_Color, PSPT_Actor, PSPT_Material, PSPT_VectorUnitRand, PSPT_MAX };
struct FFXSystemSpawnParameters
{
	UE_STUB_STRUCT(FFXSystemSpawnParameters)
	UPROPERTY() FName AttachPointName; UPROPERTY() TObjectPtr<USceneComponent> AttachToComponent; UPROPERTY() bool bAutoActivate; UPROPERTY() bool bAutoDestroy; UPROPERTY() bool bIsPlayerEffect; UPROPERTY() bool bPreCullCheck;
	UPROPERTY() FVector Location; UPROPERTY() TEnumAsByte<EAttachLocation::Type> LocationType; UPROPERTY() EPSCPoolMethod PoolingMethod; UPROPERTY() FRotator Rotation; UPROPERTY() FVector Scale;
	UPROPERTY() TObjectPtr<UFXSystemAsset> SystemTemplate; UPROPERTY() TObjectPtr<const UObject> WorldContextObject;
};
class UFXSystemComponent : public UPrimitiveComponent
{
	UE_STUB_CLASS(UFXSystemComponent, UPrimitiveComponent)
	UFXSystemComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	static bool RequiresLWCTileRecache(const FVector3f CurrentTile, const FVector CurrentLocation);
	virtual void ActivateSystem(bool bFlagAsJustAttached); virtual void DeactivateImmediate(); virtual uint32 GetApproxMemoryUsage() const; UFUNCTION() virtual UFXSystemAsset* GetFXSystemAsset() const;
	UFUNCTION() virtual void ReleaseToPool(); UFUNCTION() virtual void SetActorParameter(FName ParameterName, AActor* Param);
	UFUNCTION() virtual void SetAutoAttachmentParameters(USceneComponent* Parent, FName SocketName, EAttachmentRule LocationRule, EAttachmentRule RotationRule, EAttachmentRule ScaleRule);
	UFUNCTION() virtual void SetBoolParameter(FName ParameterName, bool Param); UFUNCTION() virtual void SetColorParameter(FName ParameterName, FLinearColor Param);
	UFUNCTION() virtual void SetEmitterEnable(FName EmitterName, bool bNewEnableState); UFUNCTION() virtual void SetFloatParameter(FName ParameterName, float Param);
	UFUNCTION() virtual void SetIntParameter(FName ParameterName, int Param); UFUNCTION() virtual void SetUseAutoManageAttachment(bool bAutoManage); UFUNCTION() virtual void SetVectorParameter(FName ParameterName, FVector Param);
protected:
	void PrecacheAssetPSOs(UFXSystemAsset* FXSystemAsset);
};
class UParticleSystemComponent : public UFXSystemComponent
{
	UE_STUB_CLASS(UParticleSystemComponent, UFXSystemComponent)
	UParticleSystemComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() TObjectPtr<UParticleSystem> Template; UPROPERTY() uint8 bAutoDestroy:1; UPROPERTY() uint8 bResetOnDetach:1; UPROPERTY() float CustomTimeDilation;
	virtual void Activate(bool bReset = false); virtual void Deactivate(); virtual void ActivateSystem(bool bFlagAsJustAttached = false); virtual void DeactivateImmediate();
	UFUNCTION() void SetTemplate(UParticleSystem* NewTemplate); bool HasCompleted(); void KillParticlesForced(); virtual void SetFloatParameter(FName ParameterName, float Param);
};
