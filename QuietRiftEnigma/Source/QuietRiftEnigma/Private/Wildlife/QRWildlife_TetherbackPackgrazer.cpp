#include "Wildlife/QRWildlife_TetherbackPackgrazer.h"
#include "Wildlife/QRFaunaTraits.h"
#include "QRCharacter.h"
#include "QRColonyActorIndex.h"
#include "QRDepotActor.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMountHusbandryComponent.h"
#include "QRSurvivalComponent.h"
#include "QRWildlifeAIController.h"
#include "QRWorldItem.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"

namespace QRTetherbackLocal
{
	// What goes on its back: materials, parts, fuel, seeds, hides and raw
	// meat. Tools, weapons, medicine, water and food that is ready to eat
	// stay with the person.
	bool IsCargo(const UQRItemInstance* Stack)
	{
		const UQRItemDefinition* Def = Stack && Stack->IsValid() ? Stack->Definition.Get() : nullptr;
		if (!Def || Def->MaxDurability > 0.0f || Def->LiquidCapacityML > 0 ||
			Def->ContainerSlot != EQRContainerSlotType::None) return false;
		switch (Def->Category)
		{
		case EQRItemCategory::Resource:
		case EQRItemCategory::Component:
		case EQRItemCategory::Fuel:
		case EQRItemCategory::Seed:
		case EQRItemCategory::Flora:
		case EQRItemCategory::Wildlife:
			return true;
		case EQRItemCategory::Food:
			return Def->FoodStats.RawRiskChance > 0.0f && Def->ItemId.ToString().Contains(TEXT("MEAT"));
		default:
			return false;
		}
	}

	bool CarriesCargo(const AQRCharacter& Person)
	{
		if (!Person.Inventory) return false;
		for (const UQRItemInstance* Stack : Person.Inventory->GetLooseGoods())
		{
			if (IsCargo(Stack)) return true;
		}
		return false;
	}

	// One more unit of something the person carries would still go on.
	bool HasRoom(const UQRInventoryComponent& Packs, const AQRCharacter& Person)
	{
		if (!Person.Inventory) return false;
		const float Kg = Packs.MaxCarryWeightKg - Packs.GetCurrentWeightKg();
		const float Litres = Packs.MaxVolumeLiters - Packs.GetCurrentVolumeLiters();
		for (const UQRItemInstance* Stack : Person.Inventory->GetLooseGoods())
		{
			if (!IsCargo(Stack) || Stack->Definition->MassKg > Kg || Stack->Definition->VolumeLiters > Litres) continue;
			if (Packs.Items.Num() < Packs.MaxSlots) return true;
			for (const UQRItemInstance* Into : Packs.Items)
				if (Into && Into->CanMergeWith(Stack) && Into->Quantity < Into->Definition->MaxStackSize) return true;
		}
		return false;
	}

	// How many units went over.
	int32 MoveAll(UQRInventoryComponent& From, UQRInventoryComponent& To, bool bCargoOnly)
	{
		int32 Moved = 0;
		for (UQRItemInstance* Stack : From.GetLooseGoods())
		{
			if (!bCargoOnly || IsCargo(Stack)) Moved += From.TransferStackTo(&To, Stack);
		}
		return Moved;
	}
}

