#include "QRSaveGameSystem.h"
#include "Kismet/GameplayStatics.h"
#include "Async/Async.h"

namespace QRSaveSlots
{
	// The slot file is written in place, so a write cut short would
	// destroy the only save. Every save goes to the backup first and the
	// main file second: whichever write is interrupted, the other file is
	// complete. Loading reads the main file and falls back to the backup.
	FString BackupName(const FString& SlotName) { return SlotName + TEXT("_bak"); }
	bool IsBackupName(const FString& SlotName) { return SlotName.EndsWith(TEXT("_bak")); }

	bool WriteWithBackup(const TArray<uint8>& Bytes, const FString& SlotName, int32 UserIndex, bool bKeepBackup = false)
	{
		const bool bBackupOk = (bKeepBackup && UGameplayStatics::DoesSaveGameExist(BackupName(SlotName), UserIndex))
			|| UGameplayStatics::SaveDataToSlot(Bytes, BackupName(SlotName), UserIndex);
		const bool bMainOk   = UGameplayStatics::SaveDataToSlot(Bytes, SlotName, UserIndex);
		if (!bBackupOk)
		{
			UE_LOG(LogTemp, Warning, TEXT("[QRSave] backup of slot '%s' was not written"), *SlotName);
		}
		return bMainOk;
	}
}

bool UQRSaveGame::IsWhole() const
{
	// Saves from before the mark (v1 to v15) have to be taken as they are.
	return EndMark == Whole || (GameData.SaveVersion >= 1 && GameData.SaveVersion < 16);
}

