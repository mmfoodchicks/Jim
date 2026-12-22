#pragma once
#include "CoreMinimal.h"
#include "Layout/Margin.h"
#include "Types/SlateVector2.h"
class FSlateRect
{
public:
	FSlateRect(float InLeft = -1, float InTop = -1, float InRight = -1, float InBottom = -1); FSlateRect(const UE::Slate::FDeprecateVector2DParameter& InStartPos, const UE::Slate::FDeprecateVector2DParameter& InEndPos);
	float Bottom; float Left; float Right; float Top;
	bool ContainsPoint(const UE::Slate::FDeprecateVector2DParameter& Point) const; FSlateRect Expand(const FSlateRect& Other) const; FSlateRect ExtendBy(const FMargin& ExtendAmount) const; float GetArea() const; UE::Slate::FDeprecateVector2DResult GetBottomLeft() const; FVector2f GetBottomLeft2f() const; UE::Slate::FDeprecateVector2DResult GetBottomRight() const; FVector2f GetBottomRight2f() const;
	UE::Slate::FDeprecateVector2DResult GetCenter() const; FVector2f GetCenter2f() const; UE::Slate::FDeprecateVector2DResult GetSize() const; FVector2f GetSize2f() const; UE::Slate::FDeprecateVector2DResult GetTopLeft() const; FVector2f GetTopLeft2f() const; UE::Slate::FDeprecateVector2DResult GetTopRight() const; FVector2f GetTopRight2f() const; bool InitFromString(const FString& InSourceString);
	FSlateRect InsetBy(const FMargin& InsetAmount) const; FSlateRect IntersectionWith(const FSlateRect& Other) const; FSlateRect IntersectionWith(const FSlateRect& Other, bool& OutOverlapping) const; bool IsEmpty() const; bool IsValid() const; FSlateRect OffsetBy(const UE::Slate::FDeprecateVector2DParameter& OffsetAmount) const; FSlateRect Round() const; FSlateRect ScaleBy(float ScaleBy) const; FString ToString() const;
	static bool DoRectanglesIntersect(const FSlateRect& A, const FSlateRect& B); static FSlateRect FromPointAndExtent(const UE::Slate::FDeprecateVector2DParameter& TopLeft, const UE::Slate::FDeprecateVector2DParameter& Size); static bool IsRectangleContained(const FSlateRect& A, const FSlateRect& B); bool operator!=(const FSlateRect& Other) const; bool operator==(const FSlateRect& Other) const;
};
