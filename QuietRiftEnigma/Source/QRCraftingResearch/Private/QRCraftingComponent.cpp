#include "QRCraftingComponent.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRStationBase.h"
#include "QRDepotComponent.h"
#include "QRItemInstance.h"
#include "QRCampFood.h"
#include "QRResearchComponent.h"
#include "GameFramework/GameStateBase.h"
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
		{ TEXT("RC_HAND_STONE_FLAKE"),  TEXT("Knap a Stone Flake"), TEXT("TN_PRIM_KNAPPING"), TEXT("TOL_STONE_FLAKE"),  1, 4.0f,
			{ { TEXT("MAT_SPARKSTONE_SHARD"), 1 }, { TEXT("MAT_STONE_CHUNK"), 1 } } },
		{ TEXT("RC_HAND_WOOD_CLUB"),    TEXT("Wooden Club"),        TEXT("TN_PRIM_CORDAGE"),  TEXT("WPN_WOOD_CLUB"),    1, 5.0f,
			{ { TEXT("MAT_BRANCH"), 4 }, { TEXT("MAT_BINDING_ROPE"), 1 } } },
		{ TEXT("RC_HAND_STONE_AXE"),    TEXT("Stone Axe"),          TEXT("TN_PRIM_HAFTING"),  TEXT("WPN_STONE_AXE"),    1, 8.0f,
			{ { TEXT("MAT_BRANCH"), 2 }, { TEXT("MAT_STONE_CHUNK"), 2 }, { TEXT("MAT_BINDING_ROPE"), 1 } } },
		{ TEXT("RC_HAND_STONE_PICK"),   TEXT("Stone Pick"),         TEXT("TN_PRIM_HAFTING"),  TEXT("TOL_STONE_PICK"),   1, 8.0f,
			{ { TEXT("MAT_BRANCH"), 2 }, { TEXT("MAT_STONE_CHUNK"), 3 }, { TEXT("MAT_BINDING_ROPE"), 1 } } },
		{ TEXT("RC_HAND_STONE_SPEAR"),  TEXT("Stone Spear"),        TEXT("TN_PRIM_HAFTING"),  TEXT("WPN_STONE_SPEAR"),  1, 8.0f,
			{ { TEXT("MAT_BRANCH"), 3 }, { TEXT("MAT_SPARKSTONE_SHARD"), 1 }, { TEXT("MAT_BINDING_ROPE"), 1 } } },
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
			Row.OutputQty=1;
			Row.CraftTimeSeconds=6.f;
			Row.Ingredient1=FName(Food.Id);
			Row.Ingredient1Qty=1;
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

UQRInventoryComponent* UQRCraftingComponent::GetReachableInput() const
{
	return QRIsInReach(InputInventory.Get(), GetOwner(), MaxBoundInventoryDistanceCm) ? InputInventory.Get() : nullptr;
}

UQRInventoryComponent* UQRCraftingComponent::GetReachableOutput() const
{
	return QRIsInReach(OutputInventory.Get(), GetOwner(), MaxBoundInventoryDistanceCm) ? OutputInventory.Get() : nullptr;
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
	if (!IsRecipeAvailable(RecipeId, Reason))
	{
		OnFailed.Broadcast(RecipeId, Reason);
		return false;
	}
	RecipeQueue.Add(RecipeId);
	return true;
}

