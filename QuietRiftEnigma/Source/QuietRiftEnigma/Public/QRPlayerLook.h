#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/TimerHandle.h"
#include "QRTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "QRPlayerLook.generated.h"

class UPrimitiveComponent;

/**
 * The look a player chose last on this computer. It carries the answer of the
 * character creator from the main menu into the new world, and is what the
 * creator starts with the next time (GameUserSettings.ini).
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRLookMemory : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UQRLookMemory* Get(const UObject* WorldContext);
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	const FQRCharacterAppearance& Look() const { return Last; }
	const FQRPlayerIdentity& Identity() const { return Who; }
	bool HasLook() const { return bKnown; }
	void Keep(const FQRCharacterAppearance& Look, const FQRPlayerIdentity& Identity);

private:
	UPROPERTY() FQRCharacterAppearance Last;
	UPROPERTY() FQRPlayerIdentity Who;
	bool bKnown = false;
};

/**
 * How a player's person looks. Chosen in the creator, decided on the server,
 * seen on the other machines: a player's own first-person view has no body, so
 * nothing is dressed there. The host's look is saved with the world, a guest's
 * with the guest (AQRGameMode).
 */
UCLASS(ClassGroup = (QuietRift))
class QUIETRIFTENIGMA_API UQRLookComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRLookComponent();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	const FQRCharacterAppearance& Look() const { return Shown; }
	// False while it is only the default nobody asked for.
	bool WasChosen() const { return bChosen; }

	// Server: the look and the name from now on, put right where needed.
	void Settle(const FQRCharacterAppearance& NewLook, const FQRPlayerIdentity& NewIdentity);
	// Server, the player at this computer: the look chosen last, if there is one.
	void SettleFromMemory();

	// The answer of the creator, on the machine it was given at.
	void Choose(const FQRCharacterAppearance& NewLook, const FQRPlayerIdentity& NewIdentity);

	// To a guest this world has never seen: the creator opens there.
	UFUNCTION(Client, Reliable)
	void Client_WhoAreYou();

	// The character has begun. Playing alone (the prologue ship and test levels
	// too) it takes the look chosen last; a world then sets the saved one.
	void BodyReady();

	// Puts the look on the body, on machines that can see it.
	void Dress();

	// A name as it may be shown: one line, no more than the engine keeps.
	static FString CleanName(const FString& Typed);

private:
	UPROPERTY(ReplicatedUsing = OnRep_Shown)
	FQRCharacterAppearance Shown;
	UPROPERTY(Replicated)
	bool bChosen = false;

	UFUNCTION() void OnRep_Shown();
	UFUNCTION(Server, Reliable)
	void Server_Choose(const FQRCharacterAppearance& NewLook, const FQRPlayerIdentity& NewIdentity);

	void AskWhenReady();
	FTimerHandle AskTimer;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UPrimitiveComponent>> Parts;
};
