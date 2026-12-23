#include "QRMountHusbandryComponent.h"
#include "Wildlife/QRMountRules.h"
#include "QRCharacter.h"
#include "QRGameMode.h"
#include "QRPenDirector.h"
#include "QRPenPiece.h"
#include "QRPlayerLook.h"
#include "QRWildlifeAIController.h"
#include "QRWildlifeBase.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "UObject/UObjectHash.h"

// The life of a kept animal: hunger and thirst, trust and training behind a
// gate, sickness, milk and eggs, growing up, and the walk to a full trough.
// UQRPenDirector says what the hours in a pen were like.

namespace QRPenLife
{
	static const TCHAR* const Names[] = {
		TEXT("Barbara"), TEXT("Bertha"), TEXT("Bucket"), TEXT("Button"), TEXT("Chairman"), TEXT("Clive"),
		TEXT("Colin"), TEXT("Doris"), TEXT("Dotty"), TEXT("Dumpling"), TEXT("Ethel"), TEXT("Gladys"),
		TEXT("Gravy"), TEXT("Hank"), TEXT("Hoover"), TEXT("Horace"), TEXT("Kevin"), TEXT("Lefty"),
		TEXT("Mabel"), TEXT("Mildred"), TEXT("Mister"), TEXT("Noodle"), TEXT("Norman"), TEXT("Olga"),
		TEXT("Patches"), TEXT("Peaches"), TEXT("Porridge"), TEXT("Pudding"), TEXT("Sprout"), TEXT("Stumpy"),
		TEXT("Tractor"), TEXT("Trudy"), TEXT("Tuesday"), TEXT("Turnip"), TEXT("Waffles"), TEXT("Wellington")};

	static double HoursNow(const UObject* WorldContext)
	{
		const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
		const AQRGameMode* GM = World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
		return GM ? GM->GetTotalGameHours() : 0.0;
	}
}

AQRWildlifeBase* UQRMountHusbandryComponent::Self() const { return Cast<AQRWildlifeBase>(GetOwner()); }

AQRWildlifeAIController* UQRMountHusbandryComponent::Mind() const
{
	const AQRWildlifeBase* Animal = Self();
	return Animal ? Cast<AQRWildlifeAIController>(Animal->GetController()) : nullptr;
}

int32 UQRMountHusbandryComponent::Beast() const
{
	const AQRWildlifeBase* Animal = Self();
	return Animal ? QRPen::BeastOf(TCHAR_TO_ANSI(*Animal->SpeciesId.ToString())) : -1;
}

FString UQRMountHusbandryComponent::Called(bool bStart) const
{
	if (!MountName.IsEmpty()) return MountName;
	const AQRWildlifeBase* Animal = Self();
	return (bStart ? TEXT("The ") : TEXT("the ")) + (Animal ? Animal->SpeciesDisplayName.ToString() : FString(TEXT("animal")));
}

QRPen::EWorry UQRMountHusbandryComponent::GetWorry() const
{
	return bPenned ? QRPen::WorryOf(Keep.Hunger, Keep.Thirst, CurrentStressPool, bSick, Keep.Unseen > 0.0)
		: QRPen::WorryOf(0.0, 0.0, bIsTamed ? CurrentStressPool : 0.0f, bSick, false);
}

FString UQRMountHusbandryComponent::Wanting() const
{
	return Worry == 0 ? FString() : FString::Printf(TEXT(", %s"), ANSI_TO_TCHAR(QRPen::Said(QRPen::EWorry(Worry))));
}

AQRWildlifeBase* UQRMountHusbandryComponent::Nameable(const AQRCharacter& By, AActor* Target)
{
	AQRWildlifeBase* Animal = Cast<AQRWildlifeBase>(Target);
	const UQRMountHusbandryComponent* Care = Animal ? Animal->FindComponentByClass<UQRMountHusbandryComponent>() : nullptr;
	if (!Care || !Care->bIsTamed || Animal->IsDead()) return nullptr;
	const double Reach = By.InteractDistance + Animal->GetCapsuleComponent()->GetScaledCapsuleRadius() + 400.0;
	return FVector::Dist(By.GetActorLocation(), Animal->GetActorLocation()) <= Reach ? Animal : nullptr;
}

