#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Components/Visual.h"
class UPanelSlot : public UVisual
{
	UE_STUB_CLASS(UPanelSlot, UVisual)
	UPanelSlot(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() TObjectPtr<class UWidget> Content; UPROPERTY() TObjectPtr<class UPanelWidget> Parent;
	UFUNCTION() UWidget* GetContent() const; bool IsDesignTime() const; virtual void SynchronizeProperties(); virtual void ReleaseSlateResources(bool bReleaseChildren) override;
#if WITH_EDITOR
	virtual bool DragDropPreviewByDesigner(const FVector2D& LocalCursorPosition, const TOptional<int32>& XGridSnapSize, const TOptional<int32>& YGridSnapSize); virtual bool NudgeByDesigner(const FVector2D& NudgeDirection, const TOptional<int32>& GridSnapSize); virtual void SynchronizeFromTemplate(const UPanelSlot* const TemplateSlot);
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};