void UQRCraftingComponent::CancelCurrentTask()
{
	// Refund the in-flight recipe's consumed ingredients — cancelling
	// used to silently destroy them (they were consumed at start).
	if (!CurrentRecipeId.IsNone())
	{
		if (const FQRRecipeTableRow* Row = FindRecipeRow(CurrentRecipeId))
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
	CurrentRecipeId = NAME_None;
	CurrentTaskTimeRemaining = 0.0f;
	CurrentTaskTotalTime = 0.0f;
	ClearBlocker();
}

void UQRCraftingComponent::ClearQueue()
{
	RecipeQueue.Reset();
	CancelCurrentTask();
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
		if (Research && !NodeId.IsNone() && !Research->IsTechUnlocked(NodeId))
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

int32 UQRCraftingComponent::CountAvailable(FName ItemId) const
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
		Total += Input->CountItem(ItemId);
	}
	if (UQRInventoryComponent* OwnerInv = GetOwnerInventory())
	{
		if (OwnerInv != Input) Total += OwnerInv->CountItem(ItemId);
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
	return Total;
}

// Select the actual edible stack, even if the oldest stack in the grid
// has gone bad. A count by id alone would allow roasting spoiled meat.
static bool QRSelectRoast(FName Id,UQRInventoryComponent* Pack,UQRInventoryComponent* Storage,
	FText& Reason,float* ConsumeAndSaveSpoil=nullptr)
{
	for (auto* Inv : {Pack,Storage})
	{
		if (!Inv) continue;
		auto Matches=[Id](const UQRItemInstance* Item)
		{
			return Item && Item->Definition && Item->Definition->ItemId==Id &&
				Item->Quantity>0 && QRCampFood::Usable(Item->SpoilProgress);
		};
		UQRItemInstance* Selected=nullptr;
		for (UQRItemInstance* Item : Inv->Items)
			if (Matches(Item)) { Selected=Item; break; }
		if (!Selected && Matches(Inv->HandSlot)) Selected=Inv->HandSlot;
		if (!Selected && Matches(Inv->OffhandSlot)) Selected=Inv->OffhandSlot;
		if (!Selected) continue;
		if (!ConsumeAndSaveSpoil) return true;
		*ConsumeAndSaveSpoil=Selected->SpoilProgress;
		if (Inv->ConsumeInstance(Selected,1)) return true;
	}
	Reason=FText::FromString(TEXT("Bring one unspoiled serving of the listed ingredient."));
	return false;
}

bool UQRCraftingComponent::HasAllIngredients(const FQRRecipeTableRow& Recipe, FText& OutReason) const
{
	if (Recipe.OutputItemId==TEXT("FOD_CAMP_ROAST"))
		return QRSelectRoast(Recipe.Ingredient1,GetReachableInput(),GetOwnerInventory(),OutReason);
	const TArray<FQRRecipeIngredient> Ingredients = Recipe.GetIngredients();
	for (const FQRRecipeIngredient& Ing : Ingredients)
	{
		const int32 Avail = CountAvailable(Ing.ItemId);
		if (Avail < Ing.Quantity)
		{
			const UQRItemDefinition* Def = FindItemDefinition(Ing.ItemId);
			const FString Name = (Def && !Def->DisplayName.IsEmpty())
				? Def->DisplayName.ToString() : Ing.ItemId.ToString();
			OutReason = FText::FromString(FString::Printf(
				TEXT("Missing %d x %s (have %d)"), Ing.Quantity, *Name, Avail));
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
		const int32 Avail  = Inv->CountItem(ItemId);
		const int32 ToTake = FMath::Min(Quantity - Taken, Avail);
		if (ToTake > 0 && Inv->TryRemoveItem(ItemId, ToTake))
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
	if (Recipe.OutputItemId==TEXT("FOD_CAMP_ROAST"))
		return QRSelectRoast(Recipe.Ingredient1,GetReachableInput(),GetOwnerInventory(),OutReason,&RoastSpoil);
	return ConsumeList(Recipe.GetIngredients(), OutReason);
}

bool UQRCraftingComponent::TryConsumeItems(const TArray<FQRRecipeIngredient>& Items, FText& OutReason)
{
	for (const FQRRecipeIngredient& Ing : Items)
	{
		const int32 Avail = CountAvailable(Ing.ItemId);
		if (Avail < Ing.Quantity)
		{
			const UQRItemDefinition* Def = FindItemDefinition(Ing.ItemId);
			const FString Name = (Def && !Def->DisplayName.IsEmpty())
				? Def->DisplayName.ToString() : Ing.ItemId.ToString();
			OutReason = FText::FromString(FString::Printf(
				TEXT("Missing %d x %s (have %d)"), Ing.Quantity, *Name, Avail));
			return false;
		}
	}
	return ConsumeList(Items, OutReason);
}

bool UQRCraftingComponent::ConsumeList(const TArray<FQRRecipeIngredient>& Ingredients, FText& OutReason)
{

	// Track what we've consumed for rollback on failure.
	TArray<TPair<FName, int32>> Consumed;
	for (const FQRRecipeIngredient& Ing : Ingredients)
	{
		if (Ing.bIsReusable) continue; // verified present, not consumed
		const int32 Got = ConsumeFromInputs(Ing.ItemId, Ing.Quantity);
		if (Got < Ing.Quantity)
		{
			// Roll back: everything consumed so far goes back, including the
			// partial take of THIS ingredient. Without this, a mid-recipe
			// failure (co-op race, depot withdrawn between check and consume)
			// silently ate the earlier ingredients.
			if (Got > 0) DepositToInputs(Ing.ItemId, Got);
			for (const TPair<FName, int32>& Pair : Consumed)
			{
				DepositToInputs(Pair.Key, Pair.Value);
			}
			OutReason = FText::FromString(FString::Printf(
				TEXT("Failed to consume %d x %s (got %d) — recipe aborted, ingredients returned"),
				Ing.Quantity, *Ing.ItemId.ToString(), Got));
			return false;
		}
		Consumed.Add(TPair<FName, int32>(Ing.ItemId, Got));
	}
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

void UQRCraftingComponent::DeliverOutput(FName ItemId, int32 Quantity, TArray<FName>& OutDelivered)
{
	if (ItemId.IsNone() || Quantity <= 0) return;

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
			Inv->TryAddByDefinition(Def, Left, Remainder);
			Left = FMath::Clamp(Remainder, 0, Left);
		};
		AddTo(Output);
		// F6D-4: no fallback into the station's own storage for OUTPUTS —
		// nothing in the game takes finished items back out of it. What
		// can't reach the player drops at the bench as a world item.
		EmitOverflow(ItemId, Left);
	}

	for (int32 i = 0; i < Quantity; ++i)
	{
		OutDelivered.Add(ItemId);
	}
}

void UQRCraftingComponent::StartNextRecipe()
{
	if (RecipeQueue.Num() == 0) return;

	const FName NextId = RecipeQueue[0];
	const FQRRecipeTableRow* Row = FindRecipeRow(NextId);
	if (!Row)
	{
		RecipeQueue.RemoveAt(0);
		OnFailed.Broadcast(NextId, FText::FromString(TEXT("Recipe not found in table")));
		return;
	}

	// Validate before consuming.
	FText Reason;
	if (!CanCraft(NextId, Reason))
	{
		// Don't pop — leave at the head, set blocker, retry next tick when
		// inputs change. This is what makes the queue feel like a real
		// fabrication queue: it patiently waits for ingredients.
		SetBlocker(Reason);
		OnFailed.Broadcast(NextId, Reason);
		return;
	}

	// Consume ingredients atomically.
	if (!ConsumeIngredients(*Row, Reason))
	{
		SetBlocker(Reason);
		OnFailed.Broadcast(NextId, Reason);
		return;
	}

	// Start the timer.
	const float Time = FMath::Max(Row->CraftTimeSeconds * CraftSpeedMultiplier, 0.0f);
	CurrentRecipeId            = NextId;
	CurrentTaskTotalTime       = Time;
	CurrentTaskTimeRemaining   = Time;
	ClearBlocker();
	RecipeQueue.RemoveAt(0);
}

void UQRCraftingComponent::CompleteCurrentRecipe()
{
	const FName Id = CurrentRecipeId;
	const FQRRecipeTableRow* Row = FindRecipeRow(Id);
	TArray<FName> Delivered;
	if (Row)
	{
		const TArray<FQRRecipeOutput> Outs = Row->GetOutputs();
		for (const FQRRecipeOutput& O : Outs)
		{
			// Per-output yield-chance roll
			if (O.YieldChance < 1.0f && FMath::FRand() > O.YieldChance) continue;
			DeliverOutput(O.ItemId, O.Quantity, Delivered);
		}
	}

	if (Row) AwardCraftResearch(*Row);

	CurrentRecipeId = NAME_None;
	CurrentTaskTimeRemaining = 0.0f;
	CurrentTaskTotalTime = 0.0f;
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

	// Idle: try to start the next queued recipe.
	if (CurrentRecipeId.IsNone())
	{
		StartNextRecipe();
		return;
	}

	// Advance current task.
	CurrentTaskTimeRemaining -= DeltaTime*CrewRate;
	if (CurrentTaskTimeRemaining > 0.0f)
	{
		OnProgress.Broadcast(CurrentRecipeId, GetCurrentProgress01());
		return;
	}

	CompleteCurrentRecipe();
}
