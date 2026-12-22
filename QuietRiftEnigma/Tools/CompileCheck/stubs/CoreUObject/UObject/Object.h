#pragma once
#include "UObject/ObjectMacros.h"
#include "UObject/ObjectPtr.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "UObject/TopLevelAssetPath.h"
#include "UObject/PrimaryAssetId.h"
class UWorld; class FProperty; class FObjectInitializer; class FLifetimeProperty; struct FFrame; class FObjectPreSaveContext; struct FPropertyChangedEvent; class FReferenceCollector; struct FOutParmRec; class FDataValidationContext;
enum class EDataValidationResult : uint8 { Invalid, Valid, NotValidated };
enum class EFindObjectFlags { None = 0, ExactClass = 1 }; ENUM_CLASS_FLAGS(EFindObjectFlags)
namespace EInternal { enum Type { EC_InternalUseOnlyConstructor }; }
class FObjectInitializer
{
public:
	static FObjectInitializer& Get(); UObject* GetArchetype() const; UObject* GetObj() const; UClass* GetClass() const;
	template<class TReturnType> TReturnType* CreateDefaultSubobject(UObject* Outer, FName SubobjectName, bool bTransient = false) const; template<class TReturnType, class TClassToConstructByDefault> TReturnType* CreateDefaultSubobject(UObject* Outer, FName SubobjectName, bool bTransient = false) const; template<class TReturnType> TReturnType* CreateOptionalDefaultSubobject(UObject* Outer, FName SubobjectName, bool bTransient = false) const;
	template<class T> const FObjectInitializer& SetDefaultSubobjectClass(FName SubobjectName) const; const FObjectInitializer& SetDefaultSubobjectClass(FName SubobjectName, UClass* Class) const; const FObjectInitializer& DoNotCreateDefaultSubobject(FName SubobjectName) const;
};
class UObjectBase { public: UObjectBase(); virtual ~UObjectBase(); uint32 GetUniqueID() const; UClass* GetClass() const; UObject* GetOuter() const; FName GetFName() const; EObjectFlags GetFlags() const; private: EObjectFlags ObjectFlags; int32 InternalIndex; UClass* ClassPrivate; FName NamePrivate; UObject* OuterPrivate; };
class UObjectBaseUtility : public UObjectBase
{
public:
	void SetFlags(EObjectFlags NewFlags); void ClearFlags(EObjectFlags NewFlags); bool HasAnyFlags(EObjectFlags FlagsToCheck) const; bool HasAllFlags(EObjectFlags FlagsToCheck) const; bool IsUnreachable() const; void MarkAsGarbage(); void AddToRoot(); void RemoveFromRoot(); bool IsRooted() const; FString GetFullName(const UObject* StopOuter = nullptr) const; FString GetPathName(const UObject* StopOuter = nullptr) const; void GetPathName(const UObject* StopOuter, FString& ResultString) const; UPackage* GetPackage() const; UPackage* GetOutermost() const; UObject* GetOutermostObject() const; bool MarkPackageDirty() const; bool IsTemplate(EObjectFlags TemplateTypes = RF_ArchetypeObject | RF_ClassDefaultObject) const; UObject* GetTypedOuter(UClass* Target) const; template<typename T> T* GetTypedOuter() const; bool IsIn(const UObject* SomeOuter) const; bool IsInOuter(const UObject* SomeOuter) const; FString GetName() const; void GetName(FString& ResultString) const;
	template<typename OtherClassType> bool IsA(OtherClassType SomeBase) const; template<class T> bool IsA() const; template<class T> bool Implements() const; bool IsDefaultSubobject() const; bool IsInPackage(const UPackage* SomePackage) const; void* GetInterfaceAddress(UClass* InterfaceClass); bool IsNative() const;
};
class UObject : public UObjectBaseUtility
{
public:
	typedef UObject ThisClass; typedef UObjectBaseUtility Super; typedef UObject WithinClass; static UClass* StaticClass();
	UObject(); UObject(const FObjectInitializer& ObjectInitializer); UObject(EObjectFlags InFlags_Stub, int32); UObject(const UObject&) = delete; UObject& operator=(const UObject&) = delete;
	UObject* CreateDefaultSubobject(FName SubobjectFName, UClass* ReturnType, UClass* ClassToCreateByDefault, bool bIsRequired, bool bIsTransient); template<class TReturnType> TReturnType* CreateDefaultSubobject(FName SubobjectName, bool bTransient = false); template<class TReturnType, class TClassToConstructByDefault> TReturnType* CreateDefaultSubobject(FName SubobjectName, bool bTransient = false); template<class TReturnType> TReturnType* CreateOptionalDefaultSubobject(FName SubobjectName, bool bTransient = false); template<class TReturnType> TReturnType* CreateEditorOnlyDefaultSubobject(FName SubobjectName, bool bTransient = false);
	virtual void PostInitProperties(); virtual void PostReinitProperties(); virtual void PostCDOContruct(); virtual bool Modify(bool bAlwaysMarkDirty = true); virtual void PreSave(FObjectPreSaveContext SaveContext); virtual void PostLoad(); virtual void PostLoadSubobjects(struct FObjectInstancingGraph* OuterInstanceGraph); virtual void BeginDestroy(); virtual bool IsReadyForFinishDestroy(); virtual void FinishDestroy(); virtual void Serialize(FArchive& Ar); virtual void ShutdownAfterError(); virtual void PostInterpChange(FProperty* PropertyThatChanged); virtual void PostRename(UObject* OldOuter, const FName OldName); virtual void PostDuplicate(bool bDuplicateForPIE); virtual bool IsEditorOnly() const; virtual bool NeedsLoadForClient() const; virtual bool NeedsLoadForServer() const; virtual void PostNetReceive(); virtual void PostRepNotifies(); virtual FString GetDesc(); virtual UWorld* GetWorld() const; UWorld* GetWorldChecked(bool& bSupported) const; virtual FPrimaryAssetId GetPrimaryAssetId() const;
#if WITH_EDITOR
	virtual void PreEditChange(FProperty* PropertyAboutToChange); virtual bool CanEditChange(const FProperty* InProperty) const; void PostEditChange(); virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent); virtual void PostEditChangeChainProperty(struct FPropertyChangedChainEvent& PropertyChangedEvent); virtual void PostEditUndo(); virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const;
