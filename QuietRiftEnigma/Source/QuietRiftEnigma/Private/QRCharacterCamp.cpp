#include "QRCharacter.h"
#include "QRBuildModeComponent.h"
#include "QRColonyBoardComponent.h"
#include "QRCraftingBench.h"
#include "QRDefenceDirector.h"
#include "QRFieldShelter.h"
#include "QRFramePiece.h"
#include "QRCampProgress.h"
#include "QRGameMode.h"
#include "QRLandDangers.h"
#include "QRNightDirector.h"
#include "QRLastNightRules.h"
#include "QRStoryDirector.h"
#include "QRPowerPiece.h"
#include "QRSicknessRules.h"
#include "QRSky.h"
#include "QRExposureComponent.h"
#include "QRWeaponComponent.h"
#include "QRSurvivalComponent.h"
#include "QRWeatherComponent.h"
#include "QRWorldEdge.h"
#include "QRWildlifeBase.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

void AQRCharacter::RecordCampTask(FName Task)
{
	if (auto* GM=GetWorld()->GetAuthGameMode<AQRGameMode>(); GM && !GM->bCreativeMode)
		GM->CompleteMission(Task);
}

void AQRCharacter::TickFirstNight(float DeltaSeconds)
{
	if (bHeldForWorldBuild || !Survival || Survival->bIsDead || !IsPlayerControlled()) return;
	ExposureElapsed+=DeltaSeconds;
	if (ExposureElapsed<1.f) return;
	const float Elapsed=ExposureElapsed;
	ExposureElapsed=0.f;
	auto* GM=GetWorld()->GetAuthGameMode<AQRGameMode>();
	if (!GM || GM->bCreativeMode || GM->DayLengthRealSeconds<=0.f) return;

	const FVector Here=GetActorLocation();
	bool bCover=false, bFire=false;
	FHitResult Ceiling;
	if (GetWorld()->LineTraceSingleByChannel(Ceiling,Here,Here+FVector(0,0,330),ECC_Visibility,
		FCollisionQueryParams(SCENE_QUERY_STAT(QRCabinCover),false,this)))
	{
		const auto* Roof=Cast<AQRFramePiece>(Ceiling.GetActor());
		bCover=Roof && Roof->ProvidesCover();
		if (bCover) GM->CompleteMission(TEXT("FIELD_SHELTER"));
	}
	for (TActorIterator<AQRFieldShelter> It(GetWorld()); It; ++It)
	{
		if (It->IsA<AQRBedroll>() || !It->Covers(Here)) continue;
		bCover=true;
		GM->CompleteMission(TEXT("FIELD_SHELTER"));
		break;
	}
	for (TActorIterator<AQRCraftingBench> It(GetWorld()); It; ++It)
	{
		if (!It->HasOpenFire() || FVector::DistSquared(Here,It->GetActorLocation())>450.*450.) continue;
		bFire=true;
		if (It->StationPieceId==UQRBuildModeComponent::CookfireId())
		{
			GM->CompleteMission(TEXT("FIELD_FIRE"));
			break;
		}
	}
	// A powered heater warms the room as a fire does.
	if (!bFire && AQRPowerPiece::HeaterNear(this,Here)) bFire=true;

	// The weather, by what is overhead: any roof will do, a wreck's too.
	const float Overhead=bCover ? 1.f : QRSky::Cover(GetWorld(),Here,this);
	bCover=Overhead>=1.f;
	float Strength=0.f;
	const QRWeather::ESky Sky=QRSky::Now(this,Strength);
	const QRWeather::FBody Out=QRWeather::On(Sky,Strength,Overhead,
		Sky==QRWeather::ESky::VentEruption ? QRSky::Vents(GetWorld(),Here) : 0.f);
	if (Exposure && Out.Harms())
	{
		FQRDangers Bad;
		Bad.Air=Out.Air;
		Bad.Taint=Out.Taint;
		Exposure->Feel(Bad,1.6f,Sky==QRWeather::ESky::VentEruption ? QRAir::EFrom::Vents : QRAir::EFrom::Dust);   // said again every second
	}
	// Cold and bad air of the land itself. A fire keeps the cold off, a roof
	// half of it; neither helps against the air in a sinkhole.
	FQRDangers Ground=UQRLandDangers::At(GetWorld(),Here);
	Ground.Cold*=bFire ? 0.f : bCover ? .5f : 1.f;
	if (Exposure && Ground.Any()) Exposure->Feel(Ground,1.6f,QRAir::EFrom::Room);
	if (Out.Thirst>1.f)
		Survival->Thirst=FMath::Max(0.f,Survival->Thirst-(Out.Thirst-1.f)*Survival->ThirstDrainPerSecond*Elapsed);
	// The belt at the rim blows its dust into everything too.
	if (Weapon) Weapon->AirFoulingMult=FMath::Max(QRWeather::Fouling(Sky,Strength,Overhead),
		QRWeather::Fouling(QRWeather::ESky::DustStorm,QRWorldEdge::Dust(this,Here),Overhead));

	const float Before=Survival->CoreTemperature;
	const double Target=QRFirstNight::Target(GM->GetDayProgress()>=.5f,Out.Shift,bCover,bFire,
		Exposure && Exposure->HasWarmClothes());
	Survival->CoreTemperature=static_cast<float>(QRFirstNight::Adapt(Before,Target,Elapsed));
	if (Before>=35.5f && Survival->CoreTemperature<35.5f)
		NotifyHUD(FText::FromString(TEXT("Getting cold. Stand near a fire or get under a roof.")));
	if (Before<=38.5f && Survival->CoreTemperature>38.5f)
		NotifyHUD(FText::FromString(TEXT("Overheating. Get under a roof, out of the sun.")));

	if (!GM->IsMissionComplete(TEXT("FIELD_FIRST_NIGHT")) && GM->DayNumber>1 &&
		GM->IsMissionComplete(TEXT("FIELD_STONE_PICK")) && GM->IsMissionComplete(TEXT("FIELD_FIRST_LOG")) &&
		QRFirstNight::Next(QRFirstNight::Read(*GM))==QRFirstNight::Task::Done)
	{
		GM->CompleteMission(TEXT("FIELD_FIRST_NIGHT"));
		NotifyHUD(FText::FromString(TEXT("First Night complete. Your camp is ready.")));
	}
}

