// The hunter. Weapons, odds and hours are in QRHuntRules.h.
//
// With game near the camp the hunt is real: the animal is followed, shot with
// rounds from the stores and cut up where it falls. With none about, the
// hunter walks out of the camp for some hours and the trip is worked out on
// the way back, like a scout's. The meat, the weapon and what is left of the
// rounds go to a depot with the ordinary delivery run (UQRHaulerComponent).
#include "QRMedicRules.h"
#include "QRNPCColonist.h"
#include "QRMissionDirector.h"
#include "QRCampCount.h"
#include "QRCampFood.h"
#include "QRCarcassBody.h"
#include "QRColonyActorIndex.h"
#include "QRDepotActor.h"
#include "QRGameMode.h"
#include "QRGameplayTags.h"
#include "QRHaulerComponent.h"
#include "QRHuntRules.h"
#include "QRInventoryComponent.h"
#include "QRItemCatalog.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMapWords.h"
#include "QRMountHusbandryComponent.h"
#include "QRNPCBrainComponent.h"
#include "QRRaidPartyAI.h"
#include "QRSurvivalComponent.h"
#include "QRUISound.h"
#include "QRWeaponComponent.h"
#include "QRWeatherComponent.h"
#include "QRWildlifeAIController.h"
#include "QRWildlifeBase.h"
#include "QRWorkdayRules.h"
#include "QRWorkRules.h"
#include "QRWorldItem.h"
#include "Wildlife/QRWildlife_ColonyDog.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UObject/Package.h"

namespace QRHuntWork
{
	enum EStep : uint8 { None, Arm, Stalk, Dress, Leave, Out };

	// Distances and waits of the hunt you can watch. All ours.
	constexpr double StoreRangeCm=8000.;    // as UQRHaulerComponent::SearchRadiusCm
	constexpr double GameRangeCm=14000.;    // from home, for the start of a hunt
	constexpr double LeashCm=25000.;        // and for its end
	constexpr double ReachCm=350.;
	constexpr double ChaseSeconds=150., WalkSeconds=60., DressSeconds=90., CutSeconds=2.;
	constexpr float  FullPackKg=28.f;       // no more cuts beyond this load

