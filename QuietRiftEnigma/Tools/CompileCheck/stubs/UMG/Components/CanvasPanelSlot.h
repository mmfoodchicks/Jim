#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Layout/Geometry.h"
#include "Layout/Margin.h"
#include "Widgets/Layout/Anchors.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Components/PanelSlot.h"
struct FAnchorData
{
	UE_STUB_STRUCT(FAnchorData)
	UPROPERTY() FVector2D Alignment; UPROPERTY() FAnchors Anchors; UPROPERTY() FMargin Offsets;
	bool operator!=(const FAnchorData& Other) const; bool operator==(const FAnchorData& Other) const; FAnchorData();
};
class UCanvasPanelSlot : public UPanelSlot
{
	UE_STUB_CLASS(UCanvasPanelSlot, UPanelSlot)
	UCanvasPanelSlot(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") bool bAutoSize; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FAnchorData LayoutData; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") int32 ZOrder;
	void BuildSlot(TSharedRef<SConstraintCanvas> Canvas); UFUNCTION() FVector2D GetAlignment() const; UFUNCTION() FAnchors GetAnchors() const; UFUNCTION() bool GetAutoSize() const; UFUNCTION() FAnchorData GetLayout() const; UFUNCTION() FMargin GetOffsets() const; UFUNCTION() FVector2D GetPosition() const; UFUNCTION() FVector2D GetSize() const; UFUNCTION() int32 GetZOrder() const;
	UFUNCTION() void SetAlignment(FVector2D InAlignment); UFUNCTION() void SetAnchors(FAnchors InAnchors); UFUNCTION() void SetAutoSize(bool InbAutoSize); void SetDesiredPosition(FVector2D InPosition); UFUNCTION() void SetLayout(const FAnchorData& InLayoutData); void SetMaximum(FVector2D InMaximumAnchors); void SetMinimum(FVector2D InMinimumAnchors); UFUNCTION() void SetOffsets(FMargin InOffset);
	UFUNCTION() void SetPosition(FVector2D InPosition); UFUNCTION() void SetSize(FVector2D InSize); UFUNCTION() void SetZOrder(int32 InZOrder); virtual void SynchronizeProperties() override; virtual void ReleaseSlateResources(bool bReleaseChildren) override;
#if WITH_EDITOR
	void RebaseLayout(bool PreserveSize); void SaveBaseLayout(); virtual bool DragDropPreviewByDesigner(const FVector2D& LocalCursorPosition, const TOptional<int32>& XGridSnapSize, const TOptional<int32>& YGridSnapSize) override; virtual bool NudgeByDesigner(const FVector2D& NudgeDirection, const TOptional<int32>& GridSnapSize) override; virtual void SynchronizeFromTemplate(const UPanelSlot* const TemplateSlot) override;
	virtual void PostEditChangeChainProperty(FPropertyChangedChainEvent& PropertyChangedEvent) override; virtual void PreEditChange(FProperty* PropertyThatWillChange) override;
#endif
private:
	TOptional<FVector2D> DesiredPosition; SConstraintCanvas::FSlot* Slot;
#if WITH_EDITOR
	FGeometry PreEditGeometry; FAnchorData PreEditLayoutData;
#endif
};
