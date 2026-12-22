#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/CoreNet.h"
#include "Templates/SubclassOf.h"
#include "Engine/EngineTypes.h"
#include "GameFramework/Actor.h"
#include "AI/Navigation/NavigationTypes.h"
#include "AI/Navigation/NavAgentInterface.h"
class AController; class APhysicsVolume; class APlayerController; class APlayerState; class FDebugDisplayInfo; class UCanvas; class UInputComponent; class UPawnMovementComponent; class UPawnNoiseEmitterComponent; class UPlayer; class UPrimitiveComponent;
DECLARE_LOG_CATEGORY_EXTERN(LogPawn, Warning, All); DECLARE_LOG_CATEGORY_EXTERN(LogDamage, Warning, All);
DECLARE_DYNAMIC_MULTICAST_SPARSE_DELEGATE_StubSparse(FPawnRestartedSignature, APawn*) DECLARE_DYNAMIC_MULTICAST_SPARSE_DELEGATE_StubSparse(FPawnControllerChangedSignature, APawn*, AController*, AController*)
class APawn : public AActor, public INavAgentInterface
{
	UE_STUB_CLASS(APawn, AActor) APawn(); APawn(const FObjectInitializer& ObjectInitializer);
	UPROPERTY() TSubclassOf<AController> AIControllerClass; float AllowedYawError; UPROPERTY() EAutoPossessAI AutoPossessAI; UPROPERTY() TEnumAsByte<EAutoReceiveInput::Type> AutoPossessPlayer; UPROPERTY() float BaseEyeHeight; UPROPERTY() uint32 bCanAffectNavigationGeneration:1; UPROPERTY() uint32 bUseControllerRotationPitch:1; UPROPERTY() uint32 bUseControllerRotationRoll:1;
	UPROPERTY() uint32 bUseControllerRotationYaw:1; UPROPERTY() TObjectPtr<AController> Controller; UPROPERTY() TObjectPtr<AController> LastHitBy; UPROPERTY() TObjectPtr<AController> PreviousController; UPROPERTY() FPawnControllerChangedSignature ReceiveControllerChangedDelegate; UPROPERTY() FPawnRestartedSignature ReceiveRestartedDelegate; UPROPERTY() uint8 RemoteViewPitch;
private:
	uint32 bInputEnabled:1; uint32 bProcessingOutsideWorldBounds:1; UPROPERTY() TObjectPtr<APlayerState> PlayerState;
protected:
	FVector ControlInputVector; FVector LastControlInputVector; UPROPERTY() TSubclassOf<UInputComponent> OverrideInputComponentClass;
public:
	template<class T> T* GetController() const { return Cast<T>(GetController()); } template<class T> T* GetPlayerState() const { return Cast<T>(PlayerState); } template<class T> T* GetPlayerStateChecked() const { return CastChecked<T>(PlayerState); }
	UFUNCTION() static AActor* GetMovementBaseActor(const APawn* Pawn); UFUNCTION() virtual void AddControllerPitchInput(float Val); UFUNCTION() virtual void AddControllerRollInput(float Val); UFUNCTION() virtual void AddControllerYawInput(float Val); UFUNCTION() virtual void AddMovementInput(FVector WorldDirection, float ScaleValue = 1.0f, bool bForce = false); UFUNCTION() virtual FVector ConsumeMovementInputVector();
	UFUNCTION() virtual void DetachFromControllerPendingDestroy(); void DispatchRestart(bool bCallClientRestart); virtual void DisplayDebug(UCanvas* Canvas, const FDebugDisplayInfo& DebugDisplay, float& YL, float& YPos); virtual void FaceRotation(FRotator NewControlRotation, float DeltaTime = 0.f); UFUNCTION() virtual FRotator GetBaseAimRotation() const; UFUNCTION() AController* GetController() const;
	UFUNCTION() FRotator GetControlRotation() const; virtual float GetDefaultHalfHeight() const; virtual FVector GetGravityDirection() const; virtual FQuat GetGravityTransform() const; UFUNCTION() FVector GetLastMovementInputVector() const; UFUNCTION() APlayerController* GetLocalViewingPlayerController() const; virtual UPrimitiveComponent* GetMovementBase() const;
	UFUNCTION() virtual UPawnMovementComponent* GetMovementComponent() const; UFUNCTION() TSubclassOf<UInputComponent> GetOverrideInputComponentClass() const; virtual UPawnNoiseEmitterComponent* GetPawnNoiseEmitterComponent() const; virtual FVector GetPawnViewLocation() const; UFUNCTION() FVector GetPendingMovementInputVector() const; UFUNCTION() FPlatformUserId GetPlatformUserId() const;
	APlayerState* GetPlayerState() const; TObjectPtr<APlayerState> GetPlayerStateObjPtr() const; uint16 GetRemoteViewPitch() const; virtual FRotator GetViewRotation() const; virtual bool InFreeCam() const; bool InputEnabled() const; void Internal_AddMovementInput(FVector WorldAccel, bool bForce = false); FVector Internal_ConsumeMovementInputVector(); FVector Internal_GetLastMovementInputVector() const;
	FVector Internal_GetPendingMovementInputVector() const; UFUNCTION() virtual bool IsBotControlled() const; UFUNCTION() bool IsControlled() const; UFUNCTION() virtual bool IsLocallyControlled() const; UFUNCTION() bool IsLocallyViewed() const; bool IsLocalPlayerControllerViewingAPawn() const; UFUNCTION() virtual bool IsMoveInputIgnored() const; UFUNCTION() virtual bool IsPawnControlled() const;
	UFUNCTION() virtual bool IsPlayerControlled() const; void MoveIgnoreActorAdd(AActor* ActorToIgnore); void MoveIgnoreActorRemove(AActor* ActorToIgnore); virtual void NotifyControllerChanged(); virtual void NotifyRestarted(); UFUNCTION() virtual void OnRep_Controller(); UFUNCTION() virtual void OnRep_PlayerState(); virtual void PawnClientRestart();
	UFUNCTION() void PawnMakeNoise(float Loudness, FVector NoiseLocation, bool bUseNoiseMakerLocation = true, AActor* NoiseMaker = nullptr); virtual void PawnStartFire(uint8 FireModeNum = 0); virtual void PossessedBy(AController* NewController); virtual bool ReachedDesiredRotation(); virtual void RecalculateBaseEyeHeight();
	UFUNCTION(BlueprintImplementableEvent) void ReceiveControllerChanged(AController* OldController, AController* NewController); UFUNCTION(BlueprintImplementableEvent) void ReceivePossessed(AController* NewController); UFUNCTION(BlueprintImplementableEvent) void ReceiveRestarted(); UFUNCTION(BlueprintImplementableEvent) void ReceiveUnpossessed(AController* OldController); virtual void Restart();
	UFUNCTION() void SetCanAffectNavigationGeneration(bool bNewValue, bool bForceUpdate = false); void SetController(AController* InController); virtual void SetPlayerDefaults(); void SetPlayerState(APlayerState* NewPlayerState); void SetRemoteViewPitch(double NewRemoteViewPitch); virtual bool ShouldTakeDamage(float Damage, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) const;
	UFUNCTION() virtual void SpawnDefaultController(); virtual void TurnOff(); virtual void UnPossessed(); void UpdateNavAgent(); virtual void UpdateNavigationRelevance(); virtual void BecomeViewTarget(APlayerController* PC) override; virtual void BeginPlay() override; virtual bool CanBeBaseForCharacter(APawn* APawn) const override; virtual void Destroyed() override;
	virtual void DisableInput(APlayerController* PlayerController) override; virtual void EnableInput(APlayerController* PlayerController) override; virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override; virtual void EndViewTarget(APlayerController* PC) override; virtual void GetActorEyesViewPoint(FVector& OutLocation, FRotator& OutRotation) const override;
	virtual FString GetHumanReadableName() const override; virtual UNetConnection* GetNetConnection() const override; virtual const AActor* GetNetOwner() const override; virtual UPlayer* GetNetOwningPlayer() override; virtual UPlayer* GetNetOwningPlayerAnyRole() override; virtual APhysicsVolume* GetPhysicsVolume() const override; virtual FVector GetVelocity() const override;
	virtual bool IsBasedOnActor(const AActor* Other) const override; virtual bool IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const override; virtual void OutsideWorldBounds() override; virtual void PostInitializeComponents() override; virtual void PostNetReceiveLocationAndRotation() override; virtual void PostNetReceiveVelocity(const FVector& NewVelocity) override;
	virtual void PostRegisterAllComponents() override; virtual void PreInitializeComponents() override; virtual void PreReplication(IRepChangedPropertyTracker& ChangedPropertyTracker) override; virtual void Reset() override; virtual bool ShouldTickIfViewportsOnly() const override; virtual float TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	virtual void TeleportSucceeded(bool bIsATest) override; virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override; virtual void PostLoad() override; UFUNCTION() virtual void GetMoveGoalReachTest(const AActor* MovingActor, const FVector& MoveOffset, FVector& GoalOffset, float& GoalRadius, float& GoalHalfHeight) const override;
	UFUNCTION() virtual FVector GetNavAgentLocation() const override; virtual const FNavAgentProperties& GetNavAgentPropertiesRef() const override;
#if WITH_EDITOR
	virtual void EditorApplyRotation(const FRotator& DeltaRotation, bool bAltDown, bool bShiftDown, bool bCtrlDown) override; virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
protected:
	virtual UInputComponent* CreatePlayerInputComponent(); virtual void DestroyPlayerInputComponent(); virtual AController* GetDamageInstigator(AController* InstigatedBy, const UDamageType& DamageType) const; virtual void OnPlayerStateChanged(APlayerState* NewPlayerState, APlayerState* OldPlayerState); virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent);
};
