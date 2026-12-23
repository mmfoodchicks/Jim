// The last undertaking of the Root Cause ending, for UQRStoryDirector. What it
// takes, how it goes and what it costs is in QRRootCauseRules.h. Here the world
// is read into those numbers, people walk to the sites and home again, storms
// and other camps answer, and everybody is told. What F does at a site is in
// QRRemnantRoot.cpp.
#include "QRStoryDirector.h"
#include "QRCampRules.h"
#include "QRCampSimComponent.h"
#include "QRCapitalOutpost.h"
#include "QRCharacter.h"
#include "QRColonyActorIndex.h"
#include "QRColonyBoardComponent.h"
#include "QRColonyStateComponent.h"
#include "QRDefenceRules.h"
#include "QRFactionCamp.h"
#include "QRFieldEffects.h"
#include "QRGameMode.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRMissionDirector.h"
#include "QRNPCBrainComponent.h"
#include "QRNPCColonist.h"
#include "QRNPCMovement.h"
#include "QROutpostRules.h"
#include "QRRaidPartyAI.h"
#include "QRRemnantSite.h"
#include "QRResearchComponent.h"
#include "QRSurvivalComponent.h"
#include "QRVanguardColony.h"
#include "QRWeatherComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace QRRootPlay
{
	using namespace QRRoot;

	constexpr double BesideCm=3500.;     // inside the ring of stones
	constexpr double HearCm=8000.;       // who is told what one site does
	constexpr double EdgeCm=4000.;       // out of sight of the camp, as for scouts
	constexpr double BackAtCm=3000.;     // and back in sight here
	constexpr double RestHours=12.;
	constexpr float StepHours=.1f, MostHours=72.f;
	constexpr int32 MostNumbers=40;      // sites an order can name (UQRStoryDirector::EOrder)

	static FString Say(const char* Text) { return FString(UTF8_TO_TCHAR(Text)); }
	static bool Lives(const AQRRemnantSite& Site) { return Site.GetHold()!=QRRemnant::EHold::Burned && Site.GetWake()!=EWake::Dead; }
	static bool HasRelay(const AQRRemnantSite& Site) { return Lives(Site) && Site.GetHold()==QRRemnant::EHold::Claimed; }
	static bool IsKnown(const AQRRemnantSite& Site) { return Site.GetVisited()>0 || HasRelay(Site); }

	// Always in the same order: an order names a site by its number.
	static void SitesOf(const UWorld* World,TArray<AQRRemnantSite*>& Out)
	{
		AQRRemnantSite::All(World,Out);
		Out.Sort([](const AQRRemnantSite& A,const AQRRemnantSite& B) { return A.SiteId.LexicalLess(B.SiteId); });
	}
	static AQRRemnantSite* SiteBy(const TArray<AQRRemnantSite*>& Sites,FName Id)
	{
		for (AQRRemnantSite* Site : Sites) if (Site->SiteId==Id) return Site;
		return nullptr;
	}

	// ── People ─────────────────────────────────────────────────────────

	static AQRNPCColonist* PersonBy(const UObject* Near,const FString& Name)
	{
		for (AQRNPCColonist* Who : UQRColonyActorIndex::Colonists(Near))
			if (Who->bRecruited && !Who->IsColonistDead() && !Who->IsLeaving() && Who->DisplayName.ToString()==Name) return Who;
		return nullptr;
	}
	static int32 PeopleOf(const UObject* Near)
	{
		int32 Out=0;
		for (const AQRNPCColonist* Who : UQRColonyActorIndex::Colonists(Near))
			if (Who->bRecruited && !Who->IsColonistDead() && !Who->IsLeaving()) ++Out;
		return Out;
	}
	static ETrade TradeOf(const AQRNPCColonist& Who)
	{
		switch (Who.Career.Specialty!=EQRNPCRole::Unassigned ? Who.Career.Specialty : Who.ColonistRole)
		{
		case EQRNPCRole::Researcher: return ETrade::Scholar;
		case EQRNPCRole::Engineer:
		case EQRNPCRole::Builder:
		case EQRNPCRole::Miner: return ETrade::Maker;
		case EQRNPCRole::Medic: return ETrade::Healer;
		case EQRNPCRole::Guard:
		case EQRNPCRole::Hunter:
		case EQRNPCRole::Scout: return ETrade::Fighter;
		default: return ETrade::Other;
		}
	}
	static bool CanGo(const AQRNPCColonist& Who)
	{
		// Under a player's order, following or holding a place, they are not free
		// (TendCrew would take them off the crew again).
		return Who.CanWorkJob() && !Who.IsLeaving() && !Who.IsSpent() && !Who.IsHunting() && !Who.IsTraining()
			&& Who.Brain && !Who.Brain->IsFollowing() && !Who.Brain->IsHolding()
			&& Who.Survival && Who.Survival->GetHealthPercent()>=.6f && Who.Survival->ActiveInjuries.IsEmpty();
	}
	// Hurt, never dead: nobody dies where no player can see it.
	static void HurtThem(AQRNPCColonist& Who)
	{
		if (!Who.Survival) return;
		const float Least=Who.Survival->MaxHealth*.45f;
		if (Who.Survival->Health>Least) Who.Survival->ApplyDamage(Who.Survival->Health-Least,EQRInjuryType::Fracture);
	}
	// Whoever keeps a site shoots back when others come for it. The reaction
	// component does that for raiders on their way to the camp, and these are none.
	static void ShootBack(AQRNPCColonist& Who,const AQRRemnantSite& Site)
	{
		const FVector From=Who.GetActorLocation()+FVector(0.,0.,55.);
		const AQRNPCActor* Foe=Site.NearestGuard(From,ShootsCm);
		if (!Foe || !Who.Brain || FMath::FRand()>ShootsShare) return;
		const FVector To=Foe->GetActorLocation()+FVector(0.,0.,45.);
		FHitResult Hit;
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(QRKeeperShot),false,&Who);
		if (Who.GetWorld()->LineTraceSingleByChannel(Hit,From,To,ECC_Visibility,Query) && Hit.GetActor()!=Foe) return;
		if (UQRFieldEffects::SmokeBetween(&Who,From,To)) return;
		Who.SetActorRotation(FRotator(0.,(To-From).Rotation().Yaw,0.));
		Who.Brain->FlashAttack();
		UQRColonyBoardComponent::Noise(&Who,From,QRDefence::Sound::Shot);
		if (FMath::FRand()<HitChance(TradeOf(Who))) Foe->Survival->ApplyDamage(ShotHarm,EQRInjuryType::Bleeding,&Who);
	}
	static bool RaidersAbout(UWorld* World)
	{
		for (TActorIterator<AQRNPCActor> It(World); It; ++It)
			if (const UQRRaidPartyAI* Raider=It->FindComponentByClass<UQRRaidPartyAI>();
				Raider && Raider->IsRaiding() && !(It->Survival && It->Survival->bIsDead)) return true;
		return false;
	}
	static FString Listed(const TArray<FString>& Names)
	{
		FString Out;
		for (int32 I=0; I<Names.Num(); ++I) Out+=(I==0 ? FString() : FString(I==Names.Num()-1 ? TEXT(" and ") : TEXT(", ")))+Names[I];
		return Out;
	}
	static FString HourWords(float Count)
	{
		const int32 Whole=FMath::Max(1,FMath::RoundToInt32(Count));
		return Whole==1 ? FString(TEXT("an hour")) : FString::Printf(TEXT("%d hours"),Whole);
	}

	// Who is posted at a site, and what they are worth there.
	struct FPosted
	{
		float Hands=0.f, Arms=0.f, Soonest=0.f;
		TArray<FString> There, Coming;
		bool bAnyHurt=false;
	};
	static FPosted PostedAt(const UObject* Near,const FQRRootSaveData& Root,FName Site)
	{
		FPosted Out;
		for (const FQRRootCrewSave& Post : Root.Crew)
		{
			if (Post.Site!=Site || Post.Leg>1) continue;
			const AQRNPCColonist* Who=PersonBy(Near,Post.Who);
			if (!Who) continue;
			if (Post.Leg==0)
			{
				Out.Soonest=Out.Coming.IsEmpty() ? Post.Hours : FMath::Min(Out.Soonest,Post.Hours);
				Out.Coming.Add(Post.Who);
				continue;
			}
			Out.There.Add(Post.Who);
			Out.bAnyHurt=Out.bAnyHurt || Post.bHurt;
			Out.Hands+=HandsFor(EWay(Root.Way),TradeOf(*Who),Who->CurrentMood(),Post.bHurt);
			Out.Arms+=ArmsFor(TradeOf(*Who),Post.bHurt);
		}
		return Out;
	}

	// ── The world in numbers ───────────────────────────────────────────

	static FDepth DepthOf(const UWorld* World)
	{
		using ETally=QRRemnant::ETally;
		return FDepth{AQRRemnantSite::TallyOf(World,ETally::Understood),AQRRemnantSite::TallyOf(World,ETally::Provoked),
			AQRRemnantSite::TallyOf(World,ETally::Quieted)};
	}
	static FString WhyShut(EWay Way,const FDepth& Depth)
	{
		return Knows(Way,Depth) ? FString() : FString::Printf(TEXT("You do not know enough for this yet: %d of %d %s."),
			DoneOf(Way,Depth),Enough[int32(Way)],*Say(HowToKnow[int32(Way)]));
	}
	struct FStand { int32 Living=0, Known=0, Relays=0, Ready=0, Theirs=0, Need=1; };
	static FStand StandOf(const TArray<AQRRemnantSite*>& Sites,EWay Way,int32 People)
	{
		FStand Out;
		for (const AQRRemnantSite* Site : Sites)
		{
			if (!Lives(*Site)) continue;
			++Out.Living;
			if (IsKnown(*Site)) ++Out.Known;
			if (HasRelay(*Site)) ++Out.Relays;
			if (QRRemnant::Garrisoned(Site->GetHold())) ++Out.Theirs;
			if (Real(Way) && Site->ReadyFor(Way)) ++Out.Ready;
		}
		Out.Need=NeedOf(Out.Living,People);
		return Out;
	}
	static FRun RunOf(const FQRRootSaveData& Root)
	{
		FRun Out;
		Out.Way=EWay(Root.Way);
		Out.Into=Root.Into;
		Out.Held=Root.Held;
		Out.Short=Root.Short;
		Out.Need=Root.Need;
		Out.Tries=Root.Tries;
		return Out;
	}
	static FSite RuleOf(const FQRRootSiteSave& Row)
	{
		FSite Out;
		Out.Grip=Row.Grip;
		Out.Slipped=Row.Slipped;
		Out.Door=Row.Door;
		Out.Thinned=Row.Thinned;
		Out.Next=Row.Next;
		Out.Open=Row.Open;
		return Out;
	}
	static void Keep(const FSite& Rule,FQRRootSiteSave& Row)
	{
		Row.Grip=Rule.Grip;
		Row.Slipped=Rule.Slipped;
		Row.Door=Rule.Door;
		Row.Thinned=Rule.Thinned;
		Row.Next=Rule.Next;
		Row.Open=Rule.Open;
	}
	static FQRRootSiteSave* RowOf(FQRRootSaveData& Root,FName Site)
	{
		return Root.Sites.FindByPredicate([Site](const FQRRootSiteSave& Row) { return Row.Site==Site; });
	}
	static float HelpOf(const AQRRemnantSite& Site,EWay Way)
	{
		return (Site.bRelayCore && Way!=EWay::Quiet ? HelpPart : 0.f)+(Site.bRelayStabilizer && Way!=EWay::Provoke ? HelpPart : 0.f);
	}
	static EQRWeatherEvent StormOf(EWay Way)
	{
		switch (Of(Way).Sky)
		{
		case ESky::Magnetic: return EQRWeatherEvent::MagneticStorm;
		case ESky::Vents: return EQRWeatherEvent::VentEruption;
		case ESky::IceFog: return EQRWeatherEvent::IceFog;
		default: return EQRWeatherEvent::None;
		}
	}
	static FString PartWords(EWay Way)
	{
		const QRRemnant::FCost& Part=Of(Way).Part;
		const UQRItemDefinition* Def=UQRItemDefinition::FindById(FName(ANSI_TO_TCHAR(Part.Item)));
		const FString Name=Def && !Def->DisplayName.IsEmpty() ? Def->DisplayName.ToString() : FString(ANSI_TO_TCHAR(Part.Item));
		return FString::Printf(TEXT("%d %s"),Part.Count,*Name);
	}

	static void TellNear(const TArray<AQRCharacter*>& Players,const AQRRemnantSite& Site,const FString& Line,EQRNote Kind)
	{
		for (AQRCharacter* Player : Players)
			if (FVector::Dist2D(Player->GetActorLocation(),Site.GetActorLocation())<HearCm) Player->NotifyHUD(FText::FromString(Line),Kind);
	}
	static void TellAll(const AQRGameMode& Mode,const FString& Line)
	{
		if (Mode.MissionDirector) Mode.MissionDirector->TellAll(FText::FromString(Line));
	}
}

