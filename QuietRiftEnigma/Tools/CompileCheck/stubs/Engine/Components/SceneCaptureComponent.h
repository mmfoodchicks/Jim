#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Components/SceneComponent.h"
#include "Engine/EngineTypes.h"
class AActor; class UPrimitiveComponent;
struct FEngineShowFlagsSetting
{
	UE_STUB_STRUCT(FEngineShowFlagsSetting)
	UPROPERTY() FString ShowFlagName; UPROPERTY() bool Enabled = false;
	bool operator==(const FEngineShowFlagsSetting& Other) const;
};
enum class ESceneCapturePrimitiveRenderMode : uint8 { PRM_LegacySceneCapture, PRM_RenderScenePrimitives, PRM_UseShowOnlyList };
class USceneCaptureComponent : public USceneComponent
{
	UE_STUB_CLASS(USceneCaptureComponent, USceneComponent)
	USceneCaptureComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() ESceneCapturePrimitiveRenderMode PrimitiveRenderMode; UPROPERTY() TEnumAsByte<enum ESceneCaptureSource> CaptureSource;
	UPROPERTY() uint8 bCaptureEveryFrame:1; UPROPERTY() uint8 bCaptureOnMovement:1; UPROPERTY() bool bAlwaysPersistRenderingState;
	UPROPERTY() TArray<TWeakObjectPtr<UPrimitiveComponent>> HiddenComponents; UPROPERTY() TArray<TObjectPtr<AActor>> HiddenActors;
	UPROPERTY() TArray<TWeakObjectPtr<UPrimitiveComponent>> ShowOnlyComponents; UPROPERTY() TArray<TObjectPtr<AActor>> ShowOnlyActors;
	UPROPERTY() float LODDistanceFactor; UPROPERTY() float MaxViewDistanceOverride; UPROPERTY() int32 CaptureSortPriority;
	UPROPERTY() UE_DEPRECATED(5.7, "use SetShowFlagSettings") TArray<FEngineShowFlagsSetting> ShowFlagSettings; UPROPERTY() FString ProfilingEventName;
	const TArray<FEngineShowFlagsSetting>& GetShowFlagSettings() const;
	UFUNCTION() void HideComponent(UPrimitiveComponent* InComponent); UFUNCTION() void HideActorComponents(AActor* InActor, const bool bIncludeFromChildActors = false);
	UFUNCTION() void ShowOnlyComponent(UPrimitiveComponent* InComponent); UFUNCTION() void ShowOnlyActorComponents(AActor* InActor, const bool bIncludeFromChildActors = false);
	UFUNCTION() void ClearShowOnlyComponents(); UFUNCTION() void ClearHiddenComponents(); UFUNCTION() void SetCaptureSortPriority(int32 NewCaptureSortPriority);
	UFUNCTION() void SetShowFlagSettings(const TArray<FEngineShowFlagsSetting>& InShowFlagSettings);
};
