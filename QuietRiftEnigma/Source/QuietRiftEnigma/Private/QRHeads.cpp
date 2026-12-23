#include "QRNPCColonist.h"
#include "QRCampCount.h"
#include "QRCampFood.h"
#include "QRColonyActorIndex.h"
#include "QRCraftingBench.h"
#include "QRDepotActor.h"
#include "QRFarmPlotActor.h"
#include "QRFramePiece.h"
#include "QRGameMode.h"
#include "QRHeadRules.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMissionDirector.h"
#include "QRNPCBrainComponent.h"
#include "QRPenDirector.h"
#include "QRWorkdayRules.h"
#include "EngineUtils.h"

// What heads of department do between two requests: whoever stands idle gets
// work that is short. The numbers are in QRHeadRules.h. Server only.
namespace QRHeadWork
{
	// A job a head may give somebody. Guard, scout and hunter are not among
	// them: sending people into danger is a player's word.
	struct FNeed
	{
		EQRNPCRole Job=EQRNPCRole::Unassigned;
		float Need=0.f;
		FString Why;
		int32 Hands=0;
	};
	struct FHeadNotes
	{
		TWeakObjectPtr<const UWorld> World;
		double Seen=0., NextLook=0., NextMove=0.;
		TMap<EQRNPCRole,double> Barren;      // people stand idle there although it is short, until this hour
	};
	static FHeadNotes& Of(const UWorld* World,double Now)
	{
		static FHeadNotes Kept;
		if (Kept.World.Get()!=World || Now<Kept.Seen) { Kept=FHeadNotes(); Kept.World=World; }
		Kept.Seen=Now;
		return Kept;
	}

	static const TCHAR* Goods(QRDepot::Kind Kind)
	{
		static const TCHAR* const Words[]={TEXT("goods"),TEXT("timber"),TEXT("sticks and fiber"),TEXT("stone"),TEXT("scrap"),
			TEXT("ore"),TEXT("food"),TEXT("arms"),TEXT("medicine"),TEXT("samples")};
		static_assert(UE_ARRAY_COUNT(Words)==QRDepot::KindCount);
		return Words[int32(Kind)];
	}

