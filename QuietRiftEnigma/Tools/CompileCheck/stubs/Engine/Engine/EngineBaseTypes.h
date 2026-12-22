#pragma once
#include "CoreMinimal.h"
#include "Async/TaskGraphInterfaces.h"
#include "CoreGlobals.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
class AActor; class UActorComponent; class ULevel; class UWorld; class UPrimitiveComponent;
class FBaseGraphEvent; typedef TRefCountPtr<FBaseGraphEvent> FGraphEventRef;   // the engine has this in Async/TaskGraphInterfaces.h

enum ETickingGroup : int { TG_PrePhysics, TG_StartPhysics, TG_DuringPhysics, TG_EndPhysics, TG_PostPhysics, TG_PostUpdateWork, TG_LastDemotable, TG_NewlySpawned, TG_MAX };
enum EInputEvent : int { IE_Pressed = 0, IE_Released = 1, IE_Repeat = 2, IE_DoubleClick = 3, IE_Axis = 4, IE_MAX = 5 };
enum class EMouseCaptureMode : uint8 { NoCapture, CapturePermanently, CapturePermanently_IncludingInitialMouseDown, CaptureDuringMouseDown, CaptureDuringRightMouseDown };
enum class EMouseLockMode : uint8 { DoNotLock, LockOnCapture, LockAlways, LockInFullscreen };
enum ELevelTick : int { LEVELTICK_TimeOnly = 0, LEVELTICK_ViewportsOnly = 1, LEVELTICK_All = 2, LEVELTICK_PauseTick = 3 };
enum ETravelType : int { TRAVEL_Absolute, TRAVEL_Partial, TRAVEL_Relative, TRAVEL_MAX };
enum ENetMode { NM_Standalone, NM_DedicatedServer, NM_ListenServer, NM_Client, NM_MAX };
namespace ETravelFailure { enum Type : int { NoLevel, LoadMapFailure, InvalidURL, PackageMissing, PackageVersion, NoDownload, TravelFailure, CheatCommands, PendingNetGameCreateFailure, CloudSaveFailure, ServerTravelFailure, ClientTravelFailure }; const TCHAR* ToString(ETravelFailure::Type FailureType); }
namespace ENetworkFailure { enum Type : int { NetDriverAlreadyExists, NetDriverCreateFailure, NetDriverListenFailure, ConnectionLost, ConnectionTimeout, FailureReceived, OutdatedClient, OutdatedServer, PendingConnectionFailure, NetGuidMismatch, NetChecksumMismatch }; const TCHAR* ToString(ENetworkFailure::Type FailureType); }
namespace ENetworkLagState { enum Type : int { NotLagging, Lagging }; const TCHAR* ToString(ENetworkLagState::Type LagType); }
enum EViewModeIndex : int { VMI_BrushWireframe = 0, VMI_Wireframe = 1, VMI_Unlit = 2, VMI_Lit = 3, VMI_Lit_DetailLighting = 4, VMI_LightingOnly = 5, VMI_LightComplexity = 6, VMI_ShaderComplexity = 8, VMI_LightmapDensity = 9, VMI_LitLightmapDensity = 10, VMI_ReflectionOverride = 11, VMI_VisualizeBuffer = 12, VMI_StationaryLightOverlap = 14, VMI_CollisionPawn = 15, VMI_CollisionVisibility = 16, VMI_LODColoration = 18, VMI_QuadOverdraw = 19, VMI_PrimitiveDistanceAccuracy = 20, VMI_MeshUVDensityAccuracy = 21, VMI_ShaderComplexityWithQuadOverdraw = 22, VMI_HLODColoration = 23, VMI_GroupLODColoration = 24, VMI_MaterialTextureScaleAccuracy = 25, VMI_RequiredTextureResolution = 26, VMI_PathTracing = 27, VMI_RayTracingDebug = 28, VMI_VisualizeNanite = 29, VMI_VisualizeVirtualTexture = 30, VMI_VisualizeLumen = 31, VMI_VisualizeVirtualShadowMap = 32, VMI_VisualizeGPUSkinCache = 33, VMI_VisualizeSubstrate = 34, VMI_VisualizeGroom = 35, VMI_Max, VMI_Unknown = 255 };

