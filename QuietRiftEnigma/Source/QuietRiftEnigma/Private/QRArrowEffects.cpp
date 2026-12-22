#include "QRArrowEffects.h"
#include "QRWeaponComponent.h"
#include "QRArmoryRules.h"
#include "QRArmoryIds.h"
#include "QRSurvivalComponent.h"
#include "QRWildlifeBase.h"
#include "QRMountHusbandryComponent.h"
#include "QRWorldItem.h"
#include "QRItemDefinition.h"
#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

void UQRArrowEffects::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LandedHandle = UQRWeaponComponent::OnArrowLanded.AddUObject(this, &UQRArrowEffects::HandleArrowLanded);
}

void UQRArrowEffects::Deinitialize()
{
	UQRWeaponComponent::OnArrowLanded.Remove(LandedHandle);
	if (UWorld* W = GetWorld()) W->GetTimerManager().ClearTimer(StepHandle);
	Super::Deinitialize();
}

AQRWorldItem* UQRArrowEffects::DropOnGround(UWorld* World, FName ItemId, int32 Quantity, const FVector& Location,
	const AActor* IgnoreActor)
{
	const UQRItemDefinition* Def = UQRItemDefinition::FindById(ItemId);
	if (!World || !Def || Quantity <= 0) return nullptr;

	// Settle onto whatever is below, so nothing hangs in the air where a
	// body or an arrow stopped.
	FVector Spot = Location;
	FHitResult Ground;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(QRDropOnGround), false, IgnoreActor);
	if (World->LineTraceSingleByChannel(Ground, Location + FVector(0.0f, 0.0f, 30.0f),
		Location - FVector(0.0f, 0.0f, 600.0f), ECC_Visibility, Params))
	{
		Spot = Ground.ImpactPoint + FVector(0.0f, 0.0f, 4.0f);
	}
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AQRWorldItem* Drop = World->SpawnActor<AQRWorldItem>(Spot, FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f), Spawn);
	if (Drop) Drop->InitializeFrom(Def, Quantity);
	return Drop;
}

void UQRArrowEffects::HandleArrowLanded(UQRWeaponComponent* Weapon, AActor* HitActor, const FHitResult& Hit, FName AmmoId)
{
	UWorld* W = GetWorld();
	if (!W || !Weapon || Weapon->GetWorld() != W || W->GetNetMode() == NM_Client || !HitActor) return;

	const QRArmoryRules::FArrow Arrow = QRArmoryRules::ArrowFor(QRRuleId(AmmoId));
	AActor* Shooter = Weapon->GetOwner();
	UQRSurvivalComponent* Vitals = HitActor->FindComponentByClass<UQRSurvivalComponent>();
	AQRWildlifeBase* Animal = Cast<AQRWildlifeBase>(HitActor);
	const bool bPerson = Vitals != nullptr;
	const bool bFlesh  = bPerson || Animal != nullptr;
	const bool bAlive  = (Vitals && !Vitals->bIsDead) || (Animal && !Animal->bIsDead);

	// Damage over time. A person hit by a broadhead already bleeds through
	// their own vitals; a second bleed on top would double it.
	const bool bOwnBleed = bPerson && Arrow.Kind == QRArmoryRules::EArrow::Broadhead;
	if (bAlive && Arrow.DotPerSecond > 0.0f && Arrow.DotSeconds >= 1.0f && !bOwnBleed)
	{
		FDot* Entry = Dots.FindByPredicate([HitActor, &Arrow](const FDot& D)
		{
			return D.Target.Get() == HitActor && FMath::IsNearlyEqual(D.PerSecond, Arrow.DotPerSecond);
		});
		if (!Entry) Entry = &Dots.AddDefaulted_GetRef();
		// A second arrow of the same kind restarts the clock, it does not stack.
		Entry->Target      = HitActor;
		Entry->Causer      = Shooter;
		Entry->PerSecond   = Arrow.DotPerSecond;
		Entry->SecondsLeft = FMath::RoundToInt(Arrow.DotSeconds);
	}

	// Tranquilliser: animals only. The bigger the animal, the shorter the
	// nap (an 80 HP grazer gets the full time).
	if (Animal && bAlive && Arrow.SleepSeconds > 0.0f)
	{
		const float Seconds = Arrow.SleepSeconds * FMath::Clamp(80.0f / FMath::Max(Animal->MaxHealth, 1.0f), 0.25f, 1.5f);
		if (UCharacterMovementComponent* Move = Animal->GetCharacterMovement())
		{
			Move->StopMovementImmediately();
			Move->DisableMovement();
		}
		if (UQRMountHusbandryComponent* Care = Animal->FindComponentByClass<UQRMountHusbandryComponent>())
		{
			Care->ApplyStress(-30.0f);   // a drugged animal is a calm one
		}
		FSleeper* Entry = Sleepers.FindByPredicate([Animal](const FSleeper& S) { return S.Animal.Get() == Animal; });
		if (!Entry) Entry = &Sleepers.AddDefaulted_GetRef();
		Entry->Animal   = Animal;
		Entry->WakeTime = W->GetTimeSeconds() + Seconds;
	}
	EnsureTimer();

	// The shaft may be worth picking up. Never in creative (free arrows).
	if (!Weapon->IsAmmoFree())
	{
		const float Chance = bFlesh ? Arrow.RecoverFlesh : Arrow.RecoverMiss;
		if (Chance > 0.0f && FMath::FRand() < Chance)
		{
			DropOnGround(W, AmmoId, 1, bFlesh ? HitActor->GetActorLocation() : FVector(Hit.ImpactPoint), bFlesh ? HitActor : nullptr);
		}
	}
}

