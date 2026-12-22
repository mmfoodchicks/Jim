#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Class.h"
#include "UObject/UObjectGlobals.h"
#include "Templates/SubclassOf.h"
#include "StubStats.h"
#include "Styling/SlateColor.h"
#include "Layout/Geometry.h"
#include "Input/CursorReply.h"
#include "Input/Reply.h"
#include "Input/NavigationReply.h"
#include "Engine/LocalPlayer.h"
#include "Engine/EngineTypes.h"
#include "Components/SlateWrapperTypes.h"
#include "Components/Widget.h"
#include "Components/NamedSlotInterface.h"
#include "Widgets/Layout/Anchors.h"
#include "Animation/WidgetAnimationEvents.h"
#include "Animation/WidgetAnimationHandle.h"
#include "Animation/WidgetAnimationState.h"
#include "Blueprint/UMGSequencePlayMode.h"
#include "Blueprint/WidgetChild.h"
class APawn; class APlayerCameraManager; class APlayerState; class FPaintArgs; class FSlateRect; class FSlateWindowElementList; class FWeakWidgetPath; class FWidgetPath; class FWidgetStyle; class IWidgetCompilerLog; class UDragDropOperation; class UInputComponent; class UNamedSlot; class USoundBase; class UTexture2D; class UUMGSequencePlayer; class UUMGSequenceTickManager; class UUserWidgetExtension; class UWidgetAnimation; class UWidgetBlueprintGeneratedClass; class UWidgetTree; enum class ELatentActionChangeType;
enum class EDesignPreviewSizeMode : uint8 { FillScreen, Custom, CustomOnScreen, Desired, DesiredOnScreen };
enum class EWidgetTickFrequency : uint8 { Never = 0, Auto };
enum class EWidgetAnimationEvent : uint8 { Started, Finished };
enum class EQueuedWidgetAnimationMode : uint8 { Play, PlayTo, Forward, Reverse, Stop, Pause, None };
enum class ERequiresLegacyPlayer : uint8 { AutoDetect, Yes, No };
DECLARE_DYNAMIC_DELEGATE(FOnInputAction); DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnConstructEvent); DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnVisibilityChangedEvent, ESlateVisibility, InVisibility);
struct FNamedSlotBinding
{
	UE_STUB_STRUCT(FNamedSlotBinding)
	FNamedSlotBinding();
	UPROPERTY() TObjectPtr<UWidget> Content; UPROPERTY() FGuid Guid; UPROPERTY() FName Name;
};
struct FAnimationEventBinding
{
	UE_STUB_STRUCT(FAnimationEventBinding)
	FAnimationEventBinding();
	UPROPERTY() TObjectPtr<UWidgetAnimation> Animation; UPROPERTY() EWidgetAnimationEvent AnimationEvent; UPROPERTY() FWidgetAnimationDynamicEvent Delegate; UPROPERTY() FName UserTag;
};
struct FPaintContext
{
	UE_STUB_STRUCT(FPaintContext)
	FPaintContext(); FPaintContext(const FGeometry& InAllottedGeometry, const FSlateRect& InMyCullingRect, FSlateWindowElementList& InOutDrawElements, const int32 InLayerId, const FWidgetStyle& InWidgetStyle, const bool bInParentEnabled);
	const FGeometry& AllottedGeometry; bool bParentEnabled; int32 LayerId; int32 MaxLayer; const FSlateRect& MyCullingRect; FSlateWindowElementList& OutDrawElements; const FWidgetStyle& WidgetStyle;
	void operator=(const FPaintContext& Other);
};
struct FQueuedWidgetAnimationTransition
{
	UE_STUB_STRUCT(FQueuedWidgetAnimationTransition)
	FQueuedWidgetAnimationTransition();
	TOptional<bool> bRestoreState; TOptional<float> EndAtTime; TOptional<int32> NumLoopsToPlay; TOptional<float> PlaybackSpeed; TOptional<EUMGSequencePlayMode::Type> PlayMode; TOptional<float> StartAtTime; EQueuedWidgetAnimationMode TransitionMode; UPROPERTY() TObjectPtr<UWidgetAnimation> WidgetAnimation;
};
class UUserWidget : public UWidget, public INamedSlotInterface
{
	friend class SObjectWidget; friend class UUMGSequencePlayer; friend class UWidgetBlueprintGeneratedClass;
public:
	DECLARE_EVENT_OneParam(UUserWidget, FNativeOnDestruct, UUserWidget*); DECLARE_EVENT_OneParam(UUserWidget, FNativeOnVisibilityChangedEvent, ESlateVisibility);
	UE_STUB_CLASS(UUserWidget, UWidget)
	UUserWidget(const FObjectInitializer& ObjectInitializer);
	UPROPERTY() TArray<TObjectPtr<UUMGSequencePlayer>> ActiveSequencePlayers; UPROPERTY() TObjectPtr<UUMGSequenceTickManager> AnimationTickManager; uint8 bAutomaticallyRegisterInputOnConstruction:1; UPROPERTY() uint8 bHasScriptImplementedPaint:1; UPROPERTY() uint8 bHasScriptImplementedTick:1; UPROPERTY() UE_DEPRECATED(5.2, "Use the getter or setter.") uint8 bIsFocusable:1;
	UPROPERTY() UE_DEPRECATED(5.2, "Use the getter or setter.") uint8 bStopAction:1; UPROPERTY() UE_DEPRECATED(5.2, "Use the getter or setter.") FLinearColor ColorAndOpacity; UPROPERTY() FGetLinearColor ColorAndOpacityDelegate; UPROPERTY() UE_DEPRECATED(5.2, "Use the getter or setter.") FSlateColor ForegroundColor; UPROPERTY() FGetSlateColor ForegroundColorDelegate; FNativeOnDestruct OnNativeDestruct;
	FNativeOnVisibilityChangedEvent OnNativeVisibilityChanged; UPROPERTY() FOnVisibilityChangedEvent OnVisibilityChanged; UPROPERTY() UE_DEPRECATED(5.2, "Use the getter or setter.") FMargin Padding; UPROPERTY() UE_DEPRECATED(5.2, "Use the getter or setter.") int32 Priority; UPROPERTY() TArray<FQueuedWidgetAnimationTransition> QueuedWidgetAnimationTransitions;
	UPROPERTY() TArray<TObjectPtr<UUMGSequencePlayer>> StoppedSequencePlayers; UPROPERTY() TObjectPtr<UWidgetTree> WidgetTree;
	UFUNCTION() UUserWidgetExtension* AddExtension(TSubclassOf<UUserWidgetExtension> InExtensionType); template<typename ExtensionType> ExtensionType* AddExtension() { return CastChecked<ExtensionType>(AddExtension(ExtensionType::StaticClass()), ECastCheckedType::NullAllowed); } UFUNCTION() bool AddToPlayerScreen(int32 ZOrder = 0); UFUNCTION() void AddToViewport(int32 ZOrder = 0);
	UFUNCTION() void BindToAnimationEvent(UWidgetAnimation* Animation, FWidgetAnimationDynamicEvent Delegate, EWidgetAnimationEvent AnimationEvent, FName UserTag = NAME_None); UFUNCTION() void BindToAnimationFinished(UWidgetAnimation* Animation, FWidgetAnimationDynamicEvent Delegate); UFUNCTION() void BindToAnimationStarted(UWidgetAnimation* Animation, FWidgetAnimationDynamicEvent Delegate);
	UFUNCTION() void CancelLatentActions(); UFUNCTION(BlueprintImplementableEvent) void Construct(); UFUNCTION(BlueprintImplementableEvent) void Destruct(); void DuplicateAndInitializeFromWidgetTree(UWidgetTree* InWidgetTree, const TMap<FName, UWidget*>& NamedSlotContentToMerge); UFUNCTION() void FlushAnimations(); UFUNCTION() FVector2D GetAlignmentInViewport() const; UFUNCTION() FAnchors GetAnchorsInViewport() const;
	UFUNCTION() float GetAnimationCurrentTime(const UWidgetAnimation* InAnimation) const; const FLinearColor& GetColorAndOpacity() const; UWidget* GetDesiredFocusWidget() const; FName GetDesiredFocusWidgetName() const; EWidgetTickFrequency GetDesiredTickFrequency() const;
	UFUNCTION() UUserWidgetExtension* GetExtension(TSubclassOf<UUserWidgetExtension> ExtensionType) const; template<typename ExtensionType> ExtensionType* GetExtension() const { return CastChecked<ExtensionType>(GetExtension(ExtensionType::StaticClass()), ECastCheckedType::NullAllowed); } UFUNCTION() TArray<UUserWidgetExtension*> GetExtensions(TSubclassOf<UUserWidgetExtension> ExtensionType) const;
	const FSlateColor& GetForegroundColor() const; int32 GetInputActionPriority() const; UFUNCTION() bool GetIsVisible() const; UFUNCTION() APlayerCameraManager* GetOwningPlayerCameraManager() const; template<class T> T* GetOwningPlayerCameraManager() const { return Cast<T>(GetOwningPlayerCameraManager()); }
	UFUNCTION() APawn* GetOwningPlayerPawn() const; template<class T> T* GetOwningPlayerPawn() const { return Cast<T>(GetOwningPlayerPawn()); }
	template<class TPlayerState = APlayerState> TPlayerState* GetOwningPlayerState(bool bChecked = false) const { if (auto Controller = GetOwningPlayer()) return !bChecked ? Cast<TPlayerState>(Controller->PlayerState) : CastChecked<TPlayerState>(Controller->PlayerState, ECastCheckedType::NullAllowed); return nullptr; } FMargin GetPadding() const; const FLocalPlayerContext& GetPlayerContext() const;
	UWidget* GetRootWidget() const; TSharedPtr<SWidget> GetSlateWidgetFromName(const FName& Name) const; UWidget* GetWidgetFromName(const FName& Name) const; UWidget* GetWidgetHandle(TSharedRef<SWidget> InWidget); UWidgetBlueprintGeneratedClass* GetWidgetTreeOwningClass() const; virtual bool Initialize(); UFUNCTION() bool IsAnimationPlaying(const UWidgetAnimation* InAnimation) const;
	UFUNCTION() bool IsAnimationPlayingForward(const UWidgetAnimation* InAnimation); UFUNCTION() bool IsAnyAnimationPlaying() const; virtual bool IsEditorUtility() const; bool IsFocusable() const; bool IsInputActionBlocking() const; UFUNCTION(BlueprintImplementableEvent) bool IsInteractable() const; UFUNCTION() bool IsPlayingAnimation() const;
	UFUNCTION(BlueprintImplementableEvent) void OnAddedToFocusPath(FFocusEvent InFocusEvent); UFUNCTION(BlueprintImplementableEvent) FEventReply OnAnalogValueChanged(FGeometry MyGeometry, FAnalogInputEvent InAnalogInputEvent); UFUNCTION(BlueprintImplementableEvent) void OnDragCancelled(const FPointerEvent& PointerEvent, UDragDropOperation* Operation);
	UFUNCTION(BlueprintImplementableEvent) void OnDragDetected(FGeometry MyGeometry, const FPointerEvent& PointerEvent, UDragDropOperation*& Operation); UFUNCTION(BlueprintImplementableEvent) void OnDragEnter(FGeometry MyGeometry, FPointerEvent PointerEvent, UDragDropOperation* Operation); UFUNCTION(BlueprintImplementableEvent) void OnDragLeave(FPointerEvent PointerEvent, UDragDropOperation* Operation);
	UFUNCTION(BlueprintImplementableEvent) bool OnDragOver(FGeometry MyGeometry, FPointerEvent PointerEvent, UDragDropOperation* Operation); UFUNCTION(BlueprintImplementableEvent) bool OnDrop(FGeometry MyGeometry, FPointerEvent PointerEvent, UDragDropOperation* Operation); UFUNCTION(BlueprintImplementableEvent) void OnFocusLost(FFocusEvent InFocusEvent);
	UFUNCTION(BlueprintImplementableEvent) FEventReply OnFocusReceived(FGeometry MyGeometry, FFocusEvent InFocusEvent); UFUNCTION(BlueprintImplementableEvent) void OnInitialized(); UFUNCTION(BlueprintImplementableEvent) FEventReply OnKeyChar(FGeometry MyGeometry, FCharacterEvent InCharacterEvent); UFUNCTION(BlueprintImplementableEvent) FEventReply OnKeyDown(FGeometry MyGeometry, FKeyEvent InKeyEvent);
	UFUNCTION(BlueprintImplementableEvent) FEventReply OnKeyUp(FGeometry MyGeometry, FKeyEvent InKeyEvent); UFUNCTION(BlueprintImplementableEvent) FEventReply OnMotionDetected(FGeometry MyGeometry, FMotionEvent InMotionEvent); UFUNCTION(BlueprintImplementableEvent) FEventReply OnMouseButtonDoubleClick(FGeometry InMyGeometry, const FPointerEvent& InMouseEvent);
	UFUNCTION(BlueprintImplementableEvent) FEventReply OnMouseButtonDown(FGeometry MyGeometry, const FPointerEvent& MouseEvent); UFUNCTION(BlueprintImplementableEvent) FEventReply OnMouseButtonUp(FGeometry MyGeometry, const FPointerEvent& MouseEvent); UFUNCTION(BlueprintImplementableEvent) void OnMouseCaptureLost();
	UFUNCTION(BlueprintImplementableEvent) void OnMouseEnter(FGeometry MyGeometry, const FPointerEvent& MouseEvent); UFUNCTION(BlueprintImplementableEvent) void OnMouseLeave(const FPointerEvent& MouseEvent); UFUNCTION(BlueprintImplementableEvent) FEventReply OnMouseMove(FGeometry MyGeometry, const FPointerEvent& MouseEvent);
	UFUNCTION(BlueprintImplementableEvent) FEventReply OnMouseWheel(FGeometry MyGeometry, const FPointerEvent& MouseEvent); UFUNCTION(BlueprintImplementableEvent) void OnPaint(FPaintContext& Context) const; UFUNCTION(BlueprintImplementableEvent) FEventReply OnPreviewKeyDown(FGeometry MyGeometry, FKeyEvent InKeyEvent);
	UFUNCTION(BlueprintImplementableEvent) FEventReply OnPreviewMouseButtonDown(FGeometry MyGeometry, const FPointerEvent& MouseEvent); UFUNCTION(BlueprintImplementableEvent) void OnRemovedFromFocusPath(FFocusEvent InFocusEvent); UFUNCTION(BlueprintImplementableEvent) FEventReply OnTouchEnded(FGeometry MyGeometry, const FPointerEvent& InTouchEvent);
	UFUNCTION(BlueprintImplementableEvent) FEventReply OnTouchFirstMove(FGeometry MyGeometry, const FPointerEvent& InTouchEvent); UFUNCTION(BlueprintImplementableEvent) FEventReply OnTouchForceChanged(FGeometry MyGeometry, const FPointerEvent& InTouchEvent); UFUNCTION(BlueprintImplementableEvent) FEventReply OnTouchGesture(FGeometry MyGeometry, const FPointerEvent& GestureEvent);
	UFUNCTION(BlueprintImplementableEvent) FEventReply OnTouchMoved(FGeometry MyGeometry, const FPointerEvent& InTouchEvent); UFUNCTION(BlueprintImplementableEvent) FEventReply OnTouchStarted(FGeometry MyGeometry, const FPointerEvent& InTouchEvent); UFUNCTION() float PauseAnimation(const UWidgetAnimation* InAnimation);
	UFUNCTION() FWidgetAnimationHandle PlayAnimation(UWidgetAnimation* InAnimation, float StartAtTime = 0.0f, int32 NumLoopsToPlay = 1, EUMGSequencePlayMode::Type PlayMode = EUMGSequencePlayMode::Forward, float PlaybackSpeed = 1.0f, bool bRestoreState = false); UFUNCTION() FWidgetAnimationHandle PlayAnimationForward(UWidgetAnimation* InAnimation, float PlaybackSpeed = 1.0f, bool bRestoreState = false);
	UFUNCTION() FWidgetAnimationHandle PlayAnimationReverse(UWidgetAnimation* InAnimation, float PlaybackSpeed = 1.0f, bool bRestoreState = false);
	UFUNCTION() FWidgetAnimationHandle PlayAnimationTimeRange(UWidgetAnimation* InAnimation, float StartAtTime = 0.0f, float EndAtTime = 0.0f, int32 NumLoopsToPlay = 1, EUMGSequencePlayMode::Type PlayMode = EUMGSequencePlayMode::Forward, float PlaybackSpeed = 1.0f, bool bRestoreState = false); UFUNCTION() void PlaySound(USoundBase* SoundToPlay); UFUNCTION(BlueprintImplementableEvent) void PreConstruct(bool IsDesignTime);
	UFUNCTION() float QueuePauseAnimation(const UWidgetAnimation* InAnimation); UFUNCTION() void QueuePlayAnimation(UWidgetAnimation* InAnimation, float StartAtTime = 0.0f, int32 NumLoopsToPlay = 1, EUMGSequencePlayMode::Type PlayMode = EUMGSequencePlayMode::Forward, float PlaybackSpeed = 1.0f, bool bRestoreState = false);
	UFUNCTION() void QueuePlayAnimationForward(UWidgetAnimation* InAnimation, float PlaybackSpeed = 1.0f, bool bRestoreState = false); UFUNCTION() void QueuePlayAnimationReverse(UWidgetAnimation* InAnimation, float PlaybackSpeed = 1.0f, bool bRestoreState = false);
	UFUNCTION() void QueuePlayAnimationTimeRange(UWidgetAnimation* InAnimation, float StartAtTime = 0.0f, float EndAtTime = 0.0f, int32 NumLoopsToPlay = 1, EUMGSequencePlayMode::Type PlayMode = EUMGSequencePlayMode::Forward, float PlaybackSpeed = 1.0f, bool bRestoreState = false); UFUNCTION() void QueueStopAllAnimations(); UFUNCTION() void QueueStopAnimation(const UWidgetAnimation* InAnimation);
	UFUNCTION() void RemoveExtension(UUserWidgetExtension* InExtension); UFUNCTION() void RemoveExtensions(TSubclassOf<UUserWidgetExtension> InExtensionType); template<typename ExtensionType> void RemoveExtensions() { RemoveExtensions(ExtensionType::StaticClass()); } UFUNCTION() void RemoveFromViewport(); UFUNCTION() void ReverseAnimation(const UWidgetAnimation* InAnimation);
	UFUNCTION() void SetAlignmentInViewport(FVector2D Alignment); UFUNCTION() void SetAnchorsInViewport(FAnchors Anchors); UFUNCTION() void SetAnimationCurrentTime(const UWidgetAnimation* InAnimation, float InTime); UFUNCTION() void SetColorAndOpacity(FLinearColor InColorAndOpacity); bool SetDesiredFocusWidget(FName WidgetName); UFUNCTION() bool SetDesiredFocusWidget(UWidget* Widget);
	UFUNCTION() void SetDesiredSizeInViewport(FVector2D Size); UFUNCTION() void SetForegroundColor(FSlateColor InForegroundColor); void SetIsFocusable(bool InIsFocusable); UFUNCTION() void SetNumLoopsToPlay(const UWidgetAnimation* InAnimation, int32 NumLoopsToPlay); void SetOwningLocalPlayer(ULocalPlayer* LocalPlayer); UFUNCTION() void SetOwningPlayer(APlayerController* LocalPlayerController);
	UFUNCTION() void SetPadding(FMargin InPadding); UFUNCTION() void SetPlaybackSpeed(const UWidgetAnimation* InAnimation, float PlaybackSpeed); void SetPlayerContext(const FLocalPlayerContext& InPlayerContext); UFUNCTION() void SetPositionInViewport(FVector2D Position, bool bRemoveDPIScale = true); UFUNCTION() void StopAllAnimations(); UFUNCTION() void StopAnimation(const UWidgetAnimation* InAnimation);
	UFUNCTION() void StopAnimationsAndLatentActions(); UFUNCTION(BlueprintImplementableEvent) void Tick(FGeometry MyGeometry, float InDeltaTime); UFUNCTION() void UnbindAllFromAnimationFinished(UWidgetAnimation* Animation); UFUNCTION() void UnbindAllFromAnimationStarted(UWidgetAnimation* Animation); UFUNCTION() void UnbindFromAnimationFinished(UWidgetAnimation* Animation, FWidgetAnimationDynamicEvent Delegate);
	UFUNCTION() void UnbindFromAnimationStarted(UWidgetAnimation* Animation, FWidgetAnimationDynamicEvent Delegate); void UpdateCanTick(); virtual ULocalPlayer* GetOwningLocalPlayer() const override; template<class T> T* GetOwningLocalPlayer() const { return Cast<T>(GetOwningLocalPlayer()); }
	virtual APlayerController* GetOwningPlayer() const override; template<class T> T* GetOwningPlayer() const { return Cast<T>(GetOwningPlayer()); } virtual UWorld* GetWorld() const override; virtual void SetVisibility(ESlateVisibility InVisibility) override; virtual void SynchronizeProperties() override; virtual void ReleaseSlateResources(bool bReleaseChildren) override; virtual void BeginDestroy() override;
	virtual bool IsAsset() const override; virtual void PostDuplicate(bool bDuplicateForPIE) override; virtual void PostLoad() override; virtual void PreSave(FObjectPreSaveContext ObjectSaveContext) override; virtual UWidget* GetContentForSlot(FName SlotName) const override; virtual void GetSlotNames(TArray<FName>& SlotNames) const override; virtual void SetContentForSlot(FName SlotName, UWidget* Content) override;
	static void AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector); static UUserWidget* CreateInstanceInternal(UObject* Outer, TSubclassOf<UUserWidget> UserWidgetClass, FName WidgetName, UWorld* World, ULocalPlayer* LocalPlayer); static UUserWidget* CreateWidgetInstance(UWidget& OwningWidget, TSubclassOf<UUserWidget> UserWidgetClass, FName WidgetName);
	static UUserWidget* CreateWidgetInstance(UWidgetTree& OwningWidgetTree, TSubclassOf<UUserWidget> UserWidgetClass, FName WidgetName); static UUserWidget* CreateWidgetInstance(APlayerController& OwnerPC, TSubclassOf<UUserWidget> UserWidgetClass, FName WidgetName); static UUserWidget* CreateWidgetInstance(UGameInstance& GameInstance, TSubclassOf<UUserWidget> UserWidgetClass, FName WidgetName);
	static UUserWidget* CreateWidgetInstance(UWorld& World, TSubclassOf<UUserWidget> UserWidgetClass, FName WidgetName); static uint32& GetInitializingFromWidgetTree(); static void OnLatentActionsChanged(UObject* ObjectWhichChanged, ELatentActionChangeType ChangeType);