	// What one shot is, read from the weapon's own setup.
	struct FShot { FName Round; float Damage=0.f; float NoiseCm=1000.f; bool bGun=false; };
	static FShot ShotOf(FName WeaponId)
	{
		static TMap<FName,FShot> Known;
		if (const FShot* Have=Known.Find(WeaponId)) return *Have;
		FShot Made;
		if (auto* Bench=NewObject<UQRWeaponComponent>(GetTransientPackage()))
		{
			Bench->ConfigureForWeaponId(WeaponId);
			Made.Round=Bench->AmmoItemId;
			Made.Damage=Bench->BaseDamage;
			Made.bGun=UQRWeaponComponent::IsFirearmId(WeaponId);
			if (Made.bGun) Made.NoiseCm=Bench->GetNoiseRadiusMeters()*100.f;
		}
		Known.Add(WeaponId,Made);
		return Made;
	}
	static const QRHunt::FArm* ArmOf(FName WeaponId)
	{
		const FString Id=WeaponId.ToString().ToUpper();
		return Id.StartsWith(TEXT("WPN_")) ? QRHunt::ArmFor(std::string_view(TCHAR_TO_UTF8(*Id))) : nullptr;
	}
	static UQRItemInstance* Sound(const UQRInventoryComponent* Inv,FName Id)
	{
		if (Inv)
			for (const auto& Item : Inv->Items)
				if (Item && Item->IsValid() && Item->Definition->ItemId==Id && !Item->IsBroken()) return Item.Get();
		return nullptr;
	}
	static UQRItemInstance* WeaponIn(const UQRInventoryComponent* Pack)
	{
		if (Pack)
			for (const auto& Item : Pack->Items)
				if (Item && Item->IsValid() && ArmOf(Item->Definition->ItemId)) return Item.Get();
		return nullptr;
	}
	static TArray<AQRDepotActor*> StoresNear(const AQRNPCColonist& Person)
	{
		TArray<AQRDepotActor*> Near;
		for (AQRDepotActor* Depot : UQRColonyActorIndex::Depots(&Person))
			if (Depot && Depot->Storage && Person.Brain &&
				FVector::DistSquared(Depot->GetActorLocation(),Person.Brain->HomePosition)<StoreRangeCm*StoreRangeCm) Near.Add(Depot);
		return Near;
	}
	// Rounds lie where the porters put them, not always beside the weapon.
	static int32 RoundsInCamp(const AQRNPCColonist& Person,FName Round)
	{
		int32 Sum=0;
		for (const AQRDepotActor* Depot : StoresNear(Person)) Sum+=Depot->Storage->CountItem(Round);
		return Sum;
	}
	static QRHunt::FHunter HunterOf(const AQRNPCColonist& Person)
	{
		const uint32 Name=GetTypeHash(Person.DisplayName.ToString());
		QRHunt::FHunter Out;
		Out.Perception=QRWorkday::Read(QRWorkday::Trait::Perception,Name);
		Out.Dexterity=QRWorkday::Read(QRWorkday::Trait::Dexterity,Name);
		Out.Skill=QRWork::Level(Person.TradeXP());
		return Out;
	}
	static bool RaidersAbout(UWorld* World)
	{
		for (TActorIterator<AQRNPCActor> It(World); It; ++It)
			// The guards of a foreign post stay where they are.
			if (const auto* Raider=It->FindComponentByClass<UQRRaidPartyAI>();
				Raider && Raider->IsRaiding() && !(It->Survival && It->Survival->bIsDead)) return true;
		return false;
	}
	// Meat, hide or bone into the pack; what finds no room lies beside them.
	static int32 Put(AQRNPCColonist& Person,UQRInventoryComponent* Pack,FName Id,int32 Count)
	{
		const UQRItemDefinition* Def=Count>0 && Pack ? UQRItemDefinition::FindById(Id) : nullptr;
		if (!Def) return 0;
		int32 Left=Count;
		Pack->TryAddByDefinition(Def,Count,Left);
		if (Left>0)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (auto* Drop=Person.GetWorld()->SpawnActor<AQRWorldItem>(Person.GetActorLocation(),FRotator::ZeroRotator,Params))
				Drop->InitializeFrom(Def,Left);
		}
		return Count-Left;
	}
	static bool IsMeat(const FString& Id) { return Id.StartsWith(TEXT("FOD_")) && Id.Contains(TEXT("MEAT")) && !Id.Contains(TEXT("COOKED")); }
	static bool IsHide(const FString& Id) { return Id.Contains(TEXT("HIDE")); }

	// Why this hunter stays in the camp now; null = nothing in the way.
	static const TCHAR* StaysFor(const AQRNPCColonist& Person,const AQRGameMode& GM)
	{
		if (Person.RefusesTrip()) return TEXT("Will not go out there today");
		if (Person.Survival->GetHealthPercent()<.6f || !Person.Survival->ActiveInjuries.IsEmpty())
			return TEXT("Has to mend before the next hunt");
		if (Person.Career.Tiredness>=QRHunt::TiredAt) return TEXT("Too tired to hunt today");
		if (!QRHunt::LightEnough(GM.GetDayProgress())) return TEXT("Hunts leave in the morning");
		if (GM.Weather && GM.Weather->KeepsPeopleIn()) return TEXT("Nobody hunts in this weather");
		int32 Meat=0, Hides=0;
		for (const AQRDepotActor* Depot : StoresNear(Person))
			for (const auto& Item : Depot->Storage->Items)
			{
				if (!Item || !Item->IsValid()) continue;
				const FString Id=Item->Definition->ItemId.ToString();
				if (IsHide(Id)) Hides+=Item->Quantity;
				else if (IsMeat(Id) && QRCampFood::Usable(Item->SpoilProgress)) Meat+=Item->Quantity;
			}
		if (!QRHunt::Wanted(Meat,Hides,AQRNPCColonist::CampHeads(&Person),QRCampCount::Wish(&Person,QRStock::Good::Meat),
			QRCampCount::Wish(&Person,QRStock::Good::Hides),Person.TeamFocus)) return TEXT("Meat and hides enough in store");
		if (RaidersAbout(Person.GetWorld())) return TEXT("Nobody leaves while there are raiders about");
		return nullptr;
	}
	static FString AwayLine(double NowHour,double BackHour)
	{
		return FString(TEXT("Out hunting, back "))+UTF8_TO_TCHAR(QRMap::BackWhen(NowHour,BackHour).c_str());
	}
}

