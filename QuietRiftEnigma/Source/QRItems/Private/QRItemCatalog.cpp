#include "QRItemCatalog.h"
#include "QRItemDefinition.h"
#include "QRFoodRules.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Engine/StaticMesh.h"
#include "GameplayTagContainer.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"

namespace QRItemCatalogImpl
{
	// ── Built-in primitive tier ─────────────────────────────────────
	// The survival bootstrap (GDD "T1 Primitive: wood, fiber rope, stone,
	// flint, bone -- unlocked by basic survival"). Weights follow the
	// encyclopedia item table (Stone 1.2 kg, Flint shard 0.2 kg).
	static TMap<FName, FQRItemSpec>& Builtins()
	{
		static TMap<FName, FQRItemSpec> Table = []()
		{
			TMap<FName, FQRItemSpec> T;
			auto Add = [&T](const TCHAR* Id, const TCHAR* Name, const TCHAR* Desc, EQRItemCategory Cat,
				float Mass, int32 Stack, float Dur, const TCHAR* Tool, const TCHAR* Depot,
				int32 W = 1, int32 H = 1, bool bTwoHanded = false)
			{
				FQRItemSpec S;
				S.Id = FName(Id); S.Name = Name; S.Description = Desc; S.Category = Cat;
				S.MassKg = Mass; S.MaxStack = Stack; S.MaxDurability = Dur;
				S.ToolTag = Tool ? Tool : TEXT(""); S.DepotTag = Depot ? Depot : TEXT("");
				S.GridW = W; S.GridH = H; S.bTwoHanded = bTwoHanded;
				T.Add(S.Id, S);
			};
			using C = EQRItemCategory;
			const TCHAR* Wood  = TEXT("Depot.Category.Wood");
			const TCHAR* Stone = TEXT("Depot.Category.Stone");

			// Ground forage + hand yields.
			Add(TEXT("MAT_BRANCH"), TEXT("Stick"),
				TEXT("A dry, straight branch. Tool handles, kindling and light frames."),
				C::Resource, 0.25f, 30, 0.0f, nullptr, Wood);
			Add(TEXT("MAT_STONE_CHUNK"), TEXT("Stone"),
				TEXT("A fist-sized rock. Hammerstone, tool head, masonry."),
				C::Resource, 1.2f, 20, 0.0f, nullptr, Stone);
			Add(TEXT("MAT_SPARKSTONE_SHARD"), TEXT("Sparkstone Shard"),
				TEXT("A glass-hard chip that throws sparks when struck; Earth would call it flint. Knaps to a razor edge."),
				C::Resource, 0.2f, 50, 0.0f, nullptr, Stone);
			Add(TEXT("MAT_FIBER_BUNDLE"), TEXT("Fiber Bundle"),
				TEXT("Tough plant fiber, stripped and bundled. Twist it into cordage."),
				C::Resource, 0.1f, 40, 0.0f, nullptr, nullptr);
			Add(TEXT("MAT_BINDING_ROPE"), TEXT("Binding Rope"),
				TEXT("Plied plant-fiber cord. Lashes tool heads, frames and bundles."),
				C::Resource, 0.15f, 20, 0.0f, nullptr, nullptr);

			// The Command Bridge is the sole source. It must also resolve on
			// machines that have not run the optional entry tool seeder.
			Add(TEXT("TOL_MED_KEY"), TEXT("Medbay Override Key"),
				TEXT("A crew access key recovered from the Command Bridge. Opens the sealed Medbay wreck."),
				C::Tool, 0.1f, 1, 0.0f, nullptr, nullptr);

			Add(TEXT("PACK_FIBER_SLING"), TEXT("Fiber Sling"),
				TEXT("A simple gathering bag. Adds nine cells in the backpack slot."),
				C::Backpack, .35f, 1, 0.f, nullptr, nullptr);
			T.FindChecked(FName(TEXT("PACK_FIBER_SLING"))).MeshPath=
				TEXT("/Game/Meshes/RigsPacks/SM_PACK_FIELD_SATCHEL.SM_PACK_FIELD_SATCHEL");

			// Hand-crafted primitive tools (Station.Hand recipes).
			Add(TEXT("TOL_STONE_FLAKE"), TEXT("Sharp Stone Flake"),
				TEXT("A knapped sparkstone edge. Cuts fiber, strips bark, taps resin and butchers small game. Dulls fast."),
				C::Tool, 0.15f, 1, 40.0f, TEXT("Tool.Knife"), nullptr);
			Add(TEXT("TOL_STONE_PICK"), TEXT("Stone Pick"),
				TEXT("A pointed stone head lashed to a stick. Breaks outcrops for stone and sparkstone."),
				C::Tool, 1.6f, 1, 60.0f, TEXT("Tool.Pickaxe"), nullptr, 1, 3);
			// Codex Field05 bodies (SOCKET_Grip at the origin, +X to the head).
			// The stone axe keeps SM_WPN_STONE_AXE; Field05's celt is only an
			// alternate to compare.
			T.FindChecked(FName(TEXT("TOL_STONE_FLAKE"))).MeshPath =
				TEXT("/Game/Meshes/Handheld/SM_QR_FieldFlake.SM_QR_FieldFlake");
			T.FindChecked(FName(TEXT("TOL_STONE_PICK"))).MeshPath =
				TEXT("/Game/Meshes/Handheld/SM_QR_FieldPick.SM_QR_FieldPick");
			Add(TEXT("TOL_RESIN_TORCH"), TEXT("Resin Torch"),
				TEXT("Fiber and resin on a stick. Burns while it is in the hand, faster in the rain. L puts it out and lights it again."),
				C::Tool, 0.8f, 1, 100.0f, nullptr, nullptr, 1, 2);
			Add(TEXT("WPN_STONE_AXE"), TEXT("Stone Axe"),
				TEXT("A ground stone head lashed to a stick. Fells trees for logs."),
				C::Tool, 1.4f, 1, 60.0f, TEXT("Tool.Axe"), nullptr, 1, 3);
			Add(TEXT("WPN_STONE_SPEAR"), TEXT("Stone Spear"),
				TEXT("A sparkstone point lashed to a long shaft. Keeps a predator at arm's length."),
				C::Weapon, 1.8f, 1, 50.0f, nullptr, nullptr, 1, 4, true);
			Add(TEXT("WPN_WOOD_CLUB"), TEXT("Wooden Club"),
				TEXT("A heavy branch, bound at the grip. Crude, but it works."),
				C::Weapon, 1.5f, 1, 60.0f, nullptr, nullptr, 1, 3);

			// The survival starter canteen (also seeded by qr_seed_items).
			{
				FQRItemSpec S;
				S.Id = FName(TEXT("EQP_CANTEEN")); S.Name = TEXT("Canteen");
				S.Description = TEXT("Holds 1 L of water. F at a pool fills it; use it to drink. Pool water is unsafe unless filtered or boiled.");
				S.Category = C::Tool; S.MassKg = 0.4f; S.MaxStack = 1; S.GridW = 1; S.GridH = 2;
				S.LiquidCapacityML = 1000;
				S.MeshPath = TEXT("/Game/Meshes/Handheld/SM_CON_SOLVENT_BOTTLE.SM_CON_SOLVENT_BOTTLE");
				T.Add(S.Id, S);
			}
			return T;
		}();
		return Table;
	}

