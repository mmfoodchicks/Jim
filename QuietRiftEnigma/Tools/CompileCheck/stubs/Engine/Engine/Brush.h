#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "GameFramework/Actor.h"
class UBrushBuilder; class UBrushComponent; class UModel;
enum ECsgOper : int { CSG_Active, CSG_Add, CSG_Subtract, CSG_Intersect, CSG_Deintersect, CSG_None }; enum EBrushType : int { Brush_Default, Brush_Add, Brush_Subtract, Brush_MAX };
struct FGeomSelection { UE_STUB_STRUCT(FGeomSelection) UPROPERTY() int32 Type; UPROPERTY() int32 Index; UPROPERTY() int32 SelectionIndex; FGeomSelection(); };
class ABrush : public AActor
{
	UE_STUB_CLASS(ABrush, AActor) ABrush(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	uint32 bColored:1; uint32 bNotForClientOrServer:1; uint32 bPlaceableFromClassBrowser:1; UPROPERTY() TObjectPtr<UModel> Brush; FColor BrushColor; UPROPERTY() TEnumAsByte<EBrushType> BrushType; uint32 bSolidWhenSelected:1; int32 PolyFlags;
#if WITH_EDITORONLY_DATA
	UPROPERTY() uint32 bDisplayShadedVolume:1; uint32 bInManipulation:1; UPROPERTY() TObjectPtr<UBrushBuilder> BrushBuilder; TArray<FGeomSelection> SavedSelections; UPROPERTY() float ShadedVolumeOpacityValue;
#endif
private:
	UPROPERTY() TObjectPtr<UBrushComponent> BrushComponent;
protected:
	static TArray<TWeakObjectPtr<ULevel>> LevelsToRebuild; static bool bSuppressBSPRegeneration;
public:
	static bool NeedsRebuild(TArray<TWeakObjectPtr<ULevel>>* OutLevels = nullptr); static void OnRebuildDone(); static void SetNeedRebuild(ULevel* InLevel); bool CanEverAffectBSP() const; void ClearNotForClientOrServer(); virtual void CopyPosRotScaleFrom(ABrush* Other); const UBrushBuilder* GetBrushBuilder() const; UBrushComponent* GetBrushComponent() const; virtual FColor GetWireColor() const;
	virtual void InitPosRotScale(); virtual bool IsBrushShape() const; bool IsNotForClientOrServer() const; virtual bool IsStaticBrush() const; virtual bool IsVolumeBrush() const; virtual void RebuildNavigationData(); void SetNotForClientOrServer(); bool ShouldExportStaticNavigableGeometry() const; virtual void Destroyed() override; virtual bool IsComponentRelevantForNavigation(UActorComponent* Component) const override;
	virtual bool IsLevelBoundsRelevant() const override; virtual void PostRegisterAllComponents() override; virtual bool Modify(bool bAlwaysMarkDirty = true) override; virtual bool NeedsLoadForClient() const override; virtual bool NeedsLoadForServer() const override; virtual void PostLoad() override;
#if WITH_EDITOR
	static bool GetSuppressBSPRegeneration(); static void SetSuppressBSPRegeneration(bool bSuppress); virtual bool CanDeleteSelectedActor(FText& OutReason) const override; virtual bool CanReplaceSelectedActor(FText& OutReason) const override; virtual void CheckForErrors() override; virtual FName GetCustomIconName() const override; virtual bool IsActorLabelEditable() const override;
	virtual void PostEditMove(bool bFinished) override; virtual bool SetIsHiddenEdLayer(bool bIsHiddenEdLayer) override; virtual void SetIsTemporarilyHiddenInEditor(bool bIsHidden) override; virtual bool SupportsExternalPackaging() const override; virtual bool SupportsLayers() const override; virtual void PostEditChangeChainProperty(FPropertyChangedChainEvent& PropertyChangedEvent) override;
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};