#if WITH_EDITOR
	UPROPERTY() EDesignPreviewSizeMode DesignSizeMode; UPROPERTY() FVector2D DesignTimeSize; UPROPERTY() FText PaletteCategory; UPROPERTY() TObjectPtr<UTexture2D> PreviewBackground; void AssignGUIDToBindings(); void UpdateBindingForSlot(FName SlotName); void ValidateBlueprint(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const;
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const; virtual const FText GetPaletteCategory() override; virtual void OnDesignerChanged(const FDesignerChangedEventArgs& EventArgs) override; virtual void SetDesignerFlags(EWidgetDesignFlags NewFlags) override; virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
protected:
	void BroadcastAnimationStateChange(const UUMGSequencePlayer& Player, EWidgetAnimationEvent AnimationEvent); void ConditionalTearDownAnimations(); virtual void CreateInputComponent(); virtual void DestroyInputComponent(); void DisableAnimations(); void ExecuteQueuedAnimationTransitions(); TSharedPtr<const FWidgetAnimationState> GetAnimationState(const UWidgetAnimation* InAnimation) const;
	TSharedPtr<FWidgetAnimationState> GetAnimationState(const UWidgetAnimation* InAnimation); virtual ERequiresLegacyPlayer GetLegacyPlayerRequirement() const; FVector2D GetMinimumDesiredSize() const; TSharedPtr<FWidgetAnimationState> GetOrAddAnimationState(UWidgetAnimation* InAnimation); void HandleOwningLocalPlayerControllerChanged(APlayerController* NewPlayerController); virtual void InitializeInputComponent();
	void InitializeNamedSlots(); virtual void InitializeNativeClassData(); void Invalidate(EInvalidateWidgetReason InvalidateReason); UFUNCTION() bool IsListeningForInputAction(FName ActionName) const; FLinearColor K2_Gate_ColorAndOpacity(); FSlateColor K2_Gate_ForegroundColor(); UFUNCTION() void ListenForInputAction(FName ActionName, TEnumAsByte<EInputEvent> EventType, bool bConsume, FOnInputAction Callback);
	virtual void NativeConstruct(); virtual void NativeDestruct(); virtual bool NativeIsInteractable() const; virtual void NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent); virtual FReply NativeOnAnalogValueChanged(const FGeometry& InGeometry, const FAnalogInputEvent& InAnalogEvent); virtual FCursorReply NativeOnCursorQuery(const FGeometry& InGeometry, const FPointerEvent& InCursorEvent);
	virtual void NativeOnDragCancelled(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation); virtual void NativeOnDragDetected(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, UDragDropOperation*& OutOperation); virtual void NativeOnDragEnter(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation);
	virtual void NativeOnDragLeave(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation); virtual bool NativeOnDragOver(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation); virtual bool NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation); virtual void NativeOnFinishedPointerInput();
	virtual void NativeOnFocusChanging(const FWeakWidgetPath& PreviousFocusPath, const FWidgetPath& NewWidgetPath, const FFocusEvent& InFocusEvent); virtual void NativeOnFocusLost(const FFocusEvent& InFocusEvent); virtual FReply NativeOnFocusReceived(const FGeometry& InGeometry, const FFocusEvent& InFocusEvent); virtual void NativeOnInitialized();
	virtual FReply NativeOnKeyChar(const FGeometry& InGeometry, const FCharacterEvent& InCharEvent); virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent); virtual FReply NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent); virtual FReply NativeOnMotionDetected(const FGeometry& InGeometry, const FMotionEvent& InMotionEvent);
	virtual FReply NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent); virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent); virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent); virtual void NativeOnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent);
	virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent); virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent); virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent); virtual FReply NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent);
	virtual FNavigationReply NativeOnNavigation(const FGeometry& InGeometry, const FNavigationEvent& InNavigationEvent); virtual FNavigationReply NativeOnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent, const FNavigationReply& InDefaultReply); virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent);
	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent); virtual void NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent); virtual FReply NativeOnTouchEnded(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent); virtual FReply NativeOnTouchFirstMove(const FGeometry& MyGeometry, const FPointerEvent& TouchEvent);
	virtual FReply NativeOnTouchForceChanged(const FGeometry& MyGeometry, const FPointerEvent& TouchEvent); virtual FReply NativeOnTouchGesture(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent); virtual FReply NativeOnTouchMoved(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent); virtual FReply NativeOnTouchStarted(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent);
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const; virtual void NativePreConstruct(); virtual bool NativeSupportsCustomNavigation() const; virtual bool NativeSupportsKeyboardFocus() const;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime); UFUNCTION(BlueprintNativeEvent) void OnAnimationFinished(const UWidgetAnimation* Animation); virtual void OnAnimationFinished_Implementation(const UWidgetAnimation* Animation); FOnWidgetAnimationEvent& OnAnimationFinishedPlaying(); virtual void OnAnimationFinishedPlaying(UUMGSequencePlayer& Player);
	UFUNCTION(BlueprintNativeEvent) void OnAnimationStarted(const UWidgetAnimation* Animation); virtual void OnAnimationStarted_Implementation(const UWidgetAnimation* Animation); virtual void OnAnimationStartedPlaying(UUMGSequencePlayer& Player); FOnWidgetAnimationEvent& OnAnimationStartedPlaying(); void OnInputAction(FOnInputAction Callback); void PostTickActionsAndAnimation(float InDeltaTime);
	UFUNCTION() void RegisterInputComponent(); void RemoveObsoleteBindings(const TArray<FName>& NamedSlots); UFUNCTION() void SetInputActionBlocking(bool bShouldBlock); UFUNCTION() void SetInputActionPriority(int32 NewPriority); void SetMinimumDesiredSize(FVector2D InMinimumDesiredSize); void StartListeningForPlayerControllerChanges(); virtual void StartProcessingInputScriptDelegates();
	UFUNCTION() void StopListeningForAllInputActions(); UFUNCTION() void StopListeningForInputAction(FName ActionName, TEnumAsByte<EInputEvent> EventType); void StopListeningForPlayerControllerChanges(); virtual void StopProcessingInputScriptDelegates(); void TearDownAnimations(); void TickActionsAndAnimation(float InDeltaTime); UFUNCTION() void UnregisterInputComponent(); virtual void OnWidgetRebuilt() override;
	virtual TSharedRef<SWidget> RebuildWidget() override; UPROPERTY() TObjectPtr<UInputComponent> InputComponent; UPROPERTY() TArray<FAnimationEventBinding> AnimationCallbacks;
