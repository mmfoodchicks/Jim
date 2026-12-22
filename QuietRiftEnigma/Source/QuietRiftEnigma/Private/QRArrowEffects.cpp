#include "QRArrowEffects.h"
#include "QRWeaponComponent.h"
#include "QRArmoryRules.h"
#include "QRArmoryIds.h"
#include "QRSurvivalComponent.h"
#include "QRWildlifeBase.h"
#include "QRMountHusbandryComponent.h"
#include "QRWorldItem.h"
#include "QRItemDefinition.h"
#include "QRFieldEffects.h"
#include "QRSmokeCloud.h"
#include "QRPowerPiece.h"
#include "QRFramePiece.h"
#include "QRCharacter.h"
#include "QRExposureComponent.h"
#include "QRColonyActorIndex.h"
#include "QRCraftingBench.h"
#include "QRCraftingComponent.h"
#include "QRRemnantSite.h"
#include "Wildlife/QRWildlife_IronstagStalker.h"
#include "EngineUtils.h"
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
	const bool bFire = Arrow.Kind == QRArmoryRules::EArrow::Fire;
	// Fire on something frozen only thaws it.
	const bool bThawed = bAlive && bFire && Thaw(HitActor);
	if (bAlive && Arrow.DotPerSecond > 0.0f && Arrow.DotSeconds >= 1.0f && !bOwnBleed && !bThawed)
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
		Entry->bFire       = bFire;
	}

	// Tranquilliser: animals only. The bigger the animal, the shorter the
	// nap (an 80 HP grazer gets the full time).
	if (Animal && bAlive && Arrow.SleepSeconds > 0.0f)
	{
		Sleep(Animal, Arrow.SleepSeconds * FMath::Clamp(80.0f / FMath::Max(Animal->MaxHealth, 1.0f), 0.25f, 1.5f));
		if (UQRMountHusbandryComponent* Care = Animal->FindComponentByClass<UQRMountHusbandryComponent>())
		{
			Care->ApplyStress(-30.0f);   // a drugged animal is a calm one
		}
	}

	AQRCharacter* Player = Cast<AQRCharacter>(Shooter);
	const FVector At(Hit.ImpactPoint);
	if (Arrow.Kind == QRArmoryRules::EArrow::Smoke) Smoke(Player, At);
	else if (Arrow.Kind == QRArmoryRules::EArrow::Emp) Pulse(*Weapon, Player, HitActor, At);
	else if (Arrow.Kind == QRArmoryRules::EArrow::Cryo) Freeze(*Weapon, Player, HitActor, bAlive, At);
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

void UQRArrowEffects::Sleep(ACharacter* Animal, float Seconds)
{
	UCharacterMovementComponent* Move = Animal ? Animal->GetCharacterMovement() : nullptr;
	if (!Move || !GetWorld()) return;
	Move->StopMovementImmediately();
	Move->DisableMovement();
	FSleeper* Entry = Sleepers.FindByPredicate([Animal](const FSleeper& S) { return S.Animal.Get() == Animal; });
	const double Wake = GetWorld()->GetTimeSeconds() + Seconds;
	if (!Entry) Entry = &Sleepers.AddDefaulted_GetRef();
	else if (Entry->WakeTime > Wake) return;   // a shock does not cut a deep sleep short
	Entry->Animal   = Animal;
	Entry->WakeTime = Wake;
}

// ── Smoke, EMP, cryo ─────────────────────────────────────────────────

void UQRArrowEffects::Smoke(AQRCharacter* Shooter, const FVector& At)
{
	if (AQRSmokeCloud::Raise(GetWorld(), At) || !Shooter) return;
	Shooter->NotifyHUD(NSLOCTEXT("QR", "SmokeFails", "The arrow does not catch."), EQRNote::Refused);
}

bool UQRArrowEffects::WillRelight(const AQRFramePiece* Lamp)
{
	const UWorld* World = Lamp ? Lamp->GetWorld() : nullptr;
	const UQRArrowEffects* Arrows = World ? World->GetSubsystem<UQRArrowEffects>() : nullptr;
	return Arrows && Arrows->DarkLamps.ContainsByPredicate([Lamp](const FDarkLamp& D) { return D.Lamp.Get() == Lamp; });
}

