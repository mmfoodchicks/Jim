#pragma once
#include "CoreMinimal.h"
#include "Layout/SlateRect.h"
#include "Rendering/SlateLayoutTransform.h"
class FLayoutGeometry
{
public:
	FLayoutGeometry(); explicit FLayoutGeometry(const FSlateLayoutTransform& InLocalToParent, const UE::Slate::FDeprecateVector2DParameter& SizeInLocalSpace);
	const FSlateLayoutTransform& GetLocalToParentTransform() const; UE::Slate::FDeprecateVector2DResult GetOffsetInParentSpace() const; FSlateRect GetRectInLocalSpace() const; FSlateRect GetRectInParentSpace() const; UE::Slate::FDeprecateVector2DResult GetSizeInLocalSpace() const; UE::Slate::FDeprecateVector2DResult GetSizeInParentSpace() const;
private:
	FVector2f LocalSize; FSlateLayoutTransform LocalToParent;
};
