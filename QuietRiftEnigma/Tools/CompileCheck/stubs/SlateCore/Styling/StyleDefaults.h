#pragma once
#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Layout/Margin.h"
#include "Sound/SlateSound.h"
#include "Styling/SlateColor.h"
struct FSlateBrush;
class FStyleDefaults { public: static float GetFloat(); static const UE::Slate::FDeprecateVector2DResult GetVector2D(); static const FLinearColor& GetColor(); static const FSlateColor& GetSlateColor(); static const FMargin& GetMargin(); static const FSlateBrush* GetNoBrush(); static const FSlateSound& GetSound(); static const FSlateFontInfo GetFontInfo(uint16 Size = 9); };
