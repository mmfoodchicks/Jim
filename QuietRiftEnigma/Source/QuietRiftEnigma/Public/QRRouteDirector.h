#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "QRSaveTypes.h"
#include "QRRouteDirector.generated.h"

class AQRDepotActor;
class AQRDragSled;
class AQRGameMode;
class AQRNPCColonist;
class AQRWildlifeBase;
class UQRInventoryComponent;
struct FQRRouteNote;
struct FQRStoreNote;

/**
 * Rounds between two depots. A porter fetches the sled or the animal, loads at
 * the first store, walks to the second, unloads, takes the other goods and
 * walks home. Near a player they do it on foot in plain sight; out of sight
 * the way is a clock, and people and goods are always where the clock says.
 * Robbers and storms can cost load and time. Orders come from the depot's
 * panel through the colony relay. Rules: QRRouteRules.h. On the game mode,
 * made on first use; looked at once a second by the mission director's beat.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRRouteDirector : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRRouteDirector();

	static UQRRouteDirector* Get(const UObject* WorldContext);

	void Look();
	void Restore(const FQRRoutesSaveData& In);
	void Capture(FQRRoutesSaveData& Out) const { Out = Record; }
	// Runs that go on being walked, with at least this many metres one way.
	int32 Standing(double LegM = 0.0) const;

	// "x y takes brings with name", the place in centimetres.
	FString Start(const AQRDepotActor& From, const FString& Spec, bool& bDone);
	FString Stop(const AQRDepotActor& At, int32 Id, bool& bDone);
	void Publish(TArray<FQRRouteNote>& Routes, TArray<FQRStoreNote>& Stores) const;

private:
	// What a round holds while the world is loaded.
	struct FLive
	{
		TWeakObjectPtr<AQRNPCColonist> Who;
		TWeakObjectPtr<AQRDragSled> Sled;
		TWeakObjectPtr<AQRWildlifeBase> Beast;
		bool bShown = true;
		double Since = 0.0;        // of the step, world seconds
		double PauseUntil = 0.0;
		double BestCm = 0.0;       // nearest to the goal so far
		double BestAt = 0.0;
		double Owed = 0.0;         // seconds of a skipped night still to walk
		double Walked = 0.0;       // seconds of this leg
		double Guarded = 0.0;      // of those with a player beside them
		int32 Missing = 0;         // beats without one of the two depots
		FString Line;
	};

	AQRGameMode* Game() const;
	AQRDepotActor* DepotAt(const FVector& At) const;
	AQRNPCColonist* PersonFor(FQRRouteSaveData& Row, bool bLeaving);
	bool Think(FQRRouteSaveData& Row, FLive& Now, double Seconds);   // false = done with
	void AtHome(FQRRouteSaveData& Row, FLive& Now, AQRDepotActor& Home, AQRDepotActor& There);
	void FetchSled(FQRRouteSaveData& Row, FLive& Now, AQRNPCColonist& Who, AQRDepotActor& Home);
	void Travel(FQRRouteSaveData& Row, FLive& Now, AQRNPCColonist& Who, AQRDepotActor& Home, AQRDepotActor& There, double Seconds);
	void SetOff(FQRRouteSaveData& Row, FLive& Now, AQRNPCColonist& Who, const AQRDepotActor& From, const AQRDepotActor& To);
	void Rebind(FQRRouteSaveData& Row, FLive& Now, AQRNPCColonist& Who);
	void Release(FQRRouteSaveData& Row, FLive& Now);
	void Hide(FLive& Now, AQRNPCColonist& Who);
	void Reveal(FLive& Now, AQRNPCColonist& Who, const FVector& Goal);
	void Robbed(FQRRouteSaveData& Row, FLive& Now, AQRNPCColonist& Who, const FString& Goal);
	void Step(FQRRouteSaveData& Row, FLive& Now, uint8 To);

	AQRDragSled* FreeSled(const FVector& Near, double Cm) const;
	AQRWildlifeBase* FreeBeast(const FVector& Near, double Cm, bool bHarness) const;
	TArray<UQRInventoryComponent*> Holds(const FQRRouteSaveData& Row, const FLive& Now, AQRNPCColonist& Who) const;
	static float LoadShare(const TArray<UQRInventoryComponent*>& Hold, float& OutKg);
	bool Anything(const AQRDepotActor& At, uint8 Kind) const;
	void Fill(const FQRRouteSaveData& Row, const FLive& Now, AQRNPCColonist& Who, const AQRDepotActor& At, uint8 Kind) const;
	float Empty(const FQRRouteSaveData& Row, const FLive& Now, AQRNPCColonist& Who, const AQRDepotActor& At) const;

	FQRRoutesSaveData Record;
	TMap<int32, FLive> Live;
	double LastLook = -1.0;    // game hours
	double NextSlow = 0.0;
	bool bRaid = false;
	bool bSlow = false;
};
