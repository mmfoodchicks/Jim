#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CheatManager.h"
#include "QRCheatManager.generated.h"

// Debug / QA cheat manager.
// Exec functions are invoked from the UE console (~ key) or via -ExecCmds on the command line.
// None of these compile in shipping builds (wrapped by WITH_EDITOR || !UE_BUILD_SHIPPING).
//
// Usage examples (the console command is the function name):
//   QRGiveItem WPN_SERVICE_PISTOL 1
//   QRSetMorale 90
//   QRForceRaid
//   QRUnlockTech T1_Metalwork
//   QRSetWeather AcidRain 0.8
//   QRDamage 50
//   QRAdvanceTime 12
UCLASS()
class QUIETRIFTENIGMA_API UQRCheatManager : public UCheatManager
{
	GENERATED_BODY()

public:
	// Give ItemId to the local player's inventory (Quantity defaults to 1)
	UFUNCTION(Exec)
	void QRGiveItem(const FString& ItemId, int32 Quantity = 1);

	// Set the colony morale index to Value [0..100]
	UFUNCTION(Exec)
	void QRSetMorale(float Value);

	// The nearest faction camp raids the colony now (march skipped).
	UFUNCTION(Exec)
	void QRForceRaid();

	// Unlock a tech node by ID
	UFUNCTION(Exec)
	void QRUnlockTech(const FString& TechNodeId);

	// Set local player's health to Value (0 kills on the next vitals tick)
	UFUNCTION(Exec)
	void QRSetHealth(float Value);

	// Hit the local player for Amount through the real damage path
	// (armour, shield filter, hit sound, death): QRDamage 50
	UFUNCTION(Exec)
	void QRDamage(float Amount);

	// Skip the world clock forward: QRAdvanceTime 6 (game hours)
	UFUNCTION(Exec)
	void QRAdvanceTime(float GameHours);

	// Remove all active injuries from the local player
	UFUNCTION(Exec)
	void QRKillAllInjuries();

	// Trigger a weather event: QRSetWeather AcidRain [Intensity=0.5] [DurationHours=4]
	UFUNCTION(Exec)
	void QRSetWeather(const FString& WeatherType, float Intensity = 0.5f, float DurationHours = 4.0f);

	// Clear any active weather event
	UFUNCTION(Exec)
	void QRClearWeather();

	// Put animals 20 m in front of you, elites too:
	//   QRSpawnAnimal PRD_VANE_RIPPERS_GALEPACK 8
	// A name it does not know lists the ones it does.
	UFUNCTION(Exec)
	void QRSpawnAnimal(const FString& SpeciesId, int32 Count = 1);

	// What draws hunters to the camp, in numbers. QRPredators 60 sets the
	// pressure; QRPredatorVisit sends a pack now (best at night).
	UFUNCTION(Exec)
	void QRPredators(float Pressure = -1.0f);
	UFUNCTION(Exec)
	void QRPredatorVisit();

	// Remnant sites. Go: before the way into site 1 to 4 (1 = the Still Choir,
	// 2 = the Cinderjaw Engine). Wake: puts the nearest site into a state,
	// 0 asleep, 1 warm, 2 awake, 3 overclocked, 4 dead.
	UFUNCTION(Exec)
	void QRRemnantGo(int32 Site = 1);
	UFUNCTION(Exec)
	void QRRemnantWake(int32 State = 2);
	// Who holds the nearest site: 0 nobody, 1 a garrison of the capital,
	// 2 cleared, 3 a relay of ours, 4 taken back, 5 burned out
	UFUNCTION(Exec)
	void QRRemnantHold(int32 Hold = 3);
	// Whoever would come for the nearest site comes now
	UFUNCTION(Exec)
	void QRRemnantParty();
	// So many leads to the capital (0 = none): 3 draw the search area, 12 make
	// it as small as it gets. Survival worlds only
	UFUNCTION(Exec)
	void QRObscura(int32 Leads = 3);
	// Where the notes lie, and which were read. Row >= 0: stand beside that one.
	UFUNCTION(Exec)
	void QRPapers(int32 Row = -1);
	// The last undertaking of the Root Cause ending: the story moves on to it,
	// and the three nearest sites are ready for it. 1 understand, 2 provoke,
	// 3 quiet. Again while it runs: only the last minutes are left. Survival
	// worlds only, and there is no way back
	UFUNCTION(Exec)
	void QRRootCause(int32 Way = 1);

	// Print a summary of the local player's current vitals to the screen and log
	UFUNCTION(Exec)
	void QRPrintVitals();
};
