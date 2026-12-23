#pragma once

#include "CoreMinimal.h"
#include "QRWeatherRules.h"

class UQRWeatherComponent;

// The weather as the rest of the game asks about it. The numbers are in
// QRWeatherRules.h, the state on UQRWeatherComponent (game state, replicated),
// so every machine gets the same answer.
namespace QRSky
{
	const UQRWeatherComponent* Over(const UObject* Context);
	QRWeather::ESky Now(const UObject* Context, float& OutStrength);

	// 0 open sky, a half under trees, 1 under a roof: finished frame pieces,
	// field shelters, wrecks, caves.
	float Cover(const UWorld* World, const FVector& Here, const AActor* Ignore = nullptr);
	// 1 on hot ground or beside a vent field, 0 far from it.
	float Vents(const UWorld* World, const FVector& Here);

	// How far eyes reach now, 0..1.
	float Sight(const UObject* Context);
	// The same for somebody who sees this far on a clear day.
	float SeenCm(const UObject* Context, float Cm);
	// Lit sights and radios are out.
	bool Jams(const UObject* Context);
	float GridLoad(const UObject* Context);
	float WallWear(const UObject* Context);

	// "Heavy acid rain, about 3 hours left." For the Map Board.
	FString Outlook(const UObject* Context);
	// "a light dust storm", "heavy acid rain".
	FString Named(QRWeather::ESky Kind, float Strength);
}