void UQRArrowEffects::Pulse(UQRWeaponComponent& Weapon, AQRCharacter* Shooter, AActor* HitActor, const FVector& At)
{
	UWorld* W = GetWorld();
	UQRFieldEffects* Field = UQRFieldEffects::Get(W);
	if (!Field) return;
	Weapon.ShowArrow(At, 3);
	const double Now = W->GetTimeSeconds();
	Field->AddSurge(At);

	int32 Dark = 0;
	if (UQRPowerGridSubsystem* Grid = UQRPowerGridSubsystem::Get(W)) Dark += Grid->Shock();
	for (TActorIterator<AQRFramePiece> It(W); It; ++It)
	{
		AQRFramePiece* Lamp = *It;
		if (Lamp->PlanId() != AQRFramePiece::LampId() || Lamp->LampOff() || !UQRFieldEffects::IsDark(W, Lamp->GetActorLocation())) continue;
		Lamp->SetLampOff(true);
		FDarkLamp Entry;
		Entry.Lamp = Lamp;
		Entry.Ends = Now + QRField::SurgeDark;
		DarkLamps.Add(Entry);
		++Dark;
	}

	const bool bStag = HitActor->IsA<AQRWildlife_IronstagStalker>();
	const bool bLocked = bStag && Begin(HitActor, true, QRField::SurgeLock, QRField::SurgeRest) != nullptr;
	if (bLocked) Sleep(Cast<ACharacter>(HitActor), QRField::SurgeLock);

	if (!Shooter) return;
	const int32 Seconds = FMath::RoundToInt(QRField::SurgeDark);
	if (bLocked) Shooter->NotifyHUD(NSLOCTEXT("QR", "EmpStag", "The charge in its chest plate lets go. It stands locked for a moment."), EQRNote::Good);
	else if (Dark > 0) Shooter->NotifyHUD(FText::FromString(Dark == 1
		? FString::Printf(TEXT("One thing goes dark for %d seconds."), Seconds)
		: FString::Printf(TEXT("%d things go dark for %d seconds."), Dark, Seconds)), EQRNote::Good);
	else if (!bStag && !HitActor->IsA<AQRRemnantSite>())
		Shooter->NotifyHUD(NSLOCTEXT("QR", "EmpNothing", "Nothing here that runs on power, or it has only just come back."), EQRNote::Plain);
}

UQRArrowEffects::FSpell* UQRArrowEffects::Begin(AActor* Target, bool bShock, float Seconds, float Rest)
{
	const double Now = GetWorld()->GetTimeSeconds();
	FSpell* Entry = Spells.FindByPredicate([Target, bShock](const FSpell& S) { return S.Target.Get() == Target && S.bShock == bShock; });
	if (Entry && Now < Entry->Again) return nullptr;
	if (!Entry) Entry = &Spells.AddDefaulted_GetRef();
	Entry->Target = Target;
	Entry->bShock = bShock;
	Entry->bOver  = false;
	Entry->Ends   = Now + Seconds;
	Entry->Again  = Entry->Ends + Rest;
	return Entry;
}