// ── What the rest of the story asks ─────────────────────────────────────

bool UQRStoryDirector::RootPending() const
{
	return Record.Ending==uint8(QRStory::Ending::RootCause) && !Record.Root.bNothingLeft
		&& Record.Root.Stage!=uint8(QRRoot::EStage::Done);
}

bool UQRStoryDirector::SitesDrawOthers(const UObject* Near)
{
	const UWorld* World=Near ? Near->GetWorld() : nullptr;
	const AQRGameMode* Mode=World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	const UQRStoryDirector* Main=Mode && Mode->MissionDirector ? Mode->MissionDirector->GetStory() : nullptr;
	if (!Main || !Main->RootPending()) return false;
	if (Main->Record.Root.Stage==uint8(QRRoot::EStage::Running)) return true;
	TArray<AQRRemnantSite*> Sites;
	AQRRemnantSite::All(World,Sites);
	return Sites.ContainsByPredicate([](const AQRRemnantSite* Site) { return Site->GetRootPart()!=QRRoot::EWay::None; });
}

void UQRStoryDirector::RootFacts(const AQRGameMode& Mode, QRStory::Facts& Now) const
{
	using namespace QRStory;
	using namespace QRRootPlay;
	const FQRRootSaveData& Root=Record.Root;
	const EWay Way=EWay(Root.Way);
	const bool bOurs=Record.Ending==uint8(Ending::RootCause);
	const bool bDone=bOurs && Root.Stage==uint8(EStage::Done), bRuns=bOurs && Root.Stage==uint8(EStage::Running);
	TArray<AQRRemnantSite*> Sites;
	SitesOf(GetWorld(),Sites);
	const FStand Stand=StandOf(Sites,bOurs ? Way : EWay::None,PeopleOf(this));
	Now[F_RootKnown]=StepsOf(DepthOf(GetWorld()));
	Now[F_OwnRelays]=Stand.Relays;
	Now[F_WorldRoot]=Stand.Living>0 && Mode.VanguardConcordat!=nullptr ? 1 : 0;
	Now[F_RootOpen]=bOurs && !Root.bNothingLeft ? 1 : 0;
	Now[F_RootWay]=bOurs && Real(Way) ? 1 : 0;
	Now[F_RootNeed]=bDone || bRuns ? FMath::Max(Root.Need,1) : Stand.Need;
	Now[F_RootReady]=bDone || bRuns ? Now[F_RootNeed] : Stand.Ready;
	Now[F_RootBegun]=bDone || bRuns ? 1 : 0;
	Now[F_RootHours]=Real(Way) ? FMath::CeilToInt32(Of(Way).Hours) : 5;
	Now[F_RootHeld]=bDone ? Now[F_RootHours] : bRuns ? FMath::Min(FMath::FloorToInt32(Root.Held),Now[F_RootHours]-1) : 0;
}

