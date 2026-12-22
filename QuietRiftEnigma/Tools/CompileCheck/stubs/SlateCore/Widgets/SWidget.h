#pragma once
#include "CoreMinimal.h"
#include "Misc/Attribute.h"
#include "StubStats.h"
#include "Styling/SlateColor.h"
#include "Layout/SlateRect.h"
#include "Layout/Visibility.h"
#include "Layout/Clipping.h"
#include "Layout/Geometry.h"
#include "Layout/ArrangedWidget.h"
#include "Layout/LayoutGeometry.h"
#include "Layout/Margin.h"
#include "Layout/FlowDirection.h"
#include "Rendering/SlateLayoutTransform.h"
#include "GenericPlatform/ICursor.h"
#include "Input/CursorReply.h"
#include "Input/Reply.h"
#include "Input/NavigationReply.h"
#include "Input/PopupMethodReply.h"
#include "Types/ISlateMetaData.h"
#include "Types/SlateAttribute.h"
#include "Types/WidgetActiveTimerDelegate.h"
#include "Types/WidgetMouseEventsDelegate.h"
#include "Types/PaintArgs.h"
#include "FastUpdate/WidgetUpdateFlags.h"
#include "Widgets/InvalidateWidgetReason.h"
#include "Widgets/Accessibility/SlateWidgetAccessibleTypes.h"
#include "Widgets/SlateControlledConstruction.h"
#include "Widgets/WidgetPixelSnapping.h"
class FActiveTimerHandle; class FArrangedChildren; class FChildren; class FDragDropEvent; struct FFocusEvent; class FPaintArgs; class FSlateAccessibleWidget; class FSlateAttributeInitializer; class FSlateInvalidationRoot; class FSlateWindowElementList; class FWeakWidgetPath; class FWidgetPath; class FWidgetStyle; class IToolTip; class SWidget; struct FSlateBaseNamedArgs; struct FSlateBrush; struct FVirtualPointerPosition;
namespace EWindowZone { enum Type : int; }
class FPopupLayer : public TSharedFromThis<FPopupLayer>
{
public:
	FPopupLayer(const TSharedRef<SWidget>& InitHostWidget, const TSharedRef<SWidget>& InitPopupContent); virtual ~FPopupLayer();
	virtual TSharedRef<SWidget> GetContent(); virtual TSharedRef<SWidget> GetHost(); virtual FSlateRect GetAbsoluteClientRect() = 0; virtual void Remove() = 0;
private:
	TSharedRef<SWidget> HostWidget; TSharedRef<SWidget> PopupContent;
};
class SWidget : public FSlateControlledConstruction, public TSharedFromThis<SWidget>
{
	SLATE_DECLARE_WIDGET(SWidget, FSlateControlledConstruction)
protected:
	template<typename InObjectType, EInvalidateWidgetReason InInvalidationReasonValue = EInvalidateWidgetReason::None> using TSlateAttribute = SlateAttributePrivate::TSlateAttribute_Stub<InObjectType, SWidget>;
	SWidget(); virtual ~SWidget();
public:
public:
	template<typename MetaDataType> void AddMetadata(const TSharedRef<MetaDataType>& AddMe); virtual const FSlateInvalidationRoot* Advanced_AsInvalidationRoot() const; TSharedPtr<SWidget> Advanced_GetPaintParentWidget() const; virtual bool Advanced_IsInvalidationRoot() const; virtual bool Advanced_IsWindow() const;
	void ArrangeChildren(const FGeometry& AllottedGeometry, FArrangedChildren& ArrangedChildren, bool bUpdateAttributes = false) const; void AssignParentWidget(TSharedPtr<SWidget> InParent); void CacheVolatility(); FSlateRect CalculateCullingAndClippingRules(const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, bool& bClipToBounds, bool& bAlwaysClip, bool& bIntersectClipBounds) const;
	bool CanChildrenBeAccessible() const; bool ConditionallyDetatchParentWidget(SWidget* InExpectedParent); virtual TSharedRef<class FSlateAccessibleWidget> CreateAccessibleWidget(); virtual FChildren* Debug_GetChildrenForReflector(); uint32 Debug_GetLastPaintFrame() const; uint32 Debug_GetLastPrepassFrame() const; void EnableToolTipForceField(const bool bEnableForceField); void ForceVolatile(bool bForce);
	EAccessibleBehavior GetAccessibleBehavior(EAccessibleType AccessibleType = EAccessibleType::Main) const; FText GetAccessibleSummary() const; FText GetAccessibleText(EAccessibleType AccessibleType = EAccessibleType::Main) const; virtual FChildren* GetAllChildren(); template<typename MetaDataType> TArray<TSharedRef<MetaDataType>> GetAllMetaData() const; const FGeometry& GetCachedGeometry() const;
	bool GetCanTick() const; virtual FChildren* GetChildren() = 0; EWidgetClipping GetClipping() const; FName GetCreatedInLocation() const; FMargin GetCullingBoundsExtension() const; const TOptional<FSlateClippingState>& GetCurrentClippingState() const; virtual TOptional<FText> GetDefaultAccessibleText(EAccessibleType AccessibleType = EAccessibleType::Main) const;
	UE::Slate::FDeprecateVector2DResult GetDesiredSize() const; virtual FSlateColor GetDisabledForegroundColor() const; EFlowDirectionPreference GetFlowDirectionPreference() const; virtual FSlateColor GetForegroundColor() const; uint64 GetId() const; template<typename MetaDataType> TSharedPtr<MetaDataType> GetMetaData() const; const FGeometry& GetPaintSpaceGeometry() const; TSharedPtr<SWidget> GetParentWidget() const;
	EWidgetPixelSnapping GetPixelSnapping() const; virtual FString GetReadableLocation() const; virtual float GetRelativeLayoutScale(const int32 ChildIndex, float LayoutScaleMultiplier) const; float GetRenderOpacity() const; const TOptional<FSlateRenderTransform>& GetRenderTransform() const; UE::Slate::FDeprecateVector2DResult GetRenderTransformPivot() const;
	UE::Slate::FDeprecateVector2DResult GetRenderTransformPivotWithRespectToFlowDirection() const; TOptional<FSlateRenderTransform> GetRenderTransformWithRespectToFlowDirection() const; TStatId GetStatID(bool bForDeferredUse = false) const; virtual FName GetTag() const; const FGeometry& GetTickSpaceGeometry() const; virtual TSharedPtr<IToolTip> GetToolTip(); FName GetType() const; FString GetTypeAsString() const;
	EVisibility GetVisibility() const; virtual EWindowZone::Type GetWindowZoneOverride() const; bool HasActiveTimers() const; bool HasAnyUpdateFlags(EWidgetUpdateFlags FlagsToCheck) const; TOptional<EFocusCause> HasAnyUserFocus() const; bool HasAnyUserFocusOrFocusedDescendants() const; bool HasFocusedDescendants() const; virtual bool HasKeyboardFocus() const; bool HasMouseCapture() const;
	bool HasMouseCaptureByUser(int32 UserIndex, TOptional<int32> PointerIndex = TOptional<int32>()) const; bool HasRegisteredSlateAttribute() const; bool HasToolTipForceField() const; TOptional<EFocusCause> HasUserFocus(int32 UserIndex) const; bool HasUserFocusedDescendants(int32 UserIndex) const; void Invalidate(EInvalidateWidgetReason InvalidateReason); bool IsAccessible() const; bool IsAttributesUpdatesEnabled() const;
	bool IsDirectlyHovered() const; bool IsEnabled() const; bool IsHovered() const; virtual bool IsInteractable() const; bool IsParentValid() const; bool IsVolatile() const; bool IsVolatileIndirectly() const; void MarkPrepassAsDirty(); bool NeedsPrepass() const; virtual FReply OnAnalogValueChanged(const FGeometry& MyGeometry, const FAnalogInputEvent& InAnalogInputEvent);
	virtual FCursorReply OnCursorQuery(const FGeometry& MyGeometry, const FPointerEvent& CursorEvent) const; virtual FReply OnDragDetected(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent); virtual void OnDragEnter(const FGeometry& MyGeometry, const FDragDropEvent& DragDropEvent); virtual void OnDragLeave(const FDragDropEvent& DragDropEvent);
	virtual FReply OnDragOver(const FGeometry& MyGeometry, const FDragDropEvent& DragDropEvent); virtual FReply OnDrop(const FGeometry& MyGeometry, const FDragDropEvent& DragDropEvent); virtual void OnFinishedKeyInput(); virtual void OnFinishedPointerInput(); virtual void OnFocusChanging(const FWeakWidgetPath& PreviousFocusPath, const FWidgetPath& NewWidgetPath, const FFocusEvent& InFocusEvent);
	virtual void OnFocusLost(const FFocusEvent& InFocusEvent); virtual FReply OnFocusReceived(const FGeometry& MyGeometry, const FFocusEvent& InFocusEvent); virtual FReply OnKeyChar(const FGeometry& MyGeometry, const FCharacterEvent& InCharacterEvent); virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent); virtual FReply OnKeyUp(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent);
	virtual TOptional<TSharedRef<SWidget>> OnMapCursor(const FCursorReply& CursorReply) const; virtual FReply OnMotionDetected(const FGeometry& MyGeometry, const FMotionEvent& InMotionEvent); virtual FReply OnMouseButtonDoubleClick(const FGeometry& InMyGeometry, const FPointerEvent& InMouseEvent); virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent);
	virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent); virtual void OnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent); virtual void OnMouseEnter(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent); virtual void OnMouseLeave(const FPointerEvent& MouseEvent); virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent);
	virtual FReply OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent); virtual FNavigationReply OnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent); virtual FReply OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent); virtual FReply OnPreviewMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent);
	virtual FPopupMethodReply OnQueryPopupMethod() const; virtual TOptional<bool> OnQueryShowFocus(const EFocusCause InFocusCause) const; virtual void OnToolTipClosing(); virtual FReply OnTouchEnded(const FGeometry& MyGeometry, const FPointerEvent& InTouchEvent); virtual FReply OnTouchFirstMove(const FGeometry& MyGeometry, const FPointerEvent& TouchEvent);
	virtual FReply OnTouchForceChanged(const FGeometry& MyGeometry, const FPointerEvent& TouchEvent); virtual FReply OnTouchGesture(const FGeometry& MyGeometry, const FPointerEvent& GestureEvent); virtual FReply OnTouchMoved(const FGeometry& MyGeometry, const FPointerEvent& InTouchEvent); virtual FReply OnTouchStarted(const FGeometry& MyGeometry, const FPointerEvent& InTouchEvent);
	virtual TSharedPtr<FPopupLayer> OnVisualizePopup(const TSharedRef<SWidget>& PopupContent); virtual bool OnVisualizeTooltip(const TSharedPtr<SWidget>& TooltipContent); int32 Paint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const;
	TSharedRef<FActiveTimerHandle> RegisterActiveTimer(float TickPeriod, FWidgetActiveTimerDelegate TickFunction); template<typename MetaDataType> int32 RemoveMetaData(const TSharedRef<MetaDataType>& RemoveMe); void SetAccessibleBehavior(EAccessibleBehavior InBehavior, const TAttribute<FText>& InText = TAttribute<FText>(), EAccessibleType AccessibleType = EAccessibleType::Main);
	void SetCanChildrenBeAccessible(bool InCanChildrenBeAccessible); void SetCanTick(bool bInCanTick); void SetClipping(EWidgetClipping InClipping); void SetCullingBoundsExtension(const FMargin& InCullingBoundsExtension); void SetCursor(const TAttribute<TOptional<EMouseCursor::Type>>& InCursor); void SetEnabled(TAttribute<bool> InEnabledState);
	void SetFlowDirectionPreference(EFlowDirectionPreference InFlowDirectionPreference); void SetOnMouseButtonDown(FPointerEventHandler EventHandler); void SetOnMouseButtonUp(FPointerEventHandler EventHandler); void SetOnMouseDoubleClick(FPointerEventHandler EventHandler); void SetOnMouseEnter(FNoReplyPointerEventHandler EventHandler); void SetOnMouseLeave(FSimpleNoReplyPointerEventHandler EventHandler);
	void SetOnMouseMove(FPointerEventHandler EventHandler); void SetPixelSnapping(EWidgetPixelSnapping InPixelSnappingMethod); void SetRenderOpacity(float InRenderOpacity); void SetRenderTransform(TAttribute<TOptional<FSlateRenderTransform>> InTransform); void SetRenderTransformPivot(TAttribute<FVector2D> InTransformPivot); void SetTag(FName InTag); void SetToolTip(const TAttribute<TSharedPtr<IToolTip>>& InToolTip);
	void SetToolTipText(const FText& InToolTipText); void SetToolTipText(const TAttribute<FText>& ToolTipText); virtual void SetVisibility(TAttribute<EVisibility> InVisibility); bool ShouldInvalidatePrepassDueToVolatility() const; void SlatePrepass(float InLayoutScaleMultiplier); void SlatePrepass(); bool SupportsInvalidation() const; virtual bool SupportsInvalidationRecursive(bool bUseCachedValue) const;
	virtual bool SupportsKeyboardFocus() const; virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime); virtual FString ToString() const;
	virtual TOptional<FVirtualPointerPosition> TranslateMouseCoordinateForCustomHitTestChild(const SWidget& ChildWidget, const FGeometry& MyGeometry, const FVector2D ScreenSpaceMouseCoordinate, const FVector2D LastScreenSpaceMouseCoordinate) const; void UnRegisterActiveTimer(const TSharedRef<FActiveTimerHandle>& ActiveTimerHandle); virtual bool ValidatePathToChild(SWidget* InChild);
	static TAttribute<EVisibility> AccessWidgetVisibilityAttribute(const TSharedRef<SWidget>& Widget); static int32 FindChildUnderMouse(const FArrangedChildren& Children, const FPointerEvent& MouseEvent); static int32 FindChildUnderPosition(const FArrangedChildren& Children, const UE::Slate::FDeprecateVector2DParameter& ArrangedSpacePosition);
