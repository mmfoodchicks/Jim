#include "QRHaulerComponent.h"
#include "QRMending.h"
#include "QRUpkeep.h"
#include "QRCave.h"
#include "QRNPCMovement.h"
#include "QRNPCColonist.h"
#include "QRCampLife.h"
#include "QRPeople.h"
#include "QRResearchComponent.h"
#include "QRMissionDirector.h"
#include "QRDepotActor.h"
#include "QRFoodStore.h"
#include "QRCampFood.h"
#include "QRSaveSnapshotLibrary.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRCraftingComponent.h"
#include "QRCivilianReactionComponent.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "QRNPCBrainComponent.h"
#include "QRGameMode.h"
#include "QRCraftingBench.h"
#include "QRFramePiece.h"
#include "QRMineralNode.h"
#include "QRWorldItem.h"
#include "QRMoraleRules.h"
#include "QRWeatherComponent.h"
#include "QRWorkRules.h"
#include "QRWorkTools.h"
#include "QRWorkdayRules.h"
#include "QRCampCount.h"
#include "QRColonyActorIndex.h"
#include "QRFuelRules.h"
#include "QRItemCatalog.h"
#include "QRPowerPiece.h"

namespace QRRoutes
{
	static UQRItemInstance* Stack(UQRInventoryComponent* Inv,FName Id,bool Working=false)
	{
		if (Inv)
			for (const auto& I : Inv->Items)
				if (I && I->IsValid() && I->Definition->ItemId==Id && (!Working || !I->IsBroken())) return I.Get();
		return nullptr;
	}

	static bool Room(UQRInventoryComponent* Inv,const UQRItemDefinition* Def)
	{
		if (!Inv || !Def || Inv->GetCurrentWeightKg()+Def->MassKg>Inv->MaxCarryWeightKg ||
			Inv->GetCurrentVolumeLiters()+Def->VolumeLiters>Inv->MaxVolumeLiters) return false;
		if (Inv->Items.Num()<Inv->MaxSlots) return true;
		for (const auto& I : Inv->Items)
			if (I && I->Definition.Get()==Def && I->Quantity<Def->MaxStackSize) return true;
		return false;
	}

	// 1 as new, 0 broken; things that do not wear are always 1.
	static float Condition(const UQRItemInstance* Item)
	{
		const UQRItemDefinition* Def=Item ? Item->Definition.Get() : nullptr;
		return Def && Def->MaxDurability>0.f && Item->Durability>=0.f ? Item->Durability/Def->MaxDurability : 1.f;
	}

	// The most worn thing in a store that can be mended from the same store.
	static UQRItemInstance* Worn(const UQRInventoryComponent* Inv)
	{
		UQRItemInstance* Worst=nullptr;
		if (Inv)
			for (const auto& I : Inv->Items)
				if (I && I->IsValid() && Condition(I)<QRWorkday::MendBelow && Inv->CanRepair(I) &&
					(!Worst || Condition(I)<Condition(Worst))) Worst=I;
		return Worst;
	}

	// Worn, and the part to mend it lies in another store: where, and how many.
	static AQRDepotActor* PartsFor(const AQRDepotActor* Shop,const TArray<AQRDepotActor*>& Depots,FName& Part,int32& Count)
	{
		for (const auto& I : Shop->Storage->Items)
		{
			const UQRItemDefinition* Def=I && I->IsValid() ? I->Definition.Get() : nullptr;
			if (!Def || Condition(I)>=QRWorkday::MendBelow || Def->RepairItemId.IsNone() || Def->RepairCount<1) continue;
			for (AQRDepotActor* D : Depots)
				if (D!=Shop && D->Storage->HasItem(Def->RepairItemId,Def->RepairCount))
				{
					Part=Def->RepairItemId;
					Count=Def->RepairCount;
					return D;
				}
		}
		return nullptr;
	}

	static bool Available(const AActor* Worker,const AActor* Target,float Reach)
	{
		if (!Target || Worker->GetDistanceTo(Target)>Reach+90.f ||
			FMath::Abs(Worker->GetActorLocation().Z-Target->GetActorLocation().Z)>175.) return false;
		FHitResult Hit;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(QRCrewReach),false,Worker);
		return !Worker->GetWorld()->LineTraceSingleByChannel(Hit,Worker->GetActorLocation(),
			Target->GetActorLocation()+FVector(0,0,45),ECC_Visibility,Query) || Hit.GetActor()==Target;
	}
}

UQRHaulerComponent::UQRHaulerComponent()
{
	PrimaryComponentTick.bCanEverTick=true;
	PrimaryComponentTick.TickInterval=.1f;
}

void UQRHaulerComponent::Phase(EQRHaulerState Next)
{
	State=Next;
	// Brain animation derives speed from per-frame displacement. Only travel needs frame ticks.
	SetComponentTickInterval(Next==EQRHaulerState::MoveToDepot || Next==EQRHaulerState::MoveToStation ? 0.f : .1f);
	Elapsed=Blocked=0.f;
}

void UQRHaulerComponent::AbortRun()
{
	Phase(EQRHaulerState::Idle);
	Site.Reset();
	Depot.Reset();
	Pickup=NAME_None;
	Amount=0;
	YieldIndex=INDEX_NONE;
	Job=EJob::Return;
}

void UQRHaulerComponent::ReleaseFrom(const AActor* Station)
{
	if (!Station) return;
	if (Avoid.Get()==Station) Avoid.Reset();
	if (Depot.Get()==Station || Site.Get()==Station) AbortRun();
}

