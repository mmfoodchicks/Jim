#pragma once
#include "CoreMinimal.h"
#include "Misc/Attribute.h"
#include "GenericPlatform/ICursor.h"
#include "Layout/Clipping.h"
#include "Layout/FlowDirection.h"
#include "Layout/Visibility.h"
#include "Rendering/SlateRenderTransform.h"
#include "SlotBase.h"
#include "Types/ISlateMetaData.h"
#include "Types/SlateAttribute.h"
#include "Widgets/Accessibility/SlateWidgetAccessibleTypes.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/WidgetPixelSnapping.h"
class IToolTip; class SUserWidget; class SWidget;
// SNew(Widget, RequiredArgs...).Argument(...) checks the argument names and types, the Construct call and the widget's constructor.
#define SNew(WidgetType, ...) MakeTDecl<WidgetType>(#WidgetType, __FILE__, __LINE__, RequiredArgs::MakeRequiredArgs(__VA_ARGS__)) <<= typename WidgetType::FArguments()
#define SAssignNew(ExposeAs, WidgetType, ...) MakeTDecl<WidgetType>(#WidgetType, __FILE__, __LINE__, RequiredArgs::MakeRequiredArgs(__VA_ARGS__)).Expose(ExposeAs) <<= typename WidgetType::FArguments()
#define SArgumentNew(InArgs, WidgetType, ...) MakeTDecl<WidgetType>(#WidgetType, __FILE__, __LINE__, RequiredArgs::MakeRequiredArgs(__VA_ARGS__)) <<= InArgs
#define SLATE_BEGIN_ARGS(InWidgetType) public: struct FArguments : public TSlateBaseNamedArgs<InWidgetType> { typedef FArguments WidgetArgsType; typedef InWidgetType WidgetType; FORCENOINLINE FArguments()
#define SLATE_END_ARGS() };
#define SLATE_PRIVATE_ATTRIBUTE_VARIABLE(AttrType, AttrName) TAttribute<AttrType> _##AttrName
#define SLATE_PRIVATE_ATTRIBUTE_FUNCTION(AttrType, AttrName) \
	WidgetArgsType& AttrName(const TAttribute<AttrType>& InAttribute) { _##AttrName = InAttribute; return static_cast<WidgetArgsType*>(this)->Me(); } \
	template<typename... VarTypes> WidgetArgsType& AttrName##_Static(std::type_identity_t<typename TAttribute<AttrType>::FGetter::template TFuncPtr<VarTypes...>> InFunc, VarTypes... Vars) { return static_cast<WidgetArgsType*>(this)->Me(); } \
	WidgetArgsType& AttrName##_Lambda(TFunction<AttrType(void)>&& InFunctor) { return static_cast<WidgetArgsType*>(this)->Me(); } \
	template<class UserClass, typename... VarTypes> WidgetArgsType& AttrName##_Raw(UserClass* InUserObject, typename TAttribute<AttrType>::FGetter::template TConstMethodPtr<UserClass, VarTypes...> InFunc, VarTypes... Vars) { return static_cast<WidgetArgsType*>(this)->Me(); } \
	template<class UserClass, typename... VarTypes> WidgetArgsType& AttrName(UserClass* InUserObject, typename TAttribute<AttrType>::FGetter::template TConstMethodPtr<UserClass, VarTypes...> InFunc, VarTypes... Vars) { return static_cast<WidgetArgsType*>(this)->Me(); } \
	template<class UserClass, typename... VarTypes> WidgetArgsType& AttrName##_UObject(UserClass* InUserObject, typename TAttribute<AttrType>::FGetter::template TConstMethodPtr<UserClass, VarTypes...> InFunc, VarTypes... Vars) { return static_cast<WidgetArgsType*>(this)->Me(); } \
	template<class UserClass, typename... VarTypes> WidgetArgsType& AttrName(TSharedRef<UserClass> InUserObjectRef, typename TAttribute<AttrType>::FGetter::template TConstMethodPtr<UserClass, VarTypes...> InFunc, VarTypes... Vars) { return static_cast<WidgetArgsType*>(this)->Me(); }
#define SLATE_ATTRIBUTE(AttrType, AttrName) SLATE_PRIVATE_ATTRIBUTE_VARIABLE(AttrType, AttrName); SLATE_PRIVATE_ATTRIBUTE_FUNCTION(AttrType, AttrName)
#define SLATE_PRIVATE_ARGUMENT_VARIABLE(ArgType, ArgName) ArgType _##ArgName
#define SLATE_PRIVATE_ARGUMENT_FUNCTION(ArgType, ArgName) WidgetArgsType& ArgName(ArgType InArg) { _##ArgName = InArg; return static_cast<WidgetArgsType*>(this)->Me(); }
#define SLATE_ARGUMENT(ArgType, ArgName) SLATE_PRIVATE_ARGUMENT_VARIABLE(ArgType, ArgName); SLATE_PRIVATE_ARGUMENT_FUNCTION(ArgType, ArgName)
#define SLATE_ARGUMENT_DEFAULT(ArgType, ArgName) SLATE_PRIVATE_ARGUMENT_FUNCTION(ArgType, ArgName) SLATE_PRIVATE_ARGUMENT_VARIABLE(ArgType, ArgName)
#define SLATE_STYLE_ARGUMENT(ArgType, ArgName) const ArgType* _##ArgName = nullptr; WidgetArgsType& ArgName(const ArgType* InArg) { _##ArgName = InArg; return static_cast<WidgetArgsType*>(this)->Me(); }
#define SLATE_NAMED_SLOT(DeclarationType, SlotName) NamedSlotProperty<DeclarationType> SlotName() { return NamedSlotProperty<DeclarationType>(*this, _##SlotName); } TAlwaysValidWidget _##SlotName;
#define SLATE_DEFAULT_SLOT(DeclarationType, SlotName) SLATE_NAMED_SLOT(DeclarationType, SlotName) DeclarationType& operator[](const TSharedRef<SWidget>& InChild) { _##SlotName.Widget = InChild; return *this; }
#define SLATE_SUPPORTS_SLOT(SlotType) SLATE_SLOT_ARGUMENT(SlotType, Slots)
#define SLATE_SLOT_ARGUMENT(SlotType, SlotName) TArray<typename SlotType::FSlotArguments> _##SlotName; WidgetArgsType& operator+(typename SlotType::FSlotArguments& SlotToAdd) { return static_cast<WidgetArgsType*>(this)->Me(); } WidgetArgsType& operator+(typename SlotType::FSlotArguments&& SlotToAdd) { return static_cast<WidgetArgsType*>(this)->Me(); }
#define SLATE_EVENT(DelegateName, EventName) \
	DelegateName _##EventName; \
	WidgetArgsType& EventName(const DelegateName& InDelegate) { _##EventName = InDelegate; return *this; } WidgetArgsType& EventName(DelegateName&& InDelegate) { _##EventName = (DelegateName&&)InDelegate; return *this; } \
	template<typename StaticFuncPtr, typename... VarTypes> WidgetArgsType& EventName##_Static(StaticFuncPtr InFunc, VarTypes... Vars) { _##EventName = DelegateName::CreateStatic(InFunc, Vars...); return *this; } \
	template<typename FunctorType, typename... VarTypes> WidgetArgsType& EventName##_Lambda(FunctorType&& InFunctor, VarTypes... Vars) { _##EventName = DelegateName::CreateLambda((FunctorType&&)InFunctor, Vars...); return *this; } \
	template<class UserClass, typename... VarTypes> WidgetArgsType& EventName##_Raw(UserClass* InUserObject, typename DelegateName::template TMethodPtr<UserClass, VarTypes...> InFunc, VarTypes... Vars) { return *this; } \
	template<class UserClass, typename... VarTypes> WidgetArgsType& EventName##_Raw(UserClass* InUserObject, typename DelegateName::template TConstMethodPtr<UserClass, VarTypes...> InFunc, VarTypes... Vars) { return *this; } \
	template<class UserClass, typename... VarTypes> WidgetArgsType& EventName(UserClass* InUserObject, typename DelegateName::template TMethodPtr<UserClass, VarTypes...> InFunc, VarTypes... Vars) { return *this; } \
	template<class UserClass, typename... VarTypes> WidgetArgsType& EventName(UserClass* InUserObject, typename DelegateName::template TConstMethodPtr<UserClass, VarTypes...> InFunc, VarTypes... Vars) { return *this; } \
	template<class UserClass, typename... VarTypes> WidgetArgsType& EventName##_UObject(UserClass* InUserObject, typename DelegateName::template TMethodPtr<UserClass, VarTypes...> InFunc, VarTypes... Vars) { return *this; } \
	template<class UserClass, typename... VarTypes> WidgetArgsType& EventName##_UObject(UserClass* InUserObject, typename DelegateName::template TConstMethodPtr<UserClass, VarTypes...> InFunc, VarTypes... Vars) { return *this; } \
	template<class UserClass, typename... VarTypes> WidgetArgsType& EventName(TSharedRef<UserClass> InUserObjectRef, typename DelegateName::template TMethodPtr<UserClass, VarTypes...> InFunc, VarTypes... Vars) { return *this; } \
	template<class UserClass, typename... VarTypes> WidgetArgsType& EventName(TSharedRef<UserClass> InUserObjectRef, typename DelegateName::template TConstMethodPtr<UserClass, VarTypes...> InFunc, VarTypes... Vars) { return *this; }
#define SLATE_SLOT_BEGIN_ARGS(SlotType, SlotParentType) public: struct FSlotArguments : public SlotParentType::FSlotArguments { using WidgetArgsType = SlotType::FSlotArguments; using SlotParentType::FSlotArguments::FSlotArguments;
#define SLATE_SLOT_BEGIN_ARGS_OneMixin(SlotType, SlotParentType, Mixin1) public: struct FSlotArguments : public SlotParentType::FSlotArguments, public Mixin1::FSlotArgumentsMixin { using WidgetArgsType = SlotType::FSlotArguments; using SlotParentType::FSlotArguments::FSlotArguments;
#define SLATE_SLOT_BEGIN_ARGS_TwoMixins(SlotType, SlotParentType, Mixin1, Mixin2) public: struct FSlotArguments : public SlotParentType::FSlotArguments, public Mixin1::FSlotArgumentsMixin, public Mixin2::FSlotArgumentsMixin { using WidgetArgsType = SlotType::FSlotArguments; using SlotParentType::FSlotArguments::FSlotArguments;
#define SLATE_SLOT_END_ARGS() };
struct TAlwaysValidWidget { TAlwaysValidWidget(); TSharedRef<SWidget> Widget; };
template<class DeclarationType> struct NamedSlotProperty { NamedSlotProperty(DeclarationType& InOwnerDeclaration, TAlwaysValidWidget& ContentToSet); DeclarationType& operator[](const TSharedRef<SWidget>& InChild); };
struct FSlateBaseNamedArgs
{
	FSlateBaseNamedArgs() = default; TAttribute<FText> _ToolTipText; TAttribute<TSharedPtr<IToolTip>> _ToolTip; TAttribute<TOptional<EMouseCursor::Type>> _Cursor; TAttribute<bool> _IsEnabled; TAttribute<EVisibility> _Visibility; float _RenderOpacity; TAttribute<TOptional<FSlateRenderTransform>> _RenderTransform; TAttribute<FVector2D> _RenderTransformPivot; FName _Tag; bool _ForceVolatile; bool _EnabledAttributesUpdate; EWidgetClipping _Clipping; EWidgetPixelSnapping _PixelSnappingMethod; EFlowDirectionPreference _FlowDirectionPreference; TOptional<FAccessibleWidgetData> _AccessibleParams; TAttribute<FText> _AccessibleText; TArray<TSharedRef<ISlateMetaData>> MetaData;
};
template<typename InWidgetType> struct TSlateBaseNamedArgs : public FSlateBaseNamedArgs
{
	typedef InWidgetType WidgetType; typedef typename WidgetType::FArguments WidgetArgsType;
	WidgetArgsType& Me() { return *static_cast<WidgetArgsType*>(this); }
	SLATE_PRIVATE_ATTRIBUTE_FUNCTION(FText, ToolTipText)
	SLATE_PRIVATE_ATTRIBUTE_FUNCTION(TSharedPtr<IToolTip>, ToolTip)
	SLATE_PRIVATE_ATTRIBUTE_FUNCTION(TOptional<EMouseCursor::Type>, Cursor)
	SLATE_PRIVATE_ATTRIBUTE_FUNCTION(bool, IsEnabled)
	SLATE_PRIVATE_ATTRIBUTE_FUNCTION(EVisibility, Visibility)
	SLATE_PRIVATE_ATTRIBUTE_FUNCTION(TOptional<FSlateRenderTransform>, RenderTransform)
	SLATE_PRIVATE_ATTRIBUTE_FUNCTION(FVector2D, RenderTransformPivot)
	SLATE_PRIVATE_ATTRIBUTE_FUNCTION(FText, AccessibleText)
	SLATE_PRIVATE_ARGUMENT_FUNCTION(EWidgetClipping, Clipping)
	SLATE_PRIVATE_ARGUMENT_FUNCTION(EWidgetPixelSnapping, PixelSnappingMethod)
	SLATE_PRIVATE_ARGUMENT_FUNCTION(EFlowDirectionPreference, FlowDirectionPreference)
	SLATE_PRIVATE_ARGUMENT_FUNCTION(float, RenderOpacity)
	SLATE_PRIVATE_ARGUMENT_FUNCTION(bool, ForceVolatile)
	SLATE_PRIVATE_ARGUMENT_FUNCTION(bool, EnabledAttributesUpdate)
	SLATE_PRIVATE_ARGUMENT_FUNCTION(FName, Tag)
	SLATE_PRIVATE_ARGUMENT_FUNCTION(TOptional<FAccessibleWidgetData>, AccessibleParams)
	WidgetArgsType& AddMetaData(TSharedRef<ISlateMetaData> InMetaData); template<typename MetaDataType> WidgetArgsType& AddMetaData(); template<typename MetaDataType, typename Arg0Type> WidgetArgsType& AddMetaData(Arg0Type InArg0); template<typename MetaDataType, typename Arg0Type, typename Arg1Type> WidgetArgsType& AddMetaData(Arg0Type InArg0, Arg1Type InArg1);
};
namespace RequiredArgs
{
	template<typename... ArgTypes> struct TRequiredArgs_Stub { template<class WidgetType> void CallConstruct(WidgetType* OnWidget, const typename WidgetType::FArguments& WithNamedArgs) const { OnWidget->Construct(WithNamedArgs, DeclVal_Stub<ArgTypes>()...); } template<typename T> static T&& DeclVal_Stub(); };
	template<typename... ArgTypes> TRequiredArgs_Stub<ArgTypes...> MakeRequiredArgs(ArgTypes&&... InArgs);
}
template<class WidgetType, bool bIsUserWidget> struct TWidgetAllocator { static TSharedRef<WidgetType> PrivateAllocateWidget() { return TSharedRef<WidgetType>(new WidgetType()); } };
template<class WidgetType, typename RequiredArgsPayloadType> struct TSlateDecl
{
	TSlateDecl(const ANSICHAR* InType, const ANSICHAR* InFile, int32 OnLine, RequiredArgsPayloadType&& InRequiredArgs);
	template<class ExposeAsWidgetType> TSlateDecl&& Expose(TSharedPtr<ExposeAsWidgetType>& OutVarToInit) && { OutVarToInit = _Widget; return (TSlateDecl&&)*this; }
	template<class ExposeAsWidgetType> TSlateDecl&& Expose(TSharedRef<ExposeAsWidgetType>& OutVarToInit) && { OutVarToInit = _Widget.ToSharedRef(); return (TSlateDecl&&)*this; }
	template<class ExposeAsWidgetType> TSlateDecl&& Expose(TWeakPtr<ExposeAsWidgetType>& OutVarToInit) && { OutVarToInit = _Widget; return (TSlateDecl&&)*this; }
	TSharedRef<WidgetType> operator<<=(const typename WidgetType::FArguments& InArgs) && { _Widget = TWidgetAllocator<WidgetType, false>::PrivateAllocateWidget(); _Widget->SWidgetConstruct(InArgs); _RequiredArgs.CallConstruct(_Widget.Get(), InArgs); return _Widget.ToSharedRef(); }
	TSharedPtr<WidgetType> _Widget; RequiredArgsPayloadType& _RequiredArgs;
};
template<typename WidgetType, typename RequiredArgsPayloadType> TSlateDecl<WidgetType, RequiredArgsPayloadType> MakeTDecl(const ANSICHAR* InType, const ANSICHAR* InFile, int32 OnLine, RequiredArgsPayloadType&& InRequiredArgs);