void AQRNPCColonist::TickHunterJob()
{
	using namespace QRHuntWork;
	UWorld* World=GetWorld();
	const auto* GM=World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	const auto* Pack=FindComponentByClass<UQRInventoryComponent>();
	if (!GM || !Pack || !Brain || !Survival) return;
	const double Clock=World->GetTimeSeconds();
	if (HuntStep==Stalk) { StalkGame(); return; }
	if (HuntStep==Dress) { DressGame(); return; }
	if (HuntStep==Arm)
	{
		const AActor* Store=HuntSite.Get();
		if (Store && GetDistanceTo(Store)>ReachCm && Clock-HuntSince<WalkSeconds) return;
		if (Store && TakeHuntKit()) FindGame();
		else EndHunt(FString());         // somebody else took it: look again
		return;
	}
	// The last catch, and the weapon with it, is on its way to the stores.
	if (HuntStep!=None || !Pack->Items.IsEmpty()) return;
	WorkBlocker=NAME_None;
	if (GM->GetTotalGameHours()<RestedAtHour)
	{
		if (WorkReport.IsEmpty()) WorkReport=TEXT("Resting after the hunt");
		return;
	}
	if (const TCHAR* Why=StaysFor(*this,*GM)) { WorkReport=Why; return; }

	int32 BestFit=0;
	bool bNoRounds=false;
	for (AQRDepotActor* Depot : StoresNear(*this))
		for (const auto& Item : Depot->Storage->Items)
		{
			if (!Item || !Item->IsValid() || Item->IsBroken()) continue;
			const FName Id=Item->Definition->ItemId;
			const QRHunt::FArm* Weapon=ArmOf(Id);
			if (!Weapon || Weapon->Fit<=BestFit) continue;
			if (QRHunt::NeedsRounds(*Weapon) && RoundsInCamp(*this,ShotOf(Id).Round)<QRHunt::LeastRounds)
			{
				bNoRounds=true;
				continue;
			}
			BestFit=Weapon->Fit;
			HuntSite=Depot;
			HuntWeapon=Id;
		}
	if (!BestFit)
	{
		WorkBlocker=bNoRounds ? FName(TEXT("Rounds")) : FName(TEXT("Weapon"));
		WorkReport=Guidance(WorkBlocker);
		return;
	}
	HuntStep=Arm;
	HuntSince=Clock;
	Brain->AssignedWorkPost=HuntSite->GetActorLocation();
	Brain->CurrentTarget=Brain->AssignedWorkPost;
	WorkReport=TEXT("Fetching the ")+FQRItemCatalog::DisplayNameOf(HuntWeapon).ToString();
}

bool AQRNPCColonist::TakeHuntKit()
{
	using namespace QRHuntWork;
	const auto* Store=Cast<AQRDepotActor>(HuntSite.Get());
	auto* From=Store ? Store->Storage.Get() : nullptr;
	auto* Pack=FindComponentByClass<UQRInventoryComponent>();
	const QRHunt::FArm* Weapon=ArmOf(HuntWeapon);
	UQRItemInstance* Item=Sound(From,HuntWeapon);
	if (!Pack || !Weapon || !Item || From->TransferStackTo(Pack,Item,1)<1) return false;
	PackDressing();
	HuntShots=0;
	if (!QRHunt::NeedsRounds(*Weapon)) return true;
	const FName Round=ShotOf(HuntWeapon).Round;
	TArray<UQRInventoryComponent*> Shelves={From};
	for (const AQRDepotActor* Depot : StoresNear(*this)) Shelves.AddUnique(Depot->Storage);
	int32 Took=0;
	for (UQRInventoryComponent* Shelf : Shelves)
		while (Took<Weapon->Carry)
		{
			UQRItemInstance* Stack=Sound(Shelf,Round);
			const int32 Moved=Stack ? Shelf->TransferStackTo(Pack,Stack,Weapon->Carry-Took) : 0;
			if (Moved<1) break;
			Took+=Moved;
		}
	return Took>=QRHunt::LeastRounds;
}

