#include "QRExposureComponent.h"
#include "QRCharacter.h"
#include "QRCraftingBench.h"
#include "QRHazardRules.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRPowerPiece.h"
#include "QRSurvivalComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace QRExposure
{
	constexpr double WarnAgainSeconds = 40.0;
	constexpr double FireCm = 450.0;   // as for the warmth of the camp fire

	static UQRItemInstance* Worn(const AQRCharacter* Me, EQRArmourSlot Where, const TCHAR* Id)
	{
		UQRItemInstance* Item = Me && Me->Inventory ? Me->Inventory->GetEquippedArmour(Where) : nullptr;
		return Item && Item->IsValid() && !Item->IsBroken() && Item->Definition->ItemId == FName(Id) ? Item : nullptr;
	}
}

UQRExposureComponent::UQRExposureComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickInterval = 0.25f;
}

void UQRExposureComponent::Feel(const FQRDangers& What, float Seconds, QRAir::EFrom From)
{
	const UWorld* World = GetWorld();
	if (!World || !GetOwner() || !GetOwner()->HasAuthority() || !What.Any()) return;
	const double Time = World->GetTimeSeconds();
	const float Said[4] = {What.Air, What.Taint, What.Cold, What.Rad};
	for (int32 I = 0; I < 4; ++I)
	{
		if (Said[I] <= 0.0f || (Until[I] > Time && Said[I] < Strength[I])) continue;
		Strength[I] = Said[I];
		Until[I] = Time + Seconds;
		if (I == 0) AirFrom = From;
	}
	if (!IsComponentTickEnabled()) SetComponentTickEnabled(true);
}

FQRDangers UQRExposureComponent::Now() const
{
	FQRDangers Out;
	const UWorld* World = GetWorld();
	if (!World) return Out;
	const double Time = World->GetTimeSeconds();
	if (Until[0] > Time) Out.Air = Strength[0];
	if (Until[1] > Time) Out.Taint = Strength[1];
	if (Until[2] > Time) Out.Cold = Strength[2];
	if (Until[3] > Time) Out.Rad = Strength[3];
	return Out;
}

QRHazard::FGear UQRExposureComponent::Gear(bool bAskForWarmth) const
{
	using namespace QRExposure;
	QRHazard::FGear Out;
	const AQRCharacter* Me = Cast<AQRCharacter>(GetOwner());
	if (!Me) return Out;
	Out.bMask = Worn(Me, EQRArmourSlot::Helm, TEXT("EQP_RESPIRATOR")) != nullptr;
	Out.bSuit = Worn(Me, EQRArmourSlot::Chest, TEXT("EQP_SEALED_SUIT")) != nullptr;
	if (!bAskForWarmth) return Out;
	Out.bWarm = HasWarmClothes() || AQRPowerPiece::HeaterNear(Me, Me->GetActorLocation());
	for (TActorIterator<AQRCraftingBench> It(Me->GetWorld()); It && !Out.bWarm; ++It)
		Out.bWarm = It->HasOpenFire()
			&& FVector::DistSquared(It->GetActorLocation(), Me->GetActorLocation()) < FMath::Square(FireCm);
	return Out;
}

bool UQRExposureComponent::HasWarmClothes() const
{
	return QRExposure::Worn(Cast<AQRCharacter>(GetOwner()), EQRArmourSlot::Legs, TEXT("EQP_THERMAL_UNDERLAYER")) != nullptr;
}

float UQRExposureComponent::AirDrain() const
{
	const float Bad = Now().Air;
	return Bad > 0.0f ? Bad * QRHazard::FoulAir * QRHazard::Breath(Gear(false)) : 0.0f;
}

void UQRExposureComponent::Warn(int32 Kind, const TCHAR* Text)
{
	const double Time = GetWorld()->GetTimeSeconds();
	if (Time - Warned[Kind] < QRExposure::WarnAgainSeconds) return;
	Warned[Kind] = Time;
	if (AQRCharacter* Me = Cast<AQRCharacter>(GetOwner())) Me->NotifyHUD(FText::FromString(Text), EQRNote::Refused);
}