	static TArray<FNeed> Needs(UWorld* World,const AQRGameMode& GM,const TArray<AQRNPCColonist*>& Crew)
	{
		const QRCampCount::FGoods Have=QRCampCount::Goods(World);
		const TArray<AQRDepotActor*> Depots=UQRColonyActorIndex::Depots(World);
		TArray<FNeed> Out;
		const auto Add=[&](EQRNPCRole Job,float Need,FString&& Why)
		{
			if (Need<=0.f) return;
			FNeed& Entry=Out.AddDefaulted_GetRef();
			Entry.Job=Job;
			Entry.Need=Need;
			Entry.Why=MoveTemp(Why);
			for (const AQRNPCColonist* C : Crew) Entry.Hands+=!C->Leads() && C->ColonistRole==Job;
		};
		struct FBrought { QRDepot::Kind Kind; int32 Most; };
		const auto Stock=[&](EQRNPCRole Job,std::initializer_list<FBrought> Kinds)
		{
			float Worst=0.f;
			FString Why;
			for (const auto& [Kind,Most] : Kinds)
			{
				const int32 Asked=QRStock::OfStore(Kind)<0 ? QRStock::NoWish : QRCampCount::Wish(World,QRStock::Good(QRStock::OfStore(Kind)));
				const int32 Want=QRStock::Want(Asked,FMath::Min(Most,QRDepot::Target(Kind,Crew.Num()))), Got=Have.All[int32(Kind)];
				if (Got>=Want) continue;
				const float Short=QRHead::Stock(QRDepot::Deficit(Want,Got));
				if (Short<=Worst) continue;
				Worst=Short;
				Why=FString::Printf(TEXT("We have %d %s and want %d."),Got,Goods(Kind),Want);
			}
			Add(Job,Worst,MoveTemp(Why));
		};
		if (!Depots.IsEmpty())
		{
			Stock(EQRNPCRole::Gatherer,{{QRDepot::Kind::Timber,QRHead::Logs},{QRDepot::Kind::Fiber,QRHead::Fiber}});
			if (QRCampCount::Wish(World,QRStock::Good::Ore)>0)
				Stock(EQRNPCRole::Miner,{{QRDepot::Kind::Stone,QRHead::Stone},{QRDepot::Kind::Scrap,QRHead::Scrap},{QRDepot::Kind::Ore,0}});
			else Stock(EQRNPCRole::Miner,{{QRDepot::Kind::Stone,QRHead::Stone},{QRDepot::Kind::Scrap,QRHead::Scrap}});

			const int32 Benches=QRCampCount::Waiting(World,std::string_view());
			int32 Strays=0;
			for (const int32 Units : Have.Stray) Strays+=Units;
			Add(EQRNPCRole::Hauler,QRHead::Waiting(Benches+Strays/20,.4f),Benches>0 ?
				FString::Printf(TEXT("%d bench%s for goods."),Benches,Benches==1 ? TEXT(" waits") : TEXT("es wait")) :
				FString::Printf(TEXT("%d goods lie in the wrong store."),Strays));

			// Raw food and a fire, but few meals.
			bool bFire=false;
			for (AActor* Table : UQRColonyActorIndex::Benches(World))
				if (const auto* Bench=Cast<AQRCraftingBench>(Table)) bFire|=Bench->CrewRole()==EQRNPCRole::Cook;
			int32 Raw=0, Dishes=0, RawMeat=0;
			for (const AQRDepotActor* Depot : Depots)
				if (Depot && Depot->Storage)
					for (const auto& Item : Depot->Storage->Items)
					{
						if (!Item || !Item->IsValid() || Item->Definition->Category!=EQRItemCategory::Food ||
							!QRCampFood::Usable(Item->SpoilProgress)) continue;
						const FQRFoodStats& Facts=Item->Definition->FoodStats;
						const int32 Each=QRWorkday::Rations(Facts.CaloriesRaw,Facts.CaloriesCooked);
						(Each>=2 ? Dishes : Raw)+=Each*Item->Quantity;
						if (const FString Id=Item->Definition->ItemId.ToString(); Id.Contains(TEXT("MEAT")) && !Id.Contains(TEXT("COOKED"))) RawMeat+=Item->Quantity;
					}
			// Nobody is sent hunting unless the player has asked for meat.
			if (const int32 Meat=QRCampCount::Wish(World,QRStock::Good::Meat); Meat>RawMeat)
				Add(EQRNPCRole::Hunter,QRHead::Stock(QRDepot::Deficit(Meat,RawMeat)),FString::Printf(TEXT("We have %d raw meat and want %d."),RawMeat,Meat));
			const int32 Meals=QRStock::Want(QRCampCount::Wish(World,QRStock::Good::Meals),
				QRWorkday::MealTarget(Crew.Num(),GM.FoodRationPerColonistPerDay));
			if (bFire && Raw>=4 && Dishes<Meals)
				Add(EQRNPCRole::Cook,QRHead::Stock(QRDepot::Deficit(Meals,Dishes)),FString::Printf(TEXT("There is raw food and only %d meals."),Dishes));
		}

		int32 Beds=0;
		for (TActorIterator<AQRFarmPlotActor> It(World); It; ++It) Beds+=It->bHarvestable || It->PlantedSeedId.IsNone();
		const UQRPenDirector* Yards=UQRPenDirector::Get(World);
		const int32 Chores=Yards ? Yards->ChoresWaiting() : 0;
		Add(EQRNPCRole::Farmer,QRHead::Waiting(Beds+2*Chores,.25f),Chores>0 ?
			FString::Printf(TEXT("%d job%s at the pens."),Chores,Chores==1 ? TEXT(" waits") : TEXT("s wait")) :
			FString::Printf(TEXT("%d bed%s for a farmer."),Beds,Beds==1 ? TEXT(" waits") : TEXT("s wait")));

		int32 Open=0, Worn=0;
		for (TActorIterator<AQRFramePiece> It(World); It; ++It)
			if (!It->IsTerminal()) { Open+=It->Unfinished(); Worn+=It->NeedsRepair(); }
		Add(EQRNPCRole::Builder,QRHead::Waiting(Open,.25f),FString::Printf(TEXT("%d wall%s to be finished."),Open,Open==1 ? TEXT(" waits") : TEXT("s wait")));
		Add(EQRNPCRole::Engineer,QRHead::Waiting(Worn,.25f),FString::Printf(TEXT("%d wall%s mending."),Worn,Worn==1 ? TEXT(" needs") : TEXT("s need")));

		// The hurt do not wait until a shift is over.
		int32 Hurt=0;
		for (const AQRNPCColonist* C : Crew) Hurt+=QRCampCount::IsWounded(*C);
		Add(EQRNPCRole::Medic,Hurt>0 ? FMath::Min(3.f,QRHead::Urgent+.5f*float(Hurt-1)) : 0.f,
			FString::Printf(TEXT("%d of us %s hurt."),Hurt,Hurt==1 ? TEXT("is") : TEXT("are")));

		for (AActor* Table : UQRColonyActorIndex::Benches(World))
			if (const auto* Bench=Cast<AQRCraftingBench>(Table); Bench && Bench->IsResearchBench() && !Bench->ResearchProjectId.IsNone())
			{
				Add(EQRNPCRole::Researcher,QRHead::Waiting(1,0.f),TEXT("Nobody works on the research."));
				break;
			}
		return Out;
	}
}