AQRWildlife_TetherbackPackgrazer::AQRWildlife_TetherbackPackgrazer()
{
	SpeciesId          = FName("ANI_TETHERBACK_PACKGRAZER");
	SpeciesDisplayName = FText::FromString("Tetherback Packgrazer");
	BehaviorRole       = EQRWildlifeBehaviorRole::Prey;
	PreferredBiome     = EQRBiomeType::RockyHighland;
	MaxHealth          = 600.0f;                                  // bible
	MassKg             = 750.0f;                                  // ours
	MoveSpeedWalk      = float(QRFaunaTraits::WalkCm(2.0));       // bible 2.0 m/s
	MoveSpeedFlee      = float(QRFaunaTraits::FleeCm(2.0));
	// On a lead it goes faster than its own run; the run clip carries that.
	RunAnimSpeedThreshold = 260.0f;
	ThreatDetectionRadius = 900.0f;                               // ours: Docile_Slow
	NoiseFactor        = 0.30f;                                   // bible

	// Model: 427 x 110 x 222 cm.
	BodyLengthMeters   = 4.27f;
	BodyHeightMeters   = 2.22f;
	AttackDamage       = 20.0f;
	AttackRange        = 300.0f;

	Husbandry = CreateDefaultSubobject<UQRMountHusbandryComponent>(TEXT("Husbandry"));
	Husbandry->bRideable        = false;
	Husbandry->CarryCapacityKg  = 180.0f;                         // bible
	Husbandry->BaseTameDays     = 7.0f;                           // ours: between Courser and Dray
	Husbandry->P_tameFailPerDay = 0.08f;
	Husbandry->PanicThreshold   = 95.0f;                          // "even calmer than the Dray"

	Packs = CreateDefaultSubobject<UQRInventoryComponent>(TEXT("Packs"));
	Packs->MaxSlots = Packs->BaseSlots = 40;                      // ours
	Packs->InventoryGridW = 10;
	Packs->InventoryGridH = 4;
	Packs->MaxCarryWeightKg = Packs->BaseCarryWeightKg = Husbandry->CarryCapacityKg;
	Packs->MaxVolumeLiters  = Packs->BaseVolumeLiters  = 300.0f;  // ours

	DeathDrops.Add({ FName("FOD_GRAZER_MEAT_LARGE"), 5, 9, 1.0f });
	DeathDrops.Add({ FName("MAT_RAW_HIDE"),          3, 5, 0.9f });
	DeathDrops.Add({ FName("MAT_BONE_HEAVY"),        2, 3, 0.75f });
	DeathDrops.Add({ FName("MAT_SINEW_STRAND"),      2, 4, 0.6f });
}

void AQRWildlife_TetherbackPackgrazer::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	Husbandry->Packs = Packs;   // the save reads and refills it there
}

void AQRWildlife_TetherbackPackgrazer::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRWildlife_TetherbackPackgrazer, Leader);
}

float AQRWildlife_TetherbackPackgrazer::CargoKg() const
{
	return Packs ? Packs->GetCurrentWeightKg() : 0.0f;
}

FString AQRWildlife_TetherbackPackgrazer::Called() const
{
	return Husbandry->MountName.IsEmpty() ? FString(TEXT("The Packgrazer")) : Husbandry->MountName;
}

// ── On the lead ────────────────────────────────────────────────

bool AQRWildlife_TetherbackPackgrazer::SpeciesThink(AQRWildlifeAIController& Brain, float /*Now*/)
{
	if (!Leader) return false;
	const FVector Here = GetActorLocation();
	if (!IsValid(Leader) || !Leader->Survival || Leader->Survival->bIsDead)
	{
		Leader = nullptr;
		Brain.StayNear(Here);
		return true;
	}
	if (Husbandry->bPanicking || AIState == EQRWildlifeAIState::Fleeing || AIState == EQRWildlifeAIState::Fleeing_Injured)
	{
		Tell(Leader, FText::FromString(Called() + TEXT(" tears the lead from your hand and runs.")));
		Leader = nullptr;
		return false;
	}

	const FVector To = Leader->GetActorLocation() - Here;
	const QRFaunaTraits::ETether Want = QRFaunaTraits::Tether(To.Size2D(), AIState == EQRWildlifeAIState::Wandering);
	if (Want == QRFaunaTraits::ETether::Snap)
	{
		Tell(Leader, FText::FromString(Called() + TEXT(" is too far behind. The lead slips and it waits there.")));
		Leader = nullptr;
		Brain.StayNear(Here);
		return true;
	}
	if (Want == QRFaunaTraits::ETether::Wait)
	{
		Brain.Halt();
		return true;
	}
	SetAIState(EQRWildlifeAIState::Wandering);
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
		Move->MaxWalkSpeed = float(QRFaunaTraits::LeadPace(Want, CargoKg(), Husbandry->CarryCapacityKg)) * SlowScale;
	// To arm's length, not onto the person.
	Brain.WalkTo(Leader->GetActorLocation() - To.GetSafeNormal2D() * QRFaunaTraits::TetherSideCm);
	return true;
}

