#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Templates/SubclassOf.h"
#include "Components/SceneComponent.h"
class AActor; struct FActorSpawnParameters; class UChildActorComponent; class FChildActorComponentInstanceData;
enum class EChildActorComponentTreeViewVisualizationMode : uint8 { UseDefault, ComponentOnly, ComponentWithChildActor, ChildActorOnly };
DECLARE_MULTICAST_DELEGATE_OneParam(FOnChildActorCreated, AActor*)
class UChildActorComponent : public USceneComponent
{
	UE_STUB_CLASS(UChildActorComponent, USceneComponent) UChildActorComponent(const FObjectInitializer& ObjectInitializer);
private:
	UPROPERTY() uint8 bChildActorIsTransient:1; uint8 bChildActorNameIsExact:1; uint8 bNeedsRecreate:1; UPROPERTY() uint8 bSetOwner:1; UPROPERTY() TObjectPtr<AActor> ChildActor; UPROPERTY() TSubclassOf<AActor> ChildActorClass; FName ChildActorName; UPROPERTY() TObjectPtr<AActor> ChildActorTemplate; FOnChildActorCreated OnChildActorCreatedDelegate;
public:
	static void AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector); static bool ExperimentalAllowPerInstanceChildActorProperties(); void ApplyComponentInstanceData(FChildActorComponentInstanceData* ComponentInstanceData, const ECacheApplyPhase CacheApplyPhase); virtual void CreateChildActor(TFunction<void(AActor*)> CustomizerFunc = nullptr); void DestroyChildActor(); AActor* GetChildActor() const;
	TSubclassOf<AActor> GetChildActorClass() const; FName GetChildActorName() const; AActor* GetChildActorTemplate() const; EChildActorComponentTreeViewVisualizationMode GetEditorTreeViewVisualizationMode() const; AActor* GetSpawnableChildActorTemplate() const; FOnChildActorCreated& OnChildActorCreated(); UFUNCTION() void SetChildActorClass(TSubclassOf<AActor> InClass);
	void SetChildActorClass(TSubclassOf<AActor> InClass, AActor* NewChildActorTemplate); void SetChildActorName(const FName InName); void SetChildActorNameIsExact(bool bInExact); virtual void BeginPlay() override; virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override; virtual void OnRegister() override; virtual void OnUnregister() override; virtual void BeginDestroy() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override; virtual void PostLoad() override; virtual void PostRepNotifies(); virtual void Serialize(FArchive& Ar) override;
#if WITH_EDITOR
	void SetEditorTreeViewVisualizationMode(EChildActorComponentTreeViewVisualizationMode InMode); virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override; virtual void PostEditChangeChainProperty(FPropertyChangedChainEvent& PropertyChangedEvent); virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override; virtual void PostEditImport();
	virtual void PostEditUndo();
#endif
};
