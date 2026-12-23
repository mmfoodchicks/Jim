#include "QRCraftingComponent.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRStationBase.h"
#include "QRDepotComponent.h"
#include "QRItemInstance.h"
#include "QRCampFood.h"
#include "QRCartridgeRules.h"
#include "QRDismantle.h"
#include "QRFuelRules.h"
#include "QRResearchComponent.h"
#include "QRMicroResearchRules.h"
#include "QRPowerRules.h"
#include "QRStandInRules.h"
#include "QRItemCatalog.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"
#include "UObject/UnrealType.h"

UQRCraftingComponent::UQRCraftingComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.1f; // 10 Hz is plenty for a craft timer
	SetIsReplicatedByDefault(true);
}

void UQRCraftingComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UQRCraftingComponent, RecipeQueue);
	DOREPLIFETIME(UQRCraftingComponent, CurrentRecipeId);
	DOREPLIFETIME(UQRCraftingComponent, CurrentTaskTimeRemaining);
	DOREPLIFETIME(UQRCraftingComponent, CurrentTaskTotalTime);
	DOREPLIFETIME(UQRCraftingComponent, bIsBlocked);
	DOREPLIFETIME(UQRCraftingComponent, BlockerReason);
	DOREPLIFETIME(UQRCraftingComponent, FuelSeconds);
	DOREPLIFETIME(UQRCraftingComponent, PowerState);
	DOREPLIFETIME(UQRCraftingComponent, PowerPercent);
	DOREPLIFETIME(UQRCraftingComponent, Upkeep);
	DOREPLIFETIME(UQRCraftingComponent, bStabilizerFitted);
}

void UQRCraftingComponent::SetPower(uint8 NewState, float Ratio)
{
	PowerState   = NewState;
	PowerPercent = uint8(FMath::Clamp(FMath::RoundToInt(Ratio * 100.0f), 0, 100));
}

float UQRCraftingComponent::GetPowerRate() const
{
	if (Upkeep.bBroken) return 0.0f;
	return QRPower::BenchRate(QRPower::Need(PowerNeed), QRPower::State(PowerState), float(PowerPercent) / 100.0f);
}

float UQRCraftingComponent::GetPowerDrawKW() const
{
	if (PowerNeed == 0 || Upkeep.bBroken) return 0.0f;
	return PowerLoadKW * (CurrentRecipeId.IsNone() ? QRPower::IdleShare : 1.0f);
}

float UQRCraftingComponent::GetStandbyKW() const
{
	return PowerNeed == 0 || Upkeep.bBroken ? 0.0f : PowerLoadKW * QRPower::IdleShare;
}

FText UQRCraftingComponent::GetPowerLine() const
{
	if (Upkeep.bBroken)
		return FText::FromString(FString::Printf(TEXT("Broken down. Press F at it with %d x %s in your pack."),
			QRUpkeep::Parts(true, bNeedsStabilizer), *FQRItemCatalog::DisplayNameOf(SparePart).ToString()));
	if (PowerNeed == 0) return FText::GetEmpty();
	const QRPower::State Now = QRPower::State(PowerState);
	FString Line = FString(ANSI_TO_TCHAR(QRPower::StateWord(Now)));
	if (Now == QRPower::State::Brownout) Line += FString::Printf(TEXT(" (%d %% of what the grid needs)"), int32(PowerPercent));
	Line += TEXT(". ");
	Line += ANSI_TO_TCHAR(QRPower::Advice(QRPower::Need(PowerNeed), Now));
	return FText::FromString(Line);
}

static bool QRIsInReach(const UActorComponent* Inv, const AActor* Bench, float MaxDistCm);

namespace QRCraftFuel
{
	// Colony studies that add to what a recipe puts out (QRMicroResearchRules.h).
	static FName YieldStudy(FName OutputId)
	{
		static const FName Leather(TEXT("HarvestYield_Leather"));
		static const FName Filter(TEXT("WaterFilterRate"));
		static const FName Sheet(TEXT("MAT_LEATHER_SHEET"));
		static const FName Pellets(TEXT("CON_FILTER_PELLETS_POUCH"));
		static const FName Membrane(TEXT("CON_FILTER_MEMBRANE"));
		static const FName Insert(TEXT("CON_FILTER_INSERT"));
		if (OutputId == Sheet) return Leather;
		if (OutputId == Pellets || OutputId == Membrane || OutputId == Insert) return Filter;
		return NAME_None;
	}

	// What one unit of Id is worth in a fire of this kind (0 = not fuel).
	static float Worth(FName Id, int32 FireKind)
	{
		const FString Text = Id.ToString();
		return QRFuel::Seconds(std::string_view(TCHAR_TO_ANSI(*Text)), QRFuel::Fire(FireKind));
	}
}

float UQRCraftingComponent::GetFuelSeconds() const
{
	return (GetOwner() && GetOwner()->HasAuthority()) ? FuelExact : FuelSeconds;
}

void UQRCraftingComponent::OnRep_FuelSeconds()
{
	OnFuelChanged.Broadcast();
}

void UQRCraftingComponent::PublishFuel(bool bForce)
{
	// Guests get the figure in steps; lighting and going out at once.
	if (bForce || (FuelExact > 0.0f) != (FuelSeconds > 0.0f) || FMath::Abs(FuelExact - FuelSeconds) >= 3.0f)
	{
		FuelSeconds = FuelExact;
		OnFuelChanged.Broadcast();
	}
}

void UQRCraftingComponent::SetFuel(float Seconds)
{
	if (!GetOwner() || !GetOwner()->HasAuthority()) return;
	FuelExact = FMath::Clamp(Seconds, 0.0f, QRFuel::MaxSeconds + 300.0f);
	PublishFuel(true);
}

FName UQRCraftingComponent::BestFuelIn(const UQRInventoryComponent* Pack) const
{
	if (!Pack || !NeedsFuel()) return NAME_None;
	const QRFuel::List Order = QRFuel::HandOrder(QRFuel::Fire(FireKind));
	for (int32 i = 0; i < Order.Num; ++i)
	{
		const FName Id(ANSI_TO_TCHAR(Order.Ids[i]));
		if (Pack->CountItem(Id) > 0) return Id;
	}
	return NAME_None;
}

bool UQRCraftingComponent::AddFuelFrom(UQRInventoryComponent* Pack, FName ItemId, FText& OutMessage)
{
	if (!GetOwner() || !GetOwner()->HasAuthority()) return false;
	if (!NeedsFuel())
	{
		OutMessage = FText::FromString(TEXT("This station needs no fuel."));
		return false;
	}
	if (!QRIsInReach(Pack, GetOwner(), MaxBoundInventoryDistanceCm + 200.0f))
	{
		OutMessage = FText::FromString(TEXT("Stand at the station to add fuel."));
		return false;
	}
	if (ItemId.IsNone()) ItemId = BestFuelIn(Pack);
	const float Worth = QRCraftFuel::Worth(ItemId, FireKind);
	if (ItemId.IsNone() || Worth <= 0.0f || Pack->CountItem(ItemId) <= 0)
	{
		OutMessage = FText::FromString(TEXT("You carry nothing that burns. Sticks off the ground will do."));
		return false;
	}
	if (!QRFuel::CanAdd(FuelExact))
	{
		OutMessage = FText::FromString(TEXT("The firebox is full."));
		return false;
	}
	if (!Pack->TryRemoveItem(ItemId, 1))
	{
		OutMessage = FText::FromString(TEXT("Put the fuel in your pack, not your hands."));
		return false;
	}
	FuelExact += Worth;
	PublishFuel(true);
	OutMessage = FText::FromString(TEXT("Fuel added."));
	return true;
}

bool UQRCraftingComponent::TryAutoRefuel()
{
	if (!NeedsFuel()) return true;
	TArray<UQRInventoryComponent*> Stores;
	GatherStockpiles(Stores);
	if (UQRInventoryComponent* Own = GetOwnerInventory()) Stores.Insert(Own, 0);
	const QRFuel::List Order = QRFuel::AutoOrder(QRFuel::Fire(FireKind));
	for (int32 i = 0; i < Order.Num; ++i)
	{
		const FName Id(ANSI_TO_TCHAR(Order.Ids[i]));
		for (UQRInventoryComponent* Store : Stores)
		{
			if (Store && Store->CountItem(Id) > 0 && Store->TryRemoveItem(Id, 1))
			{
				FuelExact += QRCraftFuel::Worth(Id, FireKind);
				PublishFuel(true);
				return true;
			}
		}
	}
	return false;
}

FName UQRCraftingComponent::StabilizerItemId()
{
	return FName(ANSI_TO_TCHAR(QRPower::StabilizerId));
}

FText UQRCraftingComponent::GetStabilizerLine() const
{
	if (!bNeedsStabilizer) return FText::GetEmpty();
	return FText::FromString(bStabilizerFitted
		? TEXT("Stabilizer bolted in (Inverter Module). It is not used up.")
		: TEXT("Needs a stabilizer: bolt in an Inverter Module. Ship wreckage holds them."));
}

