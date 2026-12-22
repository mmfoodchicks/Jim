#include "QRItemInstance.h"
#include "QRItemDefinition.h"
#include "QRInventoryComponent.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"
#include "QRMath.h"
#include "QRCampFood.h"
#include "QRFoodRules.h"

void UQRItemInstance::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UQRItemInstance, Definition);
	DOREPLIFETIME(UQRItemInstance, DefinitionId);
	DOREPLIFETIME(UQRItemInstance, Quantity);
	DOREPLIFETIME(UQRItemInstance, Durability);
	DOREPLIFETIME(UQRItemInstance, SpoilProgress);
	DOREPLIFETIME(UQRItemInstance, EdibilityState);
	DOREPLIFETIME(UQRItemInstance, InstanceGuid);
	DOREPLIFETIME(UQRItemInstance, LiquidML);
	DOREPLIFETIME(UQRItemInstance, bLiquidSafe);
	DOREPLIFETIME(UQRItemInstance, LoadedRounds);
	DOREPLIFETIME(UQRItemInstance, bJammed);
	DOREPLIFETIME(UQRItemInstance, FittedParts);
	DOREPLIFETIME(UQRItemInstance, ContainerKind);
	DOREPLIFETIME(UQRItemInstance, GridX);
	DOREPLIFETIME(UQRItemInstance, GridY);
	DOREPLIFETIME(UQRItemInstance, bRotated);
}

void UQRItemInstance::Initialize(const UQRItemDefinition* InDefinition, int32 InQuantity)
{
	Definition     = InDefinition;
	DefinitionId   = InDefinition ? InDefinition->ItemId : NAME_None;
	Quantity       = InQuantity;
	InstanceGuid   = FGuid::NewGuid();
	SpoilProgress  = 0.0f;
	SpoilState     = EQRSpoilState::Fresh;
	LiquidML       = 0;
	bLiquidSafe    = false;
	LoadedRounds   = -1;
	bJammed        = false;
	FittedParts.Reset();

	if (Definition)
	{
		Durability     = Definition->MaxDurability > 0.0f ? Definition->MaxDurability : -1.0f;
		EdibilityState = Definition->FoodStats.DefaultEdibility;
		if (Definition->ItemId==TEXT("FOD_CAMP_ROAST") || Definition->ItemId==TEXT("FOD_COOKED_MEAT"))
			EdibilityState=EQREdibilityState::Safe;
	}
}

FString UQRItemInstance::GetLiquidLabel() const
{
	if (!Definition || Definition->LiquidCapacityML <= 0) return FString();
	if (LiquidML <= 0) return TEXT("empty");
	return FString::Printf(TEXT("%d mL, %s"), LiquidML, bLiquidSafe ? TEXT("safe") : TEXT("unsafe"));
}

void UQRItemInstance::CopyStateFrom(const UQRItemInstance* Other)
{
	if (!Other) return;
	Durability     = Other->Durability;
	SpoilProgress  = Other->SpoilProgress;
	EdibilityState = Other->EdibilityState;
	LiquidML       = Other->LiquidML;
	bLiquidSafe    = Other->bLiquidSafe;
	LoadedRounds   = Other->LoadedRounds;
	bJammed        = Other->bJammed;
	FittedParts    = Other->FittedParts;
	RefreshSpoilState();
}

void UQRItemInstance::AdvanceSpoilByHours(float GameHoursElapsed)
{
	if (!Definition || GameHoursElapsed<=0.f) return;
	// Only food goes off. Every definition carries the food struct's default
	// rate, so stone, ammunition and guns "rotted" too, and a stack older than
	// a day and a half would no longer join a fresh one.
	if (Definition->Category != EQRItemCategory::Food)
	{
		if (SpoilProgress > 0.0f)
		{
			SpoilProgress = 0.0f;
			RefreshSpoilState();
		}
		return;
	}
	float Rate=Definition->FoodStats.SpoilRatePerHour;
	if (Definition->ItemId==TEXT("FOD_CAMP_ROAST") || Definition->ItemId==TEXT("FOD_COOKED_MEAT"))
		Rate=FMath::Max(Rate,.025f);
	else if (Definition->ItemId.ToString().Contains(TEXT("_MEAT")))
		Rate=FMath::Max(Rate,.04f);
	// Once the package of a ration leaks, what is in it lasts two or three days.
	if ((Definition->FoodOriginClass==EQRFoodOriginClass::EarthSealed || Definition->FoodOriginClass==EQRFoodOriginClass::ShipRation) && !IsSealed())
		Rate=FMath::Max(Rate,.01f);
	if (Rate<=0.f) return;
	SpoilProgress = UQRMath::AdvanceSpoil(SpoilProgress, Rate, GameHoursElapsed);
	RefreshSpoilState();
}

