#include "QRGameMode.h"
#include "QRMissionDirector.h"
#include "QRNPCColonist.h"

// The timber and stone requests are rows of DT_LeaderDirectives like any
// other (UQRMissionDirector::EvaluateDepartment). What stays here is the
// record older code reads: WorkOrders, which the director keeps in step.

void AQRGameMode::RecordWall(const FGuid& Id)
{
	// Kept for a request issued before the director has taken it over.
	if (Id.IsValid() && ActiveMissionIds.Contains(TimberOrder()) && WorkOrders.Walls.Num()<2)
		WorkOrders.Walls.AddUnique(Id);
	if (MissionDirector) MissionDirector->NoteWallDone(Id);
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
	return MissionDirector ? MissionDirector->DeskSummary(bTimber ? EQRNPCRole::Gatherer : EQRNPCRole::Miner,true) : FString();
}

void AQRGameMode::CheckWorkOrder(AQRNPCColonist* Head,const FVector& Office,float Hours,bool bOnDuty)
{
	if (MissionDirector) MissionDirector->EvaluateDepartment(Head,Office,Hours,bOnDuty);
}
