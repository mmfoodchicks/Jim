#pragma once
#include "CoreMinimal.h"
#include "Rendering/SlateLayoutTransform.h"
#include "Rendering/SlateRenderTransform.h"
#include "Types/SlateVector2.h"
struct FPaintGeometry
{
	FPaintGeometry(); explicit FPaintGeometry(const FSlateLayoutTransform& InAccumulatedLayoutTransform, const FSlateRenderTransform& InAccumulatedRenderTransform, const UE::Slate::FDeprecateVector2DParameter& InLocalSize, bool bInHasRenderTransform); explicit FPaintGeometry(UE::Slate::FDeprecateVector2DParameter InDrawPosition, UE::Slate::FDeprecateVector2DParameter InDrawSize, float InDrawScale);
	FVector2f DrawPosition; float DrawScale;
	void AppendTransform(const FSlateLayoutTransform& LayoutTransform); void CommitTransformsIfUsingLegacyConstructor(); const FSlateRenderTransform& GetAccumulatedRenderTransform() const; UE::Slate::FDeprecateVector2DResult GetLocalSize() const; bool HasRenderTransform() const; void SetRenderTransform(const FSlateRenderTransform& RenderTransform);
private:
	FSlateRenderTransform AccumulatedRenderTransform; uint8 bHasRenderTransform:1; uint8 bUsingLegacyConstructor:1; FVector2f DrawSize; FVector2f LocalSize;
};
