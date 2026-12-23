#include "QRSaveSnapshotLibrary.h"
#include "QRInventoryComponent.h"
#include "QRItemInstance.h"
#include "QRItemDefinition.h"
#include "QRSurvivalComponent.h"
#include "QRResearchComponent.h"
#include "QRLeaderComponent.h"
#include "QRColonyStateComponent.h"

// ── Definition resolver ──────────────────────────────────────────

UQRItemDefinition* FQRSaveSnapshot::ResolveItemDefinition(FName ItemId)
{
	// One lookup for the whole game (slice 6, S6-1): asset manager, then an
	// asset-registry index that can't latch on a partial scan, then the
	// legacy root path.
	return UQRItemDefinition::FindById(ItemId);
}

// ── Inventory ────────────────────────────────────────────────────

FQRItemSaveData FQRSaveSnapshot::CaptureOne(const UQRItemInstance* Inst, EQRSavedEquipSlot EquipSlot)
{
	FQRItemSaveData Out;
	if (!Inst || !Inst->Definition) return Out;
	Out.ItemId           = Inst->Definition->ItemId;
	Out.Quantity         = Inst->Quantity;
	Out.Durability       = Inst->Durability;
	Out.SpoilProgress    = Inst->SpoilProgress;
	Out.EdibilityState   = Inst->EdibilityState;
	Out.InstanceGuid     = Inst->InstanceGuid;
	Out.FoodOriginClass  = Inst->Definition->FoodOriginClass;
	Out.PackageIntegrity = Inst->Definition->PackageIntegrity;
	Out.ContainerKind    = Inst->ContainerKind;
	Out.GridX            = Inst->GridX;
	Out.GridY            = Inst->GridY;
	Out.bRotated         = Inst->bRotated;
	Out.EquippedSlot     = EquipSlot;
	Out.LiquidML         = Inst->LiquidML;
	Out.bLiquidSafe      = Inst->bLiquidSafe;
	Out.LoadedRounds     = Inst->LoadedRounds;
	Out.FittedParts      = Inst->FittedParts;
	Out.bJammed          = Inst->bJammed;
	return Out;
}

void FQRSaveSnapshot::ApplyInstanceFields(UQRItemInstance* Inst, const FQRItemSaveData& Saved)
{
	if (!Inst) return;
	Inst->Durability     = Saved.Durability;
	Inst->SpoilProgress  = Saved.SpoilProgress;
	Inst->EdibilityState = Saved.EdibilityState;
	Inst->LiquidML       = Saved.LiquidML;
	Inst->bLiquidSafe    = Saved.bLiquidSafe;
	Inst->LoadedRounds   = Saved.LoadedRounds;
	Inst->FittedParts    = Saved.FittedParts;
	Inst->bJammed        = Saved.bJammed;
	if (Saved.InstanceGuid.IsValid())
	{
		Inst->InstanceGuid = Saved.InstanceGuid;
	}
}

void FQRSaveSnapshot::CaptureInventory(const UQRInventoryComponent* Inv, FQRInventorySaveData& Out)
{
	Out = FQRInventorySaveData();
	if (!Inv) return;

	for (const UQRItemInstance* Inst : Inv->Items)
	{
		if (!Inst || !Inst->Definition) continue;
		Out.Items.Add(CaptureOne(Inst, EQRSavedEquipSlot::None));
	}

	auto CaptureSlot = [&Out](const UQRItemInstance* Inst, EQRSavedEquipSlot Slot)
	{
		if (Inst && Inst->Definition)
		{
			Out.Items.Add(CaptureOne(Inst, Slot));
		}
	};
	CaptureSlot(Inv->EquippedHelm,        EQRSavedEquipSlot::Helm);
	CaptureSlot(Inv->EquippedChestArmour, EQRSavedEquipSlot::ChestArmour);
	CaptureSlot(Inv->EquippedLegsArmour,  EQRSavedEquipSlot::LegsArmour);
	CaptureSlot(Inv->EquippedChestRig,    EQRSavedEquipSlot::ChestRig);
	CaptureSlot(Inv->EquippedBackpack,    EQRSavedEquipSlot::Backpack);
	CaptureSlot(Inv->HandSlot,            EQRSavedEquipSlot::Hand);
	CaptureSlot(Inv->OffhandSlot,         EQRSavedEquipSlot::Offhand);

	// Legacy mirrors (pre-v2 readers + main-menu Continue preview).
	if (Inv->HandSlot && Inv->HandSlot->Definition)
	{
		Out.HandSlot     = CaptureOne(Inv->HandSlot, EQRSavedEquipSlot::Hand);
		Out.bHasHandSlot = true;
	}
	Out.HandsSlotState = Inv->HandsSlotState;
}