void UQRHaulerComponent::DropCargo()
{
	AbortRun();
	if (!GetOwner() || !GetOwner()->HasAuthority()) return;
	auto* Pack=GetOwner()->FindComponentByClass<UQRInventoryComponent>();
	if (!Pack) return;
	const auto Cargo=Pack->Items;
	for (const auto& Item : Cargo)
	{
		if (!Item || !Item->IsValid()) continue;
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (auto* Drop=GetWorld()->SpawnActor<AQRWorldItem>(GetOwner()->GetActorLocation(),FRotator::ZeroRotator,Params))
		{
			Drop->InitializeFrom(Item->Definition,Item->Quantity);
			Drop->CaptureInstanceState(Item);
			Pack->ConsumeInstance(Item,Item->Quantity);
		}
	}
}

void UQRHaulerComponent::Reject(AQRNPCColonist* Person,AActor* Target,FName Why)
{
	Avoid=Target;
	RetryAfter=GetWorld()->GetTimeSeconds()+15.f;
	Person->WorkBlocker=Why;
	Person->WorkReport=AQRNPCColonist::Guidance(Why);
	AbortRun();
}

TArray<AQRDepotActor*> UQRHaulerComponent::StoresInReach(const AQRNPCColonist* Person,float ReachScale) const
{
	const double Radius=FMath::Square(double(SearchRadiusCm)*ReachScale);
	TArray<AQRDepotActor*> List;
	for (AQRDepotActor* It : UQRColonyActorIndex::Depots(Person))
		if (It->Storage && It!=Avoid.Get() && (FVector::DistSquared(Person->Brain->HomePosition,It->GetActorLocation())<=Radius ||
			Person->GetDistanceTo(It)<=SearchRadiusCm)) List.Add(It);
	return List;
}

bool UQRHaulerComponent::HeadForStore(AQRNPCColonist* Person,UQRInventoryComponent* Pack,const TArray<AQRDepotActor*>& Depots)
{
	// The load decides where; the tools go along with it.
	AQRDepotActor* Goal=nullptr;
	for (int32 Pass=0; Pass<2 && !Goal; ++Pass)
		for (const auto& Item : Pack->Items)
			if (Item && Item->IsValid() && AQRDepotActor::IsCrewTool(Item->Definition)==(Pass==1))
			{
				Goal=AQRDepotActor::StoreFor(Depots,Item->Definition,Person->GetActorLocation());
				if (Goal) break;
			}
	if (!Goal) return false;
	Site.Reset();
	Job=EJob::Return;
	Depot=Goal;
	Person->WorkReport=TEXT("Carrying supplies to the ")+Goal->DisplayName.ToString();
	Phase(EQRHaulerState::MoveToDepot);
	return true;
}

