#include "QRCharacter.h"
#include "QRColonyBoardComponent.h"
#include "QRNoise.h"
#include "QRBuildModeComponent.h"
#include "QRCarriedLightComponent.h"
#include "QRCampFood.h"
#include "QRDragSled.h"
#include "QRFoodLore.h"
#include "QRFoodWords.h"
#include "QRFPViewComponent.h"
#include "QRGameState.h"
#include "QRHotbarComponent.h"
#include "QRHUD.h"
#include "QRInventoryComponent.h"
#include "QRInventoryGridWidget.h"
#include "QRItemCatalog.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMountHusbandryComponent.h"
#include "QRMountHusbandryNameWidget.h"
#include "Wildlife/QRWildlife_ColonyDog.h"
#include "QRResearchComponent.h"
#include "QRSurvivalComponent.h"
#include "QRLandDangers.h"
#include "QRLandRules.h"
#include "QRSky.h"
#include "QRUISound.h"
#include "QRWeaponComponent.h"
#include "QRWorldItem.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

// Using what is carried, and telling the player what came of it: notes and
// their sounds, eat / drink / treat / clean / unpack, wear on armour, the
// reticle. Everything that changes an item runs on the server.

namespace QRUseIds
{
	static const FName Pellets(TEXT("CON_FILTER_PELLETS_POUCH"));
	static const FName CleaningKit(TEXT("CON_GUN_CLEANING_KIT"));
	static const FName MilitiaKit(TEXT("KIT_MILITIA_BASIC"));
}

// Medicine against what was eaten and drunk (QRSicknessRules.h).
namespace QRUseSick
{
	static QRSick::EMedicine Which(FName ItemId) { return QRSick::MedicineOf(TCHAR_TO_ANSI(*ItemId.ToString())); }

	// Good for nothing else, so it is never swallowed as a plain healing item.
	static bool OnlyForSickness(FName ItemId) { return Which(ItemId) == QRSick::EMedicine::Antiparasitic; }

	// True: a dose has been used, and the player knows what it did.
	static bool Take(AQRCharacter& Player, FName ItemId)
	{
		const QRSick::EMedicine Medicine = Which(ItemId);
		const float Heal = (Medicine == QRSick::EMedicine::Antitoxin ? 25.0f : 10.0f)
			* UQRResearchComponent::ColonyBonus(&Player, FName(TEXT("MedicineEffectivenessBonus")));
		if (!Player.Survival || !Player.Survival->TakeMedicine(ItemId, Heal))
		{
			if (OnlyForSickness(ItemId)) Player.NotifyHUD(NSLOCTEXT("QR", "MedNothingToTreat", "Nothing for that to treat."), EQRNote::Refused);
			return false;
		}
		const bool bPoisonLeft = Medicine == QRSick::EMedicine::Nullmint && Player.Survival->HasInjury(EQRInjuryType::Toxin);
		Player.NotifyHUD(FText::FromString(UTF8_TO_TCHAR(
			QRFood::DoseNote(TCHAR_TO_UTF8(*FQRItemCatalog::DisplayNameOf(ItemId).ToString()), bPoisonLeft).c_str())), EQRNote::Good);
		return true;
	}
}


// ── Notes ────────────────────────────────────────────────────────

void AQRCharacter::NotifyHUD(const FText& Message, EQRNote Note)
{
	// A guest's HUD lives on their machine; the server's copy of their
	// controller has none.
	if (HasAuthority() && !IsLocallyControlled() && Cast<APlayerController>(GetController()))
	{
		Client_NotifyHUD(Message, uint8(Note));
		return;
	}
	ShowNote(Message, Note);
}

void AQRCharacter::Client_NotifyHUD_Implementation(const FText& Message, uint8 Note)
{
	ShowNote(Message, EQRNote(FMath::Min(Note, uint8(EQRNote::GatheredLeaves))));
	// Most notes come with a changed item, and its numbers arrive a little later.
	RedrawBarSoon();
}

void AQRCharacter::Client_OpenJournalAt_Implementation(FName Page)
{
	OpenJournalAt(Page, 15);
}

