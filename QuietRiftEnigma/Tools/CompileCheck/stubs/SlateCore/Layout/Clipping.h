#pragma once
#include "CoreMinimal.h"
#include "Layout/SlateRect.h"
#include "Types/SlateVector2.h"
class FSlateRect; struct FGeometry; struct FPaintGeometry;
enum class EWidgetClipping : uint8 { Inherit, ClipToBounds, ClipToBoundsWithoutIntersecting, ClipToBoundsAlways, OnDemand };
enum class EClippingMethod : uint8 { Scissor, Stencil };
enum class EClippingFlags : uint8 { None = 0, AlwaysClip = 1 << 0 }; ENUM_CLASS_FLAGS(EClippingFlags)
class FSlateClippingZone
{
public:
	FVector2f TopLeft; FVector2f TopRight; FVector2f BottomLeft; FVector2f BottomRight;
	explicit FSlateClippingZone(const FSlateRect& AxisAlignedRect); FSlateClippingZone(const FPaintGeometry& PaintingGeometry); FSlateClippingZone(const FGeometry& BoundingGeometry); FSlateClippingZone(const UE::Slate::FDeprecateVector2DParameter& InTopLeft, const UE::Slate::FDeprecateVector2DParameter& InTopRight, const UE::Slate::FDeprecateVector2DParameter& InBottomLeft, const UE::Slate::FDeprecateVector2DParameter& InBottomRight);
	bool IsAxisAligned() const; bool GetShouldIntersectParent() const; void SetShouldIntersectParent(bool bValue); bool GetAlwaysClip() const; void SetAlwaysClip(bool bValue); FSlateClippingZone Intersect(const FSlateClippingZone& Other) const; bool HasZeroArea() const; FSlateRect GetBoundingBox() const; bool IsPointInside(const UE::Slate::FDeprecateVector2DParameter& Point) const; bool operator==(const FSlateClippingZone& Other) const;
};
class FSlateClippingState { public: EClippingFlags ClippingFlags; TOptional<FSlateClippingZone> ScissorRect; TArray<FSlateClippingZone> StencilQuads; FSlateClippingState(EClippingFlags InFlags = EClippingFlags::None); bool IsPointInside(const UE::Slate::FDeprecateVector2DParameter& Point) const; bool GetAlwaysClip() const; bool HasZeroArea() const; EClippingMethod GetClippingMethod() const; bool operator==(const FSlateClippingState& Other) const; };
class FSlateClippingManager;