// Why it cannot begin although the sites are ready. Empty: it can.
FString UQRStoryDirector::RootWait(const AQRGameMode& Mode) const
{
	return Mode.Weather && Mode.Weather->HasActiveEvent() ? FString(TEXT("not in this storm, wait until it has passed")) : FString();
}

// ── The beat ────────────────────────────────────────────────────────────

void UQRStoryDirector::TickRoot(AQRGameMode& Mode, const TArray<AQRCharacter*>& Players)
{
	using namespace QRRootPlay;
	const double Now=Mode.GetTotalGameHours();
	const float Passed=RootClock<0. ? 0.f : float(FMath::Clamp(Now-RootClock,0.,double(MostHours)));
	RootClock=Now;
	if (Record.Ending!=uint8(QRStory::Ending::RootCause)) return;
	FQRRootSaveData& Root=Record.Root;
	TArray<AQRRemnantSite*> Sites;
	SitesOf(GetWorld(),Sites);

	if (RootPending())
	{
		// Somebody cut the heart out of the last one: it can never be done now,
		// and the colony goes on without it. Three looks, never one.
		const bool bAnswers=Sites.ContainsByPredicate([](const AQRRemnantSite* Site) { return Lives(*Site); });
		RootEmptyLooks=!Sites.IsEmpty() && !bAnswers ? RootEmptyLooks+1 : 0;
		if (RootEmptyLooks>=3)
		{
			Root.bNothingLeft=true;
			Root.Stage=uint8(EStage::Preparing);
			Record.CommitDay=Record.DawnJudged=Mode.DayNumber;
			TellAll(Mode,TEXT("No site on this moon answers any more. What the council chose cannot be done, and nobody else will ever do it either."));
		}
	}
	if (Root.Stage==uint8(EStage::Spent) && (Root.Wait-=Passed)<=0.f)
	{
		Root.Wait=0.f;
		Root.Stage=uint8(EStage::Preparing);
		TellAll(Mode,TEXT("The sites have come to rest. All at Once can be tried again, with new parts in the relays."));
	}

	TendCrew(Mode,Players,Sites,Passed);
	if (RootPending()) RunRoot(Mode,Players,Sites,Passed);
	else
	{
		// Over: whoever still stands at a site goes home, and what it left
		// behind is told to every site, also after a load.
		for (FQRRootCrewSave& Post : Root.Crew) if (Post.Leg!=2) TurnHome(Mode,Post,SiteBy(Sites,Post.Site));
		for (AQRRemnantSite* Site : Sites)
		{
			Site->SetKept(0);
			Site->LetGo(false);
			if (Root.Stage==uint8(EStage::Done)) Site->SetSettled(EWay(Root.Way));
		}
		Root.Sites.Reset();
	}
}

