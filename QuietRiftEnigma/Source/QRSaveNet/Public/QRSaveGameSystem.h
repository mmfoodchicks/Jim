#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Async/Future.h"
#include "QRSaveTypes.h"
#include "QRSaveShelf.h"
#include "QRSaveGameSystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSaveComplete, bool, bSuccess);

// FQRGameSaveData is not BlueprintType (TMap<uint8,...> + nested non-BP structs), so
// FOnLoadComplete is a regular C++ multicast delegate — not BlueprintAssignable.
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnLoadComplete, bool /*bSuccess*/, const FQRGameSaveData& /*SaveData*/);

// UE SaveGame object that wraps the full game state
UCLASS()
class QRSAVENET_API UQRSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	FQRGameSaveData GameData;

	UPROPERTY()
	FString SaveVersion = TEXT("1.0.0");

	// Written last (keep it the last property). A file cut short still reads,
	// with everything after the cut at its default, so without this a half
	// world would pass for a whole one and overwrite its own backup.
	UPROPERTY()
	int32 EndMark = 0;
	static constexpr int32 Whole = 0x51524F4B;
	bool IsWhole() const;
};

// Current save layout version — bump this whenever FQRGameSaveData or its nested structs change.
// MigrateToCurrentVersion() must handle every intermediate step.
static constexpr int32 QRCurrentSaveVersion = 16;

// One save on the disk that can be loaded, as the list in the main menu shows it.
struct FQRSaveCard
{
	FString Slot;              // what LoadGame takes
	bool bAuto = false;        // one of the eight autosaves; false = the quick save or its backup
	QRShelf::FLabel Label;     // Turn 0 = from before the labels; Hour below 0 = not known
};

// Which save is in which autosave file. Touched only by whoever writes, one at a time.
struct FQRSaveTurns
{
	bool bKnown = false;
	int32 Last = 0;
	std::vector<int> Autos;
};

// Singleton-accessible save/load coordinator
UCLASS(BlueprintType, Blueprintable)
class QRSAVENET_API UQRSaveGameSystem : public UObject
{
	GENERATED_BODY()

public:
	// ── Events ───────────────────────────────
	UPROPERTY(BlueprintAssignable, Category = "Save")
	FOnSaveComplete OnSaveComplete;

	// Bound from C++ only — see comment on FOnLoadComplete declaration above.
	FOnLoadComplete OnLoadComplete;

	// ── Interface ────────────────────────────
	// C++ only: FQRGameSaveData isn't a BlueprintType.
	// Serialises on the game thread, writes the file on a worker thread.
	// Only one write is ever in flight: a new save waits for the previous
	// write first, so two writers never touch the slot file at once.
	// This is the quick save: its own file and its own backup.
	void SaveGame(const FQRGameSaveData& DataToSave, const FString& SlotName, int32 UserIndex = 0);

	// The same into the next of the eight autosave files of this slot, which
	// writes over the oldest. The quick save is not touched.
	void Autosave(const FQRGameSaveData& DataToSave, const FString& SlotName, int32 UserIndex = 0);

	// Shutdown path (quit, level travel, PIE stop): waits for any in-
	// flight write, then writes synchronously, so the file is on disk
	// before the process can exit. Returns success.
	bool SaveGameBlocking(const FQRGameSaveData& DataToSave, const FString& SlotName, int32 UserIndex = 0);

	// Block until the in-flight async write (if any) has hit the disk.
	// Call before deleting or overwriting the slot from another path.
	void WaitForPendingWrite();

	// This one file (FQRSaveCard::Slot), or its backup if it has one.
	UFUNCTION(BlueprintCallable, Category = "Save")
	void LoadGame(const FString& SlotName, int32 UserIndex = 0);

	// The newest whole one of the quick save and the eight autosaves. A file
	// that cannot be read is passed over.
	void LoadNewest(const FString& SlotName, int32 UserIndex = 0);

	// Is there any file at all? Quick: opens none of them.
	static bool HasAnySave(const FString& SlotName, int32 UserIndex = 0);

	// Every save that can be loaded, newest first, and how many files cannot.
	// Reads on a worker, answers on the game thread.
	static void ReadShelf(const FString& SlotName, int32 UserIndex, TFunction<void(const TArray<FQRSaveCard>&, int32)> Done);

	UFUNCTION(BlueprintCallable, Category = "Save")
	bool DeleteSave(const FString& SlotName, int32 UserIndex = 0);

	// Apply any pending format migrations to Data so it matches QRCurrentSaveVersion.
	// Called automatically on every load; safe to call on already-current saves.
	static void MigrateToCurrentVersion(FQRGameSaveData& Data);

	// ── Async Callbacks ──────────────────────
private:
	// Builds the UQRSaveGame wrapper with version / slot / timestamp.
	class UQRSaveGame* MakeSaveObject(const FQRGameSaveData& DataToSave, const FString& SlotName) const;

	void Queue(const FQRGameSaveData& DataToSave, const FString& SlotName, int32 UserIndex, bool bAuto);

	// The in-flight worker-thread write (invalid when none).
	TFuture<bool> PendingWrite;
	TSharedRef<FQRSaveTurns, ESPMode::ThreadSafe> Turns = MakeShared<FQRSaveTurns, ESPMode::ThreadSafe>();

	// Files still to try, best first.
	TArray<FString> ToTry;
	void TryNext(int32 UserIndex);

	void OnSaveToSlotComplete(const FString& SlotName, int32 UserIndex, bool bSuccess);
	void OnLoadFromSlotComplete(const FString& SlotName, int32 UserIndex, USaveGame* SaveGame);
};
