#pragma once
#include "CoreMinimal.h"
#include "GenericPlatform/ICursor.h"
#include "Input/CursorReply.h"
#include "Input/Events.h"
class FDragDropEvent; class SWidget; class SWindow;
class FDragDropOperation : public TSharedFromThis<FDragDropOperation>
{
public:
	FDragDropOperation(); virtual ~FDragDropOperation();
	virtual bool AffectedByPointerEvent(const FPointerEvent& PointerEvent); virtual FVector2D GetDecoratorPosition() const; virtual TSharedPtr<SWidget> GetDefaultDecorator() const; virtual bool IsExternalOperation() const; template<typename T> bool IsOfType() const; virtual bool IsOfTypeImpl(const FString& Type) const; virtual bool IsWindowlessOperation() const; virtual FCursorReply OnCursorQuery();
	virtual void OnDragged(const FDragDropEvent& DragDropEvent); virtual void OnDrop(bool bDropWasHandled, const FPointerEvent& MouseEvent); void SetCursorOverride(TOptional<EMouseCursor::Type> CursorType); virtual void SetDecoratorVisibility(bool bVisible);
protected:
	virtual void Construct(); virtual TSharedPtr<FDragDropOperation> ConvertTo(const FString& TypeId); void CreateCursorDecoratorWindow(); void DestroyCursorDecoratorWindow(); TOptional<EMouseCursor::Type> MouseCursor; TOptional<EMouseCursor::Type> MouseCursorOverride; bool bCreateNewWindow; TSharedPtr<SWindow> CursorDecoratorWindow;
};
class FDragDropEvent : public FPointerEvent
{
public:
	FDragDropEvent(const FPointerEvent& InMouseEvent, const TSharedPtr<FDragDropOperation> InContent);
	TSharedPtr<FDragDropOperation> GetOperation() const; template<typename OperationType> TSharedPtr<OperationType> GetOperationAs() const;
private:
	TSharedPtr<FDragDropOperation> Content;
};
template<typename OperatorType> bool DragDropOperatorIsA_Stub();
#define DRAG_DROP_OPERATOR_TYPE(TYPE, BASE) static const FString& GetTypeId() { static FString Type = TEXT(#TYPE); return Type; } virtual bool IsOfTypeImpl(const FString& Type) const override { return GetTypeId() == Type || BASE::IsOfTypeImpl(Type); }
