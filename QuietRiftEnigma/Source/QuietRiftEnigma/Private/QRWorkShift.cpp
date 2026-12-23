// A colonist's working day: tiredness, rest, slow healing and mistakes.
// The numbers and the formulas are in QRWorkdayRules.h.
#include "QRNPCColonist.h"
#include "QRMissionDirector.h"
#include "QRCampLife.h"
#include "QRPeople.h"
#include "QRColonyActorIndex.h"
#include "QRCraftingBench.h"
#include "QRCraftingComponent.h"
#include "QRFarmPlotActor.h"
#include "QRFieldShelter.h"
#include "QRFramePiece.h"
#include "QRDefenceDirector.h"
#include "QRDefencePiece.h"
#include "QRGameMode.h"
#include "QRHomeRules.h"
#include "QRHaulerComponent.h"
#include "QRInventoryComponent.h"
#include "QRItemCatalog.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRNPCBrainComponent.h"
#include "QRPowerPiece.h"
#include "QRSurvivalComponent.h"
#include "QRWeatherComponent.h"
#include "QRWorkdayRules.h"
#include "QRWorkRules.h"
#include "QRWorldClock.h"
#include "Engine/World.h"
#include "EngineUtils.h"

static_assert(int32(EQRNPCRole::Gatherer)==QRWorkday::Job::Gatherer && int32(EQRNPCRole::Hauler)==QRWorkday::Job::Hauler &&
	int32(EQRNPCRole::Cook)==QRWorkday::Job::Cook && int32(EQRNPCRole::Builder)==QRWorkday::Job::Builder &&
	int32(EQRNPCRole::Miner)==QRWorkday::Job::Miner && int32(EQRNPCRole::Guard)==QRWorkday::Job::Guard &&
	int32(EQRNPCRole::Researcher)==QRWorkday::Job::Researcher && int32(EQRNPCRole::Medic)==QRWorkday::Job::Medic &&
	int32(EQRNPCRole::Scout)==QRWorkday::Job::Scout && int32(EQRNPCRole::Farmer)==QRWorkday::Job::Farmer &&
	int32(EQRNPCRole::Engineer)==QRWorkday::Job::Engineer && int32(EQRNPCRole::Leader)==QRWorkday::Job::Leader &&
	int32(EQRNPCRole::Hunter)==QRWorkday::Job::Hunter, "QRWorkday::Job must follow EQRNPCRole");

namespace QRShiftWork
{
	static float TraitOf(const AQRNPCColonist& Person,QRWorkday::Trait Which)
	{
		return QRWorkday::Read(Which,GetTypeHash(Person.DisplayName.ToString()));
	}
	static bool Festers(const UQRSurvivalComponent& Body)
	{
		return Body.HasInjury(EQRInjuryType::Bleeding) || Body.IsIll();
	}
	// The tool or weapon a worker carries now.
	static UQRItemInstance* ToolIn(const UQRInventoryComponent* Pack)
	{
		if (Pack)
			for (const auto& Item : Pack->Items)
				if (Item && Item->IsValid() && Item->Definition->MaxDurability>0.f && !Item->IsBroken()) return Item.Get();
		return nullptr;
	}
}

bool AQRNPCColonist::IsBusy() const
{
	if (bAtTask || HuntStep!=0 || IsOnTrip() || ColonistRole==EQRNPCRole::Guard || ColonistRole==EQRNPCRole::Scout) return true;
	const auto* Route=FindComponentByClass<UQRHaulerComponent>();
	return Route && Route->State!=EQRHaulerState::Idle;
}

float AQRNPCColonist::ShiftRate() const
{
	const auto* Life=UQRCampLife::Get(this);
	return QRWorkday::Efficiency(Career.Tiredness)*QRWorkday::PlacePace(QRWorkday::Place(WorkSpot))*
		(Survival ? Survival->GetWorkFactor() : 1.f)*(Life ? Life->ThirstPace() : 1.f);
}

int32 AQRNPCColonist::CampHeads(const UObject* WorldContext)
{
	int32 Count=0;
	for (const AQRNPCColonist* C : UQRColonyActorIndex::Colonists(WorldContext)) Count+=C && C->bRecruited && !C->IsColonistDead();
	return Count;
}