void UQRHaulerComponent::Plan(AQRNPCColonist* Person,UQRInventoryComponent* Pack)
{
	using namespace QRRoutes;
	if (GetWorld()->GetTimeSeconds()>=RetryAfter) Avoid.Reset();
	const auto Role=Person->ColonistRole;
	AssignedRole=uint8(Role);
	const bool Loaded=!Pack->Items.IsEmpty();
	const bool Mining=Role==EQRNPCRole::Miner;
	const auto* Mode=GetWorld()->GetAuthGameMode<AQRGameMode>();
	const bool TimberRush=Mode && Mode->WorkOrders.TimberFocusHours>0 && Role==EQRNPCRole::Gatherer && Person->TeamFocus!=2;
	const bool MineRoute=Mode && Mode->IsMissionComplete(AQRGameMode::QuarryOrder()) && Mining;
	const bool Gathering=Role==EQRNPCRole::Gatherer || Mining;
	const bool Builder=Role==EQRNPCRole::Builder || Role==EQRNPCRole::Engineer;
	const bool Porter=Role==EQRNPCRole::Hauler;
	CarryCapacity=FMath::Max(1,FMath::RoundToInt32(GetDefault<UQRHaulerComponent>()->CarryCapacity*QRPeople::Of(*Person).Carry*
		UQRResearchComponent::ColonyBonus(Person,FName(TEXT("ColonistCarry")))));
	// Water for the camp comes on foot, two buckets at a time.
	if (auto* Life=UQRCampLife::Get(this); Life && (Porter || Role==EQRNPCRole::Gatherer || Role==EQRNPCRole::Cook) &&
		!Loaded && !Person->bAtTask && Life->FetchWater(*Person)) return;
	if (!Loaded && !Gathering && !Builder && !Porter)
	{
		// Jobs done at a post write their own line (QRNPCColonist.cpp, QRWork*.cpp).
		const bool Bench=Role==EQRNPCRole::Cook || Role==EQRNPCRole::Researcher || Role==EQRNPCRole::Hunter;
		if (!Bench) Person->WorkBlocker=NAME_None;
		if (!Bench && Role!=EQRNPCRole::Farmer && Role!=EQRNPCRole::Medic && Role!=EQRNPCRole::Guard) Person->WorkReport.Reset();
		return;
	}
	// A cook empties the pack when the fire is done, not after every dish.
	if (Role==EQRNPCRole::Cook && Person->bAtTask) return;
	const auto Home=Person->Brain->HomePosition;
	const auto* Life=UQRCampLife::Get(Person);
	const double Radius=FMath::Square(double(SearchRadiusCm)*(MineRoute ? 1.25 : 1.)*(Life ? Life->Reach(*Person) : 1.f));
	const TArray<AQRDepotActor*> Depots=StoresInReach(Person,MineRoute ? 1.25f : 1.f);
	if (Loaded && HeadForStore(Person,Pack,Depots)) return;
	TSet<AActor*> Claimed;
	for (TActorIterator<AQRNPCColonist> It(GetWorld()); It; ++It)
		if (*It!=Person)
			if (auto* Route=It->FindComponentByClass<UQRHaulerComponent>(); Route && Route->Site.IsValid() && Route->Job!=EJob::Sort && Route->Job!=EJob::Hang)
				Claimed.Add(Route->Site.Get());
	if (Avoid.IsValid()) Claimed.Add(Avoid.Get());
	float Best=0.f;
	FName Issue=NAME_None;
	if (Loaded || (Gathering && Depots.IsEmpty())) Issue=Depots.IsEmpty() ? TEXT("Depot") : TEXT("Space");
	else if (Gathering)
	{
		Issue=TEXT("Nodes");
		// Index the stock of every store once. Each candidate competes on actual scarcity and trip length.
		struct FTool { FName Id; AQRDepotActor* From; };
		struct FYard { const UQRItemDefinition* Def; TArray<AQRDepotActor*> Stores; };
		TMap<FGameplayTag,FTool> Tools;
		TMap<FName,int32> Stock;
		for (AQRDepotActor* D : Depots)
			for (const auto& Item : D->Storage->Items)
			{
				if (!Item || !Item->IsValid()) continue;
				Stock.FindOrAdd(Item->Definition->ItemId)+=Item->Quantity;
				if (Item->IsBroken()) continue;
				TArray<FGameplayTag> Uses;
				QRHeldToolTags(Item->Definition,Uses);
				for (auto Use : Uses)
					if (const FTool* Other=Tools.Find(Use); !Other || Person->GetDistanceTo(D)<Person->GetDistanceTo(Other->From))
						Tools.Add(Use,FTool{Item->Definition->ItemId,D});
			}
		// A wish of the player counts the whole kind, not the one sort (QRStockRules.h).
		int32 Wishes[QRStock::GoodCount], Kinds[QRDepot::KindCount]={};
		bool bWish=false;
		for (int32 I=0; I<QRStock::GoodCount; ++I) bWish|=(Wishes[I]=QRCampCount::Wish(this,QRStock::Good(I)))>=0;
		if (bWish)
			for (const AQRDepotActor* D : Depots)
				for (const auto& Item : D->Storage->Items)
					if (Item && Item->IsValid() && !AQRDepotActor::IsCrewTool(Item->Definition))
						Kinds[int32(AQRDepotActor::HomeOf(Item->Definition))]+=Item->Quantity;
		const bool bOre=Mining && Wishes[int32(QRStock::Good::Ore)]>0;
		// Where a thing is brought: the stores that fit it best and have room.
		TMap<FName,FYard> Yards;
		// Somebody who has lost heart keeps close to the stores, and stays in when a storm is about.
		const bool bTimid=Person->RefusesRoughWork();
		const bool bStayIn=bTimid && Mode && Mode->Weather && Mode->Weather->KeepsPeopleIn();
		const double Dares=FMath::Min(Radius,bStayIn ? 0. : bTimid ? FMath::Square(double(QRMorale::NearCampCm)) : MAX_dbl);
		bool bTooFar=false;
		auto YardOf=[&](FName Id) -> const FYard&
		{
			if (const FYard* Found=Yards.Find(Id)) return *Found;
			FYard Yard{FQRSaveSnapshot::ResolveItemDefinition(Id),{}};
			int32 BestFit=0;
			for (AQRDepotActor* D : Depots)
			{
				const int32 Fits=D->FitOf(Yard.Def);
				if (Fits<BestFit || !D->TakesDeliveries() || !D->HasRoomFor(Yard.Def)) continue;
				if (Fits>BestFit) Yard.Stores.Reset();
				BestFit=Fits;
				Yard.Stores.Add(D);
			}
			return Yards.Add(Id,MoveTemp(Yard));
		};
		for (TActorIterator<AQRHarvestableBase> It(GetWorld()); It; ++It)
		{
			if (Claimed.Contains(*It) || !It->CanBeHarvested()) continue;
			const FVector There=It->GetActorLocation();
			double Nearest=MAX_dbl;
			for (const AQRDepotActor* D : Depots) Nearest=FMath::Min(Nearest,FVector::DistSquared(D->GetActorLocation(),There));
			if (Nearest>Radius) continue;
			if (Nearest>Dares) { bTooFar=true; continue; }
			auto* Mineral=Cast<AQRMineralNode>(*It);
			// Nobody is sent to dig under a roof that may come down.
			if (Mineral && AQRCave::Covers(GetWorld(),There)) continue;
			if ((Mining && !Mineral) || (Mineral && (Mineral->bStarterShard || Mineral->Kind==EQRNodeKind::Pebbles))) continue;
			for (int32 I=0; I<It->HarvestYields.Num(); ++I)
			{
				const auto& Y=It->HarvestYields[I];
				if (Y.DropChance<1.f || Y.MinQuantity<1) continue;
				const FName Id=Y.ItemId;
				const bool Primary=Mining ? Id==TEXT("MAT_STONE_CHUNK") : Id==TEXT("MAT_GLASSBARK_LOG");
				const auto HomeStore=[&]() { return AQRDepotActor::HomeOf(YardOf(Id).Def); };
				// Ore is only dug when the player asks for some: nobody else needs it by the load.
				const bool Secondary=Mining ? Id==TEXT("MAT_SCRAP_METAL") || (bOre && HomeStore()==QRDepot::Kind::Ore) :
					Id==TEXT("MAT_FIBER_BUNDLE") || Id==TEXT("MAT_BRANCH") || Id==TEXT("MAT_REED_FIBER") ||
					Id.ToString().EndsWith(TEXT("_LOG"));
				if (!Primary && !Secondary) continue;
				if (Id==TEXT("MAT_BRANCH") && !Mineral) continue;
				if (Mining && Primary && !Y.RequiredToolTag.IsValid()) continue;
				const QRDepot::Kind Belongs=HomeStore();
				const int32 Of=QRStock::OfStore(Belongs);
				const auto [Wanted,Have]=QRStock::Call(Of<0 ? QRStock::NoWish : Wishes[Of],Primary ? 16 : 8,Stock.FindRef(Id),Kinds[int32(Belongs)]);
				if (Have>=Wanted) { if (Issue==TEXT("Nodes")) Issue=NAME_None; continue; }
				const FTool* Tool=Y.RequiredToolTag.IsValid() ? Tools.Find(Y.RequiredToolTag) : nullptr;
				if (Y.RequiredToolTag.IsValid() && !Tool)
				{
					if (Primary) Issue=Mining ? TEXT("Pick") : TEXT("Axe");
					continue;
				}
				double Bring=MAX_dbl;
				for (const AQRDepotActor* D : YardOf(Id).Stores) Bring=FMath::Min(Bring,FVector::Dist(D->GetActorLocation(),There));
				if (Bring>=MAX_dbl) { Issue=TEXT("Space"); continue; }
				const double Trip=Tool ? .5*(Bring+FVector::Dist(Tool->From->GetActorLocation(),There)) : Bring;
				const float Bias=(Person->TeamFocus==(Primary ? 1 : 2) || (TimberRush && Primary)) ? 3.f : 1.f;
				const float Score=QRWork::Score(Primary ? 1.5f : 1.f,Bias,Wanted,Have,float(Trip));
				if (Score<=Best) continue;
				Best=Score;
				Depot=Tool ? Tool->From : YardOf(Id).Stores[0];
				Site=*It;
				Pickup=Tool ? Tool->Id : FName();
				Amount=1;
				YieldIndex=I;
				Job=EJob::Gather;
			}
		}
		if (bTooFar && Issue==TEXT("Nodes")) Issue=TEXT("Heart");
	}
	else if (Builder)
	{
		for (TActorIterator<AQRFramePiece> It(GetWorld()); It; ++It)
		{
			if (Claimed.Contains(*It) || (!It->Unfinished() && !It->NeedsRepair()) ||
				FVector::DistSquared(Home,It->GetActorLocation())>Radius) continue;
			const bool Repair=It->NeedsRepair();
			AQRDepotActor* Source=nullptr;
			if (Repair)
			{
				for (auto* D : Depots)
					if (D->GetDistanceTo(*It)<=D->PullRadiusCm && Stack(D->Storage,It->RepairPart()) &&
						(!Source || D->PullPriority>Source->PullPriority ||
						(D->PullPriority==Source->PullPriority && D->GetDistanceTo(*It)<Source->GetDistanceTo(*It)))) Source=D;
				if (!Source) { Issue=It->RepairIssue(); continue; }
			}
			const float Bias=Person->TeamFocus==(Repair ? 2 : 1) ? 3.f : 1.f;
			const float Score=QRWork::Score(Repair ? 1.f : 1.5f,Bias,1,1,Person->GetDistanceTo(*It));
			if (Score<=Best) continue;
			Best=Score;
			Job=Repair ? EJob::Repair : EJob::Build;
			Site=*It;
			Depot=Source;
			Pickup=Repair ? It->RepairPart() : NAME_None;
			Amount=1;
		}
		if (Role==EQRNPCRole::Engineer) PlanRound(Person,Depots,Claimed,Best,Issue);
	}
	// Idle builders can help with staging. Only real benches receive deliveries.
	if ((Porter || Builder) && !Loaded && !Site.IsValid())
	{
		for (TActorIterator<AQRCraftingBench> It(GetWorld()); It; ++It)
		{
			if (Claimed.Contains(*It) || !It->Crafting || !It->Storage || It->Crafting->IsCrafting() ||
				FVector::DistSquared(Home,It->GetActorLocation())>Radius) continue;
			int32 Need=0;
			const FName Id=It->Crafting->GetCurrentDemandItem(Need);
			if (Id.IsNone() || Need<=0) continue;
			if (Issue.IsNone()) Issue=TEXT("Inputs");
			for (auto* D : Depots)
			{
				auto* Item=Stack(D->Storage,Id);
				if (!Item || !Room(It->Storage,Item->Definition)) continue;
				if (!D->ServicedStationTags.IsEmpty() && !D->ServicedStationTags.Contains(It->Crafting->StationTag.GetTagName())) continue;
				// By shortage: what the bench asks for against what lies on it.
				const int32 Laid=It->Storage->CountItem(Id);
				const float Score=QRWork::Score(1.f,1.f,Need+Laid,Laid,Person->GetDistanceTo(D)+D->GetDistanceTo(*It));
				if (Best>0 && Depot.IsValid() && (Depot->PullPriority>D->PullPriority ||
					(Depot->PullPriority==D->PullPriority && Score<=Best))) continue;
				Best=Score;
				Job=EJob::Supply;
				Site=*It;
				Depot=D;
				Pickup=Id;
				Amount=FMath::Min(Need,CarryCapacity);
			}
		}
	}
	if ((Porter || Builder) && !Loaded && !Site.IsValid() && !PlanRack(Person,Depots)) PlanSorting(Person,Depots);
	if (!Site.IsValid())
	{
		if (Avoid.IsValid() && Person->WorkBlocker==TEXT("Path")) return;
		Person->WorkBlocker=Issue;
		Person->WorkReport=Issue.IsNone() ? FString(TEXT("Standing by at post")) : AQRNPCColonist::Guidance(Issue);
		return;
	}
	// Tidying up does not make a missing bench part less missing.
	Person->WorkBlocker=Job==EJob::Sort || Job==EJob::Hang ? Issue : FName();
	Person->WorkReport=Pickup.IsNone() ? TEXT("Walking to work site") : TEXT("Collecting supplies");
	Phase(Pickup.IsNone() ? EQRHaulerState::MoveToStation : EQRHaulerState::MoveToDepot);
}