	// ── DT_Items_Master.csv ─────────────────────────────────────────
	struct FMasterRow { FString Name; FString Category; FString Notes; FString Grade; };

	static void SplitCsvLine(const FString& Line, TArray<FString>& Out)
	{
		Out.Reset();
		FString Cell;
		bool bQuoted = false;
		for (int32 i = 0; i < Line.Len(); ++i)
		{
			const TCHAR Ch = Line[i];
			if (bQuoted)
			{
				if (Ch == TEXT('"'))
				{
					if (i + 1 < Line.Len() && Line[i + 1] == TEXT('"')) { Cell.AppendChar(TEXT('"')); ++i; }
					else bQuoted = false;
				}
				else Cell.AppendChar(Ch);
			}
			else if (Ch == TEXT('"')) bQuoted = true;
			else if (Ch == TEXT(',')) { Out.Add(Cell); Cell.Reset(); }
			else Cell.AppendChar(Ch);
		}
		Out.Add(Cell);
	}

	// The logical lines of a CSV beside the data tables. Rows can hold quoted
	// newlines, so physical lines are joined until their quotes balance.
	static bool LoadCsv(const TCHAR* File, TArray<FString>& Lines)
	{
		const FString Path = FPaths::Combine(FPaths::ProjectContentDir(),
			TEXT("QuietRift"), TEXT("Data"), File);
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *Path))
		{
			UE_LOG(LogTemp, Warning, TEXT("[QRItems] could not read %s"), *Path);
			return false;
		}
		TArray<FString> Physical;
		Text.ParseIntoArrayLines(Physical, /*bCullEmpty*/ false);
		FString Pending;
		for (const FString& L : Physical)
		{
			Pending = Pending.IsEmpty() ? L : Pending + TEXT("\n") + L;
			int32 Quotes = 0;
			for (TCHAR Ch : Pending) if (Ch == TEXT('"')) ++Quotes;
			if ((Quotes % 2) == 0) { Lines.Add(Pending); Pending.Reset(); }
		}
		return Lines.Num() >= 2;
	}

	static const TMap<FName, FMasterRow>& MasterRows()
	{
		static TMap<FName, FMasterRow> Rows;
		static bool bLoaded = false;
		if (bLoaded) return Rows;
		bLoaded = true;

		TArray<FString> Lines;
		if (!LoadCsv(TEXT("DT_Items_Master.csv"), Lines)) return Rows;

		TArray<FString> Header, Cells;
		SplitCsvLine(Lines[0], Header);
		const int32 IdCol   = Header.IndexOfByKey(TEXT("ItemId"));
		const int32 NameCol = Header.IndexOfByKey(TEXT("Item"));
		const int32 CatCol  = Header.IndexOfByKey(TEXT("Category"));
		const int32 TierCol = Header.IndexOfByKey(TEXT("Tier"));
		const int32 RarityCol = Header.IndexOfByKey(TEXT("Rarity"));
		const int32 NoteCol = Header.IndexOfByKey(TEXT("Notes / Primary Use"));
		if (IdCol == INDEX_NONE) return Rows;
		for (int32 i = 1; i < Lines.Num(); ++i)
		{
			SplitCsvLine(Lines[i], Cells);
			if (!Cells.IsValidIndex(IdCol)) continue;
			const FString Id = Cells[IdCol].TrimStartAndEnd();
			if (Id.IsEmpty()) continue;
			FMasterRow R;
			if (Cells.IsValidIndex(NameCol)) R.Name     = Cells[NameCol].TrimStartAndEnd();
			if (Cells.IsValidIndex(CatCol))  R.Category = Cells[CatCol].TrimStartAndEnd();
			if (Cells.IsValidIndex(NoteCol)) R.Notes    = Cells[NoteCol].TrimStartAndEnd();
			if (R.Notes == TEXT("—") || R.Notes == TEXT("-")) R.Notes.Reset();
			if (Cells.IsValidIndex(TierCol) && Cells[TierCol].IsNumeric())
				R.Grade = TEXT("Tier ")+Cells[TierCol];
			if (Cells.IsValidIndex(RarityCol) && !Cells[RarityCol].IsEmpty() &&
				Cells[RarityCol]!=TEXT("—") && Cells[RarityCol]!=TEXT("-"))
			{
				if (!R.Grade.IsEmpty()) R.Grade += TEXT("   •   ");
				R.Grade += Cells[RarityCol];
			}
			Rows.Add(FName(*Id), R);
		}
		UE_LOG(LogTemp, Log, TEXT("[QRItems] item catalog: %d master rows"), Rows.Num());
		return Rows;
	}

	// ── DT_ItemStats.csv ────────────────────────────────────────────
	enum EStat : uint8
	{
		StatMass, StatVolume, StatStack, StatGridW, StatGridH, StatDurability, StatTwoHanded,
		StatContW, StatContH, StatContKg, StatContL,
		StatCalRaw, StatCalCook, StatWater, StatRawRisk, StatSpoilHours, StatProtect,
		StatRepairCount, StatRepairPct,
		StatCount
	};
	static const TCHAR* const StatColumns[StatCount] = {
		TEXT("MassKg"), TEXT("VolumeL"), TEXT("Stack"), TEXT("GridW"), TEXT("GridH"), TEXT("Durability"), TEXT("TwoHanded"),
		TEXT("ContW"), TEXT("ContH"), TEXT("ContKg"), TEXT("ContL"),
		TEXT("CalRaw"), TEXT("CalCook"), TEXT("WaterML"), TEXT("RawRisk"), TEXT("SpoilHours"), TEXT("Protect"),
		TEXT("RepairCount"), TEXT("RepairPct") };

	struct FStatRow
	{
		float Value[StatCount];                 // < 0 = empty cell, leave the asset's value
		EQRContainerSlotType Container = EQRContainerSlotType::None;
		EQRArmourSlot Wear = EQRArmourSlot::None;
		FName RepairWith;
		bool  Has(EStat S) const { return Value[S] >= 0.0f; }
		int32 Int(EStat S) const { return FMath::RoundToInt(Value[S]); }
	};

	static const TMap<FName, FStatRow>& StatRows()
	{
		static TMap<FName, FStatRow> Rows;
		static bool bLoaded = false;
		if (bLoaded) return Rows;
		bLoaded = true;

		TArray<FString> Lines;
		if (!LoadCsv(TEXT("DT_ItemStats.csv"), Lines)) return Rows;
		TArray<FString> Header, Cells;
		SplitCsvLine(Lines[0], Header);
		const int32 IdCol   = Header.IndexOfByKey(TEXT("ItemId"));
		const int32 ContCol = Header.IndexOfByKey(TEXT("Container"));
		const int32 WearCol = Header.IndexOfByKey(TEXT("Wear"));
		const int32 MendCol = Header.IndexOfByKey(TEXT("RepairWith"));
		int32 Col[StatCount];
		for (int32 c = 0; c < StatCount; ++c) Col[c] = Header.IndexOfByKey(StatColumns[c]);
		if (IdCol == INDEX_NONE) return Rows;
		for (int32 i = 1; i < Lines.Num(); ++i)
		{
			SplitCsvLine(Lines[i], Cells);
			if (!Cells.IsValidIndex(IdCol)) continue;
			const FString Id = Cells[IdCol].TrimStartAndEnd();
			if (Id.IsEmpty()) continue;
			FStatRow R;
			for (int32 c = 0; c < StatCount; ++c)
			{
				const FString Cell = Cells.IsValidIndex(Col[c]) ? Cells[Col[c]].TrimStartAndEnd() : FString();
				R.Value[c] = Cell.IsNumeric() ? FCString::Atof(*Cell) : -1.0f;
			}
			if (Cells.IsValidIndex(ContCol))
			{
				if (Cells[ContCol] == TEXT("ChestRig"))      R.Container = EQRContainerSlotType::ChestRig;
				else if (Cells[ContCol] == TEXT("Backpack")) R.Container = EQRContainerSlotType::Backpack;
			}
			if (Cells.IsValidIndex(WearCol))
			{
				if (Cells[WearCol] == TEXT("Helm"))       R.Wear = EQRArmourSlot::Helm;
				else if (Cells[WearCol] == TEXT("Chest")) R.Wear = EQRArmourSlot::Chest;
				else if (Cells[WearCol] == TEXT("Legs"))  R.Wear = EQRArmourSlot::Legs;
			}
			if (Cells.IsValidIndex(MendCol) && !Cells[MendCol].IsEmpty()) R.RepairWith = FName(*Cells[MendCol]);
			Rows.Add(FName(*Id), R);
		}
		UE_LOG(LogTemp, Log, TEXT("[QRItems] item stats: %d rows"), Rows.Num());
		return Rows;
	}

	// ── DT_ItemText.csv: the one line a player reads on an item's card ─
	static const TMap<FName, FString>& TextRows()
	{
		static TMap<FName, FString> Rows;
		static bool bLoaded = false;
		if (bLoaded) return Rows;
		bLoaded = true;
		TArray<FString> Lines, Cells;
		if (!LoadCsv(TEXT("DT_ItemText.csv"), Lines)) return Rows;
		for (int32 i = 1; i < Lines.Num(); ++i)
		{
			SplitCsvLine(Lines[i], Cells);
			if (Cells.Num() >= 2 && !Cells[0].IsEmpty() && !Cells[1].IsEmpty())
				Rows.Add(FName(*Cells[0].TrimStartAndEnd()), Cells[1]);
		}
		UE_LOG(LogTemp, Log, TEXT("[QRItems] item texts: %d rows"), Rows.Num());
		return Rows;
	}

	// ── Prefix rules (mirror qr_seed_master_items CATEGORY_RULES) ────
	static bool PrefixRule(const FString& Id, FQRItemSpec& S)
	{
		using C = EQRItemCategory;
		struct FRule { const TCHAR* Prefix; C Cat; float Mass; int32 Stack; float Dur; };
		static const FRule Rules[] = {
			{ TEXT("MAT_"),   C::Resource,      0.8f, 50, 0.0f },
			{ TEXT("RAW_"),   C::Resource,      0.5f, 20, 0.0f },
			{ TEXT("CMP_"),   C::Component,     0.5f, 20, 0.0f },
			{ TEXT("CON_"),   C::Component,     0.3f, 10, 0.0f },
			{ TEXT("REF_"),   C::ReferenceComp, 1.5f,  1, 0.0f },
			{ TEXT("FOD_"),   C::Food,          0.4f, 20, 0.0f },
			{ TEXT("MED_"),   C::Medicine,      0.2f, 10, 0.0f },
			{ TEXT("TOL_"),   C::Tool,          1.0f,  1, 80.0f },
			{ TEXT("WPN_"),   C::Weapon,        2.0f,  1, 100.0f },
			{ TEXT("EQP_"),   C::Tool,          1.0f,  1, 0.0f },
			{ TEXT("ARM_"),   C::Clothing,      3.0f,  1, 200.0f },
			{ TEXT("REM_"),   C::Component,     0.6f, 10, 0.0f },
			{ TEXT("AMO_"),   C::Ammo,          0.02f, 60, 0.0f },
			{ TEXT("AMM_"),   C::Ammo,          0.02f, 60, 0.0f },
			{ TEXT("ATT_"),   C::Attachment,    0.3f,  1, 0.0f },
			{ TEXT("MAG_"),   C::Attachment,    0.15f, 1, 0.0f },
			{ TEXT("COS_"),   C::Cosmetic,      0.3f,  1, 0.0f },
			{ TEXT("PLT_"),   C::Flora,         0.3f, 20, 0.0f },
			{ TEXT("SEED_"),  C::Seed,          0.05f, 50, 0.0f },
			{ TEXT("TEC_"),   C::Component,     0.5f,  5, 0.0f },
			{ TEXT("LDR_"),   C::Component,     0.2f,  1, 0.0f },
			{ TEXT("KIT_"),   C::Component,     1.0f,  1, 0.0f },
			{ TEXT("RIG_"),   C::Component,     1.0f,  1, 0.0f },
			{ TEXT("PACK_"),  C::Component,     1.5f,  1, 0.0f },
			{ TEXT("PLACE_"), C::Component,    15.0f,  1, 0.0f },
		};
		for (const FRule& R : Rules)
		{
			if (Id.StartsWith(R.Prefix))
			{
				S.Category = R.Cat; S.MassKg = R.Mass; S.MaxStack = R.Stack; S.MaxDurability = R.Dur;
				return true;
			}
		}
		return false;
	}

	// ── SM_<ItemId> static meshes anywhere under /Game/Meshes ────────
	static const TMap<FName, FSoftObjectPath>& MeshIndex()
	{
		static TMap<FName, FSoftObjectPath> Index;
		static bool bBuilt = false;
		if (bBuilt) return Index;
		IAssetRegistry& Registry =
			FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		if (Registry.IsLoadingAssets()) return Index;   // retry once the scan settles
		bBuilt = true;
		FARFilter Filter;
		Filter.ClassPaths.Add(UStaticMesh::StaticClass()->GetClassPathName());
		Filter.PackagePaths.Add(FName(TEXT("/Game/Meshes")));
		Filter.bRecursivePaths = true;
		TArray<FAssetData> Assets;
		Registry.GetAssets(Filter, Assets);
		for (const FAssetData& A : Assets)
		{
			const FString Name = A.AssetName.ToString();
			if (Name.StartsWith(TEXT("SM_")) && !Name.EndsWith(TEXT("_LOD1")))
			{
				Index.Add(FName(*Name.RightChop(3)), A.ToSoftObjectPath());
			}
		}
		return Index;
	}

	static TMap<FName, TObjectPtr<UQRItemDefinition>>& Cache()
	{
		static TMap<FName, TObjectPtr<UQRItemDefinition>> C;
		return C;
	}
}

