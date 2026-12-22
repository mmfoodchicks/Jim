#pragma once
#include "CoreMinimal.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "Layout/Geometry.h"
DECLARE_DELEGATE_RetVal_TwoParams(FReply, FPointerEventHandler, const FGeometry&, const FPointerEvent&)
DECLARE_DELEGATE_TwoParams(FNoReplyPointerEventHandler, const FGeometry&, const FPointerEvent&)
DECLARE_DELEGATE_OneParam(FSimpleNoReplyPointerEventHandler, const FPointerEvent&)
