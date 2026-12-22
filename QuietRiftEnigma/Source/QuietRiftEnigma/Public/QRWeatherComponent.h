#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "QRTypes.h"
#include "QRWeatherComponent.generated.h"

struct FQRWeatherSaveData;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnWeatherEventStarted, EQRWeatherEvent, EventType, float, Intensity);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWeatherEventEnded, EQRWeatherEvent, EventType);

/**
 * The weather over the whole map. Lives on the game state; the server moves
 * it (AQRGameMode::Tick), every machine reads it.
 *
 * What comes next is settled as soon as the last storm is over, so its signs
 * can be shown beforehand: two game hours ahead in the sky, ten with a wind
 * spire turning on the grid. What a storm does is in QRWeatherRules.h; who
 * asks goes through QRSky. Saved (v16).
 */
UCLASS(ClassGroup=(QuietRift), meta=(BlueprintSpawnableComponent))
class QUIETRIFTENIGMA_API UQRWeatherComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRWeatherComponent();

	// ── Config ───────────────────────────────
	// Game hours between two storms.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather|Config", meta = (ClampMin = "1"))
	float MinIntervalHours = 48.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather|Config", meta = (ClampMin = "1"))
	float MaxIntervalHours = 168.0f;

	// ── Now (replicated) ─────────────────────
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_ActiveWeatherEvent, Category = "Weather")
	EQRWeatherEvent ActiveWeatherEvent = EQRWeatherEvent::None;

	// 0..1.
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Weather")
	float EventIntensity = 0.0f;

	// Matches ActiveWeatherEvent, for tag queries.
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Weather")
	FGameplayTag ActiveWeatherTag;

	// ── What comes next (replicated) ─────────
	// Settled, but nobody knows it before SignStage says so.
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Weather")
	EQRWeatherEvent NextEvent = EQRWeatherEvent::None;

	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Weather")
	float NextIntensity = 0.0f;

	// QRWeather::ESign: 0 no sign yet, 1 a wind spire feels it, 2 in the sky.
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Weather")
	uint8 SignStage = 0;

	// A wind spire turns on somebody's grid.
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Weather")
	bool bSpireTurns = false;

	// ── Server only ──────────────────────────
	UPROPERTY(BlueprintReadOnly, Category = "Weather")
	float EventRemainingHours = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Weather")
	float HoursUntilNextEvent = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Weather")
	float NextDurationHours = 0.0f;

	// The storm hours inside the last AdvanceByHours. Whoever slept through a
	// storm skipped it on the clock; the beds outside did not.
	struct FPassed
	{
		EQRWeatherEvent Kind = EQRWeatherEvent::None;
		float Strength = 0.0f;
		float Hours = 0.0f;
	};
	const FPassed& GetPassed() const { return Passed; }

	// ── Events ───────────────────────────────
	UPROPERTY(BlueprintAssignable, Category = "Weather|Events")
	FOnWeatherEventStarted OnWeatherEventStarted;

	UPROPERTY(BlueprintAssignable, Category = "Weather|Events")
	FOnWeatherEventEnded OnWeatherEventEnded;

	// ── Interface ────────────────────────────
	// Starts one now, in place of any that is on.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Weather")
	void TriggerWeatherEvent(EQRWeatherEvent EventType, float Intensity = 0.5f, float DurationHours = 4.0f);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Weather")
	void EndWeatherEvent();

	UFUNCTION(BlueprintPure, Category = "Weather")
	bool HasActiveEvent() const { return ActiveWeatherEvent != EQRWeatherEvent::None; }

	// A storm is on, or anybody can see it coming: nobody starts a long walk.
	bool KeepsPeopleIn() const { return HasActiveEvent() || SignStage >= 2; }

	// Degrees on the temperature a body settles at, far from any vents.
	UFUNCTION(BlueprintPure, Category = "Weather")
	float GetTemperatureModifier() const;

	// Game hours, on any machine.
	float HoursLeft() const;
	float HoursToNext() const;

	// Server, with the game hours since the last call.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Weather")
	void AdvanceByHours(float GameHoursElapsed);

	void Capture(FQRWeatherSaveData& Out) const;
	void Restore(const FQRWeatherSaveData& Saved);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

private:
	FGameplayTag EventTypeToTag(EQRWeatherEvent Event) const;
	void Begin(EQRWeatherEvent EventType, float Intensity, float DurationHours);
	void PlanNext();
	void ReadSigns(float GameHoursElapsed);
	void Stamp();
	float HourNow() const;

	// World hours at which the storm that is on ends, or the next one starts:
	// constant while they run down, so a guest can count for itself.
	UPROPERTY(Replicated) float EndsAtHour = 0.0f;
	UPROPERTY(Replicated) float NextAtHour = 0.0f;

	EQRWeatherEvent LastEvent = EQRWeatherEvent::None;
	FPassed Passed;
	float SpireLook = 0.0f;

	UFUNCTION()
	void OnRep_ActiveWeatherEvent();
	EQRWeatherEvent HeardEvent = EQRWeatherEvent::None;
};