protected:
	bool Advanced_InvalidateVolatility(); virtual void CacheDesiredSize(float InLayoutScaleMultiplier); virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const = 0; EFlowDirection ComputeFlowDirection() const; virtual bool ComputeVolatility() const; virtual bool CustomPrepass(float LayoutScaleMultiplier);
	bool FindChildGeometries(const FGeometry& MyGeometry, const TSet<TSharedRef<SWidget>>& WidgetsToFind, TMap<TSharedRef<SWidget>, FArrangedWidget>& OutResult) const; void FindChildGeometries_Helper(const FGeometry& MyGeometry, const TSet<TSharedRef<SWidget>>& WidgetsToFind, TMap<TSharedRef<SWidget>, FArrangedWidget>& OutResult) const;
	FGeometry FindChildGeometry(const FGeometry& MyGeometry, TSharedRef<SWidget> WidgetToFind) const; virtual TOptional<EMouseCursor::Type> GetCursor() const; TSlateAttributeRef<bool> GetEnabledStateAttribute() const; virtual const FSlateBrush* GetFocusBrush() const; TSlateAttributeRef<bool> GetHoveredAttribute() const; float GetPrepassLayoutScaleMultiplier() const;
	TSlateAttributeRef<TOptional<FSlateRenderTransform>> GetRenderTransformAttribute() const; TSlateAttributeRef<FVector2D> GetRenderTransformPivotAttribute() const; TSlateAttributeRef<EVisibility> GetVisibilityAttribute() const; void InvalidateChildRemovedFromTree(SWidget& Child); bool IsChildWidgetCulled(const FSlateRect& MyCullingRect, const FArrangedWidget& ArrangedChild) const; bool IsConstructed() const;
	virtual void OnClippingChanged(); void Prepass_ChildLoop(float InLayoutScaleMultiplier, FChildren* MyChildren); template<typename TargetValueType, typename SourceValueType> bool SetAttribute(TAttribute<TargetValueType>& TargetValue, const TAttribute<SourceValueType>& SourceValue, EInvalidateWidgetReason BaseInvalidationReason);
	void SetDebugInfo(const ANSICHAR* InType, const ANSICHAR* InFile, int32 OnLine, size_t InAllocSize); void SetHover(TAttribute<bool> InHovered); void SetVolatilePrepass(bool bVolatile); bool ShouldBeEnabled(bool InParentEnabled) const;
	uint8 bHasCustomPrepass:1; uint8 bHasRelativeLayoutScale:1; uint8 bVolatilityAlwaysInvalidatesPrepass:1; uint8 bClippingProxy:1; uint8 bCanSupportFocus:1; uint8 bCanHaveChildren:1; EWidgetClipping Clipping; EWidgetPixelSnapping PixelSnappingMethod; FMargin CullingBoundsExtension; float RenderOpacity; void SWidgetConstruct(const FSlateBaseNamedArgs& Args); template<class WidgetType, typename RequiredArgsPayloadType> friend struct TSlateDecl;
