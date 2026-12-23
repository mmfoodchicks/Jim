#include "QRMountHusbandryComponent.h"
#include "QRDragSled.h"
#include "Wildlife/QRMountRules.h"
#include "QRArrowEffects.h"
#include "QRWildlifeBase.h"
#include "QRWildlifeAIController.h"
#include "QRFaunaStreamer.h"
#include "QRCharacter.h"
#include "QRInventoryComponent.h"
#include "QRItemInstance.h"
#include "QRItemDefinition.h"
#include "QRSaveSnapshotLibrary.h"
#include "QRSaveTypes.h"
#include "QRSurvivalComponent.h"
#include "QRWeatherComponent.h"
#include "QRWorldEdge.h"
#include "QRWorldGenSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "CollisionShape.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

namespace QRMountLocal
{
	// Height of the rider's capsule centre above the mount's: sat astride,
	// legs down its flanks.
	double SeatHeight(const AQRWildlifeBase* Animal, const ACharacter* Person)
	{
		return Animal->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() +
			Person->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 35.0;
	}

	bool PersonDead(const ACharacter* Person)
	{
		const UQRSurvivalComponent* Vitals = Person ? Person->FindComponentByClass<UQRSurvivalComponent>() : nullptr;
		return Vitals && Vitals->bIsDead;
	}
}

UQRMountHusbandryComponent::UQRMountHusbandryComponent()
{
	// Ticks only while someone is in the saddle.
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	SetIsReplicatedByDefault(true);

	FodderItemIds = { FName("FOD_LATTICE_TUBER"), FName("FOD_POTATO_EARTH"),
		FName("FOD_GRAIN_SACK"), FName("FOD_AROMA_POD") };
}

void UQRMountHusbandryComponent::GetLifetimeReplicatedProps(
	TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UQRMountHusbandryComponent, DaysTamed);
	DOREPLIFETIME(UQRMountHusbandryComponent, bIsTamed);
	DOREPLIFETIME(UQRMountHusbandryComponent, CurrentStressPool);
	DOREPLIFETIME(UQRMountHusbandryComponent, HoursSinceLastCare);
	DOREPLIFETIME(UQRMountHusbandryComponent, CurrentRider);
	DOREPLIFETIME(UQRMountHusbandryComponent, bPanicking);
	DOREPLIFETIME(UQRMountHusbandryComponent, Stamina);
	DOREPLIFETIME(UQRMountHusbandryComponent, MountName);
	DOREPLIFETIME(UQRMountHusbandryComponent, KeeperName);
	DOREPLIFETIME(UQRMountHusbandryComponent, Leader);
	DOREPLIFETIME(UQRMountHusbandryComponent, bHobbled);
	DOREPLIFETIME(UQRMountHusbandryComponent, bPenned);
	DOREPLIFETIME(UQRMountHusbandryComponent, bSick);
	DOREPLIFETIME(UQRMountHusbandryComponent, bTreated);
	DOREPLIFETIME(UQRMountHusbandryComponent, Waiting);
	DOREPLIFETIME(UQRMountHusbandryComponent, TrainLevel);
	DOREPLIFETIME(UQRMountHusbandryComponent, Gear);
	DOREPLIFETIME(UQRMountHusbandryComponent, Worry);
}

void UQRMountHusbandryComponent::BeginPlay()
{
	Super::BeginPlay();
	// What its back carries, where the species has a back for it.
	if (!Packs && GetOwner()) Packs = GetOwner()->FindComponentByClass<UQRInventoryComponent>();
	RefreshPack();
	// The body gets its mesh and size in the animal's own BeginPlay.
	if (UWorld* World = GetWorld()) World->GetTimerManager().SetTimerForNextTick(this, &UQRMountHusbandryComponent::ShowGear);
}

void UQRMountHusbandryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// The animal is going away with someone on it.
	if (GetOwner() && GetOwner()->HasAuthority() && bSeated) Dismount();
	Super::EndPlay(EndPlayReason);
}

// ── Clock ──────────────────────────────────────────────────────

