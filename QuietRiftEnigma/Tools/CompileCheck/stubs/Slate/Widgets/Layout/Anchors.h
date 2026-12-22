#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Class.h"
struct FAnchors
{
	UE_STUB_STRUCT(FAnchors)
	FAnchors(); FAnchors(float UnifromAnchors); FAnchors(float Horizontal, float Vertical); FAnchors(float MinX, float MinY, float MaxX, float MaxY);
	UPROPERTY() FVector2D Maximum; UPROPERTY() FVector2D Minimum;
	bool IsStretchedHorizontal() const; bool IsStretchedVertical() const; bool operator!=(const FAnchors& Other) const; bool operator==(const FAnchors& Other) const;
};