void AQRNPCColonist::SurveySpot()
{
	UWorld* World=GetWorld();
	const auto* GM=World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!GM) return;
	const FVector Here=GetActorLocation();
	bool bRoof=false, bWarm=false;
	FHitResult Above;
	if (World->LineTraceSingleByChannel(Above,Here,Here+FVector(0,0,330),ECC_Visibility,
		FCollisionQueryParams(SCENE_QUERY_STAT(QRWorkRoof),false,this)))
	{
		const auto* Piece=Cast<AQRFramePiece>(Above.GetActor());
		bRoof=Piece && Piece->ProvidesCover();
	}
	if (!bRoof)
		for (TActorIterator<AQRFieldShelter> It(World); It; ++It)
			if (!It->IsA<AQRBedroll>() && It->Covers(Here)) { bRoof=true; break; }
	for (AActor* Table : UQRColonyActorIndex::Benches(this))
	{
		const auto* Bench=Cast<AQRCraftingBench>(Table);
		if (!Bench || !Bench->HasOpenFire() || FVector::DistSquared(Here,Bench->GetActorLocation())>450.*450.) continue;
		bWarm=true;
		break;
	}
	const bool bFlame=bWarm;      // a fire is a light as well
	if (!bWarm) bWarm=AQRPowerPiece::HeaterNear(this,Here);

	const EQRWeatherEvent Sky=GM->Weather ? GM->Weather->ActiveWeatherEvent : EQRWeatherEvent::None;
	const float Heat=GM->Weather ? GM->Weather->GetTemperatureModifier() : 0.f;
	const bool bDark=GM->IsCurrentlyNight() || ((Sky==EQRWeatherEvent::DustStorm || Sky==EQRWeatherEvent::IceFog) &&
		GM->Weather->EventIntensity>.3f);
	const bool bStorm=Sky==EQRWeatherEvent::AcidRain || Sky==EQRWeatherEvent::DustStorm ||
		Sky==EQRWeatherEvent::VentEruption || Heat>1.f;
	bool bLamp=bFlame;
	if (bDark && !bLamp)
	{
		for (TActorIterator<AQRFramePiece> It(World); It; ++It)
			if (It->PlanId()==AQRFramePiece::LampId() && !It->LampOff() &&
				FVector::DistSquared(Here,It->GetActorLocation())<700.*700.) { bLamp=true; break; }
		if (const auto* Grid=UQRPowerGridSubsystem::Get(this); Grid && !bLamp)
			for (const auto& Entry : Grid->GetPieces())
				if (const AQRPowerPiece* Piece=Entry.Get(); Piece && Piece->bLive &&
					Piece->GetKind()==QRPower::Kind::Floodlight &&
					FVector::DistSquared(Here,Piece->GetActorLocation())<1500.*1500.) { bLamp=true; break; }
	}
	WorkSpot=uint8(QRWorkday::Judge(bDark,bLamp,bStorm,bRoof,Heat<-1.f,bWarm));
	const bool bBunk=Career.Bunk.IsValid() && Brain && FVector::Dist2D(Here,Brain->AssignedBed)<200.;
	const auto* Life=UQRCampLife::Get(this);
	RestSpot=uint8(bBunk || (Life && Life->InSickbed(*this)) ? QRWorkday::Rest::Bed : bRoof || bWarm ? QRWorkday::Rest::Shelter : QRWorkday::Rest::Ground);
}

