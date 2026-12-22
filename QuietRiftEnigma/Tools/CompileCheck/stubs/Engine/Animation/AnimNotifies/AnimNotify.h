#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "Animation/AnimNotifyQueue.h"
class UAnimSequenceBase; class USkeletalMeshComponent; class UAnimNotify; class FCanvas; class FSceneView; class FPrimitiveDrawInterface; struct FAnimNotifyEvent;
struct FBranchingPointNotifyPayload
{
	UE_STUB_STRUCT(FBranchingPointNotifyPayload)
	FBranchingPointNotifyPayload(); FBranchingPointNotifyPayload(USkeletalMeshComponent* InSkelMeshComponent, UAnimSequenceBase* InSequenceAsset, FAnimNotifyEvent* InNotifyEvent, int32 InMontageInstanceID, bool bInReachedEnd = false);
	bool bReachedEnd; int32 MontageInstanceID; FAnimNotifyEvent* NotifyEvent; UAnimSequenceBase* SequenceAsset; USkeletalMeshComponent* SkelMeshComponent;
};
class UAnimNotify : public UObject
{
	UE_STUB_CLASS(UAnimNotify, UObject)
	UAnimNotify(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	bool bIsNativeBranchingPoint; UPROPERTY() bool bShouldFireInEditor; UPROPERTY() FColor NotifyColor;
	virtual void BranchingPointNotify(FBranchingPointNotifyPayload& BranchingPointPayload); virtual bool CanBePlaced(UAnimSequenceBase* Animation) const;
	virtual void DrawCanvasInEditor(FCanvas& Canvas, FSceneView& View, USkeletalMeshComponent* MeshComp, const UAnimSequenceBase* Animation, const FAnimNotifyEvent& NotifyEvent) const;
	virtual void DrawInEditor(FPrimitiveDrawInterface* PDI, USkeletalMeshComponent* MeshComp, const UAnimSequenceBase* Animation, const FAnimNotifyEvent& NotifyEvent) const;
	UFUNCTION(BlueprintNativeEvent) float GetDefaultTriggerWeightThreshold() const; virtual float GetDefaultTriggerWeightThreshold_Implementation() const; virtual FLinearColor GetEditorColor(); virtual FString GetEditorComment();
	UFUNCTION(BlueprintNativeEvent) FString GetNotifyName() const; virtual FString GetNotifyName_Implementation() const; virtual UWorld* GetWorld() const;
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation); virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference);
	virtual void OnAnimNotifyCreatedInEditor(FAnimNotifyEvent& ContainingAnimNotifyEvent);
	UFUNCTION(BlueprintImplementableEvent) bool Received_Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) const; virtual bool ShouldFireInEditor();
	virtual void ValidateAssociatedAssets();
protected:
	USkeletalMeshComponent* MeshContext;
	UObject* GetContainingAsset() const;
};