bool UQRCraftingComponent::FitStabilizer(UQRInventoryComponent* Pack, FText& OutMessage)
{
	if (!GetOwner() || !GetOwner()->HasAuthority()) return false;
	if (!bNeedsStabilizer || bStabilizerFitted)
	{
		OutMessage = FText::FromString(bNeedsStabilizer ? TEXT("There is a stabilizer in it already.")
			: TEXT("This station takes no stabilizer."));
		return false;
	}
	if (!QRIsInReach(Pack, GetOwner(), MaxBoundInventoryDistanceCm + 200.0f))
	{
		OutMessage = FText::FromString(TEXT("Stand at the station to bolt it in."));
		return false;
	}
	if (Pack->CountItem(StabilizerItemId()) <= 0)
	{
		OutMessage = FText::FromString(TEXT("You carry no Inverter Module. Ship wreckage holds them."));
		return false;
	}
	if (!Pack->TryRemoveItem(StabilizerItemId(), 1))
	{
		OutMessage = FText::FromString(TEXT("Put the Inverter Module in your pack, not your hands."));
		return false;
	}
	bStabilizerFitted = true;
	OutMessage = FText::FromString(TEXT("Stabilizer bolted in. You can take it out again."));
	return true;
}

bool UQRCraftingComponent::TakeStabilizer(UQRInventoryComponent* Pack, FText& OutMessage)
{
	if (!GetOwner() || !GetOwner()->HasAuthority()) return false;
	if (!bStabilizerFitted)
	{
		OutMessage = FText::FromString(TEXT("There is no stabilizer in it."));
		return false;
	}
	if (!QRIsInReach(Pack, GetOwner(), MaxBoundInventoryDistanceCm + 200.0f))
	{
		OutMessage = FText::FromString(TEXT("Stand at the station to take it out."));
		return false;
	}
	if (!CurrentRecipeId.IsNone())
	{
		OutMessage = FText::FromString(TEXT("Not while it works. Let it finish or cancel the task."));
		return false;
	}
	UQRItemDefinition* Def = FindItemDefinition(StabilizerItemId());
	if (!Def)
	{
		OutMessage = FText::FromString(TEXT("The Inverter Module is not in the item list. Run the data update."));
		return false;
	}
	// Out of the station first, so it can never be in two places.
	bStabilizerFitted = false;
	int32 Remainder = 1;
	Pack->TryAddByDefinition(Def, 1, Remainder);
	if (Remainder > 0) EmitOverflow(StabilizerItemId(), 1);
	OutMessage = FText::FromString(Remainder > 0
		? TEXT("Your pack is full. The stabilizer lies at the station.") : TEXT("Stabilizer taken out."));
	return true;
}

FText UQRCraftingComponent::RunCommand(FName Command, FName Arg, UQRInventoryComponent* Requester, bool& bOutOk)
{
	bOutOk = false;
	if (Command == CmdStabilizerFit() || Command == CmdStabilizerTake())
	{
		FText Message;
		bOutOk = Command == CmdStabilizerFit() ? FitStabilizer(Requester, Message) : TakeStabilizer(Requester, Message);
		return Message;
	}
	if (Command == CmdFuelAdd())
	{
		FText Message;
		bOutOk = AddFuelFrom(Requester, Arg, Message);
		return Message;
	}
	return OnBenchCommand.IsBound() ? OnBenchCommand.Execute(Command, Arg, Requester, bOutOk)
		: FText::FromString(TEXT("This station can't do that."));
}

void UQRCraftingComponent::BeginPlay()
{
	Super::BeginPlay();

	// Slice 6 (S6-1): benches no longer need the table wired by hand on a
	// Blueprint -- load the imported DT_Recipes when nothing is set.
	if (!RecipeTable)
	{
		RecipeTable = LoadObject<UDataTable>(nullptr,
			TEXT("/Game/QuietRift/Data/DT_Recipes.DT_Recipes"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	// The widget and FindRecipeRow read rows as FQRRecipeTableRow; a table
	// imported with another struct would be read as garbage.
	if (RecipeTable && !(RecipeTable->GetRowStruct()
		&& RecipeTable->GetRowStruct()->IsChildOf(FQRRecipeTableRow::StaticStruct())))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Crafting] %s: recipe table %s has the wrong row struct; "
			"re-run qr_import_datatables.py run(overwrite=True)."),
			*GetNameSafe(GetOwner()), *GetNameSafe(RecipeTable));
		RecipeTable = nullptr;
	}
	if (!RecipeTable)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Crafting] %s has no recipe table. Run qr_import_datatables.py "
			"run(overwrite=True) in the editor."), *GetNameSafe(GetOwner()));
	}
}

const FQRRecipeTableRow* UQRCraftingComponent::FindRecipeRow(FName RecipeId) const
{
	if (RecipeId.IsNone()) return nullptr;
	if (RecipeTable)
	{
		if (const FQRRecipeTableRow* Row = RecipeTable->FindRow<FQRRecipeTableRow>(RecipeId, TEXT("QRCraft"), false))
		{
			return Row;
		}
	}
	return GetBuiltinRecipes().Find(RecipeId);
}

TArray<FName> UQRCraftingComponent::GetAllRecipeIds() const
{
	TArray<FName> Out;
	if (RecipeTable)
	{
		Out = RecipeTable->GetRowNames();
	}
	for (const TPair<FName, FQRRecipeTableRow>& Pair : GetBuiltinRecipes())
	{
		Out.AddUnique(Pair.Key);
	}
	return Out;
}

// Primitive tier, crafted in the hands (Station.Hand). Researched by
// DISCOVERY, not points: picking up fiber, stone and sticks unlocks the
// TN_PRIM_* nodes in UQRResearchComponent (Vintage Story / Green Hell
// style -- you learn knapping by holding a stone). Ids mirror the rows
// qr_append_primitive_survival.py writes to DT_Recipes.csv, so the
// imported table and these agree; the table wins if both exist.
const TMap<FName, FQRRecipeTableRow>& UQRCraftingComponent::GetBuiltinRecipes()
{
	static TMap<FName, FQRRecipeTableRow> Recipes;
	static bool bBuilt = false;
	if (bBuilt) return Recipes;
	bBuilt = true;

	struct FIn { const TCHAR* Id; int32 Qty; };
	struct FDef
	{
		const TCHAR* RecipeId;
		const TCHAR* Display;
		const TCHAR* Node;
		const TCHAR* Output;
		int32 OutQty;
		float Seconds;
		TArray<FIn> Inputs;
	};
	static const FDef Defs[] = {
		{ TEXT("RC_HAND_FIBER_SLING"), TEXT("Weave Fiber Sling"), TEXT("TN_PRIM_CORDAGE"), TEXT("PACK_FIBER_SLING"), 1, 5.f,
			{ { TEXT("MAT_FIBER_BUNDLE"), 4 } } },
		{ TEXT("RC_HAND_BINDING_ROPE"), TEXT("Twist Cordage"),      TEXT("TN_PRIM_CORDAGE"),  TEXT("MAT_BINDING_ROPE"), 1, 3.0f,
			{ { TEXT("MAT_FIBER_BUNDLE"), 3 } } },
		// First aid from the same fiber and sticks (qr_append_medical_combat.py).
		{ TEXT("RC_HAND_BANDAGE"),      TEXT("Bandage"),            TEXT("TN_PRIM_CORDAGE"),  TEXT("MED_BANDAGE"),      1, 4.0f,
			{ { TEXT("MAT_FIBER_BUNDLE"), 2 } } },
		{ TEXT("RC_HAND_SPLINT"),       TEXT("Splint"),             TEXT("TN_PRIM_CORDAGE"),  TEXT("MED_SPLINT"),       1, 6.0f,
			{ { TEXT("MAT_BRANCH"), 2 }, { TEXT("MAT_BINDING_ROPE"), 1 } } },
		{ TEXT("RC_HAND_STONE_FLAKE"),  TEXT("Knap a Stone Flake"), TEXT("TN_PRIM_KNAPPING"), TEXT("TOL_STONE_FLAKE"),  1, 4.0f,
			{ { TEXT("MAT_SPARKSTONE_SHARD"), 1 }, { TEXT("MAT_STONE_CHUNK"), 1 } } },
		// Light in the hand (qr_append_light_items.py).
		{ TEXT("RC_HAND_RESIN_TORCH"),  TEXT("Resin Torch"),        TEXT("TN_PRIM_FIRE"),     TEXT("TOL_RESIN_TORCH"),  1, 6.0f,
			{ { TEXT("MAT_BRANCH"), 1 }, { TEXT("MAT_FIBER_BUNDLE"), 1 }, { TEXT("MAT_RESIN_NODULE"), 1 } } },
		{ TEXT("RC_HAND_WOOD_CLUB"),    TEXT("Wooden Club"),        TEXT("TN_PRIM_CORDAGE"),  TEXT("WPN_WOOD_CLUB"),    1, 5.0f,
			{ { TEXT("MAT_BRANCH"), 4 }, { TEXT("MAT_BINDING_ROPE"), 1 } } },
		{ TEXT("RC_HAND_STONE_AXE"),    TEXT("Stone Axe"),          TEXT("TN_PRIM_HAFTING"),  TEXT("WPN_STONE_AXE"),    1, 8.0f,
			{ { TEXT("MAT_BRANCH"), 2 }, { TEXT("MAT_STONE_CHUNK"), 2 }, { TEXT("MAT_BINDING_ROPE"), 1 } } },
		{ TEXT("RC_HAND_STONE_PICK"),   TEXT("Stone Pick"),         TEXT("TN_PRIM_HAFTING"),  TEXT("TOL_STONE_PICK"),   1, 8.0f,
			{ { TEXT("MAT_BRANCH"), 2 }, { TEXT("MAT_STONE_CHUNK"), 3 }, { TEXT("MAT_BINDING_ROPE"), 1 } } },
		{ TEXT("RC_HAND_STONE_SPEAR"),  TEXT("Stone Spear"),        TEXT("TN_PRIM_HAFTING"),  TEXT("WPN_STONE_SPEAR"),  1, 8.0f,
			{ { TEXT("MAT_BRANCH"), 4 }, { TEXT("MAT_SPARKSTONE_SHARD"), 1 }, { TEXT("MAT_BINDING_ROPE"), 1 } } },
	};

	const FGameplayTag HandTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Station.Hand")), false);
	for (const FDef& D : Defs)
	{
		FQRRecipeTableRow Row;
		Row.DisplayName        = FText::FromString(D.Display);
		Row.RequiredStation    = HandTag;
		Row.RequiredTier       = EQRTechTier::T0_Primitive;
		Row.RequiredTechNodeId = FName(D.Node);
		Row.OutputItemId       = FName(D.Output);
		Row.OutputQty          = D.OutQty;
		Row.CraftTimeSeconds   = D.Seconds;
		FName*  Ids[]  = { &Row.Ingredient1, &Row.Ingredient2, &Row.Ingredient3, &Row.Ingredient4 };
		int32*  Qtys[] = { &Row.Ingredient1Qty, &Row.Ingredient2Qty, &Row.Ingredient3Qty, &Row.Ingredient4Qty };
		for (int32 i = 0; i < D.Inputs.Num() && i < 4; ++i)
		{
			*Ids[i]  = FName(D.Inputs[i].Id);
			*Qtys[i] = D.Inputs[i].Qty;
		}
		Recipes.Add(FName(D.RecipeId), Row);
	}
	const auto Fire=FGameplayTag::RequestGameplayTag(FName(TEXT("Station.Cookfire")),false);
	if (Fire.IsValid())
	{
		for (const auto& Food : QRCampFood::Ingredients)
		{
			FQRRecipeTableRow Row;
			Row.DisplayName=FText::FromString(ANSI_TO_TCHAR(Food.Dish));
			Row.RequiredStation=Fire;
			Row.RequiredTier=EQRTechTier::T0_Primitive;
			Row.RequiredTechNodeId=TEXT("TN_PRIM_FIRE");
			Row.OutputItemId=TEXT("FOD_CAMP_ROAST");
			Row.OutputQty=Food.Roasts;
			Row.CraftTimeSeconds=6.f;
			Row.Ingredient1=FName(Food.Id);
			Row.Ingredient1Qty=Food.Count;
			Recipes.Add(FName(*(FString(TEXT("RC_FIRE_ROAST_"))+Row.Ingredient1.ToString())),Row);
		}
	}
	return Recipes;
}