void AQRNPCColonist::PlaceIdleHands(UWorld* World,const TArray<AQRNPCColonist*>& Crew,
	const TMap<EQRNPCRole,AQRNPCColonist*>& Heads,const TArray<AQRNPCColonist*>& AtDesks,float Hours)
{
	using namespace QRHeadWork;
	const auto* GM=World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!GM || GM->bCreativeMode || !GM->MissionDirector) return;
	const auto AtWork=[](const AQRNPCColonist& C)
	{
		return !C.Leads() && C.CanWorkJob() && !C.Career.bSpent && C.Brain->State==EQRNPCBrainState::Work;
	};
	for (AQRNPCColonist* C : Crew) if (AtWork(*C)) C->IdleHours=QRHead::Idle(C->IdleHours,Hours,!C->IsBusy());

	const double Now=GM->GetTotalGameHours();
	FHeadNotes& Notes=Of(World,Now);
	if (AtDesks.IsEmpty() || Now<Notes.NextLook) return;
	Notes.NextLook=Now+QRHead::LookHours;

	const TArray<FNeed> Jobs=Needs(World,*GM,Crew);
	// No axe, no trees in reach, no room: another pair of hands would stand there too.
	for (const FNeed& Each : Jobs)
		if (Each.Need>=QRHead::WorthMoving)
			for (const AQRNPCColonist* C : Crew)
				if (C->ColonistRole==Each.Job && C->IdleHours>=QRHead::IdleHours) Notes.Barren.Add(Each.Job,Now+QRHead::BarrenHours);
	if (Now<Notes.NextMove) return;
	// A head with a request out has something else to ask for.
	TArray<const AQRNPCColonist*> Free;
	for (const AQRNPCColonist* Head : AtDesks)
		if (!GM->MissionDirector->HasRequestOut(Department(Head->ColonistRole))) Free.Add(Head);

	AQRNPCColonist* Who=nullptr;
	const AQRNPCColonist* Speaker=nullptr;
	const FNeed* Where=nullptr;
	bool bHome=false;
	float Best=0.f;
	for (AQRNPCColonist* C : Crew)
	{
		if (!AtWork(*C) || C->Career.bJobFixed || C->GaveNotice() || C->IsHunting() ||
			C->ColonistRole==EQRNPCRole::Guard || C->ColonistRole==EQRNPCRole::Scout) continue;
		const double Away=C->Career.PlacedHour>0. ? Now-C->Career.PlacedHour : 0.;
		const bool bIdle=C->ColonistRole==EQRNPCRole::Unassigned ||
			(C->IdleHours>=QRHead::IdleHours && (C->Career.PlacedHour<=0. || Away>=QRHead::StayHours));
		const EQRNPCRole Team=Department(C->ColonistRole);
		const AQRNPCColonist* Boss=nullptr;
		for (const AQRNPCColonist* Head : Free)
			if (QRHead::MaySend(Department(Head->ColonistRole)==Team,Heads.Contains(Team))) { Boss=Head; break; }
		if (!Boss) continue;
		for (const FNeed& Each : Jobs)
		{
			if (Each.Job==C->ColonistRole) continue;
			const bool bOwn=Each.Job==C->Career.Specialty;
			const bool bReturns=bOwn && C->Career.PlacedHour>0. && QRHead::GoesHome(Each.Need,Each.Hands,Away);
			// Nor back to the trade they have just stood idle in.
			if (Notes.Barren.FindRef(Each.Job)>Now || (!bReturns && !bIdle)) continue;
			const float Worth=QRHead::Worth(Each.Need,Each.Hands,bOwn);
			if (Worth<QRHead::WorthMoving || Worth<=Best) continue;
			Best=Worth;
			Who=C;
			Where=&Each;
			Speaker=Boss;
			bHome=bOwn;
		}
	}
	if (!Who || !Where || !Speaker) return;
	Notes.NextMove=Now+QRHead::PauseHours;
	const FString Before=RoleName(Who->ColonistRole);
	Who->SetJob(Where->Job);
	Who->IdleHours=0.f;
	Who->Career.PlacedHour=bHome ? 0. : FMath::Max(Now,.01);
	Who->ForceNetUpdate();
	GM->MissionDirector->TellAll(FText::FromString(FString::Printf(TEXT("%s lead: %s %s as %s. %s"),
		*RoleName(Department(Speaker->ColonistRole)),*Who->DisplayName.ToString(),
		bHome ? TEXT("goes back to work") : TEXT("stood idle and now works"),*RoleName(Where->Job),*Where->Why)));
	UE_LOG(LogTemp,Log,TEXT("[QR Colony] %s moved from %s to %s, need %.1f with %d at it"),
		*Who->DisplayName.ToString(),*Before,*RoleName(Where->Job),Where->Need,Where->Hands);
}
