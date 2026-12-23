#include "QRCaptive.h"
#include "QRCaptiveDirector.h"
#include "QRCampRules.h"
#include "QRCharacter.h"
#include "QRCivilianReactionComponent.h"
#include "QRColonyBoardComponent.h"
#include "QRSurvivalComponent.h"
#include "NavigationInvokerComponent.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

AQRCaptive::AQRCaptive()
{
	SetReplicateMovement(true);
}

void AQRCaptive::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRCaptive, WhoId);
	DOREPLIFETIME(AQRCaptive, StateId);
	DOREPLIFETIME(AQRCaptive, Offers);
	DOREPLIFETIME(AQRCaptive, Called);
	DOREPLIFETIME(AQRCaptive, FromCamp);
}

void AQRCaptive::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority()) return;
	// They follow on foot, straight and round things.
	if (NavInvoker) NavInvoker->Deactivate();
	if (Reaction) Reaction->SetComponentTickEnabled(false);
	if (!Survival || Survival->PreDamageFilter) return;
	TWeakObjectPtr<AQRCaptive> WeakThis(this);
	Survival->PreDamageFilter = [WeakThis](float Amount, AActor* Causer) -> float
	{
		AQRCaptive* Self = WeakThis.Get();
		if (Self && Cast<APawn>(Causer))
		{
			Self->HurtBy = Cast<AQRCharacter>(Causer);
			Self->HurtAt = Self->GetWorld()->GetTimeSeconds();
		}
		return Amount;
	};
}

FString AQRCaptive::Title() const
{
	const FString What = ANSI_TO_TCHAR(QRCaptive::Name(Who()));
	if (Who() == QRCaptive::Who::Director) return What;
	return Called.IsEmpty() ? What : FString::Printf(TEXT("%s, %s"), *Called, *(What.Left(1).ToLower() + What.Mid(1)));
}

bool AQRCaptive::CanTalk() const
{
	return Offers != 0 && Survival && !Survival->bIsDead;
}

bool AQRCaptive::CanInteract_Implementation(AQRCharacter* By) const
{
	return By && CanTalk();
}

FText AQRCaptive::GetInteractPrompt_Implementation(AQRCharacter* /*By*/) const
{
	const FText Name = FText::FromString(Title());
	switch (Stands())
	{
	case QRCaptive::State::Leaving: return NSLOCTEXT("QR", "CaptiveGone", "They are leaving");
	case QRCaptive::State::Held:    return FText::Format(NSLOCTEXT("QR", "CaptiveHeld", "Talk    /    {0}    /    Held here"), Name);
	case QRCaptive::State::Along:   return FText::Format(NSLOCTEXT("QR", "CaptiveAlong", "Talk    /    {0}    /    Coming along"), Name);
	default: break;
	}
	return Who() == QRCaptive::Who::LockedUp
		? FText::Format(NSLOCTEXT("QR", "CaptiveLocked", "Talk    /    {0}"), Name)
		: FText::Format(NSLOCTEXT("QR", "CaptiveBeaten", "Talk    /    {0}    /    Has put the gun down"), Name);
}

void AQRCaptive::Interact_Implementation(AQRCharacter* By)
{
	if (!HasAuthority() || !By || !CanTalk()) return;
	const FVector Towards = By->GetActorLocation() - GetActorLocation();
	if (!Towards.IsNearlyZero()) SetActorRotation(FRotator(0.0f, Towards.Rotation().Yaw, 0.0f));
	if (UQRColonyRelayComponent* Relay = UQRColonyRelayComponent::For(By)) Relay->Client_OpenParley(this);
}

void AQRCaptive::OnNPCDied()
{
	Super::OnNPCDied();
	if (!HasAuthority()) return;
	AQRCharacter* Killer = GetWorld()->GetTimeSeconds() - HurtAt <= QRCamp::BlameSeconds ? HurtBy.Get() : nullptr;
	if (UQRCaptiveDirector* Director = UQRCaptiveDirector::Get(this)) Director->Died(*this, Killer);
}
