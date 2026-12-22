// The farmer and the animals. The pens say what waits (UQRPenDirector::
// Chores); a farmer takes the most pressing one, walks there, does it, and
// looks again before going back to the beds. Fodder, planks and medicine come
// out of the stores, milk and eggs go into them with the ordinary delivery run
// (UQRHaulerComponent).
#include "QRNPCColonist.h"
#include "QRColonyActorIndex.h"
#include "QRDepotActor.h"
#include "QRGameMode.h"
#include "QRInventoryComponent.h"
#include "QRItemCatalog.h"
#include "QRItemDefinition.h"
#include "QRMountHusbandryComponent.h"
#include "QRNPCBrainComponent.h"
#include "QRPenDirector.h"
#include "QRPenPiece.h"
#include "QRWaterSource.h"
#include "QRWorkRules.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace QRFarmWork
{
	constexpr double GiveUpSeconds = 60.0;
	constexpr double ThereCm       = 320.0;
	constexpr double BucketCm      = 20000.0;   // how far they fetch water

	static bool HasPool(const UWorld* World, const FVector& Near)
	{
		for (TActorIterator<AQRWaterSource> It(World); It; ++It)
			if (!It->bBrine && It->GetComponentsBoundingBox(true).ComputeSquaredDistanceToPoint(Near) <= FMath::Square(BucketCm)) return true;
		return false;
	}

	// One dose for an animal, while a second is left for people.
	static FName TakeCure(const AActor* By, float WithinCm)
	{
		for (const char* Cure : QRPen::Cures)
		{
			const FName Id(Cure);
			UQRInventoryComponent* From = nullptr;
			int32 Have = 0;
			for (AQRDepotActor* Depot : AQRDepotActor::Within(By, By->GetActorLocation(), WithinCm))
			{
				const int32 Here = Depot && Depot->Storage ? Depot->Storage->CountItem(Id) : 0;
				Have += Here;
				if (Here > 0 && !From) From = Depot->Storage;
			}
			if (From && Have >= 2 && From->TryRemoveItem(Id, 1)) return Id;
		}
		return NAME_None;
	}
}

bool AQRNPCColonist::TickAnimalChores()
{
	UWorld* World = GetWorld();
	UQRPenDirector* Yards = UQRPenDirector::Get(this);
	if (!World || !Yards || !Brain || ColonistRole != EQRNPCRole::Farmer) return false;
	const double Now = World->GetTimeSeconds();

	if (ChoreKind == 0)
	{
		const UQRInventoryComponent* Pack = FindComponentByClass<UQRInventoryComponent>();
		if (Pack && !Pack->Items.IsEmpty()) return false;   // it carries something home first
		const FQRPenChore Next = Yards->TakeChore(*this, MaxClaimRangeCm);
		if (Next.What == EQRPenChore::None) return false;
		ChoreKind = uint8(Next.What);
		ChoreOn = Next.On;
		ChoreSince = Now;
	}

	AActor* const On = ChoreOn.Get();
	AQRPenPiece* Piece = Cast<AQRPenPiece>(On);
	UQRMountHusbandryComponent* Care = On && !Piece ? On->FindComponentByClass<UQRMountHusbandryComponent>() : nullptr;
	// An animal is seen to over the fence, by the gate.
	if (Care) Piece = Care->GetPen();
	const EQRPenChore What = EQRPenChore(ChoreKind);
	if (!Piece || Now - ChoreSince > QRFarmWork::GiveUpSeconds)
	{
		Yards->EndChore(On, Piece != nullptr);
		ChoreKind = 0;
		RefreshWorkPost();
		return false;
	}
	WorkReport = Yards->Named(What, *Piece, Care);
	const FVector Place = Piece->WorkAt(GetActorLocation());
	Brain->AssignedWorkPost = Place;
	if (FVector::Dist2D(GetActorLocation(), Place) > QRFarmWork::ThereCm) return true;

	bAtTask = true;
	const int32 Farming = QRWork::Level(TradeXP());
	bool bDone = true;
	switch (What)
	{
	case EQRPenChore::Shut:
		bDone = Piece->SetGate(false);
		break;
	case EQRPenChore::Mend:
		bDone = Piece->Mend(nullptr);
		if (!bDone) WorkReport = FString::Printf(TEXT("No planks to mend the gate of %s"), *Piece->Called());
		break;
	case EQRPenChore::Feed:
	{
		const AQRGameMode* GM = World->GetAuthGameMode<AQRGameMode>();
		// A few armfuls, as long as there is something to put in.
		bDone = false;
		const bool bPlenty = GM && GM->GetColonyFoodDays() > QRPen::SpareFoodDays;
		for (int32 Armful = 0; Armful < 3 && Piece->TopUp(bPlenty); ++Armful) bDone = true;
		if (!bDone) WorkReport = bPlenty ? TEXT("No fodder in the stores") : TEXT("No fodder: the food is for people first");
		break;
	}
	case EQRPenChore::Water:
		bDone = QRFarmWork::HasPool(World, Piece->GetActorLocation());
		if (bDone) Piece->Pour(QRPen::CarryLitres);
		else WorkReport = TEXT("No fresh water near enough for the animals");
		break;
	case EQRPenChore::Muck:
		bDone = Piece->Muck();
		break;
	case EQRPenChore::Treat:
	{
		const FName Cure = Care ? QRFarmWork::TakeCure(this, MaxClaimRangeCm) : NAME_None;
		bDone = !Cure.IsNone();
		if (bDone) Care->Treat(Farming, 0.0);
		else WorkReport = TEXT("No medicine to spare for the animals");
		break;
	}
	case EQRPenChore::Collect:
	{
		UQRInventoryComponent* Pack = FindComponentByClass<UQRInventoryComponent>();
		const UQRItemDefinition* Def = Care ? UQRItemDefinition::FindById(Care->ProductId) : nullptr;
		const int32 There = Care ? int32(Care->Waiting) : 0;
		int32 Left = There;
		if (Pack && Def && Pack->Items.IsEmpty()) Pack->TryAddByDefinition(Def, There, Left);
		bDone = Left < There;
		if (!bDone) break;
		Care->Waiting = uint8(Left);
		Career.DeliveryProduct = Care->ProductId;
		Career.DeliveryCredit = EQRNPCRole::Farmer;
		break;
	}
	default:
		break;
	}
	if (bDone && What != EQRPenChore::Collect && What != EQRPenChore::Shut) CreditTask(EQRNPCRole::Farmer, TEXT("Animals"));
	Yards->EndChore(On, !bDone);
	ChoreKind = 0;
	RefreshWorkPost();
	return true;
}
