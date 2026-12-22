#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Components/InputComponent.h"
#include "Framework/Commands/InputChord.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputTriggers.h"
#include "Delegates/IDelegateInstance.h"
enum class EInputBindingClone : uint8 { ForceClone };
DECLARE_DELEGATE(FEnhancedInputActionHandlerSignature); DECLARE_DELEGATE_OneParam(FEnhancedInputActionHandlerValueSignature, const FInputActionValue&); DECLARE_DELEGATE_OneParam(FEnhancedInputActionHandlerInstanceSignature, const FInputActionInstance&); DECLARE_DYNAMIC_DELEGATE_FourParams(FEnhancedInputActionHandlerDynamicSignature, FInputActionValue, ActionValue, float, ElapsedTime, float, TriggeredTime, const UInputAction*, SourceAction);
DECLARE_DELEGATE_TwoParams(FInputDebugKeyHandlerSignature, FKey, FInputActionValue); DECLARE_DYNAMIC_DELEGATE_TwoParams(FInputDebugKeyHandlerDynamicSignature, FKey, Key, FInputActionValue, ActionValue);
struct FInputBindingHandle
{
	FInputBindingHandle(); FInputBindingHandle(const FInputBindingHandle& CloneFrom, EInputBindingClone); virtual ~FInputBindingHandle() {} uint32 GetHandle() const; bool operator==(const FInputBindingHandle& Rhs) const;
protected:
	uint32 Handle;
private:
	FInputBindingHandle(const FInputBindingHandle&) = delete; FInputBindingHandle& operator=(const FInputBindingHandle&) = delete;
};
struct FEnhancedInputActionEventBinding : public FInputBindingHandle
{
	FEnhancedInputActionEventBinding(); FEnhancedInputActionEventBinding(const FEnhancedInputActionEventBinding& CloneFrom, EInputBindingClone Clone); FEnhancedInputActionEventBinding(const UInputAction* InAction, ETriggerEvent InTriggerEvent, const bool bRequestsConsumption = false);
	const UInputAction* GetAction() const; ETriggerEvent GetTriggerEvent() const; virtual UObject* GetUObject() const = 0; virtual void Execute(const FInputActionInstance& ActionData) const = 0; virtual TUniquePtr<FEnhancedInputActionEventBinding> Clone() const = 0; virtual bool IsBoundToObject(FDelegateUserObjectConst Object) const = 0; virtual void SetShouldFireWithEditorScriptGuard(const bool bNewValue) = 0; bool ShouldConsume() const; void SetShouldConsume(const bool bNewConsumeValue);
protected:
	TWeakObjectPtr<const UInputAction> Action; ETriggerEvent TriggerEvent; uint8 bConsumes:1;
};
struct FEnhancedInputActionValueBinding : public FInputBindingHandle
{
	FEnhancedInputActionValueBinding(); FEnhancedInputActionValueBinding(const UInputAction* InAction); FEnhancedInputActionValueBinding(const FEnhancedInputActionValueBinding&); FEnhancedInputActionValueBinding& operator=(const FEnhancedInputActionValueBinding&);
	const UInputAction* GetAction() const; FInputActionValue GetValue() const;
protected:
	TWeakObjectPtr<const UInputAction> Action; FInputActionValue CurrentValue;
};
struct FInputDebugKeyBinding : public FInputBindingHandle
{
	FInputDebugKeyBinding(); FInputDebugKeyBinding(const FInputDebugKeyBinding& CloneFrom, EInputBindingClone Clone); FInputDebugKeyBinding(const FInputChord InChord, const EInputEvent InKeyEvent, bool bInExecuteWhenPaused);
	bool bExecuteWhenPaused; FInputChord Chord; TEnumAsByte<EInputEvent> KeyEvent;
};
class UEnhancedInputComponent : public UInputComponent
{
	UE_STUB_CLASS(UEnhancedInputComponent, UInputComponent)
	UEnhancedInputComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	FEnhancedInputActionValueBinding& BindActionValue(const UInputAction* Action); virtual void ClearActionBindings() override; void ClearActionEventBindings(); void ClearActionValueBindings(); virtual void ClearBindingsForObject(UObject* InOwner) override; void ClearDebugKeyBindings(); const TArray<TUniquePtr<FEnhancedInputActionEventBinding>>& GetActionEventBindings() const;
	const TArray<FEnhancedInputActionValueBinding>& GetActionValueBindings() const; UFUNCTION() FInputActionValue GetBoundActionValue(const UInputAction* Action) const; const TArray<TUniquePtr<FInputDebugKeyBinding>>& GetDebugKeyBindings() const; virtual bool HasBindings() const override; bool RemoveActionEventBinding(const int32 BindingIndex); bool RemoveActionValueBinding(const int32 BindingIndex);
	bool RemoveBinding(const FInputBindingHandle& BindingToRemove); bool RemoveBindingByHandle(const uint32 Handle); bool RemoveDebugKeyBinding(const int32 BindingIndex); void SetShouldFireDelegatesInEditor(const bool bInNewValue); bool ShouldFireDelegatesInEditor() const;
	template<class UserClass, typename... VarTypes> FEnhancedInputActionEventBinding& BindAction(const UInputAction* Action, ETriggerEvent TriggerEvent, UserClass* Object, typename FEnhancedInputActionHandlerSignature::template TMethodPtr<UserClass, VarTypes...> Func, VarTypes... Vars);
	template<class UserClass, typename... VarTypes> FEnhancedInputActionEventBinding& BindAction(const UInputAction* Action, ETriggerEvent TriggerEvent, UserClass* Object, typename FEnhancedInputActionHandlerValueSignature::template TMethodPtr<UserClass, VarTypes...> Func, VarTypes... Vars);
	template<class UserClass, typename... VarTypes> FEnhancedInputActionEventBinding& BindAction(const UInputAction* Action, ETriggerEvent TriggerEvent, UserClass* Object, typename FEnhancedInputActionHandlerInstanceSignature::template TMethodPtr<UserClass, VarTypes...> Func, VarTypes... Vars);
	FEnhancedInputActionEventBinding& BindAction(const UInputAction* Action, ETriggerEvent TriggerEvent, UObject* Object, FName FunctionName);
	template<typename FunctorType, typename... VarTypes> FEnhancedInputActionEventBinding& BindActionValueLambda(const UInputAction* Action, ETriggerEvent TriggerEvent, FunctorType&& InFunctor, VarTypes&&... Vars) { static_assert(std::is_invocable_v<std::decay_t<FunctorType>&, const FInputActionValue&, std::decay_t<VarTypes>&...>, "the lambda must take const FInputActionValue&"); __builtin_trap(); }
	template<typename FunctorType, typename... VarTypes> FEnhancedInputActionEventBinding& BindActionInstanceLambda(const UInputAction* Action, ETriggerEvent TriggerEvent, FunctorType&& InFunctor, VarTypes&&... Vars) { static_assert(std::is_invocable_v<std::decay_t<FunctorType>&, const FInputActionInstance&, std::decay_t<VarTypes>&...>, "the lambda must take const FInputActionInstance&"); __builtin_trap(); }
	FInputDebugKeyBinding& BindDebugKey(const FInputChord Chord, const EInputEvent KeyEvent, UObject* Object, FName FunctionName, bool bExecuteWhenPaused = true); template<class UserClass> FInputDebugKeyBinding& BindDebugKey(const FInputChord Chord, const EInputEvent KeyEvent, UserClass* Object, typename FInputDebugKeyHandlerSignature::TMethodPtr<UserClass> Func, bool bExecuteWhenPaused = true);
	template<class UserClass> FInputActionBinding& BindAction(const FName ActionName, const EInputEvent KeyEvent, UserClass* Object, typename FInputActionHandlerSignature::template TMethodPtr<UserClass> Func) = delete;
	template<class UserClass> FInputActionBinding& BindAction(const FName ActionName, const EInputEvent KeyEvent, UserClass* Object, typename FInputActionHandlerWithKeySignature::template TMethodPtr<UserClass> Func) = delete;
	template<class DelegateType, class UserClass, typename... VarTypes> FInputActionBinding& BindAction(const FName ActionName, const EInputEvent KeyEvent, UserClass* Object, typename DelegateType::template TMethodPtr<UserClass, VarTypes...> Func, VarTypes... Vars) = delete;
	template<class UserClass> FInputAxisBinding& BindAxis(const FName AxisName, UserClass* Object, typename FInputAxisHandlerSignature::template TMethodPtr<UserClass> Func) = delete; FInputAxisBinding& BindAxis(const FName AxisName) = delete; template<class UserClass> FInputAxisKeyBinding& BindAxisKey(const FKey AxisKey, UserClass* Object, typename FInputAxisHandlerSignature::template TMethodPtr<UserClass> Func) = delete;
	FInputAxisKeyBinding& BindAxisKey(const FKey AxisKey) = delete; template<class UserClass> FInputVectorAxisBinding& BindVectorAxis(const FKey AxisKey, UserClass* Object, typename FInputVectorAxisHandlerSignature::template TMethodPtr<UserClass> Func) = delete; FInputVectorAxisBinding& BindVectorAxis(const FKey AxisKey) = delete;
	template<class UserClass> FInputKeyBinding& BindKey(const FInputChord Chord, const EInputEvent KeyEvent, UserClass* Object, typename FInputActionHandlerSignature::template TMethodPtr<UserClass> Func) = delete; template<class UserClass> FInputKeyBinding& BindKey(const FKey Key, const EInputEvent KeyEvent, UserClass* Object, typename FInputActionHandlerSignature::template TMethodPtr<UserClass> Func) = delete;
	template<class UserClass> FInputTouchBinding& BindTouch(const EInputEvent KeyEvent, UserClass* Object, typename FInputTouchHandlerSignature::template TMethodPtr<UserClass> Func) = delete; template<class UserClass> FInputGestureBinding& BindGesture(const FKey GestureKey, UserClass* Object, typename FInputGestureHandlerSignature::template TMethodPtr<UserClass> Func) = delete;
};
