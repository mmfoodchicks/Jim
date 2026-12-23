#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Engine/TimerHandle.h"
#include "QRLandDangers.generated.h"

class AQRCharacter;
class UParticleSystemComponent;
struct FQRDangers;
namespace QRLand { enum class EPull : unsigned char; struct FVent; }

/**
 * Country that is dangerous by itself (QRLandRules.h): steam vents in the
 * vent country and round every Thermal Vent Field, cold between the ice, bad
 * air at the bottom of a Flooded Sinkhole, iron ground that pulls the map off.
 *
 * Runs on every machine and sends nothing: where a vent is and when it blows
 * follows from the spot and the shared clock. Each machine shows the vents
 * near its own player; only the host's copy hurts anybody. Colonists know
 * where not to walk and are left alone.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRLandDangers : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	// Cold and air at Here, before clothing (host and guests).
	static FQRDangers At(const UWorld* World, const FVector& Here);
	// How far the ground here fools a needle, a map and a red dot. A magnetic
	// storm does it everywhere.
	static QRLand::EPull Pull(const UObject* Context, const FVector& Here);
	// Seconds that are the same on every machine.
	static double Clock(const UWorld* World);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	struct FShown
	{
		TWeakObjectPtr<UParticleSystemComponent> Plume;
		FVector Ground = FVector::ZeroVector;
		double LastNear = 0.0;
		bool bCapped = false;     // somebody built over it
		unsigned char Phase = 0;
	};

	void Look();
	void Gather(const FVector& Round, double ReachM, TArray<QRLand::FVent>& Out);
	bool FindGround(const QRLand::FVent& Vent, double NearZ, FVector& Out, bool& bCapped) const;
	void Scald(AQRCharacter& Person, double Now);
	void Show(double Now);

	TArray<FVector2D> Fields;     // every Thermal Vent Field, metres
	int32 FieldsFrom = -1;        // of how many places
	TMap<uint32, FShown> Shown;   // by vent
	TMap<TWeakObjectPtr<AQRCharacter>, double> Told;
	FTimerHandle Beat;
};