struct FTickPrerequisite
{
	UE_STUB_STRUCT(FTickPrerequisite)
	TWeakObjectPtr<class UObject> PrerequisiteObject; struct FTickFunction* PrerequisiteTickFunction;
	FTickPrerequisite(); FTickPrerequisite(UObject* TargetObject, struct FTickFunction& TargetTickFunction); bool operator==(const FTickPrerequisite& Other) const; struct FTickFunction* Get(); const struct FTickFunction* Get() const;
};
struct FTickFunction
{
	UE_STUB_STRUCT(FTickFunction)
	UPROPERTY() TEnumAsByte<enum ETickingGroup> TickGroup; UPROPERTY() TEnumAsByte<enum ETickingGroup> EndTickGroup; UPROPERTY() uint8 bTickEvenWhenPaused:1; UPROPERTY() uint8 bCanEverTick:1; UPROPERTY() uint8 bStartWithTickEnabled:1; UPROPERTY() uint8 bAllowTickOnDedicatedServer:1; uint8 bAllowTickBatching:1; uint8 bHighPriority:1; uint8 bRunOnAnyThread:1; uint8 bRunTransactionally:1; uint8 bDispatchManually:1; UPROPERTY() float TickInterval;
private:
	uint8 bWasDispatchedManually:1; enum class ETickState : uint8 { Disabled, Enabled, CoolingDown }; ETickState TickState; TArray<struct FTickPrerequisite> Prerequisites; struct FInternalData; TUniquePtr<FInternalData> InternalData;
public:
	FTickFunction(); virtual ~FTickFunction(); FTickFunction(const FTickFunction&) = delete; FTickFunction& operator=(const FTickFunction&) = delete;
	void RegisterTickFunction(class ULevel* Level); void UnRegisterTickFunction(); bool IsTickFunctionRegistered() const; void SetTickFunctionEnable(bool bInEnabled); bool IsTickFunctionEnabled() const; bool IsCompletionHandleValid() const; FGraphEventRef GetCompletionHandle() const; void UpdateTickIntervalAndCoolDown(float NewTickInterval); TEnumAsByte<enum ETickingGroup> GetActualTickGroup() const; TEnumAsByte<enum ETickingGroup> GetActualEndTickGroup() const; void AddPrerequisite(UObject* TargetObject, struct FTickFunction& TargetTickFunction); void RemovePrerequisite(UObject* TargetObject, struct FTickFunction& TargetTickFunction); void SetPriorityIncludingPrerequisites(bool bInHighPriority); TArray<struct FTickPrerequisite>& GetPrerequisites(); const TArray<struct FTickPrerequisite>& GetPrerequisites() const; float GetLastTickGameTime() const; float CalculateDeltaTime(float DeltaTime, const UWorld* TickingWorld);
	virtual void ExecuteTick(float DeltaTime, ELevelTick TickType, ENamedThreads::Type CurrentThread, const FGraphEventRef& MyCompletionGraphEvent); virtual FString DiagnosticMessage(); virtual FName DiagnosticContext(bool bDetailed); virtual bool CanDispatchManually() const; virtual bool DispatchManually(); virtual void ForEachNestedTick(TFunctionRef<void(FTickFunction&)> InFunc) const;
};
struct FActorTickFunction : public FTickFunction { UE_STUB_STRUCT(FActorTickFunction) class AActor* Target; virtual void ExecuteTick(float DeltaTime, ELevelTick TickType, ENamedThreads::Type CurrentThread, const FGraphEventRef& MyCompletionGraphEvent) override; virtual FString DiagnosticMessage() override; virtual FName DiagnosticContext(bool bDetailed) override; };
struct FActorComponentTickFunction : public FTickFunction { UE_STUB_STRUCT(FActorComponentTickFunction) class UActorComponent* Target; virtual void ExecuteTick(float DeltaTime, ELevelTick TickType, ENamedThreads::Type CurrentThread, const FGraphEventRef& MyCompletionGraphEvent) override; virtual FString DiagnosticMessage() override; virtual FName DiagnosticContext(bool bDetailed) override; };

struct FURL
{
	UE_STUB_STRUCT(FURL)
	FString Protocol; FString Host; int32 Port; int32 Valid; FString Map; FString RedirectURL; TArray<FString> Op; FString Portal; static bool bDefaultsInitialized;
	explicit FURL(const TCHAR* Filename = nullptr); FURL(FURL* Base, const TCHAR* TextURL, ETravelType Type); FURL(ENoInit); bool IsInternal() const; bool IsLocalInternal() const; bool HasOption(const TCHAR* Test) const; const TCHAR* GetOption(const TCHAR* Match, const TCHAR* Default) const; void LoadURLConfig(const TCHAR* Section, const FString& Filename = GGameIni); void SaveURLConfig(const TCHAR* Section, const TCHAR* Item, const FString& Filename = GGameIni) const; void AddOption(const TCHAR* Str); void RemoveOption(const TCHAR* Key, const TCHAR* Section = nullptr, const FString& Filename = GGameIni); FString ToString(bool FullyQualified = 0) const; FString GetHostPortString() const; static void StaticInit(); static void StaticExit(); static void FilterURLString(FString& Str); bool operator==(const FURL& Other) const;
};
class UEngineBaseTypes : public UObject { UE_STUB_CLASS(UEngineBaseTypes, UObject) UEngineBaseTypes(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); };
