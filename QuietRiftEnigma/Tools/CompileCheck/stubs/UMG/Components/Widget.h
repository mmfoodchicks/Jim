#pragma once
#include "CoreMinimal.h"
#include "FieldNotificationDelegate.h"
#include "FieldNotificationId.h"
#include "INotifyFieldValueChanged.h"
#include "Misc/Attribute.h"
#include "UObject/ObjectMacros.h"
#include "UObject/UnrealType.h"
#include "UObject/ScriptMacros.h"
#include "Styling/SlateColor.h"
#include "Layout/Visibility.h"
#include "Layout/Geometry.h"
#include "Widgets/SWidget.h"
#include "Types/SlateStructs.h"
#include "Components/Visual.h"
#include "Styling/SlateBrush.h"
#include "Components/SlateWrapperTypes.h"
#include "Slate/WidgetTransform.h"
#include "Binding/States/WidgetStateBitfield.h"
#include "Blueprint/WidgetNavigation.h"
#include "GameFramework/PlayerController.h"
class FDelegateProperty; class IWidgetCompilerLog; class SObjectWidget; class UGameInstance; class ULocalPlayer; class UPanelSlot; class UPanelWidget; class UPropertyBinding; class UUserWidget; struct FDynamicPropertyPath; struct FNavigationMethod; template<typename BaseStructT> struct TInstancedStruct; enum class ECheckBoxState : uint8;
enum class EWidgetDesignFlags : uint8 { None = 0, Designing = 1 << 0, ShowOutline = 1 << 1, ExecutePreConstruct = 1 << 2, Previewing = 1 << 3 };
ENUM_CLASS_FLAGS(EWidgetDesignFlags)
struct FDesignerChangedEventArgs
{
	FDesignerChangedEventArgs();
	bool bScreenPreview; float DpiScale; FVector2D Size;
};
class UWidget : public UVisual, public INotifyFieldValueChanged
{
	public:
		DECLARE_DYNAMIC_DELEGATE_RetVal(bool, FGetBool); DECLARE_DYNAMIC_DELEGATE_RetVal(float, FGetFloat); DECLARE_DYNAMIC_DELEGATE_RetVal(int32, FGetInt32); DECLARE_DYNAMIC_DELEGATE_RetVal(FText, FGetText); DECLARE_DYNAMIC_DELEGATE_RetVal(FSlateColor, FGetSlateColor); DECLARE_DYNAMIC_DELEGATE_RetVal(FLinearColor, FGetLinearColor); DECLARE_DYNAMIC_DELEGATE_RetVal(FSlateBrush, FGetSlateBrush); DECLARE_DYNAMIC_DELEGATE_RetVal(ESlateVisibility, FGetSlateVisibility); DECLARE_DYNAMIC_DELEGATE_RetVal(EMouseCursor::Type, FGetMouseCursor);
		DECLARE_DYNAMIC_DELEGATE_RetVal(ECheckBoxState, FGetCheckBoxState); DECLARE_DYNAMIC_DELEGATE_RetVal(UWidget*, FGetWidget); DECLARE_DYNAMIC_DELEGATE_RetVal_OneParam(UWidget*, FGenerateWidgetForString, FString, Item); DECLARE_DYNAMIC_DELEGATE_RetVal_OneParam(UWidget*, FGenerateWidgetForObject, UObject*, Item); DECLARE_DYNAMIC_DELEGATE_RetVal(FEventReply, FOnReply); UE_STUB_DYN(FOnPointerEvent, FEventReply(FGeometry, const FPointerEvent&))
		typedef TFunctionRef<TSharedPtr<SObjectWidget>(UUserWidget*, TSharedRef<SWidget>)> ConstructMethodType; typedef TMulticastDelegate<void(UWidget*, const FWidgetStateBitfield&)> FOnWidgetStateBroadcast;
	UE_STUB_CLASS(UWidget, UVisual)
	UWidget(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() ESlateAccessibleBehavior AccessibleBehavior; UPROPERTY() ESlateAccessibleBehavior AccessibleSummaryBehavior; UPROPERTY() FText AccessibleSummaryText; UPROPERTY() USlateAccessibleWidgetData::FGetText AccessibleSummaryTextDelegate; UPROPERTY() FText AccessibleText; UPROPERTY() USlateAccessibleWidgetData::FGetText AccessibleTextDelegate; UPROPERTY() uint8 bCanChildrenBeAccessible:1;
	UPROPERTY() uint8 bCreatedByConstructionScript:1; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") uint8 bIsEnabled:1; UPROPERTY() FGetBool bIsEnabledDelegate; UPROPERTY() uint8 bIsVariable:1; UPROPERTY() uint8 bOverride_Cursor:1; UPROPERTY() uint8 bOverrideAccessibleDefaults:1; UPROPERTY() uint8 bWrappedByComponent:1; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") EWidgetClipping Clipping;
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") TEnumAsByte<EMouseCursor::Type> Cursor; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") EFlowDirectionPreference FlowDirectionPreference; UPROPERTY() TObjectPtr<class UWidgetNavigation> Navigation; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FWidgetTransform RenderTransform;
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FVector2D RenderTransformPivot; UPROPERTY() TObjectPtr<UPanelSlot> Slot; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FText ToolTipText; UPROPERTY() FGetText ToolTipTextDelegate; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") TObjectPtr<UWidget> ToolTipWidget; UPROPERTY() FGetWidget ToolTipWidgetDelegate;
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") ESlateVisibility Visibility; UPROPERTY() FGetSlateVisibility VisibilityDelegate; TWeakObjectPtr<UObject> WidgetGeneratedBy; TWeakObjectPtr<UClass> WidgetGeneratedByClass;
	bool AddBinding(FDelegateProperty* DelegateProperty, UObject* SourceObject, const FDynamicPropertyPath& BindingPath); void BuildNavigation(); bool CanSafelyRouteEvent(); bool CanSafelyRoutePaint(); UFUNCTION() void ForceLayoutPrepass(); UFUNCTION() void ForceVolatile(bool bForce); UFUNCTION() FText GetAccessibleSummaryText() const; UFUNCTION() FText GetAccessibleText() const;
	UFUNCTION() const FGeometry& GetCachedGeometry() const; TSharedPtr<SWidget> GetCachedWidget() const; TSharedPtr<SWidget> GetCachedWrappedWidget() const; UFUNCTION() EWidgetClipping GetClipping() const; EMouseCursor::Type GetCursor() const; EWidgetDesignFlags GetDesignerFlags() const; UFUNCTION() FVector2D GetDesiredSize() const; EFlowDirectionPreference GetFlowDirectionPreference() const;
	UFUNCTION() UGameInstance* GetGameInstance() const; template<class TGameInstance = UGameInstance> TGameInstance* GetGameInstance() const { return Cast<TGameInstance>(GetGameInstance()); } UFUNCTION() bool GetIsEnabled() const; UFUNCTION() virtual ULocalPlayer* GetOwningLocalPlayer() const; template<class T> T* GetOwningLocalPlayer() const { return Cast<T>(GetOwningLocalPlayer()); }
	UFUNCTION() virtual APlayerController* GetOwningPlayer() const; template<class TPlayerController = APlayerController> TPlayerController* GetOwningPlayer() const { return Cast<TPlayerController>(GetOwningPlayer()); } UFUNCTION() const FGeometry& GetPaintSpaceGeometry() const; UFUNCTION() UPanelWidget* GetParent() const; EWidgetPixelSnapping GetPixelSnapping() const; UFUNCTION() float GetRenderOpacity() const;
	const FWidgetTransform& GetRenderTransform() const; UFUNCTION() float GetRenderTransformAngle() const; FVector2D GetRenderTransformPivot() const; UFUNCTION() const FGeometry& GetTickSpaceGeometry() const; UWidget* GetToolTip() const; FText GetToolTipText() const; UFUNCTION() ESlateVisibility GetVisibility() const; virtual UWorld* GetWorld() const override;
	bool HasAnyDesignerFlags(EWidgetDesignFlags FlagsToCheck) const; UFUNCTION() bool HasAnyUserFocus() const; UFUNCTION() bool HasFocusedDescendants() const; UFUNCTION() bool HasKeyboardFocus() const; UFUNCTION() bool HasMouseCapture() const; UFUNCTION() bool HasMouseCaptureByUser(int32 UserIndex, int32 PointerIndex = -1) const; UFUNCTION() bool HasUserFocus(APlayerController* PlayerController) const;
	UFUNCTION() bool HasUserFocusedDescendants(APlayerController* PlayerController) const; UFUNCTION() void InvalidateLayoutAndVolatility(); bool IsChildOf(UWidget* PossibleParent); bool IsConstructed() const; bool IsDesignTime() const; UFUNCTION() virtual bool IsHovered() const; UFUNCTION() bool IsInViewport() const; bool IsPreviewTime() const; UFUNCTION() bool IsRendered() const; UFUNCTION() bool IsVisible() const;
	UFUNCTION() void K2_AddFieldValueChangedDelegate(FFieldNotificationId FieldId, FFieldValueChangedDynamicDelegate Delegate); UFUNCTION() void K2_RemoveFieldValueChangedDelegate(FFieldNotificationId FieldId, FFieldValueChangedDynamicDelegate Delegate); FDelegateHandle RegisterPostStateListener(const FOnWidgetStateBroadcast::FDelegate& ListenerDelegate, bool bBroadcastCurrentState = true);
	UFUNCTION() virtual void RemoveFromParent(); UFUNCTION() void ResetCursor(); UFUNCTION() void SetAllNavigationRules(EUINavigationRule Rule, FName WidgetToFocus); UFUNCTION() void SetClipping(EWidgetClipping InClipping); UFUNCTION() void SetCursor(EMouseCursor::Type InCursor); void SetFlowDirectionPreference(EFlowDirectionPreference FlowDirection); UFUNCTION() void SetFocus();
	UFUNCTION() virtual void SetIsEnabled(bool bInIsEnabled); UFUNCTION() void SetKeyboardFocus(); void SetNavigationMethod(const TInstancedStruct<FNavigationMethod>& NavigationMethod); UFUNCTION() void SetNavigationRule(EUINavigation Direction, EUINavigationRule Rule, FName WidgetToFocus); UFUNCTION() void SetNavigationRuleBase(EUINavigation Direction, EUINavigationRule Rule);
	UFUNCTION() void SetNavigationRuleCustom(EUINavigation Direction, FCustomWidgetNavigationDelegate InCustomDelegate); UFUNCTION() void SetNavigationRuleCustomBoundary(EUINavigation Direction, FCustomWidgetNavigationDelegate InCustomDelegate); UFUNCTION() void SetNavigationRuleExplicit(EUINavigation Direction, UWidget* InWidget); void SetPixelSnapping(EWidgetPixelSnapping InPixelSnapping);
	UFUNCTION() void SetRenderOpacity(float InOpacity); UFUNCTION() void SetRenderScale(FVector2D Scale); UFUNCTION() void SetRenderShear(FVector2D Shear); UFUNCTION() void SetRenderTransform(FWidgetTransform InTransform); UFUNCTION() void SetRenderTransformAngle(float Angle); UFUNCTION() void SetRenderTransformPivot(FVector2D Pivot); UFUNCTION() void SetRenderTranslation(FVector2D Translation);
	UFUNCTION() void SetToolTip(UWidget* Widget); UFUNCTION() void SetToolTipText(const FText& InToolTipText); UFUNCTION() void SetUserFocus(APlayerController* PlayerController); UFUNCTION() virtual void SetVisibility(ESlateVisibility InVisibility); virtual void SynchronizeProperties();
	template<class WidgetType> TSharedRef<WidgetType> TakeDerivedWidget(ConstructMethodType ConstructMethod) { static_assert(TIsDerivedFrom<WidgetType, SObjectWidget>::IsDerived, "TakeDerivedWidget can only be used to create SObjectWidget instances"); return StaticCastSharedRef<WidgetType>(TakeWidget_Private(ConstructMethod)); } TSharedRef<SWidget> TakeWidget();
	void UnregisterPostStateListener(const FDelegateHandle& ListenerDelegate); virtual void BeginDestroy() override; virtual void FinishDestroy() override; virtual bool Modify(bool bAlwaysMarkDirty = true) override; virtual void PreSave(FObjectPreSaveContext ObjectSaveContext) override;
	virtual FDelegateHandle AddFieldValueChangedDelegate(UE::FieldNotification::FFieldId InFieldId, FFieldValueChangedDelegate InNewDelegate) override; virtual void BroadcastFieldValueChanged(UE::FieldNotification::FFieldId InFieldId) override; virtual int32 RemoveAllFieldValueChangedDelegates(FDelegateUserObjectConst InUserObject) override;
	virtual int32 RemoveAllFieldValueChangedDelegates(UE::FieldNotification::FFieldId InFieldId, FDelegateUserObjectConst InUserObject) override; virtual bool RemoveFieldValueChangedDelegate(UE::FieldNotification::FFieldId InFieldId, FDelegateHandle InHandle) override; static ESlateVisibility ConvertRuntimeToSerializedVisibility(const EVisibility& Input);
	static FSizeParam ConvertSerializedSizeParamToRuntime(const FSlateChildSize& Input); static EVisibility ConvertSerializedVisibilityToRuntime(ESlateVisibility Input); static TSubclassOf<UPropertyBinding> FindBinderClassForDestination(FProperty* Property); static UWidget* FindChildContainingDescendant(UWidget* Root, UWidget* Descendant); static FString GetDefaultFontName();
	struct FFieldNotificationClassDescriptor : public ::UE::FieldNotification::IClassDescriptor { static const ::UE::FieldNotification::FFieldId ToolTipText; static const ::UE::FieldNotification::FFieldId Visibility; static const ::UE::FieldNotification::FFieldId bIsEnabled; virtual void ForEachField(const UClass* Class, TFunctionRef<bool(::UE::FieldNotification::FFieldId FieldId)> Callback) const override; };
	virtual const ::UE::FieldNotification::IClassDescriptor& GetFieldNotificationDescriptor() const override;