void FQRSaveSnapshot::ApplyInventory(UQRInventoryComponent* Inv, const FQRInventorySaveData& Data)
{
	if (!Inv) return;

	// Wipe live state. Slot pointers clear directly; equipping the restored
	// containers below recomputes capacity, so a transiently-stale bonus
	// between here and there is harmless.
	Inv->Items.Empty();
	Inv->HandSlot            = nullptr;
	Inv->OffhandSlot         = nullptr;
	Inv->EquippedHelm        = nullptr;
	Inv->EquippedChestArmour = nullptr;
	Inv->EquippedLegsArmour  = nullptr;
	Inv->EquippedChestRig    = nullptr;
	Inv->EquippedBackpack    = nullptr;
	Inv->HandsSlotState      = EQRHandsSlotState::Empty;

	// Add one saved entry as a live instance; ForceAdd bypasses capacity
	// (the save was valid when written; re-validating during restore could
	// only drop items).
	auto AddOne = [Inv](const FQRItemSaveData& Saved) -> UQRItemInstance*
	{
		UQRItemDefinition* Def = ResolveItemDefinition(Saved.ItemId);
		if (!Def)
		{
			UE_LOG(LogTemp, Warning,
				TEXT("[QRSave] No item definition for '%s' — entry dropped on load"),
				*Saved.ItemId.ToString());
			return nullptr;
		}
		UQRItemInstance* Inst = Inv->ForceAddByDefinition(Def, FMath::Max(1, Saved.Quantity));
		if (Inst) ApplyInstanceFields(Inst, Saved);
		return Inst;
	};

	// Pass 1: containers — their grids must exist before anything restores
	// into ChestRig/Backpack cells.
	// Pass 2: armour. Pass 3: hands. Pass 4: loose grid items.
	TArray<TPair<UQRItemInstance*, const FQRItemSaveData*>> Placed;
	for (const FQRItemSaveData& Saved : Data.Items)
	{
		switch (Saved.EquippedSlot)
		{
		case EQRSavedEquipSlot::ChestRig:
		case EQRSavedEquipSlot::Backpack:
			if (UQRItemInstance* Inst = AddOne(Saved))
			{
				Inv->TryEquipContainer(Inst);
			}
			break;
		default:
			break;
		}
	}
	for (const FQRItemSaveData& Saved : Data.Items)
	{
		switch (Saved.EquippedSlot)
		{
		case EQRSavedEquipSlot::Helm:
		case EQRSavedEquipSlot::ChestArmour:
		case EQRSavedEquipSlot::LegsArmour:
			if (UQRItemInstance* Inst = AddOne(Saved))
			{
				Inv->TryEquipArmour(Inst);
			}
			break;
		case EQRSavedEquipSlot::Offhand:
			if (UQRItemInstance* Inst = AddOne(Saved))
			{
				Inv->TryEquipToOffhand(Inst);
			}
			break;
		case EQRSavedEquipSlot::Hand:
			if (UQRItemInstance* Inst = AddOne(Saved))
			{
				Inv->TryEquipToHandSlot(Inst);
			}
			break;
		case EQRSavedEquipSlot::None:
			if (UQRItemInstance* Inst = AddOne(Saved))
			{
				Placed.Add(TPair<UQRItemInstance*, const FQRItemSaveData*>(Inst, &Saved));
			}
			break;
		default:
			break;
		}
	}

	// Free all temporary auto-placements before replaying saved rectangles.
	// Even a full cyclic permutation now restores. Old, invalid or overlapping
	// entries get first-fit placement only after valid positions are reserved.
	for (const auto& Pair : Placed)
	{
		Pair.Key->ContainerKind = EQRContainerKind::None;
		Pair.Key->GridX = Pair.Key->GridY = -1;
	}
	for (const auto& Pair : Placed)
	{
		const auto& Saved = *Pair.Value;
		int32 W,H;
		if (!Inv->GetGridSize(Saved.ContainerKind,W,H) || Saved.GridX<0 || Saved.GridY<0 ||
			Saved.GridX>=W || Saved.GridY>=H) continue;
		// TryPlaceItemAt, not TryMoveItem: a move also gives cells to everything
		// still waiting, so after the first item the rest were auto-placed into
		// cells later items had saved, and the pack came back rearranged.
		Inv->TryPlaceItemAt(Pair.Key,Saved.ContainerKind,Saved.GridX,Saved.GridY,Saved.bRotated);
	}
	for (const auto& Pair : Placed)
		if (Pair.Key->ContainerKind==EQRContainerKind::None) Inv->TryAutoPlaceItem(Pair.Key);

	// Legacy v1 saves: no EquippedSlot data, hand slot mirrored separately.
	if (!Inv->HandSlot && Data.bHasHandSlot && !Data.HandSlot.ItemId.IsNone())
	{
		for (UQRItemInstance* Inst : Inv->Items)
		{
			if (Inst && Inst->Definition && Inst->Definition->ItemId == Data.HandSlot.ItemId)
			{
				Inv->TryEquipToHandSlot(Inst);
				break;
			}
		}
	}
	Inv->HandsSlotState = Inv->HandSlot ? EQRHandsSlotState::Occupied : EQRHandsSlotState::Empty;

	Inv->OnInventoryChanged.Broadcast();
}