void AQRCharacter::OpenJournalAt(FName Page, int32 Tries)
{
	UWorld* World = GetWorld();
	if (!World || !IsLocallyControlled()) return;
	// A guest's copy of the list comes a moment after the call.
	const UQRColonyBoardComponent* Board = UQRColonyBoardComponent::Get(this);
	const bool bHere = Board && Board->Papers.ContainsByPredicate([Page](const FQRPaperNote& Note) { return Note.Id == Page; });
	if (!bHere && Tries > 0)
	{
		TWeakObjectPtr<AQRCharacter> WeakThis(this);
		FTimerHandle Later;
		World->GetTimerManager().SetTimer(Later, FTimerDelegate::CreateLambda([WeakThis, Page, Tries]()
		{
			if (AQRCharacter* Self = WeakThis.Get()) Self->OpenJournalAt(Page, Tries - 1);
		}), 0.15f, false);
		return;
	}
	LastStudyId = Page;
	// Not over another screen, and nobody reads while being shot at.
	const bool bBusy = GetTopOpenModal() || World->GetTimeSeconds() - LastHurtAt < 8.0 || (Survival && Survival->bIsDead);
	if (bBusy) ShowNote(NSLOCTEXT("QRPaper", "Kept", "Note taken    /    K  Read it"), EQRNote::Good);
	else OnCodexPressed();
}

void AQRCharacter::Client_OwnBlow_Implementation(float RadiusCm)
{
	QRNoise::Struck(this, FMath::Clamp(RadiusCm, 0.0f, 100000.0f));
}

void AQRCharacter::Client_HitFrom_Implementation(FVector_NetQuantize From, float Amount)
{
	const UWorld* World = GetWorld();
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!World || !PC) return;
	if (!HasAuthority()) LastHurtAt = World->GetTimeSeconds();   // the host knows already, and by whom
	if (AQRHUD* HUD = Cast<AQRHUD>(PC->GetHUD())) HUD->NoteHit(From, Amount);
}

void AQRCharacter::ShowNote(const FText& Message, EQRNote Note)
{
	if (!Message.IsEmpty())
	{
		UE_LOG(LogTemp, Log, TEXT("[QR HUD] %s"), *Message.ToString());
		const APlayerController* PC = Cast<APlayerController>(GetController());
		if (AQRHUD* HUD = PC ? Cast<AQRHUD>(PC->GetHUD()) : nullptr) HUD->PushNotification(Message, 5.0f, false);
		// The pack screen covers the toasts.
		if (InventoryGrid && InventoryGrid->IsInViewport()) InventoryGrid->ShowStatus(Message);
	}
	if (!IsLocallyControlled()) return;

	switch (Note)
	{
	case EQRNote::Refused:
		QRUISound::PlayDeny(this);
		break;
	case EQRNote::Good:
		QRUISound::PlayConfirm(this);
		break;
	case EQRNote::PickedUp:
	case EQRNote::GatheredWood:
	case EQRNote::GatheredStone:
	case EQRNote::GatheredLeaves:
	{
		const AActor* From = CurrentInteractable.Get();
		QRUISound::PlayGather(this, From ? From->GetActorLocation() : GetActorLocation(),
			Note == EQRNote::GatheredWood ? EQRFootSurface::Wood
			: Note == EQRNote::GatheredStone ? EQRFootSurface::Gravel : EQRFootSurface::Leaves, false);
		GatherTimeLeft = 0.34f;   // the hand reaches out (UpdateHeldPose)
		break;
	}
	default:
		break;
	}
}

void AQRCharacter::RedrawBarSoon()
{
	if (!Hotbar) return;
	Hotbar->OnSlotChanged.Broadcast(-1, nullptr);
	if (HasAuthority()) return;
	// Wear and counts replicate on the item's own tick: read them again.
	FTimerHandle Again;
	TWeakObjectPtr<UQRHotbarComponent> Bar(Hotbar.Get());
	GetWorldTimerManager().SetTimer(Again, FTimerDelegate::CreateLambda([Bar]()
	{
		if (Bar.IsValid()) Bar->OnSlotChanged.Broadcast(-1, nullptr);
	}), 0.3f, false);
}