void AQRWildlife_TetherbackPackgrazer::OnThreatDetected_Implementation(AActor* Threat)
{
	// Someone it trusts is holding it. Its stress decides when that ends.
	if (!Leader) Super::OnThreatDetected_Implementation(Threat);
}

// ── F ──────────────────────────────────────────────────────────

QRFaunaTraits::EPackAct AQRWildlife_TetherbackPackgrazer::NextAct(const AQRCharacter& By, AQRDepotActor*& Depot) const
{
	Depot = nullptr;
	double Best = QRFaunaTraits::PackDepotCm + GetCapsuleComponent()->GetScaledCapsuleRadius();
	for (AQRDepotActor* Store : UQRColonyActorIndex::Depots(this))
	{
		const double Away = Store && Store->Storage ? FVector::Dist(Store->GetActorLocation(), GetActorLocation()) : Best;
		if (Away >= Best) continue;
		Best = Away;
		Depot = Store;
	}
	return QRFaunaTraits::PackAct(Husbandry->CurrentStressPool >= QRFaunaTraits::PackUpsetStress,
		Husbandry->CarriesFodder(&By), Depot != nullptr, CargoKg() > 0.0f, QRTetherbackLocal::CarriesCargo(By),
		Packs && QRTetherbackLocal::HasRoom(*Packs, By));
}

FText AQRWildlife_TetherbackPackgrazer::GetInteractPrompt_Implementation(AQRCharacter* By) const
{
	if (!By || !Husbandry->bIsTamed || Husbandry->bPanicking) return Husbandry->Prompt(By);
	if (!By->bIsCrouched)
		return FText::FromString(Leader.Get() == By ? TEXT("Let go of the lead  (crouch to load)")
			: TEXT("Take the lead  (crouch to load)"));
	const FString Load = FString::Printf(TEXT("  (%d of %d kg)"), FMath::RoundToInt(CargoKg()),
		FMath::RoundToInt(Husbandry->CarryCapacityKg));
	AQRDepotActor* Depot = nullptr;
	switch (NextAct(*By, Depot))
	{
	case QRFaunaTraits::EPackAct::Feed:     return FText::FromString(TEXT("Feed"));
	case QRFaunaTraits::EPackAct::Unload:   return FText::FromString(TEXT("Unload into the ") + Depot->DisplayName.ToString() + Load);
	case QRFaunaTraits::EPackAct::Load:     return FText::FromString(TEXT("Load your goods") + Load);
	case QRFaunaTraits::EPackAct::GiveBack: return FText::FromString(TEXT("Take the load off") + Load);
	default:                                return FText::FromString(TEXT("Nothing to load"));
	}
}

void AQRWildlife_TetherbackPackgrazer::Interact_Implementation(AQRCharacter* By)
{
	if (!By || !HasAuthority() || IsDead() || !By->Inventory) return;
	// Wild it is fed, frightened it is left alone, like any mount.
	if (!Husbandry->bIsTamed || Husbandry->bPanicking)
	{
		Husbandry->Interact(By);
		return;
	}
	// The client picked the target; check the reach here.
	const double Reach = By->InteractDistance + GetCapsuleComponent()->GetScaledCapsuleRadius() + 250.0;
	if (FVector::Dist(By->GetActorLocation(), GetActorLocation()) > Reach) return;
	if (!By->Survival || By->Survival->bIsDead) return;
	if (By->bIsCrouched)
	{
		WorkPack(*By);
		return;
	}
	AQRWildlifeAIController* Brain = Cast<AQRWildlifeAIController>(GetController());
	if (!Brain) return;
	if (Leader.Get() == By)
	{
		Leader = nullptr;
		Brain->StayNear(GetActorLocation());
		Tell(By, FText::FromString(Called() + TEXT(" waits here.")));
	}
	else
	{
		if (Leader) Tell(Leader, FText::FromString(TEXT("Someone else has taken ") + Called() + TEXT("'s lead.")));
		Leader = By;
		Brain->YieldToRider();
		Tell(By, FText::FromString(Called() + TEXT(" follows you.")));
	}
	ForceNetUpdate();
}