void UQRMountHusbandryComponent::TickGameHours(float DeltaGameHours)
{
	if (DeltaGameHours <= 0.0f) return;
	// The wild ones only get over a fright.
	if (!IsKept() && CurrentStressPool <= 0.0f) return;
	HoursSinceLastCare += DeltaGameHours;
	if (bPenned) return;   // UQRPenDirector counts the hours there

	// Neglect wears trust down steadily. This used to be a per-day dice
	// roll made every frame, which wiped the progress within seconds of
	// the first missed feed. A tame animal stays tame.
	if (!bIsTamed && DaysTamed > 0.0f && HoursSinceLastCare > FeedIntervalHours)
	{
		DaysTamed = FMath::Max(0.0f, DaysTamed - P_tameFailPerDay * 5.0f * DeltaGameHours / 24.0f);
	}

	using namespace QRPen;
	const EGear Head = Wears(EPlace::Head);
	float StressDelta = -StressDecayPerHour * DeltaGameHours;
	if (CurrentRider)
	{
		StressDelta += StressFromRidingPerHour * DeltaGameHours * float(RideStressScale(TrainLevel, Wears(EPlace::Back),
			bRideRun && !RideDirection.IsNearlyZero()));
		if (!RideDirection.IsNearlyZero())
			Keep.Training = FMath::Min(MaxTraining, Keep.Training + TrainPerRiddenHour * DeltaGameHours);
	}
	else if (bPanicking)
	{
		StressDelta -= PanicRecoveryPerHour * DeltaGameHours;
	}
	// The weather component lives on the game state. (This used to walk
	// every actor in the world, per mount, per frame.)
	if (const UWorld* W = GetWorld())
	{
		const AGameStateBase* State = W->GetGameState();
		const UQRWeatherComponent* Weather = State ? State->FindComponentByClass<UQRWeatherComponent>() : nullptr;
		const bool bBadAir = Weather && (Weather->ActiveWeatherEvent == EQRWeatherEvent::DustStorm ||
			Weather->ActiveWeatherEvent == EQRWeatherEvent::VentEruption);
		if (Weather && Weather->HasActiveEvent() && !(bBadAir && Head == EGear::Respirator))
		{
			StressDelta += StressFromWeatherPerHour * DeltaGameHours * float(NoiseScale(Head));
		}
		// Nobody wants to go into the hazard belt without a mask.
		const UQRWorldGenSubsystem* Land = CurrentRider || Leader ? W->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
		if (Land && Land->bGenerated && Head != EGear::Respirator && Land->GetBiomeAt(GetOwner()->GetActorLocation()) == FName(TEXT("HazardBelt")))
			StressDelta += float(BeltStressPerHour) * DeltaGameHours;
	}
	CurrentStressPool = FMath::Clamp(CurrentStressPool + StressDelta, 0.0f, 100.0f);

	if (bPanicking)
	{
		if (!QRMountRules::Panicking(true, CurrentStressPool, PanicAt())) SetPanicking(false);
	}
	else if ((CurrentRider || Leader) && CurrentStressPool >= PanicAt())
	{
		Panic();
	}

	// Out here it grazes and drinks by itself.
	Keep.Hunger = StepNeed(Keep.Hunger, DeltaGameHours, 1.0, EmptyHours);
	Keep.Thirst = StepNeed(Keep.Thirst, DeltaGameHours, 1.0, DryHours);
	const int32 Kind = Beast();
	const AQRWildlifeBase* Animal = Self();
	if (Animal && Kind >= 0)
	{
		Grow(DeltaGameHours);
		// Milk and eggs come slower than in a pen, and half the eggs are lost.
		if (Gives(bIsTamed, Animal->bJuvenile, bSick, Keep.Hunger, Keep.Thirst, CurrentStressPool))
			Waiting = uint8(Waiting + StepProduct(Keep.Clock, Waiting, DeltaGameHours, Beasts[Kind].PerDay * 0.5));
		PassSickness(DeltaGameHours);
	}
	ShowNeeds();
}

void UQRMountHusbandryComponent::SetPanicking(bool bNow)
{
	if (bPanicking == bNow) return;
	bPanicking = bNow;
	if (!bNow)
	{
		UE_LOG(LogTemp, Log, TEXT("[QRMount] %s has calmed down"), *GetNameSafe(GetOwner()));
	}
}

// ── Care ───────────────────────────────────────────────────────

