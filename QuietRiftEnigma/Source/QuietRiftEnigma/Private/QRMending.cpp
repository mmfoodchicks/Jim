#include "QRMending.h"
#include "QRUpkeep.h"
#include "QRCraftingBench.h"
#include "QRCraftingComponent.h"
#include "QRInventoryComponent.h"
#include "QRItemCatalog.h"
#include "QRMissionDirector.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRPowerPiece.h"

namespace QRMending
{
	FString NameOf(const AActor* Machine)
	{
		if (const AQRCraftingBench* Bench = Cast<AQRCraftingBench>(Machine)) return Bench->DisplayName.ToString();
		const AQRPowerPiece* Piece = Cast<AQRPowerPiece>(Machine);
		const QRPower::Piece* Def = Piece ? Piece->GetDef() : nullptr;
		return Def ? FString(ANSI_TO_TCHAR(Def->Name)) : FString(TEXT("machine"));
	}

	FQRUpkeep* StateOf(AActor* Machine)
	{
		if (AQRPowerPiece* Piece = Cast<AQRPowerPiece>(Machine)) return Piece->GetDef() ? &Piece->Upkeep : nullptr;
		AQRCraftingBench* Bench = Cast<AQRCraftingBench>(Machine);
		return Bench && Bench->Crafting && Bench->Crafting->WearADay > 0.0f ? &Bench->Crafting->Upkeep : nullptr;
	}

	FName PartFor(const AActor* Machine)
	{
		if (const AQRPowerPiece* Piece = Cast<AQRPowerPiece>(Machine)) return FName(ANSI_TO_TCHAR(QRUpkeep::PieceWants(Piece->GetKind())));
		const AQRCraftingBench* Bench = Cast<AQRCraftingBench>(Machine);
		return Bench && Bench->Crafting ? Bench->Crafting->SparePart : NAME_None;
	}

	int32 PartsFor(const AActor* Machine)
	{
		const FQRUpkeep* State = StateOf(const_cast<AActor*>(Machine));
		if (!State) return 0;
		const AQRPowerPiece* Piece = Cast<AQRPowerPiece>(Machine);
		const AQRCraftingBench* Bench = Cast<AQRCraftingBench>(Machine);
		const bool bLarge = Piece ? Piece->GetKind() == QRPower::Kind::Beacon : Bench && Bench->Crafting->bNeedsStabilizer;
		return QRUpkeep::Parts(State->bBroken, bLarge);
	}

	FString Bill(const AActor* Machine)
	{
		return FString::Printf(TEXT("%d x %s"), PartsFor(Machine), *FQRItemCatalog::DisplayNameOf(PartFor(Machine)).ToString());
	}

	bool Offers(const UQRInventoryComponent* Pack, AActor* Machine)
	{
		const FQRUpkeep* State = StateOf(Machine);
		if (!Pack || !State || !State->WantsService()) return false;
		const FName Part = PartFor(Machine);
		if (State->bBroken) return Pack->CountItem(Part) >= PartsFor(Machine);
		const UQRItemInstance* Held = Pack->HandSlot;
		return Held && Held->IsValid() && Held->Definition->ItemId == Part;
	}

	bool Mend(AActor* Machine, UQRInventoryComponent* From)
	{
		FQRUpkeep* State = StateOf(Machine);
		if (!State || !From || !Machine->HasAuthority() || !State->WantsService()) return false;
		const int32 Need = PartsFor(Machine);
		const FName Part = PartFor(Machine);
		if (From->CountItem(Part) < Need || !From->TryRemoveItem(Part, Need)) return false;
		State->Repair();
		UQRMissionDirector::Note(Machine, "Serviced");
		Machine->ForceNetUpdate();
		if (UQRPowerGridSubsystem* Grid = UQRPowerGridSubsystem::Get(Machine))
		{
			Grid->MarkDirty();   // a relay carries the line again
			Grid->Step();
		}
		return true;
	}

	FString Note(AActor* Machine)
	{
		const FQRUpkeep* State = StateOf(Machine);
		if (!State || !State->WantsService()) return FString();
		if (State->bBroken) return TEXT("broken down, needs ") + Bill(Machine);
		return FString::Printf(TEXT("%d %% worn. Hold a %s and press F to service it"), int32(State->Wear),
			*FQRItemCatalog::DisplayNameOf(PartFor(Machine)).ToString());
	}

	FString Broke(const TArray<TWeakObjectPtr<AActor>>& Machines, bool bAsleep)
	{
		TArray<FString> Told;
		const AActor* Only = nullptr;
		for (const TWeakObjectPtr<AActor>& Entry : Machines)
			if (const AActor* Machine = Entry.Get())
			{
				Told.Add(NameOf(Machine));
				Only = Machine;
			}
		if (Told.IsEmpty()) return FString();
		FString Line = bAsleep ? TEXT("Broken down overnight: ") : TEXT("Broken down: ");
		Line += FString::Join(Told, TEXT(", "));
		return Told.Num() == 1 ? Line + TEXT(". It needs ") + Bill(Only) + TEXT(".") : Line + TEXT(".");
	}
}