// ── Survival ─────────────────────────────────────────────────────

void FQRSaveSnapshot::CaptureSurvival(const UQRSurvivalComponent* Surv, FQRSurvivorSaveData& Out)
{
	if (!Surv) return;
	Out.Health          = Surv->Health;
	Out.Hunger          = Surv->Hunger;
	Out.Thirst          = Surv->Thirst;
	Out.Fatigue         = Surv->Fatigue;
	Out.Oxygen          = Surv->Oxygen;
	Out.CoreTemperature = Surv->CoreTemperature;
	Out.bIsAlive        = !Surv->bIsDead;
	Out.ActiveInjuries  = Surv->ActiveInjuries;
	Surv->CaptureFood(Out.Meals, Out.PoisonInBody);
}

void FQRSaveSnapshot::ApplySurvival(UQRSurvivalComponent* Surv, const FQRSurvivorSaveData& Data)
{
	if (!Surv) return;
	Surv->Health          = Data.Health;
	Surv->Hunger          = Data.Hunger;
	Surv->Thirst          = Data.Thirst;
	Surv->Fatigue         = Data.Fatigue;
	Surv->Oxygen          = Data.Oxygen;
	Surv->CoreTemperature = Data.CoreTemperature;
	Surv->bIsDead         = !Data.bIsAlive;
	Surv->ActiveInjuries  = Data.ActiveInjuries;
	Surv->RestoreFood(Data.Meals, Data.PoisonInBody);
}

void FQRSaveSnapshot::CaptureWounds(const UQRSurvivalComponent* Surv, FQRNPCSaveData& Out)
{
	if (!Surv) return;
	Out.Health         = Surv->Health;
	Out.ActiveInjuries = Surv->ActiveInjuries;
}

