#include "QRCampCount.h"
#include "QRCampFood.h"
#include "QRColonyActorIndex.h"
#include "QRColonyBoardComponent.h"
#include "QRCraftingBench.h"
#include "QRCraftingComponent.h"
#include "QRDefencePiece.h"
#include "QRDepotActor.h"
#include "QRDirectiveRules.h"
#include "QRDragSled.h"
#include "QRFoodRules.h"
#include "QRGameMode.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMountHusbandryComponent.h"
#include "QRNPCColonist.h"
#include "QRPowerRules.h"
#include "QRResearchComponent.h"
#include "QRSurvivalComponent.h"
#include "QRWildlifeBase.h"
#include "QRWorkdayRules.h"
#include "EngineUtils.h"

namespace QRCampCount
{
	template<typename F>
	static void EachStored(const UObject* World,F Do)
	{
		for (AQRDepotActor* Depot : UQRColonyActorIndex::Depots(World))
			if (Depot && Depot->Storage)
				for (const auto& Item : Depot->Storage->Items)
					if (Item && Item->IsValid()) Do(*Depot,*Item);
	}

	template<typename F>
	static void EachLocker(const UObject* World,F Do)
	{
		if (const UWorld* Place=World ? World->GetWorld() : nullptr)
			for (TActorIterator<AQRDefencePiece> It(Place); It; ++It)
				if (It->GetPlace()==QRDefence::Place::Locker) Do(**It);
	}

	static bool IsMeat(const FString& Id) { return Id.Contains(TEXT("MEAT")); }

	FGoods Goods(const UObject* World)
	{
		FGoods Sum;
		EachStored(World,[&](const AQRDepotActor& Depot,const UQRItemInstance& Item)
		{
			if (AQRDepotActor::IsCrewTool(Item.Definition)) return;
			const QRDepot::Kind Home=AQRDepotActor::HomeOf(Item.Definition);
			if (Home==QRDepot::Kind::General) return;
			const int32 At=int32(Home);
			Sum.All[At]+=Item.Quantity;
			if (Depot.GetKind()==Home) Sum.Kept[At]+=Item.Quantity;
			else if (Depot.GetKind()!=QRDepot::Kind::General) Sum.Stray[At]+=Item.Quantity;
		});
		// An ammunition locker is an armory store too.
		EachLocker(World,[&](const AQRDefencePiece& Locker)
		{
			if (!Locker.Stock) return;
			for (const auto& Item : Locker.Stock->Items)
				if (Item && Item->IsValid())
				{
					Sum.All[int32(QRDepot::Kind::Armory)]+=Item->Quantity;
					Sum.Kept[int32(QRDepot::Kind::Armory)]+=Item->Quantity;
				}
		});
		return Sum;
	}

	int32 Wish(const UObject* World,QRStock::Good Of)
	{
		const UWorld* Place=World ? World->GetWorld() : nullptr;
		const auto* Mode=Place ? Place->GetAuthGameMode<AQRGameMode>() : nullptr;
		return Mode && Mode->WorkOrders.Wishes.IsValidIndex(int32(Of)) ? Mode->WorkOrders.Wishes[int32(Of)] : QRStock::NoWish;
	}

	int32 Want(const UObject* World,QRDepot::Kind Kind,int32 Heads)
	{
		const int32 Of=QRStock::OfStore(Kind);
		return QRStock::Want(Of<0 ? QRStock::NoWish : Wish(World,QRStock::Good(Of)),QRDepot::Target(Kind,Heads));
	}

	int32 Filled(const UObject* World,const FGoods& Have,int32 Heads)
	{
		int32 Full=0;
		for (int32 I=1; I<QRDepot::KindCount; ++I)
			if (Have.All[I]>=Want(World,QRDepot::Kind(I),Heads)) ++Full;
		return Full;
	}

	int32 Stores(const UObject* World,QRDepot::Kind Kind)
	{
		int32 Count=0;
		for (const AQRDepotActor* Depot : UQRColonyActorIndex::Depots(World)) Count+=Depot && Depot->GetKind()==Kind;
		if (Kind==QRDepot::Kind::Armory) EachLocker(World,[&Count](const AQRDefencePiece&) { ++Count; });
		return Count;
	}

	// A food crate or a cold store is no depot to unload logs at.
	static bool TakesAll(const AQRDepotActor* Depot) { return Depot && Depot->Storage && Depot->Storage->IsGeneral(); }

	int32 Depots(const UObject* World)
	{
		int32 Count=0;
		for (const AQRDepotActor* Depot : UQRColonyActorIndex::Depots(World)) Count+=TakesAll(Depot);
		return Count;
	}

	int32 Relays(const UObject* World,const FVector& Camp)
	{
		int32 Count=0;
		for (const AQRDepotActor* Depot : UQRColonyActorIndex::Depots(World))
			Count+=TakesAll(Depot) && FVector::DistSquared2D(Depot->GetActorLocation(),Camp)>=FMath::Square(RelayFromCm);
		return Count;
	}

	int32 Sleds(UWorld* World)
	{
		int32 Count=0;
		if (!World) return 0;
		for (TActorIterator<AQRDragSled> It(World); It; ++It) ++Count;
		const auto CountIn=[&Count](const UQRInventoryComponent* Pack)
		{
			if (!Pack) return;
			for (const auto& Item : Pack->Items)
				if (Item && Item->IsValid() && AQRDragSled::IsSledItem(Item->Definition->ItemId)) Count+=Item->Quantity;
		};
		for (const AQRDepotActor* Depot : UQRColonyActorIndex::Depots(World)) if (Depot) CountIn(Depot->Storage);
		for (FConstPlayerControllerIterator It=World->GetPlayerControllerIterator(); It; ++It)
			if (const APlayerController* PC=It->Get())
				if (const APawn* Body=PC->GetPawn()) CountIn(Body->FindComponentByClass<UQRInventoryComponent>());
		return Count;
	}

