#pragma once
#include "CoreMinimal.h"
#include "Misc/Attribute.h"
#include "Types/SlateEnums.h"
#include "Styling/SlateColor.h"
struct FOptionalSize
{
	FOptionalSize(); FOptionalSize(const float SpecifiedSize); FOptionalSize(const TOptional<float>& OptionalSize); bool operator==(const FOptionalSize& Other) const; bool IsSet() const; float Get() const;
private:
	static const float Unspecified; float Size;
};
struct FSizeParam
{
	enum ESizeRule { SizeRule_Auto, SizeRule_Stretch, SizeRule_StretchContent };
	ESizeRule SizeRule; TAttribute<float> Value; TAttribute<float> ShrinkValue;
protected:
	FSizeParam(ESizeRule InTypeOfSize, const TAttribute<float>& InValue, const TAttribute<float>& InShrinkValue);
};
struct FStretch : public FSizeParam { FStretch(const TAttribute<float>& StretchAmount); FStretch(); };
struct FAuto : public FSizeParam { FAuto(); };
struct FStretchContent : public FSizeParam { FStretchContent(const TAttribute<float>& StretchAmount); FStretchContent(const TAttribute<float>& GrowStretchAmount, const TAttribute<float>& ShrinkStretchAmount); FStretchContent(); };
