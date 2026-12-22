#include "QRHaulerComponent.h"
#include "QRNPCMovement.h"
#include "QRNPCColonist.h"
#include "QRDepotActor.h"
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
#include "QRWorkRules.h"
#include "QRWorkTools.h"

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
	if (!Loaded && !Gathering && !Builder && !Porter)
	{
		Person->WorkReport.Reset();
		Person->WorkBlocker=NAME_None;
		return;
	}
	const auto Home=Person->Brain->HomePosition;
	const double Radius=FMath::Square(double(SearchRadiusCm)*(MineRoute ? 1.25 : 1.));
	TArray<AQRDepotActor*> Depots;
	AQRDepotActor* Nearest=nullptr;
	for (TActorIterator<AQRDepotActor> It(GetWorld()); It; ++It)
	{
		if (!It->Storage || *It==Avoid.Get() ||
			(FVector::DistSquared(Home,It->GetActorLocation())>Radius && Person->GetDistanceTo(*It)>SearchRadiusCm)) continue;
		Depots.Add(*It);
		if (Loaded)
		{
			bool Fits=false;
			for (const auto& Item : Pack->Items)
				if (Item && Room(It->Storage,Item->Definition)) { Fits=true; break; }
			if (!Fits) continue;
		}
		if (!Nearest || Person->GetDistanceTo(*It)<Person->GetDistanceTo(Nearest)) Nearest=*It;
	}
	if (Loaded && Nearest)
	{
		Depot=Nearest;
		Person->WorkReport=TEXT("Carrying supplies to storage");
		Phase(EQRHaulerState::MoveToDepot);
		return;
	}
	TSet<AActor*> Claimed;
	for (TActorIterator<AQRNPCColonist> It(GetWorld()); It; ++It)
		if (*It!=Person)
			if (auto* Route=It->FindComponentByClass<UQRHaulerComponent>(); Route && Route->Site.IsValid())
				Claimed.Add(Route->Site.Get());
	if (Avoid.IsValid()) Claimed.Add(Avoid.Get());
	float Best=0.f;
	FName Issue=NAME_None;
	if (!Nearest && (Gathering || Loaded)) Issue=Depots.IsEmpty() ? TEXT("Depot") : TEXT("Space");
	else if (Gathering)
	{
		Issue=TEXT("Nodes");
		// Index nearby stock once. Each candidate competes on actual scarcity and trip length.
		auto* Store=Nearest->Storage.Get();
		TMap<FGameplayTag,FName> Tools;
		TMap<FName,int32> Stock;
		for (const auto& Item : Store->Items)
		{
			if (!Item || !Item->IsValid()) continue;
			Stock.FindOrAdd(Item->Definition->ItemId)+=Item->Quantity;
			if (Item->IsBroken()) continue;
			TArray<FGameplayTag> Tags;
			QRHeldToolTags(Item->Definition,Tags);
			for (auto Tag : Tags) Tools.Add(Tag,Item->Definition->ItemId);
		}
		for (TActorIterator<AQRHarvestableBase> It(GetWorld()); It; ++It)
		{
			if (Claimed.Contains(*It) || !It->CanBeHarvested() ||
				FVector::DistSquared(Nearest->GetActorLocation(),It->GetActorLocation())>Radius) continue;
			auto* Mineral=Cast<AQRMineralNode>(*It);
			if ((Mining && !Mineral) || (Mineral && (Mineral->bStarterShard || Mineral->Kind==EQRNodeKind::Pebbles))) continue;
			for (int32 I=0; I<It->HarvestYields.Num(); ++I)
			{
				const auto& Y=It->HarvestYields[I];
				if (Y.DropChance<1.f || Y.MinQuantity<1) continue;
				const FName Id=Y.ItemId;
				const bool Primary=Mining ? Id==TEXT("MAT_STONE_CHUNK") : Id==TEXT("MAT_GLASSBARK_LOG");
				const bool Secondary=Mining ? Id==TEXT("MAT_SCRAP_METAL") :
					Id==TEXT("MAT_FIBER_BUNDLE") || Id==TEXT("MAT_BRANCH") || Id==TEXT("MAT_REED_FIBER") ||
					Id.ToString().EndsWith(TEXT("_LOG"));
				if (!Primary && !Secondary) continue;
				if (Id==TEXT("MAT_BRANCH") && !Mineral) continue;
				if (Mining && Primary && !Y.RequiredToolTag.IsValid()) continue;
				const int32 Wanted=Primary ? 16 : 8;
				const int32 Have=Stock.FindRef(Id);
				if (Have>=Wanted) { if (Issue==TEXT("Nodes")) Issue=NAME_None; continue; }
				const auto Tool=Tools.FindRef(Y.RequiredToolTag);
				if (Y.RequiredToolTag.IsValid() && Tool.IsNone())
				{
					if (Primary) Issue=Mining ? TEXT("Pick") : TEXT("Axe");
					continue;
				}
				const float Bias=(Person->TeamFocus==(Primary ? 1 : 2) || (TimberRush && Primary)) ? 3.f : 1.f;
				const float Score=QRWork::Score(Primary ? 1.5f : 1.f,Bias,Wanted,Have,Nearest->GetDistanceTo(*It));
				if (Score<=Best) continue;
				const auto* Def=FQRSaveSnapshot::ResolveItemDefinition(Id);
				if (!Def || !Room(Store,Def)) { Issue=TEXT("Space"); continue; }
				Best=Score;
				Depot=Nearest;
				Site=*It;
				Pickup=Tool;
				Amount=1;
				YieldIndex=I;
				Job=EJob::Gather;
			}
		}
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
				if (!Source) { Issue=It->RepairPart()==TEXT("MAT_STONE_CHUNK") ? TEXT("Stone") : TEXT("Logs"); continue; }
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
				const float Score=QRWork::Score(1.f,1.f,Need,1,Person->GetDistanceTo(D)+D->GetDistanceTo(*It));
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
	if (!Site.IsValid())
	{
		if (Avoid.IsValid() && Person->WorkBlocker==TEXT("Path")) return;
		Person->WorkBlocker=Issue;
		Person->WorkReport=Issue.IsNone() ? FString(TEXT("Standing by at post")) : AQRNPCColonist::Guidance(Issue);
		return;
	}
	Person->WorkBlocker=NAME_None;
	Person->WorkReport=Pickup.IsNone() ? TEXT("Walking to work site") : TEXT("Collecting supplies");
	Phase(Pickup.IsNone() ? EQRHaulerState::MoveToStation : EQRHaulerState::MoveToDepot);
}

