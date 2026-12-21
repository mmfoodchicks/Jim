#pragma once
#include "CoreMinimal.h"
#define UPROPERTY(...)
#define UFUNCTION(...)
#define USTRUCT(...)
#define UMETA(...)
#define UPARAM(...)
#define UENUM(...)
#define UDELEGATE(...)
#define UCLASS(...)
#define UINTERFACE(...)
#define RIGVM_METHOD(...)
#define BODY_MACRO_COMBINE_INNER(A, B, C, D) A##B##C##D
#define BODY_MACRO_COMBINE(A, B, C, D) BODY_MACRO_COMBINE_INNER(A, B, C, D)
#define GENERATED_BODY_LEGACY(...) BODY_MACRO_COMBINE(CURRENT_FILE_ID, _, __LINE__, _GENERATED_BODY)
#define GENERATED_BODY(...) BODY_MACRO_COMBINE(CURRENT_FILE_ID, _, __LINE__, _GENERATED_BODY)
#define GENERATED_USTRUCT_BODY(...) GENERATED_BODY()
#define GENERATED_UCLASS_BODY(...) GENERATED_BODY_LEGACY()
#define GENERATED_UINTERFACE_BODY(...) GENERATED_BODY_LEGACY()
#define GENERATED_IINTERFACE_BODY(...) GENERATED_BODY_LEGACY()

// Used by the engine classes in these stubs. uht.py reads them too, so mark
// reflected members with UPROPERTY() / UFUNCTION().
#define UE_STUB_CLASS(TClass, TSuper) public: typedef TSuper Super; typedef TClass ThisClass; static UClass* StaticClass(); TClass(const TClass&) = delete; TClass& operator=(const TClass&) = delete;
#define UE_STUB_STRUCT(TStruct) static UScriptStruct* StaticStruct();
#define UE_STUB_INTERFACE(TInterface) public: typedef U##TInterface UClassType; virtual ~I##TInterface() {}

#define DECLARE_FUNCTION(func) static void func(UObject* Context, struct FFrame& Stack, void* const Z_Param__Result)

enum EObjectFlags { RF_NoFlags = 0x00000000, RF_Public = 0x00000001, RF_Standalone = 0x00000002, RF_MarkAsNative = 0x00000004, RF_Transactional = 0x00000008, RF_ClassDefaultObject = 0x00000010, RF_ArchetypeObject = 0x00000020, RF_Transient = 0x00000040, RF_MarkAsRootSet = 0x00000080, RF_NeedInitialization = 0x00000200, RF_NeedLoad = 0x00000400, RF_NeedPostLoad = 0x00001000, RF_BeginDestroyed = 0x00008000, RF_FinishDestroyed = 0x00010000, RF_DefaultSubObject = 0x00040000, RF_WasLoaded = 0x00080000, RF_TextExportTransient = 0x00100000, RF_LoadCompleted = 0x00200000, RF_DuplicateTransient = 0x00400000, RF_StrongRefOnFrame = 0x00800000, RF_NonPIEDuplicateTransient = 0x01000000, RF_AllFlags = 0x7fffffff };
inline constexpr EObjectFlags operator|(EObjectFlags A, EObjectFlags B) { return (EObjectFlags)((uint32)A | (uint32)B); }
enum ELoadFlags { LOAD_None = 0x00000000, LOAD_Async = 0x00000001, LOAD_NoWarn = 0x00000002, LOAD_EditorOnly = 0x00000004, LOAD_Quiet = 0x00002000 };
enum EClassFlags { CLASS_None = 0, CLASS_Abstract = 0x00000001, CLASS_DefaultConfig = 0x00000002, CLASS_Config = 0x00000004, CLASS_Transient = 0x00000008, CLASS_Native = 0x00000080, CLASS_NotPlaceable = 0x00000200, CLASS_Interface = 0x00004000, CLASS_Const = 0x00010000, CLASS_Deprecated = 0x02000000, CLASS_HideDropDown = 0x04000000, CLASS_NewerVersionExists = 0x80000000 };
enum EPropertyFlags : uint64 { CPF_None = 0, CPF_Edit = 0x1, CPF_ConstParm = 0x2, CPF_BlueprintVisible = 0x4, CPF_BlueprintReadOnly = 0x10, CPF_Net = 0x20, CPF_Parm = 0x80, CPF_OutParm = 0x100, CPF_ReturnParm = 0x400, CPF_Transient = 0x2000, CPF_Config = 0x4000, CPF_SaveGame = 0x1000000 };
namespace ECastCheckedType { enum Type { NullAllowed, NullChecked }; }
namespace EIncludeSuperFlag { enum Type { ExcludeSuper, IncludeSuper }; }
using EFieldIteratorFlags_Stub = EIncludeSuperFlag::Type;
namespace EFieldIteratorFlags { enum SuperClassFlags { ExcludeSuper = 0, IncludeSuper }; enum DeprecatedPropertyFlags { ExcludeDeprecated = 0, IncludeDeprecated = 2 }; enum InterfaceClassFlags { ExcludeInterfaces = 0, IncludeInterfaces = 4 }; }
enum ERenameFlags { REN_None = 0x0000, REN_ForceNoResetLoaders = 0x0001, REN_Test = 0x0002, REN_DoNotDirty = 0x0004, REN_DontCreateRedirectors = 0x0010, REN_NonTransactional = 0x0020 };
typedef uint32 ERenameFlags_Stub;
