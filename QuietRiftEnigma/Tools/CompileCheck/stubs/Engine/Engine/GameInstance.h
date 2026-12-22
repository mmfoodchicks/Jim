#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "Templates/SubclassOf.h"
#include "Engine/EngineBaseTypes.h"
#include "Online/CoreOnline.h"
#include "StubExec.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Subsystems/SubsystemCollection.h"
class AController; class AGameModeBase; class APawn; class APlayerController; class FTimerManager; class UEngine; class UGameViewportClient; class ULocalPlayer; class UNetConnection; class UOnlineSession; struct FLatentActionManager; struct FPlatformUserId; struct FUniqueNetIdRepl; struct FWorldContext;
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPawnControllerChanged, APawn*, Pawn, AController*, Controller);
class UGameInstance : public UObject, public FExec
{
	UE_STUB_CLASS(UGameInstance, UObject) UGameInstance(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	DECLARE_EVENT_OneParam(UGameInstance, FOnLocalPlayerEvent, ULocalPlayer*) typedef TStubEvent<UGameInstance, const FString&, ETravelType, bool> FOnPreClientTravel;
	FLatentActionManager* LatentActionManager; FOnLocalPlayerEvent OnLocalPlayerAddedEvent; FOnLocalPlayerEvent OnLocalPlayerRemovedEvent; FString PIEMapName; FTimerManager* TimerManager;
#if WITH_EDITORONLY_DATA
	bool bReportedPIEStartupTime; double PIEStartTime;
#endif
public:
	virtual UWorld* GetWorld() const override final; template<typename TSubsystemClass> TSubsystemClass* GetSubsystem() const { static_assert(std::is_base_of_v<UGameInstanceSubsystem, TSubsystemClass>, "TSubsystemClass must be derived from TBaseType"); return nullptr; } template<typename TSubsystemClass> static TSubsystemClass* GetSubsystem(const UGameInstance* GameInstance) { return GameInstance->GetSubsystem<TSubsystemClass>(); }
	template<typename TSubsystemClass> TArray<TSubsystemClass*> GetSubsystemArrayCopy() const; template<typename TSubsystemClass> void ForEachSubsystem(TFunctionRef<void(TSubsystemClass*)> Operation) const;
	static void AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector); static void CreateMinimalNetRPCWorld(const FName InPackageName, UPackage*& OutWorldPackage, UWorld*& OutWorld); static bool GetMapOverrideName(const TCHAR* CmdLine, FString& OverrideMapName); virtual int32 AddLocalPlayer(ULocalPlayer* NewPlayer, FPlatformUserId UserId); virtual void AddUserToReplay(const FString& UserString);
	void CleanupGameViewport(); virtual bool ClientTravelToSession(int32 ControllerId, FName InSessionName); virtual AGameModeBase* CreateGameModeForURL(FURL InURL, UWorld* InWorld); virtual ULocalPlayer* CreateInitialPlayer(FString& OutError); ULocalPlayer* CreateLocalPlayer(FPlatformUserId UserId, FString& OutError, bool bSpawnPlayerController);
	ULocalPlayer* CreateLocalPlayer(int32 ControllerId, FString& OutError, bool bSpawnPlayerController); UFUNCTION() virtual void DebugCreatePlayer(int32 ControllerId); UFUNCTION() virtual void DebugRemovePlayer(int32 ControllerId); virtual bool DelayCompletionOfPendingNetGameTravel(); virtual bool DelayPendingNetGameTravel(); virtual bool EnableListenServer(bool bEnable, int32 PortOverride = 0);
	ULocalPlayer* FindLocalPlayerFromControllerId(const int32 ControllerId) const; ULocalPlayer* FindLocalPlayerFromPlatformUserId(const FPlatformUserId UserId) const; ULocalPlayer* FindLocalPlayerFromUniqueNetId(const FUniqueNetIdRepl& UniqueNetId) const; ULocalPlayer* FindLocalPlayerFromUniqueNetId(const FUniqueNetId& UniqueNetId) const; ULocalPlayer* FindLocalPlayerFromUniqueNetId(FUniqueNetIdPtr UniqueNetId) const;
	UEngine* GetEngine() const; ULocalPlayer* GetFirstGamePlayer() const; APlayerController* GetFirstLocalPlayerController(const UWorld* World = nullptr) const; UGameViewportClient* GetGameViewportClient() const; FLatentActionManager& GetLatentActionManager() const; ULocalPlayer* GetLocalPlayerByIndex(const int32 Index) const; TArray<ULocalPlayer*>::TConstIterator GetLocalPlayerIterator() const;
	const TArray<ULocalPlayer*>& GetLocalPlayers() const; int32 GetNumLocalPlayers() const; virtual FName GetOnlinePlatformName() const; UOnlineSession* GetOnlineSession() const; virtual TSubclassOf<UOnlineSession> GetOnlineSessionClass(); FOnPawnControllerChanged& GetOnPawnControllerChanged(); APlayerController* GetPrimaryPlayerController(bool bRequiresValidUniqueId = true) const;
	FUniqueNetIdRepl GetPrimaryPlayerUniqueIdRepl() const; UGameInstanceSubsystem* GetSubsystemBase(TSubclassOf<UGameInstanceSubsystem> SubsystemClass) const; FTimerManager& GetTimerManager() const; FWorldContext* GetWorldContext() const; virtual void HandleGameNetControlMessage(UNetConnection* Connection, uint8 MessageByte, const FString& MessageStr);
	UFUNCTION(BlueprintImplementableEvent) void HandleNetworkError(ENetworkFailure::Type FailureType, bool bIsServer); UFUNCTION(BlueprintImplementableEvent) void HandleTravelError(ETravelFailure::Type FailureType); virtual void Init(); void InitializeForMinimalNetRPC(const FName InPackageName); void InitializeStandalone(const FName InWorldName, UPackage* InWorldPackage); bool IsDedicatedServerInstance() const;
	virtual bool IsReplayDeferred(const FString& ReplayName) const; virtual bool JoinSession(ULocalPlayer* LocalPlayer, int32 SessionIndexInSearchResults); virtual void LoadComplete(const float LoadTime, const FString& MapName); virtual void ModifyClientTravelLevelURL(FString& LevelName); void NotifyPreClientTravel(const FString& PendingURL, ETravelType TravelType, bool bIsSeamlessTravel);
	FOnPreClientTravel& OnNotifyPreClientTravel(); virtual void OnSeamlessTravelDuringReplay(); virtual void OnWorldChanged(UWorld* OldWorld, UWorld* NewWorld); virtual TSubclassOf<AGameModeBase> OverrideGameModeClass(TSubclassOf<AGameModeBase> GameModeClass, const FString& MapName, const FString& Options, const FString& Portal) const;
	virtual bool PlayReplay(const FString& InName, UWorld* WorldOverride = nullptr, const TArray<FString>& AdditionalOptions = TArray<FString>()); virtual void PreloadContentForURL(FURL InURL); UFUNCTION(BlueprintImplementableEvent) void ReceiveInit(); UFUNCTION(BlueprintImplementableEvent) void ReceiveShutdown(); virtual void RegisterReferencedObject(UObject* ObjectToReference);
	virtual bool RemoveLocalPlayer(ULocalPlayer* ExistingPlayer); virtual void ReturnToMainMenu(); virtual void SetPersistentTravelURL(FURL InURL); virtual void Shutdown(); virtual void StartGameInstance(); virtual void StopRecordingReplay(); virtual void UnregisterReferencedObject(UObject* ObjectToReference); virtual void FinishDestroy() override;
#if WITH_EDITOR
	virtual void ReportPIEStartupTime();
#endif
protected:
	void BroadcastOnStart(); virtual bool HandleDisconnectCommand(const TCHAR* Cmd, FOutputDevice& Ar, UWorld* InWorld); virtual bool HandleOpenCommand(const TCHAR* Cmd, FOutputDevice& Ar, UWorld* InWorld); virtual bool HandleReconnectCommand(const TCHAR* Cmd, FOutputDevice& Ar, UWorld* InWorld); virtual bool HandleTravelCommand(const TCHAR* Cmd, FOutputDevice& Ar, UWorld* InWorld);
	void OnConsoleInput(const FString& Command); virtual void OnStart();
};