bool UQRMountHusbandryComponent::HasGivenName() const
{
	for (const TCHAR* Name : QRPenLife::Names)
		if (MountName == Name) return true;
	return MountName.IsEmpty();
}

bool UQRMountHusbandryComponent::Rename(AQRCharacter& By, const FString& Wanted)
{
	AQRWildlifeBase* Animal = Nameable(By, GetOwner());
	const FString Name = UQRLookComponent::CleanName(Wanted);
	if (!Animal || !Animal->HasAuthority() || Name.IsEmpty() || Name == MountName) return false;
	for (TActorIterator<AQRWildlifeBase> It(GetWorld()); It; ++It)
	{
		const UQRMountHusbandryComponent* Other = It->FindComponentByClass<UQRMountHusbandryComponent>();
		if (Other && Other != this && !It->IsDead() && Other->MountName.Equals(Name, ESearchCase::IgnoreCase))
		{
			Say(&By, FString::Printf(TEXT("Another animal of yours is called %s."), *Name));
			return false;
		}
	}
	MountName = Name;
	Animal->ForceNetUpdate();
	Say(&By, FString::Printf(TEXT("You call it %s."), *Name));
	return true;
}

void UQRMountHusbandryComponent::ShowNeeds()
{
	Worry = uint8(GetWorry());
	TrainLevel = uint8(QRPen::Level(Keep.Training));
}

float UQRMountHusbandryComponent::PanicAt() const
{
	return float(QRPen::PanicAt(PanicThreshold, TrainLevel, Wears(QRPen::EPlace::Head) == QRPen::EGear::Reins));
}

FString UQRMountHusbandryComponent::FreshName() const
{
	// A start of its own for each animal, then the first name nobody has.
	const uint32 Count = UE_ARRAY_COUNT(QRPenLife::Names);
	const uint32 Start = GetTypeHash(GetNameSafe(GetOwner())) % Count;
	TSet<FString> Taken;
	if (UWorld* World = GetWorld())
		for (TActorIterator<AQRWildlifeBase> It(World); It; ++It)
			if (const UQRMountHusbandryComponent* Other = It->FindComponentByClass<UQRMountHusbandryComponent>())
				if (Other != this && !Other->MountName.IsEmpty()) Taken.Add(Other->MountName);
	for (uint32 I = 0; I < Count; ++I)
	{
		const FString Name = QRPenLife::Names[(Start + I) % Count];
		if (!Taken.Contains(Name)) return Name;
	}
	return QRPenLife::Names[Start];
}

UClass* UQRMountHusbandryComponent::ClassOf(FName SpeciesId)
{
	TArray<UClass*> Derived;
	GetDerivedClasses(AQRWildlifeBase::StaticClass(), Derived, true);
	for (UClass* C : Derived)
	{
		if (!C || C->HasAnyClassFlags(CLASS_Abstract)) continue;
		const AQRWildlifeBase* Default = C->GetDefaultObject<AQRWildlifeBase>();
		if (Default && Default->SpeciesId == SpeciesId) return C;
	}
	return nullptr;
}

// ── In and out of a pen ────────────────────────────────────────

void UQRMountHusbandryComponent::SetPen(AQRPenPiece* Pen, bool bCaught, bool bThroughChute)
{
	HomePen = Pen;
	bPenned = Pen != nullptr;
	LuredTo.Reset();
	LureSince = 0.0;
	Keep.UpsetFor = 0.0;
	if (Pen)
	{
		if (bCaught)
		{
			CurrentStressPool = FMath::Max(CurrentStressPool, float(bThroughChute ? QRPen::CaughtChuteStress : QRPen::CaughtStress));
			Keep.Unseen = QRPen::UnseenHours;
			Keep.Hunger = Keep.Thirst = 0.15;
		}
		if (AQRWildlifeAIController* Will = Mind())
			Will->StayNear(Pen->MiddleAt(), float(QRPen::Yard(Pen->GetKind()).LeashCm));
	}
	ShowNeeds();
	if (AActor* Body = GetOwner()) Body->ForceNetUpdate();
}