UQRInventoryComponent* UQRCraftingComponent::GetOwnerInventory() const
{
	if (AActor* O = GetOwner())
	{
		return O->FindComponentByClass<UQRInventoryComponent>();
	}
	return nullptr;
}

// F6-7: a bound player inventory only counts while its owner stands at
// the bench. Walk away and the queue runs on bench storage alone, and
// finished items land in the bench instead of teleporting to the player.
static bool QRIsInReach(const UActorComponent* Inv, const AActor* Bench, float MaxDistCm)
{
	if (!Inv) return false;
	const AActor* InvOwner = Inv->GetOwner();
	if (!InvOwner || !Bench || InvOwner == Bench || MaxDistCm <= 0.0f) return true;
	return FVector::DistSquared(InvOwner->GetActorLocation(), Bench->GetActorLocation()) <= FMath::Square(MaxDistCm);
}

// Swap the pocket for the length of one operation, then put the bound
// one back (see bPocketScoped).
struct UQRCraftingComponent::FPocketScope
{
	const UQRCraftingComponent& Comp;
	const bool bWas;
	const TWeakObjectPtr<UQRInventoryComponent> Was;
	FPocketScope(const UQRCraftingComponent& InComp, bool bScope, UQRInventoryComponent* Pocket)
		: Comp(InComp), bWas(InComp.bPocketScoped), Was(InComp.ScopedPocket)
	{
		if (bScope)
		{
			Comp.bPocketScoped = true;
			Comp.ScopedPocket  = Pocket;
		}
	}
	~FPocketScope()
	{
		Comp.bPocketScoped = bWas;
		Comp.ScopedPocket  = Was;
	}
};

UQRInventoryComponent* UQRCraftingComponent::GetReachableInput() const
{
	// A task with a named requester never falls back to someone else's
	// pack: if that player left, the bench's own storage is what remains.
	UQRInventoryComponent* Pocket = bPocketScoped ? ScopedPocket.Get() : InputInventory.Get();
	return QRIsInReach(Pocket, GetOwner(), MaxBoundInventoryDistanceCm) ? Pocket : nullptr;
}

UQRInventoryComponent* UQRCraftingComponent::GetReachableOutput() const
{
	UQRInventoryComponent* Pocket = bPocketScoped ? ScopedPocket.Get() : OutputInventory.Get();
	return QRIsInReach(Pocket, GetOwner(), MaxBoundInventoryDistanceCm) ? Pocket : nullptr;
}

void UQRCraftingComponent::GatherStockpiles(TArray<UQRInventoryComponent*>& Out) const
{
	Out.Reset();
	if (CollectStockpiles.IsBound()) CollectStockpiles.Execute(Out);
	// Never the pocket or the bench's own storage twice.
	const UQRInventoryComponent* Pocket = GetReachableInput();
	const UQRInventoryComponent* Own = GetOwnerInventory();
	Out.RemoveAll([Pocket, Own](const UQRInventoryComponent* Store)
	{
		return !Store || Store == Pocket || Store == Own;
	});
}

UQRInventoryComponent* UQRCraftingComponent::RequesterInventory() const
{
	if (InputInventory) return InputInventory.Get();
	return GetOwnerInventory();
}

bool UQRCraftingComponent::RelayReaches(const UQRCraftingComponent* Target) const
{
	if (!Target || !Target->GetOwner() || !GetOwner()) return false;
	if (Target == this || Target->GetOwner() == GetOwner()) return true;
	// A relay only speaks for a player's own pawn, never bench to bench.
	if (!RequesterInventory() || RequesterInventory()->GetOwner() != GetOwner()) return false;
	// Never another player's hands: their crafter has no reach limit and
	// pays from their pack, so a guest could craft out of it or cancel it.
	if (Target->GetOwner()->IsA<APawn>()) return false;
	return Target->IsWithinReachOf(*GetOwner());
}

bool UQRCraftingComponent::IsWithinReachOf(const AActor& Who) const
{
	const AActor* Here = GetOwner();
	// The bench's own reach, plus slack for a guest's lag.
	const float Reach = MaxBoundInventoryDistanceCm;
	return IsValid(Here) && (Here == &Who || Reach <= 0.0f ||
		FVector::DistSquared(Who.GetActorLocation(), Here->GetActorLocation()) <= FMath::Square(Reach + 200.0f));
}

void UQRCraftingComponent::RequestQueue(FName RecipeId, UQRCraftingComponent* Relay)
{
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		FText Reason;
		UQRInventoryComponent* Asker = Relay ? Relay->RequesterInventory() : RequesterInventory();
		if (!QueueRecipeFor(RecipeId, Asker, Reason)) OnNotice.Broadcast(RecipeId, Reason, true);
		return;
	}
	// One more of the same is a press of its own; only cancelling waits for
	// the last press, or a quick second one would take the next task too.
	if (Relay) { if (const int32 Number = Relay->AskFor(nullptr)) Relay->Server_Queue(Number, this, RecipeId); }
	else OnNotice.Broadcast(RecipeId, FText::FromString(TEXT("Only the host can use this.")), true);
}

void UQRCraftingComponent::RequestCancel(bool bWholeQueue, UQRCraftingComponent* Relay)
{
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		if (bWholeQueue) ClearQueue();
		else CancelCurrentTask();
		return;
	}
	if (const int32 Number = Relay ? Relay->AskFor(this) : 0) Relay->Server_Cancel(Number, this, bWholeQueue);
}

int32 UQRCraftingComponent::AskFor(const UObject* Subject) const
{
	UQRInventoryComponent* Mine = RequesterInventory();
	return Mine ? Mine->Ask(Subject) : 0;
}

bool UQRCraftingComponent::MayDo(int32 Number) const
{
	UQRInventoryComponent* Mine = RequesterInventory();
	return Mine && Mine->Accept(Number);
}

void UQRCraftingComponent::RequestCommand(FName Command, FName Arg, UQRCraftingComponent* Relay)
{
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		bool bOk = false;
		UQRInventoryComponent* Asker = Relay ? Relay->RequesterInventory() : RequesterInventory();
		const FText Message = RunCommand(Command, Arg, Asker, bOk);
		OnNotice.Broadcast(Command, Message, !bOk);
		return;
	}
	if (Relay) { if (const int32 Number = Relay->AskFor(nullptr)) Relay->Server_Command(Number, this, Command, Arg); }
	else OnNotice.Broadcast(Command, FText::FromString(TEXT("Only the host can use this.")), true);
}

void UQRCraftingComponent::Server_Queue_Implementation(int32 Number, UQRCraftingComponent* Target, FName RecipeId)
{
	if (!MayDo(Number)) return;
	FText Reason = FText::FromString(TEXT("Stand at the station to use it."));
	if (RelayReaches(Target) && Target->QueueRecipeFor(RecipeId, RequesterInventory(), Reason)) return;
	Client_Notice(Target, RecipeId, Reason, true);
}