void UQRHaulerComponent::PlanRound(AQRNPCColonist* Person,const TArray<AQRDepotActor*>& Depots,
	const TSet<AActor*>& Claimed,float& Best,FName& Issue)
{
	using namespace QRRoutes;
	const FVector Home=Person->Brain->HomePosition;
	const double Radius=FMath::Square(double(SearchRadiusCm));
	const float Bias=Person->TeamFocus==2 ? 3.f : 1.f;
	auto Feed=[&](AActor* Target,QRWorkday::Burner Kind,QRFuel::Fire Fire,float Fuel,bool bInUse)
	{
		const float Line=QRWorkday::RefuelBelow(Kind,bInUse);
		if (Fuel>=Line || Claimed.Contains(Target) || FVector::DistSquared(Home,Target->GetActorLocation())>Radius) return;
		const QRFuel::List Order=QRFuel::AutoOrder(Fire);
		bool bFound=false;
		for (AQRDepotActor* D : Depots)
			for (int32 I=0; I<Order.Num; ++I)
			{
				const FName Id(ANSI_TO_TCHAR(Order.Ids[I]));
				const auto* Stock=Stack(D->Storage,Id);
				if (!Stock) continue;
				bFound=true;
				// The emptier the firebox, the sooner; the better fuel first.
				const float Score=QRWork::Score(2.4f-Fuel/Line-.05f*I,Bias,1,1,Person->GetDistanceTo(D)+D->GetDistanceTo(Target));
				if (Score>Best)
				{
					Best=Score;
					Job=EJob::Refuel;
					Site=Target;
					Depot=D;
					Pickup=Id;
					Amount=QRWorkday::PiecesFor(Fuel,QRWorkday::RefuelTo(Kind),
						QRFuel::Seconds(std::string_view(Order.Ids[I]),Fire),FMath::Min(CarryCapacity,Stock->Quantity));
				}
				break;
			}
		if (!bFound && Issue.IsNone()) Issue=TEXT("Fire");
	};
	// What has stopped comes before a low fire, what is only worn after it.
	auto See=[&](AActor* Machine)
	{
		const FQRUpkeep* Wear=QRMending::StateOf(Machine);
		if (!Wear || !Wear->WantsCrew() || Claimed.Contains(Machine) || FVector::DistSquared(Home,Machine->GetActorLocation())>Radius) return;
		const FName Part=QRMending::PartFor(Machine);
		const int32 Parts=QRMending::PartsFor(Machine);
		bool bFound=false;
		for (AQRDepotActor* D : Depots)
		{
			if (!Stack(D->Storage,Part) || D->Storage->CountItem(Part)<Parts) continue;
			bFound=true;
			const float Score=QRWork::Score(Wear->bBroken ? 2.6f : .8f+.01f*Wear->Wear,Bias,1,1,Person->GetDistanceTo(D)+D->GetDistanceTo(Machine));
			if (Score<=Best) continue;
			Best=Score;
			Job=EJob::Service;
			Site=Machine;
			Depot=D;
			Pickup=Part;
			Amount=Parts;
		}
		if (!bFound && (Issue.IsNone() || Wear->bBroken)) Issue=TEXT("Spares");
	};
	for (AActor* Table : UQRColonyActorIndex::Benches(Person)) See(Table);
	if (const auto* Grid=UQRPowerGridSubsystem::Get(Person))
		for (const auto& Entry : Grid->GetPieces())
			if (Entry.IsValid()) See(Entry.Get());
	for (AActor* Table : UQRColonyActorIndex::Benches(Person))
	{
		auto* Bench=Cast<AQRCraftingBench>(Table);
		if (!Bench || !Bench->Crafting || !Bench->Crafting->NeedsFuel()) continue;
		const auto Fire=QRFuel::Fire(Bench->Crafting->FireKind);
		Feed(Bench,Fire==QRFuel::Fire::Open ? QRWorkday::Burner::OpenFire : QRWorkday::Burner::Closed,Fire,
			Bench->Crafting->GetFuelSeconds(),Bench->Crafting->IsCrafting() || !Bench->Crafting->RecipeQueue.IsEmpty());
	}
	if (const auto* Grid=UQRPowerGridSubsystem::Get(Person))
		for (const auto& Entry : Grid->GetPieces())
			if (AQRPowerPiece* Piece=Entry.Get(); Piece && Piece->GetKind()==QRPower::Kind::Generator)
				Feed(Piece,QRWorkday::Burner::Generator,QRFuel::Fire::Hot,Piece->GetFuel(),Piece->bSwitchedOn);
	for (AQRDepotActor* D : Depots)
	{
		if (Claimed.Contains(D)) continue;
		FName Part;
		int32 Parts=0;
		AQRDepotActor* Source=Worn(D->Storage) ? D : PartsFor(D,Depots,Part,Parts);
		if (!Source) continue;
		const float Score=QRWork::Score(1.1f,Bias,1,1,Person->GetDistanceTo(Source)+Source->GetDistanceTo(D));
		if (Score<=Best) continue;
		Best=Score;
		Job=EJob::Mend;
		Site=D;
		Depot=Source;
		Pickup=Part;
		Amount=Parts;
	}
}