FString FQRItemCatalog::PrettyName(FName ItemId)
{
	FString S = ItemId.ToString();
	int32 Us = INDEX_NONE;
	if (S.FindChar(TEXT('_'), Us) && Us > 0 && Us <= 5)
	{
		S = S.RightChop(Us + 1);   // drop MAT_ / FOD_ / PACK_ ...
	}
	TArray<FString> Words;
	S.ParseIntoArray(Words, TEXT("_"), true);
	FString Out;
	for (FString& W : Words)
	{
		W = W.ToLower();
		if (W.Len() > 0) W[0] = FChar::ToUpper(W[0]);
		if (!Out.IsEmpty()) Out.AppendChar(TEXT(' '));
		Out += W;
	}
	return Out.IsEmpty() ? ItemId.ToString() : Out;
}

bool FQRItemCatalog::GetSpec(FName ItemId, FQRItemSpec& Out)
{
	using namespace QRItemCatalogImpl;
	if (ItemId.IsNone()) return false;
	if (const FQRItemSpec* B = Builtins().Find(ItemId))
	{
		Out = *B;
		return true;
	}

	FQRItemSpec S;
	S.Id = ItemId;
	const FString Id = ItemId.ToString();
	const bool bPrefix = PrefixRule(Id, S);
	const FMasterRow* Row = MasterRows().Find(ItemId);
	if (!bPrefix && !Row) return false;

	S.Name = (Row && !Row->Name.IsEmpty()) ? Row->Name : PrettyName(ItemId);
	if (Row)
	{
		S.Description = Row->Notes;
		const FString& Cat = Row->Category;
		if (Cat.StartsWith(TEXT("Material")))                 { S.Category = EQRItemCategory::Resource;      S.MaxStack = 50; }
		else if (Cat.StartsWith(TEXT("Reference")))           { S.Category = EQRItemCategory::ReferenceComp; S.MaxStack = 1; }
		else if (Cat.StartsWith(TEXT("Food")))                { S.Category = EQRItemCategory::Food; }
		else if (Cat.StartsWith(TEXT("Buildable")))           { S.Category = EQRItemCategory::Component; S.MassKg = 15.0f; S.MaxStack = 1; }
		else if (Cat == TEXT("Cosmetic"))                     { S.Category = EQRItemCategory::Cosmetic; }
		else if (Cat == TEXT("Ammo"))                         { S.Category = EQRItemCategory::Ammo; }
		else if (Cat == TEXT("Attachment"))                   { S.Category = EQRItemCategory::Attachment; }
	}
	if (Id.StartsWith(TEXT("MAT_")) && (Id.Contains(TEXT("LOG")) || Id.Contains(TEXT("PLANK"))
		|| Id.Contains(TEXT("BARK")) || Id.Contains(TEXT("BRANCH"))))
	{
		S.DepotTag = TEXT("Depot.Category.Wood");
		if (Id.Contains(TEXT("LOG"))) { S.MassKg = 3.5f; S.MaxStack = 1; S.GridW = 1; S.GridH = 3; }
	}
	else if (Id.StartsWith(TEXT("MAT_")) && (Id.Contains(TEXT("STONE")) || Id.Contains(TEXT("ROCK"))
		|| Id.Contains(TEXT("GRAVEL")) || Id.Contains(TEXT("ORE"))))
	{
		S.DepotTag = TEXT("Depot.Category.Stone");
	}
	else if (Id.StartsWith(TEXT("FOD_")))
	{
		S.DepotTag = TEXT("Depot.Category.Food");
		// No model of its own yet: the milk travels in a gourd pouch.
		if (Id == TEXT("FOD_HERDLING_MILK"))
			S.MeshPath = TEXT("/Game/Meshes/Handheld/SM_CMP_GOURD_POUCH.SM_CMP_GOURD_POUCH");
		// Nor do dried tubers and mushrooms: they look like the jerky.
		else if (Id == TEXT("FOD_DRIED_SLICES"))
			S.MeshPath = TEXT("/Game/Meshes/Food/SM_FOD_JERKY_STRIP.SM_FOD_JERKY_STRIP");
		else if (Id == TEXT("FOD_EMBER_LACE"))
			S.MeshPath = TEXT("/Game/Meshes/Food/SM_FOD_JERKY_STRIP.SM_FOD_JERKY_STRIP");
		else if (Id == TEXT("FOD_LICHEN_GEL"))
			S.MeshPath = TEXT("/Game/Meshes/Food/SM_FOD_NULLMINT_NODE.SM_FOD_NULLMINT_NODE");
		// A drifter's egg: the round node comes closest.
		else if (Id == TEXT("FOD_DRIFTER_EGG"))
			S.MeshPath = TEXT("/Game/Meshes/Food/SM_FOD_NULLMINT_NODE.SM_FOD_NULLMINT_NODE");
	}
	// Gear for mounts, until it has bodies of its own.
	else if (Id == TEXT("EQP_SADDLE_FRAME") || Id == TEXT("EQP_MOUNT_HARNESS"))
	{
		S.MeshPath = TEXT("/Game/Meshes/Handheld/SM_EQP_BOILED_LEATHER_VEST.SM_EQP_BOILED_LEATHER_VEST");
	}
	else if (Id == TEXT("EQP_HAND_CART"))
	{
		S.MeshPath = TEXT("/Game/Meshes/Handheld/SM_EQP_DRAG_SLED.SM_EQP_DRAG_SLED");
	}
	else if (Id == TEXT("EQP_PACK_FRAME"))
	{
		S.MeshPath = TEXT("/Game/Meshes/Handheld/SM_EQP_TRAVOIS.SM_EQP_TRAVOIS");
	}
	// Light to carry, until it has bodies of its own (ART_NEEDED.md).
	else if (Id == TEXT("TOL_RESIN_TORCH"))
	{
		S.MeshPath = TEXT("/Game/Meshes/weapons_assets/SM_WPN_WOOD_CLUB.SM_WPN_WOOD_CLUB");
	}
	else if (Id == TEXT("EQP_HEADLAMP"))
	{
		S.MeshPath = TEXT("/Game/Meshes/AmmoAttachments/SM_ATT_RED_DOT.SM_ATT_RED_DOT");
	}
	// Spare magazines: the long one stands in for all four.
	else if (Id.StartsWith(TEXT("MAG_")))
	{
		S.MeshPath = TEXT("/Game/Meshes/AmmoAttachments/SM_ATT_EXT_MAG.SM_ATT_EXT_MAG");
	}
	// The map eyepiece has no body yet: a small sight stands in.
	else if (Id == TEXT("EQP_MAP_EYEPIECE"))
	{
		S.MeshPath = TEXT("/Game/Meshes/AmmoAttachments/SM_ATT_RED_DOT.SM_ATT_RED_DOT");
	}
	else if (Id == TEXT("EQP_REINS") || Id == TEXT("EQP_HOBBLE_KIT"))
	{
		S.MeshPath = TEXT("/Game/Meshes/Handheld/SM_MAT_SINEW_STRAND.SM_MAT_SINEW_STRAND");
	}
	else if (Id == TEXT("EQP_CALM_BAND") || Id == TEXT("EQP_HOOF_PADS") || Id == TEXT("EQP_WORK_GLOVES"))
	{
		S.MeshPath = TEXT("/Game/Meshes/Handheld/SM_CON_CLOTH_WIPES_BUNDLE.SM_CON_CLOTH_WIPES_BUNDLE");
	}
	// What animals give, and what is made of it: no bodies of their own yet.
	else if (Id.StartsWith(TEXT("MAT_")) && Id.Contains(TEXT("_HIDE")))
	{
		if (Id != TEXT("MAT_RAW_HIDE")) S.MeshPath = TEXT("/Game/Meshes/Handheld/SM_MAT_RAW_HIDE.SM_MAT_RAW_HIDE");
	}
	else if (Id == TEXT("MAT_FILAMENT_CORD") || Id == TEXT("MAT_WISP_RIBBON"))
	{
		S.MeshPath = TEXT("/Game/Meshes/Handheld/SM_MAT_SINEW_STRAND.SM_MAT_SINEW_STRAND");
	}
	else if (Id == TEXT("EQP_SHELL_VEST"))
	{
		S.MeshPath = TEXT("/Game/Meshes/Handheld/SM_EQP_SCAVENGER_COMPOSITE_VEST.SM_EQP_SCAVENGER_COMPOSITE_VEST");
	}
	else if (Id == TEXT("EQP_IRONSTAG_CUIRASS"))
	{
		S.MeshPath = TEXT("/Game/Meshes/Handheld/SM_EQP_COMPOSITE_VEST.SM_EQP_COMPOSITE_VEST");
	}
	else if (Id == TEXT("EQP_WISP_CLOAK"))
	{
		S.MeshPath = TEXT("/Game/Meshes/Handheld/SM_EQP_FIELD_JACKET.SM_EQP_FIELD_JACKET");
	}
	else if (Id == TEXT("WPN_SHELL_SHIELD"))
	{
		S.MeshPath = TEXT("/Game/Meshes/Weapons/SM_WPN_WOOD_SHIELD.SM_WPN_WOOD_SHIELD");
	}
	else if (Id == TEXT("MED_ANTIPARASITIC"))
	{
		S.MeshPath = TEXT("/Game/Meshes/Handheld/SM_CON_THREADLOCK_VIAL.SM_CON_THREADLOCK_VIAL");
	}
	else if (Id.StartsWith(TEXT("MAT_SCRAP")))
	{
		S.DepotTag = TEXT("Depot.Category.Scrap");
	}
	// The home-made vessels carry water too, about a third of a canteen.
	else if (Id == TEXT("CMP_GOURD_POUCH") || Id == TEXT("CMP_RESIN_POUCH") || Id == TEXT("CMP_SCRAP_PLASTIC_TUB"))
	{
		S.LiquidCapacityML = 350;
	}
	// The escape craft's parts have no models yet: something about as bulky stands in.
	else if (Id == TEXT("REF_LAUNCH_DRIVE"))
		S.MeshPath = TEXT("/Game/Polar/Meshes/Props/SM_Generator_Body.SM_Generator_Body");
	else if (Id == TEXT("REF_GUIDANCE_CORE"))
		S.MeshPath = TEXT("/Game/DeepWaterStation/Meshes/SM_Device01.SM_Device01");
	else if (Id == TEXT("REF_CRYO_CRADLE"))
		S.MeshPath = TEXT("/Game/DeepWaterStation/Meshes/SM_OxygenCylinder01.SM_OxygenCylinder01");
	// What the Remnant sites give: the relics we have bodies for stand in.
	else if (Id == TEXT("TEC_LANGUAGE_FRAGMENT"))
		S.MeshPath = TEXT("/Game/Meshes/Remnant/SM_REM_ART_SignalFragment.SM_REM_ART_SignalFragment");
	else if (Id == TEXT("TEC_THERMAL_STABILIZER"))
		S.MeshPath = TEXT("/Game/Meshes/Remnant/SM_REM_ART_PowerCell.SM_REM_ART_PowerCell");
	else if (Id == TEXT("TEC_REMNANT_POWER_CORE"))
		S.MeshPath = TEXT("/Game/Meshes/Remnant/SM_REM_ART_MemoryCore.SM_REM_ART_MemoryCore");
	Out = S;
	return true;
}

