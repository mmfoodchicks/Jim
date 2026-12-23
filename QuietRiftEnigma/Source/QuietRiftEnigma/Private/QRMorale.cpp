#include "QRNPCColonist.h"
#include "QRCampLife.h"
#include "QRStrainRules.h"
#include "QRCreedRules.h"
#include "QRPeople.h"
#include "QRCharacter.h"
#include "QRCivilianReactionComponent.h"
#include "QRColonyActorIndex.h"
#include "QRColonyStateComponent.h"
#include "QRDepotActor.h"
#include "QRGameMode.h"
#include "QRHaulerComponent.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRLegacyDirector.h"
#include "QRLegacyRules.h"
#include "QRCampFood.h"
#include "QRMoraleRules.h"
#include "QRNPCBrainComponent.h"
#include "QRSurvivalComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

// What people do when they lose heart: they say no to dangerous work, and in
// the end they pack. The numbers are in QRMoraleRules.h. Everything here runs
// on the server; guests read Career, the board's crew line and the HUD.
namespace QRMoraleWork
{
	constexpr double LookEvery=5.;            // real seconds between two looks at the crew
	constexpr double EdgeCm=6000.;            // how far they walk before they are gone
	constexpr double UnseenCm=3500.;
	constexpr double WalkSeconds=20., LongestWalk=240.;
	constexpr float MostDisorder=40.f;        // of 100, UQRColonyStateComponent::LeadershipInstabilityScore

	static void Tell(const UWorld* World,const FString& Line)
	{
		for (FConstPlayerControllerIterator It=World->GetPlayerControllerIterator(); It; ++It)
			if (const APlayerController* PC=It->Get())
				if (AQRCharacter* Player=Cast<AQRCharacter>(PC->GetPawn())) Player->NotifyHUD(FText::FromString(Line));
	}
	static uint32 NameOf(const AQRNPCColonist& Person) { return GetTypeHash(Person.DisplayName.ToString()); }

	static bool Led(const AQRNPCColonist& Person)
	{
		const EQRNPCRole Team=AQRNPCColonist::Department(Person.ColonistRole);
		for (const AQRNPCColonist* It : UQRColonyActorIndex::Colonists(&Person))
			if (It!=&Person && It->bRecruited && It->Leads() && !It->IsTraining() && !It->IsColonistDead() &&
				AQRNPCColonist::Department(It->ColonistRole)==Team) return true;
		return false;
	}

	static QRMorale::FMind Read(const FQRColonistCareer& Job)
	{
		return QRMorale::FMind{Job.LeaveAtHour,Job.StayUntilHour,Job.LeaveCause};
	}
	static void Write(FQRColonistCareer& Job,const QRMorale::FMind& Mind)
	{
		Job.LeaveAtHour=Mind.LeaveAt;
		Job.StayUntilHour=Mind.StayUntil;
		Job.LeaveCause=Mind.Named;
	}

	// One day's food for one, out of the nearest store that has any.
	static void PackFood(AQRNPCColonist& Person,int32 Rations)
	{
		auto* Pack=Person.FindComponentByClass<UQRInventoryComponent>();
		if (!Pack) return;
		for (AQRDepotActor* Depot : AQRDepotActor::Within(&Person,Person.GetActorLocation(),20000.f))
			for (const auto& Item : Depot->Storage->Items)
				if (Item && Item->IsValid() && Item->Definition->Category==EQRItemCategory::Food && QRCampFood::Usable(Item->SpoilProgress))
				{
					Depot->Storage->TransferStackTo(Pack,Item,FMath::Min(Rations,Item->Quantity));
					return;
				}
	}
}

float AQRNPCColonist::CurrentMood() const
{
	const auto* State=FindColonyState();
	return State ? State->GetSurvivorMorale(GetFName()) : 50.f;
}