void AQRNPCColonist::PassHours(float Hours,float Seconds,float Morale,float LeadPace)
{
	const auto* GM=GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!GM || !Brain || !Survival || Hours<=0.f) return;
	using namespace QRWorkday;
	const double Now=GM->GetTotalGameHours();
	const bool bLive=Seconds<=2.f;       // false on the step after a time skip
	ClearingUp=Now<ClearUpUntil;
	TickHuntTrip(Now);
	const double Clock=GetWorld()->GetTimeSeconds();
	if (!bAway && (Clock>=NextSurvey || !bLive))
	{
		NextSurvey=Clock+8.+GetUniqueID()%5;
		SurveySpot();
	}

	const bool bAsleep=bAway ? GM->IsCurrentlyNight() : Brain->State==EQRNPCBrainState::Sleep;
	const Phase Doing=bAsleep ? Phase::Sleep : bAway || Brain->State==EQRNPCBrainState::Work ? Phase::Work : Phase::Awake;
	// After a skip people have been to bed, wherever they stand now.
	const Rest Bed=bAway ? Rest::Ground : !bLive && Career.Bunk.IsValid() ? Rest::Bed : Rest(RestSpot);
	const bool bDesk=Leads() && Career.Duty!=EQRLeaderDuty::FieldWork;
	float Effort=bAway ? 1.f : Intensity(bDesk ? Job::Leader : int32(ColonistRole),bLive && !bDesk && !IsBusy());
	if (ColonistRole==EQRNPCRole::Guard)
		if (const auto* Defence=UQRDefenceDirector::Get(this))
			if (const auto* Post=Defence->PostOf(this); Post && Post->GetWatcher()==this) Effort*=QRDefence::WatchEffort;
	const QRTrait::FRow Like=QRPeople::Of(*this);
	const QRHome::Grade Home=QRHome::Grade(FMath::Min<uint8>(Career.HomeGrade,3));
	Effort*=Like.Tire;
	const float Stamina=QRShiftWork::TraitOf(*this,Trait::Stamina);
	float& Tired=Career.Tiredness;
	for (double T=Now-Hours; T<Now; T+=1.)      // one round, except after a skip
	{
		const float Step=float(FMath::Min(1.,Now-T));
		const Phase What=bLive ? Doing : PhaseAt(T);
		Tired=What==Phase::Sleep ? Recover(Tired,Step*Like.Rest*(Bed==Rest::Bed ? QRHome::Rest(Home) : 1.f),Bed,Stamina) : What==Phase::Work ? Tire(Tired,Step,Effort,Stamina) :
			Recover(Tired,Step,Rest::Awake,Stamina);
	}
	Career.bSpent=Spent(Career.bSpent,Tired);
	if (Career.MishapHour>=0.f && Now-Career.MishapHour>48.) { Career.MishapHour=-1.f; Career.LastMishap.Reset(); }

	const bool bInBed=Bed==Rest::Bed && (bAsleep || !bLive);
	const auto* Life=UQRCampLife::Get(this);
	const float PerDay=MendPerDay(bInBed)*(!bInBed ? 1.f : Life && Life->InSickbed(*this) ? QRFever::BedHeals : QRHome::Heal(Home));
	Survival->HealthRegenPerSecond=PerDay/FMath::Max(GM->DayLengthRealSeconds,1.f);
	// The body's own tick knows nothing of skipped hours.
	if (!bLive && !Survival->bIsDead && !QRShiftWork::Festers(*Survival)) Survival->ApplyHealing(PerDay*Hours/24.f);

	if (!bLive || bAway || ClearingUp || !CanWorkJob() || Brain->State!=EQRNPCBrainState::Work || !IsBusy()) return;
	const float PerMinute=SlipsPerMinute(QRWork::Level(TradeXP()),Stress(Morale,Tired),
		CrossRole(Matches(),FitsDepartment() || QRPeople::Knows(*this,ColonistRole)),Place(WorkSpot),LeaderSlips(LeadPace))*Like.Slips;
	if (FMath::FRand()>=SlipChance(PerMinute,Seconds)) return;
	const auto* Pack=FindComponentByClass<UQRInventoryComponent>();
	const auto* Bench=Station.Get();
	const float Roll=FMath::FRand();
	const Slip What=SlipFor(int32(ColonistRole),Bench && Bench->Crafting && Bench->Crafting->IsCrafting(),
		QRShiftWork::ToolIn(Pack)!=nullptr,Pack && !Pack->Items.IsEmpty(),Roll);
	if (What!=Slip::None) HaveMishap(uint8(What),FMath::FRand());
}

