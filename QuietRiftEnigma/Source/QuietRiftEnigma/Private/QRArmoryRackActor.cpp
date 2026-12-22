#include "QRArmoryRackActor.h"
#include "QRDefenceDirector.h"
#include "QRDefenceRules.h"
#include "QRInventoryComponent.h"
#include "QRItemInstance.h"
#include "QRItemDefinition.h"
#include "Net/UnrealNetwork.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"


AQRArmoryRackActor::AQRArmoryRackActor()
{
	PrimaryActorTick.bCanEverTick = false;

	RackMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RackMesh"));
	SetRootComponent(RackMesh);
	RackMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	bReplicates = true;   // guests read the kit count for the prompt

	// The project's armory-bench station mesh reads as a weapon rack.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> RackAsset(
		TEXT("/Game/Meshes/stations/SM_ST_ARMORY_BENCH"));
	if (RackAsset.Succeeded())
	{
		RackMesh->SetStaticMesh(RackAsset.Object);
	}
}


FName AQRArmoryRackActor::KitItemId()
{
	static const FName Id(TEXT("KIT_MILITIA_BASIC"));
	return Id;
}

FName AQRArmoryRackActor::KitRoundsId()
{
	static const FName Id(TEXT("AMO_PISTOL"));
	return Id;
}

void AQRArmoryRackActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRArmoryRackActor, KitsStocked);
	DOREPLIFETIME(AQRArmoryRackActor, KitsCheckedOut);
	DOREPLIFETIME(AQRArmoryRackActor, RoundsIn);
}

bool AQRArmoryRackActor::CheckOutKit(int32* OutRounds)
{
	if (KitsStocked <= 0) return false;
	--KitsStocked;
	++KitsCheckedOut;
	const int32 Mag = FMath::Min(RoundsIn, QRDefence::KitRounds);
	RoundsIn -= Mag;
	RoundsOut += Mag;
	if (OutRounds) *OutRounds = Mag;
	return true;
}

int32 AQRArmoryRackActor::ReturnKit(int32 RoundsLeft)
{
	// Only a kit that left this rack comes back to it.
	if (KitsCheckedOut <= 0) return RoundsLeft;
	--KitsCheckedOut;
	++KitsStocked;
	RoundsOut = FMath::Min(RoundsOut, KitsCheckedOut * QRDefence::KitRounds);
	const int32 In = FMath::Clamp(RoundsLeft, 0, QRDefence::KitRounds);
	SetRoundsIn(RoundsIn + In);
	return RoundsLeft - In;
}

int32 AQRArmoryRackActor::StealKits(int32 Count)
{
	const int32 Gone = FMath::Clamp(Count, 0, KitsStocked);
	KitsStocked -= Gone;
	SetRoundsIn(RoundsIn - Gone * QRDefence::KitRounds);
	return Gone;
}

void AQRArmoryRackActor::SetRoundsIn(int32 Rounds)
{
	RoundsIn = FMath::Clamp(Rounds, 0, KitsStocked * QRDefence::KitRounds);
}

bool AQRArmoryRackActor::TopUpMagazines()
{
	const int32 Short = KitsStocked * QRDefence::KitRounds - RoundsIn;
	const UQRDefenceDirector* Director = Short > 0 && HasAuthority() ? UQRDefenceDirector::Get(this) : nullptr;
	if (!Director) return false;
	AActor* Source = Director->RoundsNear(KitRoundsId(), GetActorLocation(), QRDefence::StoreReachCm);
	const int32 Got = Source ? Director->DrawRounds(Source, KitRoundsId(), FMath::Min(Short, QRDefence::KitRounds)) : 0;
	SetRoundsIn(RoundsIn + Got);
	return Got > 0;
}

int32 AQRArmoryRackActor::AddKits(int32 Count)
{
	const int32 Fits = FMath::Clamp(Count, 0, GetFreePegs());
	KitsStocked += Fits;
	SetRoundsIn(RoundsIn + Fits * QRDefence::KitRounds);
	return Fits;
}

void AQRArmoryRackActor::ApplyStock(int32 SavedKits)
{
	KitsCheckedOut = 0;
	KitsStocked    = FMath::Clamp(SavedKits, 0, MaxKits);
	RoundsIn       = KitsStocked * QRDefence::KitRounds;
	RoundsOut      = 0;
}