void UQRCraftingComponent::Server_Cancel_Implementation(int32 Number, UQRCraftingComponent* Target, bool bWholeQueue)
{
	if (!MayDo(Number)) return;
	if (!RelayReaches(Target))
	{
		Client_Notice(Target, NAME_None, FText::FromString(TEXT("Stand at the station to use it.")), true);
		return;
	}
	if (bWholeQueue) Target->ClearQueue();
	else Target->CancelCurrentTask();
}

void UQRCraftingComponent::Server_Command_Implementation(int32 Number, UQRCraftingComponent* Target, FName Command, FName Arg)
{
	if (!MayDo(Number)) return;
	if (!RelayReaches(Target))
	{
		Client_Notice(Target, Command, FText::FromString(TEXT("Stand at the station to use it.")), true);
		return;
	}
	bool bOk = false;
	const FText Message = Target->RunCommand(Command, Arg, RequesterInventory(), bOk);
	Client_Notice(Target, Command, Message, !bOk);
}

void UQRCraftingComponent::Client_Notice_Implementation(UQRCraftingComponent* Target, FName RecipeOrCommand,
	const FText& Message, bool bFailed)
{
	// Target can be null on the guest when the bench has gone out of
	// relevance; the relay still hears it.
	UQRCraftingComponent* Listener = Target ? Target : this;
	Listener->OnNotice.Broadcast(RecipeOrCommand, Message, bFailed);
	if (bFailed) Listener->OnFailed.Broadcast(RecipeOrCommand, Message);
}

void UQRCraftingComponent::EmitOverflow(FName ItemId, int32 Quantity)
{
	if (ItemId.IsNone() || Quantity <= 0) return;
	if (OnOverflow.IsBound())
	{
		OnOverflow.Broadcast(ItemId, Quantity);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRCraft] No room for %d x %s and no ground drop bound -- lost"),
			Quantity, *ItemId.ToString());
	}
}

UQRItemDefinition* UQRCraftingComponent::FindItemDefinition(FName ItemId) const
{
	if (ItemId.IsNone()) return nullptr;

	// Optional project table first: reflection-based so any row struct
	// with a UPROPERTY ObjectPtr column named "Definition" works.
	if (ItemDefinitionTable)
	{
		if (uint8* RowPtr = ItemDefinitionTable->FindRowUnchecked(ItemId))
		{
			const UScriptStruct* RowStruct = ItemDefinitionTable->GetRowStruct();
			FProperty* DefProp = RowStruct ? RowStruct->FindPropertyByName(TEXT("Definition")) : nullptr;
			if (FObjectPropertyBase* ObjProp = CastField<FObjectPropertyBase>(DefProp))
			{
				UObject* Obj = ObjProp->GetObjectPropertyValue(ObjProp->ContainerPtrToValuePtr<void>(RowPtr));
				if (UQRItemDefinition* Def = Cast<UQRItemDefinition>(Obj))
				{
					return Def;
				}
			}
		}
	}

	// No table (the shipped setup) or a miss: the shared id lookup.
	return UQRItemDefinition::FindById(ItemId);
}

float UQRCraftingComponent::GetCurrentProgress01() const
{
	if (CurrentTaskTotalTime <= 0.0f) return 0.0f;
	return FMath::Clamp(1.0f - (CurrentTaskTimeRemaining / CurrentTaskTotalTime), 0.0f, 1.0f);
}

void UQRCraftingComponent::SetBlocker(const FText& Reason)
{
	bIsBlocked = true;
	BlockerReason = Reason;
}

void UQRCraftingComponent::ClearBlocker()
{
	bIsBlocked = false;
	BlockerReason = FText::GetEmpty();
}

bool UQRCraftingComponent::QueueRecipe(FName RecipeId)
{
	// Station + research are checked here so the queue never holds a
	// recipe that can't run at this bench; ingredients are checked when
	// it reaches the head (players queue while still gathering).
	FText Reason;
	if (!QueueRecipeFor(RecipeId, nullptr, Reason))
	{
		OnFailed.Broadcast(RecipeId, Reason);
		return false;
	}
	return true;
}

bool UQRCraftingComponent::QueueRecipeFor(FName RecipeId, UQRInventoryComponent* Requester, FText& OutReason)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		OutReason = FText::FromString(TEXT("Only the host can use this."));
		return false;
	}
	const bool bApart = FQRApart::IsJob(RecipeId);
	if (!bApart)
	{
		if (!IsRecipeAvailable(RecipeId, OutReason)) return false;
		const FQRRecipeTableRow* Row = FindRecipeRow(RecipeId);
		if (Row && Row->bNPCOnly && Requester)
		{
			OutReason = FText::FromString(TEXT("Only the crew can make that."));
			return false;
		}
	}
	if (RecipeQueue.Num() >= MaxQueued)
	{
		OutReason = FText::FromString(TEXT("The queue is full. Wait for something to finish."));
		return false;
	}
	if (bApart)
	{
		// Last, because it takes the thing out of the pack.
		if (!LayOnBench(RecipeId, Requester, OutReason)) return false;
		RecipeId = FQRApart::JobFor(FQRApart::ItemOf(RecipeId));
	}
	// Keep the requester list in step even if the queue was restored from
	// a save (which carries no requesters).
	QueueRequesters.SetNum(RecipeQueue.Num());
	RecipeQueue.Add(RecipeId);
	QueueRequesters.Add(Requester);
	OutReason = FText::GetEmpty();
	return true;
}

void UQRCraftingComponent::CancelCurrentTask()
{
	// Refund the in-flight recipe's consumed ingredients — cancelling
	// used to silently destroy them (they were consumed at start).
	if (FQRApart::IsJob(CurrentRecipeId))
	{
		GiveBack(LiftFromBench(FQRApart::ItemOf(CurrentRecipeId)),
			bTaskHasRequester ? TaskRequester.Get() : InputInventory.Get());
	}
	else if (!CurrentRecipeId.IsNone())
	{
		// Back to whoever paid, if they are still at the bench.
		FPocketScope Scope(*this, bTaskHasRequester, TaskRequester.Get());
		if (!TaskPaid.IsEmpty())
		{
			for (const TPair<FName, int32>& Pair : TaskPaid) DepositToInputs(Pair.Key, Pair.Value);
		}
		else if (const FQRRecipeTableRow* Row = FindRecipeRow(CurrentRecipeId))
		{
			for (const FQRRecipeIngredient& Ing : Row->GetIngredients())
			{
				if (!Ing.bIsReusable)
				{
					DepositToInputs(Ing.ItemId, Ing.Quantity, Row->OutputItemId==TEXT("FOD_CAMP_ROAST") ? RoastSpoil : 0.f);
				}
			}
		}
	}
	ResetTask();
	ClearBlocker();
}

void UQRCraftingComponent::ResetTask()
{
	CurrentRecipeId = NAME_None;
	CurrentTaskTimeRemaining = 0.0f;
	CurrentTaskTotalTime = 0.0f;
	bTaskHasRequester = false;
	TaskRequester.Reset();
	TaskPaid.Reset();
}

void UQRCraftingComponent::CapturePaid(TMap<FName, int32>& Out) const
{
	Out.Reset();
	for (const TPair<FName, int32>& Pair : TaskPaid) Out.FindOrAdd(Pair.Key) += Pair.Value;
}

void UQRCraftingComponent::RestorePaid(const TMap<FName, int32>& In)
{
	TaskPaid.Reset();
	for (const TPair<FName, int32>& Pair : In)
		if (!Pair.Key.IsNone() && Pair.Value > 0) TaskPaid.Emplace(Pair.Key, Pair.Value);
}

void UQRCraftingComponent::ClearQueue()
{
	// The task in hand first: of two things of a kind, the first one is its.
	CancelCurrentTask();
	QueueRequesters.SetNum(RecipeQueue.Num());
	for (int32 I = 0; I < RecipeQueue.Num(); ++I)
	{
		if (!FQRApart::IsJob(RecipeQueue[I])) continue;
		GiveBack(LiftFromBench(FQRApart::ItemOf(RecipeQueue[I])),
			QueueRequesters[I].IsExplicitlyNull() ? InputInventory.Get() : QueueRequesters[I].Get());
	}
	RecipeQueue.Reset();
	QueueRequesters.Reset();
}

// ── Taking things apart ──────────────────────────────

