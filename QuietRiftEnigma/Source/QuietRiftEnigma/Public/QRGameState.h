#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "QRGameState.generated.h"

class UQRColonyStateComponent;
class UQRResearchComponent;
class UQRWeatherComponent;
class UQRLeaderComponent;

// The world clock's replicated start point (rules in QRWorldClock.h).
USTRUCT()
struct FQRClockSync
{
	GENERATED_BODY()

	UPROPERTY() double BaseWorldSeconds  = 0.0;
	UPROPERTY() double BaseServerSeconds = 0.0;
	UPROPERTY() float  Rate              = 1.0f;
	UPROPERTY() float  DayLengthSeconds  = 1200.0f;
};

// What a client needs to rebuild the server's biome grid: the session
// seed is rolled (or read from the save) on the server only.
USTRUCT()
struct FQRWorldGenNet
{
	GENERATED_BODY()

	UPROPERTY() int32 Seed       = 0;
	UPROPERTY() float MapSizeKm  = 0.0f;
	UPROPERTY() float CellMeters = 0.0f;
	UPROPERTY() int32 Version    = -1;
	// False until the server has generated; clients ignore it before.
	UPROPERTY() bool  bPublished = false;
};

/**
 * Game state that actually CARRIES the three shared world components
 * everything else looks up on the GameState (the GameMode's tick,
 * crafting's research gate, the camp sim's weather check, the cheat
 * manager). Until this class existed nothing ever created them, so
 * weather, research, and colony aggregation were permanently null.
 *
 * AQRGameMode sets GameStateClass to this in its constructor; a BP
 * subclass can swap in its own GameState, and the GameMode's BeginPlay
 * fallback-creates any of these that are missing.
 */
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	AQRGameState();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR")
	TObjectPtr<UQRColonyStateComponent> ColonyState;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR")
	TObjectPtr<UQRResearchComponent> Research;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR")
	TObjectPtr<UQRWeatherComponent> Weather;

	// The player colony's leader (S4-G2). AQRGameMode feeds it the colony's
	// one blocker (food stock) and the game-hour clock; when its issue FSM
	// escalates to QuestIssued, the mission director issues a directive
	// mission. Mission completion XP lands here too.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR")
	TObjectPtr<UQRLeaderComponent> ColonyLeader;

	// Survival (false) or creative (true): free ammo + the item browser.
	// Set by AQRGameMode (travel option, then the save on Continue).
	// Replicated, so co-op clients -- which have no game mode -- read the
	// same flag. Read it at use time: Continue applies the saved value
	// after the character's BeginPlay (F10-10).
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "QR|Mode")
	bool bCreativeMode = true;

	// True in creative, or when there is no AQRGameState at all (menus,
	// foreign game modes) so dev maps keep free ammo.
	UFUNCTION(BlueprintPure, Category = "QR|Mode", meta = (WorldContext = "WorldContextObject"))
	static bool IsCreativeMode(const UObject* WorldContextObject);

	// How hard the world is, QRDifficulty::ELevel (QRDifficultyRules.h). The
	// menu asks at a new game, the host may change it in the pause menu.
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "QR|Mode")
	uint8 Difficulty = 1;

	static int32 DifficultyOf(const UObject* WorldContextObject);

	// ── World clock (replicated start point, advanced locally) ──────
	// Every reader of the time of day that can run on a client (sky, fog,
	// stars, HUD) uses these; the GameMode's own fields exist on the
	// server only.
	UFUNCTION(BlueprintPure, Category = "QR|Time")
	double GetWorldClockSeconds() const;

	// 0 = dawn, 0.25 = noon, 0.5 = sunset, 0.75 = midnight.
	UFUNCTION(BlueprintPure, Category = "QR|Time")
	float GetDayProgress() const;

	UFUNCTION(BlueprintPure, Category = "QR|Time")
	int32 GetDayNumber() const;

	UFUNCTION(BlueprintPure, Category = "QR|Time")
	bool IsNight() const;

	// Server: called by the GameMode after it moves its clock. Sends a new
	// start point only when the clients' prediction has drifted (or
	// bForce: a load, a new session).
	void ServerSyncClock(double ActualWorldSeconds, float DayLengthSeconds, bool bForce);

	// Server: called once the worldgen grid exists (and again when a load
	// regenerates it).
	void ServerPublishWorldGen(int32 Seed, float MapSizeKm, float CellMeters, int32 Version);

	// Server: true once the loading-screen world build has finished.
	// Clients keep their loading screen up until it arrives.
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "QR|World")
	bool bWorldReady = false;

	void ServerSetWorldReady(bool bReady);

	const FQRWorldGenNet& GetWorldGenNet() const { return WorldGenNet; }

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	UPROPERTY(Replicated)
	FQRClockSync ClockSync;

	UPROPERTY(ReplicatedUsing = OnRep_WorldGenNet)
	FQRWorldGenNet WorldGenNet;

	UFUNCTION()
	void OnRep_WorldGenNet();
};
