#pragma once

#include "CoreMinimal.h"
#include "QRAirRules.h"
#include "Components/ActorComponent.h"
#include "QRExposureComponent.generated.h"

namespace QRHazard { struct FGear; }

// How much of each danger there is around somebody. 1 = as strong as in a
// locked wreck room (QRHazardRules.h has what that costs per second).
struct FQRDangers
{
	float Air = 0.0f;     // foul or missing: breath runs out
	float Taint = 0.0f;   // contamination: gathers until it makes you ill
	float Cold = 0.0f;
	float Rad = 0.0f;

	bool Any() const { return Air > 0.0f || Taint > 0.0f || Cold > 0.0f || Rad > 0.0f; }
};

/**
 * Bad air, contamination, cold and radiation on one player.
 *
 * Whatever is dangerous (an open wreck room, the weather) says so again and
 * again with Feel(). When nothing says it any more, it is over: there is no
 * switch that could be left on. Clothing is counted here, once, for all of
 * them. Server only; what it costs shows in oxygen, health and injuries,
 * which replicate as they always did.
 */
UCLASS(ClassGroup = (QuietRift), meta = (BlueprintSpawnableComponent))
class QUIETRIFTENIGMA_API UQRExposureComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRExposureComponent();

	// Holds for Seconds unless it is said again before that. Two sources of
	// the same danger do not add up, the stronger one counts. From: what the
	// person is told to get away from when it is the air.
	void Feel(const FQRDangers& What, float Seconds = 0.75f, QRAir::EFrom From = QRAir::EFrom::Room);

	// Authority, once a second: what is said to somebody whose breath goes, and
	// when it comes back (QRAirRules.h). bRim: it is the land itself, not a
	// room or the weather.
	void MindTheAir(bool bRim);

	// Oxygen per second lost to foul air right now, the respirator counted.
	float AirDrain() const;

	bool HasWarmClothes() const;

	// 0..100. Fades by itself.
	float GetDose() const { return Dose; }

	// A respirator in bad air uses up its filter; says so when it runs low.
	void WearFilter(float Seconds);

	// A new life starts clean.
	void Reset();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	FQRDangers Now() const;
	QRHazard::FGear Gear(bool bAskForWarmth) const;
	void Warn(int32 Kind, const TCHAR* Text);

	// By kind: air, contamination, cold, radiation.
	float Strength[4] = {};
	double Until[4] = {};
	double Warned[4] = {-1000.0, -1000.0, -1000.0, -1000.0};
	float Dose = 0.0f;
	QRAir::EFrom AirFrom = QRAir::EFrom::Room;
	QRAir::FTold AirTold;
};