TMap<FName, int32> AQRCharacter::CountCarried() const
{
	TMap<FName, int32> Out;
	if (!Inventory) return Out;
	auto Count = [&Out](const UQRItemInstance* Item)
	{
		if (Item && Item->IsValid()) Out.FindOrAdd(Item->Definition->ItemId) += Item->Quantity;
	};
	TArray<UQRItemInstance*> Worn;
	Inventory->GetEquippedInstances(Worn);
	for (const UQRItemInstance* Item : Worn) Count(Item);
	for (const UQRItemInstance* Item : Inventory->Items) Count(Item);
	return Out;
}

FString AQRCharacter::DescribeGain(const TMap<FName, int32>& Before) const
{
	TArray<FString> Lines;
	int32 More = 0;
	for (const TPair<FName, int32>& Now : CountCarried())
	{
		const int32* Had = Before.Find(Now.Key);
		const int32 Gained = Now.Value - (Had ? *Had : 0);
		if (Gained <= 0) continue;
		if (Lines.Num() >= 4) ++More;
		else Lines.Add(FString::Printf(TEXT("+%d %s"), Gained, *FQRItemCatalog::DisplayNameOf(Now.Key).ToString()));
	}
	if (More > 0) Lines.Add(FString::Printf(TEXT("and %d more"), More));
	return FString::Join(Lines, TEXT("   /   "));
}

int32 AQRCharacter::GiveOrDrop(const UQRItemDefinition* Def, int32 Quantity)
{
	if (!Def || Quantity <= 0 || !HasAuthority()) return 0;
	int32 Left = Quantity;
	if (Inventory) Inventory->TryAddByDefinition(Def, Quantity, Left);
	UWorld* W = GetWorld();
	if (Left <= 0 || !W) return FMath::Max(0, Left);
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	const FVector Feet = GetActorLocation() + GetActorForwardVector() * 60.0f;
	if (AQRWorldItem* Pile = W->SpawnActor<AQRWorldItem>(AQRWorldItem::StaticClass(), Feet, FRotator::ZeroRotator, SP))
	{
		Pile->InitializeFrom(Def, Left);
	}
	return Left;
}


// ── Using a carried item ─────────────────────────────────────────

FText AQRCharacter::UseVerb(const UQRItemInstance* Item)
{
	const UQRItemDefinition* Def = (Item && Item->IsValid()) ? Item->Definition.Get() : nullptr;
	if (!Def) return FText::GetEmpty();
	if (Def->LiquidCapacityML > 0)
		return Item->LiquidML > 0 ? NSLOCTEXT("QR", "UseDrink", "Drink") : FText::GetEmpty();
	if (Def->ItemId == QRUseIds::Pellets)     return NSLOCTEXT("QR", "UsePurify", "Purify water");
	if (Def->ItemId == QRUseIds::CleaningKit) return NSLOCTEXT("QR", "UseClean", "Clean a gun");
	if (Def->ItemId == QRUseIds::MilitiaKit)  return NSLOCTEXT("QR", "UseUnpack", "Unpack");
	if (AQRDragSled::IsSledItem(Def->ItemId)) return NSLOCTEXT("QR", "UseSetDown", "Set down");
	if (Def->Category == EQRItemCategory::Food)     return NSLOCTEXT("QR", "UseEat", "Eat");
	if (Def->Category == EQRItemCategory::Medicine) return NSLOCTEXT("QR", "UseTreat", "Use");
	return FText::GetEmpty();
}

void AQRCharacter::RequestUseItem(UQRItemInstance* Item)
{
	if (!Item || AreControlsLocked()) return;
	if (HasAuthority()) UseItem(Item);
	else if (const int32 Number = Inventory ? Inventory->Ask(Item) : 0) Server_UseItem(Number, Item);
}

void AQRCharacter::Server_UseItem_Implementation(int32 Number, UQRItemInstance* Item)
{
	if (Inventory && Inventory->Accept(Number)) UseItem(Item);
}

