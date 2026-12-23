#include "QRRefugee.h"
#include "QRCharacter.h"
#include "QRColonyBoardComponent.h"
#include "QRNeighbourDirector.h"
#include "QRSurvivalComponent.h"
#include "Net/UnrealNetwork.h"

AQRRefugee::AQRRefugee()
{
	SetReplicateMovement(true);
}

void AQRRefugee::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRRefugee, FromCamp);
	DOREPLIFETIME(AQRRefugee, Reason);
	DOREPLIFETIME(AQRRefugee, GroupCount);
	DOREPLIFETIME(AQRRefugee, Called);
	DOREPLIFETIME(AQRRefugee, bLeaving);
}

void AQRRefugee::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority() || !Survival || Survival->PreDamageFilter) return;
	// Hungry and footsore, and it shows: the medic has work if they stay.
	Survival->DrainHealth(Survival->MaxHealth * (1.0f - QRCamp::NewcomerHealth));
	TWeakObjectPtr<AQRRefugee> WeakThis(this);
	Survival->PreDamageFilter = [WeakThis](float Amount, AActor* Causer) -> float
	{
		AQRRefugee* Self = WeakThis.Get();
		if (Self && Cast<APawn>(Causer))
		{
			Self->HurtBy = Cast<AQRCharacter>(Causer);
			Self->HurtAt = Self->GetWorld()->GetTimeSeconds();
		}
		return Amount;
	};
}

bool AQRRefugee::CanTalk() const
{
	return !bLeaving && Survival && !Survival->bIsDead;
}

bool AQRRefugee::CanInteract_Implementation(AQRCharacter* By) const
{
	return By && CanTalk();
}

FText AQRRefugee::GetInteractPrompt_Implementation(AQRCharacter* /*By*/) const
{
	if (!bLeaving && !Called.IsEmpty())
		return FText::Format(NSLOCTEXT("QR", "RefugeeOurs", "Talk    /    {0}, who used to live here"), FText::FromString(Called));
	return bLeaving ? NSLOCTEXT("QR", "RefugeeGone", "They are leaving")
		: NSLOCTEXT("QR", "RefugeeTalk", "Talk    /    Somebody who wants to stay");
}

void AQRRefugee::Interact_Implementation(AQRCharacter* By)
{
	if (!HasAuthority() || !By || !CanTalk()) return;
	const FVector Towards = By->GetActorLocation() - GetActorLocation();
	if (!Towards.IsNearlyZero()) SetActorRotation(FRotator(0.0f, Towards.Rotation().Yaw, 0.0f));
	if (UQRColonyRelayComponent* Relay = UQRColonyRelayComponent::For(By)) Relay->Client_OpenParley(this);
}

void AQRRefugee::OnNPCDied()
{
	Super::OnNPCDied();
	if (!HasAuthority() || bLeaving) return;
	AQRCharacter* Killer = GetWorld()->GetTimeSeconds() - HurtAt <= QRCamp::BlameSeconds ? HurtBy.Get() : nullptr;
	if (UQRNeighbourDirector* Director = UQRNeighbourDirector::Get(this)) Director->LostOne(this, Killer);
}