bool AQRNPCColonist::RefusesTrip() const
{
	// A head who lost somebody lets nobody of theirs go out there.
	const auto* Life=UQRCampLife::Get(this);
	if (const auto* Over=Life && !Leads() ? Life->HeadOver(*this) : nullptr; Over && Over->bStays) return true;
	const auto* GM=GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	return GM && !GM->bCreativeMode && bRecruited && !Leads() &&
		QRMorale::Refuses(QRMoraleWork::NameOf(*this),GM->DayNumber,CurrentMood(),QRMorale::Danger::Wild,QRMoraleWork::Led(*this));
}

bool AQRNPCColonist::RefusesRoughWork() const
{
	const auto* GM=GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	return GM && !GM->bCreativeMode && bRecruited && !Leads() &&
		QRMorale::Refuses(QRMoraleWork::NameOf(*this),GM->DayNumber,CurrentMood(),QRMorale::Danger::Rough,QRMoraleWork::Led(*this));
}

uint8 AQRNPCColonist::Grievances(float FoodDays) const
{
	using namespace QRMorale;
	const auto* State=FindColonyState();
	uint8 All=NoCause;
	if (FoodDays<1.f) All|=Hungry;
	if (Survival && (Survival->GetHealthPercent()<.5f || !Survival->ActiveInjuries.IsEmpty())) All|=Hurt;
	if (Career.bSpent || Career.Tiredness>=85.f) All|=Worn;
	if (!Career.Bunk.IsValid()) All|=NoBed;
	if (State && State->LeadershipInstabilityScore>=QRMoraleWork::MostDisorder) All|=Disorder;
	if (Career.Runs>=RunsTooMany) All|=Raids;             // counted by UQRLegacyDirector
	if (const auto* Life=UQRCampLife::Get(this); Life && Life->IsThirsty()) All|=Thirsty;
	if (const auto* Life=UQRCampLife::Get(this); Life && Life->FitOf(*this)<=QRCreed::Against) All|=Beliefs;
	return All;
}

FString AQRNPCColonist::LeaveReason() const
{
	FString Why=UTF8_TO_TCHAR(QRMorale::Words(Career.LeaveCause));
	if (const auto* Life=UQRCampLife::Get(this); Life && Career.LeaveCause==QRMorale::Beliefs)
		if (const FString Named=Life->Quarrel(*this); !Named.IsEmpty()) Why=Named;
	return Career.LeaveWith>1 ? FString::Printf(TEXT("%s. %d of us go together"),*Why,Career.LeaveWith) : Why;
}

FString AQRNPCColonist::LeaveRemedy() const
{
	if (const auto* Life=UQRCampLife::Get(this); Life && Career.LeaveCause==QRMorale::Beliefs)
		if (const FString Named=Life->Amends(*this); !Named.IsEmpty()) return Named;
	return UTF8_TO_TCHAR(QRMorale::Remedy(Career.LeaveCause));
}

FString AQRNPCColonist::LeaverNotice(const UObject* WorldContext)
{
	const UWorld* World=WorldContext ? WorldContext->GetWorld() : nullptr;
	const auto* GM=World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (GM)
		if (const auto* Legacy=UQRLegacyDirector::Get(World))
			if (const FString Together=Legacy->Notice(); !Together.IsEmpty()) return Together;
	if (GM)
		for (const AQRNPCColonist* It : UQRColonyActorIndex::Colonists(World))
			if (It->bRecruited && It->GaveNotice() && !It->IsColonistDead())
				return FString::Printf(TEXT("%s wants to leave %s\n%s, or ask them to stay (F)"),*It->DisplayName.ToString(),
					It->Career.LeaveAtHour-GM->GetTotalGameHours()<QRMorale::SlipAwayAt ? TEXT("tonight") : TEXT("tomorrow night"),
					*It->LeaveRemedy());
	return FString();
}