bool UQRMountHusbandryComponent::FeedOrPet()
{
	if (bPanicking || CurrentStressPool >= PanicAt()) return false;
	const bool bCounts = QRMountRules::CareCounts(HoursSinceLastCare, bEverCared);
	bEverCared = true;
	CurrentStressPool = FMath::Clamp(CurrentStressPool - 20.0f, 0.0f, 100.0f);
	if (!bCounts) return true;
	HoursSinceLastCare = 0.0f;
	if (!bIsTamed)
	{
		DaysTamed = FMath::Min(BaseTameDays, DaysTamed + 1.0f);
		if (DaysTamed >= BaseTameDays) BecomeTame(nullptr);
	}
	return true;
}

void UQRMountHusbandryComponent::BecomeTame(const AQRCharacter* By)
{
	bIsTamed = true;
	if (bHobbled)
	{
		bHobbled = false;
		UQRArrowEffects::DropOnGround(GetWorld(), FName(TEXT("EQP_HOBBLE_KIT")), 1, GetOwner()->GetActorLocation(), GetOwner());
	}
	if (MountName.IsEmpty()) MountName = FreshName();
	const APlayerState* Player = By ? By->GetPlayerState() : nullptr;
	if (Player) KeeperName = Player->GetPlayerName();
	OnTamed.Broadcast();
	UE_LOG(LogTemp, Log, TEXT("[QRMount] %s is now tame (%s, keeper %s)"),
		*GetNameSafe(GetOwner()), *MountName, *KeeperName);
}

bool UQRMountHusbandryComponent::ToleratesHandler(const APawn* Person, bool bHurtByThem) const
{
	const ACharacter* Walker = Cast<ACharacter>(Person);
	if (!Walker) return false;
	// Behind a fence or on a rope it has learned that people come near.
	if (bPenned || bHobbled || Leader) return !bPanicking && !bHurtByThem;
	// At somebody else's trough it keeps an eye on everybody.
	if (LureSince > 0.0)
	{
		const double Speed = Walker->GetVelocity().Size2D();
		return !bHurtByThem && (FVector::DistSquared(Walker->GetActorLocation(), GetOwner()->GetActorLocation()) > FMath::Square(600.0)
			? Speed <= 450.0 : Walker->bIsCrouched && Speed <= 200.0);
	}
	// Fodder is only looked up for an animal that has never been fed.
	const bool bNeedsOffer = !bIsTamed && DaysTamed < 1.0f;
	return QRMountRules::Tolerates(bIsTamed, DaysTamed, bNeedsOffer && CarriesFodder(Person),
		Walker->bIsCrouched, Walker->GetVelocity().Size2D(), bPanicking, bHurtByThem);
}

void UQRMountHusbandryComponent::Say(const AQRCharacter* To, const FString& Line) const
{
	if (AQRWildlifeBase* Animal = Cast<AQRWildlifeBase>(GetOwner()))
	{
		Animal->Tell(To, FText::FromString(Line));
	}
}

// ── F key ──────────────────────────────────────────────────────

UQRMountHusbandryComponent* UQRMountHusbandryComponent::RiddenBy(const AActor* Rider)
{
	const AActor* Parent = Rider ? Rider->GetAttachParentActor() : nullptr;
	UQRMountHusbandryComponent* Found = Parent ? Parent->FindComponentByClass<UQRMountHusbandryComponent>() : nullptr;
	return Found && Found->CurrentRider.Get() == Rider ? Found : nullptr;
}

bool UQRMountHusbandryComponent::HandleInteractKey(AQRCharacter* Rider)
{
	UQRMountHusbandryComponent* Seat = RiddenBy(Rider);
	if (!Seat) return false;
	if (Seat->GetOwner()->HasAuthority()) Seat->Dismount();
	else Seat->Server_Dismount();
	return true;
}

void UQRMountHusbandryComponent::Server_Dismount_Implementation()
{
	Dismount();
}

// ── Stress ─────────────────────────────────────────────────────

