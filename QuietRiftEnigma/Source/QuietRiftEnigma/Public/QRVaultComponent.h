#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "QRVaultComponent.generated.h"

class ACharacter;
class UCapsuleComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnVaultStarted);

/**
 * Drop on AQRCharacter. The character's jump handler calls TryVault();
 * if it returns true a vault has been launched and the normal Jump is
 * skipped, otherwise the character falls through to ACharacter::Jump().
 *
 * Detection (all distances in cm):
 *   1. Trace forward from chest height AND from just above the movement
 *      component's step height, for VaultForwardReach; the nearer hit
 *      wins (the chest trace alone missed every crate / sandbag / low
 *      wall under ~88 cm). If nothing is hit close in front, no vault.
 *   2. From the forward hit point, trace straight down starting from
 *      VaultMaxObstacleHeight above the player's feet. The hit's Z gives
 *      the obstacle top.
 *   3. Reject if the obstacle is shorter than VaultMinObstacleHeight
 *      (just step over it) or taller than VaultMaxObstacleHeight
 *      (can't reach the top from here).
 *   4. Capsule sweep at the landing spot (a short distance past the
 *      forward face, on top of the obstacle) to confirm the player fits.
 *   5. If everything passes, LaunchCharacter with an up + forward kick.
 *      The up speed is solved per obstacle (sqrt(2*g*(h+25)), floored at
 *      VaultLaunchUp) and the forward speed is slowed so the capsule has
 *      risen above the top before it reaches the face.
 *
 * Networking: a launch that only the owning client makes is corrected by
 * the server, so AQRCharacter runs the vault on its own machine and asks the
 * server for the same one (Server_Vault).
 */
UCLASS(ClassGroup=(QuietRift), meta=(BlueprintSpawnableComponent))
class QUIETRIFTENIGMA_API UQRVaultComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRVaultComponent();

	// ── Tuning ───────────────────────────────
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vault",
		meta = (ClampMin = "30", ClampMax = "200"))
	float VaultForwardReach = 90.0f;

	// Obstacles shorter than this are walked over, not vaulted.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vault",
		meta = (ClampMin = "10", ClampMax = "100"))
	float VaultMinObstacleHeight = 35.0f;

	// Tallest obstacle the player can reach the top of (cm above feet).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vault",
		meta = (ClampMin = "60", ClampMax = "220"))
	float VaultMaxObstacleHeight = 140.0f;

	// Required vertical clearance above the obstacle top so the player's
	// capsule fits when landing. Roughly capsule full height.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vault",
		meta = (ClampMin = "50", ClampMax = "250"))
	float VaultRequiredClearance = 100.0f;

	// Horizontal landing offset past the obstacle face.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vault",
		meta = (ClampMin = "20", ClampMax = "200"))
	float VaultLandOffsetForward = 60.0f;

	// Velocity applied to the character on a successful vault.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vault",
		meta = (ClampMin = "100", ClampMax = "1200"))
	float VaultLaunchUp = 480.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vault",
		meta = (ClampMin = "100", ClampMax = "1200"))
	float VaultLaunchForward = 420.0f;

	// Lockout after a vault so the player can't trigger again mid-air.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vault",
		meta = (ClampMin = "0", ClampMax = "3"))
	float VaultCooldown = 0.45f;

	// Block vaulting while sprinting? Most games allow sprint-vaulting; default off.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vault")
	bool bBlockWhileSprinting = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vault")
	bool bDrawDebug = false;

	// ── Events ───────────────────────────────
	UPROPERTY(BlueprintAssignable, Category = "Vault|Events")
	FOnVaultStarted OnVaultStarted;

	// ── API ──────────────────────────────────
	// Returns true if a vault was started this call (caller should then
	// skip the normal Jump path). Returns false otherwise.
	UFUNCTION(BlueprintCallable, Category = "Vault")
	bool TryVault();

	UFUNCTION(BlueprintPure, Category = "Vault")
	bool IsOnCooldown() const;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY()
	TObjectPtr<ACharacter> OwnerCharacter = nullptr;

	float LastVaultTimeSeconds = -1000.0f;

	// Run all detection traces; if everything passes, fill OutLandSpot,
	// the obstacle height above the feet and the horizontal gap from the
	// capsule surface to the obstacle face, then return true.
	bool DetectVault(FVector& OutLandSpot, float& OutObstacleHeight, float& OutFaceDistance) const;
};
