#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/ObjectPtr.h"
class UCurveFloat; struct FAlphaBlend;
enum class EAlphaBlendOption : uint8 { Linear = 0, Cubic, HermiteCubic, Sinusoidal, QuadraticInOut, CubicInOut, QuarticInOut, QuinticInOut, CircularIn, CircularOut, CircularInOut, ExpIn, ExpOut, ExpInOut, Custom };
struct FAlphaBlendArgs
{
	UE_STUB_STRUCT(FAlphaBlendArgs)
	FAlphaBlendArgs(); FAlphaBlendArgs(float InBlendTime); FAlphaBlendArgs(const FAlphaBlend& InAlphaBlend);
	UPROPERTY() EAlphaBlendOption BlendOption; UPROPERTY() float BlendTime; UPROPERTY() TObjectPtr<UCurveFloat> CustomCurve;
	bool Serialize(FArchive& Ar);
};
struct FAlphaBlend
{
	UE_STUB_STRUCT(FAlphaBlend)
	FAlphaBlend(float NewBlendTime = 0.2f); FAlphaBlend(const FAlphaBlend& Other, float NewBlendTime); explicit FAlphaBlend(const FAlphaBlendArgs& InArgs);
	static float AlphaToBlendOption(float InAlpha, EAlphaBlendOption InBlendOption, UCurveFloat* InCustomCurve);
	float GetAlpha() const; float GetBeginValue() const; float GetBlendedValue() const; EAlphaBlendOption GetBlendOption() const; float GetBlendTime() const; float GetBlendTimeRemaining() const; UCurveFloat* GetCustomCurve() const;
	float GetDesiredValue() const; bool IsComplete() const; void Reset(); void ResetAlpha(); bool Serialize(FArchive& Ar); void SetAlpha(float InAlpha); void SetBlendOption(EAlphaBlendOption InBlendOption);
	void SetBlendTime(float InBlendTime); void SetCustomCurve(UCurveFloat* InCustomCurve); void SetDesiredValue(float InDesired); void SetValueRange(float Begin, float Desired); float Update(float InDeltaTime);
protected:
	float AlphaBlend; float AlphaLerp; float BeginValue; float BlendedValue; UPROPERTY() EAlphaBlendOption BlendOption; UPROPERTY() float BlendTime; float BlendTimeRemaining; bool bNeedsToResetAlpha; bool bNeedsToResetBlendTime;
	bool bNeedsToResetCachedDesiredBlendedValue; float CachedDesiredBlendedValue; UPROPERTY() TObjectPtr<UCurveFloat> CustomCurve; float DesiredValue;
};