void UQRMountHusbandryComponent::ApplyStress(float Amount)
{
	if (Amount == 0.0f) return;
	CurrentStressPool = FMath::Clamp(CurrentStressPool + Amount, 0.0f, 100.0f);
	if (!bPanicking && CurrentStressPool >= PanicAt() && (CurrentRider || Leader || bIsTamed || bPenned))
	{
		Panic();
	}
	else if (CurrentRider && Amount >= 8.0f && GetWorld() && GetWorld()->GetTimeSeconds() >= NextStressNoteAt)
	{
		// One warning before it throws you.
		NextStressNoteAt = GetWorld()->GetTimeSeconds() + 6.0;
		if (CurrentStressPool >= PanicAt() - 35.0f)
		{
			Say(Cast<AQRCharacter>(CurrentRider), (MountName.IsEmpty() ? FString(TEXT("Your mount")) : MountName)
				+ TEXT(" is shying. Get clear of the noise or get off."));
		}
	}
}

void UQRMountHusbandryComponent::NotifyDamaged(float Damage)
{
	const AQRWildlifeBase* Animal = Cast<AQRWildlifeBase>(GetOwner());
	if (!Animal) return;
	ApplyStress(float(QRMountRules::DamageStress(Damage, Animal->MaxHealth)));
}

void UQRMountHusbandryComponent::NotifyNoise(const FVector& Origin, float Radius, bool bLoud)
{
	if (!GetOwner()) return;
	// Only animals that know people have a stress life worth tracking.
	if (!IsKept()) return;
	ApplyStress(float(QRMountRules::NoiseStress(
		FVector::Dist(Origin, GetOwner()->GetActorLocation()), Radius, bLoud) * QRPen::NoiseScale(Wears(QRPen::EPlace::Head))));
}

void UQRMountHusbandryComponent::NotifyOwnerDied()
{
	if (bSeated) Dismount();
	Shed();
}

void UQRMountHusbandryComponent::Panic()
{
	AQRWildlifeBase* Animal = Cast<AQRWildlifeBase>(GetOwner());
	if (!Animal || !Animal->HasAuthority()) return;
	ACharacter* Thrown = Cast<ACharacter>(CurrentRider);
	if (bSeated)
	{
		UE_LOG(LogTemp, Log, TEXT("[QRMount] %s panicked and threw its rider"), *Animal->GetName());
		Say(Cast<AQRCharacter>(Thrown), (MountName.IsEmpty() ? FString(TEXT("Your mount")) : MountName)
			+ TEXT(" throws you and bolts."));
		Dismount();
		if (IsValid(Thrown) && !QRMountLocal::PersonDead(Thrown))
		{
			Thrown->LaunchCharacter(Animal->GetActorRightVector() * -220.0 + FVector(0.0, 0.0, 320.0), true, true);
		}
	}
	SetPanicking(true);
	CurrentStressPool = FMath::Max(CurrentStressPool, PanicAt());
	// An animal still being won over loses a little ground (GDD: -0.03 of
	// the way). A tame one keeps its training.
	if (!bIsTamed) DaysTamed = FMath::Max(0.0f, DaysTamed - 0.03f * BaseTameDays);
	if (!Animal->IsDead())
	{
		if (AQRWildlifeAIController* Brain = Cast<AQRWildlifeAIController>(Animal->GetController()))
		{
			Brain->Bolt(IsValid(Thrown) ? Thrown->GetActorLocation() : Animal->GetActorLocation());
		}
	}
	OnPanicked.Broadcast();
}

// ── Riding ─────────────────────────────────────────────────────

float UQRMountHusbandryComponent::LoadKg(const ACharacter* Person) const
{
	float Kg = float(QRMountRules::RiderKg);
	if (const AQRCharacter* Player = Cast<AQRCharacter>(Person))
	{
		if (Player->Inventory) Kg += Player->Inventory->GetCurrentWeightKg();
	}
	return Kg + CargoKg() + GearKg();
}