void AQRNPCColonist::HaveMishap(uint8 Kind,float Roll)
{
	using namespace QRWorkday;
	auto* Pack=FindComponentByClass<UQRInventoryComponent>();
	const Slip What=Slip(Kind);
	if (What==Slip::Craft)
	{
		auto* Bench=Station.Get();
		auto* Craft=Bench ? Bench->Crafting.Get() : nullptr;
		const FQRRecipeTableRow* Row=Craft && Craft->IsCrafting() ? Craft->GetRecipe(Craft->CurrentRecipeId) : nullptr;
		if (!Row) return;
		// The craft starts over. One more of its first material is lost if
		// there is one; with nothing left to spoil only the time is.
		FString Lost=TEXT("the time already spent on it");
		for (const FQRRecipeIngredient& Part : Row->GetIngredients())
		{
			if (Part.bIsReusable || Part.ItemId.IsNone()) continue;
			FQRRecipeIngredient One=Part;
			One.Quantity=1;
			FText Why;
			if (Craft->TryConsumeItems({One},Why,Pack)) Lost=TEXT("one ")+FQRItemCatalog::DisplayNameOf(Part.ItemId).ToString();
			break;
		}
		Craft->CurrentTaskTimeRemaining=Craft->CurrentTaskTotalTime;
		const FName Made=Row->OutputItemId;
		NoteMishap(FString::Printf(TEXT("spoiled a batch of %s and started over, losing %s"),
			*FQRItemCatalog::DisplayNameOf(Made).ToString(),*Lost),true);
		return;
	}
	if (What==Slip::Tool)
	{
		UQRItemInstance* Tool=QRShiftWork::ToolIn(Pack);
		if (!Tool) return;
		Tool->ApplyDurabilityDamage(Tool->Definition->MaxDurability*ToolKnock);
		Pack->OnInventoryChanged.Broadcast();
		NoteMishap(FString::Printf(TEXT("knocked the %s against a rock, it needs mending soon"),
			*FQRItemCatalog::DisplayNameOf(Tool->Definition->ItemId).ToString()),false);
		return;
	}
	if (What==Slip::Bed)
	{
		AQRFarmPlotActor* Trodden=nullptr;
		for (TActorIterator<AQRFarmPlotActor> It(GetWorld()); It; ++It)
			if (!It->PlantedSeedId.IsNone() && !It->bHarvestable && It->GrowthProgressHours>2.f && GetDistanceTo(*It)<600.f &&
				(!Trodden || GetDistanceTo(*It)<GetDistanceTo(Trodden))) Trodden=*It;
		if (!Trodden) return;
		const float Lost=FMath::Min(TrampledHours,Trodden->GrowthProgressHours);
		Trodden->GrowthProgressHours-=Lost;
		Trodden->ForceNetUpdate();
		NoteMishap(FString::Printf(TEXT("trod on a bed of %s, %d hours of growth lost"),
			*FQRItemCatalog::DisplayNameOf(Trodden->CurrentYieldItemId).ToString(),FMath::RoundToInt(Lost)),true);
		return;
	}
	if (What==Slip::Load)
	{
		if (!Pack || Pack->Items.IsEmpty()) return;
		const auto Things=FQRItemCatalog::DisplayNameOf(Pack->Items[0]->Definition->ItemId).ToString();
		if (auto* Route=FindComponentByClass<UQRHaulerComponent>()) Route->DropCargo();
		NoteMishap(FString::Printf(TEXT("dropped a load of %s, it lies where it fell"),*Things),false);
		return;
	}
	if (What==Slip::Setback)
	{
		const auto* GM=GetWorld()->GetAuthGameMode<AQRGameMode>();
		ClearUpUntil=(GM ? GM->GetTotalGameHours() : 0.)+SetbackHours;
		ClearingUp=true;
		NoteMishap(ColonistRole==EQRNPCRole::Researcher ? TEXT("mixed up two samples, an hour to sort them") :
			ColonistRole==EQRNPCRole::Medic ? TEXT("spilled a tray of clean dressings, an hour to boil them") :
			TEXT("made a mess of the job, an hour to clear it up"),false);
		return;
	}
	// A slip never takes anybody below a quarter of their health.
	const float Hurt=FMath::Min(WoundHealth(Roll),Survival->Health-WoundFloor);
	if (Hurt<1.f) return;
	Survival->ApplyDamage(Hurt);
	UQRMissionDirector::NoteHurt(this);
	NoteMishap(FString::Printf(TEXT("got hurt at work, %d health lost; a medic can see to it"),FMath::CeilToInt(Hurt)),true);
}

void AQRNPCColonist::NoteMishap(const FString& What,bool bTellCamp)
{
	const auto* GM=GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!GM || What.IsEmpty()) return;
	const float Hour=QRWorldClock::HourOfDay(GM->GetDayProgress());
	Career.MishapHour=float(GM->GetTotalGameHours());
	Career.LastMishap=FString::Printf(TEXT("Day %d, %02d:%02d   %s"),GM->DayNumber,FMath::FloorToInt(Hour),
		FMath::Clamp(FMath::FloorToInt(FMath::Frac(Hour)*60.f),0,59),*What);
	if (bTellCamp) GM->BroadcastColonyAlert(FText::FromString(DisplayName.ToString()+TEXT(" ")+What+TEXT(".")));
}

FString AQRNPCColonist::ShiftLine() const
{
	static const TCHAR* const Words[]={TEXT("Rested"),TEXT("Tired"),TEXT("Very tired"),TEXT("Worn out, resting")};
	FString Line=FString::Printf(TEXT("%s    /    Strength %d%%"),Words[QRWorkday::Band(Career.Tiredness,Career.bSpent)],
		100-FMath::RoundToInt(FMath::Clamp(Career.Tiredness,0.f,100.f)));
	if (!Career.LastMishap.IsEmpty()) Line+=TEXT("\nLast mishap    ")+Career.LastMishap;
	return Line;
}
