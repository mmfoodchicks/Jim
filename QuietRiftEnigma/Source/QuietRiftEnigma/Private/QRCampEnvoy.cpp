#include "QRCampEnvoy.h"
#include "QRCampPeople.h"
#include "QRCharacter.h"
#include "QRCivilianReactionComponent.h"
#include "QRColonyBoardComponent.h"
#include "QRFactionCamp.h"
#include "QRMissionSheetWidget.h"
#include "QRNPCBrainComponent.h"
#include "QRSurvivalComponent.h"
#include "NavigationInvokerComponent.h"
#include "Net/UnrealNetwork.h"

AQRCampEnvoy::AQRCampEnvoy()
{
	// A guest sees them turn to whoever speaks.
	SetReplicateMovement(true);
}

void AQRCampEnvoy::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRCampEnvoy, Camp);
}

void AQRCampEnvoy::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority()) return;
	// They hold one spot: no walking ground needed, and a raid on somebody
	// else's camp is not theirs to run from.
	if (NavInvoker) NavInvoker->Deactivate();
	if (Reaction) Reaction->SetComponentTickEnabled(false);
	if (Brain) Brain->OrderHold(GetActorLocation());
	if (Survival && !Survival->PreDamageFilter)
	{
		TWeakObjectPtr<AQRCampEnvoy> WeakThis(this);
		Survival->PreDamageFilter = [WeakThis](float Amount, AActor* Causer) -> float
		{
			AQRCampEnvoy* Self = WeakThis.Get();
			if (Self && Cast<APawn>(Causer))
			{
				AQRCharacter* Player = Cast<AQRCharacter>(Causer);
				Self->HurtBy = Player;
				Self->HurtAt = Self->GetWorld()->GetTimeSeconds();
				if (Player && Self->Camp)
				{
					Self->Camp->EnvoyHurt(Player);
					// Their guards stand a few steps away.
					if (Self->Camp->Folk) Self->Camp->Folk->Shout(Player, Self->GetActorLocation());
				}
			}
			return Amount;
		};
	}
}

EQRNPCUniform AQRCampEnvoy::ComputeUniform() const
{
	switch (Camp ? Camp->Kind() : QRCamp::Kind::Commonwealth)
	{
	case QRCamp::Kind::Science:    return EQRNPCUniform::Medic;     // pale shirt
	case QRCamp::Kind::Engineers:  return EQRNPCUniform::Worker;    // tool pouches
	case QRCamp::Kind::Scavengers: return EQRNPCUniform::Scout;     // pouches and a cap
	default:                       return EQRNPCUniform::Civilian;
	}
}

bool AQRCampEnvoy::CanTalk() const
{
	return Camp && Survival && !Survival->bIsDead && Camp->Stance() != EQRFactionStance::AtWar;
}

bool AQRCampEnvoy::CanInteract_Implementation(AQRCharacter* By) const
{
	return By && CanTalk();
}

FText AQRCampEnvoy::GetInteractPrompt_Implementation(AQRCharacter* /*By*/) const
{
	if (!Camp) return NSLOCTEXT("QR", "EnvoyTalk", "Talk");
	if (CanTalk() && UQRMissionSheetWidget::NoteOf(this, this))
		return FText::Format(NSLOCTEXT("QR", "EnvoyAsks", "Talk    /    {0}    /    They want something from you"), FText::FromString(Camp->Title()));
	return FText::Format(CanTalk()
		? NSLOCTEXT("QR", "EnvoyTalkTo", "Talk    /    {0}")
		: NSLOCTEXT("QR", "EnvoyRefuses", "They will not talk to you    /    {0}"),
		FText::FromString(Camp->Title()));
}

void AQRCampEnvoy::Interact_Implementation(AQRCharacter* By)
{
	if (!HasAuthority() || !By || !CanTalk()) return;
	Camp->NoteContact();
	const FVector Towards = By->GetActorLocation() - GetActorLocation();
	if (!Towards.IsNearlyZero()) SetActorRotation(FRotator(0.0f, Towards.Rotation().Yaw, 0.0f));
	if (UQRColonyRelayComponent* Relay = UQRColonyRelayComponent::For(By)) Relay->Client_OpenParley(this);
}

void AQRCampEnvoy::OnNPCDied()
{
	Super::OnNPCDied();
	if (!HasAuthority() || !Camp) return;
	Camp->EnvoyDied(GetWorld()->GetTimeSeconds() - HurtAt <= QRCamp::BlameSeconds ? HurtBy.Get() : nullptr);
}