bool UQRMountHusbandryComponent::TryMount(AActor* Rider)
{
	AQRWildlifeBase* Animal = Cast<AQRWildlifeBase>(GetOwner());
	ACharacter* Person = Cast<ACharacter>(Rider);
	if (!Animal || !Person || !Animal->HasAuthority() || Animal->IsDead()) return false;
	if (!bRideable || !bIsTamed || Animal->bJuvenile || CurrentRider || bPanicking) return false;
	if (Person->GetAttachParentActor() || QRMountLocal::PersonDead(Person)) return false;
	if (CurrentStressPool >= PanicAt())
	{
		Panic();
		return false;
	}
	if (Animal->IsDormant()) Animal->SetDormant(false);
	if (bPenned) SetPen(nullptr);
	Leader = nullptr;
	bCalled = false;

	CurrentRider = Person;
	bSeated = true;
	bWinded = false;
	RideDirection = FVector::ZeroVector;
	bRideRun = false;
	LastRideInputAt = 0.0;
	// The rider's client may now send this component's server calls.
	Animal->SetOwner(Person->GetController());
	if (AQRWildlifeAIController* Brain = Cast<AQRWildlifeAIController>(Animal->GetController()))
	{
		Brain->YieldToRider();
	}
	if (AQRCharacter* Player = Cast<AQRCharacter>(Person)) Player->RiseFromProne();
	Person->UnCrouch();
	SeatRider(Person);
	SetComponentTickEnabled(true);
	Animal->ForceNetUpdate();
	return true;
}

void UQRMountHusbandryComponent::Dismount()
{
	AQRWildlifeBase* Animal = Cast<AQRWildlifeBase>(GetOwner());
	if (!Animal || !Animal->HasAuthority() || !bSeated) return;
	ACharacter* Person = Cast<ACharacter>(CurrentRider);
	if (IsValid(Person))
	{
		FVector Spot;
		const bool bClear = FindDismountSpot(Person, Spot);
		UnseatRider(Person);
		// No clear side (a narrow gully): stand on its back and step off.
		if (!bClear)
		{
			Spot = Animal->GetActorLocation() + FVector(0.0, 0.0,
				Animal->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() +
				Person->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 10.0);
		}
		Person->TeleportTo(Spot, Person->GetActorRotation(), false, true);
	}
	ReleaseSeat();
}

void UQRMountHusbandryComponent::ReleaseSeat()
{
	AQRWildlifeBase* Animal = Cast<AQRWildlifeBase>(GetOwner());
	CurrentRider = nullptr;
	bSeated = false;
	RideDirection = FVector::ZeroVector;
	SetComponentTickEnabled(false);
	if (!Animal) return;
	Animal->SetOwner(nullptr);
	if (!Animal->IsDead())
	{
		if (UCharacterMovementComponent* Move = Animal->GetCharacterMovement())
		{
			Move->StopMovementImmediately();
			Move->MaxWalkSpeed = Animal->MoveSpeedWalk;
		}
		// It waits where it was left.
		if (AQRWildlifeAIController* Brain = Cast<AQRWildlifeAIController>(Animal->GetController()))
		{
			Brain->StayNear(Animal->GetActorLocation());
		}
	}
	Animal->ForceNetUpdate();
}

void UQRMountHusbandryComponent::SeatRider(ACharacter* Person)
{
	AQRWildlifeBase* Animal = Cast<AQRWildlifeBase>(GetOwner());
	if (!Animal || !Person) return;
	UCapsuleComponent* Body = Person->GetCapsuleComponent();
	if (UCharacterMovementComponent* Move = Person->GetCharacterMovement())
	{
		Move->StopMovementImmediately();
		Move->DisableMovement();
		// The seat decides where the rider is; don't correct the client.
		Move->bIgnoreClientMovementErrorChecksAndCorrection = true;
	}
	if (!bSavedResponse)
	{
		SavedPawnResponse = uint8(Body->GetCollisionResponseToChannel(ECC_Pawn));
		bSavedResponse = true;
	}
	Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Body->IgnoreActorWhenMoving(Animal, true);
	Animal->GetCapsuleComponent()->IgnoreActorWhenMoving(Person, true);
	Person->AttachToComponent(Animal->GetCapsuleComponent(), FAttachmentTransformRules(
		EAttachmentRule::SnapToTarget, EAttachmentRule::KeepWorld, EAttachmentRule::KeepWorld, false));
	Person->SetActorRelativeLocation(FVector(0.0, 0.0, QRMountLocal::SeatHeight(Animal, Person)));
}

