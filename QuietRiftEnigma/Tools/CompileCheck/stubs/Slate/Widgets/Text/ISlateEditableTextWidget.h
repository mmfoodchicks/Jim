#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Input/Reply.h"
#include "Styling/SlateColor.h"
enum class EVirtualKeyboardTrigger : uint8 { OnFocusByPointer, OnAllFocusEvents };
enum class EVirtualKeyboardDismissAction : uint8 { TextChangeOnDismiss, TextCommitOnAccept, TextCommitOnDismiss };
class ISlateEditableTextWidget; // not modelled