FString AQRCharacter::WhyNotRest(const AQRFieldShelter* Shelter, FNightCost& Out) const
{
	Out=FNightCost();
	const auto* GM=GetWorld()->GetAuthGameMode<AQRGameMode>();
	if (!GM || !Survival) return TEXT("Not now.");
	const bool bAsleep=Shelter!=nullptr;
	const float Phase=GM->GetDayProgress();
	Out.bNight=Phase>=.5f;
	Out.Hours=static_cast<float>(QRFirstNight::SleepHours(Phase));
	if (Survival->HasInjury(EQRInjuryType::Bleeding) || Survival->IsLowOxygen())
		return bAsleep ? TEXT("Stop bleeding and restore oxygen before resting.") : TEXT("Stop bleeding and get your breath back first.");
	// Hours do not pass over a raid that is at the camp.
	const FVector Spot=bAsleep ? Shelter->GetActorLocation() : GetActorLocation();
	if (const auto* Watch=UQRDefenceDirector::Get(this); Watch && Watch->NearestRaider(Spot,15000.f))
		return TEXT("Raiders are close. Nobody sleeps now.");
	if (SecondsSinceFight()<=0.) return TEXT("Something is after you. Nobody sleeps now.");
	if (UQRStoryDirector::NobodySleeps(this)) return UTF8_TO_TCHAR(QRLastNight::Sleepless);
	for (TActorIterator<AQRWildlifeBase> It(GetWorld()); bAsleep && It; ++It)
	{
		if (!It->IsDead() && It->BehaviorRole==EQRWildlifeBehaviorRole::Predator && It->GetDistanceTo(Shelter)<1200.f)
			return TEXT("A predator is too close to camp.");
	}
	const auto Cost=QRFirstNight::Cost(Out.Hours,GM->DayLengthRealSeconds,
		Survival->HungerDrainPerSecond,Survival->ThirstDrainPerSecond);
	// A poisoning goes on meanwhile, and takes water and strength with it.
	const auto Ill=Survival->SickToll(Out.Hours,bAsleep);
	if (Ill.Health>0.f && Survival->Health-Ill.Health<QRSick::BedriddenHealth)
		return bAsleep ? TEXT("You're too ill to sleep through this. Take medicine first, or wait until the worst is over.")
			: TEXT("You're too ill to let the hours go by. Take medicine first, or wait until the worst is over.");
	Out.Seconds=Cost.Seconds;
	Out.IllFood=Ill.Food;
	Out.IllWater=Ill.Water;
	Out.Food=static_cast<float>(Cost.Food)+Ill.Food;
	Out.Water=static_cast<float>(Cost.Water)+Ill.Water;
	if (Survival->Hunger-Out.Food<Survival->MaxHunger*Survival->StarvationThreshold ||
		Survival->Thirst-Out.Water<Survival->MaxThirst*Survival->DehydrationThreshold)
		return bAsleep ? TEXT("Eat and drink first. Your supplies won't last through this rest.")
			: TEXT("Eat and drink first. You would not last until they get up.");
	return FString();
}