void UQRSaveGameSystem::MigrateToCurrentVersion(FQRGameSaveData& Data)
{
	if (Data.SaveVersion < 1)
	{
		// v0 → v1: FoodOriginClass, PackageIntegrity, bIsBulkItem added to FQRItemSaveData;
		// FQRWeaponSaveData, FQRLeaderSaveData, and HandsSlotState added to higher structs.
		// Struct defaults already cover every new field — no data patching needed.
		Data.SaveVersion = 1;
	}
	if (Data.SaveVersion < 2)
	{
		// v1 → v2: grid placement + EquippedSlot on FQRItemSaveData; armour/
		// offhand/hand entries folded into Items; ActiveInjuries, Oxygen,
		// CoreTemperature on FQRSurvivorSaveData; ResearchData actually
		// populated. Struct defaults cover the new fields, and
		// FQRSaveSnapshot::ApplyInventory falls back to the legacy
		// HandSlot/bHasHandSlot mirror when no EquippedSlot entries exist —
		// no data patching needed.
		Data.SaveVersion = 2;
	}
	if (Data.SaveVersion < 3)
	{
		// v2 → v3: ColonistRole on FQRNPCSaveData; HotbarSlotItemIds +
		// HotbarActiveSlot on FQRGameSaveData. Struct defaults cover both
		// (role Unassigned, hotbar empty) — no data patching needed.
		Data.SaveVersion = 3;
	}
	if (Data.SaveVersion < 4)
	{
		// v3 → v4: WorldItems (ground items with durability / spoil) and
		// WorldMapSizeKm / WorldCellSizeMeters. Defaults: no ground items
		// (a v3 world simply has none restored) and 0 = "use the game
		// mode's bootstrap size" -- no data patching needed.
		Data.SaveVersion = 4;
	}
	if (Data.SaveVersion < 5)
	{
		// v4 → v5: FactionCamps (camp strategy sims). Empty = the camps
		// keep their fresh defaults, which is what v4 loads did anyway.
		Data.SaveVersion = 5;
	}
	if (Data.SaveVersion < 6)
	{
		// v5 → v6: per-piece state on ColonyBuildables (depot contents,
		// farm plot crop), the colony leader in LeaderStates, and
		// bColonyInfraSeeded. All default cleanly: no crop, a fresh
		// leader, and false = the loader adds the starter depot / plots /
		// rack to the older village once.
		Data.SaveVersion = 6;
	}
	if (Data.SaveVersion < 7)
	{
		// v6 → v7: WorldGenVersion and RemnantLastStudyHours. Both
		// default cleanly: 0 = the legacy worldgen these saves were made
		// with (the GameMode regenerates that exact world), and no study
		// cooldowns.
		Data.SaveVersion = 7;
	}
	if (Data.SaveVersion < 8)
	{
		// v7 → v8 (slice 6, crafting + research): KnownReferenceIds on
		// ResearchData, bSupplyPaid on each tech-node runtime,
		// bStarterWorkbenchSeeded, bench craft queues in piece state and
		// mission target/quantity. All default cleanly: no references
		// learned, supply unpaid, false = the loader adds the starter Camp
		// Workbench once, empty queues, and missions fall back to their
		// template targets. Old TechNodeStates are merged onto the table-
		// built tree by UQRResearchComponent::RestoreNodeStates.
		Data.SaveVersion = 8;
	}
	if (Data.SaveVersion < 9)
	{
		// v8 → v9 (water + survival ammo): LiquidML / bLiquidSafe /
		// LoadedRounds on FQRItemSaveData default to empty, unsafe and
		// never loaded. bCreativeMode is patched to TRUE: every older save
		// was played with free ammo and the creative browser, so it stays
		// a creative game rather than turning into survival with whatever
		// ammo it happens to hold (F10-10).
		Data.bCreativeMode = true;
		Data.SaveVersion = 9;
	}
	if (Data.SaveVersion < 10)
	{
		// v9 → v10 (villager talk + recruit): bRecruited / Rapport /
		// SurvivorNeed / bNeedMet on FQRNPCSaveData. Struct defaults make
		// every older colonist a recruited member with its need re-picked
		// from its name -- exactly what they were before.
		for (FQRNPCSaveData& N : Data.NPCActors)
		{
			N.bRecruited = true;
		}
		Data.SaveVersion = 10;
	}
	if (Data.SaveVersion < 11)
	{
		// Before career records, the only evidence of a craft is the saved job.
		// Do not invent promotions or refunds. Preserve v10 cabin pivots and doors.
		for (auto& Person : Data.NPCActors)
			if (Person.ColonistRole>0 && Person.ColonistRole<static_cast<uint8>(EQRNPCRole::Leader))
				Person.Career.Specialty=static_cast<EQRNPCRole>(Person.ColonistRole);
		Data.SaveVersion=11;
	}
	if (Data.SaveVersion < 12)
	{
		for (auto& Piece : Data.ColonyBuildables)
		{
			Piece.WallProgress=1.f;
			Piece.ExposureHours=0.f;
			if (Piece.bFramed) Piece.Health=1.f;
		}
		Data.SaveVersion=12;
	}
	if (Data.SaveVersion < 13)
	{
		Data.WorkOrders=FQRWorkOrders{};
		Data.SaveVersion=13;
	}
	if (Data.SaveVersion < 14)
	{
		// v13 → v14: saved NPC looks. A None preset makes each survivor
		// pick the look their name gives them, which is what a new game
		// would have given them too.
		Data.SaveVersion = 14;
	}
	if (Data.SaveVersion < 15)
	{
		// v14 → v15: HotbarSlotGuids. Empty on older saves, so the hotbar
		// restore falls back to matching each slot by item id.
		Data.HotbarSlotGuids.Reset();
		Data.SaveVersion = 15;
	}
	if (Data.SaveVersion < 16)
	{
		// v15 → v16: the colony batch. Each colonist's own morale (negative =
		// rejoin at the colony average, which is what older saves did).
		for (FQRNPCSaveData& Person : Data.NPCActors) Person.Morale = -1.0f;
		// Missions already on the board start their expiry clock at load.
		Data.DirectorMissionAgeHours.Reset();
		// No camp had lost its leader before v16 (nothing could kill one).
		for (FQRCampSaveData& Camp : Data.FactionCamps) Camp.bLeaderDead = false;
		// Farm beds carried no contamination state and farmers no hand
		// score: every bed and farmer starts clean, as they effectively were.
		Data.PlotHygiene.Reset();
		Data.Directives.Reset();
		for (FQRNPCSaveData& Person : Data.NPCActors) { Person.CropContam = 0.0f; Person.WashHours = 0.0f; }
		// The working day (Career.Tiredness .. HuntHours) loads at its
		// defaults: everybody starts rested and nobody is out hunting.
		// Nobody is thinking of leaving either. Who chose a job was not
		// written down: take it that a player did, so no head of department
		// moves anybody in an older game until the player lets them.
		for (FQRNPCSaveData& Person : Data.NPCActors) Person.Career.bJobFixed = Person.bRecruited;
		// Weapon attachments and a bow's arrow type (FQRItemSaveData::
		// FittedParts) load empty: no older gun had anything fitted.
		// Co-op guests were never saved before v16: they start fresh.
		Data.GuestPlayers.Reset();
		// Remnant sites woke with research before v16 and nothing could be
		// taken from them: all of them start asleep and whole.
		Data.Remnants.Reset();
		// Weapon racks used to hand out kits from nowhere. They hold real
		// ones now; an older rack keeps the two a new camp starts with.
		for (FQRBuildableSaveData& Piece : Data.ColonyBuildables)
		{
			if (Piece.PieceId != TEXT("PLACE_EMERGENCY_WEAPON_RACK") || !Piece.StoredItems.IsEmpty()) continue;
			FQRItemSaveData& Kits = Piece.StoredItems.AddDefaulted_GetRef();
			Kits.ItemId   = TEXT("KIT_MILITIA_BASIC");
			Kits.Quantity = 2;
		}
		Data.SaveVersion = 16;
	}
}

