#include "QRMissionStranger.h"
#include "QRCampRules.h"
#include "QRCharacter.h"
#include "QRColonyBoardComponent.h"
#include "QRMissionQuests.h"
#include "QRMissionTaskRules.h"
#include "QRNPCBrainComponent.h"
#include "QRSurvivalComponent.h"
#include "Net/UnrealNetwork.h"

namespace QRMissionStrangers
{
	// Sent by the capital with a contract, not somebody in need.
	static bool IsCourier(FName Quest)
	{
		const QRContract::Case* Case = QRContract::CaseOf(TCHAR_TO_UTF8(*Quest.ToString()));
		return Case && Case->With == QRContract::Side::Concordat;
	}
}

AQRMissionStranger::AQRMissionStranger()
{
	SetReplicateMovement(true);
}

void AQRMissionStranger::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRMissionStranger, Quest);
	DOREPLIFETIME(AQRMissionStranger, Called);
	DOREPLIFETIME(AQRMissionStranger, Mood);
}

void AQRMissionStranger::Setup(FName InQuest, const FString& InName)
{
	Quest = InQuest;
	Called = InName;
	DisplayName = FText::FromString(InName);
}

// They wear the capital's dark kit, so nobody wonders who is asking.
EQRNPCUniform AQRMissionStranger::ComputeUniform() const
{
	return QRMissionStrangers::IsCourier(Quest) ? EQRNPCUniform::Raider : Super::ComputeUniform();
}

void AQRMissionStranger::SetMood(EMood Now)
{
	if (Mood == Now) return;
	Mood = Now;
	ForceNetUpdate();
}

void AQRMissionStranger::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority() || !Survival || Survival->PreDamageFilter) return;
	// Days without food, and it shows. The capital feeds its couriers.
	if (!QRMissionStrangers::IsCourier(Quest)) Survival->DrainHealth(Survival->MaxHealth * (1.0f - QRCamp::NewcomerHealth));
	TWeakObjectPtr<AQRMissionStranger> WeakThis(this);
	Survival->PreDamageFilter = [WeakThis](float Amount, AActor* Causer) -> float
	{
		AQRMissionStranger* Self = WeakThis.Get();
		if (Self && Cast<APawn>(Causer))
		{
			Self->HurtBy = Cast<AQRCharacter>(Causer);
			Self->HurtAt = Self->GetWorld()->GetTimeSeconds();
		}
		return Amount;
	};
}

void AQRMissionStranger::WalkOff(const FVector& AwayFrom)
{
	if (!HasAuthority() || Mood == Leaves) return;
	SetMood(Leaves);
	const FVector Here = GetActorLocation();
	FVector Out = (Here - AwayFrom).GetSafeNormal2D();
	if (Out.IsNearlyZero()) Out = GetActorForwardVector().GetSafeNormal2D();
	if (Brain) Brain->OrderHold(Here + Out * 12000.0);
	SetLifeSpan(70.0f);
}

bool AQRMissionStranger::CanInteract_Implementation(AQRCharacter* By) const
{
	return By && Mood != Leaves && Survival && !Survival->bIsDead;
}

FText AQRMissionStranger::GetInteractPrompt_Implementation(AQRCharacter* /*By*/) const
{
	const FText Who = FText::FromString(Called);
	switch (Mood)
	{
	case Follows: return FText::Format(NSLOCTEXT("QR", "StrangerWait", "Ask {0} to wait here"), Who);
	case Waits:   return FText::Format(NSLOCTEXT("QR", "StrangerCome", "Ask {0} to come along"), Who);
	case Leaves:  return NSLOCTEXT("QR", "StrangerGone", "They are leaving");
	default:
		return FText::Format(QRTask::KindOf(TCHAR_TO_UTF8(*Quest.ToString())) >= 0 ? NSLOCTEXT("QR", "StrangerFound", "Talk to {0}    /    Alone out here")
			: NSLOCTEXT("QR", "StrangerAsk", "Talk to {0}    /    Somebody at the fence"), Who);
	}
}

void AQRMissionStranger::Interact_Implementation(AQRCharacter* By)
{
	if (!HasAuthority() || !By || Mood == Leaves || !Survival || Survival->bIsDead) return;
	const FVector Towards = By->GetActorLocation() - GetActorLocation();
	if (!Towards.IsNearlyZero()) SetActorRotation(FRotator(0.0f, float(Towards.Rotation().Yaw), 0.0f));
	if (Mood == Asks)
	{
		// They have their answer and wait for what comes of it.
		if (const UQRMissionQuests* Quests = UQRMissionQuests::Get(this); Quests && !Quests->AsksFor(Quest))
		{
			By->NotifyHUD(FText::Format(NSLOCTEXT("QR", "StrangerWaits", "{0}: \"I am waiting. You know what for.\""), FText::FromString(Called)));
			return;
		}
		if (UQRColonyRelayComponent* Relay = UQRColonyRelayComponent::For(By)) Relay->Client_OpenQuest(Quest);
		return;
	}
	if (!Brain) return;
	if (Mood == Follows)
	{
		Brain->OrderHold(GetActorLocation());
		SetMood(Waits);
	}
	else
	{
		Brain->OrderFollow(By);
		SetMood(Follows);
	}
}

void AQRMissionStranger::OnNPCDied()
{
	Super::OnNPCDied();
	if (!HasAuthority() || Mood == Leaves) return;
	const AQRCharacter* Killer = GetWorld()->GetTimeSeconds() - HurtAt <= QRCamp::BlameSeconds ? HurtBy.Get() : nullptr;
	if (UQRMissionQuests* Quests = UQRMissionQuests::Get(this)) Quests->StrangerDied(*this, Killer);
}