void FQRSaveSnapshot::ApplyWounds(UQRSurvivalComponent* Surv, const FQRNPCSaveData& Data)
{
	if (!Surv || Data.Health < 0.0f) return;
	Surv->Health         = FMath::Clamp(Data.Health, 1.0f, Surv->MaxHealth);   // the dead aren't saved
	Surv->ActiveInjuries = Data.ActiveInjuries;
}

// ── Research ─────────────────────────────────────────────────────

void FQRSaveSnapshot::CaptureResearch(const UQRResearchComponent* Research, FQRResearchSaveData& Out)
{
	if (!Research) return;
	Out.TechNodeStates      = Research->TechNodeStates;
	Out.MicroResearchStates = Research->MicroResearchStates;
	Out.MicroResearchQueue  = Research->MicroResearchQueue;
	Out.StudyOffers         = Research->StudyOffers;
	Out.StudyWhy            = Research->StudyWhy;
	Out.StudyOthersLeft     = Research->StudyOthersLeft;
	Out.CodexStates         = Research->CodexStates;
	Out.KnownReferenceIds   = Research->KnownReferenceIds;
}

void FQRSaveSnapshot::ApplyResearch(UQRResearchComponent* Research, const FQRResearchSaveData& Data)
{
	if (!Research) return;
	// Empty save (new game / pre-v2 file) — don't stomp a freshly-seeded
	// tech tree with nothing.
	if (Data.TechNodeStates.Num() == 0 && Data.MicroResearchStates.Num() == 0 &&
		Data.CodexStates.Num() == 0 && Data.KnownReferenceIds.Num() == 0)
	{
		return;
	}
	// Reference parts are assigned, not merged: nothing seeds them at
	// startup, and a union kept parts learned after this save when the
	// player reloaded mid-session (slice 6 diff review).
	Research->KnownReferenceIds = Data.KnownReferenceIds;
	// Node states merge by id into the tree built at startup (slice 6).
	// Assigning that array wholesale wiped the tree on every save made
	// before it existed.
	Research->MicroResearchStates = Data.MicroResearchStates;
	Research->MicroResearchQueue  = Data.MicroResearchQueue;
	Research->StudyOffers         = Data.StudyOffers;
	Research->StudyWhy            = Data.StudyWhy;
	Research->StudyOthersLeft     = Data.StudyOthersLeft;
	Research->CodexStates         = Data.CodexStates;
	// RestoreNodeStates immediately checks discovery gates. It must see the
	// saved discoveries, not the ones the player is rolling back.
	Research->RestoreNodeStates(Data.TechNodeStates);
}

// ── Leader ───────────────────────────────────────────────────────

void FQRSaveSnapshot::CaptureLeader(const UQRLeaderComponent* Leader, FQRLeaderSaveData& Out)
{
	if (!Leader) return;
	Out.LeadershipAptitude   = Leader->LeadershipAptitude;
	Out.SkillAptitude        = Leader->SkillAptitude;
	Out.Composure            = Leader->Composure;
	Out.MoraleIndex          = Leader->MoraleIndex;
	Out.MoraleResilience     = Leader->MoraleResilience;
	Out.MoraleGradient       = Leader->MoraleGradient;
	Out.LeaderXP             = Leader->LeaderXP;
	Out.DefectionRisk        = Leader->DefectionRisk;
	Out.MoralCompassVector   = Leader->MoralCompassVector;
	Out.IssueState           = Leader->IssueState;
	Out.IssueEscalationScore = Leader->IssueEscalationScore;
	Out.BlockerDurationHours = Leader->BlockerDurationHours;
	Out.CampPolicyVector     = Leader->CampPolicyVector;
	Out.CampAlignmentScore   = Leader->CampAlignmentScore;
	Out.CurrentBlockerStat   = Leader->CurrentBlockerStat;
}