bool UQRItemInstance::CanMergeWith(const UQRItemInstance* Other) const
{
	if (!Other || Other == this || !Definition || !Other->Definition) return false;
	if (Definition->ItemId != Other->Definition->ItemId || Definition->MaxStackSize <= 1) return false;
	if (LiquidML != 0 || Other->LiquidML != 0 || LoadedRounds >= 0 || Other->LoadedRounds >= 0) return false;
	if (!FMath::IsNearlyEqual(Durability, Other->Durability, 0.5f)) return false;
	return Definition->Category != EQRItemCategory::Food
		|| (QRCampFood::Usable(SpoilProgress) == QRCampFood::Usable(Other->SpoilProgress)
			&& FittedParts == Other->FittedParts);   // boar roast and berry roast stay apart
}

bool UQRItemInstance::IsDish() const
{
	if (!Definition || Definition->Category != EQRItemCategory::Food) return false;
	const QRFood::EOrigin Origin = QRFood::OriginOf(TCHAR_TO_ANSI(*Definition->ItemId.ToString()));
	return Origin == QRFood::EOrigin::Dish || Origin == QRFood::EOrigin::Dried;
}

bool UQRItemInstance::IsSealed() const
{
	if (!Definition || Definition->Category != EQRItemCategory::Food) return false;
	const EQRFoodOriginClass Origin = Definition->FoodOriginClass;
	return (Origin == EQRFoodOriginClass::EarthSealed || Origin == EQRFoodOriginClass::ShipRation)
		&& Definition->PackageIntegrity * (1.0f - SpoilProgress) > QRFood::PackageWholeAbove;
}

void UQRItemInstance::RememberIngredients(const TArray<FName>& Inputs)
{
	if (!IsDish()) return;
	FittedParts.Reset();
	for (const FName& Input : Inputs)
	{
		if (Input.IsNone()) continue;
		const FString Id = Input.ToString();
		// By the table's own spelling, so two roasts of one animal stack.
		if (const QRFood::FSource* Raw = QRFood::FindFood(TCHAR_TO_ANSI(*Id)))
			FittedParts.AddUnique(FName(Raw->Food.data()));   // a literal, so it ends in a zero
		else if (QRFood::OriginOf(TCHAR_TO_ANSI(*Id)) == QRFood::EOrigin::EarthCrop)
			FittedParts.AddUnique(Input);
	}
	FittedParts.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });
}

int32 UQRItemInstance::Absorb(const UQRItemInstance& From, int32 Count)
{
	if (!Definition) return 0;
	const int32 Take = FMath::Min(Count, Definition->MaxStackSize - Quantity);
	if (Take <= 0) return 0;
	const int32 Total = Quantity + Take;
	if (SpoilProgress != From.SpoilProgress)
	{
		if (From.SpoilProgress > SpoilProgress) EdibilityState = From.EdibilityState;
		SpoilProgress = (SpoilProgress * Quantity + From.SpoilProgress * Take) / float(Total);
		RefreshSpoilState();
	}
	Quantity = Total;
	return Take;
}

void UQRItemInstance::ApplyDurabilityDamage(float Amount)
{
	if (Durability < 0.0f)
		return;
	Durability = FMath::Max(0.0f, Durability - Amount);
}

void UQRItemInstance::RefreshSpoilState()
{
	if (SpoilProgress >= 1.0f)
		SpoilState = EQRSpoilState::Rotten;
	else if (SpoilProgress >= 0.75f)
		SpoilState = EQRSpoilState::Spoiled;
	else if (SpoilProgress >= 0.4f)
		SpoilState = EQRSpoilState::Aging;
	else
		SpoilState = EQRSpoilState::Fresh;
}

void UQRItemInstance::NotifyCarrier() const
{
	const AActor* Holder = GetTypedOuter<AActor>();
	const UQRInventoryComponent* Inv = Holder ? Holder->FindComponentByClass<UQRInventoryComponent>() : nullptr;
	if (Inv && Inv->Holds(this)) Inv->OnInventoryChanged.Broadcast();
}

void UQRItemInstance::OnRep_DefinitionId()
{
	if (Definition) return;
	Definition = UQRItemDefinition::FindById(DefinitionId);
	if (Definition) NotifyCarrier();
}

void UQRItemInstance::OnRep_Quantity()  { NotifyCarrier(); }
void UQRItemInstance::OnRep_Durability() {}
void UQRItemInstance::OnRep_Spoil()
{
	RefreshSpoilState();
}
void UQRItemInstance::OnRep_Liquid()    { NotifyCarrier(); }
void UQRItemInstance::OnRep_Fitted()    { NotifyCarrier(); }
void UQRItemInstance::OnRep_Placement() { NotifyCarrier(); }
