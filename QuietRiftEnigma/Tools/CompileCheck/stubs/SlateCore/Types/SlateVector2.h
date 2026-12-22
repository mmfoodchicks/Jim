#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
struct FDeprecateSlateVector2D;
// Slate works in float. The engine's shims stand in for the old FVector2D: parameters take either precision and
// results still convert to FVector2D on their own. Mixing the two in arithmetic is not declared here: convert explicitly.
namespace UE::Slate
{
struct FDeprecateVector2DResult;
struct FDeprecateVector2DParameter : public FVector2f
{
	FDeprecateVector2DParameter(); FDeprecateVector2DParameter(const FVector2f& InValue); FDeprecateVector2DParameter(const FVector2D& InValue); FDeprecateVector2DParameter(const FIntPoint& InValue); FDeprecateVector2DParameter(const FDeprecateSlateVector2D& InValue); FDeprecateVector2DParameter(const FDeprecateVector2DResult& InValue);
	template<typename X, typename Y, std::enable_if_t<std::is_arithmetic_v<X> && std::is_arithmetic_v<Y>, int> = 0> FDeprecateVector2DParameter(X InX, Y InY); explicit operator FVector2D() const;
};
struct FDeprecateVector2DResult : public FVector2f
{
	FDeprecateVector2DResult(); FDeprecateVector2DResult(const FVector2f& InValue); FDeprecateVector2DResult(float InX, float InY); operator FVector2D() const;
	FDeprecateVector2DResult& operator=(const FVector2f& InValue); FDeprecateVector2DResult& operator=(const FVector2D& InValue);
};
struct FDeprecateOptionalVector2DParameter : public TOptional<FVector2f>
{
	FDeprecateOptionalVector2DParameter(); FDeprecateOptionalVector2DParameter(FNullOpt InNullOpt); FDeprecateOptionalVector2DParameter(const FVector2f& InValue); FDeprecateOptionalVector2DParameter(const FVector2D& InValue); FDeprecateOptionalVector2DParameter(const TOptional<FVector2f>& InValue); FDeprecateOptionalVector2DParameter(const TOptional<FVector2D>& InValue);
};
const FVector2f& CastToVector2f(const FVector2f& InValue); FVector2f CastToVector2f(const FVector2D& InValue);
}
struct FDeprecateSlateVector2D : public FVector2f
{
	UE_STUB_STRUCT(FDeprecateSlateVector2D)
	FDeprecateSlateVector2D(); FDeprecateSlateVector2D(FVector2f InValue); FDeprecateSlateVector2D(float InX, float InY); FDeprecateSlateVector2D(const FDeprecateSlateVector2D&) = default; FDeprecateSlateVector2D& operator=(const FDeprecateSlateVector2D&) = default;
	FDeprecateSlateVector2D& operator=(const FVector2f& InValue); FDeprecateSlateVector2D& operator=(const FVector2D& InValue); FDeprecateSlateVector2D& operator=(const FIntPoint& InValue); operator FVector2D() const;
	bool ComponentwiseAllLessThan(const UE::Slate::FDeprecateVector2DParameter& Other) const; bool ComponentwiseAllGreaterThan(const UE::Slate::FDeprecateVector2DParameter& Other) const; bool ComponentwiseAllLessOrEqual(const UE::Slate::FDeprecateVector2DParameter& Other) const; bool ComponentwiseAllGreaterOrEqual(const UE::Slate::FDeprecateVector2DParameter& Other) const; bool Equals(const UE::Slate::FDeprecateVector2DParameter& V, float Tolerance = UE_KINDA_SMALL_NUMBER) const;
	FDeprecateSlateVector2D ClampAxes(float MinAxisVal, float MaxAxisVal) const; FDeprecateSlateVector2D ClampAxes(double MinAxisVal, double MaxAxisVal) const; FDeprecateSlateVector2D GetSafeNormal(float Tolerance = UE_SMALL_NUMBER) const; FDeprecateSlateVector2D GetSafeNormal(double Tolerance) const; FDeprecateSlateVector2D GetSignVector() const; FDeprecateSlateVector2D GetAbs() const; FDeprecateSlateVector2D RoundToVector() const; FDeprecateSlateVector2D GetRotated(float AngleDeg) const; FDeprecateSlateVector2D GetRotated(double AngleDeg) const;
};