void FQRItemCatalog::ApplyStats(UQRItemDefinition& Def)
{
	using namespace QRItemCatalogImpl;
	if (Def.Category == EQRItemCategory::Food)
	{
		// Where a food comes from decides whether it can be trusted.
		const FString Name = Def.ItemId.ToString();
		switch (QRFood::OriginOf(TCHAR_TO_ANSI(*Name)))
		{
		case QRFood::EOrigin::Sealed:
			Def.FoodOriginClass = Name.Contains(TEXT("SHIPBOARD")) ? EQRFoodOriginClass::ShipRation : EQRFoodOriginClass::EarthSealed;
			break;
		case QRFood::EOrigin::EarthCrop: Def.FoodOriginClass = EQRFoodOriginClass::EarthCrop;      break;
		case QRFood::EOrigin::Dish:
		case QRFood::EOrigin::Dried:     Def.FoodOriginClass = EQRFoodOriginClass::ProcessedLocal; break;
		default:                         Def.FoodOriginClass = EQRFoodOriginClass::Native;         break;
		}
	}
	// The arsenal seeder leaves a placeholder for a text. Where the item table
	// has a row, its name and use win.
	if (Def.Description.ToString().EndsWith(TEXT("(crude arsenal)")))
	{
		if (const FMasterRow* Row = MasterRows().Find(Def.ItemId))
		{
			Def.DisplayName = FText::FromString(Row->Name);
			Def.Description = FText::FromString(Row->Notes);
		}
	}
	// The seeders write "Rivet Set (auto-seeded)"; the text table wins over it.
	if (const FString* Words = TextRows().Find(Def.ItemId)) Def.Description = FText::FromString(*Words);
	const FStatRow* R = StatRows().Find(Def.ItemId);
	if (!R) return;

	if (R->Has(StatMass))       Def.MassKg         = FMath::Max(R->Value[StatMass], 0.001f);
	if (R->Has(StatVolume))     Def.VolumeLiters   = FMath::Max(R->Value[StatVolume], 0.001f);
	if (R->Has(StatStack))      Def.MaxStackSize   = FMath::Max(R->Int(StatStack), 1);
	if (R->Has(StatGridW))      Def.GridFootprintW = FMath::Max(R->Int(StatGridW), 1);
	if (R->Has(StatGridH))      Def.GridFootprintH = FMath::Max(R->Int(StatGridH), 1);
	if (R->Has(StatDurability)) Def.MaxDurability  = R->Value[StatDurability];
	if (R->Has(StatTwoHanded))  Def.bIsTwoHanded   = R->Value[StatTwoHanded] > 0.0f;
	Def.RepairItemId = R->RepairWith;
	Def.RepairCount  = R->Has(StatRepairCount) ? R->Int(StatRepairCount) : 0;
	Def.RepairShare  = R->Has(StatRepairPct) ? FMath::Clamp(R->Value[StatRepairPct] * 0.01f, 0.0f, 1.0f) : 0.0f;

	if (R->Container != EQRContainerSlotType::None)
	{
		Def.ContainerSlot = R->Container;
		Def.Category = R->Container == EQRContainerSlotType::ChestRig ? EQRItemCategory::ChestRig : EQRItemCategory::Backpack;
		if (R->Has(StatContW))  Def.ContainerGridW = R->Int(StatContW);
		if (R->Has(StatContH))  Def.ContainerGridH = R->Int(StatContH);
		if (R->Has(StatContKg)) Def.ContainerCarryBonusKg = R->Value[StatContKg];
		if (R->Has(StatContL))  Def.ContainerVolumeBonusLiters = R->Value[StatContL];
	}
	if (R->Wear != EQRArmourSlot::None)
	{
		Def.WearSlot = R->Wear;
		Def.Category = EQRItemCategory::Clothing;   // worn, never held on the bar
		if (R->Has(StatProtect)) Def.Protection = FMath::Min(R->Value[StatProtect], 1.0f);
	}

	FQRFoodStats& Food = Def.FoodStats;
	if (R->Has(StatCalRaw))  Food.CaloriesRaw    = R->Value[StatCalRaw];
	if (R->Has(StatCalCook)) Food.CaloriesCooked = R->Value[StatCalCook];
	if (R->Has(StatWater))   Food.WaterContentML = R->Value[StatWater];
	if (R->Has(StatRawRisk))
	{
		Food.RawRiskChance = FMath::Min(R->Value[StatRawRisk], 1.0f);
		// Cooked, dried and sealed food carries no risk: it needs no codex
		// entry before it feeds at full value.
		if (R->Has(StatCalRaw) && Food.RawRiskChance <= 0.0f) Food.DefaultEdibility = EQREdibilityState::Safe;
	}
	if (R->Has(StatSpoilHours))
	{
		const float Hours = R->Value[StatSpoilHours];
		Food.SpoilRatePerHour = (Hours > 0.0f && Hours < 9000.0f) ? 1.0f / Hours : 0.0f;
	}
}