void AQRNPCColonist::FindGame()
{
	using namespace QRHuntWork;
	UWorld* World=GetWorld();
	const auto* Pack=FindComponentByClass<UQRInventoryComponent>();
	const UQRItemInstance* Weapon=WeaponIn(Pack);
	const FShot Shot=Weapon ? ShotOf(Weapon->Definition->ItemId) : FShot();
	const int32 Shots=Weapon && Shot.Round.IsNone() ? 4 : Weapon ? Pack->CountItem(Shot.Round) : 0;
	AQRWildlifeBase* Best=nullptr;
	for (TActorIterator<AQRWildlifeBase> It(World); It; ++It)
	{
		// Grown grazers and runners only, nobody's animal, and nothing the
		// rounds in the pack would only make angry.
		if (It->IsDead() || It->bJuvenile || It->IsHidden() || It->BehaviorRole!=EQRWildlifeBehaviorRole::Prey ||
			It->IsA<AQRWildlife_ColonyDog>() || It->CurrentHealth>.5f*Shot.Damage*float(Shots) ||
			FVector::DistSquared(It->GetActorLocation(),Brain->HomePosition)>GameRangeCm*GameRangeCm) continue;
		const auto* Care=It->FindComponentByClass<UQRMountHusbandryComponent>();
		if (Care && Care->IsKept()) continue;
		if (!Best || GetDistanceTo(*It)<GetDistanceTo(Best)) Best=*It;
	}
	HuntSince=World->GetTimeSeconds();
	if (Best)
	{
		HuntStep=Stalk;
		HuntSite=Best;
		NextShotAt=HuntSince+1.;
		WorkReport=TEXT("After a ")+Best->SpeciesDisplayName.ToString();
		return;
	}
	// No game about: out into the wild for some hours.
	const float Way=FMath::FRandRange(0.f,2.f*PI);
	SetOut(Brain->HomePosition+FVector(FMath::Cos(Way),FMath::Sin(Way),0.f)*4000.f,TEXT("Going out to hunt"));
	HuntStep=Leave;
}

void AQRNPCColonist::StalkGame()
{
	using namespace QRHuntWork;
	UWorld* World=GetWorld();
	auto* Pack=FindComponentByClass<UQRInventoryComponent>();
	UQRItemInstance* Weapon=WeaponIn(Pack);
	const QRHunt::FArm* Kind=Weapon ? ArmOf(Weapon->Definition->ItemId) : nullptr;
	if (!Kind) { EndHunt(TEXT("The weapon broke, no hunt")); return; }
	const FShot Shot=ShotOf(Weapon->Definition->ItemId);
	const double Clock=World->GetTimeSeconds();
	auto* Animal=Cast<AQRWildlifeBase>(HuntSite.Get());
	if (!Animal || Animal->IsDead() || Clock-HuntSince>ChaseSeconds ||
		FVector::DistSquared(Animal->GetActorLocation(),Brain->HomePosition)>LeashCm*LeashCm)
	{
		EndHunt(TEXT("The game got away"));
		return;
	}
	const bool bRounds=QRHunt::NeedsRounds(*Kind);
	const int32 Left=bRounds ? Pack->CountItem(Shot.Round) : 1;
	if (Left<1 || Weapon->IsBroken()) { EndHunt(TEXT("The game got away, nothing left to shoot with")); return; }

	const FVector Here=GetActorLocation(), There=Animal->GetActorLocation();
	bool bClear=FVector::DistSquared(Here,There)<double(Kind->RangeCm)*Kind->RangeCm;
	if (bClear)
	{
		FHitResult Hit;
		bClear=!World->LineTraceSingleByChannel(Hit,Here+FVector(0,0,60),There,ECC_Visibility,
			FCollisionQueryParams(SCENE_QUERY_STAT(QRHuntAim),false,this)) || Hit.GetActor()==Animal;
	}
	Brain->AssignedWorkPost=bClear ? Here : There;
	Brain->CurrentTarget=Brain->AssignedWorkPost;
	bAtTask=bClear;
	if (!bClear) return;
	SetActorRotation(FRotator(0.,(There-Here).Rotation().Yaw,0.));
	if (Clock<NextShotAt) return;

	const QRHunt::FHunter Hunter=HunterOf(*this);
	const bool bHit=FMath::FRand()>=QRHunt::Miss(Hunter,Kind->Gear);
	if (bRounds)
	{
		const int32 Fired=FMath::Min(Left,FMath::FRand()<QRHunt::Waste(Hunter.Skill) ? 2 : 1);
		// An arrow in the animal is often good for another shot.
		const int32 Back=bHit && !Shot.bGun && FMath::FRand()<QRHunt::ArrowBack ? 1 : 0;
		if (Fired>Back) Pack->TryRemoveItem(Shot.Round,Fired-Back);
		HuntShots+=Fired;
	}
	Weapon->ApplyDurabilityDamage(1.f);
	Pack->OnInventoryChanged.Broadcast();
	NextShotAt=Clock+Kind->Pause;
	Multicast_HuntShot(Shot.bGun);
	if (bHit) Animal->TakeDamage_Wildlife(Shot.Damage*QRHunt::Aim(Hunter),this);
	AQRWildlifeAIController::ReportDisturbance(World,this,Here,Shot.NoiseCm,false);
	if (!Animal->IsDead()) return;
	if (HuntShots<=2) UQRMissionDirector::Note(this,"CleanKills");
	UQRMissionDirector::NoteFarWork(*this);

	HuntStep=Dress;
	HuntSince=Clock;
	NextShotAt=Clock+CutSeconds;
	for (TActorIterator<AQRCarcassBody> It(World); It; ++It)
		if (FVector::DistSquared(It->GetActorLocation(),There)<400.*400. && It->CanBeHarvested()) { HuntSite=*It; break; }
}

