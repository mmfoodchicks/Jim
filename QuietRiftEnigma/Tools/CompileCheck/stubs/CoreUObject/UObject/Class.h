#pragma once
#include "UObject/Object.h"
class FProperty; class FField; class UFunction; class FArchive;
class UField : public UObject { UE_STUB_CLASS(UField, UObject) UField(); TObjectPtr<UField> Next; UClass* GetOwnerClass() const; UStruct* GetOwnerStruct() const; FText GetDisplayNameText() const; FText GetToolTipText(bool bShortTooltip = false) const; bool HasMetaData(const TCHAR* Key) const; bool HasMetaData(const FName& Key) const; const FString& GetMetaData(const TCHAR* Key) const; const FString& GetMetaData(const FName& Key) const; };
class UStruct : public UField
{
	UE_STUB_CLASS(UStruct, UField) UStruct(); TObjectPtr<UField> Children; FField* ChildProperties; int32 PropertiesSize; int32 MinAlignment;
	FProperty* FindPropertyByName(FName Name) const; UStruct* GetSuperStruct() const; bool IsChildOf(const UStruct* SomeBase) const; template<class T> bool IsChildOf() const { return IsChildOf(T::StaticClass()); } int32 GetPropertiesSize() const; int32 GetStructureSize() const; int32 GetMinAlignment() const; void InitializeStruct(void* Dest, int32 ArrayDim = 1) const; void DestroyStruct(void* Dest, int32 ArrayDim = 1) const; const TCHAR* GetPrefixCPP() const; FString GetAuthoredNameForField(const FField* Field) const;
};
class UScriptStruct : public UStruct { UE_STUB_CLASS(UScriptStruct, UStruct) UScriptStruct(); void CopyScriptStruct(void* Dest, void const* Src, int32 ArrayDim = 1) const; bool CompareScriptStruct(const void* A, const void* B, uint32 PortFlags) const; void ClearScriptStruct(void* Dest, int32 ArrayDim = 1) const; FString GetStructCPPName(uint32 = 0) const; void ExportText(FString& ValueStr, const void* Value, const void* Defaults, UObject* OwnerObject, int32 PortFlags, UObject* ExportRootScope, bool bAllowNativeOverride = true) const; const TCHAR* ImportText(const TCHAR* Buffer, void* Value, UObject* OwnerObject, int32 PortFlags, FOutputDevice* ErrorText, const FString& StructName, bool bAllowNativeOverride = true) const; };
class UFunction : public UStruct { UE_STUB_CLASS(UFunction, UStruct) UFunction(); uint8 NumParms; uint16 ParmsSize; bool HasAnyFunctionFlags(uint32) const; FProperty* GetReturnProperty() const; };
class UEnum : public UField
{
	UE_STUB_CLASS(UEnum, UField) UEnum(); enum class ECppForm { Regular, Namespaced, EnumClass };
	int32 GetIndexByValue(int64 InValue) const; int64 GetValueByIndex(int32 Index) const; FName GetNameByIndex(int32 Index) const; int32 GetIndexByName(FName InName, int32 Flags = 0) const; FName GetNameByValue(int64 InValue) const; int64 GetValueByName(FName InName, int32 Flags = 0) const; int64 GetMaxEnumValue() const; bool IsValidEnumValue(int64 InValue) const; bool IsValidEnumName(FName InName) const; FString GetNameStringByIndex(int32 InIndex) const; int32 GetIndexByNameString(const FString& SearchString, int32 Flags = 0) const; FString GetNameStringByValue(int64 InValue) const; bool FindNameStringByValue(FString& Out, int64 InValue) const; int64 GetValueByNameString(const FString& SearchString, int32 Flags = 0) const; FText GetDisplayNameTextByIndex(int32 InIndex) const; FText GetDisplayNameTextByValue(int64 InValue) const; FString GetAuthoredNameStringByIndex(int32 InIndex) const; FString GetAuthoredNameStringByValue(int64 InValue) const; int32 NumEnums() const; bool ContainsExistingMax() const;
	template<typename EnumType> static FString GetValueAsString(EnumType EnumeratorValue) { static_assert(TIsUEnumClass<EnumType>::Value, "GetValueAsString needs a UENUM"); return FString(); } template<typename EnumType> static FName GetValueAsName(EnumType EnumeratorValue); static FText GetDisplayValueAsText_Stub(int64);
};
class UClass : public UStruct
{
	UE_STUB_CLASS(UClass, UStruct) UClass(); EClassFlags ClassFlags; TObjectPtr<UObject> ClassWithin; TObjectPtr<UObject> ClassGeneratedBy; FName ClassConfigName;
	UClass* GetSuperClass() const; UObject* GetDefaultObject(bool bCreateIfNeeded = true) const; template<class T> T* GetDefaultObject() const; bool HasAnyClassFlags(uint32 FlagsToCheck) const; bool HasAllClassFlags(uint32 FlagsToCheck) const; bool ImplementsInterface(const UClass* SomeInterface) const; UFunction* FindFunctionByName(FName InName, EIncludeSuperFlag::Type IncludeSuper = EIncludeSuperFlag::IncludeSuper) const; UObject* GetDefaultSubobjectByName(FName ToFind); bool IsFunctionImplementedInScript(FName InFunctionName) const; FTopLevelAssetPath GetClassPathName() const; FString GetConfigName() const; bool IsNative() const;
};
class UBlueprintGeneratedClass; class UInterface : public UObject { UE_STUB_CLASS(UInterface, UObject) UInterface(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); }; class IInterface { protected: virtual ~IInterface() {} };
template<typename EnumType> UEnum* StaticEnum();
template<class T> const T* GetDefault(); template<class T> const T* GetDefault(const UClass* Class); template<class T> T* GetMutableDefault(); template<class T> T* GetMutableDefault(const UClass* Class);
template<class T> UClass* StaticClass(); template<class T> UScriptStruct* StaticStruct_Stub(); template<typename T> struct TBaseStructure { static UScriptStruct* Get(); };
