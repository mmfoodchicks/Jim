#pragma once
#include "CoreMinimal.h"
#include "Fonts/FontCache.h"
#include "Rendering/RenderingCommon.h"
enum class EElementType : uint8 { ET_Box, ET_DebugQuad, ET_Text, ET_ShapedText, ET_Spline, ET_Line, ET_Gradient, ET_Viewport, ET_Border, ET_Custom, ET_CustomVerts, ET_PostProcessPass, ET_RoundedBox, ET_NonMapped, ET_Count };
class FSlateDrawElement; template<EElementType ElementType> class TSlateDrawElement;
