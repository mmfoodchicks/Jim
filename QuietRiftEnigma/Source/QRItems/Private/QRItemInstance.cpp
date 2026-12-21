#include "QRItemInstance.h"
#include "QRItemDefinition.h"
#include "QRInventoryComponent.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"
#include "QRMath.h"

void UQRItemInstance::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UQRItemInstance, Definition);
	DOREPLIFETIME(UQRItemInstance, Quantity);
	DOREPLIFETIME(UQRItemInstance, Durability);
	DOREPLIFETIME(UQRItemInstance, SpoilProgress);
	DOREPLIFETIME(UQRItemInstance, EdibilityState);
	DOREPLIFETIME(UQRItemInstance, InstanceGuid);
	DOREPLIFETIME(UQRItemInstance, LiquidML);
	DOREPLIFETIME(UQRItemInstance, bLiquidSafe);
	DOREPLIFETIME(UQRItemInstance, LoadedRounds);
	DOREPLIFETIME(UQRItemInstance, ContainerKind);
	DOREPLIFETIME(UQRItemInstance, GridX);
	DOREPLIFETIME(UQRItemInstance, GridY);
	DOREPLIFETIME(UQRItemInstance, bRotated);
}

void UQRItemInstance::Initialize(const UQRItemDefinition* InDefinition, int32 InQuantity)
{
	Definition     = InDefinition;
	Quantity       = InQuantity;
	InstanceGuid   = FGuid::NewGuid();
	SpoilProgress  = 0.0f;
	SpoilState     = EQRSpoilState::Fresh;
	LiquidML       = 0;
	bLiquidSafe    = false;
	LoadedRounds   = -1;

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
	RefreshSpoilState();
}

void UQRItemInstance::AdvanceSpoilByHours(float GameHoursElapsed)
{
	if (!Definition || GameHoursElapsed<=0.f) return;
	float Rate=Definition->FoodStats.SpoilRatePerHour;
	if (Definition->ItemId==TEXT("FOD_CAMP_ROAST") || Definition->ItemId==TEXT("FOD_COOKED_MEAT"))
		Rate=FMath::Max(Rate,.025f);
	else if (Definition->Category==EQRItemCategory::Food && Definition->ItemId.ToString().Contains(TEXT("_MEAT")))
		Rate=FMath::Max(Rate,.04f);
	if (Rate<=0.f) return;
	SpoilProgress = UQRMath::AdvanceSpoil(SpoilProgress, Rate, GameHoursElapsed);
	RefreshSpoilState();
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

void UQRItemInstance::OnRep_Quantity()  { NotifyCarrier(); }
void UQRItemInstance::OnRep_Durability() {}
void UQRItemInstance::OnRep_Spoil()
{
	RefreshSpoilState();
}
void UQRItemInstance::OnRep_Placement() { NotifyCarrier(); }