void AQRWildlife_TetherbackPackgrazer::WorkPack(AQRCharacter& By)
{
	AQRDepotActor* Depot = nullptr;
	FString Said;
	switch (NextAct(By, Depot))
	{
	case QRFaunaTraits::EPackAct::Feed:
		Husbandry->Interact(&By);
		return;
	case QRFaunaTraits::EPackAct::Unload:
		QRTetherbackLocal::MoveAll(*Packs, *Depot->Storage, false);
		Said = CargoKg() > 0.0f
			? FString::Printf(TEXT("The %s is full. %d kg stay on its back."), *Depot->DisplayName.ToString(), FMath::RoundToInt(CargoKg()))
			: FString::Printf(TEXT("Unloaded into the %s."), *Depot->DisplayName.ToString());
		break;
	case QRFaunaTraits::EPackAct::Load:
		if (QRTetherbackLocal::MoveAll(*By.Inventory, *Packs, true) == 0) Said = TEXT("There is no room left on its back.");
		else Said = FString::Printf(TEXT("%s carries %d of %d kg."), *Called(), FMath::RoundToInt(CargoKg()),
			FMath::RoundToInt(Husbandry->CarryCapacityKg));
		break;
	case QRFaunaTraits::EPackAct::GiveBack:
		if (QRTetherbackLocal::MoveAll(*Packs, *By.Inventory, false) == 0) Said = TEXT("You cannot carry any of it.");
		else if (CargoKg() > 0.0f) Said = FString::Printf(TEXT("You take what you can. %d kg stay on its back."), FMath::RoundToInt(CargoKg()));
		else Said = TEXT("You take the whole load.");
		break;
	default:
		Said = TEXT("It carries nothing, and you have no materials to load.");
		break;
	}
	Tell(&By, FText::FromString(Said));
	ForceNetUpdate();
}

// ── Death ──────────────────────────────────────────────────────

void AQRWildlife_TetherbackPackgrazer::SpillCargo()
{
	UWorld* World = GetWorld();
	if (!World || !Packs) return;
	const TArray<TObjectPtr<UQRItemInstance>> Load = Packs->Items;
	int32 Index = 0;
	for (UQRItemInstance* Stack : Load)
	{
		if (!Stack || !Stack->IsValid()) continue;
		// Down both sides of the body, on the ground.
		const double Along = (Index % 8 - 3.5) * 45.0;
		const double Side = Index % 2 == 0 ? 130.0 : -130.0;
		++Index;
		FVector Spot = GetActorLocation() + GetActorForwardVector() * Along + GetActorRightVector() * Side;
		FHitResult Ground;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(QRCargoSpill), false, this);
		if (World->LineTraceSingleByChannel(Ground, Spot + FVector(0.0, 0.0, 100.0), Spot - FVector(0.0, 0.0, 1500.0),
			ECC_WorldStatic, Query)) Spot = Ground.ImpactPoint + FVector(0.0, 0.0, 12.0);
		FActorSpawnParameters How;
		How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		AQRWorldItem* Dropped = World->SpawnActor<AQRWorldItem>(AQRWorldItem::StaticClass(), Spot, FRotator::ZeroRotator, How);
		if (!Dropped) continue;
		Dropped->ItemId = Stack->Definition->ItemId;
		Dropped->Quantity = Stack->Quantity;
		Dropped->CaptureInstanceState(Stack);
		Dropped->InitializeFrom(Stack->Definition, Stack->Quantity);
		Packs->ConsumeInstance(Stack, Stack->Quantity);
	}
}

void AQRWildlife_TetherbackPackgrazer::OnDied_Implementation(AActor* Killer)
{
	if (HasAuthority())
	{
		SpillCargo();
		Leader = nullptr;
	}
	Super::OnDied_Implementation(Killer);
}
