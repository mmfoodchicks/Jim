#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "Input/Events.h"
class UDragDropOperation; class UWidget;
enum class EDragPivot : uint8 { MouseDown, TopLeft, TopCenter, TopRight, CenterLeft, CenterCenter, CenterRight, BottomLeft, BottomCenter, BottomRight };
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDragDropMulticast, UDragDropOperation*, Operation);
class UDragDropOperation : public UObject
{
	UE_STUB_CLASS(UDragDropOperation, UObject)
	UDragDropOperation(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() TObjectPtr<class UWidget> DefaultDragVisual; UPROPERTY() FVector2D Offset; UPROPERTY() FOnDragDropMulticast OnDragCancelled; UPROPERTY() FOnDragDropMulticast OnDragged; UPROPERTY() FOnDragDropMulticast OnDrop; UPROPERTY() TObjectPtr<UObject> Payload; UPROPERTY() EDragPivot Pivot; UPROPERTY() FString Tag;
	UFUNCTION(BlueprintNativeEvent) void DragCancelled(const FPointerEvent& PointerEvent); UFUNCTION(BlueprintNativeEvent) void Dragged(const FPointerEvent& PointerEvent); UFUNCTION(BlueprintNativeEvent) void Drop(const FPointerEvent& PointerEvent); virtual void DragCancelled_Implementation(const FPointerEvent& PointerEvent); virtual void Dragged_Implementation(const FPointerEvent& PointerEvent);
	virtual void Drop_Implementation(const FPointerEvent& PointerEvent);
};
