#include "QRItemPresentation.h"
#include "QRFieldArt.h"
#include "QRFieldGeometry.h"
#include "QRFoodLore.h"
#include "QRFieldCaptures.inl"
#include "QRItemCatalog.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "Engine/Texture2D.h"

namespace QRItemPresentation
{
	// Item brush references retain active textures. Inactive variants can be
	// collected. Cache at family level to avoid per-stack texture allocations.
	static TMap<int32,TWeakObjectPtr<UTexture2D>> Images;
	static UTexture2D* Cache(int32 Key, const QRFieldArt::Canvas& C)
	{
		auto* T = UTexture2D::CreateTransient(C.W,C.H,PF_B8G8R8A8);
		if (!T) return nullptr;
		auto& Data = T->GetPlatformData()->Mips[0].BulkData;
		void* Dest = Data.Lock(LOCK_READ_WRITE);
		FMemory::Memcpy(Dest,C.Pixels.data(),C.Pixels.size()*sizeof(QRFieldArt::Color));
		Data.Unlock();
		T->SRGB = true;
		T->Filter = TF_Bilinear;
		T->UpdateResource();
		Images.Add(Key,T);
		return T;
	}

	UTexture2D* Vital(QRFieldArt::Mark Mark)
	{
		const int32 Key = 512+int32(Mark);
		if (auto* T = Images.FindRef(Key).Get()) return T;
		return Cache(Key,QRFieldArt::Vital(Mark));
	}

	UTexture2D* PauseShade()
	{
		constexpr int32 Key = 528;
		if (auto* T = Images.FindRef(Key).Get()) return T;
		return Cache(Key,QRFieldArt::PauseShade());
	}

	UTexture2D* Suit(unsigned Mask)
	{
		const int32 Key = 256+int32(Mask);
		if (auto* T = Images.FindRef(Key).Get()) return T;
		return Cache(Key,QRFieldArt::Suit(Mask));
	}

	static QRFieldArt::Glyph Family(const UQRItemDefinition* Def)
	{
		using G = QRFieldArt::Glyph;
		const FString Id = Def->ItemId.ToString().ToUpper();
		if (Id.Contains(TEXT("CANTEEN")) || Id.Contains(TEXT("JAR")) || Id.Contains(TEXT("BOTTLE"))) return G::Bottle;
		if (Id.Contains(TEXT("HELM")) || Id.Contains(TEXT("RESPIRATOR"))) return G::Helm;
		if (Id.Contains(TEXT("BRANCH"))) return G::Stick;
		if (Id.Contains(TEXT("ROPE")) || Id.Contains(TEXT("CORD"))) return G::Cord;
		if (Id.Contains(TEXT("FIBER")) || Id.Contains(TEXT("STRAND"))) return G::Fiber;
		if (Id.Contains(TEXT("GRAIN")) || Id.Contains(TEXT("SEED"))) return G::Grain;
		if (Id.Contains(TEXT("CRYSTAL")) || Id.Contains(TEXT("SHARD")) || Id.Contains(TEXT("FLAKE"))) return G::Gem;
		if (Id.Contains(TEXT("PICK")) || Id.Contains(TEXT("HATCHET"))) return G::Pick;
		if (Id.Contains(TEXT("BRICK")) || Id.Contains(TEXT("BLOCK"))) return G::Block;
		if (Id.Contains(TEXT("INGOT")) || Id.Contains(TEXT("PLATE"))) return G::Metal;
		if (Id.Contains(TEXT("BARK")) || Id.Contains(TEXT("_LOG")) || Id.Contains(TEXT("PLANK"))) return G::Log;
		if (Id.Contains(TEXT("STONE")) || Id.Contains(TEXT("GRAVEL"))) return G::Stone;
		if (Id.Contains(TEXT("CLOTH")) || Id.Contains(TEXT("HIDE"))) return G::Cloth;
		if (Id.EndsWith(TEXT("_KEY"))) return G::Key;
		if (Id.Contains(TEXT("VEST")) || Id.StartsWith(TEXT("ARM_"))) return G::Vest;
		if (Id.Contains(TEXT("CELL")) || Id.Contains(TEXT("CIRCUIT"))) return G::Circuit;
		using C = EQRItemCategory;
		switch (Def->Category)
		{
		case C::Food: return G::Meal;
		case C::Backpack: return G::Pack;
		case C::ChestRig: return G::Vest;
		case C::Clothing: case C::Cosmetic: return G::Cloth;
		case C::Medicine: return G::Kit;
		case C::Component: case C::Tool: return G::Hardware;
		case C::Blueprint_Item: case C::ReferenceComp: return G::Circuit;
		case C::Seed: case C::Flora: case C::Resource: return G::LeafBud;
		case C::Attachment: return G::Shell;
		default: return G::Parcel;
		}
	}