// People on the way, at a site, and coming home. Away they are not in the
// world, like scouts; whoever keeps a site stands there while a player can see it.
void UQRStoryDirector::TendCrew(AQRGameMode& Mode, const TArray<AQRCharacter*>& Players, const TArray<AQRRemnantSite*>& Sites, float Hours)
{
	using namespace QRRootPlay;
	TArray<FQRRootCrewSave>& Crew=Record.Root.Crew;
	const bool bSettled=GetWorld()->GetTimeSeconds()>LoadedAt+6.;   // a loaded world has its people back
	for (int32 I=Crew.Num()-1; I>=0; --I)
	{
		FQRRootCrewSave& Post=Crew[I];
		AQRNPCColonist* Who=PersonBy(this,Post.Who);
		UQRNPCBrainComponent* Brain=Who ? Who->Brain.Get() : nullptr;
		const bool bShown=RootSeen.Contains(Post.Who);
		if (!Who || !Brain)
		{
			if (!bSettled) continue;
			// Dead, or no longer one of ours. Nobody stays out of the world for that.
			for (AQRNPCColonist* Gone : UQRColonyActorIndex::Colonists(this))
				if (Gone->bAway && !Gone->IsColonistDead() && Gone->DisplayName.ToString()==Post.Who) Gone->SetAway(false);
			RootSeen.Remove(Post.Who);
			Crew.RemoveAt(I);
			continue;
		}
		// Asked along by a player: theirs now, wherever that is.
		if (!Who->bAway && (Brain->IsFollowing() || (!bShown && Brain->IsHolding())))
		{
			if (!bShown) Who->SetAway(false);
			RootSeen.Remove(Post.Who);
			Crew.RemoveAt(I);
			continue;
		}
		AQRRemnantSite* Site=SiteBy(Sites,Post.Site);
		const FString Name=Site ? Site->GetSiteName() : FString(TEXT("a site"));
		// Told to go back to the day's work: that is in the camp.
		if (Post.Leg!=2 && (!Site || !HasRelay(*Site) || (bShown && !Brain->IsHolding()))) TurnHome(Mode,Post,Site);

		if (Post.Leg==1)
		{
			const FString Doing=TEXT("Keeps the relay at ")+Name;
			double Nearest=1.e12;
			for (const AQRCharacter* Player : Players) Nearest=FMath::Min(Nearest,FVector::Dist2D(Player->GetActorLocation(),Site->GetActorLocation()));
			if (!bShown && Nearest<QROutpost::SeeCm)
			{
				FVector At=Site->KeepersSpot(0);
				for (int32 Try=0; Try<6; ++Try)
				{
					At=Site->KeepersSpot(Try);
					bool bFree=true;
					for (const FString& Other : RootSeen)
						if (const AQRNPCColonist* There=PersonBy(this,Other)) bFree=bFree && FVector::Dist2D(There->GetActorLocation(),At)>110.;
					if (bFree) break;
				}
				Who->SetActorLocation(At+FVector(0.,0.,100.),false,nullptr,ETeleportType::TeleportPhysics);
				FQRNPCMovement::SnapToGround(Who);
				Who->SetAway(false,Doing);
				Brain->OrderHold(Who->GetActorLocation());
				RootSeen.Add(Post.Who);
			}
			else if (bShown && Nearest>QROutpost::LeaveCm)
			{
				Brain->ClearOrders();
				Who->SetAway(true,Doing);
				RootSeen.Remove(Post.Who);
			}
			else if (!bShown && !Who->bAway) Who->SetAway(true,Doing);
			else if (bShown && Site->GetParty()>0) ShootBack(*Who,*Site);
			continue;
		}

		// Walking. Out of sight they go at the edge of the camp or the site;
		// after a load that is over at once.
		if (!Who->bAway && (Who->HasLeftCamp() || !Who->IsOnTrip()))
			Who->SetAway(true,(Post.Leg==0 ? TEXT("On the way to ") : TEXT("On the way home from "))+Name);
		if ((Post.Hours-=Hours)>0.f) continue;
		Post.Hours=0.f;
		if (Post.Leg==0)
		{
			Post.Leg=1;
			Who->SetAway(true,TEXT("Keeps the relay at ")+Name);
			TellAll(Mode,FString::Printf(TEXT("%s has reached %s and keeps the relay there."),*Post.Who,*Name));
			continue;
		}
		const bool bHurt=Post.bHurt;
		Crew.RemoveAt(I);
		BringHome(Mode,*Who,Site,bHurt);
	}
}

void UQRStoryDirector::TurnHome(AQRGameMode& Mode, FQRRootCrewSave& Post, const AQRRemnantSite* Site)
{
	using namespace QRRootPlay;
	if (Post.Leg==2) return;
	FVector Home=FVector::ZeroVector;
	const float Way=Site && Mode.GetColonyAnchor(Home) ? WayHours(float(FVector::Dist2D(Home,Site->GetActorLocation()))) : 1.f;
	Post.Hours=Post.Leg==0 ? FMath::Max(.2f,Way-Post.Hours) : Way;
	Post.Leg=2;
	const bool bShown=RootSeen.Remove(Post.Who)>0;
	AQRNPCColonist* Who=PersonBy(this,Post.Who);
	if (Who && Who->bAway) Who->WorkReport=TEXT("On the way home from ")+(Site ? Site->GetSiteName() : FString(TEXT("a site")));
	else if (bShown && Who && Who->Brain)
	{
		// Somebody sees them leave.
		Who->Brain->ClearOrders();
		Who->SetOut(Site ? Site->WayIn() : Who->GetActorLocation(),TEXT("Going home"));
	}
}

void UQRStoryDirector::BringHome(AQRGameMode& Mode, AQRNPCColonist& Who, const AQRRemnantSite* Site, bool bHurt)
{
	using namespace QRRootPlay;
	FVector Home=Who.GetActorLocation();
	const bool bCamp=Mode.GetColonyAnchor(Home);
	if (bCamp && !Who.bAway && FVector::Dist2D(Home,Who.GetActorLocation())<EdgeCm*3.)
	{
		// Called back before they were out of the gate.
		Who.SetAway(false);
		return;
	}
	if (bCamp)
	{
		const FVector Side=Site ? (Site->GetActorLocation()-Home).GetSafeNormal2D() : FVector::ForwardVector;
		Who.SetActorLocation(Home+Side*BackAtCm+FVector(0.,0.,200.),false,nullptr,ETeleportType::TeleportPhysics);
		FQRNPCMovement::SnapToGround(&Who);
	}
	Who.SetAway(false);
	Who.RestedAtHour=Mode.GetTotalGameHours()+RestHours;
	TellAll(Mode,FString::Printf(TEXT("%s is back from %s%s."),*Who.DisplayName.ToString(),
		Site ? *Site->GetSiteName() : TEXT("the sites"),bHurt ? TEXT(", hurt") : TEXT("")));
}