UQRSaveGame* UQRSaveGameSystem::MakeSaveObject(const FQRGameSaveData& DataToSave, const FString& SlotName) const
{
	UQRSaveGame* SaveObj = Cast<UQRSaveGame>(UGameplayStatics::CreateSaveGameObject(UQRSaveGame::StaticClass()));
	if (!SaveObj) return nullptr;
	SaveObj->GameData = DataToSave;
	SaveObj->GameData.SaveVersion    = QRCurrentSaveVersion;
	SaveObj->GameData.SaveSlotName   = SlotName;
	SaveObj->GameData.SaveTimestamp  = FDateTime::Now();
	SaveObj->EndMark = UQRSaveGame::Whole;
	return SaveObj;
}

void UQRSaveGameSystem::WaitForPendingWrite()
{
	if (PendingWrite.IsValid())
	{
		PendingWrite.Wait();
		PendingWrite.Reset();
	}
}

void UQRSaveGameSystem::SaveGame(const FQRGameSaveData& DataToSave, const FString& SlotName, int32 UserIndex, bool bKeepBackup)
{
	UQRSaveGame* SaveObj = MakeSaveObject(DataToSave, SlotName);
	if (!SaveObj) { OnSaveComplete.Broadcast(false); return; }

	// Serialise now (game thread), write on a worker. Same split as the
	// engine's AsyncSaveGameToSlot, but we keep the future so a shutdown
	// save or a New Game delete can wait for this write instead of racing
	// it (the engine version gave no way to wait).
	TArray<uint8> Bytes;
	if (!UGameplayStatics::SaveGameToMemory(SaveObj, Bytes))
	{
		OnSaveComplete.Broadcast(false);
		return;
	}

	WaitForPendingWrite();   // one writer at a time

	TWeakObjectPtr<UQRSaveGameSystem> WeakThis(this);
	PendingWrite = Async(EAsyncExecution::ThreadPool,
		[Bytes = MoveTemp(Bytes), SlotName, UserIndex, bKeepBackup, WeakThis]() -> bool
		{
			const bool bOk = QRSaveSlots::WriteWithBackup(Bytes, SlotName, UserIndex, bKeepBackup);
			AsyncTask(ENamedThreads::GameThread, [WeakThis, SlotName, UserIndex, bOk]()
			{
				if (UQRSaveGameSystem* Self = WeakThis.Get())
				{
					Self->OnSaveToSlotComplete(SlotName, UserIndex, bOk);
				}
			});
			return bOk;
		});
}