	int32 WornTools(const UObject* World)
	{
		int32 Count=0;
		const auto Look=[&Count](const UQRItemInstance& Item)
		{
			const float Full=Item.Definition->MaxDurability;
			if (AQRDepotActor::IsCrewTool(Item.Definition) && Full>0.f && Item.Durability>=0.f && Item.Durability<Full*WornBelow)
				Count+=Item.Quantity;
		};
		EachStored(World,[&](const AQRDepotActor&,const UQRItemInstance& Item) { Look(Item); });
		for (const AQRNPCColonist* Person : UQRColonyActorIndex::Colonists(World))
			if (Person && Person->bRecruited)
				if (const auto* Pack=Person->FindComponentByClass<UQRInventoryComponent>())
					for (const auto& Item : Pack->Items) if (Item && Item->IsValid()) Look(*Item);
		return Count;
	}

	int32 Waiting(const UObject* World,std::string_view Ids)
	{
		int32 Count=0;
		for (AActor* Table : UQRColonyActorIndex::Benches(World))
		{
			const auto* Bench=Cast<AQRCraftingBench>(Table);
			if (!Bench || !Bench->Crafting || !Bench->Crafting->bIsBlocked) continue;
			int32 Missing=0;
			const FName Wants=Bench->Crafting->GetCurrentDemandItem(Missing);
			if (Wants.IsNone()) continue;
			const FTCHARToUTF8 Key(*Wants.ToString());
			Count+=Ids.empty() || QRDirective::Match(Ids,std::string_view(Key.Get(),Key.Length()));
		}
		return Count;
	}

	void Served(const UObject* World,int32& Out,int32& Without)
	{
		Out=Without=0;
		for (const AActor* Table : UQRColonyActorIndex::Benches(World))
		{
			if (!Table) continue;
			TArray<UQRInventoryComponent*> Reach;
			AQRDepotActor::StoragesServing(Table->GetWorld(),Table->GetActorLocation(),Reach);
			++(Reach.IsEmpty() ? Without : Out);
		}
	}

	int32 ShortOfPower(const UObject* World)
	{
		int32 Count=0;
		for (AActor* Table : UQRColonyActorIndex::Benches(World))
		{
			const auto* Bench=Cast<AQRCraftingBench>(Table);
			if (!Bench || !Bench->Crafting) continue;
			// A bench that runs without power is not short of it until it is wired up.
			const auto Now=QRPower::State(Bench->Crafting->PowerState);
			Count+=Bench->Crafting->PowerNeed!=0 && (Now==QRPower::State::NoPower || Now==QRPower::State::Brownout);
		}
		return Count;
	}

	int32 StuckProjects(const UObject* World)
	{
		int32 Count=0;
		for (AActor* Table : UQRColonyActorIndex::Benches(World))
		{
			const auto* Bench=Cast<AQRCraftingBench>(Table);
			if (!Bench || !Bench->IsResearchBench() || Bench->ResearchProjectId.IsNone() ||
				UQRResearchComponent::IsMicroResearch(Bench->ResearchProjectId)) continue;
			const UQRResearchComponent* Research=Bench->GetResearch();
			Count+=Research && !Research->GetMissingReferences(Bench->ResearchProjectId).IsEmpty();
		}
		return Count;
	}

	int32 SpoiledFood(const UObject* World)
	{
		int32 Count=0;
		EachStored(World,[&Count](const AQRDepotActor&,const UQRItemInstance& Item)
		{
			if (Item.Definition->Category==EQRItemCategory::Food && !QRCampFood::Usable(Item.SpoilProgress)) Count+=Item.Quantity;
		});
		return Count;
	}

	int32 Untested(const UObject* World,bool bMeat,bool bPlants)
	{
		const auto* Board=UQRColonyBoardComponent::Get(World);
		if (!Board) return 0;
		TSet<FName> Found;
		EachStored(World,[&](const AQRDepotActor&,const UQRItemInstance& Item)
		{
			const FName Id=Item.Definition->ItemId;
			if (Item.Definition->Category!=EQRItemCategory::Food || Found.Contains(Id)) return;
			const FString Name=Id.ToString();
			if (!(IsMeat(Name) ? bMeat : bPlants)) return;
			const FTCHARToUTF8 Key(*Name);
			if (QRFood::OriginOf(std::string_view(Key.Get(),Key.Length()))!=QRFood::EOrigin::Alien) return;
			const FQRFoodNote* Note=Board->Foods.FindByPredicate([Id](const FQRFoodNote& Each) { return Each.Food==Id; });
			if (!Note || Note->Known<uint8(QRFood::EKnown::Tested)) Found.Add(Id);
		});
		return Found.Num();
	}

	bool IsWounded(const AQRNPCColonist& Person)
	{
		return Person.Survival && (Person.Survival->GetHealthPercent()<.5f || !Person.Survival->ActiveInjuries.IsEmpty());
	}
	bool IsTired(const AQRNPCColonist& Person)
	{
		return QRWorkday::Band(Person.Career.Tiredness,Person.Career.bSpent)>=2;
	}

	int32 HungryMounts(UWorld* World)
	{
		int32 Count=0;
		for (TActorIterator<AQRWildlifeBase> It(World); It; ++It)
			if (const auto* Care=It->IsDead() ? nullptr : It->FindComponentByClass<UQRMountHusbandryComponent>())
				Count+=Care->bPenned ? Care->GetHunger()>=QRPen::HungryAt
					: Care->bIsTamed && Care->HoursSinceLastCare>Care->FeedIntervalHours*1.25f;
		return Count;
	}
}
