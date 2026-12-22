#pragma once
#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateColor.h"
struct FSlateColorBrush : public FSlateBrush { FSlateColorBrush(const FLinearColor& InColor); FSlateColorBrush(const FColor& InColor); FSlateColorBrush(const TSharedRef<FLinearColor>& InColor); FSlateColorBrush(const FSlateColor& InColor); };