bool UQRSaveGameSystem::SaveGameBlocking(const FQRGameSaveData& DataToSave, const FString& SlotName, int32 UserIndex)
{
	UQRSaveGame* SaveObj = MakeSaveObject(DataToSave, SlotName);
	if (!SaveObj) { OnSaveComplete.Broadcast(false); return false; }

	WaitForPendingWrite();   // never two writers on the slot file
	TArray<uint8> Bytes;
	const bool bOk = UGameplayStatics::SaveGameToMemory(SaveObj, Bytes)
		&& QRSaveSlots::WriteWithBackup(Bytes, SlotName, UserIndex);
	OnSaveComplete.Broadcast(bOk);
	return bOk;
}

void UQRSaveGameSystem::LoadGame(const FString& SlotName, int32 UserIndex)
{
	// The main file first; its backup when the main file is missing (and,
	// in OnLoadFromSlotComplete, when it is there but cannot be read).
	FString ReadSlot = SlotName;
	if (!UGameplayStatics::DoesSaveGameExist(ReadSlot, UserIndex))
	{
		ReadSlot = QRSaveSlots::BackupName(SlotName);
		if (!UGameplayStatics::DoesSaveGameExist(ReadSlot, UserIndex))
		{
			OnLoadComplete.Broadcast(false, FQRGameSaveData());
			return;
		}
		UE_LOG(LogTemp, Warning, TEXT("[QRSave] slot '%s' is missing; reading its backup"), *SlotName);
	}

	FAsyncLoadGameFromSlotDelegate Delegate;
	Delegate.BindUObject(this, &UQRSaveGameSystem::OnLoadFromSlotComplete);
	UGameplayStatics::AsyncLoadGameFromSlot(ReadSlot, UserIndex, Delegate);
}

bool UQRSaveGameSystem::DeleteSave(const FString& SlotName, int32 UserIndex)
{
	// A queued autosave landing after the delete would resurrect the old
	// game (Quit to Menu -> New Game).
	WaitForPendingWrite();
	const FString Backup = QRSaveSlots::BackupName(SlotName);
	if (UGameplayStatics::DoesSaveGameExist(Backup, UserIndex)) UGameplayStatics::DeleteGameInSlot(Backup, UserIndex);
	return UGameplayStatics::DeleteGameInSlot(SlotName, UserIndex);
}

bool UQRSaveGameSystem::DoesSaveExist(const FString& SlotName, int32 UserIndex) const
{
	return UGameplayStatics::DoesSaveGameExist(SlotName, UserIndex)
		|| UGameplayStatics::DoesSaveGameExist(QRSaveSlots::BackupName(SlotName), UserIndex);
}

TArray<FString> UQRSaveGameSystem::GetAllSaveSlots() const
{
	// UE doesn't natively enumerate slots without a custom save directory query
	// Typically handled via platform file system or a registry approach
	return TArray<FString>();
}

void UQRSaveGameSystem::OnSaveToSlotComplete(const FString& SlotName, int32 UserIndex, bool bSuccess)
{
	OnSaveComplete.Broadcast(bSuccess);
}

void UQRSaveGameSystem::OnLoadFromSlotComplete(const FString& SlotName, int32 UserIndex, USaveGame* SaveGame)
{
	UQRSaveGame* QRSave = Cast<UQRSaveGame>(SaveGame);
	if (!QRSave || !QRSave->IsWhole())
	{
		// A write cut short (crash, power loss) leaves a file that exists but
		// will not read, or reads only up to the cut. The backup was completed
		// before that write began.
		const FString Backup = QRSaveSlots::BackupName(SlotName);
		if (!QRSaveSlots::IsBackupName(SlotName) && UGameplayStatics::DoesSaveGameExist(Backup, UserIndex))
		{
			UE_LOG(LogTemp, Warning, TEXT("[QRSave] slot '%s' cannot be read; reading its backup"), *SlotName);
			FAsyncLoadGameFromSlotDelegate Delegate;
			Delegate.BindUObject(this, &UQRSaveGameSystem::OnLoadFromSlotComplete);
			UGameplayStatics::AsyncLoadGameFromSlot(Backup, UserIndex, Delegate);
			return;
		}
		OnLoadComplete.Broadcast(false, FQRGameSaveData());
		return;
	}

	MigrateToCurrentVersion(QRSave->GameData);
	OnLoadComplete.Broadcast(true, QRSave->GameData);
}