void AQRNPCColonist::CheckLeavers(UWorld* World)
{
	using namespace QRMoraleWork;
	const auto* GM=World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!GM || !GM->ColonyState || GM->bCreativeMode) return;
	static TWeakObjectPtr<const UWorld> Seen;
	static double NextLook=0.;
	const double Clock=World->GetTimeSeconds();
	if (Seen.Get()==World && Clock<NextLook) return;
	Seen=World;
	NextLook=Clock+LookEvery;

	TArray<AQRNPCColonist*> Crew;
	const AQRNPCColonist* Notice=nullptr;
	for (AQRNPCColonist* It : UQRColonyActorIndex::Colonists(World))
		if (It->bRecruited && !It->IsColonistDead() && It->Brain)
		{
			Crew.Add(It);
			if (It->GaveNotice()) Notice=It;
		}
	// The unhappiest speaks first. Somebody always stays to keep the fire.
	if (Crew.Num()<2) return;
	Crew.Sort([](const AQRNPCColonist& A,const AQRNPCColonist& B) { return A.CurrentMood()<B.CurrentMood(); });
	const double Now=GM->GetTotalGameHours();
	const float FoodDays=GM->GetColonyFoodDays();
	const auto* Legacy=UQRLegacyDirector::Get(World);
	const bool bTogether=Legacy && Legacy->HoldsTheRest();
	for (AQRNPCColonist* It : Crew)
	{
		const bool bFree=UQRLegacyDirector::IsAtHome(*It);
		if (It->Career.LeaveWith>0) continue;           // they go together: UQRLegacyDirector's
		if (!It->GaveNotice() && (!bFree || bTogether)) continue;      // nobody packs on the road
		QRMorale::FMind Mind=Read(It->Career);
		const uint8 Named=Mind.Named;
		const FString Who=It->DisplayName.ToString();
		const QRMorale::Turn Next=QRMorale::Look(Mind,It->CurrentMood(),It->Grievances(FoodDays),Now,Notice && Notice!=It,bFree);
		Write(It->Career,Mind);
		if (Next==QRMorale::Turn::Warns)
		{
			Notice=It;
			Tell(World,FString::Printf(TEXT("%s is packing and will leave tomorrow night: \"%s.\""),*Who,*It->LeaveReason()));
			UE_LOG(LogTemp,Log,TEXT("[QR Colony] %s gave notice at hour %.1f, leaves at %.1f"),*Who,Now,Mind.LeaveAt);
		}
		else if (Next==QRMorale::Turn::Settles)
		{
			Notice=nullptr;
			Tell(World,FString::Printf(TEXT("%s has unpacked and stays."),*Who));
		}
		else if (Next==QRMorale::Turn::Leaves)
		{
			It->Career.LeaveCause=Named;
			It->WalkAway();
			return;                                       // one a night
		}
	}
}

FText AQRNPCColonist::AskToStay()
{
	auto* GM=GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!GM || !GaveNotice()) return NSLOCTEXT("QR","StayWhy","I'm not going anywhere.");
	if (Career.AskedDay==GM->DayNumber)
		return NSLOCTEXT("QR","StayAsked","We've talked about it today. Don't tell me again. Show me.");
	Career.AskedDay=GM->DayNumber;
	const FString Reason=LeaveReason();
	float Share=FMath::Clamp(QRMorale::StayShare(Rapport,Grievances(GM->GetColonyFoodDays()),QRMoraleWork::Led(*this))+QRPeople::Of(*this).Stays+
		(UQRCampLife::Get(this) ? QRCreed::Stays(UQRCampLife::Get(this)->FitOf(*this)) : 0.f),.05f,.95f);
	const bool bTogether=Career.LeaveWith>0;
	if (auto* Legacy=bTogether ? UQRLegacyDirector::Get(this) : nullptr)
	{
		Share=QRLegacy::InGroup(Share,Legacy->SpeakerGoes());
		Legacy->NoteTalk();
	}
	if (QRMorale::Roll(QRMoraleWork::NameOf(*this),GM->DayNumber,7)>=Share)
		return FText::Format(NSLOCTEXT("QR","StayNo","No. Look around: {0}. {1}, and we can talk."),FText::FromString(Reason),
			FText::FromString(LeaveRemedy()));
	QRMorale::FMind Mind=QRMoraleWork::Read(Career);
	QRMorale::TalkedRound(Mind,GM->GetTotalGameHours());
	QRMoraleWork::Write(Career,Mind);
	Career.LeaveWith=0;
	Rapport=FMath::Clamp(Rapport+5.f,0.f,100.f);
	if (auto* State=FindColonyState())
		for (FQRSurvivorRecord& Record : State->SurvivorRecords)
			if (Record.SurvivorId==GetFName()) Record.Morale=FMath::Min(100.f,Record.Morale+QRMorale::TalkMorale);
	QRMoraleWork::Tell(GetWorld(),FString::Printf(TEXT("%s stays, for now."),*DisplayName.ToString()));
	return FText::Format(NSLOCTEXT("QR","StayYes","All right. Three days, because you asked. But hear me: {0}."),FText::FromString(Reason));
}

