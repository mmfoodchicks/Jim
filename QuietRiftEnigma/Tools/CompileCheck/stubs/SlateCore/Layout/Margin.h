#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Types/SlateEnums.h"
#include "Types/SlateVector2.h"
struct FMargin
{
	UE_STUB_STRUCT(FMargin)
	UPROPERTY() float Left; UPROPERTY() float Top; UPROPERTY() float Right; UPROPERTY() float Bottom;
	FMargin(); FMargin(float UniformMargin); FMargin(float Horizontal, float Vertical); FMargin(const FVector2f InVector); FMargin(const FVector2D InVector); FMargin(const FVector4f InVector); FMargin(const FVector4 InVector); FMargin(double InLeft, double InTop, double InRight, double InBottom);
	FMargin operator*(float Scale) const; FMargin operator*(const FMargin& InScale) const; FMargin operator+(const FMargin& InDelta) const; FMargin operator-(const FMargin& Other) const; bool operator==(const FMargin& Other) const; bool operator!=(const FMargin& Other) const;
	UE::Slate::FDeprecateVector2DResult GetTopLeft() const; UE::Slate::FDeprecateVector2DResult GetDesiredSize() const; FVector2f GetTopLeft2f() const; FVector2f GetDesiredSize2f() const; template<EOrientation Orientation> float GetTotalSpaceAlong() const;
};
template<> float FMargin::GetTotalSpaceAlong<Orient_Horizontal>() const; template<> float FMargin::GetTotalSpaceAlong<Orient_Vertical>() const;