void AQRNPCColonist::DressGame()
{
	using namespace QRHuntWork;
	UWorld* World=GetWorld();
	auto* Pack=FindComponentByClass<UQRInventoryComponent>();
	AActor* Kill=HuntSite.Get();
	const double Clock=World->GetTimeSeconds();
	const bool bInTime=Clock-HuntSince<DressSeconds;
	if (!Kill || FVector::Dist2D(GetActorLocation(),Kill->GetActorLocation())>=ReachCm)
	{
		if (!Kill || !bInTime) { EndHunt(TEXT("A kill, but no way to reach it")); return; }
		Brain->AssignedWorkPost=Kill->GetActorLocation();
		Brain->CurrentTarget=Brain->AssignedWorkPost;
		WorkReport=TEXT("Walking to the kill");
		return;
	}
	bAtTask=true;
	Brain->AssignedWorkPost=GetActorLocation();
	Brain->CurrentTarget=Brain->AssignedWorkPost;
	if (Clock<NextShotAt) return;
	NextShotAt=Clock+CutSeconds;
	const QRHunt::FHunter Hunter=HunterOf(*this);
	if (auto* Body=Cast<AQRCarcassBody>(Kill))
	{
		if (Body->CanBeHarvested() && Pack->GetCurrentWeightKg()<FullPackKg && bInTime)
		{
			WorkReport=TEXT("Cutting up the kill");
			const UQRItemInstance* Weapon=WeaponIn(Pack);
			const QRHunt::FArm* Kind=Weapon ? ArmOf(Weapon->Definition->ItemId) : nullptr;
			const float Share=QRHunt::MeatShare(Hunter.Skill,Kind ? Kind->Overkill : 0.f);
			for (const FQRHarvestYield& Cut : Body->Harvest(FGameplayTag(QRGameplayTags::Tool_Knife)))
			{
				const FString Id=Cut.ItemId.ToString();
				// A poor hand tears the hide and leaves meat on the bone.
				const int32 Good=IsHide(Id) ? (FMath::FRand()<QRHunt::Hide(Hunter) ? Cut.MinQuantity : 0) :
					IsMeat(Id) ? QRHunt::Units(Share*float(Cut.MinQuantity),FMath::FRand()) : Cut.MinQuantity;
				Put(*this,Pack,Cut.ItemId,Good);
			}
			return;
		}
	}
	else
	{
		// Small game spills what it gives on the ground.
		for (TActorIterator<AQRWorldItem> It(World); It; ++It)
		{
			const FString Id=It->ItemId.ToString();
			if (It->Quantity<1 || It->bHasInstanceState ||
				FVector::Dist2D(It->GetActorLocation(),Kill->GetActorLocation())>250. ||
				!(IsMeat(Id) || IsHide(Id) || Id.Contains(TEXT("BONE")) || Id.Contains(TEXT("SINEW")))) continue;
			Put(*this,Pack,It->ItemId,It->Quantity);
			It->Destroy();
		}
	}
	CreditTask(EQRNPCRole::Hunter,TEXT("Kill"));
	EndHunt(TEXT("A kill, bringing it to the stores"));
}

void AQRNPCColonist::TickHuntTrip(double NowHour)
{
	using namespace QRHuntWork;
	if (HuntStep==None && Career.HuntBackHour>0. && !bAway)
	{
		// Out when the game was saved: still out.
		HuntStep=Out;
		SetAway(true,AwayLine(NowHour,Career.HuntBackHour));
	}
	if (HuntStep==Leave && (ColonistRole!=EQRNPCRole::Hunter || Brain->IsFollowing() || Brain->IsHolding() || RaidersAbout(GetWorld())))
	{
		// Not out of the camp yet, and needed here.
		CallHomeFromHunt();
		return;
	}
	if (HuntStep==Leave && HasLeftCamp())
	{
		HuntStep=Out;
		Career.HuntHours=QRHunt::TripHours(FMath::FRand());
		Career.HuntBackHour=NowHour+Career.HuntHours;
		SetAway(true,AwayLine(NowHour,Career.HuntBackHour));
	}
	if (HuntStep==Out && NowHour>=Career.HuntBackHour) ComeHomeFromHunt();
}