void AQRCharacter::SpendOne(UQRItemInstance* Item)
{
	if (Inventory && Inventory->ConsumeInstance(Item, 1) && !Item->IsValid() && Hotbar) Hotbar->ForgetInstance(Item);
}

void AQRCharacter::UseItem(UQRItemInstance* Item, bool bOutOfPack)
{
	if (!HasAuthority() || !Inventory || !Survival || Survival->bIsDead || bHeldForWorldBuild) return;
	const UQRItemDefinition* Def = (Item && Item->IsValid()) ? Item->Definition.Get() : nullptr;
	// Only what this player holds or carries loose, whatever a guest asks for.
	if (!Def || (Inventory->HandSlot != Item && Inventory->OffhandSlot != Item && !Inventory->Items.Contains(Item))) return;
	if (!bOutOfPack && Inventory->ReachSeconds(Item) > 0.0f)
	{
		Inventory->ReachFor(Item, [this, Which = TWeakObjectPtr<UQRItemInstance>(Item)] { UseItem(Which.Get(), true); });
		return;
	}

	// By what it does before what it is: a canteen is a tool, the pouches and
	// kits are components.
	if (Def->LiquidCapacityML > 0)            { DrinkFromCanteen(Item); return; }
	if (Def->ItemId == QRUseIds::Pellets)     { UsePurifyPellets(Item); return; }
	if (Def->ItemId == QRUseIds::CleaningKit) { UseCleaningKit(Item); return; }
	if (Def->ItemId == QRUseIds::MilitiaKit)  { UnpackKit(Item); return; }
	// On the ground it turns into the real thing by itself (UQRSledDrops).
	if (AQRDragSled::IsSledItem(Def->ItemId)) { if (Hotbar) Hotbar->DropInstance(Item, 1); return; }

	if (Def->Category == EQRItemCategory::Medicine)
	{
		// First against what was eaten and drunk, then against wounds.
		if (QRUseSick::Take(*this, Def->ItemId) || (!QRUseSick::OnlyForSickness(Def->ItemId) && ApplyMedicine(Def->ItemId))) SpendOne(Item);
		return;
	}
	if (Def->Category != EQRItemCategory::Food) return;

	// A full stomach would waste the serving.
	if (Survival->Hunger >= Survival->MaxHunger - 0.5f && Survival->Thirst >= Survival->MaxThirst - 0.5f)
	{
		NotifyHUD(NSLOCTEXT("QR", "NotHungry", "You're full."), EQRNote::Refused);
		return;
	}
	// What people know to be bad is eaten only by somebody who means it.
	UQRFoodLore* Lore = UQRFoodLore::Get(this);
	if (Lore && !Lore->MayEat(this, Item)) return;
	if (!Survival->ConsumeFood(Item)) return;
	const bool bUnknown = Lore && Lore->Eat(this, Item);
	if (Def->ItemId == TEXT("FOD_CAMP_ROAST") || Def->ItemId == TEXT("FOD_COOKED_MEAT")) RecordCampTask(TEXT("FIELD_MEAL"));
	SpendOne(Item);
	NotifyHUD(FText::FromString(FString::Printf(TEXT("Ate %s   |   Food %.0f   Water %.0f"),
		*FQRItemCatalog::DisplayNameOf(Def->ItemId).ToString(), Survival->Hunger, Survival->Thirst)));
	if (bUnknown)
		NotifyHUD(NSLOCTEXT("QR", "FoodUnknown", "Nobody here has eaten that before. You will know in half an hour."));
}

