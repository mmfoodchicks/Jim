#pragma once
#include "CoreMinimal.h"
#include "Fonts/FontCache.h"
#include "Layout/Clipping.h"
#include "Layout/Margin.h"
#include "Layout/SlateRect.h"
#include "Rendering/RenderingCommon.h"
class IBreakIterator;
namespace ETextJustify { enum Type : int { Left, Center, Right, InvariantLeft, InvariantRight }; }
enum class ETextWrappingPolicy : uint8 { DefaultWrapping = 0, AllowPerCharacterWrapping };
enum class ETextFlowDirection : uint8 { Auto = 0, LeftToRight, RightToLeft, Culture };
ETextFlowDirection GetDefaultTextFlowDirection();
// The layout classes (FTextLayout, ITextLayoutMarshaller) are not modelled.
