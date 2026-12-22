#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
struct FSlateBrush;
struct FSlateWidgetStyle { UE_STUB_STRUCT(FSlateWidgetStyle) FSlateWidgetStyle(); virtual ~FSlateWidgetStyle(); virtual const FName GetTypeName() const; virtual void GetResources(TArray<const FSlateBrush*>& OutBrushes) const; };