void AQRCharacter::DrinkFromCanteen(UQRItemInstance* Canteen)
{
	if (!Canteen || !Canteen->IsValid() || !Survival || !Inventory) return;
	const FText Name = FQRItemCatalog::DisplayNameOf(Canteen->Definition->ItemId);
	if (Canteen->LiquidML <= 0)
	{
		Canteen->LiquidML    = 0;
		Canteen->bLiquidSafe = false;
		NotifyHUD(FText::Format(NSLOCTEXT("QR", "VesselEmpty", "{0}: empty. Fill it at water (F)."), Name), EQRNote::Refused);
		return;
	}
	if (IsSlaked())
	{
		NotifyHUD(NSLOCTEXT("QR", "NotThirsty", "You're not thirsty."));
		return;
	}
	const int32 Sip = FMath::Min(250, Canteen->LiquidML);
	const bool bSafe = Canteen->bLiquidSafe;
	Survival->DrinkWater(static_cast<float>(Sip), bSafe);   // raw water is felt hours later (UQRFoodLore)
	if (bSafe) RecordCampTask(TEXT("FIELD_WATER"));
	Canteen->LiquidML -= Sip;
	if (Canteen->LiquidML <= 0)
	{
		Canteen->LiquidML    = 0;
		Canteen->bLiquidSafe = false;   // an empty canteen holds nothing safe
	}
	Inventory->OnInventoryChanged.Broadcast();
	NotifyHUD(FText::Format(NSLOCTEXT("QR", "CanteenDrank", "Drank {0} mL{1}. {2} mL left."),
		FText::AsNumber(Sip),
		bSafe ? FText::GetEmpty() : NSLOCTEXT("QR", "CanteenDrankUnsafe", " of unsafe water"),
		FText::AsNumber(Canteen->LiquidML)));
}

void AQRCharacter::UsePurifyPellets(UQRItemInstance* Pouch)
{
	if (!Pouch || !Inventory) return;
	auto Unsafe = [](const UQRItemInstance* I)
	{
		return I && I->IsValid() && I->Definition->LiquidCapacityML > 0 && I->LiquidML > 0 && !I->bLiquidSafe;
	};
	// In hand first: the pouch can be used from the pack.
	UQRItemInstance* Canteen = Unsafe(Inventory->HandSlot) ? Inventory->HandSlot.Get()
		: Unsafe(Inventory->OffhandSlot) ? Inventory->OffhandSlot.Get() : nullptr;
	for (UQRItemInstance* I : Inventory->Items)
	{
		if (Canteen) break;
		if (Unsafe(I)) Canteen = I;
	}
	if (!Canteen)
	{
		NotifyHUD(NSLOCTEXT("QR", "NothingToPurify", "No unsafe water to purify."), EQRNote::Refused);
		return;
	}
	Canteen->bLiquidSafe = true;   // before the spend: its broadcast refreshes the labels
	RecordCampTask(TEXT("FIELD_WATER"));
	const int32 ML = Canteen->LiquidML;
	SpendOne(Pouch);
	NotifyHUD(FText::Format(NSLOCTEXT("QR", "PurifiedWater", "Purified {0} mL of water."), FText::AsNumber(ML)));
}

void AQRCharacter::UseCleaningKit(UQRItemInstance* Kit)
{
	if (!Kit || !Inventory) return;
	// The most fouled firearm carried, in the hands or the pack.
	UQRItemInstance* Gun = nullptr;
	float Worst = 1.0f;
	auto Consider = [&](UQRItemInstance* I)
	{
		const UQRItemDefinition* D = (I && I->IsValid()) ? I->Definition.Get() : nullptr;
		if (!D || D->Category != EQRItemCategory::Weapon || D->MaxDurability <= 0.0f || I->Durability < 0.0f
			|| !UQRWeaponComponent::IsFirearmId(D->ItemId)) return;
		const float Condition = I->Durability / D->MaxDurability;
		if (Condition < Worst - 0.005f)
		{
			Worst = Condition;
			Gun = I;
		}
	};
	Consider(Inventory->HandSlot.Get());
	Consider(Inventory->OffhandSlot.Get());
	for (UQRItemInstance* I : Inventory->Items) Consider(I);
	if (!Gun)
	{
		NotifyHUD(NSLOCTEXT("QR", "NoFouledGun", "No fouled gun to clean."), EQRNote::Refused);
		return;
	}
	Gun->Durability = Gun->Definition->MaxDurability;
	// The gun in the hands takes its fouling from the item.
	if (Weapon && Inventory->HandSlot == Gun) Weapon->BindItemInstance(Gun);
	const FText GunName = FQRItemCatalog::DisplayNameOf(Gun->Definition->ItemId);
	SpendOne(Kit);
	NotifyHUD(FText::Format(NSLOCTEXT("QR", "GunCleaned", "Cleaned the {0}."), GunName));
}