void AQRCharacter::SpendRest(const FNightCost& Cost, bool bAsleep)
{
	const auto* GM=GetWorld()->GetAuthGameMode<AQRGameMode>();
	if (!GM || !Survival || Cost.Hours<=0.f) return;
	NextRest=GetWorld()->GetTimeSeconds()+2.;
	Survival->Hunger=FMath::Max(0.f,Survival->Hunger-(Cost.Food-Cost.IllFood));    // what a sickness takes,
	Survival->Thirst=FMath::Max(0.f,Survival->Thirst-(Cost.Water-Cost.IllWater));  // Rest and PassHours take
	if (!bAsleep)
	{
		// Up all night: tired as after any other hours, but never on their knees from it.
		const float Least=FMath::Min(Survival->Fatigue,Survival->MaxFatigue*.15f);
		Survival->Fatigue=FMath::Max(Least,Survival->Fatigue-Survival->FatigueDrainPerSecond*static_cast<float>(Cost.Seconds));
		Survival->PassHours(Cost.Hours,/*bAsleep*/ false);
		return;
	}
	Survival->Rest(Cost.Hours);
	const float Weather=GM->Weather ? GM->Weather->GetTemperatureModifier() : 0.f;
	Survival->CoreTemperature=static_cast<float>(QRFirstNight::Adapt(Survival->CoreTemperature,
		QRFirstNight::Target(Cost.bNight,Weather,true,false),Cost.Seconds));
	RecordCampTask(TEXT("FIELD_SHELTER"));
}