void AQRNPCColonist::WalkAway()
{
	UWorld* World=GetWorld();
	auto* GM=World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	auto* State=FindColonyState();
	if (!HasAuthority() || !GM || !Brain) return;
	Career.LeaveAtHour=-1.;      // saved: a game loaded while they walk does not bring them back
	CallHomeFromHunt();
	// The camp's tools and goods stay, their clothes and a day's food go with them.
	if (auto* Route=FindComponentByClass<UQRHaulerComponent>()) Route->DropCargo();
	QRMoraleWork::PackFood(*this,FMath::Max(1,FMath::CeilToInt(GM->FoodRationPerColonistPerDay)));
	if (Leads())
	{
		if (State && !Career.bVeteran) State->ApplyLeadershipChurn(20.f);
		Career.Office.Invalidate();
		SetDuty(EQRLeaderDuty::Office);
	}
	Career.Bunk.Invalidate();
	FVector Camp=GetActorLocation();
	GM->GetColonyAnchor(Camp);
	FVector Out=(GetActorLocation()-Camp).GetSafeNormal2D();
	// Those who go together take one way, and UQRLegacyDirector tells of it once.
	auto* Legacy=UQRLegacyDirector::Get(this);
	const bool bTogether=Legacy && Legacy->NoteLeft(*this,Out);
	SetRecruited(false);
	if (State && !bTogether) State->ApplyColonyMoraleEvent(QRMorale::LossMorale);
	if (Out.IsNearlyZero()) Out=FRotator(0.,360.*QRMorale::Roll(QRMoraleWork::NameOf(*this),1),0.).Vector();
	const FVector Edge=GetActorLocation()+Out*QRMoraleWork::EdgeCm;
	Brain->HomePosition=Brain->AssignedBed=Edge;
	Brain->OrderHold(Edge);
	SetOut(Edge,TEXT("Leaving for good"));
	if (!bTogether) QRMoraleWork::Tell(World,FString::Printf(TEXT("%s has left the camp: \"%s.\""),*DisplayName.ToString(),*LeaveReason()));
	UE_LOG(LogTemp,Log,TEXT("[QR Colony] %s left at hour %.1f"),*DisplayName.ToString(),GM->GetTotalGameHours());
}

void AQRNPCColonist::TickLeaving()
{
	const UWorld* World=GetWorld();
	const double Walked=SetOutAt>0. ? World->GetTimeSeconds()-SetOutAt : QRMoraleWork::LongestWalk;
	if (Walked<QRMoraleWork::WalkSeconds) return;
	if (Walked<QRMoraleWork::LongestWalk)
		for (FConstPlayerControllerIterator It=World->GetPlayerControllerIterator(); It; ++It)
			if (const APawn* Eyes=It->Get() ? It->Get()->GetPawn() : nullptr;
				Eyes && FVector::DistSquared(Eyes->GetActorLocation(),GetActorLocation())<FMath::Square(QRMoraleWork::UnseenCm)) return;
	Destroy();
}