bool UQRCraftingComponent::LayOnBench(FName Request, UQRInventoryComponent* Pack, FText& OutReason)
{
	// Only what lies in the pack: a gun in the hands keeps its count of rounds
	// in the hands, and nobody should lose the coat they are wearing to a slip.
	const FName ItemId = FQRApart::ItemOf(Request);
	const FGuid Which  = FQRApart::GuidOf(Request);
	UQRItemInstance* Thing = nullptr;
	int32 Have = 0;
	if (Pack && !ItemId.IsNone() && QRIsInReach(Pack, GetOwner(), MaxBoundInventoryDistanceCm + 200.0f))
	{
		for (UQRItemInstance* Item : Pack->Items)
		{
			if (!Item || !Item->IsValid() || Item->Definition->ItemId != ItemId) continue;
			// The one that was pointed at. Two stacks of loose parts may have
			// become one meanwhile, so for those any stack will do.
			const bool bPlain = Item->Durability < 0.0f && Item->LoadedRounds < 0 && Item->FittedParts.IsEmpty() && Item->LiquidML <= 0;
			if (Item->InstanceGuid == Which || (!Thing && bPlain)) Thing = Item;
		}
		// A batch is of one kind: rough and good rounds give different things.
		for (const UQRItemInstance* Item : Pack->Items)
		{
			if (Thing && Item && Item->IsValid() && Item->Definition->ItemId == ItemId && Item->GetLoad() == Thing->GetLoad()) Have += Item->Quantity;
		}
	}
	if (!Thing)
	{
		OutReason = FText::FromString(TEXT("It is not in your pack any more."));
		return false;
	}
	const FQRApart Out = FQRApart::Of(Thing);
	if (!Out.Possible())
	{
		OutReason = Out.Reason;
		return false;
	}
	const FGameplayTag Wanted = FGameplayTag::RequestGameplayTag(Out.Station, false);
	if (!Wanted.IsValid() || GetEffectiveStationTag() != Wanted)
	{
		OutReason = FText::FromString(FString::Printf(TEXT("That comes apart at: %s."), *StationDisplayName(Wanted)));
		return false;
	}
	if (Have < Out.Batch)
	{
		OutReason = FText::FromString(FString::Printf(TEXT("They go in %d at a time. You have %d."), Out.Batch, Have));
		return false;
	}

	UQRItemInstance* Mine = NewObject<UQRItemInstance>(this);
	Mine->Initialize(Thing->Definition, Out.Batch);
	Mine->CopyStateFrom(Thing);
	const bool bTaken = Out.Batch > 1 ? Pack->TakeLoad(ItemId, Mine->GetLoad(), Out.Batch) == Out.Batch : Pack->ConsumeInstance(Thing, 1);
	if (!bTaken)
	{
		OutReason = FText::FromString(TEXT("It is not in your pack any more."));
		return false;
	}
	BenchThings.Add(Mine);
	return true;
}

UQRItemInstance* UQRCraftingComponent::LiftFromBench(FName ItemId)
{
	for (int32 I = 0; I < BenchThings.Num(); ++I)
	{
		UQRItemInstance* Thing = BenchThings[I];
		if (!Thing || !Thing->Definition || Thing->Definition->ItemId != ItemId) continue;
		BenchThings.RemoveAt(I);
		return Thing;
	}
	return nullptr;
}

void UQRCraftingComponent::GiveBack(UQRItemInstance* Thing, UQRInventoryComponent* Pack)
{
	if (!Thing || !Thing->IsValid()) return;
	int32 Left = Thing->Quantity;
	if (Pack && QRIsInReach(Pack, GetOwner(), MaxBoundInventoryDistanceCm)) Pack->TryAddItem(Thing, Left);
	Thing->Quantity = FMath::Clamp(Left, 0, Thing->Quantity);
	if (Thing->Quantity > 0 && !OnSpill.ExecuteIfBound(Thing))
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRCraft] No room for %s and no ground drop bound -- lost"),
			*Thing->Definition->ItemId.ToString());
	}
}

void UQRCraftingComponent::StartApart(FName Job, bool bAsked, UQRInventoryComponent* Asker)
{
	const FName ItemId = FQRApart::ItemOf(Job);
	const TObjectPtr<UQRItemInstance>* Thing = BenchThings.FindByPredicate([ItemId](const UQRItemInstance* One)
	{
		return One && One->Definition && One->Definition->ItemId == ItemId;
	});
	if (!Thing)
	{
		RecipeQueue.RemoveAt(0);
		if (QueueRequesters.Num() > 0) QueueRequesters.RemoveAt(0);
		OnFailed.Broadcast(Job, FText::FromString(TEXT("It is not on the bench any more.")));
		return;
	}
	BeginTask(Job, FQRApart::Of(*Thing).Seconds, bAsked, Asker);
}

void UQRCraftingComponent::CompleteApart()
{
	UQRItemInstance* Thing = LiftFromBench(FQRApart::ItemOf(CurrentRecipeId));
	// To whoever queued it, if they are still at the bench; else the ground.
	FPocketScope Scope(*this, bTaskHasRequester, TaskRequester.Get());
	// The job is over before the parts are handed out. OnCompleted stays
	// silent: it means "something was made" to everyone who listens.
	ResetTask();
	if (!Thing) return;
	const FQRApart Out = FQRApart::Of(Thing);
	TArray<FName> Delivered;
	for (const FQRApartPart& Part : Out.Parts) DeliverOutput(Part.ItemId, Part.Count, Delivered);
	for (const FQRApartPart& Part : Out.Whole) DeliverOutput(Part.ItemId, Part.Count, Delivered, Part.Load);
}

void UQRCraftingComponent::RestoreBenchThings(const TArray<TObjectPtr<UQRItemInstance>>& Saved)
{
	BenchThings.Reset();
	for (const UQRItemInstance* Old : Saved)
	{
		if (!Old || !Old->IsValid()) continue;
		UQRItemInstance* Mine = NewObject<UQRItemInstance>(this);
		Mine->Initialize(Old->Definition, Old->Quantity);
		Mine->CopyStateFrom(Old);
		BenchThings.Add(Mine);
	}
	// Every job claims one thing of its kind, the task in hand first.
	TArray<TObjectPtr<UQRItemInstance>> Claimed;
	const auto Claims = [this, &Claimed](FName Job)
	{
		if (!FQRApart::IsJob(Job)) return true;
		UQRItemInstance* Thing = LiftFromBench(FQRApart::ItemOf(Job));
		if (Thing) Claimed.Add(Thing);
		return Thing != nullptr;
	};
	if (!Claims(CurrentRecipeId)) ResetTask();
	TArray<FName> Kept;
	for (const FName& Id : RecipeQueue)
	{
		if (Claims(Id)) Kept.Add(Id);
	}
	RecipeQueue = MoveTemp(Kept);
	QueueRequesters.Reset();   // a save names nobody
	SpillBenchThings();
	BenchThings = MoveTemp(Claimed);
}

void UQRCraftingComponent::SpillBenchThings()
{
	TArray<TObjectPtr<UQRItemInstance>> Things = MoveTemp(BenchThings);
	BenchThings.Reset();
	for (UQRItemInstance* Thing : Things) GiveBack(Thing, nullptr);
}

void UQRCraftingComponent::ForgetWork()
{
	ResetTask();
	ClearBlocker();
	RecipeQueue.Reset();
	QueueRequesters.Reset();
	BenchThings.Reset();
}

FString UQRCraftingComponent::StationDisplayName(const FGameplayTag& Tag)
{
	FString Leaf = Tag.ToString();
	int32 Dot = INDEX_NONE;
	if (Leaf.FindLastChar(TEXT('.'), Dot)) Leaf = Leaf.Mid(Dot + 1);
	FString Out;
	for (int32 i = 0; i < Leaf.Len(); ++i)
	{
		if (i > 0 && FChar::IsUpper(Leaf[i]) && !FChar::IsUpper(Leaf[i - 1])) Out.AppendChar(TEXT(' '));
		Out.AppendChar(Leaf[i]);
	}
	return Out;
}

FGameplayTag UQRCraftingComponent::GetEffectiveStationTag() const
{
	if (StationTag.IsValid()) return StationTag;
	if (const AQRStationBase* Station = Cast<AQRStationBase>(GetOwner()))
	{
		return Station->StationTag;
	}
	return FGameplayTag();
}

bool UQRCraftingComponent::IsRecipeForThisStation(FName RecipeId) const
{
	const FQRRecipeTableRow* Row = FindRecipeRow(RecipeId);
	if (!Row) return false;
	return !Row->RequiredStation.IsValid() || Row->RequiredStation == GetEffectiveStationTag();
}

bool UQRCraftingComponent::IsRecipeAvailable(FName RecipeId, FText& OutReason) const
{
	const FQRRecipeTableRow* Row = FindRecipeRow(RecipeId);
	if (!Row)
	{
		OutReason = FText::FromString(FString::Printf(TEXT("Unknown recipe %s"), *RecipeId.ToString()));
		return false;
	}

	if (Row->RequiredStation.IsValid() && Row->RequiredStation != GetEffectiveStationTag())
	{
		OutReason = FText::FromString(FString::Printf(TEXT("Needs a %s"),
			*StationDisplayName(Row->RequiredStation)));
		return false;
	}

	// Tech-node gate. The research component lives on the GameState. If no
	// research component exists (bare dev maps), crafting stays open so test
	// maps don't brick — with one, locked means locked. A row with no
	// RequiredTechNodeId is still gated by any node that lists it in its
	// UnlockedRecipeIds (2026-12-11: "everything should need researched").
	{
		const AGameStateBase* GS = GetWorld() ? GetWorld()->GetGameState() : nullptr;
		const UQRResearchComponent* Research = GS
			? GS->FindComponentByClass<UQRResearchComponent>() : nullptr;
		const FName NodeId = !Row->RequiredTechNodeId.IsNone() ? Row->RequiredTechNodeId
			: (Research ? Research->FindRecipeNode(RecipeId) : NAME_None);
		if (Research && !NodeId.IsNone() && !Research->IsTechUnlocked(NodeId)
			&& (AlsoOpenedByNode.IsNone() || !Research->IsTechUnlocked(AlsoOpenedByNode)))
		{
			const UQRTechNode* Node = Research->GetNodeDefinition(NodeId);
			const FString NodeName = Node ? Node->DisplayName.ToString() : NodeId.ToString();
			OutReason = FText::FromString(FString::Printf(TEXT("Requires research: %s"), *NodeName));
			return false;
		}
	}
	OutReason = FText::GetEmpty();
	return true;
}