double UQRMountHusbandryComponent::WantsMeals(double Hours) const
{
	const int32 Kind = Beast();
	if (Kind < 0) return 0.0;
	return QRPen::Wanted(Keep.Hunger, Hours, QRPen::Beasts[Kind].Meals * (Self()->bJuvenile ? QRPen::YoungShare : 1.0), QRPen::EmptyHours);
}

double UQRMountHusbandryComponent::WantsLitres(double Hours) const
{
	const int32 Kind = Beast();
	if (Kind < 0) return 0.0;
	return QRPen::Wanted(Keep.Thirst, Hours, QRPen::Beasts[Kind].Litres * (Self()->bJuvenile ? QRPen::YoungShare : 1.0), QRPen::DryHours);
}

uint8 UQRMountHusbandryComponent::LiveInPen(const FQRPenHours& How)
{
	AQRWildlifeBase* Animal = Self();
	const int32 Kind = Beast();
	if (!Animal || Animal->IsDead() || Kind < 0 || How.Hours <= 0.0) return Quiet;
	uint8 Out = Quiet;
	const double Hours = How.Hours, Days = Hours / 24.0;

	Keep.Hunger = QRPen::StepNeed(Keep.Hunger, Hours, How.Fed, QRPen::EmptyHours);
	Keep.Thirst = QRPen::StepNeed(Keep.Thirst, Hours, How.Watered, QRPen::DryHours);

	QRPen::FMood Mood = How.Mood;
	Mood.Want = QRPen::Want(Keep.Hunger, Keep.Thirst);
	Mood.bHurt = Animal->GetHealthPercent() < 0.6f;
	Mood.bSick = bSick;
	CurrentStressPool = float(QRPen::StepStress(CurrentStressPool, Mood, Hours));
	if (bPanicking && !QRMountRules::Panicking(true, CurrentStressPool, PanicAt())) SetPanicking(false);

	Keep.UpsetFor = How.bHeld && CurrentStressPool >= QRPen::BreachStress ? Keep.UpsetFor + Hours : 0.0;
	if (Keep.UpsetFor >= QRPen::BreachHours)
	{
		Keep.UpsetFor = 0.0;
		if (!bIsTamed) DaysTamed = FMath::Max(0.0f, DaysTamed - float(QRPen::BreachTrust) * BaseTameDays);
		Out |= BrokeOut;
	}

	QRPen::FHand Hand = How.Hand;
	Hand.Stress = CurrentStressPool;
	Hand.Feed = QRPen::FeedQuality(How.Fed >= 0.5, How.FeedQuality);
	Hand.Water = QRPen::WaterQuality(How.Watered >= 0.5, How.bFresh);
	if (!bIsTamed && How.bHeld)
	{
		bEverCared = true;
		DaysTamed = FMath::Min(BaseTameDays, DaysTamed + float(QRPen::TrustPerDay(Hand) * Days));
		if (DaysTamed >= BaseTameDays)
		{
			BecomeTame(nullptr);
			Out |= BecameTame;
		}
	}
	// Training is for those that carry somebody or something.
	if (bIsTamed && How.bFarmer && Kind >= QRPen::Courser && !Animal->bJuvenile && !bSick)
		Keep.Training = FMath::Min(QRPen::MaxTraining, Keep.Training + QRPen::TrainPerDay(BaseTrainDays, Hand) * Days);

	const bool bWasYoung = Animal->bJuvenile;
	Grow(Hours);
	if (bWasYoung && !Animal->bJuvenile) Out |= GrewUp;

	if (QRPen::Gives(bIsTamed, Animal->bJuvenile, bSick, Keep.Hunger, Keep.Thirst, CurrentStressPool))
		Waiting = uint8(Waiting + QRPen::StepProduct(Keep.Clock, Waiting, Hours, QRPen::Beasts[Kind].PerDay));

	if (PassSickness(Hours)) Out |= GotWell;
	if (Keep.Unseen > 0.0)
	{
		const AQRPenPiece* Pen = HomePen.Get();
		Keep.Unseen = FMath::Max(0.0, Keep.Unseen - Hours * QRPen::UnseenRate(Pen ? Pen->GetKind() : QRPen::EPiece::Corral));
		if (Keep.Unseen <= 0.0 && !bSick) Out |= Cleared;
	}
	// Starving or parched it wastes away, but it breaks out before it dies.
	if (Keep.Hunger >= 1.0 || Keep.Thirst >= 1.0)
	{
		const float Floor = float(QRPen::IllHealthFloor) * Animal->MaxHealth;
		if (Animal->CurrentHealth > Floor)
			Animal->CurrentHealth = FMath::Max(Floor, Animal->CurrentHealth - float(QRPen::IllHealthPerDay * Days) * Animal->MaxHealth);
	}
	else if (!bSick && Keep.Hunger < 0.6 && Keep.Thirst < 0.6)
		Animal->CurrentHealth = FMath::Min(Animal->MaxHealth, Animal->CurrentHealth + float(QRPen::HealPerDay * Days) * Animal->MaxHealth);
	ShowNeeds();
	return Out;
}