private:
	uint8 bCachedVolatile:1; uint8 bDesiredSizeSet:1; uint8 bEnabledAttributesUpdate:1; uint8 bForceVolatile:1; uint8 bHasActiveTimers:1; uint8 bHasRegisteredSlateAttribute:1; uint8 bInheritedVolatility:1; uint8 bIsDeclarativeSyntaxConstructionCompleted:1; uint8 bIsHoveredAttributeSet:1; uint8 bNeedsPrepass:1; uint8 bPrepassLayoutScaleMultiplierSet:1; uint8 bSupportsInvalidation:1; uint8 bToolTipForceFieldEnabled:1;
	bool CachedSupportsInvalidationRecursive; FName CreatedInLocation; uint8 Debug_DestroyedTag; FVector2f DesiredSize; TSlateAttribute<bool> EnabledStateAttribute; EFlowDirectionPreference FlowDirectionPreference; TSlateAttribute<bool> HoveredAttribute; uint32 LastPaintFrame; uint32 LastPrepassFrame; TArray<TSharedRef<ISlateMetaData>> MetaData; TWeakPtr<SWidget> ParentWidgetPtr; float PrepassLayoutScaleMultiplierValue;
	TSlateAttribute<TOptional<FSlateRenderTransform>> RenderTransformAttribute; TSlateAttribute<FVector2D> RenderTransformPivotAttribute; FName Tag; FName TypeOfWidget; uint64 UniqueIdentifier; EWidgetUpdateFlags UpdateFlags; TSlateAttribute<EVisibility> VisibilityAttribute;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const = 0; virtual void OnArrangeChildren(const FGeometry& AllottedGeometry, FArrangedChildren& ArrangedChildren) const = 0;
};