void AQRNPCColonist::ComeHomeFromHunt()
{
	using namespace QRHuntWork;
	auto* Pack=FindComponentByClass<UQRInventoryComponent>();
	UQRItemInstance* Weapon=WeaponIn(Pack);
	const QRHunt::FArm* Kind=Weapon ? ArmOf(Weapon->Definition->ItemId) : nullptr;
	const FShot Shot=Kind ? ShotOf(Weapon->Definition->ItemId) : FShot();
	const float HoursOut=Career.HuntHours;
	Career.HuntBackHour=0.;
	Career.HuntHours=0.f;
	QRHunt::FHaul Got;
	if (Kind)
		Got=QRHunt::Trip(HunterOf(*this),*Kind,QRHunt::NeedsRounds(*Kind) ? Pack->CountItem(Shot.Round) : 0,HoursOut,1.f,
			[]() { return FMath::FRand(); });
	FString Report=Got.bKill ? FString::Printf(TEXT("Back from the hunt with %d kg of meat"),Got.Meat) :
		FString(Got.bSeen ? TEXT("Back from the hunt, the game got away") : TEXT("Back from the hunt, no game seen"));
	SetAway(false,Report);
	EndHunt(Report);
	if (Kind)
	{
		const int32 Back=Got.bKill && !Shot.bGun && Got.Rounds>0 && FMath::FRand()<QRHunt::ArrowBack ? 1 : 0;
		if (Got.Rounds>Back) Pack->TryRemoveItem(Shot.Round,FMath::Min(Got.Rounds-Back,Pack->CountItem(Shot.Round)));
		if (Got.bSeen) Weapon->ApplyDurabilityDamage(FMath::Max(1.f,float(Got.Rounds)));
		Pack->OnInventoryChanged.Broadcast();
	}
	Put(*this,Pack,TEXT("FOD_RAW_MEAT"),Got.Meat);
	Put(*this,Pack,TEXT("MAT_RAW_HIDE"),Got.Hides);
	Put(*this,Pack,TEXT("MAT_BONE_MEDIUM"),Got.Bones);
	Put(*this,Pack,TEXT("MAT_SINEW_STRAND"),Got.Sinew);
	if (Got.bKill) CreditTask(EQRNPCRole::Hunter,TEXT("Kill"));
	const bool bBoundUp=Got.Wound>=1.f && UseDressing();
	const float Hurt=Survival ? FMath::Min(QRMedic::WoundLeft(Got.Wound,bBoundUp),Survival->Health-QRWorkday::WoundFloor) : 0.f;
	if (Hurt>=1.f)
	{
		Survival->ApplyDamage(Hurt);
		UQRMissionDirector::NoteHurt(this);
		NoteMishap(FString::Printf(TEXT("came back hurt from the hunt, %d health lost%s; a medic can see to it"),FMath::CeilToInt(Hurt),
			bBoundUp ? TEXT(", the wound dressed out there") : TEXT("")),true);
	}
}

void AQRNPCColonist::CallHomeFromHunt()
{
	if (!HasAuthority() || (!IsHunting() && Career.HuntBackHour<=0.)) return;
	Career.HuntBackHour=0.;
	Career.HuntHours=0.f;
	if (IsOnTrip()) SetAway(false);
	EndHunt(FString());
}

void AQRNPCColonist::EndHunt(const FString& Report)
{
	if (!HasAuthority() || HuntStep==QRHuntWork::None) return;
	HuntStep=QRHuntWork::None;
	HuntSite.Reset();
	HuntWeapon=NAME_None;
	SetActorTickInterval(5.f);       // back to a working day's beat
	const auto* GM=GetWorld()->GetAuthGameMode<AQRGameMode>();
	// An empty report = called off, no rest needed before the next one.
	if (GM && !Report.IsEmpty()) RestedAtHour=GM->GetTotalGameHours()+QRHunt::RestHours;
	WorkReport=Report;
	RefreshWorkPost();
}

void AQRNPCColonist::Multicast_HuntShot_Implementation(bool bGun)
{
	if (Brain) Brain->FlashAttack();
	if (bGun) QRUISound::PlayWeaponFire(this,GetActorLocation(),.8f);
}