bool UQRCraftingComponent::CanCraft(FName RecipeId, FText& OutReason) const
{
	if (!IsRecipeAvailable(RecipeId, OutReason)) return false;
	const FQRRecipeTableRow* Row = FindRecipeRow(RecipeId);
	return Row && HasAllIngredients(*Row, OutReason);
}

namespace QRCraftStandIn
{
	struct FOther
	{
		FName Uses;
		const QRStandIn::FRow* Row = nullptr;
	};

	// What may be taken for this thing, first choice first.
	static const TArray<FOther>& For(FName Wants)
	{
		static const TMap<FName, TArray<FOther>> Index = []()
		{
			TMap<FName, TArray<FOther>> Out;
			for (const QRStandIn::FRow& Row : QRStandIn::Rows)
			{
				FOther Other;
				Other.Uses = FName(ANSI_TO_TCHAR(Row.Uses));
				Other.Row = &Row;
				Out.FindOrAdd(FName(ANSI_TO_TCHAR(Row.Wants))).Add(Other);
			}
			return Out;
		}();
		static const TArray<FOther> Nothing;
		const TArray<FOther>* Found = Index.Find(Wants);
		return Found ? *Found : Nothing;
	}
}

namespace QRCraftRounds
{
	static bool Is(FName ItemId)
	{
		return QRCartridge::IsCartridge(std::string_view(TCHAR_TO_ANSI(*ItemId.ToString().ToUpper())));
	}
	// A kit is packed with good rounds only: it forgets how they were loaded,
	// so rough ones would come out of it as good.
	static int32 Count(const UQRInventoryComponent& Inv, FName ItemId)
	{
		return Is(ItemId) ? Inv.CountLoad(ItemId, NAME_None) : Inv.CountItem(ItemId);
	}
	static bool Take(UQRInventoryComponent& Inv, FName ItemId, int32 Quantity)
	{
		return Is(ItemId) ? Inv.TakeLoad(ItemId, NAME_None, Quantity) == Quantity : Inv.TryRemoveItem(ItemId, Quantity);
	}
}

FName UQRCraftingComponent::LoadOfRecipe(FName RecipeId)
{
	const QRCartridge::ELoad Load = QRCartridge::LoadOfRecipe(std::string_view(TCHAR_TO_ANSI(*RecipeId.ToString().ToUpper())));
	return Load == QRCartridge::ELoad::Good ? FName(NAME_None) : FName(QRCartridge::WordOf(Load).data());
}

FText UQRCraftingComponent::WantedName(FName ItemId)
{
	FString Line = FQRItemCatalog::DisplayNameOf(ItemId).ToString();
	if (QRCraftRounds::Is(ItemId)) return FText::FromString(TEXT("Good ") + Line);
	if (ItemId == TEXT("MAT_RAW_HIDE")) return FText::FromString(Line + TEXT(" or any common hide"));
	const TArray<QRCraftStandIn::FOther>& Others = QRCraftStandIn::For(ItemId);
	for (int32 Index = 0; Index < Others.Num(); ++Index)
		Line += (Index + 1 < Others.Num() ? TEXT(", ") : TEXT(" or ")) + FQRItemCatalog::DisplayNameOf(Others[Index].Uses).ToString();
	return FText::FromString(Line);
}

int32 UQRCraftingComponent::CountAvailable(FName ItemId) const
{
	int32 Total = CountPlain(ItemId);
	for (const QRCraftStandIn::FOther& Other : QRCraftStandIn::For(ItemId))
		Total += QRStandIn::Worth(*Other.Row, CountPlain(Other.Uses));
	return Total;
}

int32 UQRCraftingComponent::CountPlain(FName ItemId) const
{
	// Sum every reachable source: the bound input inventory (the
	// interacting player's pocket), the OWNER's own inventory (bench
	// Storage — where haulers deliver), and station depots. The old
	// InputInventory-only early return meant hauler-delivered stock at
	// the bench was invisible to CanCraft.
	int32 Total = 0;
	UQRInventoryComponent* Input = GetReachableInput();
	if (Input)
	{
		Total += QRCraftRounds::Count(*Input, ItemId);
	}
	if (UQRInventoryComponent* OwnerInv = GetOwnerInventory())
	{
		if (OwnerInv != Input) Total += QRCraftRounds::Count(*OwnerInv, ItemId);
	}
	if (const AQRStationBase* Station = Cast<AQRStationBase>(GetOwner()))
	{
		// Broad/empty tag so the station returns all depots; depots only
		// hold items they accept, so counting by id is safe.
		TArray<UQRDepotComponent*> Depots = Station->FindNearbyDepots(FGameplayTag());
		for (UQRDepotComponent* D : Depots)
		{
			if (D) Total += D->CountItem(ItemId);
		}
	}
	// Colony depots that reach this bench (2026-12-22): a log is one stack
	// and three cells, so nobody carries a recipe's worth in their pack.
	TArray<UQRInventoryComponent*> Stockpiles;
	GatherStockpiles(Stockpiles);
	for (const UQRInventoryComponent* Store : Stockpiles) Total += QRCraftRounds::Count(*Store, ItemId);
	return Total;
}

int32 UQRCraftingComponent::GetAvailableCountFor(FName ItemId, UQRInventoryComponent* Requester) const
{
	FPocketScope Scope(*this, Requester != nullptr, Requester);
	return CountAvailable(ItemId);
}

// Select the actual edible stack, even if the oldest stack in the grid
// has gone bad. A count by id alone would allow roasting spoiled meat.
static bool QRSelectRoast(FName Id,int32 Count,UQRInventoryComponent* Pack,UQRInventoryComponent* Storage,
	FText& Reason,float* ConsumeAndSaveSpoil=nullptr)
{
	// Count usable servings of the cut, which may sit in several stacks
	// (the pack first, then the fire's own storage).
	Count=FMath::Max(1,Count);
	TArray<TPair<UQRInventoryComponent*,UQRItemInstance*>> Stacks;
	int32 Found=0;
	for (auto* Inv : {Pack,Storage})
	{
		if (!Inv) continue;
		auto Take=[&](UQRItemInstance* Item)
		{
			if (Found>=Count || !Item || !Item->Definition || Item->Definition->ItemId!=Id ||
				Item->Quantity<=0 || !QRCampFood::Usable(Item->SpoilProgress)) return;
			Stacks.Add({Inv,Item});
			Found+=Item->Quantity;
		};
		for (UQRItemInstance* Item : Inv->Items) Take(Item);
		Take(Inv->HandSlot);
		Take(Inv->OffhandSlot);
	}
	if (Found<Count)
	{
		Reason=Count==1 ? FText::FromString(TEXT("Bring one unspoiled serving of the listed ingredient.")) :
			FText::FromString(FString::Printf(TEXT("Needs %d unspoiled servings of the listed ingredient. You have %d."),Count,Found));
		return false;
	}
	if (!ConsumeAndSaveSpoil) return true;
	// The roast is as old as the oldest serving that went into it.
	float Spoil=0.f;
	int32 Left=Count;
	for (const auto& Stack : Stacks)
	{
		if (Left<=0) break;
		const int32 Part=FMath::Min(Left,Stack.Value->Quantity);
		Spoil=FMath::Max(Spoil,Stack.Value->SpoilProgress);
		if (Stack.Key->ConsumeInstance(Stack.Value,Part)) Left-=Part;
	}
	*ConsumeAndSaveSpoil=Spoil;
	return Left<=0;
}

bool UQRCraftingComponent::HasAllIngredients(const FQRRecipeTableRow& Recipe, FText& OutReason) const
{
	if (Recipe.OutputItemId==TEXT("FOD_CAMP_ROAST"))
		return QRSelectRoast(Recipe.Ingredient1,Recipe.Ingredient1Qty,GetReachableInput(),GetOwnerInventory(),OutReason);
	const TArray<FQRRecipeIngredient> Ingredients = Recipe.GetIngredients();
	for (const FQRRecipeIngredient& Ing : Ingredients)
	{
		const int32 Avail = CountAvailable(Ing.ItemId);
		if (Avail < Ing.Quantity)
		{
			OutReason = FText::FromString(FString::Printf(
				TEXT("Missing %d x %s (have %d)"), Ing.Quantity, *WantedName(Ing.ItemId).ToString(), Avail));
			return false;
		}
	}
	OutReason = FText::GetEmpty();
	return true;
}

int32 UQRCraftingComponent::ConsumeFromInputs(FName ItemId, int32 Quantity)
{
	if (Quantity <= 0) return 0;

	// Drain sources in the same order CountAvailable sums them:
	// player pocket → owner (bench) storage → station depots.
	int32 Taken = 0;
	auto TakeFromInv = [&](UQRInventoryComponent* Inv)
	{
		if (!Inv || Taken >= Quantity) return;
		const int32 Avail  = QRCraftRounds::Count(*Inv, ItemId);
		const int32 ToTake = FMath::Min(Quantity - Taken, Avail);
		if (ToTake > 0 && QRCraftRounds::Take(*Inv, ItemId, ToTake))
		{
			Taken += ToTake;
		}
	};
	UQRInventoryComponent* Input = GetReachableInput();
	TakeFromInv(Input);
	if (UQRInventoryComponent* OwnerInv = GetOwnerInventory())
	{
		if (OwnerInv != Input) TakeFromInv(OwnerInv);
	}
	if (Taken >= Quantity) return Taken;

	TArray<UQRInventoryComponent*> Stockpiles;
	GatherStockpiles(Stockpiles);
	for (UQRInventoryComponent* Store : Stockpiles) TakeFromInv(Store);
	if (Taken >= Quantity) return Taken;

	if (AQRStationBase* Station = Cast<AQRStationBase>(GetOwner()))
	{
		// Station depot path: walk depots and withdraw the remainder.
		TArray<UQRDepotComponent*> Depots = Station->FindNearbyDepots(FGameplayTag());
		for (UQRDepotComponent* D : Depots)
		{
			if (!D) continue;
			while (Taken < Quantity)
			{
				UQRItemInstance* Out = D->WithdrawItem(ItemId, Quantity - Taken);
				if (!Out) break;
				Taken += Out->Quantity;
			}
			if (Taken >= Quantity) break;
		}
	}
	return Taken;
}