bool UQRHaulerComponent::PlanRack(AQRNPCColonist* Person,const TArray<AQRDepotActor*>& Depots)
{
	TArray<AQRFoodStore*> Racks;
	int32 Food=0;
	for (AQRDepotActor* D : Depots)
	{
		AQRFoodStore* Rack=Cast<AQRFoodStore>(D);
		if (Rack && Rack->GetStoreKind()==QRStore::EKind::Rack) { Racks.Add(Rack); continue; }
		for (const auto& Item : D->Storage->Items)
			if (Item && Item->IsValid() && Item->Definition->Category==EQRItemCategory::Food && QRCampFood::Usable(Item->SpoilProgress))
				Food+=Item->Quantity;
	}
	if (Racks.IsEmpty()) return false;
	// Two porters do not go for the same one: the first load may fill it.
	TSet<const AActor*> Taken;
	for (TActorIterator<AQRNPCColonist> It(GetWorld()); It; ++It)
		if (const auto* Route=It->FindComponentByClass<UQRHaulerComponent>(); Route && Route!=this && Route->Site.IsValid())
		{
			Taken.Add(Route->Site.Get());
			Taken.Add(Route->Depot.Get());
		}
	Racks.RemoveAll([&Taken](const AQRFoodStore* Rack) { return Taken.Contains(Rack); });
	const auto Go=[this](EJob What,AQRDepotActor* From,AQRDepotActor* To,FName Id,int32 Count)
	{
		Job=What;
		Site=To;
		Depot=From;
		Pickup=Id;
		Amount=Count;
		return true;
	};
	// What is dry comes off first: it makes room.
	for (AQRFoodStore* Rack : Racks)
		for (const auto& Item : Rack->Storage->Items)
		{
			if (!Item || !Item->IsValid() || Rack->IsHanging(Item) || !QRCampFood::Usable(Item->SpoilProgress)) continue;
			AQRDepotActor* To=AQRDepotActor::StoreFor(Depots,Item->Definition,Rack->GetActorLocation());
			if (To && To!=Rack) return Go(EJob::Sort,Rack,To,Item->Definition->ItemId,CarryCapacity);
		}
	// Then what goes off soonest goes up.
	const int32 Heads=AQRNPCColonist::CampHeads(Person);
	float Ripest=0.f;
	for (AQRDepotActor* From : Depots)
	{
		if (!From->TakesDeliveries()) continue;
		for (const auto& Item : From->Storage->Items)
			for (AQRFoodStore* Rack : Racks)
			{
				if (!Item || !Item->IsValid() || Item->SpoilProgress<=Ripest) continue;
				const int32 Up=Rack->WouldHang(Item,From->Storage->SpoilScale,Food-Item->Quantity,Heads);
				if (Up<=0) continue;
				Ripest=Item->SpoilProgress;
				Go(EJob::Hang,From,Rack,Item->Definition->ItemId,FMath::Min(Up,CarryCapacity));
			}
	}
	return Ripest>0.f;
}

