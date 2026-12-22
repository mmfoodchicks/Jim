#pragma once
#include "CoreMinimal.h"
#include "Fonts/FontCache.h"
#include "Styling/SlateTypes.h"
enum class ETextOverflowDirection : uint8 { NoOverflow, LeftToRight, RightToLeft };
struct FTextOverflowArgs
{
	FTextOverflowArgs(); FTextOverflowArgs(FShapedGlyphSequencePtr& InOverflowText, ETextOverflowDirection InOverflowDirection); FTextOverflowArgs(FShapedGlyphSequencePtr& InOverflowText, ETextOverflowDirection InOverflowDirection, ETextOverflowPolicy InOverflowPolicy);
	bool bIsLastVisibleBlock; bool bIsNextBlockClipped; ETextOverflowDirection OverflowDirection; ETextOverflowPolicy OverflowPolicy; FShapedGlyphSequencePtr OverflowTextPtr;
};