bool UQRCraftingComponent::ConsumeIngredients(const FQRRecipeTableRow& Recipe, FText& OutReason)
{
	TaskPaid.Reset();
	if (Recipe.OutputItemId==TEXT("FOD_CAMP_ROAST"))
		return QRSelectRoast(Recipe.Ingredient1,Recipe.Ingredient1Qty,GetReachableInput(),GetOwnerInventory(),OutReason,&RoastSpoil);
	return ConsumeList(Recipe.GetIngredients(), OutReason, &TaskPaid);
}

bool UQRCraftingComponent::TryConsumeItems(const TArray<FQRRecipeIngredient>& Items, FText& OutReason,
	UQRInventoryComponent* Requester)
{
	FPocketScope Scope(*this, Requester != nullptr, Requester);
	for (const FQRRecipeIngredient& Ing : Items)
	{
		const int32 Avail = CountAvailable(Ing.ItemId);
		if (Avail < Ing.Quantity)
		{
			OutReason = FText::FromString(FString::Printf(
				TEXT("Missing %d x %s (have %d)"), Ing.Quantity, *WantedName(Ing.ItemId).ToString(), Avail));
			return false;
		}
	}
	return ConsumeList(Items, OutReason);
}

bool UQRCraftingComponent::ConsumeList(const TArray<FQRRecipeIngredient>& Ingredients, FText& OutReason,
	TArray<TPair<FName, int32>>* OutPaid)
{
	// What we've taken so far, to give back on failure.
	TArray<TPair<FName, int32>> Paid;
	const auto Take = [this, &Paid](FName ItemId, int32 Pieces)
	{
		const int32 Got = ConsumeFromInputs(ItemId, Pieces);
		if (Got > 0) Paid.Emplace(ItemId, Got);
		return Got;
	};
	for (const FQRRecipeIngredient& Ing : Ingredients)
	{
		if (Ing.bIsReusable) continue; // verified present, not consumed
		// The thing itself first, then what stands in for it.
		int32 Missing = Ing.Quantity - Take(Ing.ItemId, Ing.Quantity);
		for (const QRCraftStandIn::FOther& Other : QRCraftStandIn::For(Ing.ItemId))
		{
			if (Missing <= 0) break;
			const int32 Pieces = QRStandIn::Pieces(*Other.Row, Missing, CountPlain(Other.Uses));
			if (Pieces > 0) Missing -= QRStandIn::Worth(*Other.Row, Take(Other.Uses, Pieces));
		}
		if (Missing > 0)
		{
			// Roll back: everything taken so far goes back, including the
			// partial take of THIS ingredient. Without this, a mid-recipe
			// failure (co-op race, depot withdrawn between check and consume)
			// silently ate the earlier ingredients.
			for (const TPair<FName, int32>& Pair : Paid)
			{
				DepositToInputs(Pair.Key, Pair.Value);
			}
			OutReason = FText::FromString(FString::Printf(
				TEXT("%d x %s went missing. Everything is back where it was"),
				Missing, *WantedName(Ing.ItemId).ToString()));
			return false;
		}
	}
	if (OutPaid) *OutPaid = MoveTemp(Paid);
	return true;
}

void UQRCraftingComponent::DepositToInputs(FName ItemId, int32 Quantity, float Spoil)
{
	if (ItemId.IsNone() || Quantity <= 0) return;

	UQRItemDefinition* Def = FindItemDefinition(ItemId);
	if (!Def)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[QRCraft] Rollback couldn't resolve definition for %d x %s — lost"),
			Quantity, *ItemId.ToString());
		return;
	}

	// F6-5: refunds go back where they can -- the player (if still at
	// the bench), bench storage, station depots -- and spill onto the
	// ground rather than vanish.
	int32 Left = Quantity;
	auto AddTo = [&](UQRInventoryComponent* Inv)
	{
		if (!Inv || Left <= 0) return;
		int32 Remainder = Left;
		if (Spoil>0.f)
		{
			auto* Refund=NewObject<UQRItemInstance>(Inv);
			Refund->Initialize(Def,Left);
			Refund->SpoilProgress=Spoil;
			Inv->TryAddItem(Refund,Remainder);
		}
		else Inv->TryAddByDefinition(Def, Left, Remainder);
		Left = FMath::Clamp(Remainder, 0, Left);
	};
	UQRInventoryComponent* Input = GetReachableInput();
	AddTo(Input);
	if (UQRInventoryComponent* OwnerInv = GetOwnerInventory())
	{
		if (OwnerInv != Input) AddTo(OwnerInv);
	}

	if (Left > 0)
	{
		if (AQRStationBase* Station = Cast<AQRStationBase>(GetOwner()))
		{
			TArray<UQRDepotComponent*> Depots = Station->FindNearbyDepots(FGameplayTag());
			// One instance across depots: a deposit takes what fits and leaves
			// the rest in Inst->Quantity for the next depot (S4-P14).
			UQRItemInstance* Inst = NewObject<UQRItemInstance>(this);
			Inst->Initialize(Def, Left);
			for (UQRDepotComponent* D : Depots)
			{
				if (!D) continue;
				D->DepositItem(Inst);
				if (Inst->Quantity <= 0) break;
			}
			Left = FMath::Max(0, Inst->Quantity);
		}
	}
	EmitOverflow(ItemId, Left);
}

FName UQRCraftingComponent::FindFirstMissingIngredient(const FQRRecipeTableRow& Recipe, int32& OutMissingQty) const
{
	OutMissingQty = 0;
	const TArray<FQRRecipeIngredient> Ingredients = Recipe.GetIngredients();
	for (const FQRRecipeIngredient& Ing : Ingredients)
	{
		const int32 Avail = CountAvailable(Ing.ItemId);
		if (Avail < Ing.Quantity)
		{
			OutMissingQty = Ing.Quantity - Avail;
			return Ing.ItemId;
		}
	}
	return NAME_None;
}

FName UQRCraftingComponent::GetCurrentDemandItem(int32& OutMissingQty) const
{
	OutMissingQty = 0;
	// Head of the queue is what the station is trying to make next; the
	// in-flight recipe already consumed its inputs.
	const FName HeadId = RecipeQueue.Num() > 0 ? RecipeQueue[0] : NAME_None;
	const FQRRecipeTableRow* Row = FindRecipeRow(HeadId);
	if (!Row) return NAME_None;
	return FindFirstMissingIngredient(*Row, OutMissingQty);
}

bool UQRCraftingComponent::OutputIsSpecial(const UQRItemDefinition* Def) const
{
	return Def && (Def->Category == EQRItemCategory::Weapon || Def->Category == EQRItemCategory::Food || !OutputLoad.IsNone());
}

UQRItemInstance* UQRCraftingComponent::NewOutput(UObject* Holder, const UQRItemDefinition* Def, int32 Quantity) const
{
	UQRItemInstance* Made = NewObject<UQRItemInstance>(Holder);
	Made->Initialize(Def, Quantity);
	// Straight off the bench a gun is empty. (One without a count of its own
	// is "found loaded" and would come with a free magazine.)
	if (Def && Def->Category == EQRItemCategory::Weapon) Made->LoadedRounds = 0;
	Made->SetLoad(OutputLoad);   // rough or match rounds; does nothing for all else
	// A dish remembers its raw foods: some poisons stay in after cooking.
	if (const FQRRecipeTableRow* Recipe = FindRecipeRow(CurrentRecipeId))
	{
		TArray<FName> Inputs;
		for (const FQRRecipeIngredient& In : Recipe->GetIngredients()) Inputs.Add(In.ItemId);
		Made->RememberIngredients(Inputs);   // does nothing for anything but a dish
	}
	return Made;
}

void UQRCraftingComponent::DeliverOutput(FName ItemId, int32 Quantity, TArray<FName>& OutDelivered, FName Load)
{
	if (ItemId.IsNone() || Quantity <= 0) return;
	OutputLoad = Load;

	// F6-5: the crafter's pocket (while at the bench), else the ground at
	// the bench. Full inventories used to delete finished items.
	UQRInventoryComponent* Output = GetReachableOutput();
	UQRInventoryComponent* OwnerInv = GetOwnerInventory();
	if (Output || OwnerInv)
	{
		UQRItemDefinition* Def = FindItemDefinition(ItemId);
		if (!Def)
		{
			UE_LOG(LogTemp, Warning, TEXT("[QRCraft] Output '%s' has no item definition -- not delivered"),
				*ItemId.ToString());
			return;
		}
		// The first pack needs to work even with all four pockets occupied.
		// Never replace an existing pack or auto-equip from a remote station.
		if (ItemId==TEXT("PACK_FIBER_SLING") && Quantity==1 && Output && Output==OwnerInv && !Output->EquippedBackpack)
		{
			auto* Sling=NewObject<UQRItemInstance>(Output);
			Sling->Initialize(Def,1);
			if (Output->TryEquipContainer(Sling)==EQRInventoryResult::Success)
			{
				OutDelivered.Add(ItemId);
				return;
			}
		}
		int32 Left = Quantity;
		auto AddTo = [&](UQRInventoryComponent* Inv)
		{
			if (!Inv || Left <= 0) return;
			int32 Remainder = Left;
			Inv->TryAddItem(NewOutput(Inv, Def, Left), Remainder);
			Left = FMath::Clamp(Remainder, 0, Left);
		};
		AddTo(Output);
		// F6D-4: no fallback into the station's own storage for OUTPUTS —
		// nothing in the game takes finished items back out of it. What
		// can't reach the player drops at the bench as a world item.
		EmitOverflow(ItemId, Left);
	}
	// No pocket in reach and no storage on the owner: the ground, not nowhere.
	else EmitOverflow(ItemId, Quantity);

	for (int32 i = 0; i < Quantity; ++i)
	{
		OutDelivered.Add(ItemId);
	}
}

