#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Rendering/SlateRenderTransform.h"
struct FWidgetTransform
{
	UE_STUB_STRUCT(FWidgetTransform)
	FWidgetTransform(); FWidgetTransform(const FVector2D& InTranslation, const FVector2D& InScale, const FVector2D& InShear, float InAngle);
	UPROPERTY() float Angle; UPROPERTY() FVector2D Scale; UPROPERTY() FVector2D Shear; UPROPERTY() FVector2D Translation;
	bool IsIdentity() const; FSlateRenderTransform ToSlateRenderTransform() const; bool operator!=(const FWidgetTransform& Other) const; bool operator==(const FWidgetTransform& Other) const;
};
