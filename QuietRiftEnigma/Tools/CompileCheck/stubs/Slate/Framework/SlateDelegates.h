#pragma once
#include "CoreMinimal.h"
#include "Input/DragAndDrop.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "Layout/Geometry.h"
#include "Types/SlateEnums.h"
class SWidget;
DECLARE_DELEGATE_OneParam(FOnTextChanged, const FText&) DECLARE_DELEGATE_TwoParams(FOnTextCommitted, const FText&, ETextCommit::Type) DECLARE_DELEGATE_RetVal(TSharedRef<SWidget>, FOnGetContent) DECLARE_DELEGATE_RetVal(FReply, FOnClicked) DECLARE_DELEGATE_RetVal(bool, FIsSelected) DECLARE_DELEGATE_OneParam(FOnBeginTextEdit, const FText&)
DECLARE_DELEGATE_OneParam(FOnBooleanValueChanged, bool) DECLARE_DELEGATE_OneParam(FOnFloatValueChanged, float) DECLARE_DELEGATE_TwoParams(FOnFloatValueCommitted, float, ETextCommit::Type) DECLARE_DELEGATE_OneParam(FOnInt32ValueChanged, int32) DECLARE_DELEGATE_TwoParams(FOnInt32ValueCommitted, int32, ETextCommit::Type) DECLARE_DELEGATE_OneParam(FOnLinearColorValueChanged, FLinearColor)
DECLARE_DELEGATE_RetVal_TwoParams(FReply, FOnKeyChar, const FGeometry&, const FCharacterEvent&) DECLARE_DELEGATE_RetVal_TwoParams(FReply, FOnKeyDown, const FGeometry&, const FKeyEvent&) DECLARE_DELEGATE_RetVal_OneParam(FReply, FOnKeyEvent, const FKeyEvent&) DECLARE_DELEGATE_RetVal_OneParam(bool, FOnIsTypedCharValid, const TCHAR) DECLARE_DELEGATE_RetVal_TwoParams(bool, FOnVerifyTextChanged, const FText&, FText&)
DECLARE_DELEGATE_RetVal(TSharedPtr<SWidget>, FOnContextMenuOpening) DECLARE_DELEGATE(FOnClickedOutside) DECLARE_DELEGATE(FOnFinishedScrolling) DECLARE_DELEGATE(FOnTableViewBadState)
DECLARE_DELEGATE_TwoParams(FDragEventHandler, const FGeometry&, const FDragDropEvent&) DECLARE_DELEGATE_RetVal_TwoParams(FReply, FDropEventHandler, const FGeometry&, const FDragDropEvent&) DECLARE_DELEGATE_RetVal_TwoParams(FReply, FOnDragDetected, const FGeometry&, const FPointerEvent&) DECLARE_DELEGATE_TwoParams(FOnDragEnter, const FGeometry&, const FDragDropEvent&) DECLARE_DELEGATE_OneParam(FOnDragLeave, const FDragDropEvent&) DECLARE_DELEGATE_RetVal_TwoParams(FReply, FOnDragOver, const FGeometry&, const FDragDropEvent&) DECLARE_DELEGATE_RetVal_TwoParams(FReply, FOnDrop, const FGeometry&, const FDragDropEvent&)