void UQRHaulerComponent::Unload(AQRNPCColonist* Person,UQRInventoryComponent* Pack)
{
	auto* D=Depot.Get();
	if (!D || !D->Storage) { Reject(Person,D,TEXT("Depot")); return; }
	const auto Cargo=Pack->Items;
	for (const auto& Item : Cargo)
		if (Item) Pack->TransferStackTo(D->Storage,Item);
	if (!Pack->Items.IsEmpty()) { Reject(Person,D,TEXT("Space")); return; }
	auto& Career=Person->Career;
	if (Career.DeliveryCredit!=EQRNPCRole::Unassigned) Person->CreditTask(Career.DeliveryCredit,Career.DeliveryProduct);
	Career.DeliveryCredit=EQRNPCRole::Unassigned;
	Career.DeliveryProduct=NAME_None;
	Person->WorkReport=TEXT("Supplies deposited");
	Person->WorkBlocker=NAME_None;
	AbortRun();
}

void UQRHaulerComponent::Commit(AQRNPCColonist* Person,UQRInventoryComponent* Pack,float Delta)
{
	auto* Target=Site.Get();
	if (!Target || !QRRoutes::Available(Person,Target,InteractRange)) { Reject(Person,Target,TEXT("Path")); return; }
	const float Speed=QRWork::Rate(Person->WorkRate,Person->SkillRate,Person->TradeXP());
	if (Job==EJob::Gather)
	{
		auto* Node=Cast<AQRHarvestableBase>(Target);
		if (!Node || !Node->CanBeHarvested() || !Node->HarvestYields.IsValidIndex(YieldIndex))
			{ AbortRun(); return; }
		Person->WorkReport=Person->ColonistRole==EQRNPCRole::Miner ? TEXT("Extracting minerals") : TEXT("Gathering materials");
		if (Elapsed*Speed<5.f) return;
		const FName Output=Node->HarvestYields[YieldIndex].ItemId;
		if (!Node->TakeCrewUnit(YieldIndex,Pack)) { Reject(Person,Target,TEXT("Space")); return; }
		Person->Career.DeliveryCredit=Person->ColonistRole;
		Person->Career.DeliveryProduct=Output;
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
				Wall->RepairPart()==TEXT("MAT_STONE_CHUNK") ? FName(TEXT("Stone")) : FName(TEXT("Logs")));
		}
	}
	if (!Pack->Items.IsEmpty() && Depot.IsValid())
	{
		Site.Reset();
		Job=EJob::Return;
		Person->WorkReport=TEXT("Returning to storage");
		Phase(EQRHaulerState::MoveToDepot);
		return;
	}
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
	if (Person->IsOnTrip())
	{
		// Out scouting. Their work line says when they are back: leave it.
		if (State!=EQRHaulerState::Idle) AbortRun();
		return;
	}
	const auto* Reaction=Person->FindComponentByClass<UQRCivilianReactionComponent>();
	if (!Person->CanWorkJob() || Person->Brain->State!=EQRNPCBrainState::Work ||
		(Reaction && Reaction->Mode!=EQRCivilianMode::Normal && Reaction->Mode!=EQRCivilianMode::AlertCalm) ||
		(State!=EQRHaulerState::Idle && AssignedRole!=uint8(Person->ColonistRole)))
	{
		if (State!=EQRHaulerState::Idle) AbortRun();
		Person->WorkReport.Reset();
		Person->WorkBlocker=NAME_None;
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
	Person->WorkReport=Job==EJob::Supply ? TEXT("Delivering bench inputs") : TEXT("Taking supplies to work site");
	Phase(EQRHaulerState::MoveToStation);
}
