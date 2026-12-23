#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Prologue/QRPrologueTypes.h"
#include "QRPrologueGameMode.generated.h"

class AQRPrologueDirector;

// Game mode of L_Prologue_Ship. One player, no save, no world build: it
// spawns the director and takes the loading screen down. Whatever goes
// wrong here, the director's answer is the surface map with a normal start.
UCLASS()
class QUIETRIFTENIGMA_API AQRPrologueGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	AQRPrologueGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void InitGameState() override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
	virtual void StartPlay() override;

	// Where the prologue ends, from the travel options (?Next=, ?Mode=, ?Coop=1).
	const FString& GetSurfaceMap() const { return SurfaceMap; }
	bool WantsCreative() const { return bWantCreative; }
	bool WantsListenServer() const { return bWantListen; }
	// "?Difficulty=Hard" as the menu sent it, for the world behind the ship.
	const FString& DifficultyOption() const { return WantDifficulty; }
	EQRPrologueState GetJumpState() const { return JumpState; }
	AQRPrologueDirector* GetDirector() const { return Director; }

	// Dev console. State names as in EQRPrologueState; lights as in EQRShipLightState.
	UFUNCTION(Exec) void QRPro_Jump(const FString& StateName);
	UFUNCTION(Exec) void QRPro_PassAll();
	UFUNCTION(Exec) void QRPro_Cue(FName CueId);
	UFUNCTION(Exec) void QRPro_Lights(const FString& LightsName);
	UFUNCTION(Exec) void QRPro_Handoff();

private:
	FString SurfaceMap;
	bool bWantCreative = false;
	bool bWantListen = false;
	FString WantDifficulty;
	EQRPrologueState JumpState = EQRPrologueState::None;

	UPROPERTY() TObjectPtr<AQRPrologueDirector> Director;
};