// The sites themselves: who is at the door, how firmly each is held, and
// whether enough of them were held for long enough.
void UQRStoryDirector::RunRoot(AQRGameMode& Mode, const TArray<AQRCharacter*>& Players, const TArray<AQRRemnantSite*>& Sites, float Hours)
{
	using namespace QRRootPlay;
	FQRRootSaveData& Root=Record.Root;
	const EWay Way=EWay(Root.Way);
	if (Root.Stage==uint8(EStage::Running) && !Real(Way)) Root.Stage=uint8(EStage::Preparing);
	const bool bRuns=Root.Stage==uint8(EStage::Running);
	FRun Run=RunOf(Root);
	Run.TheirSites=StandOf(Sites,Way,0).Theirs;
	Run.Storm=Mode.Weather && Mode.Weather->HasActiveEvent() ? Mode.Weather->EventIntensity : 0.f;

	TArray<AQRRemnantSite*> Which;
	TArray<FSite> Rules;
	TArray<FNews> News;
	for (AQRRemnantSite* Site : Sites)
	{
		const bool bIn=bRuns && Site->ReadyFor(Way);
		const FPosted Posted=HasRelay(*Site) ? PostedAt(this,Root,Site->SiteId) : FPosted();
		if (!bIn) Site->LetGo(false);
		if (!bIn && Posted.There.IsEmpty())
		{
			Site->SetKept(0);
			Root.Sites.RemoveAll([Site](const FQRRootSiteSave& Row) { return Row.Site==Site->SiteId; });
			continue;
		}
		// While a player is near, only who really stands there keeps it.
		int32 Kept=Posted.There.Num();
		if (Site->IsWatched())
		{
			Kept=0;
			for (const FString& Name : Posted.There)
				if (const AQRNPCColonist* Who=RootSeen.Contains(Name) ? PersonBy(this,Name) : nullptr;
					Who && FVector::Dist2D(Who->GetActorLocation(),Site->GetActorLocation())<BesideCm+1500.) ++Kept;
		}
		Site->SetKept(Kept);

		FQRRootSiteSave* Row=RowOf(Root,Site->SiteId);
		if (!Row)
		{
			// One that joins later has to be taken hold of first.
			FQRRootSiteSave& Fresh=Root.Sites.AddDefaulted_GetRef();
			Fresh.Site=Site->SiteId;
			Fresh.Slipped=.01f;
			Row=&Fresh;
		}
		FSite Rule=RuleOf(*Row);
		Rule.bIn=bIn;
		Rule.Hands=Posted.Hands;
		Rule.Arms=Posted.Arms;
		Rule.Help=HelpOf(*Site,Way);
		Rule.Party=Site->GetParty();
		Rule.bSeen=Site->IsWatched();
		for (const AQRCharacter* Player : Players)
			if (FVector::Dist2D(Player->GetActorLocation(),Site->GetActorLocation())<BesideCm) ++Rule.Players;
		if (bIn) Loud(Rule,Way,Site->TakeNoise());
		Which.Add(Site);
		Rules.Add(Rule);
		News.Add(FNews());
	}

	EEnd How=EEnd::Goes;
	TArray<FString> Hurt;
	for (float Left=Hours; Left>1.e-4f && How==EEnd::Goes; )
	{
		const float Step=FMath::Min(Left,StepHours);
		Left-=Step;
		for (int32 I=0; I<Rules.Num(); ++I)
		{
			const FNews Door=PassDoor(Rules[I],Step);
			if (Door.Fell>0) Which[I]->ThinParty(Door.Fell);
			if (Door.bGaveUp)
			{
				News[I].bGaveUp=true;
				Rules[I].bIn=false;
				Rules[I].Party=0;
				Rules[I].Hands=Rules[I].Arms=0.f;
				Which[I]->GiveUp();
			}
			if (!bRuns) continue;
			const FNews Grip=PassGrip(Rules[I],Run,Step);
			News[I].bSlipped|=Grip.bSlipped;
			News[I].bBack|=Grip.bBack;
			News[I].bPush|=Grip.bPush;
			News[I].bMissed|=Grip.bMissed;
		}
		if (!bRuns) continue;
		for (FQRRootCrewSave& Post : Root.Crew)
		{
			const AQRRemnantSite* Site=Post.Leg==1 && !Post.bHurt ? SiteBy(Which,Post.Site) : nullptr;
			if (!Site || !Site->ReadyFor(Way) || FMath::FRand()>=Of(Way).Hurt*Step) continue;
			Post.bHurt=true;
			if (AQRNPCColonist* Who=PersonBy(this,Post.Who)) HurtThem(*Who);
			Hurt.Add(FString::Printf(TEXT("%s got hurt at %s."),*Post.Who,*Site->GetSiteName()));
		}
		How=PassRun(Run,Rules.GetData(),Rules.Num(),Step);
	}
	Root.Into=Run.Into;
	Root.Held=Run.Held;
	Root.Short=Run.Short;

	for (int32 I=0; I<Which.Num(); ++I)
	{
		AQRRemnantSite& Site=*Which[I];
		if (FQRRootSiteSave* Row=RowOf(Root,Site.SiteId)) Keep(Rules[I],*Row);
		const FNews& Told=News[I];
		if (Told.bGaveUp)
		{
			TArray<FString> Gone, Wounded;
			for (FQRRootCrewSave& Post : Root.Crew)
			{
				if (Post.Site!=Site.SiteId || Post.Leg!=1) continue;
				Gone.Add(Post.Who);
				if (!Post.bHurt && FMath::FRand()<GaveUpHurt)
				{
					Post.bHurt=true;
					if (AQRNPCColonist* Who=PersonBy(this,Post.Who)) HurtThem(*Who);
				}
				if (Post.bHurt) Wounded.Add(Post.Who);
				TurnHome(Mode,Post,&Site);
			}
			if (!Gone.IsEmpty()) TellAll(Mode,FString::Printf(TEXT("%s had to give up %s.%s"),*Listed(Gone),*Site.GetSiteName(),
				Wounded.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" Hurt: %s."),*Listed(Wounded))));
			continue;
		}
		if (!Rules[I].bIn || How!=EEnd::Goes) continue;
		Site.HoldFor(Way,Rules[I].Slipped>0.f ? 0.f : Rules[I].Grip,Rules[I].Open>0.f);
		if (Told.bSlipped && !Holds(Rules[I]))
			TellAll(Mode,FString::Printf(TEXT("%s got away from your people. Whoever stays inside the ring can take hold of it again within the hour."),*Site.GetSiteName()));
		else if (Told.bBack && !Told.bSlipped) TellAll(Mode,Site.GetSiteName()+TEXT(" is held again."));
		if (Told.bPush && Rules[I].Open>0.f) TellNear(Players,Site,Site.GetSiteName()+TEXT(" pushes back. Answer it in the middle, now."),EQRNote::Plain);
		else if (Told.bMissed && Holds(Rules[I]))
			TellNear(Players,Site,FString::Printf(TEXT("Nobody answered in time. %s is held %d %% now."),*Site.GetSiteName(),FMath::CeilToInt32(Rules[I].Grip)),EQRNote::Plain);
	}
	for (const FString& Line : Hurt) TellAll(Mode,Line);
	if (!bRuns) return;
	if (How!=EEnd::Goes) { EndRoot(Mode,Sites,How); return; }

	if (!Root.bStorm && Root.Into>=StormAt && Mode.Weather)
	{
		Root.bStorm=true;
		Mode.Weather->TriggerWeatherEvent(StormOf(Way),Of(Way).Storm,FMath::Max(1.f,Window-Root.Into));
		TellAll(Mode,FString::Printf(TEXT("The sky takes notice: %s. Every site pulls harder while it lasts."),*Say(SkyWords[int32(Of(Way).Sky)])));
	}
	int32 Posts=0;
	for (TActorIterator<AQRCapitalOutpost> It(GetWorld()); It; ++It) if (!It->bIsDestroyed) ++Posts;
	if (Root.Parties<PartiesFor(Run.TheirSites,Posts) && Root.Into>=PartyAt(Way,Root.Parties))
	{
		// The first come for a site where somebody can meet them, the second
		// for one that its keepers hold alone.
		AQRRemnantSite* Target=nullptr;
		int32 Best=-1;
		for (int32 I=0; I<Which.Num(); ++I)
		{
			if (!Rules[I].bIn || Rules[I].Party>0) continue;
			const int32 Fits=(Rules[I].Players>0)==(Root.Parties==0) ? 1 : 0;
			if (Fits>Best) { Best=Fits; Target=Which[I]; }
		}
		if (Target) Target->SendParty();
		++Root.Parties;
	}
}

// ── To begin, to answer, and how it ends ────────────────────────────────

