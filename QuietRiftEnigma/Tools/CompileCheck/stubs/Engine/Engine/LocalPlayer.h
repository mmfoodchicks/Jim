#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Misc/CoreMiscDefines.h"
#include "Templates/SubclassOf.h"
#include "Engine/EngineTypes.h"
#include "Engine/Player.h"
#include "GameFramework/OnlineReplStructs.h"
#include "SceneTypes.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "Subsystems/SubsystemCollection.h"
class AActor; class AGameStateBase; class AHUD; class APawn; class APlayerController; class APlayerState; class UGameInstance; class UGameViewportClient; class ULocalPlayer; class UNetDriver; class UWorld; struct FMinimalViewInfo;
struct FLocalPlayerContext
{
	FLocalPlayerContext(); FLocalPlayerContext(const ULocalPlayer* InLocalPlayer, UWorld* InWorld = nullptr); FLocalPlayerContext(const APlayerController* InPlayerController); bool IsValid() const; bool IsInitialized() const; UWorld* GetWorld() const; UGameInstance* GetGameInstance() const; ULocalPlayer* GetLocalPlayer() const; bool IsFromLocalPlayer(const AActor* ActorToTest) const;
	APlayerController* GetPlayerController() const; template<class T> T* GetPlayerController(bool bCastChecked = false) const { return Cast<T>(GetPlayerController()); } AGameStateBase* GetGameState() const; template<class T> T* GetGameState(bool bCastChecked = false) const { return Cast<T>(GetGameState()); } APlayerState* GetPlayerState() const; template<class T> T* GetPlayerState(bool bCastChecked = false) const { return Cast<T>(GetPlayerState()); }
	AHUD* GetHUD() const; template<class T> T* GetHUD(bool bCastChecked = false) const { return Cast<T>(GetHUD()); } APawn* GetPawn() const; template<class T> T* GetPawn(bool bCastChecked = false) const { return Cast<T>(GetPawn()); }
private:
	void SetLocalPlayer(const ULocalPlayer* InLocalPlayer); void SetPlayerController(const APlayerController* InPlayerController); TWeakObjectPtr<ULocalPlayer> LocalPlayer; TWeakObjectPtr<UWorld> World;
};
class ULocalPlayer : public UPlayer
{
	UE_STUB_CLASS(ULocalPlayer, UPlayer) ULocalPlayer(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	DECLARE_EVENT_TwoParams(ULocalPlayer, FOnControllerIdChanged, int32, int32) DECLARE_EVENT_TwoParams(ULocalPlayer, FOnPlatformUserIdChanged, FPlatformUserId, FPlatformUserId) DECLARE_EVENT_OneParam(ULocalPlayer, FOnPlayerControllerChanged, APlayerController*)
	UPROPERTY() TEnumAsByte<EAspectRatioAxisConstraint> AspectRatioAxisConstraint; bool bEmulateSplitscreen; UPROPERTY() uint32 bSentSplitJoin:1; FUniqueNetIdRepl CachedUniqueNetId; FVector LastViewLocation; FVector2D Origin; TSubclassOf<APlayerController> PendingLevelPlayerControllerClass; FVector2D Size; TObjectPtr<UGameViewportClient> ViewportClient;
private:
	int32 ConnectionIdentifier; int32 ControllerId; FOnControllerIdChanged OnControllerIdChangedEvent; FOnPlatformUserIdChanged OnPlatformUserIdChangedEvent; FOnPlayerControllerChanged OnPlayerControllerChangedEvent; FPlatformUserId PlatformUserId;
public:
	virtual UWorld* GetWorld() const override; template<typename TSubsystemClass> TSubsystemClass* GetSubsystem() const { static_assert(std::is_base_of_v<ULocalPlayerSubsystem, TSubsystemClass>, "TSubsystemClass must be derived from TBaseType"); return nullptr; } template<typename TSubsystemClass> static TSubsystemClass* GetSubsystem(const ULocalPlayer* LocalPlayer) { return LocalPlayer->GetSubsystem<TSubsystemClass>(); } template<typename TSubsystemClass> static TSubsystemClass* GetSubsystemFromController(const APlayerController* PC);
	template<typename TSubsystemClass> TArray<TSubsystemClass*> GetSubsystemArrayCopy() const; template<typename TSubsystemClass> void ForEachSubsystem(TFunctionRef<void(TSubsystemClass*)> Operation) const;
	static void AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector); virtual void CleanupViewState(FStringView MidParentRootPath = {}); FUniqueNetIdRepl GetCachedUniqueNetId() const; int32 GetConnectionIdentifier() const; int32 GetControllerId() const; UGameInstance* GetGameInstance() const; virtual FString GetGameLoginOptions() const; int32 GetIndexInGameInstance() const;
	virtual int32 GetLocalPlayerIndex() const; virtual FString GetNickname() const; bool GetPixelBoundingBox(const FBox& ActorBox, FVector2D& OutLowerLeft, FVector2D& OutUpperRight, const FVector2f* OptionalAllotedSize = nullptr); bool GetPixelPoint(const FVector& InPoint, FVector2D& OutPoint, const FVector2f* OptionalAllotedSize = nullptr); FPlatformUserId GetPlatformUserId() const;
	virtual int32 GetPlatformUserIndex() const; virtual FUniqueNetIdRepl GetPreferredUniqueNetId() const; ULocalPlayerSubsystem* GetSubsystemBase(TSubclassOf<ULocalPlayerSubsystem> SubsystemClass) const; virtual FUniqueNetIdRepl GetUniqueNetIdForPlatformUser() const; FUniqueNetIdRepl GetUniqueNetIdFromCachedControllerId() const; bool HandleDNCommand(const TCHAR* Cmd, FOutputDevice& Ar);
	bool HandleExecCommand(const TCHAR* Cmd, FOutputDevice& Ar); bool HandleExitCommand(const TCHAR* Cmd, FOutputDevice& Ar); bool HandleListAwakeBodiesCommand(const TCHAR* Cmd, FOutputDevice& Ar); bool HandleListMoveBodyCommand(const TCHAR* Cmd, FOutputDevice& Ar); bool HandleListPawnComponentsCommand(const TCHAR* Cmd, FOutputDevice& Ar); bool HandleListSimBodiesCommand(const TCHAR* Cmd, FOutputDevice& Ar);
	bool HandleListSkelMeshesCommand(const TCHAR* Cmd, FOutputDevice& Ar); bool HandleMoveComponentTimesCommand(const TCHAR* Cmd, FOutputDevice& Ar); bool HandleToggleDrawEventsCommand(const TCHAR* Cmd, FOutputDevice& Ar); bool HandleToggleStreamingVolumesCommand(const TCHAR* Cmd, FOutputDevice& Ar); virtual void InitOnlineSession(); bool IsPrimaryPlayer() const; FOnControllerIdChanged& OnControllerIdChanged();
	FOnPlatformUserIdChanged& OnPlatformUserIdChanged(); FOnPlayerControllerChanged& OnPlayerControllerChanged(); virtual void PlayerAdded(UGameViewportClient* InViewportClient, FPlatformUserId InUserId); virtual void PlayerAdded(UGameViewportClient* InViewportClient, int32 InControllerID); virtual void PlayerRemoved(); virtual void SendSplitJoin(TArray<FString>& Options);
	void SetCachedUniqueNetId(const FUniqueNetIdRepl& NewUniqueNetId); void SetConnectionIdentifier(const int32 Id); virtual void SetControllerId(int32 NewControllerId); virtual void SetPlatformUserId(FPlatformUserId InPlatformUserId); virtual bool SpawnPlayActor(const FString& URL, FString& OutError, UWorld* InWorld); virtual void ReceivedPlayerController(APlayerController* NewController) override;
protected:
	void ExecMacro(const TCHAR* Filename, FOutputDevice& Ar); virtual void GetViewPoint(FMinimalViewInfo& OutViewInfo) const;
};
