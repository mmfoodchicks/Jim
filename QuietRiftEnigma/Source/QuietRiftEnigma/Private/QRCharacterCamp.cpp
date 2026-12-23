#include "QRCharacter.h"
#include "QRBuildModeComponent.h"
#include "QRCraftingBench.h"
#include "QRFieldShelter.h"
#include "QRFramePiece.h"
#include "QRCampProgress.h"
#include "QRGameMode.h"
#include "QRPowerPiece.h"
#include "QRSicknessRules.h"
#include "QRSky.h"
#include "QRExposureComponent.h"
#include "QRWeaponComponent.h"
#include "QRSurvivalComponent.h"
#include "QRWeatherComponent.h"
#include "QRWorldEdge.h"
#include "QRWildlifeBase.h"
#include "QRWildlifeActor.h"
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
		Exposure->Feel(Bad,1.6f);   // said again every second
	}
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

void AQRCharacter::RestAtShelter(AQRFieldShelter* Shelter)
{
	auto* GM=GetWorld()->GetAuthGameMode<AQRGameMode>();
	const double Now=GetWorld()->GetTimeSeconds();
	if (!GM || !IsValid(Shelter) || !Survival || Survival->bIsDead || bHeldForWorldBuild ||
		Now<NextRest || GM->DayLengthRealSeconds<=0.f || GetDistanceTo(Shelter)>InteractDistance+180.f) return;

	const float Phase=GM->GetDayProgress();
	const bool bNight=Phase>=.5f;
	const bool bConfirmed=PendingRest.Get()==Shelter && Now<RestConfirmUntil && bConfirmedNight==bNight;
	PendingRest.Reset();
	if (GetNetMode()!=NM_Standalone)
	{
		NotifyHUD(FText::FromString(TEXT("Time skipping is only available in solo play.")));
		return;
	}
	if (Survival->HasInjury(EQRInjuryType::Bleeding) || Survival->IsLowOxygen())
	{
		NotifyHUD(FText::FromString(TEXT("Stop bleeding and restore oxygen before resting.")));
		return;
	}
	for (TActorIterator<AQRWildlifeBase> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead() && It->BehaviorRole==EQRWildlifeBehaviorRole::Predator &&
			It->GetDistanceTo(Shelter)<1200.f)
		{
			NotifyHUD(FText::FromString(TEXT("A predator is too close to camp.")));
			return;
		}
	}
	for (TActorIterator<AQRWildlifeActor> It(GetWorld()); It; ++It)
	{
		if (It->bIsPredator && !It->bIgnorePlayer && It->State!=EQRWildlifeState::Dead &&
			It->GetDistanceTo(Shelter)<1200.f)
		{
			NotifyHUD(FText::FromString(TEXT("A predator is too close to camp.")));
			return;
		}
	}
	const float Hours=static_cast<float>(QRFirstNight::SleepHours(Phase));
	if (Hours<.01f) return;
	auto Cost=QRFirstNight::Cost(Hours,GM->DayLengthRealSeconds,
		Survival->HungerDrainPerSecond,Survival->ThirstDrainPerSecond);
	// A poisoning goes on while you sleep, and takes water and strength with it.
	const auto Ill=Survival->SickToll(Hours,/*bAsleep*/ true);
	if (Ill.Health>0.f && Survival->Health-Ill.Health<QRSick::BedriddenHealth)
	{
		NotifyHUD(FText::FromString(TEXT("You're too ill to sleep through this. Take medicine first, or wait until the worst is over.")),EQRNote::Refused);
		return;
	}
	Cost.Food+=Ill.Food;
	Cost.Water+=Ill.Water;
	if (Survival->Hunger-Cost.Food<Survival->MaxHunger*Survival->StarvationThreshold ||
		Survival->Thirst-Cost.Water<Survival->MaxThirst*Survival->DehydrationThreshold)
	{
		NotifyHUD(FText::FromString(TEXT("Eat and drink first. Your supplies won't last through this rest.")));
		return;
	}
	if (!bConfirmed)
	{
		PendingRest=Shelter;
		RestConfirmUntil=Now+5.;
		bConfirmedNight=bNight;
		NotifyHUD(FText::FromString(FString::Printf(TEXT("%s %.1f h | Food -%.1f  Water -%.1f | F again to rest"),
			bNight ? TEXT("Until dawn") : TEXT("Nap"),Hours,Cost.Food,Cost.Water)));
		return;
	}

	NextRest=Now+2.;
	Survival->Hunger-=static_cast<float>(Cost.Food)-Ill.Food;    // Rest takes what the sickness costs
	Survival->Thirst-=static_cast<float>(Cost.Water)-Ill.Water;
	Survival->Rest(Hours);
	const float Weather=GM->Weather ? GM->Weather->GetTemperatureModifier() : 0.f;
	Survival->CoreTemperature=static_cast<float>(QRFirstNight::Adapt(Survival->CoreTemperature,
		QRFirstNight::Target(bNight,Weather,true,false),Cost.Seconds));
	RecordCampTask(TEXT("FIELD_SHELTER"));
	// Cross sunrise even when converting the remaining fraction to float rounded down.
	GM->AdvanceWorldTime(Hours+(bNight ? .001f : 0.f));
	NotifyHUD(FText::FromString(bNight ? TEXT("Daybreak. You rested under cover.") : TEXT("You rested under cover.")));
}