void UQRStoryDirector::BeginRoot(AQRRemnantSite& Site, AQRCharacter& By)
{
	using namespace QRRootPlay;
	AQRGameMode* Mode=Game();
	FQRRootSaveData& Root=Record.Root;
	const EWay Way=EWay(Root.Way);
	if (!Mode || Mission!=QRStory::RootHold || Root.Stage!=uint8(EStage::Preparing) || !Real(Way) || !Site.ReadyFor(Way)) return;
	TArray<AQRRemnantSite*> Sites;
	SitesOf(GetWorld(),Sites);
	const FStand Stand=StandOf(Sites,Way,PeopleOf(this));
	const FString Wait=RootWait(*Mode);
	if (Stand.Ready<Stand.Need || !Wait.IsEmpty())
	{
		By.NotifyHUD(FText::FromString(!Wait.IsEmpty() ? TEXT("It cannot begin: ")+Wait+TEXT(".")
			: FString::Printf(TEXT("Only %d of %d sites are ready."),Stand.Ready,Stand.Need)),EQRNote::Refused);
		return;
	}
	Root.Stage=uint8(EStage::Running);
	Root.Need=Stand.Need;
	Root.Into=Root.Held=Root.Short=Root.Wait=0.f;
	Root.Parties=0;
	Root.bStorm=false;
	Root.Why.Reset();
	int32 Alone=0;
	for (AQRRemnantSite* One : Sites)
	{
		if (!One->ReadyFor(Way)) continue;
		FQRRootSiteSave* Row=RowOf(Root,One->SiteId);
		if (!Row) { Row=&Root.Sites.AddDefaulted_GetRef(); Row->Site=One->SiteId; }
		FSite Rule=RuleOf(*Row);
		Take(Rule);
		Keep(Rule,*Row);
		One->HoldFor(Way,Rule.Grip,false);
		if (One!=&Site && PostedAt(this,Root,One->SiteId).There.IsEmpty()) ++Alone;
	}
	if (Stand.Ready==1) TellAll(*Mode,FString::Printf(TEXT("It has begun. Keep %s for %s."),*Site.GetSiteName(),*HourWords(Of(Way).Hours)));
	else TellAll(*Mode,FString::Printf(TEXT("It has begun: %d sites at once. Keep %s for %s.%s"),Stand.Ready,
		*(Stand.Need==1 ? FString(TEXT("one of them")) : FString::Printf(TEXT("%d of them"),Stand.Need)),*HourWords(Of(Way).Hours),
		Alone>0 ? *FString::Printf(TEXT(" Nobody stands at %d of them."),Alone) : TEXT("")));
}

void UQRStoryDirector::AnswerRoot(AQRRemnantSite& Site, AQRCharacter& By)
{
	using namespace QRRootPlay;
	FQRRootSaveData& Root=Record.Root;
	const EWay Way=EWay(Root.Way);
	FQRRootSiteSave* Row=Root.Stage==uint8(EStage::Running) ? RowOf(Root,Site.SiteId) : nullptr;
	if (!Row || !Site.ReadyFor(Way)) return;
	FSite Rule=RuleOf(*Row);
	const FName Cell(ANSI_TO_TCHAR(FeedItem));
	const bool bFeeds=Way==EWay::Provoke;
	if (bFeeds && (!By.Inventory || By.Inventory->CountItem(Cell)<1)) return;
	if (!AnswerPush(Rule)) return;
	if (bFeeds) By.Inventory->TryRemoveItem(Cell,1);
	Keep(Rule,*Row);
	Site.HoldFor(Way,Rule.Grip,false);
	By.NotifyHUD(FText::FromString(FString::Printf(TEXT("%s gives way. It is held %d %%."),*Site.GetSiteName(),FMath::CeilToInt32(Rule.Grip))),EQRNote::Good);
}

void UQRStoryDirector::EndRoot(AQRGameMode& Mode, const TArray<AQRRemnantSite*>& Sites, QRRoot::EEnd How)
{
	using namespace QRRootPlay;
	FQRRootSaveData& Root=Record.Root;
	const EWay Way=EWay(Root.Way);
	const QRRoot::FWay& Done=Of(Way);
	if (How!=EEnd::Done)
	{
		// The parts are burned out and the sites have to rest. The relays stand,
		// the people stay, and what was learned makes the next time easier.
		for (AQRRemnantSite* Site : Sites) Site->LetGo(Site->GetRootPart()==Way);
		Root.Stage=uint8(EStage::Spent);
		Root.Wait=SpentFor;
		Root.Why=Say(WhyOver(How));
		Root.Into=Root.Held=Root.Short=0.f;
		Root.Sites.Reset();
		++Root.Tries;
		if (Mode.ColonyState) Mode.ColonyState->ApplyColonyMoraleEvent(FailMorale);
		TellAll(Mode,FString::Printf(TEXT("It went wrong. %s The parts in the relays are burned out, and the sites will need %s of rest. It can be tried again."),
			*Root.Why,*HourWords(SpentFor)));
		return;
	}

	Root.Stage=uint8(EStage::Done);
	Root.Held=Done.Hours;
	Root.Short=Root.Wait=0.f;
	// The night after counts from now, not from the council.
	Record.CommitDay=Record.DawnJudged=Mode.DayNumber;
	if (Mode.Weather && Root.bStorm && Mode.Weather->ActiveWeatherEvent==StormOf(Way)) Mode.Weather->EndWeatherEvent();
	for (AQRRemnantSite* Site : Sites)
	{
		Site->LetGo(false);
		Site->SetRootPart(EWay::None);
		if (Way!=EWay::Understand) Site->Vacate();
		Site->SetSettled(Way);
	}
	if (Mode.Research) Mode.Research->AddResearchPoints(ResearchFor[int32(Way)],EQRResearchFamily::Remnant);
	if (Mode.VanguardConcordat) Mode.VanguardConcordat->RaiseHostility(CapitalMinds[int32(Way)]);
	for (TActorIterator<AQRFactionCamp> It(GetWorld()); It; ++It)
	{
		if (It->HasFallen()) continue;
		if (QRCamp::Talks(It->Kind())) It->ChangeTrust(TrustFor[int32(Way)][FMath::Clamp(int32(It->Kind()),0,QRRemnant::TalkingKinds-1)]);
		else if (It->Kind()==QRCamp::Kind::Concordat && It->Sim) It->Sim->ModifyHostility(CapitalMinds[int32(Way)]);
	}
	TellAll(Mode,TEXT("It is done. ")+Say(Done.After));
}

// ── Orders from the journal ─────────────────────────────────────────────