void UQRMountHusbandryComponent::UnseatRider(ACharacter* Person)
{
	AQRWildlifeBase* Animal = Cast<AQRWildlifeBase>(GetOwner());
	if (!Person) return;
	Person->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	UCapsuleComponent* Body = Person->GetCapsuleComponent();
	if (bSavedResponse)
	{
		Body->SetCollisionResponseToChannel(ECC_Pawn, ECollisionResponse(SavedPawnResponse));
		bSavedResponse = false;
	}
	if (Animal)
	{
		Body->IgnoreActorWhenMoving(Animal, false);
		Animal->GetCapsuleComponent()->IgnoreActorWhenMoving(Person, false);
	}
	if (UCharacterMovementComponent* Move = Person->GetCharacterMovement())
	{
		Move->bIgnoreClientMovementErrorChecksAndCorrection = false;
		Move->SetMovementMode(MOVE_Falling);
	}
}

void UQRMountHusbandryComponent::OnRep_CurrentRider()
{
	// Clients mirror the seat so the rider's own machine stops walking at
	// once and every screen shows the rider on the animal's back.
	ACharacter* Was = ShownRider.Get();
	ACharacter* Now = Cast<ACharacter>(CurrentRider);
	if (Was && Was != Now) UnseatRider(Was);
	if (Now && Now != Was) SeatRider(Now);
	ShownRider = Now;
	SetComponentTickEnabled(Now != nullptr);
}

bool UQRMountHusbandryComponent::FindDismountSpot(const ACharacter* Person, FVector& Out) const
{
	const AQRWildlifeBase* Animal = Cast<AQRWildlifeBase>(GetOwner());
	UWorld* W = GetWorld();
	if (!Animal || !Person || !W) return false;
	const UCapsuleComponent* Body = Person->GetCapsuleComponent();
	const float Radius = Body->GetScaledCapsuleRadius();
	const float Half = Body->GetScaledCapsuleHalfHeight();
	const double Out2D = Animal->GetCapsuleComponent()->GetScaledCapsuleRadius() + Radius + 60.0;
	const FVector Centre = Animal->GetActorLocation();
	const double Yaw = Animal->GetActorRotation().Yaw;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(QRDismount), false, Animal);
	Params.AddIgnoredActor(Person);
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, Half);
	const double Drop = Animal->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 200.0;
	for (int32 I = 0; I < QRMountRules::DismountAngleCount; ++I)
	{
		const FVector At = Centre + FRotator(0.0, Yaw + QRMountRules::DismountAngles[I], 0.0).Vector() * Out2D;
		FHitResult Ground;
		if (!W->LineTraceSingleByChannel(Ground, At + FVector(0.0, 0.0, 120.0), At - FVector(0.0, 0.0, Drop),
			ECC_WorldStatic, Params) || Ground.ImpactNormal.Z < 0.7) continue;
		const FVector Spot = Ground.ImpactPoint + FVector(0.0, 0.0, Half + 4.0);
		if (W->OverlapBlockingTestByChannel(Spot, FQuat::Identity, ECC_Pawn, Shape, Params)) continue;
		// Not through a wall the mount is standing against.
		if (W->LineTraceTestByChannel(Centre, Spot, ECC_WorldStatic, Params)) continue;
		Out = Spot;
		return true;
	}
	return false;
}

void UQRMountHusbandryComponent::Server_RideInput_Implementation(FVector Direction, bool bRun)
{
	if (!bSeated || !GetWorld()) return;
	Direction.Z = 0.0;
	RideDirection = Direction.GetClampedToMaxSize(1.0);
	bRideRun = bRun;
	LastRideInputAt = GetWorld()->GetTimeSeconds();
}

void UQRMountHusbandryComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AQRWildlifeBase* Animal = Cast<AQRWildlifeBase>(GetOwner());
	UWorld* W = GetWorld();
	if (!Animal || !W)
	{
		SetComponentTickEnabled(false);
		return;
	}
	const bool bServer = Animal->HasAuthority();
	ACharacter* Person = Cast<ACharacter>(CurrentRider);
	if (!IsValid(Person))
	{
		// The rider left the game.
		if (bServer && bSeated) ReleaseSeat();
		SetComponentTickEnabled(false);
		return;
	}
	const double Now = W->GetTimeSeconds();

	// The rider's machine: turn the walk keys into a direction by the view.
	if (Person->IsLocallyControlled())
	{
		FVector In = Person->GetPendingMovementInputVector();
		if (In.IsNearlyZero()) In = Person->GetLastMovementInputVector();
		const double Forward = FVector::DotProduct(In, Person->GetActorForwardVector());
		const double Right = FVector::DotProduct(In, Person->GetActorRightVector());
		const double Yaw = FMath::DegreesToRadians(Person->GetControlRotation().Yaw);
		const QRMountRules::FVec2 Dir = QRMountRules::Steer(Forward, Right, FMath::Cos(Yaw), FMath::Sin(Yaw));
		const AQRCharacter* Player = Cast<AQRCharacter>(Person);
		const bool bRun = Player && Player->bIsSprinting;
		if (bServer)
		{
			RideDirection = FVector(Dir.X, Dir.Y, 0.0);
			bRideRun = bRun;
			LastRideInputAt = Now;
		}
		else if (Now >= NextInputSendAt)
		{
			NextInputSendAt = Now + 0.066;
			Server_RideInput(FVector(Dir.X, Dir.Y, 0.0), bRun);
		}
	}
	if (!bServer) return;

	if (Animal->IsDead() || QRMountLocal::PersonDead(Person) || Person->GetAttachParentActor() != Animal)
	{
		Dismount();
		return;
	}
	// A dropped connection must not leave the animal running.
	if (Now - LastRideInputAt > 0.5) RideDirection = FVector::ZeroVector;

	const double Enc = QRMountRules::Encumbrance(LoadKg(Person), CarryCapacityKg * QRPen::CapacityScale(Wears(QRPen::EPlace::Back)));
	const QRMountRules::EPace Pace = QRMountRules::Pace(!RideDirection.IsNearlyZero(), bRideRun, bWinded);
	const QRMountRules::FStamina Next = QRMountRules::StepStamina({Stamina, bWinded}, Pace, DeltaTime,
		MaxStamina(), StaminaDrainRun * QRPen::RunDrainScale(Wears(QRPen::EPlace::Feet)), StaminaRegen, Enc);
	Stamina = float(Next.Value);
	bWinded = Next.bWinded;

	Animal->SetAIState(Pace == QRMountRules::EPace::Stand ? EQRWildlifeAIState::Idle : EQRWildlifeAIState::Wandering);
	if (UCharacterMovementComponent* Move = Animal->GetCharacterMovement())
	{
		const double Walk = RideWalkSpeed > 0.0f ? RideWalkSpeed : Animal->MoveSpeedWalk;
		const double Run = RideRunSpeed > 0.0f ? RideRunSpeed : Animal->MoveSpeedFlee;
		Move->MaxWalkSpeed = float(QRMountRules::Speed(Pace, Walk, Run, Enc)) * AQRDragSled::PaceFor(Animal, 1.0f);
	}
	if (Pace != QRMountRules::EPace::Stand)
		Animal->AddMovementInput(QRWorldEdge::Lean(this, Animal->GetActorLocation(), RideDirection), 1.0f);
}

// ── Save support ───────────────────────────────────────────────

void UQRMountHusbandryComponent::CaptureTamed(UWorld* World, TArray<FQRMountSaveData>& Out)
{
	Out.Reset();
	if (!World) return;
	for (TActorIterator<AQRWildlifeBase> It(World); It; ++It)
	{
		const UQRMountHusbandryComponent* Care = It->FindComponentByClass<UQRMountHusbandryComponent>();
		if (!Care || It->IsDead() || !Care->IsKept()) continue;
		FQRMountSaveData& R = Out.AddDefaulted_GetRef();
		R.SpeciesId = It->SpeciesId;
		R.Location = It->GetActorLocation();
		R.Yaw = float(It->GetActorRotation().Yaw);
		R.Health = It->CurrentHealth;
		R.DaysTamed = Care->DaysTamed;
		R.bIsTamed = Care->bIsTamed;
		R.Stress = Care->CurrentStressPool;
		R.HoursSinceLastCare = Care->HoursSinceLastCare;
		R.MountName = Care->MountName;
		R.KeeperName = Care->KeeperName;
		if (Care->Packs) FQRSaveSnapshot::CaptureInventory(Care->Packs, R.Load);
		R.EliteGround = Care->EliteGround;
		R.Hunger = float(Care->Keep.Hunger);
		R.Thirst = float(Care->Keep.Thirst);
		R.Training = float(Care->Keep.Training);
		R.Grown = float(Care->Keep.Grown);
		R.ProductClock = float(Care->Keep.Clock);
		R.IllHours = Care->bSick ? float(Care->Keep.Ill) : 0.0f;
		R.UnseenHours = float(Care->Keep.Unseen);
		R.Waiting = Care->Waiting;
		R.bTreated = Care->bTreated;
		R.bYoung = It->bJuvenile;
		R.bPenned = Care->bPenned;
		R.bHobbled = Care->bHobbled;
		R.Gear = Care->Gear;
	}
}