void UQRArrowEffects::EnsureTimer()
{
	UWorld* W = GetWorld();
	if (!W || (Dots.Num() == 0 && Sleepers.Num() == 0)) return;
	FTimerManager& Timers = W->GetTimerManager();
	if (!Timers.IsTimerActive(StepHandle))
	{
		Timers.SetTimer(StepHandle, this, &UQRArrowEffects::StepEffects, 1.0f, true);
	}
}

void UQRArrowEffects::StepEffects()
{
	UWorld* W = GetWorld();
	if (!W) return;

	// Applying damage can land back here (a kill, a new arrow): walk a copy.
	TArray<FDot> Working = MoveTemp(Dots);
	Dots.Reset();
	for (FDot& Entry : Working)
	{
		AActor* Target = Entry.Target.Get();
		if (!Target || Entry.SecondsLeft <= 0) continue;
		AActor* Causer = Entry.Causer.Get();
		if (UQRSurvivalComponent* Vitals = Target->FindComponentByClass<UQRSurvivalComponent>())
		{
			if (Vitals->bIsDead) continue;
			Vitals->ApplyDamage(Entry.PerSecond, EQRInjuryType::None, Causer);
		}
		else
		{
			const AQRWildlifeBase* Animal = Cast<AQRWildlifeBase>(Target);
			if (Animal && Animal->bIsDead) continue;
			UGameplayStatics::ApplyDamage(Target, Entry.PerSecond,
				Causer ? Causer->GetInstigatorController() : nullptr, Causer, nullptr);
		}
		if (--Entry.SecondsLeft > 0) Dots.Add(Entry);
	}

	const double Now = W->GetTimeSeconds();
	for (int32 i = Sleepers.Num() - 1; i >= 0; --i)
	{
		ACharacter* Animal = Sleepers[i].Animal.Get();
		const AQRWildlifeBase* Wild = Cast<AQRWildlifeBase>(Animal);
		const bool bDone = !Animal || (Wild && Wild->bIsDead) || Now >= Sleepers[i].WakeTime;
		if (!bDone) continue;
		if (Animal && !(Wild && Wild->bIsDead))
		{
			if (UCharacterMovementComponent* Move = Animal->GetCharacterMovement())
			{
				Move->SetMovementMode(MOVE_Walking);
			}
		}
		Sleepers.RemoveAtSwap(i);
	}

	if (Dots.Num() == 0 && Sleepers.Num() == 0)
	{
		W->GetTimerManager().ClearTimer(StepHandle);
	}
}