bool AQRArmoryRackActor::PlayerUse(AActor* Player, FText& OutMessage)
{
	OutMessage = FText::GetEmpty();
	UQRInventoryComponent* Pack = Player ? Player->FindComponentByClass<UQRInventoryComponent>() : nullptr;
	if (!HasAuthority() || !Pack) return false;

	UQRItemInstance* Held = Pack->HandSlot.Get();
	const bool bHoldsKit = Held && Held->IsValid() && Held->Definition->ItemId == KitItemId();
	if (bHoldsKit)
	{
		if (GetFreePegs() <= 0)
		{
			OutMessage = NSLOCTEXT("QR", "RackFull", "The rack is full.");
			return false;
		}
		if (!Pack->ConsumeInstance(Held, 1)) return false;
		++KitsStocked;
		SetRoundsIn(RoundsIn + QRDefence::KitRounds);
		OutMessage = FText::Format(NSLOCTEXT("QR", "RackStored", "Militia Kit racked ({0} of {1})."),
			FText::AsNumber(KitsStocked), FText::AsNumber(MaxKits));
		return true;
	}

	if (KitsStocked <= 0)
	{
		OutMessage = KitsCheckedOut > 0
			? NSLOCTEXT("QR", "RackAllOut", "Every kit is out with a fighter.")
			: NSLOCTEXT("QR", "RackEmpty", "The rack is empty. Hold a Militia Kit and press F to rack it.");
		return false;
	}
	const UQRItemDefinition* KitDef = UQRItemDefinition::FindById(KitItemId());
	int32 Remainder = 0;
	if (!KitDef || Pack->TryAddByDefinition(KitDef, 1, Remainder) != EQRInventoryResult::Success || Remainder > 0)
	{
		OutMessage = NSLOCTEXT("QR", "RackNoRoom", "No room in your pack for a Militia Kit.");
		return false;
	}
	--KitsStocked;
	SetRoundsIn(RoundsIn - QRDefence::KitRounds);
	OutMessage = FText::Format(NSLOCTEXT("QR", "RackTaken", "Took a Militia Kit ({0} left)."),
		FText::AsNumber(KitsStocked));
	return true;
}

FText AQRArmoryRackActor::GetUsePrompt(const AActor* Player) const
{
	const UQRInventoryComponent* Pack = Player ? Player->FindComponentByClass<UQRInventoryComponent>() : nullptr;
	const UQRItemInstance* Held = Pack ? Pack->HandSlot.Get() : nullptr;
	const FText Count = FText::Format(NSLOCTEXT("QR", "RackCountRounds", "{0}/{1}, {2} rounds loaded"),
		FText::AsNumber(KitsStocked), FText::AsNumber(MaxKits), FText::AsNumber(RoundsIn));
	if (Held && Held->IsValid() && Held->Definition->ItemId == KitItemId())
	{
		return GetFreePegs() > 0
			? FText::Format(NSLOCTEXT("QR", "RackPromptStore", "Rack the Militia Kit ({0})"), Count)
			: FText::Format(NSLOCTEXT("QR", "RackPromptFull", "Weapon rack: full ({0})"), Count);
	}
	return KitsStocked > 0
		? FText::Format(NSLOCTEXT("QR", "RackPromptTake", "Take a Militia Kit ({0})"), Count)
		: FText::Format(NSLOCTEXT("QR", "RackPromptEmpty", "Weapon rack: no kits ({0})"), Count);
}

AQRArmoryRackActor* AQRArmoryRackActor::FindNearestWithKit(UWorld* World, const FVector& From, float MaxRangeCm)
{
	if (!World) return nullptr;
	AQRArmoryRackActor* Best = nullptr;
	float BestD2 = MaxRangeCm * MaxRangeCm;
	for (TActorIterator<AQRArmoryRackActor> It(World); It; ++It)
	{
		AQRArmoryRackActor* Rack = *It;
		if (!Rack || Rack->GetKitsAvailable() <= 0) continue;
		const float D2 = FVector::DistSquared2D(From, Rack->GetActorLocation());
		if (D2 < BestD2)
		{
			BestD2 = D2;
			Best   = Rack;
		}
	}
	return Best;
}
