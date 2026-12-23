#include "QRFallenMark.h"
#include "QRCharacter.h"
#include "QRDownedRules.h"
#include "QRGameMode.h"
#include "QRInventoryComponent.h"
#include "QRMapRules.h"
#include "QRSurvivalComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

namespace QRFallen
{
	static bool IsUp(const AQRCharacter* Body)
	{
		return Body && Body->Survival && !Body->Survival->bIsDead && !Body->IsHeldForWorldBuild();
	}
	static FString Way(const FVector& From, const FVector& To)
	{
		const double Metres = FVector::Dist2D(From, To) / 100.0;
		if (Metres < 15.0) return TEXT("right beside you");
		return FString::Printf(TEXT("%d m to the %s"), QRMap::SpokenMetres(Metres), ANSI_TO_TCHAR(QRMap::Compass(QRMap::BearingDeg(
			QRMap::EastOf(To.X / 100.0) - QRMap::EastOf(From.X / 100.0), QRMap::NorthOf(To.Y / 100.0) - QRMap::NorthOf(From.Y / 100.0)))));
	}
	static FString Clock(double Seconds)
	{
		const int32 Whole = FMath::CeilToInt32(Seconds);
		return Whole >= 60 ? FString::Printf(TEXT("%d:%02d min"), Whole / 60, Whole % 60) : FString::Printf(TEXT("%d s"), Whole);
	}
}

AQRFallenMark::AQRFallenMark()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.2f;
	bReplicates = true;
	SetReplicateMovement(true);
	Frame = CreateDefaultSubobject<UBoxComponent>(TEXT("Frame"));
	SetRootComponent(Frame);
	Frame->InitBoxExtent(FVector(95.0, 95.0, 45.0));
	// The hand's trace finds it, nobody stumbles over it.
	Frame->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Frame->SetCollisionObjectType(ECC_WorldDynamic);
	Frame->SetCollisionResponseToAllChannels(ECR_Ignore);
	Frame->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Frame->SetGenerateOverlapEvents(false);
}

void AQRFallenMark::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRFallenMark, Fallen);
	DOREPLIFETIME(AQRFallenMark, FallenName);
	DOREPLIFETIME(AQRFallenMark, bHelped);
}

FString AQRFallenMark::NameOf(const AQRCharacter& Body)
{
	const APlayerState* State = Body.GetPlayerState();
	const FString Name = State ? State->GetPlayerName() : FString();
	return Name.IsEmpty() ? FString(TEXT("Your friend")) : Name;
}

bool AQRFallenMark::AnyoneUp(const UWorld* World)
{
	if (!World) return false;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (It->Get() && QRFallen::IsUp(Cast<AQRCharacter>(It->Get()->GetPawn()))) return true;
	}
	return false;
}

AQRFallenMark* AQRFallenMark::Of(const AQRCharacter& Body)
{
	for (TActorIterator<AQRFallenMark> It(Body.GetWorld()); It; ++It)
	{
		if (It->Fallen.Get() == &Body) return *It;
	}
	return nullptr;
}

AQRFallenMark* AQRFallenMark::Put(AQRCharacter& Body, float Seconds)
{
	UWorld* World = Body.GetWorld();
	if (!World || !Body.HasAuthority()) return nullptr;
	const FVector At = Body.GetActorLocation() - FVector(0.0, 0.0, 45.0);
	AQRFallenMark* Mark = World->SpawnActor<AQRFallenMark>(AQRFallenMark::StaticClass(), FTransform(At));
	if (!Mark) return nullptr;
	Mark->Fallen = &Body;
	Mark->FallenName = NameOf(Body);
	Mark->Left = Seconds;
	Mark->TellOthers();
	return Mark;
}

// Each hears how far away and which way.
void AQRFallenMark::TellOthers() const
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		AQRCharacter* Body = It->Get() ? Cast<AQRCharacter>(It->Get()->GetPawn()) : nullptr;
		if (!QRFallen::IsUp(Body)) continue;
		Body->NotifyHUD(FText::FromString(FString::Printf(TEXT("%s is down, %s. %s left to help them up."), *FallenName,
			*QRFallen::Way(Body->GetActorLocation(), GetActorLocation()), *QRFallen::Clock(Left))), EQRNote::Refused);
	}
}

