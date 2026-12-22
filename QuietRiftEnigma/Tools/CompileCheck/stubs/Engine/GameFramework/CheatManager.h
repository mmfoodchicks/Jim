#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "UObject/ScriptMacros.h"
#include "Templates/SubclassOf.h"
#include "Engine/EngineTypes.h"
class ADebugCameraController; class APawn; class APlayerController; class UCheatManagerExtension; struct FHitResult;
#define UE_WITH_CHEAT_MANAGER (1 && !(UE_BUILD_SHIPPING && !WITH_EDITOR))
struct FDebugTraceInfo { FVector LineTraceStart; FVector LineTraceEnd; FVector HitNormalStart; FVector HitNormalEnd; FVector HitImpactNormalEnd; FVector HitLocation; float CapsuleHalfHeight; float CapsuleRadius; uint32 bInsideOfObject:1; FDebugTraceInfo(); };
class UCheatManagerExtension : public UObject
{
	UE_STUB_CLASS(UCheatManagerExtension, UObject) UCheatManagerExtension(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
public:
	UFUNCTION(BlueprintNativeEvent) void AddedToCheatManager(); UFUNCTION(BlueprintNativeEvent) virtual void AddedToCheatManager_Implementation(); virtual void DoExtensionSpecificBugItLog(FOutputDevice& OutputFile); UFUNCTION() APlayerController* GetPlayerController() const; virtual UWorld* GetWorld() const; UFUNCTION(BlueprintNativeEvent) void RemovedFromCheatManager();
	UFUNCTION(BlueprintNativeEvent) virtual void RemovedFromCheatManager_Implementation();
};
DECLARE_MULTICAST_DELEGATE_OneParam(FOnCheatManagerCreated, class UCheatManager*)
class UCheatManager : public UObject
{
	UE_STUB_CLASS(UCheatManager, UObject) UCheatManager(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); APlayerController* GetOuterAPlayerController() const;
	uint32 bDebugCapsuleSweep:1; uint32 bDebugCapsuleTraceComplex:1; uint32 bToggleAILogging:1; int32 CurrentTraceIndex; int32 CurrentTracePawnIndex; UPROPERTY() TSubclassOf<ADebugCameraController> DebugCameraControllerClass; TObjectPtr<ADebugCameraController> DebugCameraControllerRef; float DebugCapsuleHalfHeight; float DebugCapsuleRadius; TEnumAsByte<ECollisionChannel> DebugTraceChannel; float DebugTraceDistance;
	float DebugTraceDrawNormalLength; TArray<FDebugTraceInfo> DebugTraceInfoList; TArray<FDebugTraceInfo> DebugTracePawnInfoList;
protected:
	UPROPERTY() TArray<TObjectPtr<UCheatManagerExtension>> CheatManagerExtensions;
public:
	static FDelegateHandle RegisterForOnCheatManagerCreated(FOnCheatManagerCreated::FDelegate&& Delegate); template<class T> T* FindCheatManagerExtension() const; template<class T> T* FindCheatManagerExtensionInterface() const;
	static bool IsDebugCapsuleSweepPawnEnabled(); static void UnregisterFromOnCheatManagerCreated(FDelegateHandle DelegateHandle);
	void AddCapsuleSweepDebugInfo(const FVector& LineTraceStart, const FVector& LineTraceEnd, const FVector& HitImpactLocation, const FVector& HitNormal, const FVector& HitImpactNormal, const FVector& HitLocation, float CapsuleHalfheight, float CapsuleRadius, bool bTracePawn, bool bInsideOfObject); void AddCheatManagerExtension(UCheatManagerExtension* CheatObject);
	UFUNCTION() virtual void BugIt(const FString& ScreenShotDescription = TEXT("")); UFUNCTION() virtual void BugItGo(float X, float Y, float Z, float Pitch, float Yaw, float Roll); virtual void BugItGoString(const FString& TheLocation, const FString& TheRotation); UFUNCTION() virtual void BugItStringCreator(FVector ViewLocation, FRotator ViewRotation, FString& GoString, FString& LocString);
	virtual void BugItWorker(FVector TheLocation, FRotator TheRotation); UFUNCTION() virtual void ChangeSize(float F); UFUNCTION() void CheatScript(FString ScriptName); UFUNCTION() virtual void DamageTarget(float DamageAmount); UFUNCTION() virtual void DebugCapsuleSweep(); UFUNCTION() virtual void DebugCapsuleSweepCapture(); UFUNCTION() virtual void DebugCapsuleSweepChannel(ECollisionChannel Channel);
	UFUNCTION() virtual void DebugCapsuleSweepClear(); UFUNCTION() virtual void DebugCapsuleSweepComplex(bool bTraceComplex); UFUNCTION() virtual void DebugCapsuleSweepPawn(); UFUNCTION() virtual void DebugCapsuleSweepSize(float HalfHeight, float Radius); UFUNCTION() virtual void DestroyAll(TSubclassOf<AActor> aClass); UFUNCTION() virtual void DestroyAllPawnsExceptTarget();
	UFUNCTION() virtual void DestroyPawns(TSubclassOf<APawn> aClass); UFUNCTION() void DestroyServerStatReplicator(); UFUNCTION() virtual void DestroyTarget(); virtual bool DoGameSpecificBugItLog(FOutputDevice& OutputFile); UFUNCTION() virtual void DumpChatState(); UFUNCTION() virtual void DumpOnlineSessionState(); UFUNCTION() virtual void DumpPartyState(); UFUNCTION() virtual void DumpVoiceMutingState();
	UCheatManagerExtension* FindCheatManagerExtension(const UClass* InClass) const; UCheatManagerExtension* FindCheatManagerExtensionInterface(const UClass* InClass) const; UFUNCTION() virtual void FlushLog(); UFUNCTION() virtual void Fly(); UFUNCTION() virtual void FreezeFrame(float Delay); UFUNCTION() APlayerController* GetPlayerController() const; virtual UWorld* GetWorld() const; UFUNCTION() virtual void Ghost();
	UFUNCTION() virtual void God(); virtual void InitCheatManager(); UFUNCTION() virtual void InvertMouse(); virtual bool IsDebugCameraActive() const; UFUNCTION() virtual void LogLoc(); virtual void LogOutBugItGoToLogFile(const FString& InScreenShotDesc, const FString& InScreenShotPath, const FString& InGoString, const FString& InLocString); UFUNCTION() virtual void OnlyLoadLevel(FName PackageName);
	void OnPlayerEndPlayed(AActor* Player, EEndPlayReason::Type EndPlayReason); UFUNCTION() virtual void PlayersOnly(); UFUNCTION(BlueprintImplementableEvent) void ReceiveEndPlay(); UFUNCTION(BlueprintImplementableEvent) void ReceiveInitCheatManager(); void RemoveCheatManagerExtension(UCheatManagerExtension* CheatObject); UFUNCTION() virtual void ServerToggleAILogging();
	virtual void SetLevelStreamingStatus(FName PackageName, bool bShouldBeLoaded, bool bShouldBeVisible); UFUNCTION() virtual void SetMouseSensitivityToDefault(); UFUNCTION() void SetWorldOrigin(); UFUNCTION() virtual void Slomo(float NewTimeDilation); UFUNCTION() void SpawnServerStatReplicator(); UFUNCTION() virtual void StreamLevelIn(FName PackageName); UFUNCTION() virtual void StreamLevelOut(FName PackageName);
	UFUNCTION() virtual void Summon(const FString& ClassName); UFUNCTION() virtual void Teleport(); UFUNCTION() virtual void TestCollisionDistance(); void TickCollisionDebug(); UFUNCTION() virtual void ToggleAILogging(); UFUNCTION() virtual void ToggleDebugCamera(); UFUNCTION() void ToggleServerStatReplicatorClientOverwrite(); UFUNCTION() void ToggleServerStatReplicatorUpdateStatNet(); UFUNCTION() void UpdateSafeArea();
	UFUNCTION() virtual void ViewActor(FName ActorName); UFUNCTION() virtual void ViewClass(TSubclassOf<AActor> DesiredClass); UFUNCTION() virtual void ViewPlayer(const FString& S); UFUNCTION() virtual void ViewSelf(); UFUNCTION() virtual void Walk(); virtual void BeginDestroy() override; virtual bool ProcessConsoleExec(const TCHAR* Cmd, FOutputDevice& Ar, UObject* Executor) override;
protected:
	UFUNCTION() virtual void DisableDebugCamera(); UFUNCTION() virtual void EnableDebugCamera(); virtual AActor* GetTarget(APlayerController* PlayerController, FHitResult& OutHit);
};