FString UQRStoryDirector::OrderRoot(AQRGameMode& Mode, uint8 Order, bool& bOutDone)
{
	using namespace QRRootPlay;
	FQRRootSaveData& Root=Record.Root;
	if (Mission!=QRStory::RootHold || !RootPending()) return TEXT("There is nothing to decide about the sites now.");
	if (Order<uint8(EOrder::Send))
	{
		const EWay Way=EWay(Order-uint8(EOrder::Choose));
		if (!Real(Way)) return TEXT("There is no such way.");
		if (Root.Stage==uint8(EStage::Running)) return TEXT("It has begun. The way cannot be changed until it is over.");
		if (const FString Why=WhyShut(Way,DepthOf(GetWorld())); !Why.IsEmpty()) return Why;
		bOutDone=true;
		if (Root.Way==uint8(Way)) return TEXT("That is what the camp has set out to do.");
		Root.Way=uint8(Way);
		TellAll(Mode,TEXT("The camp has decided about the sites: ")+Say(Of(Way).Name).ToLower()+TEXT("."));
		return FString::Printf(TEXT("Decided. Every relay that takes part needs %s."),*PartWords(Way));
	}
	TArray<AQRRemnantSite*> Sites;
	SitesOf(GetWorld(),Sites);
	const bool bHome=Order>=uint8(EOrder::Home);
	const int32 Number=int32(Order)-int32(bHome ? EOrder::Home : EOrder::Send);
	if (Order>=uint8(EOrder::End) || !Sites.IsValidIndex(Number) || !IsKnown(*Sites[Number])) return TEXT("Nobody here knows that site.");
	AQRRemnantSite& Site=*Sites[Number];
	if (!bHome) return SendKeeper(Mode,Site,bOutDone);
	TArray<FString> Called;
	for (FQRRootCrewSave& Post : Root.Crew)
		if (Post.Site==Site.SiteId && Post.Leg!=2)
		{
			Called.Add(Post.Who);
			TurnHome(Mode,Post,&Site);
		}
	if (Called.IsEmpty()) return TEXT("Nobody is posted there.");
	bOutDone=true;
	return Listed(Called)+(Called.Num()==1 ? TEXT(" is coming home.") : TEXT(" are coming home."));
}

FString UQRStoryDirector::SendKeeper(AQRGameMode& Mode, AQRRemnantSite& Site, bool& bOutDone)
{
	using namespace QRRootPlay;
	FQRRootSaveData& Root=Record.Root;
	if (!HasRelay(Site)) return Site.GetSiteName()+TEXT(" has no relay of yours. There is nothing to keep there.");
	int32 Posted=0;
	for (const FQRRootCrewSave& Post : Root.Crew) if (Post.Site==Site.SiteId && Post.Leg!=2) ++Posted;
	if (Posted>=MostCrew) return TEXT("Three people are there or on the way. More would only be in each other's way.");
	if (Mode.Weather && Mode.Weather->HasActiveEvent() && Root.Stage!=uint8(EStage::Running)) return TEXT("Nobody sets out in this weather.");
	if (RaidersAbout(GetWorld())) return TEXT("Nobody leaves while there are raiders about.");
	FVector Home;
	if (!Mode.GetColonyAnchor(Home)) return TEXT("There is no camp to set out from.");

	AQRNPCColonist* Best=nullptr;
	float BestWorth=-1.f;
	int32 Unfit=0, Unwilling=0;
	for (AQRNPCColonist* Who : UQRColonyActorIndex::Colonists(this))
	{
		if (!Who->bRecruited || Who->IsColonistDead() || Who->IsOnTrip()) continue;
		if (!CanGo(*Who)) { ++Unfit; continue; }
		if (Who->RefusesTrip()) { ++Unwilling; continue; }
		// Whoever suits the work, a good shoulder second; heads of teams last.
		const float Worth=HandsFor(EWay(Root.Way),TradeOf(*Who),Who->CurrentMood(),false)+.1f*ArmsFor(TradeOf(*Who),false)-(Who->Leads() ? 5.f : 0.f)+10.f;
		if (Worth>BestWorth) { BestWorth=Worth; Best=Who; }
	}
	if (!Best) return Unwilling>0 ? FString::Printf(TEXT("Nobody will go: %d refuse, %d are hurt, tired or busy."),Unwilling,Unfit)
		: FString(TEXT("Nobody can be spared: everybody in the camp is hurt, tired, busy or already out."));

	FQRRootCrewSave Post;
	Post.Who=Best->DisplayName.ToString();
	Post.Site=Site.SiteId;
	Post.Hours=WayHours(float(FVector::Dist2D(Home,Site.GetActorLocation())));
	Root.Crew.Add(Post);
	const FString Job=AQRNPCColonist::RoleName(Best->Career.Specialty!=EQRNPCRole::Unassigned ? Best->Career.Specialty : Best->ColonistRole);
	Best->SetOut(Best->GetActorLocation()+(Site.GetActorLocation()-Home).GetSafeNormal2D()*EdgeCm,TEXT("Setting out for ")+Site.GetSiteName());
	bOutDone=true;
	return FString::Printf(TEXT("%s (%s) sets out for %s, about %s on foot."),*Post.Who,*Job.ToLower(),*Site.GetSiteName(),*HourWords(Post.Hours));
}

// ── What everybody reads ────────────────────────────────────────────────

