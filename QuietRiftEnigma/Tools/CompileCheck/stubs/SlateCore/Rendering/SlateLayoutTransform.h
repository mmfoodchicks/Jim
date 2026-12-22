#pragma once
#include "CoreMinimal.h"
#include "Types/SlateVector2.h"
class FSlateLayoutTransform
{
public:
	explicit FSlateLayoutTransform(float InScale = 1.0f); explicit FSlateLayoutTransform(const UE::Slate::FDeprecateVector2DParameter& InTranslation); explicit FSlateLayoutTransform(float InScale, const UE::Slate::FDeprecateVector2DParameter& InTranslation);
	FSlateLayoutTransform Concatenate(const FSlateLayoutTransform& RHS) const; float GetScale() const; UE::Slate::FDeprecateVector2DResult GetTranslation() const; FSlateLayoutTransform Inverse() const; FMatrix ToMatrix() const; UE::Slate::FDeprecateVector2DResult TransformPoint(const UE::Slate::FDeprecateVector2DParameter& Point) const;
	UE::Slate::FDeprecateVector2DResult TransformVector(const UE::Slate::FDeprecateVector2DParameter& Vector) const; bool operator!=(const FSlateLayoutTransform& Other) const; bool operator==(const FSlateLayoutTransform& Other) const;
private:
	float Scale; FVector2f Translation;
};
