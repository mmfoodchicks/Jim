#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Animation/AnimInstance.h"
class UAnimMontage; class UAnimationAsset; struct FAnimInstanceProxy; class UMirrorDataTable;
DECLARE_DYNAMIC_DELEGATE(FPostEvaluateAnimEvent);
class UAnimSingleNodeInstance : public UAnimInstance
{
	UE_STUB_CLASS(UAnimSingleNodeInstance, UAnimInstance)
	UAnimSingleNodeInstance(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() TObjectPtr<class UAnimationAsset> CurrentAsset; UPROPERTY() FPostEvaluateAnimEvent PostEvaluateAnimEvent;
	UFUNCTION() virtual UAnimationAsset* GetAnimationAsset() const; void GetBlendSpaceState(FVector& OutPosition, FVector& OutFilteredPosition) const; UAnimationAsset* GetCurrentAsset(); float GetCurrentTime() const;
	FVector GetFilterLastOutput(); TOptional<EAnimInterpolationType> GetInterpolationOverride() const; UFUNCTION() float GetLength(); UFUNCTION() const UMirrorDataTable* GetMirrorDataTable(); float GetPlayRate() const;
	bool IsLooping() const; bool IsPlaying() const; bool IsReverse() const; UFUNCTION() void PlayAnim(bool bIsLooping = false, float InPlayRate = 1.f, float InStartPosition = 0.f);
	virtual void RestartMontage(UAnimMontage* Montage, FName FromSection); UFUNCTION() virtual void SetAnimationAsset(UAnimationAsset* NewAsset, bool bIsLooping = true, float InPlayRate = 1.f);
	UFUNCTION() void SetBlendSpacePosition(const FVector& InPosition); void SetInterpolationOverride(TOptional<EAnimInterpolationType> InterpolationType); UFUNCTION() void SetLooping(bool bIsLooping);
	UFUNCTION() void SetMirrorDataTable(const UMirrorDataTable* MirrorDataTable); void SetMontageLoop(UAnimMontage* Montage, bool bIsLooping, FName StartingSection); void SetMontagePreviewSlot(FName PreviewSlot);
	UFUNCTION() void SetPlaying(bool bIsPlaying); UFUNCTION() void SetPlayRate(float InPlayRate); UFUNCTION() void SetPosition(float InPosition, bool bFireNotifies = true);
	UFUNCTION() void SetPositionWithPreviousTime(float InPosition, float InPreviousTime, bool bFireNotifies = true); UFUNCTION() void SetPreviewCurveOverride(const FName& PoseName, float Value, bool bRemoveIfZero);
	UFUNCTION() void SetReverse(bool bInReverse); void StepBackward(); void StepForward(); UFUNCTION() void StopAnim(); void UpdateBlendspaceSamples(FVector InBlendInput); void UpdateMontageWeightForTimeSkip(float TimeDifference);
	virtual void NativeInitializeAnimation(); virtual void NativePostEvaluateAnimation(); virtual void OnMontageInstanceStopped(FAnimMontageInstance& StoppedMontageInstance);
protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy(); virtual void Montage_Advance(float DeltaSeconds);
};