void AQRFallenMark::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority()) return;
	AQRCharacter* Body = Fallen.Get();
	if (!Body || !Body->Survival || !Body->Survival->bIsDead)
	{
		Destroy();   // they left the game, or are up already
		return;
	}
	StayWith(*Body);
	AQRGameMode* Mode = GetWorld()->GetAuthGameMode<AQRGameMode>();
	if (!AnyoneUp(GetWorld()))
	{
		if (Mode) Mode->EverybodyFell();
		return;
	}

	if (AQRCharacter* By = Helper.Get())
	{
		if (!QRDowned::Holds(QRFallen::IsUp(By), FVector::Dist(By->GetActorLocation(), GetActorLocation()),
			By->GetVelocity().Size2D(), By->SecondsSinceHurt()))
		{
			LetGo(TEXT("You let go of %s. Stay close and keep still."));
			return;
		}
		Done += DeltaSeconds;
		if (Done >= QRDowned::Help(Support)) GetUp();
		return;   // the bleeding is held meanwhile
	}

	// The helper left the game in the middle of it.
	if (bHelped) LetGo(TEXT(""));

	const double Before = Left;
	Left -= DeltaSeconds;
	if (Left <= 0.0)
	{
		if (Mode) Mode->GiveUpFallen(Body);
		return;
	}
	if (QRDowned::TellsAt(Before, Left)) TellOthers();
}

// A body can slide down a slope. The mark goes after it, so the hand finds it
// where it lies.
void AQRFallenMark::StayWith(const AQRCharacter& Body)
{
	const USkeletalMeshComponent* Limbs = Body.GetMesh();
	if (Helper.IsValid() || !Limbs || !Limbs->IsSimulatingPhysics()) return;
	const FVector Lies = Limbs->Bounds.Origin;
	if (FVector::Dist(Lies, GetActorLocation()) < 60.0 || FVector::Dist(Lies, Body.GetActorLocation()) > 2500.0) return;
	SetActorLocation(Lies);
}

bool AQRFallenMark::CanInteract_Implementation(AQRCharacter* By) const
{
	return Fallen && By && By != Fallen.Get() && !bHelped;
}

FText AQRFallenMark::GetInteractPrompt_Implementation(AQRCharacter* /*By*/) const
{
	return FText::FromString(bHelped ? FString::Printf(TEXT("%s is being helped"), *FallenName)
		: FString::Printf(TEXT("Help %s up"), *FallenName));
}

void AQRFallenMark::Interact_Implementation(AQRCharacter* By)
{
	if (!HasAuthority() || !Fallen || !QRFallen::IsUp(By) || Helper.IsValid()) return;
	Helper = By;
	bHelped = true;
	Done = 0.0;
	Aid = NAME_None;
	Support = 0.0;
	for (const QRDowned::FAid& One : QRDowned::Aids)
	{
		const FName Id(ANSI_TO_TCHAR(One.Item));
		if (!By->Inventory || By->Inventory->CountItem(Id) <= 0) continue;
		Aid = Id;
		Support = One.Support;
		break;
	}
	const double Seconds = QRDowned::Help(Support);
	By->NotifyHUD(FText::FromString(FString::Printf(TEXT("You help %s. Stay with them for %d seconds."), *FallenName, FMath::CeilToInt32(Seconds))));
	Fallen->Client_FallenHelp(NameOf(*By), float(Seconds), float(Left));
}

void AQRFallenMark::LetGo(const TCHAR* Why)
{
	if (AQRCharacter* By = Helper.Get())
	{
		By->NotifyHUD(FText::FromString(FString(Why).Replace(TEXT("%s"), *FallenName)), EQRNote::Refused);
	}
	Helper = nullptr;
	bHelped = false;
	if (Fallen) Fallen->Client_FallenHelp(FString(), 0.0f, float(Left));
}

void AQRFallenMark::GetUp()
{
	AQRCharacter* Body = Fallen.Get();
	AQRCharacter* By = Helper.Get();
	if (!Body || !By) return;
	if (!Aid.IsNone() && By->Inventory) By->Inventory->TryRemoveItem(Aid, 1);
	const float Health = Body->Survival->MaxHealth * float(QRDowned::HealthAfter(Support));
	// Up where they lie, with the feet on the ground.
	FVector Up = Body->GetActorLocation();
	FHitResult Floor;
	FCollisionQueryParams Skip(SCENE_QUERY_STAT(QRFallenUp), false, Body);
	Skip.AddIgnoredActor(this);
	Skip.AddIgnoredActor(By);
	if (FVector::Dist2D(Up, GetActorLocation()) > 150.0 && GetWorld()->LineTraceSingleByChannel(Floor, GetActorLocation() + FVector(0.0, 0.0, 60.0),
		GetActorLocation() - FVector(0.0, 0.0, 400.0), ECC_WorldStatic, Skip))
		Up = Floor.ImpactPoint + FVector(0.0, 0.0, Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.0);
	Body->Revive(Up, Body->GetActorRotation());
	Body->Survival->Health = Health;
	Body->Survival->OnHealthChanged.Broadcast(Health);
	Body->NotifyHUD(FText::FromString(FString::Printf(TEXT("%s got you back on your feet."), *NameOf(*By))), EQRNote::Good);
	By->NotifyHUD(FText::FromString(FString::Printf(TEXT("%s is up again."), *FallenName)), EQRNote::Good);
	Destroy();
}