void UQRHaulerComponent::PlanSorting(AQRNPCColonist* Person,const TArray<AQRDepotActor*>& Depots)
{
	// Nothing to sort before somebody has set one store aside for something.
	if (Depots.Num()<2 || !Depots.ContainsByPredicate([](const AQRDepotActor* D)
		{ return D->TakesDeliveries() && D->GetKind()!=QRDepot::Kind::General; })) return;
	TArray<AQRDepotActor::FRoom> Rooms;
	for (const AQRDepotActor* D : Depots) Rooms.Add(D->RoomLeft());
	// How much of each kind already lies in a store made for it.
	int32 Held[QRDepot::KindCount]={};
	for (const AQRDepotActor* D : Depots)
		for (const auto& Item : D->Storage->Items)
			if (Item && Item->IsValid() && D->FitOf(Item->Definition)==2) Held[int32(AQRDepotActor::HomeOf(Item->Definition))]+=Item->Quantity;
	const TArray<AActor*> Tables=UQRColonyActorIndex::Benches(Person);
	auto BenchLoses=[&Tables](const AQRDepotActor* From,const AQRDepotActor* To)
	{
		for (const AActor* Table : Tables)
			if (Table && From->GetDistanceTo(Table)<=From->PullRadiusCm && To->GetDistanceTo(Table)>To->PullRadiusCm) return true;
		return false;
	};
	const int32 Heads=AQRNPCColonist::CampHeads(Person);
	float Best=0.f;
	for (AQRDepotActor* From : Depots)
	{
		TSet<const UQRItemDefinition*> Asked;      // one stack of a thing speaks for the others
		for (const auto& Item : From->Storage->Items)
		{
			if (!Item || !Item->IsValid() || AQRDepotActor::IsCrewTool(Item->Definition)) continue;
			const int32 Here=From->FitOf(Item->Definition);
			if (Here==2 || Asked.Contains(Item->Definition.Get())) continue;
			Asked.Add(Item->Definition.Get());
			AQRDepotActor* To=AQRDepotActor::StoreFor(Depots,Item->Definition,From->GetActorLocation(),&Rooms);
			if (!To || To==From || !QRDepot::MovesOn(Here,To->FitOf(Item->Definition),Here>0 && BenchLoses(From,To))) continue;
			const QRDepot::Kind Home=AQRDepotActor::HomeOf(Item->Definition);
			const float Score=QRWork::Score(QRDepot::SortBase,1.f,QRCampCount::Want(this,Home,Heads),Held[int32(Home)],
				Person->GetDistanceTo(From)+From->GetDistanceTo(To));
			if (Score<=Best) continue;
			Best=Score;
			Job=EJob::Sort;
			Site=To;
			Depot=From;
			Pickup=Item->Definition->ItemId;
			Amount=CarryCapacity;
		}
	}
}