void UQRExposureComponent::WearFilter(float Seconds)
{
	AQRCharacter* Me = Cast<AQRCharacter>(GetOwner());
	UQRItemInstance* Mask = QRExposure::Worn(Me, EQRArmourSlot::Helm, TEXT("EQP_RESPIRATOR"));
	if (!Mask || Mask->Durability < 0.0f) return;
	const float Low = FMath::Max(1.0f, Mask->Definition->MaxDurability) * QRHazard::FilterWarnAt;
	const float Before = Mask->Durability;
	Mask->ApplyDurabilityDamage(QRHazard::FilterPerSecond * Seconds);
	if (Mask->IsBroken())
		Me->NotifyHUD(FText::FromString(TEXT("The respirator's filter is spent. A filter insert makes it good again.")), EQRNote::Refused);
	else if (Before >= Low && Mask->Durability < Low)
		Me->NotifyHUD(FText::FromString(TEXT("The respirator's filter is nearly spent.")), EQRNote::Refused);
}

void UQRExposureComponent::Reset()
{
	Dose = 0.0f;
	for (int32 I = 0; I < 4; ++I)
	{
		Strength[I] = 0.0f;
		Until[I] = 0.0;
	}
	AirTold = QRAir::FTold();
}

void UQRExposureComponent::MindTheAir(bool bRim)
{
	AQRCharacter* Me = Cast<AQRCharacter>(GetOwner());
	const UQRSurvivalComponent* Body = Me && Me->HasAuthority() ? Me->Survival.Get() : nullptr;
	if (!Body) return;
	if (!Me->CanAct())
	{
		AirTold = QRAir::FTold();
		return;
	}
	const float Breath = 100.0f * Body->Oxygen / FMath::Max(1.0f, Body->MaxOxygen);
	const float Drain = 100.0f * Body->OxygenDrainPerSecond / FMath::Max(1.0f, Body->MaxOxygen);
	const QRAir::EWord Word = QRAir::Next(AirTold, Breath, Drain, GetWorld()->GetTimeSeconds());
	if (Word == QRAir::EWord::Nothing) return;
	Me->NotifyHUD(FText::FromString(UTF8_TO_TCHAR(QRAir::Line(Word, bRim ? QRAir::EFrom::Rim : AirFrom))),
		Word == QRAir::EWord::Back ? EQRNote::Plain : EQRNote::Refused);
}

void UQRExposureComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AQRCharacter* Me = Cast<AQRCharacter>(GetOwner());
	UQRSurvivalComponent* Body = Me ? Me->Survival.Get() : nullptr;
	if (!Body || !Me->HasAuthority() || Body->bIsDead)
	{
		Reset();
		if (Me && Me->HasAuthority()) Me->RefreshAir();
		SetComponentTickEnabled(false);
		return;
	}
	// The first tick after a pause brings the whole pause with it.
	const float Step = FMath::Min(DeltaTime, 0.5f);
	const FQRDangers Here = Now();
	const QRHazard::FGear Clothes = Gear(Here.Cold > 0.0f);

	Me->RefreshAir();
	if (Clothes.bMask && (Here.Air > 0.0f || Here.Taint > 0.0f)) WearFilter(Step);

	const float Before = Dose;
	Dose = QRHazard::DoseAfter(Dose, Here.Taint * QRHazard::DosePerSecond * QRHazard::Dose(Clothes) * Step, Step);
	if (Before < QRHazard::DoseFelt && Dose >= QRHazard::DoseFelt)
		Me->NotifyHUD(FText::FromString(TEXT("Your skin burns. Get out of this, or it will make you ill.")), EQRNote::Refused);
	if (Dose >= QRHazard::DoseFull)
	{
		Dose = QRHazard::DoseAfterSickness;
		Body->AddInjury(EQRInjuryType::Toxin, EQRInjurySeverity::Moderate);
		Me->NotifyHUD(FText::FromString(TEXT("Contaminated. You are poisoned; an antitoxin clears it.")), EQRNote::Refused);
	}

	const float ColdBite = Here.Cold * QRHazard::ColdHealth * QRHazard::Cold(Clothes);
	const float RadBite = Here.Rad * QRHazard::RadHealth * QRHazard::Rad(Clothes);
	if (ColdBite > 0.0f) Warn(2, TEXT("The cold goes right through you. Put on something warm or stand by a fire."));
	if (RadBite > 0.0f) Warn(3, TEXT("Radiation. Every second here costs you."));
	if (ColdBite + RadBite > 0.0f) Body->DrainHealth((ColdBite + RadBite) * Step);

	if (!Here.Any() && Dose <= 0.0f) SetComponentTickEnabled(false);
}