void UQRStoryDirector::TellRoot(const AQRGameMode& Mode, FQRRootBoard& Out) const
{
	using namespace QRRootPlay;
	if (!RootPending()) return;
	const FQRRootSaveData& Root=Record.Root;
	const EWay Way=EWay(Root.Way);
	const bool bRuns=Root.Stage==uint8(EStage::Running);
	TArray<AQRRemnantSite*> Sites;
	SitesOf(GetWorld(),Sites);
	const FStand Stand=StandOf(Sites,Way,PeopleOf(this));
	Out.Stage=Root.Stage;
	Out.Way=Root.Way;
	Out.Need=uint8(bRuns ? Root.Need : Stand.Need);
	Out.Ready=uint8(FMath::Min(Stand.Ready,255));
	if (!bRuns) Out.Wait=RootWait(Mode);
	const FDepth Depth=DepthOf(GetWorld());
	Out.Shut.SetNum(int32(EWay::Count));
	for (int32 I=1; I<int32(EWay::Count); ++I) Out.Shut[I]=WhyShut(EWay(I),Depth);

	FRun Run=RunOf(Root);
	Run.TheirSites=Stand.Theirs;
	int32 Held=0, Kept=0;
	TArray<FString> Attacked, Loose;
	for (int32 I=0; I<Sites.Num() && I<MostNumbers; ++I)
	{
		const AQRRemnantSite& Site=*Sites[I];
		if (!IsKnown(Site)) continue;
		FQRRootRow& Row=Out.Sites.AddDefaulted_GetRef();
		Row.Number=uint8(I);
		Row.Name=Site.GetSiteName();
		if (!Lives(Site)) { Row.Words=TEXT("Its heart was cut out. It is out of this for good."); continue; }
		if (QRRemnant::Garrisoned(Site.GetHold()))
		{
			Row.Words=(Site.GetHolderName().IsEmpty() ? FString(TEXT("Another camp")) : Site.GetHolderName().Left(1).ToUpper()+Site.GetHolderName().Mid(1))
				+TEXT(" holds it. As long as they do, every other site is harder to hold.");
			continue;
		}
		if (!HasRelay(Site)) { Row.Words=TEXT("No relay of yours runs there."); continue; }

		const FPosted Posted=PostedAt(this,Root,Site.SiteId);
		const FQRRootSiteSave* Saved=Root.Sites.FindByPredicate([&Site](const FQRRootSiteSave& One) { return One.Site==Site.SiteId; });
		FString Why;
		const bool bIn=Real(Way) && Site.ReadyFor(Way,&Why);
		if (bRuns && bIn && Saved)
		{
			const bool bHeld=Holds([&]{ FSite Rule=RuleOf(*Saved); Rule.bIn=true; return Rule; }());
			if (bHeld) ++Held;
			else Loose.Add(Site.GetSiteName());
			// In steps of five, so that the page is not sent and drawn every second.
			Row.Words=bHeld ? FString::Printf(TEXT("Held %d %%."),FMath::Clamp(FMath::RoundToInt32(Saved->Grip*.2f)*5,5,100)) : FString(TEXT("It got away. Whoever stays there can take hold of it again."));
		}
		else Row.Words=!Real(Way) ? FString(TEXT("Your relay runs there.")) : bIn ? FString(TEXT("Ready.")) : Why;
		if (Site.GetParty()>0)
		{
			Attacked.Add(Site.GetSiteName());
			Row.Words+=FString::Printf(TEXT(" %d people of another camp are there to take it."),Site.GetParty());
		}
		if (!Posted.There.IsEmpty())
		{
			++Kept;
			Row.Words+=TEXT(" ")+Listed(Posted.There)+(Posted.There.Num()==1 ? TEXT(" keeps it") : TEXT(" keep it"))
				+(Posted.bAnyHurt ? TEXT(", not without wounds.") : TEXT("."));
			if (!bRuns && Real(Way))
			{
				FSite Rule;
				Rule.Hands=Posted.Hands;
				Rule.Arms=Posted.Arms;
				Rule.Help=HelpOf(Site,Way);
				const float Alone=Lasts(Run,Rule,0);
				Row.Words+=Alone>=Of(Way).Hours+1.f ? FString(TEXT(" They can hold it by themselves, if nobody comes for it."))
					: FString::Printf(TEXT(" By themselves they would hold it for about %s."),*HourWords(Alone));
			}
		}
		if (!Posted.Coming.IsEmpty())
			Row.Words+=TEXT(" ")+Listed(Posted.Coming)+(Posted.Coming.Num()==1 ? TEXT(" is") : TEXT(" are"))+TEXT(" on the way, there in about ")+HourWords(Posted.Soonest)+TEXT(".");
		if (Posted.There.IsEmpty() && Posted.Coming.IsEmpty()) Row.Words+=TEXT(" Nobody keeps it.");
		if (Posted.There.Num()+Posted.Coming.Num()<MostCrew) Row.Orders|=1;
		if (Posted.There.Num()+Posted.Coming.Num()>0) Row.Orders|=2;
	}

	if (bRuns)
	{
		Out.Status=(Root.Need>1 ? FString::Printf(TEXT("%d of the %d sites it takes are held."),Held,Root.Need)
			: Held>0 ? FString(TEXT("One site is held, and that is enough.")) : FString(TEXT("No site is held.")))
			+FString::Printf(TEXT(" %d of %s are done."),FMath::FloorToInt32(Root.Held),*HourWords(Of(Way).Hours));
		if (!Loose.IsEmpty()) Out.Status+=TEXT(" Got away: ")+Listed(Loose)+TEXT(".");
		if (!Attacked.IsEmpty()) Out.Status+=TEXT(" Others are at ")+Listed(Attacked)+TEXT(".");
		if (Loose.IsEmpty() && Attacked.IsEmpty()) Out.Status+=TEXT(" Stay with one, answer it when it pushes back, and keep others away.");
	}
	else if (Root.Stage==uint8(EStage::Spent))
		Out.Status=FString::Printf(TEXT("It went wrong. %s The sites rest for about %s more. After that it can be tried again, with new parts in the relays."),*Root.Why,*HourWords(Root.Wait));
	else if (!Real(Way))
		Out.Status=TEXT("First decide how to go about it: understand it, provoke it or quiet it. Each way has its price.");
	else if (Stand.Ready>=Stand.Need)
		Out.Status=!Out.Wait.IsEmpty() ? TEXT("All is ready, but ")+Out.Wait+TEXT(".")
			: FString(TEXT("All is ready. Stand in the middle of one of the ready sites and hold F to begin."))
				+(Kept<Stand.Need-1 ? TEXT(" Not every site has people to keep it yet: one that nobody keeps is gone in an hour or two.") : TEXT(""));
	else
	{
		Out.Status=Stand.Need==1 ? FString::Printf(TEXT("One site is enough. It needs a relay of yours, with %s fitted into it."),*PartWords(Way))
			: FString::Printf(TEXT("%d of %d sites are ready. Each needs a relay of yours, with %s fitted into it."),Stand.Ready,Stand.Need,*PartWords(Way));
		if (Stand.Known<Stand.Need) Out.Status+=FString::Printf(TEXT(" You know of only %d that still answer: look for more, or read what the garrisons write down."),Stand.Known);
		else if (Stand.Relays<Stand.Need) Out.Status+=FString::Printf(TEXT(" You have relays at %d."),Stand.Relays);
	}
}

// ── For play tests ──────────────────────────────────────────────────────

FString UQRStoryDirector::SkipToRoot(uint8 Number)
{
	using namespace QRStory;
	using namespace QRRootPlay;
	AQRGameMode* Mode=Game();
	if (!Mode || Mode->bCreativeMode || !Record.bJoined) return TEXT("Only in a running survival world");
	FQRRootSaveData& Root=Record.Root;
	if (Root.Stage==uint8(EStage::Running))
	{
		Root.Held=Of(EWay(Root.Way)).Hours-.3f;
		return TEXT("A few minutes are left");
	}
	const EWay Way=EWay(FMath::Clamp(int32(Number),1,3));
	for (int32 I=0; I<=Council; ++I)
		if (Playable(Table[I]) && !Mode->IsMissionComplete(FName(ANSI_TO_TCHAR(Table[I].Id)))) Finish(*Mode,I,true);
	Record.Ending=uint8(Ending::RootCause);
	Record.CommitDay=Record.DawnJudged=Mode->DayNumber;
	Record.bDawnHeld=false;
	Root=FQRRootSaveData();
	Root.Way=uint8(Way);
	if (Mode->ColonyState) Mode->ColonyState->SetEndingPath(EQREndingPath::RootCause);
	TArray<AQRRemnantSite*> Sites;
	SitesOf(GetWorld(),Sites);
	const FVector Middle=Mode->GetHostCharacter() ? Mode->GetHostCharacter()->GetActorLocation() : FVector::ZeroVector;
	Sites.Sort([&Middle](const AQRRemnantSite& A,const AQRRemnantSite& B)
		{ return FVector::DistSquared2D(A.GetActorLocation(),Middle)<FVector::DistSquared2D(B.GetActorLocation(),Middle); });
	int32 Ready=0;
	for (AQRRemnantSite* Site : Sites)
	{
		if (!Lives(*Site) || Ready>=MostSites) continue;
		Site->SetHold(QRRemnant::EHold::Claimed);
		Site->SetRootPart(Way);
		if (Site->ReadyFor(Way)) ++Ready;
	}
	return FString::Printf(TEXT("%s: %d sites ready"),*Say(Of(Way).Name),Ready);
}