bool UQRHaulerComponent::Unload(AQRNPCColonist* Person,UQRInventoryComponent* Pack)
{
	auto* D=Depot.Get();
	if (!D || !D->Storage) { Reject(Person,D,TEXT("Depot")); return false; }
	// Everything that may lie here. What belongs elsewhere is the next trip,
	// unless this was the only store left with room.
	int32 Moved=0;
	for (int32 Pass=0; Pass<2 && !Moved; ++Pass)
	{
		const auto Cargo=Pack->Items;
		for (const auto& Item : Cargo)
			if (Item && Item->IsValid() && (Pass==1 || D->FitOf(Item->Definition)>0)) Moved+=Pack->TransferStackTo(D->Storage,Item);
	}
	if (!Moved && !Pack->Items.IsEmpty()) { Reject(Person,D,TEXT("Space")); return false; }
	auto& Career=Person->Career;
	if (Career.DeliveryCredit!=EQRNPCRole::Unassigned && !QRRoutes::Stack(Pack,Career.DeliveryProduct))
	{
		Person->CreditTask(Career.DeliveryCredit,Career.DeliveryProduct);
		Career.DeliveryCredit=EQRNPCRole::Unassigned;
		Career.DeliveryProduct=NAME_None;
	}
	Person->WorkReport=TEXT("Supplies deposited");
	if (Job!=EJob::Sort && Job!=EJob::Hang) Person->WorkBlocker=NAME_None;
	AbortRun();
	return Moved>0;
}

void UQRHaulerComponent::Commit(AQRNPCColonist* Person,UQRInventoryComponent* Pack,float Delta)
{
	auto* Target=Site.Get();
	if (!Target || !QRRoutes::Available(Person,Target,InteractRange)) { Reject(Person,Target,TEXT("Path")); return; }
	float Speed=QRWork::Rate(Person->WorkRate,Person->SkillRate,Person->TradeXP());
	if (Job==EJob::Gather)
	{
		// A worn pick or axe drags.
		if (!Pickup.IsNone()) Speed*=QRWorkday::ToolPace(QRRoutes::Condition(QRRoutes::Stack(Pack,Pickup)));
		auto* Node=Cast<AQRHarvestableBase>(Target);
		if (!Node || !Node->CanBeHarvested() || !Node->HarvestYields.IsValidIndex(YieldIndex))
			{ AbortRun(); return; }
		Person->WorkReport=Person->ColonistRole==EQRNPCRole::Miner ? TEXT("Extracting minerals") : TEXT("Gathering materials");
		if (Elapsed*Speed<5.f) return;
		const FName Output=Node->HarvestYields[YieldIndex].ItemId;
		if (!Node->TakeCrewUnit(YieldIndex,Pack)) { Reject(Person,Target,TEXT("Space")); return; }
		Person->Career.DeliveryCredit=Person->ColonistRole;
		Person->Career.DeliveryProduct=Output;
		UQRMissionDirector::NoteFarWork(*Person);
	}
	else if (Job==EJob::Supply)
	{
		auto* Bench=Cast<AQRCraftingBench>(Target);
		auto* Cargo=QRRoutes::Stack(Pack,Pickup);
		int32 Need=0;
		if (Bench && Cargo && Bench->Storage && Bench->Crafting && !Bench->Crafting->IsCrafting() &&
			Bench->Crafting->GetCurrentDemandItem(Need)==Pickup && Need>0 &&
			Pack->TransferStackTo(Bench->Storage,Cargo,Need)>0)
			Person->CreditTask(Person->ColonistRole,TEXT("Inputs"));
	}
	else if (Job==EJob::Refuel)
	{
		auto* Bench=Cast<AQRCraftingBench>(Target);
		auto* Generator=Cast<AQRPowerPiece>(Target);
		FText Said;
		int32 Fed=0;
		while (Fed<Amount && QRRoutes::Stack(Pack,Pickup))
		{
			const bool bTook=Bench && Bench->Crafting ? Bench->Crafting->AddFuelFrom(Pack,Pickup,Said) :
				Generator && Generator->AddFuelFrom(Pack,Said);
			if (!bTook) break;
			++Fed;
		}
		if (Fed>0) Person->CreditTask(Person->ColonistRole,TEXT("Fuel"));
	}
	else if (Job==EJob::Service)
	{
		Person->WorkReport=TEXT("Working on the ")+QRMending::NameOf(Target);
		if (Elapsed*Speed<QRUpkeep::WorkSeconds) return;
		if (QRMending::Mend(Target,Pack)) Person->CreditTask(Person->ColonistRole,TEXT("Machine"));
	}
	else if (Job==EJob::Mend)
	{
		auto* Shop=Cast<AQRDepotActor>(Target);
		if (Shop && !Pickup.IsNone())   // the part came from another store
			while (auto* Part=QRRoutes::Stack(Pack,Pickup))
				if (Pack->TransferStackTo(Shop->Storage,Part)<1) break;
		auto* Item=Shop ? QRRoutes::Worn(Shop->Storage) : nullptr;
		if (Item)
		{
			Person->WorkReport=TEXT("Mending the ")+FQRItemCatalog::DisplayNameOf(Item->Definition->ItemId).ToString();
			if (Elapsed*Speed<QRWorkday::MendSeconds) return;
			if (Shop->Storage->RepairItem(Item)) Person->CreditTask(Person->ColonistRole,TEXT("Mend"));
		}
	}
	else if (Job==EJob::Hang)
	{
		auto* Rack=Cast<AQRFoodStore>(Target);
		int32 Up=0;
		while (auto* Fresh=Rack ? QRRoutes::Stack(Pack,Pickup) : nullptr)
		{
			const int32 Now=Pack->TransferStackTo(Rack->Storage,Fresh);
			if (Now<1) break;
			Up+=Now;
		}
		if (Up>0) Person->CreditTask(Person->ColonistRole,TEXT("Hung"));
	}
	else if (Job==EJob::Sort)
	{
		Depot=Cast<AQRDepotActor>(Target);
		if (Unload(Person,Pack)) Person->CreditTask(Person->ColonistRole,TEXT("Sorted"));
		return;
	}
	else if (auto* Wall=Cast<AQRFramePiece>(Target))
	{
		if (Job==EJob::Build && Wall->Unfinished())
		{
			Wall->BuildWall(Delta,Speed);
			Person->WorkReport=FString::Printf(TEXT("Building wall   %d%%"),FMath::FloorToInt(Wall->Completion()*100.f));
			if (Wall->Unfinished()) return;
			Person->CreditTask(Person->ColonistRole,TEXT("Build"));
		}
		else if (Job==EJob::Repair && Wall->NeedsRepair())
		{
			Person->WorkReport=TEXT("Repairing wall");
			if (Elapsed*Speed<6.f) return;
			if (Wall->RepairWall(Pack)) Person->CreditTask(Person->ColonistRole,
				Wall->RepairIssue());
		}
	}
	if (!Pack->Items.IsEmpty() && HeadForStore(Person,Pack,StoresInReach(Person))) return;
	Person->WorkReport=TEXT("Finished at site");
	AbortRun();
}

