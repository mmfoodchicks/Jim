#pragma once
#include "CoreMinimal.h"
#include "Layout/SlateRect.h"
#include "Layout/Clipping.h"
#include "Rendering/SlateRenderTransform.h"
#include "Types/SlateVector2.h"
class SWidget; class SWindow; class ISlateViewport; class FSlateShaderResource; struct FKeyEvent; struct FPointerEvent; struct FGeometry; struct FCharacterEvent;
typedef uint32 SlateIndex;
enum class ESlateDrawPrimitive : uint8 { None, LineList, TriangleList };
enum class ESlateShader : uint8 { Default = 0, Border = 1, GrayscaleFont = 2, ColorFont = 3, LineSegment = 4, Custom = 5, PostProcess = 6, RoundedBox = 7, SdfFont = 8, MsdfFont = 9 };
enum class ESlateDrawEffect : uint8 { None = 0, NoBlending = 1 << 0, PreMultipliedAlpha = 1 << 1, NoGamma = 1 << 2, InvertAlpha = 1 << 3, NoPixelSnapping = 1 << 4, DisabledEffect = 1 << 5, IgnoreTextureAlpha = 1 << 6, ReverseGamma = 1 << 7 }; ENUM_CLASS_FLAGS(ESlateDrawEffect)
enum class ESlateBatchDrawFlag : uint16 { None = 0, NoBlending = 1 << 0, PreMultipliedAlpha = 1 << 1, NoGamma = 1 << 2, InvertAlpha = 1 << 3, Wireframe = 1 << 4, TileU = 1 << 5, TileV = 1 << 6, ReverseGamma = 1 << 7, HDR = 1 << 8 }; ENUM_CLASS_FLAGS(ESlateBatchDrawFlag)
enum class ESlateLineJoinType : uint8 { Sharp = 0, Simple = 1 };
enum class ESlateViewportDynamicRange : uint8 { SDR, HDR };
struct FSlateVertex;