void UQRMountHusbandryComponent::FallSick()
{
	if (bSick) return;
	bSick = true;
	bTreated = false;
	Keep.Ill = QRPen::IllHours(false, 0.0, 0.0);
	ShowNeeds();
}

double UQRMountHusbandryComponent::Treat(double Farming, double Protocol)
{
	if (!bSick) return 0.0;
	if (!bTreated)
	{
		bTreated = true;
		Keep.Ill = FMath::Min(Keep.Ill, QRPen::IllHours(true, Farming, Protocol));
	}
	return Keep.Ill;
}

bool UQRMountHusbandryComponent::PassSickness(double Hours)
{
	AQRWildlifeBase* Animal = Self();
	if (!bSick || !Animal) return false;
	const float Floor = float(QRPen::IllHealthFloor) * Animal->MaxHealth;
	if (!bTreated && Animal->CurrentHealth > Floor)
		Animal->CurrentHealth = FMath::Max(Floor, Animal->CurrentHealth - float(QRPen::IllHealthPerDay * Hours / 24.0) * Animal->MaxHealth);
	Keep.Ill -= Hours;
	if (Keep.Ill > 0.0) return false;
	Keep.Ill = 0.0;
	bSick = bTreated = false;
	return true;
}

int32 UQRMountHusbandryComponent::TakeProduct()
{
	const int32 Count = Waiting;
	Waiting = 0;
	return Count;
}

// ── The young ──────────────────────────────────────────────────

bool UQRMountHusbandryComponent::Courts() const
{
	const AQRWildlifeBase* Animal = Self();
	return Animal && QRPen::Courts(bIsTamed, Animal->bJuvenile, bSick, Keep.Hunger, Keep.Thirst, CurrentStressPool);
}

void UQRMountHusbandryComponent::Born(const FString& KeptBy)
{
	AQRWildlifeBase* Animal = Self();
	if (!Animal) return;
	Animal->bJuvenile = true;
	Animal->OnRep_Juvenile();
	bIsTamed = bEverCared = true;
	DaysTamed = BaseTameDays;
	CurrentStressPool = 10.0f;
	KeeperName = KeptBy;
	MountName = FreshName();
	ShowNeeds();
}

void UQRMountHusbandryComponent::Grow(double Hours)
{
	AQRWildlifeBase* Animal = Self();
	const int32 Kind = Beast();
	if (!Animal || !Animal->bJuvenile || Kind < 0 || (!bIsTamed && !bPenned)) return;
	Keep.Grown += Hours / 24.0;
	if (Keep.Grown < QRPen::Beasts[Kind].GrowDays) return;
	Animal->bJuvenile = false;
	Animal->OnRep_Juvenile();
	Animal->ForceNetUpdate();
}