#if WITH_EDITOR
	UPROPERTY() uint8 bExpandedInDesigner:1; UPROPERTY() uint8 bHiddenInDesigner:1; UPROPERTY() uint8 bLockedInDesigner:1; virtual void ConnectEditorData(); void CreatedFromPalette(); void DeselectByDesigner(); const FString& GetCategoryName() const; const FString& GetDisplayLabel() const; virtual FString GetLabelMetadata() const; FText GetLabelText() const; FText GetLabelTextWithMetadata() const;
	virtual const FText GetPaletteCategory(); bool IsGeneratedName() const; bool IsLockedInDesigner() const; bool IsVisibleInDesigner() const; virtual void OnBeginEditByDesigner(); virtual void OnCreationFromPalette(); virtual void OnDescendantDeselectedByDesigner(UWidget* DescendantWidget); virtual void OnDescendantSelectedByDesigner(UWidget* DescendantWidget); virtual void OnDeselectedByDesigner();
	virtual void OnDesignerChanged(const FDesignerChangedEventArgs& EventArgs); virtual void OnEndEditByDesigner(); virtual void OnSelectedByDesigner(); void SelectByDesigner(); void SetCategoryName(const FString& InValue); virtual void SetDesignerFlags(EWidgetDesignFlags NewFlags); void SetDisplayLabel(const FString& DisplayLabel); virtual void SetLockedInDesigner(bool NewLockedInDesigner);
	virtual void ValidateCompiledDefaults(IWidgetCompilerLog& CompileLog) const; virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
