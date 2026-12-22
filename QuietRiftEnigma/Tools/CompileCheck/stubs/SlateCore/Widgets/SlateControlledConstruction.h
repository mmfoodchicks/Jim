#pragma once
#include "CoreMinimal.h"
class FSlateAttributeInitializer; class FSlateWidgetClassData;
template<class WidgetType, bool bIsUserWidget> struct TWidgetAllocator;
class FSlateControlledConstruction
{
public:
	FSlateControlledConstruction(); virtual ~FSlateControlledConstruction(); virtual const FSlateWidgetClassData& GetWidgetClass() const = 0;
private:
	FSlateControlledConstruction(const FSlateControlledConstruction& Other) = delete; void operator=(const FSlateControlledConstruction& Other) = delete; void* operator new(const size_t InSize); void* operator new(const size_t InSize, void* Addr); template<class WidgetType, bool bIsUserWidget> friend struct TWidgetAllocator;
public:
	void operator delete(void* mem);
};
#define SLATE_DECLARE_WIDGET(WidgetType, ParentType) SLATE_DECLARE_WIDGET_API(WidgetType, ParentType, NO_API)
#define SLATE_DECLARE_WIDGET_API(WidgetType, ParentType, ModuleApiDefine) private: using Super = ParentType; using ThisClass = WidgetType; using PrivateThisType = WidgetType; using PrivateParentType = ParentType; template<class WidgetType_Stub, bool bIsUserWidget> friend struct TWidgetAllocator; static const FSlateWidgetClassData& GetPrivateWidgetClass(); static void PrivateRegisterAttributes(FSlateAttributeInitializer&); public: static const FSlateWidgetClassData& StaticWidgetClass(); virtual const FSlateWidgetClassData& GetWidgetClass() const override; private:
