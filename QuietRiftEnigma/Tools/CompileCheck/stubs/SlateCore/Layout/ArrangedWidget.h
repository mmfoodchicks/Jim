#pragma once
#include "CoreMinimal.h"
#include "Layout/Geometry.h"
class SWidget;
class FArrangedWidget { public: FArrangedWidget(TSharedRef<SWidget> InWidget, const FGeometry& InGeometry); static const FArrangedWidget& GetNullWidget(); FString ToString() const; SWidget* GetWidgetPtr() const; bool operator==(const FArrangedWidget& Other) const; FGeometry Geometry; TSharedRef<SWidget> Widget; };
