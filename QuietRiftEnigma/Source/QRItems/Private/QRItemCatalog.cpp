#include "QRItemCatalog.h"
#include "QRItemDefinition.h"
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
				C::Resource, 0.25f, 30, 0.0f, nullptr, Wood, 1, 2);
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

	static const TMap<FName, FMasterRow>& MasterRows()
	{
		static TMap<FName, FMasterRow> Rows;
		static bool bLoaded = false;
		if (bLoaded) return Rows;
		bLoaded = true;

		const FString Path = FPaths::Combine(FPaths::ProjectContentDir(),
			TEXT("QuietRift"), TEXT("Data"), TEXT("DT_Items_Master.csv"));
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *Path)) return Rows;

		// Rows can hold quoted newlines; rebuild logical lines first.
		TArray<FString> Physical;
		Text.ParseIntoArrayLines(Physical, /*bCullEmpty*/ false);
		TArray<FString> Lines;
		FString Pending;
		for (const FString& L : Physical)
		{
			Pending = Pending.IsEmpty() ? L : Pending + TEXT("\n") + L;
			int32 Quotes = 0;
			for (TCHAR Ch : Pending) if (Ch == TEXT('"')) ++Quotes;
			if ((Quotes % 2) == 0) { Lines.Add(Pending); Pending.Reset(); }
		}
		if (Lines.Num() < 2) return Rows;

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
		UE_LOG(LogTemp, Log, TEXT("[QRItems] item catalog: %d master rows from %s"), Rows.Num(), *Path);
		return Rows;
	}

	// ── Prefix rules (mirror qr_seed_master_items CATEGORY_RULES) ────
	static bool PrefixRule(const FString& Id, FQRItemSpec& S)
	{
		using C = EQRItemCategory;
		struct FRule { const TCHAR* Prefix; C Cat; float Mass; int32 Stack; float Dur; };
		static const FRule Rules[] = {
			{ TEXT("MAT_"),   C::Resource,      0.8f, 50, 0.0f },
			{ TEXT("CMP_"),   C::Component,     0.5f, 20, 0.0f },
			{ TEXT("CON_"),   C::Component,     0.3f, 10, 0.0f },
			{ TEXT("REF_"),   C::ReferenceComp, 1.5f,  1, 0.0f },
			{ TEXT("FOD_"),   C::Food,          0.4f, 20, 0.0f },
			{ TEXT("MED_"),   C::Medicine,      0.2f, 10, 0.0f },
			{ TEXT("TOL_"),   C::Tool,          1.0f,  1, 80.0f },
			{ TEXT("WPN_"),   C::Weapon,        2.0f,  1, 100.0f },
			{ TEXT("EQP_"),   C::Tool,          1.0f,  1, 0.0f },
			{ TEXT("AMO_"),   C::Ammo,          0.02f, 60, 0.0f },
			{ TEXT("AMM_"),   C::Ammo,          0.02f, 60, 0.0f },
			{ TEXT("ATT_"),   C::Attachment,    0.3f,  1, 0.0f },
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
	}
	else if (Id.StartsWith(TEXT("MAT_SCRAP")))
	{
		S.DepotTag = TEXT("Depot.Category.Scrap");
	}
	Out = S;
	return true;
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
	if (ItemId==TEXT("PACK_FIBER_SLING"))
	{
		Def->ContainerSlot=EQRContainerSlotType::Backpack;
		Def->ContainerGridW=3;
		Def->ContainerGridH=3;
		Def->ContainerVolumeBonusLiters=5.f;
	}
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
