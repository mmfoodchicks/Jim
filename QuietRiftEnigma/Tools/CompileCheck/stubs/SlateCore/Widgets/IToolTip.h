#pragma once
#include "CoreMinimal.h"
#include "Widgets/SWidget.h"
class IToolTip { public: virtual ~IToolTip() {} virtual TSharedRef<class SWidget> AsWidget() = 0; virtual TSharedRef<SWidget> GetContentWidget() = 0; virtual void SetContentWidget(const TSharedRef<SWidget>& InContentWidget) = 0; virtual void ResetContentWidget(); virtual bool IsEmpty() const = 0; virtual bool IsInteractive() const; virtual void OnOpening() = 0; virtual void OnClosed() = 0; virtual void OnSetInteractiveWindowLocation(FVector2D& InOutDesiredLocation) const; };