void AQRCharacter::UnpackKit(UQRItemInstance* Kit)
{
	if (!Kit || !Inventory) return;
	// What RC_KIT_MILITIA_BASIC packs in.
	static const TPair<FName, int32> Contents[] = {
		{FName(TEXT("WPN_SERVICE_PISTOL")), 1}, {FName(TEXT("AMO_PISTOL")), 15}, {FName(TEXT("CMP_LEATHER_ROLL")), 2}};
	SpendOne(Kit);   // first, so its cells are free
	const TMap<FName, int32> Before = CountCarried();
	int32 Dropped = 0;
	for (const TPair<FName, int32>& Part : Contents) Dropped += GiveOrDrop(UQRItemDefinition::FindById(Part.Key), Part.Value);
	FString Line = DescribeGain(Before);
	if (Dropped > 0)
		Line += FString(Line.IsEmpty() ? TEXT("") : TEXT("   /   ")) + TEXT("No room: the rest is at your feet.");
	NotifyHUD(FText::FromString(Line), EQRNote::PickedUp);
}


// ── The weapon in the hands ──────────────────────────────────────

void AQRCharacter::HandleWeaponNotice(const FText& Message)
{
	NotifyHUD(Message);   // the weapon already sends it to the owner's machine
}

void AQRCharacter::RefreshScopeView()
{
	if (!CachedView) return;
	bool bHasScope = false;
	float Zoom = 1.0f;
	if (Weapon) Weapon->GetScopeView(bHasScope, Zoom);
	CachedView->SetScopeAvailable(bHasScope);
	CachedView->SetScopeZoomMultiplier(Zoom);
	CachedView->SetAimStyle(HeldAimZoom, Weapon ? Weapon->GetAimTimeSeconds() : 0.2f);
}

void AQRCharacter::OnWhistlePressed()
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (AreControlsLocked() || IsMenuBlockingHotbar() || !Survival || Survival->bIsDead || Now < NextWhistleTime) return;
	// No need to call one that stands here: H on it gives it a name.
	if (AQRWildlifeBase* Animal = UQRMountHusbandryComponent::Nameable(*this, CurrentInteractable.Get()))
	{
		UQRMountHusbandryNameWidget::Open(this, Animal);
		return;
	}
	NextWhistleTime = Now + 1.5;
	// On this machine: the noise bar. The server tells the animals.
	QRNoise::Struck(this, 4000.0f);
	Server_Whistle();
}

void AQRCharacter::OnLightPressed()
{
	if (!AreControlsLocked() && !IsMenuBlockingHotbar() && CarriedLight) CarriedLight->Switch();
}

void AQRCharacter::RequestNameAnimal(AQRWildlifeBase* Animal, const FString& Wanted)
{
	if (Animal) Server_NameAnimal(Animal, Wanted.Left(64));
}

void AQRCharacter::Server_NameAnimal_Implementation(AQRWildlifeBase* Animal, const FString& Wanted)
{
	UQRMountHusbandryComponent* Care = Animal ? Animal->FindComponentByClass<UQRMountHusbandryComponent>() : nullptr;
	if (Care && CanAct()) Care->Rename(*this, Wanted);
}

void AQRCharacter::Server_Whistle_Implementation()
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (!Survival || Survival->bIsDead || Now < LastWhistleTime + 1.0) return;
	LastWhistleTime = Now;
	if (!AQRWildlife_ColonyDog::Heed(*this) && !UQRMountHusbandryComponent::Whistle(this))
		NotifyHUD(NSLOCTEXT("QR", "NoneComes", "You whistle. Nothing comes."), EQRNote::Plain);
}