void UQRCraftingComponent::StartNextRecipe()
{
	if (RecipeQueue.Num() == 0) return;

	const FName NextId = RecipeQueue[0];
	const bool bAsked = QueueRequesters.IsValidIndex(0) && !QueueRequesters[0].IsExplicitlyNull();
	UQRInventoryComponent* Asker = bAsked ? QueueRequesters[0].Get() : nullptr;
	if (FQRApart::IsJob(NextId))
	{
		StartApart(NextId, bAsked, Asker);
		return;
	}
	const FQRRecipeTableRow* Row = FindRecipeRow(NextId);
	if (!Row)
	{
		RecipeQueue.RemoveAt(0);
		if (QueueRequesters.Num() > 0) QueueRequesters.RemoveAt(0);
		OnFailed.Broadcast(NextId, FText::FromString(TEXT("Recipe not found in table")));
		return;
	}

	// Paid from the pack of whoever queued it (plus bench storage and the
	// stockpiles in reach), not from whoever opened the bench last.
	FPocketScope Scope(*this, bAsked, Asker);

	// The retry runs ten times a second while blocked: say why once, not
	// every tick (F6-11).
	auto Block = [this, NextId](const FText& Why)
	{
		const bool bNews = !bIsBlocked || !BlockerReason.EqualTo(Why);
		SetBlocker(Why);
		if (bNews) OnFailed.Broadcast(NextId, Why);
	};

	// Validate before consuming.
	FText Reason;
	if (!CanCraft(NextId, Reason))
	{
		// Don't pop — leave at the head, set blocker, retry next tick when
		// inputs change. This is what makes the queue feel like a real
		// fabrication queue: it patiently waits for ingredients.
		Block(Reason);
		return;
	}

	// Consume ingredients atomically.
	if (!ConsumeIngredients(*Row, Reason))
	{
		Block(Reason);
		return;
	}

	BeginTask(NextId, Row->CraftTimeSeconds, bAsked, Asker);
}

void UQRCraftingComponent::BeginTask(FName Id, float Seconds, bool bAsked, UQRInventoryComponent* Asker)
{
	// Start the timer.
	// Crafting Efficiency (colony study) shortens every recipe, bench or hands.
	const float Time = FMath::Max(Seconds * CraftSpeedMultiplier
		* UQRResearchComponent::ColonyBonus(this, FName(TEXT("CraftTimeReduction"))), 0.0f);
	CurrentRecipeId            = Id;
	CurrentTaskTotalTime       = Time;
	CurrentTaskTimeRemaining   = Time;
	bTaskHasRequester          = bAsked;
	TaskRequester              = Asker;
	ClearBlocker();
	RecipeQueue.RemoveAt(0);
	if (QueueRequesters.Num() > 0) QueueRequesters.RemoveAt(0);
}

void UQRCraftingComponent::CompleteCurrentRecipe()
{
	const FName Id = CurrentRecipeId;
	if (FQRApart::IsJob(Id))
	{
		CompleteApart();
		return;
	}
	const FQRRecipeTableRow* Row = FindRecipeRow(Id);
	TArray<FName> Delivered;
	// To whoever queued it, if they are still at the bench; else the ground.
	FPocketScope Scope(*this, bTaskHasRequester, TaskRequester.Get());
	if (Row)
	{
		const TArray<FQRRecipeOutput> Outs = Row->GetOutputs();
		for (const FQRRecipeOutput& O : Outs)
		{
			// Per-output yield-chance roll
			if (O.YieldChance < 1.0f && FMath::FRand() > O.YieldChance) continue;
			int32 Quantity = O.Quantity;
			// Tanning Efficiency and Water Filter Efficiency: the part of a
			// unit a study adds is carried to this bench's next craft.
			if (const FName Study = QRCraftFuel::YieldStudy(O.ItemId); !Study.IsNone())
			{
				Quantity = QRMicro::ScaleCount(Quantity, UQRResearchComponent::ColonyBonus(this, Study), StudyCarry.FindOrAdd(Study));
			}
			DeliverOutput(O.ItemId, Quantity, Delivered, LoadOfRecipe(Id));
		}
	}

	if (Row) AwardCraftResearch(*Row);

	ResetTask();
	OnCompleted.Broadcast(Id, Delivered);
}

void UQRCraftingComponent::AwardCraftResearch(const FQRRecipeTableRow& Recipe)
{
	// S6-8 passive points: hands-on work teaches the colony. The recipe's
	// research family gets the points (Materials when it has no node);
	// longer crafts teach a little more.
	if (ResearchPointsPerCraft <= 0.0f || !GetOwner() || !GetOwner()->HasAuthority()) return;
	const UWorld* W = GetWorld();
	const AGameStateBase* GS = W ? W->GetGameState() : nullptr;
	UQRResearchComponent* Research = GS ? GS->FindComponentByClass<UQRResearchComponent>() : nullptr;
	if (!Research) return;

	EQRResearchFamily Family = EQRResearchFamily::Materials;
	if (!Recipe.RequiredTechNodeId.IsNone())
	{
		Research->GetNodeFamily(Recipe.RequiredTechNodeId, Family);
	}
	const float Scale = FMath::Clamp(1.0f + Recipe.CraftTimeSeconds / 60.0f, 1.0f, 3.0f);
	Research->AddResearchPoints(ResearchPointsPerCraft * Scale, Family);
}

void UQRCraftingComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                          FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// The queue runs on the host. A guest's copy used to start recipes
	// and take ingredients out of its own replicated pack.
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		if (!CurrentRecipeId.IsNone()) OnProgress.Broadcast(CurrentRecipeId, GetCurrentProgress01());
		return;
	}

	// Fuel first: a station with a fire works only while it burns. Out of
	// fuel the job in flight keeps its progress and its inputs, and the
	// queue starts nothing, until fuel arrives.
	if (NeedsFuel())
	{
		const bool bWorking = !CurrentRecipeId.IsNone();
		if ((bWorking || RecipeQueue.Num() > 0) && FuelExact <= 0.0f && !TryAutoRefuel())
		{
			if (!bFuelBlocked || !bIsBlocked)
			{
				bFuelBlocked = true;
				const FText Out = FText::FromString(ANSI_TO_TCHAR(QRFuel::OutLine(QRFuel::Fire(FireKind))));
				SetBlocker(Out);
				OnFailed.Broadcast(bWorking ? CurrentRecipeId : RecipeQueue[0], Out);
			}
			PublishFuel(false);
			return;
		}
		if (bFuelBlocked)
		{
			bFuelBlocked = false;
			ClearBlocker();
		}
		FuelExact = QRFuel::Burn(FuelExact, DeltaTime, QRFuel::Fire(FireKind), bWorking);
		PublishFuel(false);
	}

	// The Remnant Printer waits for its stabilizer before it waits for power.
	if (LacksStabilizer() && (!CurrentRecipeId.IsNone() || RecipeQueue.Num() > 0))
	{
		if (!bStabilizerBlocked || !bIsBlocked)
		{
			bStabilizerBlocked = true;
			const FText Out = GetStabilizerLine();
			SetBlocker(Out);
			OnFailed.Broadcast(!CurrentRecipeId.IsNone() ? CurrentRecipeId : RecipeQueue[0], Out);
		}
		return;
	}
	if (bStabilizerBlocked)
	{
		bStabilizerBlocked = false;
		ClearBlocker();
	}

	// Power: a station that needs it waits, with its job and inputs kept,
	// until the grid is back. A station that only likes it never waits.
	const float PowerRate = GetPowerRate();
	if (PowerRate <= 0.0f && (!CurrentRecipeId.IsNone() || RecipeQueue.Num() > 0))
	{
		if (!bPowerBlocked || !bIsBlocked)
		{
			bPowerBlocked = true;
			const FText Out = GetPowerLine();
			SetBlocker(Out);
			OnFailed.Broadcast(!CurrentRecipeId.IsNone() ? CurrentRecipeId : RecipeQueue[0], Out);
		}
		return;
	}
	if (bPowerBlocked)
	{
		bPowerBlocked = false;
		ClearBlocker();
	}

	// Idle: try to start the next queued recipe.
	if (CurrentRecipeId.IsNone())
	{
		StartNextRecipe();
		return;
	}

	// Advance current task.
	CurrentTaskTimeRemaining -= DeltaTime*CrewRate*PowerRate;
	if (CurrentTaskTimeRemaining > 0.0f)
	{
		OnProgress.Broadcast(CurrentRecipeId, GetCurrentProgress01());
		return;
	}

	CompleteCurrentRecipe();
}
