#include "QRGameMode.h"
#include "QRColonyStateComponent.h"
#include "QRDepotActor.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRNPCColonist.h"
#include "QRWorkRules.h"
#include "EngineUtils.h"
#include "Engine/World.h"

void AQRGameMode::RecordWall(const FGuid& Id)
{
	if (Id.IsValid() && ActiveMissionIds.Contains(TimberOrder()) && WorkOrders.Walls.Num()<2)
		WorkOrders.Walls.AddUnique(Id);
}

FString AQRGameMode::WorkOrderSummary(bool bTimber) const
{
	const FName Id=bTimber ? TimberOrder() : QuarryOrder();
	if (IsMissionComplete(Id))
	{
		if (!bTimber) return TEXT("Mine route unlocked   /   100 m search radius");
		if (WorkOrders.TimberFocusHours>0)
			return FString::Printf(TEXT("Timber priority   /   %.1f h left"),WorkOrders.TimberFocusHours);
		return TEXT("Empty Yard, Empty Walls   /   Complete");
	}
	if (ActiveMissionIds.Contains(Id))
	{
		if (bTimber)
			return FString::Printf(TEXT("Empty Yard, Empty Walls\nStock logs   %d/8    •    Build or repair walls   %d/2"),
				WorkOrders.Logs,WorkOrders.Walls.Num());
		return FString::Printf(TEXT("Stone Before Ambition\nStock stone or scrap   %d/12"),WorkOrders.Minerals);
	}
	if ((bTimber ? WorkOrders.TimberDelay : WorkOrders.QuarryDelay)>0)
		return bTimber ? TEXT("We're short of logs. We need enough timber for the next walls.") :
			TEXT("The stone pile is running low. We need stone or scrap before the next job.");
	return FString();
}

void AQRGameMode::CheckWorkOrder(AQRNPCColonist* Head,const FVector& Office,float Hours,bool bOnDuty)
{
	if (!Head || bCreativeMode || !ColonyState || Hours<=0.f) return;
	const bool bTimber=Head->ColonistRole==EQRNPCRole::Gatherer;
	const FName Id=bTimber ? TimberOrder() : QuarryOrder();
	if (IsMissionComplete(Id)) return;

	int32 Stock=0;
	for (TActorIterator<AQRDepotActor> It(GetWorld()); It; ++It)
	{
		if (!It->Storage || FVector::DistSquared(It->GetActorLocation(),Office)>8000.*8000.) continue;
		for (const auto& Item : It->Storage->Items)
		{
			if (!Item || !Item->IsValid()) continue;
			const FName Key=Item->Definition->ItemId;
			if (bTimber ? (Key.ToString().StartsWith(TEXT("MAT_")) && Key.ToString().EndsWith(TEXT("_LOG"))) :
				(Key==TEXT("MAT_STONE_CHUNK") || Key==TEXT("MAT_SCRAP_METAL")))
				Stock+=Item->Quantity;
		}
	}
	if (!ActiveMissionIds.Contains(Id))
	{
		float& Delay=bTimber ? WorkOrders.TimberDelay : WorkOrders.QuarryDelay;
		if (Stock>=(bTimber ? 8 : 12)) { Delay=0; return; }
		if (!bOnDuty) return;
		Delay+=Hours;
		if (QRWork::Escalation(12.f,Delay,.8f+.04f*Head->Aptitude())<100.f) return;
		ActivateMission(Id);
	}

	int32& Peak=bTimber ? WorkOrders.Logs : WorkOrders.Minerals;
	Peak=QRWork::Reserve(Peak,Stock,bTimber);
	if (!QRWork::Fulfilled(bTimber,Peak,WorkOrders.Walls.Num())) return;
	for (auto& Record : ColonyState->SurvivorRecords)
		if (Record.CurrentRole==Head->ColonistRole) Record.Morale=FMath::Min(100.f,Record.Morale+4.f);
	if (bTimber)
	{
		Head->Career.XP+=1.f;
		WorkOrders.TimberFocusHours=24.f;
	}
	CompleteMission(Id);
}
