#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "QRSaveTypes.h"
#include "QRCaptiveDirector.generated.h"

class AQRCaptive;
class AQRCharacter;
class AQRFactionCamp;
class AQRGameMode;
class UQRRaidPartyAI;

/**
 * People who gave up and people who were locked up: the host's list of them,
 * their bodies while a player is near, and what the colony does with them.
 * A beaten raider, guard, commander or leader can be sent home, brought in,
 * asked and, after some days at our table, won over. Director Imrie can be
 * held or give his word. Whoever was locked up comes home with whoever opened
 * the door, and joins. Rules: QRCaptiveRules.h. On the game mode, made on
 * first use; looked at once a second by the mission director's beat.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRCaptiveDirector : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRCaptiveDirector();

	UPROPERTY() FQRCaptivesSaveData Record;

	static UQRCaptiveDirector* Get(const UObject* WorldContext);

	void Look();
	void Restore(const FQRCaptivesSaveData& In);
	void Capture(FQRCaptivesSaveData& Out) const { Out = Record; }

	// Somebody badly hurt thinks about it. True = they gave up, and the body
	// that asked is gone.
	bool GivesUp(UQRRaidPartyAI& Fighter);
	// So many people were locked up here and the door is open now.
	void SetFree(const FVector& Where, int32 Many, uint32 Seed);

	// A player's word, from the parley panel (QRCaptive::Ask).
	FString Answer(AQRCharacter* Player, AQRCaptive* To, int32 Action, bool& bDone);
	void Died(AQRCaptive& Body, AQRCharacter* By);

	// Prisoners in our camp: they eat with us.
	int32 HeldNow() const;
	static int32 HeldBy(const UObject* WorldContext);
	// Leads to the capital that came from prisoners, for the story's list.
	static int32 LeadsFrom(const UObject* WorldContext);

private:
	AQRGameMode* Game() const;
	AQRFactionCamp* CampOf(const FQRCaptiveSaveData& Row) const;
	FQRCaptiveSaveData* RowOf(const FGuid& Id);
	AQRCaptive* BodyOf(const FGuid& Id) const;
	AQRCaptive* Embody(FQRCaptiveSaveData& Row, float Yaw);
	void Show(const FQRCaptiveSaveData& Row, AQRCaptive& Body) const;
	void DayPasses(int32 Days);
	void SendHome(FQRCaptiveSaveData& Row, bool bWeSaidSo);
	void Join(FQRCaptiveSaveData& Row);
	void Stop(FQRCaptiveSaveData& Row, bool bHome);
	FString Ask(FQRCaptiveSaveData& Row);
	void Remove(const FGuid& Id);
	bool AtHome(const FVector& At) const;
	void Tell(const FString& Line) const;
	void Mercy(int32 Points) const;

	TArray<TWeakObjectPtr<AQRCaptive>> Bodies;
	TMap<FGuid, float> Waited;           // seconds of silence, or alone on the way
	int32 LastDay = -1;
};