UQRItemDefinition* FQRItemCatalog::Synthesize(FName ItemId)
{
	using namespace QRItemCatalogImpl;
	if (TObjectPtr<UQRItemDefinition>* Hit = Cache().Find(ItemId))
	{
		return Hit->Get();
	}
	FQRItemSpec S;
	if (!GetSpec(ItemId, S)) return nullptr;

	const FName ObjName = MakeUniqueObjectName(GetTransientPackage(), UQRItemDefinition::StaticClass(),
		FName(*(TEXT("QRSynth_") + ItemId.ToString())));
	UQRItemDefinition* Def = NewObject<UQRItemDefinition>(GetTransientPackage(), ObjName, RF_Transient);
	Def->AddToRoot();   // the cache is plain C++; keep it alive for the session
	Def->ItemId          = ItemId;
	Def->DisplayName     = FText::FromString(S.Name);
	Def->Description     = FText::FromString(S.Description);
	Def->Category        = S.Category;
	Def->MassKg          = S.MassKg;
	Def->VolumeLiters    = FMath::Max(0.05f, S.MassKg * 0.8f);
	Def->MaxStackSize    = FMath::Max(1, S.MaxStack);
	Def->MaxDurability   = S.MaxDurability;
	Def->GridFootprintW  = FMath::Max(1, S.GridW);
	Def->GridFootprintH  = FMath::Max(1, S.GridH);
	Def->bIsTwoHanded    = S.bTwoHanded;
	Def->LiquidCapacityML = S.LiquidCapacityML;
	if (!S.ToolTag.IsEmpty())
	{
		const FGameplayTag T = FGameplayTag::RequestGameplayTag(FName(*S.ToolTag), /*ErrorIfNotFound*/ false);
		if (T.IsValid()) Def->ItemTags.AddTag(T);
	}
	if (!S.DepotTag.IsEmpty())
	{
		Def->DepotCategory = FGameplayTag::RequestGameplayTag(FName(*S.DepotTag), false);
	}
	if (S.Category == EQRItemCategory::Food)
	{
		// Conservative alien-food defaults until the seeder runs: edible
		// but not trusted (the codex has to learn it first).
		Def->FoodStats.CaloriesRaw      = 120.0f;
		Def->FoodStats.CaloriesCooked   = 220.0f;
		Def->FoodStats.WaterContentML   = 30.0f;
		Def->FoodStats.RawRiskChance    = 0.15f;
		Def->FoodStats.SpoilRatePerHour = 0.01f;
		Def->FoodOriginClass            = EQRFoodOriginClass::Native;
	}

	FSoftObjectPath Mesh;
	if (!S.MeshPath.IsEmpty()) Mesh = FSoftObjectPath(S.MeshPath);
	if (!Mesh.IsValid())
	{
		if (const FSoftObjectPath* P = MeshIndex().Find(ItemId)) Mesh = *P;
	}
	if (Mesh.IsValid()) Def->WorldMesh = TSoftObjectPtr<UStaticMesh>(Mesh);

	ApplyStats(*Def);
	Cache().Add(ItemId, Def);
	UE_LOG(LogTemp, Log, TEXT("[QRItems] '%s' has no seeded asset -- using the runtime catalog definition "
		"('%s'%s). Run qr_seed_master_items / qr_seed_items for its icon."),
		*ItemId.ToString(), *S.Name, Mesh.IsValid() ? TEXT(", mesh found") : TEXT(", no mesh"));
	return Def;
}

FString FQRItemCatalog::PreferredMeshPath(FName ItemId)
{
	FQRItemSpec S;
	return GetSpec(ItemId, S) ? S.MeshPath : FString();
}

FText FQRItemCatalog::DisplayNameOf(FName ItemId)
{
	if (ItemId.IsNone()) return FText::GetEmpty();
	if (const UQRItemDefinition* Def = UQRItemDefinition::FindById(ItemId))
	{
		if (!Def->DisplayName.IsEmpty()) return Def->DisplayName;
	}
	return FText::FromString(PrettyName(ItemId));
}

bool FQRItemCatalog::IsSynthesized(const UQRItemDefinition* Def)
{
	return Def && Def->GetOutermost() == GetTransientPackage()
		&& Def->GetName().StartsWith(TEXT("QRSynth_"));
}

FString FQRItemCatalog::Grade(FName ItemId)
{
	const auto* Row = QRItemCatalogImpl::MasterRows().Find(ItemId);
	return Row ? Row->Grade : FString();
}