#endif
	void SaveConfig(uint64 Flags = CPF_Config, const TCHAR* Filename = nullptr, class FConfigCacheIni* Config = nullptr, bool bAllowCopyToDefaultObject = true); void LoadConfig(UClass* ConfigClass = nullptr, const TCHAR* Filename = nullptr, uint32 PropagationFlags = 0, FProperty* PropertyToLoad = nullptr); void ReloadConfig(UClass* ConfigClass = nullptr, const TCHAR* Filename = nullptr, uint32 PropagationFlags = 0, FProperty* PropertyToLoad = nullptr); bool TryUpdateDefaultConfigFile(const FString& SpecificFileLocation = TEXT(""), bool bWarnIfFail = true); FString GetDefaultConfigFilename() const;
	UFunction* FindFunction(FName InName) const; UFunction* FindFunctionChecked(FName InName) const; virtual void ProcessEvent(UFunction* Function, void* Parms); virtual int32 GetFunctionCallspace(UFunction* Function, FFrame* Stack); virtual bool CallRemoteFunction(UFunction* Function, void* Parms, FOutParmRec* OutParms, FFrame* Stack); virtual bool ProcessConsoleExec(const TCHAR* Cmd, FOutputDevice& Ar, UObject* Executor); static void CallFunctionByNameWithArguments_Stub(); bool CallFunctionByNameWithArguments(const TCHAR* Cmd, FOutputDevice& Ar, UObject* Executor, bool bForceCallWithNonExec = false);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const; virtual bool IsNameStableForNetworking() const; virtual bool IsFullNameStableForNetworking() const; virtual bool IsSupportedForNetworking() const; virtual void GetSubobjectsWithStableNamesForNetworking(TArray<UObject*>& ObjList); virtual void PreNetReceive(); virtual bool IsDestructionThreadSafe() const;
	bool ConditionalBeginDestroy(); bool ConditionalFinishDestroy(); void ConditionalPostLoad(); bool Rename(const TCHAR* NewName = nullptr, UObject* NewOuter = nullptr, ERenameFlags_Stub Flags = REN_None); bool IsPostLoadThreadSafe_Stub() const; bool IsAsset_Stub() const; virtual bool IsAsset() const; UObject* GetArchetype() const; bool IsBasedOnArchetype(const UObject* const SomeObject) const; void GetArchetypeInstances(TArray<UObject*>& Instances); UObject* GetDefaultSubobjectByName(FName ToFind); void GetDefaultSubobjects(TArray<UObject*>& OutDefaultSubobjects); bool IsInBlueprint() const; bool IsValidLowLevel() const; bool IsValidLowLevelFast(bool bRecursive = true) const; static void AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector);
protected:
	void ExecuteUbergraph(int32 EntryPoint);
};
bool IsValid(const UObject* Test); bool IsValidChecked(const UObject* Test); template<typename T> bool IsValid(const TObjectPtr<T>& Test) { return IsValid((const UObject*)Test.Get()); }
FString GetNameSafe(const UObject* Object); FString GetPathNameSafe(const UObject* Object); FString GetFullNameSafe(const UObject* Object); FString GetClassNameSafe_Stub(const UObject*);