void AQRCharacter::RestAtShelter(AQRFieldShelter* Shelter)
{
	auto* GM=GetWorld()->GetAuthGameMode<AQRGameMode>();
	const double Now=GetWorld()->GetTimeSeconds();
	if (!GM || !IsValid(Shelter) || !Survival || Survival->bIsDead || bHeldForWorldBuild ||
		Now<NextRest || GM->DayLengthRealSeconds<=0.f || GetDistanceTo(Shelter)>InteractDistance+180.f) return;
	const bool bAlone=GetNetMode()==NM_Standalone;
	auto* Night=bAlone ? nullptr : UQRNightDirector::Get(this);
	if (bLiesDown)
	{
		if (Night) Night->Answer(this,false);
		return;
	}

	FNightCost Cost;
	const FString Why=WhyNotRest(Shelter,Cost);
	const bool bConfirmed=PendingRest.Get()==Shelter && Now<RestConfirmUntil && bConfirmedNight==Cost.bNight;
	PendingRest.Reset();
	if (!Why.IsEmpty())
	{
		NotifyHUD(FText::FromString(Why),EQRNote::Refused);
		return;
	}
	if (Cost.Hours<.01f) return;
	if (!bConfirmed)
	{
		PendingRest=Shelter;
		RestConfirmUntil=Now+5.;
		bConfirmedNight=Cost.bNight;
		NotifyHUD(FText::FromString(FString::Printf(TEXT("%s %.1f h | Food -%.1f  Water -%.1f | F again to %s"),
			Cost.bNight ? TEXT("Until dawn") : TEXT("Nap"),Cost.Hours,Cost.Food,Cost.Water,
			bAlone ? TEXT("rest") : TEXT("lie down"))));
		return;
	}

	NextRest=Now+(bAlone ? 2. : .5);
	if (!bAlone)
	{
		// Time is the same for everybody: the others are asked first.
		if (Night) Night->LieDown(this,Shelter);
		return;
	}
	SpendRest(Cost,/*bAsleep*/ true);
	// Cross sunrise even when converting the remaining fraction to float rounded down.
	GM->AdvanceWorldTime(Cost.Hours+(Cost.bNight ? .001f : 0.f));
	NotifyHUD(FText::FromString(Cost.bNight ? TEXT("Daybreak. You rested under cover.") : TEXT("You rested under cover.")));
}

void AQRCharacter::OnNightKeyPressed()
{
	const auto* Board=UQRColonyBoardComponent::Get(this);
	if (!Board || Board->Night.IsEmpty() || AreControlsLocked()) return;
	Server_AnswerNight(!bLiesDown && !bAgreesToNight);
}

// Says yes or no, not "the other one": sent twice it changes nothing, so it needs no number.
void AQRCharacter::Server_AnswerNight_Implementation(bool bYes)
{
	if (auto* Night=UQRNightDirector::Get(this)) Night->Answer(this,bYes);
}

void AQRCharacter::SetNightPart(bool bLies, bool bAgrees)
{
	bAgreesToNight=bAgrees;
	if (bLiesDown==bLies) return;
	bLiesDown=bLies;
	OnRep_LiesDown();
}

// No lying-down animation yet: the standing body is laid on its back. The
// owner does not see it, their eyes go down instead (SettleEyes).
void AQRCharacter::OnRep_LiesDown()
{
	USkeletalMeshComponent* Body=GetMesh();
	if (!Body) return;
	FVector At=MeshBaseRelLocation;
	FRotator Turn=MeshBaseRelRotation;
	if (bLiesDown)
	{
		At=FVector(90.0,0.0,MeshBaseRelLocation.Z+14.0);
		Turn=(FRotator(90.0,0.0,0.0).Quaternion()*MeshBaseRelRotation.Quaternion()).Rotator();
	}
	CacheInitialMeshOffset(At,Turn);   // or the smoothing of remote players stands it up again
	if (Survival && Survival->bIsDead) return;   // a ragdoll; Revive sets the body up
	Body->SetRelativeLocationAndRotation(At,Turn);
}

void AQRCharacter::SettleEyes(float DeltaSeconds)
{
	const auto* Rest=GetClass()->GetDefaultObject<AQRCharacter>();
	if (!FirstPersonCamera || !Rest || !Rest->FirstPersonCamera) return;
	const FVector Up=Rest->FirstPersonCamera->GetRelativeLocation();
	const FVector Goal=bLiesDown ? FVector(-60.0,0.0,-55.0) : Up;
	const FVector Eyes=FirstPersonCamera->GetRelativeLocation();
	if (Eyes.Equals(Goal,.01)) return;
	FirstPersonCamera->SetRelativeLocation(Eyes.Equals(Goal,.5) ? Goal : FMath::VInterpTo(Eyes,Goal,DeltaSeconds,5.f));
}