void AQRCharacter::CycleArrowType()
{
	if (!Weapon || !Weapon->UsesAmmo() || AreControlsLocked() || IsToolSwapping() || IsMenuBlockingHotbar()) return;
	TArray<FName> Types;
	Weapon->GetCarriedAmmoTypes(Types);   // arrows by type, cartridges by how they are loaded
	if (Types.Num() == 0) return;
	const int32 Now = Types.Find(Weapon->GetLoadedKind());
	if (Types.Num() == 1 && Now == 0)
	{
		NotifyHUD(NSLOCTEXT("QR", "OneArrowType", "No other kind to load."), EQRNote::Refused);
		return;
	}
	Weapon->RequestLoadAmmo(Types[(Now + 1) % Types.Num()]);
}

void AQRCharacter::PushReticle()
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	AQRHUD* HUD = PC ? Cast<AQRHUD>(PC->GetHUD()) : nullptr;
	if (!HUD) return;
	// Down the sights there is no crosshair: the front post marks the spot,
	// or the dot of a red dot sight.
	const bool bAiming = CachedView && CachedView->IsADS();
	const bool bDownSights = bHeldAimSights && CachedView && CachedView->GetAimAlpha() > 0.5f;
	// The dot runs on a battery: gone while a magnetic storm is at its worst
	// and over iron ground, flickering on the ridges round it.
	const bool bRedDot = bDownSights && bAiming && Weapon && Weapon->HasDotSight() && !QRSky::Jams(this)
		&& QRLand::DotLit(UQRLandDangers::Pull(this, GetActorLocation()), GetWorld()->GetTimeSeconds());
	const bool bHide = bHeldForWorldBuild || (Survival && Survival->bIsDead) || AreControlsLocked()
		|| IsMenuBlockingHotbar() || UQRMountHusbandryComponent::RiddenBy(this)
		|| (bDownSights && !bRedDot);
	float Spread = -1.0f;   // a dot
	if (Weapon && Weapon->UsesAmmo() && Weapon->WeaponState != EQRWeaponState::Holstered && !bAiming
		&& !(Build && Build->bBuildModeActive))
	{
		// The cone the next shot would use (TryFireWeapon's own test for moving).
		Spread = Weapon->GetEffectiveSpreadDegrees(false, GetVelocity().Size2D() > 50.0f) + Weapon->PelletConeDegrees;
	}
	HUD->SetReticle(!bHide, Spread, bRedDot);
}


// ── Blows ────────────────────────────────────────────────────────

void AQRCharacter::Multicast_BodyCue_Implementation(bool bDied)
{
	if (GetNetMode() == NM_DedicatedServer) return;
	if (bDied) QRUISound::PlayDeathCry(this, GetActorLocation());
	else QRUISound::PlayHitImpact(this, GetActorLocation());
}

void AQRCharacter::WearProtection(UQRItemInstance* Item, float DamageStopped)
{
	if (!HasAuthority() || DamageStopped <= 0.0f || AQRGameState::IsCreativeMode(this)) return;
	if (!Item || !Item->IsValid() || Item->Durability < 0.0f || Item->IsBroken()) return;
	Item->ApplyDurabilityDamage(QRSurvivalRules::WearFrom(DamageStopped));
	if (!Item->IsBroken()) return;
	RefreshArmour();
	NotifyHUD(FText::Format(NSLOCTEXT("QR", "ProtectionBroke", "Your {0} is broken. It stops nothing until you repair it."),
		FQRItemCatalog::DisplayNameOf(Item->Definition->ItemId)), EQRNote::Refused);
}

bool AQRCharacter::WithinInteractReach(const AActor* Target) const
{
	if (!Target || (Survival && Survival->bIsDead)) return false;
	// The focus trace reaches 325 cm at its longest; the rest is for lag.
	const double Reach = FMath::Max(double(InteractDistance), 325.0) + 300.0;
	const FBox Body = Target->GetComponentsBoundingBox(true);
	const double Far = Body.IsValid ? Body.ComputeSquaredDistanceToPoint(GetActorLocation())
		: FVector::DistSquared(Target->GetActorLocation(), GetActorLocation());
	return Far <= Reach * Reach;
}