	UTexture2D* EmptyGear(int32 Kind)
	{
		if (Kind<1 || Kind>7) return nullptr;
		const int32 Key=2048+Kind;
		if (auto* Existing=Images.FindRef(Key).Get()) return Existing;
		return Cache(Key,QRFieldArt::GearMark(Kind));
	}

	UTexture2D* Icon(const UQRItemDefinition* Def, bool* OutGeneric)
	{
		if (OutGeneric) *OutGeneric=false;
		if (!Def) return nullptr;
		if (auto* Authored = Def->InventoryIcon.LoadSynchronous()) return Authored;
		// Use distinct model renders for starter items before generic family art.
		struct FCapture { FName Id; const QRFieldArt::Color* Data; };
		static const FCapture Captures[] = {
			{FName(TEXT("MAT_BINDING_ROPE")), QRFieldCaptures::MAT_BINDING_ROPE},
			{FName(TEXT("MAT_BRANCH")), QRFieldCaptures::MAT_BRANCH},
			{FName(TEXT("MAT_FIBER_BUNDLE")), QRFieldCaptures::MAT_FIBER_BUNDLE},
			{FName(TEXT("MAT_STONE_CHUNK")), QRFieldCaptures::MAT_STONE_CHUNK},
			{FName(TEXT("TOL_STONE_FLAKE")), QRFieldCaptures::TOL_STONE_FLAKE},
			{FName(TEXT("TOL_STONE_PICK")), QRFieldCaptures::TOL_STONE_PICK},
			{FName(TEXT("WPN_STONE_AXE")), QRFieldCaptures::WPN_STONE_AXE},
		};
		for (int32 Index=0; Index<static_cast<int32>(UE_ARRAY_COUNT(Captures)); ++Index)
		{
			if (Captures[Index].Id!=Def->ItemId) continue;
			const int32 Key=1024+Index;
			if (auto* Existing=Images.FindRef(Key).Get()) return Existing;
			QRFieldArt::Canvas Rendered(QRFieldCaptures::Side,QRFieldCaptures::Side);
			FMemory::Memcpy(Rendered.Pixels.data(),Captures[Index].Data,Rendered.Pixels.size()*sizeof(QRFieldArt::Color));
			return Cache(Key,Rendered);
		}
		if (OutGeneric) *OutGeneric=true;
		const auto G = Family(Def);
		if (auto* T = Images.FindRef(int32(G)).Get()) return T;
		return Cache(int32(G),QRFieldArt::Icon(G));
	}

	// Tooltips don't wrap: break a sentence into lines, each on a line of its own.
	static FString Wrapped(const FString& Sentence, int32 Width)
	{
		TArray<FString> Words;
		Sentence.ParseIntoArray(Words,TEXT(" "));
		FString Out, Line;
		for (const FString& Word : Words)
		{
			if (!Line.IsEmpty() && Line.Len()+1+Word.Len()>Width)
			{
				Out += TEXT("\n")+Line;
				Line.Reset();
			}
			Line += Line.IsEmpty() ? Word : TEXT(" ")+Word;
		}
		return Line.IsEmpty() ? Out : Out+TEXT("\n")+Line;
	}

	FString Tooltip(const UQRItemInstance* Item)
	{
		if (!Item || !Item->Definition) return FString();
		const UQRItemDefinition* D = Item->Definition;
		FString Text = Item->GetShownName();   // "Rough Pistol Rounds"
		const FString Quality = FQRItemCatalog::Grade(D->ItemId);
		if (!Quality.IsEmpty()) Text += TEXT("\n")+Quality;
		Text += FString::Printf(TEXT("\n%.2f kg   •   %.2f L"),Item->Quantity*D->MassKg,Item->Quantity*D->VolumeLiters);
		if (D->MaxDurability>0)
			Text += FString::Printf(TEXT("\nCondition   %d%%     %.0f / %.0f"),QRFieldGeometry::Condition(Item->Durability,D->MaxDurability),Item->Durability<0?D->MaxDurability:Item->Durability,D->MaxDurability);
		if (D->LiquidCapacityML>0) Text += TEXT("\n")+Item->GetLiquidLabel();
		if (D->Category==EQRItemCategory::Food) Text += Wrapped(UQRFoodLore::Describe(Item).ToString(),58);
		else
		{
			for (const FName& Part : Item->FittedParts)
				if (!UQRItemInstance::IsLoadWord(Part))
					Text += (Part.ToString().StartsWith(TEXT("AMO_")) ? TEXT("\nShoots   ") : TEXT("\nFitted   "))
						+ FQRItemCatalog::DisplayNameOf(Part).ToString();
			Text += Wrapped(Item->DescribeLoad(), 58);   // rough, good or match rounds and what they do
		}
		if (!D->Description.IsEmpty())
		{
			const FString Desc = D->Description.ToString();
			Text += TEXT("\n") + (Desc.Len()>58 ? Desc.Left(55)+TEXT("…") : Desc);
		}
		return Text;
	}
}