int32 UQRMountHusbandryComponent::RestoreTamed(UWorld* World, const TArray<FQRMountSaveData>& Records)
{
	if (!World || Records.Num() == 0) return 0;
	TMap<FName, UClass*> BySpecies;
	int32 Made = 0;
	for (const FQRMountSaveData& R : Records)
	{
		if (!BySpecies.Contains(R.SpeciesId)) BySpecies.Add(R.SpeciesId, ClassOf(R.SpeciesId));
		UClass* const Kind = BySpecies.FindRef(R.SpeciesId);
		if (!Kind) continue;
		FActorSpawnParameters Args;
		Args.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		AQRWildlifeBase* Animal = World->SpawnActor<AQRWildlifeBase>(Kind, R.Location,
			FRotator(0.0f, R.Yaw, 0.0f), Args);
		UQRMountHusbandryComponent* Care = Animal ? Animal->FindComponentByClass<UQRMountHusbandryComponent>() : nullptr;
		if (!Care)
		{
			if (Animal) Animal->Destroy();
			continue;
		}
		if (R.Health > 0.0f) Animal->CurrentHealth = FMath::Min(R.Health, Animal->MaxHealth);
		Care->DaysTamed = R.DaysTamed;
		Care->bIsTamed = R.bIsTamed;
		Care->CurrentStressPool = R.Stress;
		Care->HoursSinceLastCare = R.HoursSinceLastCare;
		Care->bEverCared = true;
		Care->MountName = R.MountName;
		Care->KeeperName = R.KeeperName;
		Care->Gear = R.Gear;
		Care->RefreshPack();   // before the load, or it wouldn't fit
		Care->ShowGear();
		if (Care->Packs) FQRSaveSnapshot::ApplyInventory(Care->Packs, R.Load);
		Care->EliteGround = R.EliteGround;
		Care->Keep.Hunger = FMath::Clamp(double(R.Hunger), 0.0, 1.0);
		Care->Keep.Thirst = FMath::Clamp(double(R.Thirst), 0.0, 1.0);
		Care->Keep.Training = FMath::Clamp(double(R.Training), 0.0, QRPen::MaxTraining);
		Care->Keep.Grown = FMath::Max(0.0, double(R.Grown));
		Care->Keep.Clock = FMath::Max(0.0, double(R.ProductClock));
		Care->Keep.Ill = FMath::Max(0.0, double(R.IllHours));
		Care->Keep.Unseen = FMath::Max(0.0, double(R.UnseenHours));
		Care->bSick = R.IllHours > 0.0f;
		Care->bTreated = Care->bSick && R.bTreated;
		Care->Waiting = R.Waiting;
		Care->bPenned = R.bPenned;   // UQRPenDirector finds the pen again
		Care->bHobbled = R.bHobbled;
		Care->ShowNeeds();
		if (R.bYoung)
		{
			Animal->bJuvenile = true;
			Animal->OnRep_Juvenile();
		}
		if (AQRWildlifeAIController* Brain = Cast<AQRWildlifeAIController>(Animal->GetController()))
		{
			if (R.bIsTamed || R.bPenned || R.bHobbled) Brain->StayNear(R.Location);
		}
		if (!R.bIsTamed)
			if (AQRFaunaStreamer* Herds = AQRFaunaStreamer::Ensure(World)) Herds->Mind(Animal);
		++Made;
	}
	return Made;
}