protected:
	void BroadcastBinaryPostStateChange(const FWidgetStateBitfield& StateChange, bool bInValue); void BroadcastEnumPostStateChange(const FWidgetStateBitfield& StateChange); bool CanSafelyRouteCall(); TOptional<float> ConvertFloatToOptionalFloat(TAttribute<float> InFloat) const; FSlateColor ConvertLinearColorToSlateColor(TAttribute<FLinearColor> InLinearColor) const;
	EVisibility ConvertVisibility(TAttribute<ESlateVisibility> SerializedType) const; virtual TSharedPtr<SWidget> GetAccessibleWidget() const; UFUNCTION() void K2_BroadcastFieldValueChanged(FFieldNotificationId FieldId); virtual void OnBindingChanged(const FName& Property); virtual void OnWidgetRebuilt(); virtual TSharedRef<SWidget> RebuildWidget(); void SynchronizeAccessibleData(); void UpdateRenderTransform();
	UPROPERTY() float RenderOpacity; TWeakPtr<SWidget> MyWidget; TWeakPtr<SObjectWidget> MyGCWidget; UPROPERTY() TArray<TObjectPtr<UPropertyBinding>> NativeBindings; static TArray<TSubclassOf<UPropertyBinding>> BinderClasses;
#if WITH_EDITOR
	TSharedRef<SWidget> CreateDesignerOutline(TSharedRef<SWidget> Content) const; FText GetDisplayNameBase() const; EVisibility GetVisibilityInDesigner() const; virtual TSharedRef<SWidget> RebuildDesignWidget(TSharedRef<SWidget> Content);
#endif
private:
	UPROPERTY() TObjectPtr<USlateAccessibleWidgetData> AccessibleWidgetData; bool bRoutedSynchronizeProperties; UPROPERTY() EWidgetPixelSnapping PixelSnapping;
	UObject* GetSourceAssetOrClass() const; bool IsEditorWidget() const; void SetNavigationRuleInternal(EUINavigation Direction, EUINavigationRule Rule, FName WidgetToFocus, UWidget* InWidget, FCustomWidgetNavigationDelegate InCustomDelegate); void SetVisibilityInternal(ESlateVisibility InVisibility); TBitArray<> EnabledFieldNotifications; TSharedRef<SWidget> TakeWidget_Private(ConstructMethodType ConstructMethod);
	UE::FieldNotification::FFieldMulticastDelegate Delegates;
#if WITH_EDITOR
	UPROPERTY() FString CategoryName; UPROPERTY() uint8 DesignerFlags; TWeakPtr<SWidget> DesignWrapperWidget; UPROPERTY() FString DisplayLabel; FText K2_Cache_AccessibleSummaryText; FText K2_Cache_AccessibleText; bool K2_Cache_bIsEnabled; FText K2_Cache_ToolTipText;
#endif
};