void UQRArrowEffects::Freeze(UQRWeaponComponent& Weapon, AQRCharacter* Shooter, AActor* HitActor, bool bAlive, const FVector& At)
{
	UWorld* W = GetWorld();
	const auto Say = [Shooter](const TCHAR* Text)
	{
		if (Shooter) Shooter->NotifyHUD(FText::FromString(Text));
	};

	// A fire it lands in or beside.
	for (AActor* Table : UQRColonyActorIndex::Benches(W))
	{
		AQRCraftingBench* Bench = Cast<AQRCraftingBench>(Table);
		if (!Bench || !Bench->HasOpenFire()) continue;
		if (Bench != HitActor && FVector::DistSquared(Bench->GetActorLocation(), At) > FMath::Square(double(QRField::QuenchCm))) continue;
		Bench->Crafting->SetFuel(0.0f);
		Say(TEXT("The fire goes out. What was left to burn is under frost."));
	}

	if (!bAlive) return;
	if (PutOutFlames(HitActor))
	{
		Say(TEXT("The frost puts the flames out."));
		return;
	}
	if (!Begin(HitActor, false, QRField::ChillSeconds, QRField::ChillRest)) return;   // already cold, or still numb to it
	if (AQRWildlifeBase* Animal = Cast<AQRWildlifeBase>(HitActor))
	{
		Animal->Slow(QRField::PaceChilled(Animal->MassKg), QRField::ChillSeconds);
	}
	else if (AQRCharacter* Person = Cast<AQRCharacter>(HitActor))
	{
		Person->Ensnare(QRField::ChillSeconds);
		if (UQRExposureComponent* Skin = Person->FindComponentByClass<UQRExposureComponent>())
		{
			FQRDangers Frost;
			Frost.Cold = 1.0f;
			Skin->Feel(Frost, QRField::ChillSeconds);
		}
		if (Person != Shooter) Person->NotifyHUD(NSLOCTEXT("QR", "CryoHit", "Frost bites into your legs. You are slow for a few seconds."), EQRNote::Refused);
	}
	else
	{
		// Raiders, guards and villagers walk and strike by their own ticks.
		HitActor->CustomTimeDilation = QRField::ChillPace;
	}
	Weapon.ShowArrow(At, 4, HitActor, QRField::ChillSeconds);
}

bool UQRArrowEffects::PutOutFlames(const AActor* Target)
{
	return Dots.RemoveAll([Target](const FDot& D) { return D.bFire && D.Target.Get() == Target; }) > 0;
}

bool UQRArrowEffects::Thaw(const AActor* Target)
{
	FSpell* Cold = Spells.FindByPredicate([Target](const FSpell& S) { return !S.bShock && !S.bOver && S.Target.Get() == Target; });
	if (!Cold) return false;
	EndCold(*Cold);
	return true;
}

void UQRArrowEffects::EndCold(FSpell& Cold)
{
	Cold.bOver = true;
	AActor* Target = Cold.Target.Get();
	if (!Target) return;
	if (AQRWildlifeBase* Animal = Cast<AQRWildlifeBase>(Target)) Animal->Slow(1.0f, 0.01f);
	else if (AQRCharacter* Person = Cast<AQRCharacter>(Target)) Person->ShakeOffSnare();
	else Target->CustomTimeDilation = 1.0f;
}

void UQRArrowEffects::EnsureTimer()
{
	UWorld* W = GetWorld();
	if (!W || (Dots.IsEmpty() && Sleepers.IsEmpty() && Spells.IsEmpty() && DarkLamps.IsEmpty())) return;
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

	for (int32 i = Spells.Num() - 1; i >= 0; --i)
	{
		FSpell& Spell = Spells[i];
		// The cold of an animal or a player runs out by itself; a raider's
		// pace is put right here.
		if (!Spell.bShock && !Spell.bOver && Now >= Spell.Ends)
		{
			AActor* Target = Spell.Target.Get();
			if (Target && !Target->IsA<AQRWildlifeBase>() && !Target->IsA<AQRCharacter>()) EndCold(Spell);
			Spell.bOver = true;
		}
		if (!Spell.Target.IsValid() || Now >= Spell.Again) Spells.RemoveAtSwap(i);
	}
	for (int32 i = DarkLamps.Num() - 1; i >= 0; --i)
	{
		AQRFramePiece* Lamp = DarkLamps[i].Lamp.Get();
		if (Lamp && Now < DarkLamps[i].Ends)
		{
			// Somebody tried the switch meanwhile.
			if (!Lamp->LampOff()) Lamp->SetLampOff(true);
			continue;
		}
		if (Lamp) Lamp->SetLampOff(false);
		DarkLamps.RemoveAtSwap(i);
	}

	if (Dots.IsEmpty() && Sleepers.IsEmpty() && Spells.IsEmpty() && DarkLamps.IsEmpty())
	{
		W->GetTimerManager().ClearTimer(StepHandle);
	}
}