void FQRSaveSnapshot::ApplyLeader(UQRLeaderComponent* Leader, const FQRLeaderSaveData& Data)
{
	if (!Leader) return;
	Leader->LeadershipAptitude   = Data.LeadershipAptitude;
	Leader->SkillAptitude        = Data.SkillAptitude;
	Leader->Composure            = Data.Composure;
	Leader->MoraleIndex          = Data.MoraleIndex;
	Leader->MoraleResilience     = Data.MoraleResilience;
	Leader->MoraleGradient       = Data.MoraleGradient;
	Leader->LeaderXP             = Data.LeaderXP;
	Leader->DefectionRisk        = Data.DefectionRisk;
	Leader->MoralCompassVector   = Data.MoralCompassVector;
	Leader->IssueState           = Data.IssueState;
	Leader->IssueEscalationScore = Data.IssueEscalationScore;
	Leader->BlockerDurationHours = Data.BlockerDurationHours;
	Leader->CampAlignmentScore   = Data.CampAlignmentScore;
	Leader->CurrentBlockerStat   = Data.CurrentBlockerStat;

	// Axis count is fixed by the component's defaults: pad or truncate
	// so an older vector can't change its length.
	for (int32 i = 0; i < Leader->CampPolicyVector.Num() && i < Data.CampPolicyVector.Num(); ++i)
	{
		Leader->CampPolicyVector[i] = Data.CampPolicyVector[i];
	}

	// LeaderBuff / level / cross-craft penalty derive from the aptitudes.
	Leader->RecalculateLeaderDerivedStats();
}

void FQRSaveSnapshot::CaptureCareer(EQRNPCRole Role,const FQRColonistCareer& Career,FQRNPCSaveData& Out)
{
	Out.ColonistRole=static_cast<uint8>(Role);
	Out.Career=Career;
}

void FQRSaveSnapshot::ApplyCareer(EQRNPCRole& Role,FQRColonistCareer& Career,const FQRNPCSaveData& Data)
{
	Role=static_cast<EQRNPCRole>(Data.ColonistRole);
	Career=Data.Career;
	if (!Career.Office.IsValid()) Career.Duty=EQRLeaderDuty::Office;
	if (Career.Duty==EQRLeaderDuty::Training && (!Career.School.IsValid() ||
		!Career.Auras.IsValidIndex(Career.TrainingSlot)))
	{
		Career.Duty=EQRLeaderDuty::Office;
		Career.School.Invalidate();
		Career.InstructorOffice.Invalidate();
		Career.TrainingSlot=INDEX_NONE;
		Career.TrainingHours=0.f;
	}
}

void FQRSaveSnapshot::CaptureAppearance(FName Preset, int32 Seed, EQRBodyType Body, FQRNPCSaveData& Out)
{
	Out.AppearancePreset = Preset;
	Out.AppearanceSeed   = Seed;
	Out.AppearanceBody   = static_cast<uint8>(Body);
}

bool FQRSaveSnapshot::ApplyAppearance(FName& Preset, int32& Seed, EQRBodyType& Body, const FQRNPCSaveData& Data)
{
	if (Data.AppearancePreset.IsNone()) return false;
	Preset = Data.AppearancePreset;
	Seed   = Data.AppearanceSeed != 0 ? Data.AppearanceSeed : 1;
	Body   = Data.AppearanceBody == static_cast<uint8>(EQRBodyType::Feminine)
		? EQRBodyType::Feminine : EQRBodyType::Masculine;
	return true;
}

void FQRSaveSnapshot::CaptureColony(const UQRColonyStateComponent* State,FQRGameSaveData& Out)
{
	if (!State) return;
	Out.ColonyMorale=State->ColonyMorale;
	Out.LeadershipInstability=State->LeadershipInstabilityScore;
}