void UQRHaulerComponent::TickComponent(float DeltaTime,ELevelTick TickType,FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime,TickType,ThisTickFunction);
	auto* Person=Cast<AQRNPCColonist>(GetOwner());
	if (!Person || !Person->HasAuthority()) return;
	auto* GM=GetWorld()->GetAuthGameMode<AQRGameMode>();
	if (!GM || GM->IsWorldBuildActive()) return;
	if (Person->IsOnTrip() || Person->IsHunting())
	{
		// Out scouting or hunting. Their work line says where: leave it.
		if (State!=EQRHaulerState::Idle) AbortRun();
		return;
	}
	const auto* Reaction=Person->FindComponentByClass<UQRCivilianReactionComponent>();
	if (!Person->CanWorkJob() || Person->Brain->State!=EQRNPCBrainState::Work ||
		(Reaction && Reaction->Mode!=EQRCivilianMode::Normal && Reaction->Mode!=EQRCivilianMode::AlertCalm) ||
		(State!=EQRHaulerState::Idle && AssignedRole!=uint8(Person->ColonistRole)))
	{
		if (State!=EQRHaulerState::Idle) AbortRun();
		Person->WorkReport=Person->Brain ? Person->Brain->StormWords() : FString();
		Person->WorkBlocker=NAME_None;
		return;
	}
	if (Person->IsClearingUp())
	{
		if (State!=EQRHaulerState::Idle) AbortRun();
		return;
	}
	auto* Pack=Person->FindComponentByClass<UQRInventoryComponent>();
	if (!Pack) return;
	const float Dt=FMath::Clamp(DeltaTime,0.f,.5f);
	Elapsed+=Dt;
	if (State==EQRHaulerState::Idle)
	{
		if (Elapsed>=IdleSeconds)
		{
			Elapsed=0.f;
			Plan(Person,Pack);
		}
		return;
	}
	if (State==EQRHaulerState::Deliver) { Commit(Person,Pack,Dt); return; }
	const bool Fetch=State==EQRHaulerState::MoveToDepot;
	AActor* Goal=Fetch ? static_cast<AActor*>(Depot.Get()) : Site.Get();
	if (!Goal || (Job!=EJob::Return && !Site.IsValid())) { AbortRun(); return; }
	if (Elapsed>95.f || Blocked>=BlockedGiveUpSeconds) { Reject(Person,Goal,TEXT("Path")); return; }
	const float Loaded=Pack->Items.IsEmpty() ? 1.f : .78f;
	const auto Move=FQRNPCMovement::StepToward(Person,Goal->GetActorLocation(),
		MoveSpeed*Person->TravelRate*Loaded,Dt,InteractRange);
	Blocked=Move==EQRNPCMoveResult::Blocked ? Blocked+Dt : 0.f;
	if (Move!=EQRNPCMoveResult::Arrived) return;
	if (!QRRoutes::Available(Person,Goal,InteractRange)) { Reject(Person,Goal,TEXT("Path")); return; }
	if (!Fetch) { Phase(EQRHaulerState::Deliver); return; }
	if (Job==EJob::Return) { Unload(Person,Pack); return; }
	auto* Store=Depot->Storage.Get();
	auto* Source=QRRoutes::Stack(Store,Pickup,Job==EJob::Gather);
	if (!Source || !Store->TransferStackTo(Pack,Source,Amount)) { AbortRun(); return; }
	const auto* Target=Cast<AQRDepotActor>(Site.Get());
	Person->WorkReport=Job==EJob::Supply ? FString(TEXT("Delivering bench inputs")) :
		Job==EJob::Refuel ? FString(TEXT("Bringing fuel")) :
		Job==EJob::Service ? FString(TEXT("Bringing spare parts")) :
		Job==EJob::Hang ? FString(TEXT("Hanging food up to dry")) :
		Job==EJob::Sort && Target ? TEXT("Sorting stock into the ")+Target->DisplayName.ToString() :
		FString(TEXT("Taking supplies to work site"));
	Phase(EQRHaulerState::MoveToStation);
}
