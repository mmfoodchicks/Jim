#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
class UAnimSequenceBase; class USkeletalMeshComponent; class FCanvas; class FSceneView; class FPrimitiveDrawInterface; struct FAnimNotifyEvent; struct FBranchingPointNotifyPayload; struct FAnimNotifyEventReference;
class UAnimNotifyState : public UObject
{
	UE_STUB_CLASS(UAnimNotifyState, UObject)
	UAnimNotifyState(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	bool bIsNativeBranchingPoint; UPROPERTY() bool bShouldFireInEditor; UPROPERTY() FColor NotifyColor;
	virtual void BranchingPointNotifyBegin(FBranchingPointNotifyPayload& BranchingPointPayload); virtual void BranchingPointNotifyEnd(FBranchingPointNotifyPayload& BranchingPointPayload);
	virtual void BranchingPointNotifyTick(FBranchingPointNotifyPayload& BranchingPointPayload, float FrameDeltaTime); virtual bool CanBePlaced(UAnimSequenceBase* Animation) const;
	virtual void DrawCanvasInEditor(FCanvas& Canvas, FSceneView& View, USkeletalMeshComponent* MeshComp, const UAnimSequenceBase* Animation, const FAnimNotifyEvent& NotifyEvent) const;
	virtual void DrawInEditor(FPrimitiveDrawInterface* PDI, USkeletalMeshComponent* MeshComp, const UAnimSequenceBase* Animation, const FAnimNotifyEvent& NotifyEvent) const;
	UFUNCTION(BlueprintNativeEvent) float GetDefaultTriggerWeightThreshold() const; virtual float GetDefaultTriggerWeightThreshold_Implementation() const; virtual FLinearColor GetEditorColor(); virtual FString GetEditorComment();
	UFUNCTION(BlueprintNativeEvent) FString GetNotifyName() const; virtual FString GetNotifyName_Implementation() const;
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference);
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration);
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference); virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation);
	virtual void NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime, const FAnimNotifyEventReference& EventReference);
	virtual void NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime); virtual void OnAnimNotifyCreatedInEditor(FAnimNotifyEvent& ContainingAnimNotifyEvent);
	UFUNCTION(BlueprintImplementableEvent) bool Received_NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) const;
	UFUNCTION(BlueprintImplementableEvent) bool Received_NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) const;
	UFUNCTION(BlueprintImplementableEvent) bool Received_NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime, const FAnimNotifyEventReference& EventReference) const;
	virtual bool ShouldFireInEditor(); virtual void ValidateAssociatedAssets();
protected:
	UObject* GetContainingAsset() const;
};
