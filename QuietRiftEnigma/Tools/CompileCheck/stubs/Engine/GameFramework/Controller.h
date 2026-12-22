#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/WeakObjectPtr.h"
#include "Engine/EngineTypes.h"
#include "GameFramework/Actor.h"
#include "AI/Navigation/NavigationTypes.h"
#include "AI/Navigation/NavAgentInterface.h"
class ACharacter; class APawn; class APlayerState; class FDebugDisplayInfo; class UCanvas; class UDamageType; class USceneComponent;
DECLARE_LOG_CATEGORY_EXTERN(LogController, Log, All); DECLARE_LOG_CATEGORY_EXTERN(LogPath, Warning, All);
DECLARE_MULTICAST_DELEGATE_OneParam(FPawnChangedSignature, APawn*) DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FInstigatedAnyDamageSignature, float, Damage, const UDamageType*, DamageType, AActor*, DamagedActor, AActor*, DamageCauser) DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPossessedPawnChanged, APawn*, OldPawn, APawn*, NewPawn)
class AController : public AActor, public INavAgentInterface
{
	UE_STUB_CLASS(AController, AActor) AController(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() FInstigatedAnyDamageSignature OnInstigatedAnyDamage; UPROPERTY() FOnPossessedPawnChanged OnPossessedPawnChanged; UPROPERTY() TObjectPtr<APlayerState> PlayerState; TWeakObjectPtr<AActor> StartSpot; FName StateName;
private:
	TObjectPtr<ACharacter> Character; TWeakObjectPtr<APawn> OldPawn; UPROPERTY() TObjectPtr<APawn> Pawn; TObjectPtr<USceneComponent> TransformComponent;
protected:
	UPROPERTY() FRotator ControlRotation; UPROPERTY() uint8 bAttachToPawn:1; uint8 bIsPlayerController:1; uint8 bCanPossessWithoutAuthority:1; UPROPERTY() uint8 IgnoreMoveInput; UPROPERTY() uint8 IgnoreLookInput; FPawnChangedSignature OnNewPawn;
public:
	template<class T> T* GetPawn() const { return Cast<T>(Pawn); } template<class T> T* GetPlayerState() const { return Cast<T>(PlayerState); }
	virtual void ChangeState(FName NewState); virtual void CleanupPlayerState(); UFUNCTION() void ClientSetLocation(FVector NewLocation, FRotator NewRotation); UFUNCTION() void ClientSetRotation(FRotator NewRotation, bool bResetCamera = false); virtual void CurrentLevelUnloaded(); virtual void DisplayDebug(UCanvas* Canvas, const FDebugDisplayInfo& DebugDisplay, float& YL, float& YPos); virtual void FailedToSpawnPawn();
	virtual void GameHasEnded(AActor* EndGameFocus = nullptr, bool bIsWinner = false); ACharacter* GetCharacter() const; UFUNCTION() virtual FRotator GetControlRotation() const; UFUNCTION() virtual FRotator GetDesiredRotation() const; FPawnChangedSignature& GetOnNewPawnNotifier(); TObjectPtr<APawn> GetPawn() const; UFUNCTION() virtual void GetPlayerViewPoint(FVector& Location, FRotator& Rotation) const;
	FName GetStateName() const; UFUNCTION() virtual AActor* GetViewTarget() const; virtual void InitPlayerState(); virtual void InstigatedAnyDamage(float Damage, const UDamageType* DamageType, AActor* DamagedActor, AActor* DamageCauser); bool IsInState(FName InStateName) const; UFUNCTION() virtual bool IsLocalController() const; UFUNCTION() bool IsLocalPlayerController() const;
	UFUNCTION() virtual bool IsLookInputIgnored() const; UFUNCTION() virtual bool IsMoveInputIgnored() const; UFUNCTION() bool IsPlayerController() const; UFUNCTION() APawn* K2_GetPawn() const; UFUNCTION() virtual bool LineOfSightTo(const AActor* Other, FVector ViewPoint = FVector(ForceInit), bool bAlternateChecks = false) const; UFUNCTION() virtual void OnRep_Pawn(); UFUNCTION() virtual void OnRep_PlayerState();
	virtual void PawnPendingDestroy(APawn* inPawn); UFUNCTION() virtual void Possess(APawn* InPawn); UFUNCTION() virtual void ResetIgnoreInputFlags(); UFUNCTION() virtual void ResetIgnoreLookInput(); UFUNCTION() virtual void ResetIgnoreMoveInput(); UFUNCTION() virtual void SetControlRotation(const FRotator& NewRotation); UFUNCTION() virtual void SetIgnoreLookInput(bool bNewLookInput);
	UFUNCTION() virtual void SetIgnoreMoveInput(bool bNewMoveInput); UFUNCTION() virtual void SetInitialLocationAndRotation(const FVector& NewLocation, const FRotator& NewRotation); virtual void SetPawn(APawn* InPawn); void SetPawnFromRep(APawn* InPawn); void SetPlayerState(APlayerState* InPlayerState); virtual bool ShouldParticipateInSeamlessTravel() const; UFUNCTION() virtual void StopMovement();
	UFUNCTION() virtual void UnPossess(); virtual void Destroyed() override; virtual void GetActorEyesViewPoint(FVector& OutLocation, FRotator& OutRotation) const override; virtual FString GetHumanReadableName() const override; virtual void K2_DestroyActor() override; virtual void PostInitializeComponents() override; virtual void Reset() override;
	virtual void TickActor(float DeltaTime, ELevelTick TickType, FActorTickFunction& ThisTickFunction) override; virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override; virtual void GetMoveGoalReachTest(const AActor* MovingActor, const FVector& MoveOffset, FVector& GoalOffset, float& GoalRadius, float& GoalHalfHeight) const override;
	virtual FVector GetNavAgentLocation() const override; virtual const FNavAgentProperties& GetNavAgentPropertiesRef() const override; virtual IPathFollowingAgentInterface* GetPathFollowingAgent() const override; virtual bool IsFollowingAPath() const override; virtual bool ShouldPostponePathUpdates() const override;
protected:
	virtual void AddPawnTickDependency(APawn* NewPawn); virtual void AttachToPawn(APawn* InPawn); virtual void BeginInactiveState(); virtual void DetachFromPawn(); virtual void EndInactiveState(); USceneComponent* GetTransformComponent() const; bool IsValidControlRotation(FRotator CheckRotation) const; virtual void OnPossess(APawn* InPawn); virtual void OnUnPossess();
	UFUNCTION(BlueprintImplementableEvent) void ReceiveInstigatedAnyDamage(float Damage, const UDamageType* DamageType, AActor* DamagedActor, AActor* DamageCauser); UFUNCTION(BlueprintImplementableEvent) void ReceivePossess(APawn* PossessedPawn); UFUNCTION(BlueprintImplementableEvent) void ReceiveUnPossess(APawn* UnpossessedPawn); virtual void RemovePawnTickDependency(APawn* InOldPawn);
};