// ── A full trough behind an open gate ──────────────────────────

void UQRMountHusbandryComponent::Lure(AQRPenPiece& To, double StayHours)
{
	AQRWildlifeAIController* Will = Mind();
	if (!Will || !GetWorld()) return;
	if (LureSince <= 0.0 && !bPenned) WildHome = Will->Home();
	HomePen.Reset();
	bPenned = false;
	LuredTo = &To;
	LureSince = FMath::Max(double(GetWorld()->GetTimeSeconds()), 0.01);
	LureLeavesAt = StayHours > 0.0 ? QRPenLife::HoursNow(this) + StayHours : 0.0;
	bAtGate = false;
	if (StayHours > 0.0) Will->StayNear(To.MiddleAt(), float(QRPen::Yard(To.GetKind()).LeashCm));
	ShowNeeds();
}

void UQRMountHusbandryComponent::EndLure(AQRWildlifeAIController& Brain)
{
	LuredTo.Reset();
	LureSince = 0.0;
	LureLeavesAt = 0.0;
	Brain.RoamFree(WildHome.IsNearlyZero() ? GetOwner()->GetActorLocation() : WildHome);
}

bool UQRMountHusbandryComponent::ThinkLured(AQRWildlifeAIController& Brain)
{
	AQRWildlifeBase* Animal = Self();
	AQRPenPiece* Pen = LuredTo.Get();
	UWorld* World = GetWorld();
	if (!Pen || !World)
	{
		EndLure(Brain);
		return false;
	}
	// Scared off: it runs, out or against the fence.
	const EQRWildlifeAIState State = Animal->AIState;
	if (bPanicking || State == EQRWildlifeAIState::Fleeing || State == EQRWildlifeAIState::Fleeing_Injured)
	{
		if (Pen->IsShut() && LureLeavesAt > 0.0) return false;
		LuredTo.Reset();
		LureSince = LureLeavesAt = 0.0;
		return false;
	}
	const FVector Here = Animal->GetActorLocation();
	if (LureLeavesAt > 0.0)
	{
		// It eats and looks about like any animal near its place.
		if (!Pen->IsShut() && QRPenLife::HoursNow(this) >= LureLeavesAt) EndLure(Brain);
		return false;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APawn* Person = It->IsValid() ? (*It)->GetPawn() : nullptr;
		if (!Person || FVector::DistSquared(Person->GetActorLocation(), Here) > FMath::Square(1200.0)
			|| ToleratesHandler(Person, false)) continue;
		LuredTo.Reset();
		LureSince = 0.0;
		Brain.Bolt(Person->GetActorLocation());
		return true;
	}
	if (Pen->Contains(Here, -80.0))
	{
		LureLeavesAt = QRPenLife::HoursNow(this) + QRPen::LureStayHours;
		Brain.StayNear(Pen->MiddleAt(), float(QRPen::Yard(Pen->GetKind()).LeashCm));
		if (UQRPenDirector* Pens = UQRPenDirector::Get(this)) Pens->TellNear(*Pen, 30000.0,
			FString::Printf(TEXT("%s is in %s. Shut the gate."), *Called(true), *Pen->Called()));
		return true;
	}
	if (Pen->IsShut() || World->GetTimeSeconds() - LureSince > 180.0)
	{
		EndLure(Brain);
		return false;
	}
	bAtGate = bAtGate || FVector::DistSquared2D(Here, Pen->GateAt()) < FMath::Square(260.0);
	const FVector Spot = bAtGate ? Pen->MiddleAt() : Pen->GateAt();
	if (UCharacterMovementComponent* Move = Animal->GetCharacterMovement())
		Move->MaxWalkSpeed = Animal->MoveSpeedWalk * Animal->SlowScale;
	Brain.LegTo(Spot, FVector::Dist2D(Here, Spot));
	return true;
}