void FQRSaveSnapshot::ApplyColony(UQRColonyStateComponent* State,const FQRGameSaveData& Data)
{
	if (!State) return;
	State->SetColonyMorale(Data.ColonyMorale);
	State->LeadershipInstabilityScore=FMath::Clamp(Data.LeadershipInstability,0.f,100.f);
}

void FQRSaveSnapshot::CapturePlotHygiene(const TArray<FQRPlotHygieneSaveData>& Beds,FQRGameSaveData& Out)
{
	Out.PlotHygiene=Beds;
}

void FQRSaveSnapshot::ApplyPlotHygiene(TArray<FQRPlotHygieneSaveData>& Beds,const FQRGameSaveData& Data)
{
	Beds=Data.PlotHygiene;
	for (auto& Bed : Beds)
	{
		// A hand-edited or damaged save must not seed NaN into the mean.
		auto Safe=[](float Value,float Max) { return FMath::IsFinite(Value) ? FMath::Clamp(Value,0.f,Max) : 0.f; };
		Bed.ExposureHours=Safe(Bed.ExposureHours,240.f);
		Bed.ExposureSum=Safe(Bed.ExposureSum,240.f*20.f);
		Bed.FarmerScore=Safe(Bed.FarmerScore,3.f);
		Bed.LimeHours=Safe(Bed.LimeHours,168.f);
		Bed.CleanWaterHours=Safe(Bed.CleanWaterHours,72.f);
		Bed.WaterKind=FMath::Min<uint8>(Bed.WaterKind,2);
	}
}

void FQRSaveSnapshot::CaptureDirectives(const TArray<FQRDirectiveSaveData>& States,FQRGameSaveData& Out)
{
	Out.Directives=States;
}

void FQRSaveSnapshot::ApplyDirectives(TArray<FQRDirectiveSaveData>& States,const FQRGameSaveData& Data)
{
	States.Reset();
	const auto Hours=[](float Value) { return FMath::IsFinite(Value) ? FMath::Clamp(Value,0.f,10000.f) : 0.f; };
	for (const auto& Saved : Data.Directives)
	{
		if (Saved.Id.IsNone() || States.ContainsByPredicate([&](const FQRDirectiveSaveData& Kept) { return Kept.Id==Saved.Id; }))
			continue;
		auto& State=States.Add_GetRef(Saved);
		State.WaitHours=Hours(Saved.WaitHours);
		State.CooldownHours=Hours(Saved.CooldownHours);
		State.EscalateLeft=Hours(Saved.EscalateLeft);
		State.Escalations=FMath::Clamp(Saved.Escalations,0,3);
		State.Start.SetNum(FMath::Min(State.Start.Num(),4));
		State.Best.SetNum(FMath::Min(State.Best.Num(),4));
		State.Counted.Reset();
		for (const auto& Wall : Saved.Counted)
			if (Wall.IsValid() && State.Counted.Num()<16) State.Counted.AddUnique(Wall);
	}
}

void FQRSaveSnapshot::CaptureWorkOrders(const FQRWorkOrders& Orders,FQRGameSaveData& Out)
{
	Out.WorkOrders=Orders;
}

void FQRSaveSnapshot::ApplyWorkOrders(FQRWorkOrders& Orders,const FQRGameSaveData& Data)
{
	Orders=Data.WorkOrders;
	Orders.Logs=FMath::Clamp(Orders.Logs,0,8);
	Orders.Minerals=FMath::Clamp(Orders.Minerals,0,12);
	Orders.TimberFocusHours=FMath::Clamp(Orders.TimberFocusHours,0.f,24.f);
	Orders.Walls.Reset();
	for (const auto& Id : Data.WorkOrders.Walls)
		if (Id.IsValid() && Orders.Walls.Num()<2) Orders.Walls.AddUnique(Id);
	if (Orders.Wishes.Num()>32) Orders.Wishes.SetNum(32);
	for (int32& Wish : Orders.Wishes) Wish=FMath::Clamp(Wish,-1,200);
}
