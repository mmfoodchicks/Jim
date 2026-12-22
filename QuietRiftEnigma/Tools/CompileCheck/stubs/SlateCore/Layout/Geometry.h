#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Layout/SlateRect.h"
#include "Layout/PaintGeometry.h"
#include "Rendering/SlateLayoutTransform.h"
#include "Rendering/SlateRenderTransform.h"
#include "Types/SlateVector2.h"
class FArrangedWidget; class FLayoutGeometry; class SWidget;
struct FGeometry
{
	UE_STUB_STRUCT(FGeometry)
	FGeometry(); FGeometry(const FGeometry& RHS); FGeometry& operator=(const FGeometry& RHS); ~FGeometry(); FGeometry(const UE::Slate::FDeprecateVector2DParameter& OffsetFromParent, const UE::Slate::FDeprecateVector2DParameter& ParentAbsolutePosition, const UE::Slate::FDeprecateVector2DParameter& InLocalSize, float InScale);
	const FVector2f AbsolutePosition; const FVector2f Position; const float Scale; const FDeprecateSlateVector2D Size;
	UE::Slate::FDeprecateVector2DResult AbsoluteToLocal(UE::Slate::FDeprecateVector2DParameter AbsoluteCoordinate) const; void AppendTransform(const FSlateLayoutTransform& LayoutTransform); UE::Slate::FDeprecateVector2DResult GetAbsolutePosition() const; UE::Slate::FDeprecateVector2DResult GetAbsolutePositionAtCoordinates(const UE::Slate::FDeprecateVector2DParameter& NormalCoordinates) const;
	UE::Slate::FDeprecateVector2DResult GetAbsoluteSize() const; FSlateLayoutTransform GetAccumulatedLayoutTransform() const; const FSlateRenderTransform& GetAccumulatedRenderTransform() const; UE::Slate::FDeprecateVector2DResult GetDrawSize() const; FSlateRect GetLayoutBoundingRect(const FSlateRect& LocalSpaceRect) const; FSlateRect GetLayoutBoundingRect(const FMargin& LocalSpaceExtendBy) const;
	FSlateRect GetLayoutBoundingRect() const; UE::Slate::FDeprecateVector2DResult GetLocalPositionAtCoordinates(const UE::Slate::FDeprecateVector2DParameter& NormalCoordinates) const; UE::Slate::FDeprecateVector2DResult GetLocalSize() const; FSlateRect GetRenderBoundingRect(const FSlateRect& LocalSpaceRect) const; FSlateRect GetRenderBoundingRect(const FMargin& LocalSpaceExtendBy) const;
	FSlateRect GetRenderBoundingRect() const; bool HasRenderTransform() const; bool IsUnderLocation(const UE::Slate::FDeprecateVector2DParameter& AbsoluteCoordinate) const; UE::Slate::FDeprecateVector2DResult LocalToAbsolute(UE::Slate::FDeprecateVector2DParameter LocalCoordinate) const; UE::Slate::FDeprecateVector2DResult LocalToRoundedLocal(UE::Slate::FDeprecateVector2DParameter LocalCoordinate) const;
	FArrangedWidget MakeChild(const TSharedRef<SWidget>& ChildWidget, const FLayoutGeometry& LayoutGeometry) const; FGeometry MakeChild(const UE::Slate::FDeprecateVector2DParameter& InLocalSize, const FSlateLayoutTransform& LayoutTransform) const; FGeometry MakeChild(const FSlateRenderTransform& RenderTransform, const UE::Slate::FDeprecateVector2DParameter& RenderTransformPivot) const;
	FArrangedWidget MakeChild(const TSharedRef<SWidget>& ChildWidget, const UE::Slate::FDeprecateVector2DParameter& InLocalSize, const FSlateLayoutTransform& LayoutTransform) const;
	FGeometry MakeChild(const UE::Slate::FDeprecateVector2DParameter& InLocalSize, const FSlateLayoutTransform& LayoutTransform, const FSlateRenderTransform& RenderTransform, const UE::Slate::FDeprecateVector2DParameter& RenderTransformPivot) const;
	FArrangedWidget MakeChild(const TSharedRef<SWidget>& ChildWidget, const UE::Slate::FDeprecateVector2DParameter& ChildOffset, const UE::Slate::FDeprecateVector2DParameter& InLocalSize, float ChildScale) const; FPaintGeometry ToInflatedPaintGeometry(const UE::Slate::FDeprecateVector2DParameter& InflateAmount) const; FPaintGeometry ToOffsetPaintGeometry(const UE::Slate::FDeprecateVector2DParameter& LocalOffset) const;
	FPaintGeometry ToPaintGeometry(const FSlateLayoutTransform& LayoutTransform) const; FPaintGeometry ToPaintGeometry(const UE::Slate::FDeprecateVector2DParameter& InLocalSize, const FSlateLayoutTransform& InLayoutTransform, const FSlateRenderTransform& RenderTransform, const UE::Slate::FDeprecateVector2DParameter& RenderTransformPivot) const;
	FPaintGeometry ToPaintGeometry(const UE::Slate::FDeprecateVector2DParameter& InLocalSize, const FSlateLayoutTransform& InLayoutTransform) const; FPaintGeometry ToPaintGeometry() const; FString ToString() const; static FGeometry MakeRoot(const UE::Slate::FDeprecateVector2DParameter& InLocalSize, const FSlateLayoutTransform& LayoutTransform);
	static FGeometry MakeRoot(const UE::Slate::FDeprecateVector2DParameter& InLocalSize, const FSlateLayoutTransform& LayoutTransform, const FSlateRenderTransform& RenderTransform); bool operator!=(const FGeometry& Other) const; bool operator==(const FGeometry& Other) const;
private:
	FSlateRenderTransform AccumulatedRenderTransform; const uint8 bHasRenderTransform;
	FGeometry(const UE::Slate::FDeprecateVector2DParameter& InLocalSize, const FSlateLayoutTransform& InLocalLayoutTransform, const FSlateRenderTransform& InLocalRenderTransform, const UE::Slate::FDeprecateVector2DParameter& InLocalRenderTransformPivot, const FSlateLayoutTransform& ParentAccumulatedLayoutTransform, const FSlateRenderTransform& ParentAccumulatedRenderTransform); FGeometry(const UE::Slate::FDeprecateVector2DParameter& InLocalSize, const FSlateLayoutTransform& InLocalLayoutTransform, const FSlateLayoutTransform& ParentAccumulatedLayoutTransform, const FSlateRenderTransform& ParentAccumulatedRenderTransform, bool bParentHasRenderTransform);
};
