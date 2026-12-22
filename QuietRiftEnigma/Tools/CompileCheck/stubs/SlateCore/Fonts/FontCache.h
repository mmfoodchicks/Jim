#pragma once
#include "CoreMinimal.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/SlateFontInfo.h"
#include "Rendering/RenderingCommon.h"
enum class ETextShapingMethod : uint8 { Auto = 0, KerningOnly, FullShaping };
class FShapedGlyphSequence; typedef TSharedRef<const FShapedGlyphSequence> FShapedGlyphSequenceRef; typedef TSharedPtr<const FShapedGlyphSequence> FShapedGlyphSequencePtr;
