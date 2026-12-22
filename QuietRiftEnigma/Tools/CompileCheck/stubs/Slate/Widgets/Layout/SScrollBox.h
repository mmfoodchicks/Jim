#pragma once
#include "CoreMinimal.h"
#include "Misc/Attribute.h"
#include "Input/Reply.h"
#include "Layout/Margin.h"
#include "Layout/Visibility.h"
#include "Styling/SlateTypes.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"
DECLARE_DELEGATE_OneParam(FOnUserScrolled, float);
enum class EDescendantScrollDestination : uint8 { IntoView, TopOrLeft, Center, BottomOrRight };
enum class EScrollWhenFocusChanges : uint8 { NoScroll, InstantScroll, AnimatedScroll };
class SScrollBox : public SCompoundWidget { public: class FSlot; }; // not modelled beyond the slot's name
