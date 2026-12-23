#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "QRCampPerson.h"
#include "QRCampPeople.generated.h"

class AQRCharacter;
class AQRFactionCamp;
class UQRPostGuardAI;
struct FQRCampSaveData;

/**
 * The people at another camp while a player is near: guards on their round,
 * a few who are just about, and the one who leads them. The numbers are the
 * camp's own (UQRCampSimComponent); whoever dies here is gone from them, and
 * a camp whose fighters have had enough is given up. At the capital's
 * garrison the leader is Director Imrie himself.
 *
 * Host only, half a second between two looks, one body at a time. Rules and
 * numbers: QRCampHomeRules.h.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRCampPeople : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRCampPeople();

	// From one of them: hurt by a player, or dead (Killer null = not ours).
	void Hurt(AQRCampPerson& Who, AQRCharacter* By);
	void Lost(AQRCampPerson& Who, AQRCharacter* Killer);

	// A shot or a loud blow by somebody: whoever is hostile comes out.
	static void Heard(UWorld* World, AActor* By, const FVector& At, float RadiusCm);
	// One of theirs who is not among these was attacked in front of them.
	void Shout(AQRCharacter* By, const FVector& From) { Provoke(); RaiseAlarm(By, From); }

	// Put the gun down: gone from the camp. A leader's fate is still open.
	void PutDown(AQRCampPerson& Who);
	// The one who leads them has asked for quiet, for so long.
	void HoldFire(float Seconds);

	// They were attacked: for a while nobody of ours is welcome.
	void Provoke();
	bool IsProvoked() const { return ProvokedHours > 0.0f; }
	bool IsHostile() const;
	// A fight is on here.
	bool OnAlarm() const { return bAlarm; }

	// How many a player would have to get past, those still inside among them.
	int32 FightersLeft() const;

	// Host, from the camp's clock and the save.
	void PassHours(float Hours);
	void Capture(FQRCampSaveData& Out) const;
	void Restore(const FQRCampSaveData& In);

	// Nobody is left standing about: a load, or the camp is taken away.
	void PutAway();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	AQRFactionCamp* Camp() const;
	void Tidy();
	void SendOut(double Near);
	AQRCampPerson* Spawn(AQRCampPerson::EPart Part, int32 Number, const FVector& Spot, float Yaw);
	void Arm(AQRCampPerson& Who, const FVector& Post, float RoundCm, int32 Many);
	void RaiseAlarm(AQRCharacter* By, const FVector& From);
	void CallIn(AQRCampPerson& Who);
	void RunOff(AQRCampPerson& Who);
	void GiveUp();
	bool Speak(const char* Words, const FVector& From) const;
	bool IsConcordat() const;
	bool LeaderUp() const;
	float EdgeCm() const;
	FVector Ground(const FVector& At) const;
	bool Night() const;

	TArray<TWeakObjectPtr<AQRCampPerson>> People;
	TWeakObjectPtr<AQRCampPerson> Leader;
	TWeakObjectPtr<AQRCharacter> Foe;

	bool bAlarm = false;
	bool bFresh = true;          // nobody has been sent out since a player came near
	double QuietSince = 0.0;
	double HoldUntil = 0.0;       // they hold their fire, by world time
	double NextOut = 0.0;
	int32 FightStart = 0;         // fighters and leader when it began
	int32 Told = 0;               // what Imrie has said already, a bit each
	int32 Serial = 0;             // the next one's face
	float ProvokedHours = 0.0f;   // saved
};