#if WITH_EDITOR
	FMargin GetFullScreenOffset() const;
#endif
private:
	TArray<TSharedRef<FWidgetAnimationState>> ActiveAnimations; uint8 bAreExtensionsConstructed:1; uint8 bAreExtensionsPreConstructed:1; uint8 bInitialized:1; bool bIsTickingAnimations; uint8 bStoppingAllAnimations:1; TWeakObjectPtr<UWorld> CachedWorld; UPROPERTY() FWidgetChild DesiredFocusWidget; UPROPERTY() TArray<TObjectPtr<UUserWidgetExtension>> Extensions; FVector2D MinimumDesiredSize;
	UPROPERTY() TArray<FNamedSlotBinding> NamedSlotBindings; FOnWidgetAnimationEvent OnAnimationFinishedPlayingEvent; FOnWidgetAnimationEvent OnAnimationStartedPlayingEvent; FLocalPlayerContext PlayerContext; UPROPERTY() EWidgetTickFrequency TickFrequency;
	static uint32 bInitializingFromWidgetTree;
};
namespace CreateWidgetHelpers { bool ValidateUserWidgetClass(const UClass* UserWidgetClass); }
template<typename WidgetT = UUserWidget, typename OwnerType = UObject> WidgetT* CreateWidget(OwnerType OwningObject, TSubclassOf<UUserWidget> UserWidgetClass = WidgetT::StaticClass(), FName WidgetName = NAME_None)
{
	typedef std::remove_reference_t<decltype(*OwningObject)> OwnerT;
	static_assert(TIsDerivedFrom<WidgetT, UUserWidget>::IsDerived, "CreateWidget can only be used to create UserWidget instances. If creating a UWidget, use WidgetTree::ConstructWidget.");
	static_assert(TIsDerivedFrom<OwnerT, UWidget>::IsDerived || TIsDerivedFrom<OwnerT, UWidgetTree>::IsDerived || TIsDerivedFrom<OwnerT, APlayerController>::IsDerived || TIsDerivedFrom<OwnerT, UGameInstance>::IsDerived || TIsDerivedFrom<OwnerT, UWorld>::IsDerived, "The given OwningObject is not of a supported type for use with CreateWidget.");
	if (OwningObject) return Cast<WidgetT>(UUserWidget::CreateWidgetInstance(*OwningObject, UserWidgetClass, WidgetName));
	return nullptr;
}
