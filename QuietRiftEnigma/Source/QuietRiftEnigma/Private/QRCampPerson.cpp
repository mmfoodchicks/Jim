#include "QRCampPerson.h"
#include "QRCampHomeRules.h"
#include "QRCampPeople.h"
#include "QRCharacter.h"
#include "QRCivilianReactionComponent.h"
#include "QRFactionCamp.h"
#include "QRGameMode.h"
#include "QRRaidPartyAI.h"
#include "QRSurvivalComponent.h"
#include "NavigationInvokerComponent.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

AQRCampPerson::AQRCampPerson()
{
	SetReplicateMovement(true);
}

void AQRCampPerson::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRCampPerson, Camp);
	DOREPLIFETIME(AQRCampPerson, PartId);
	DOREPLIFETIME(AQRCampPerson, bPeaceful);
}

void AQRCampPerson::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority()) return;
	// They walk straight and round things without a map of the ground, and a
	// raid on somebody else's camp is not theirs to run from.
	if (NavInvoker) NavInvoker->Deactivate();
	if (Reaction) Reaction->SetComponentTickEnabled(false);
	if (!Survival || Survival->PreDamageFilter) return;
	TWeakObjectPtr<AQRCampPerson> WeakThis(this);
	Survival->PreDamageFilter = [WeakThis](float Amount, AActor* Causer) -> float
	{
		AQRCampPerson* Self = WeakThis.Get();
		if (!Self || !Cast<APawn>(Causer)) return Amount;
		AQRCharacter* Player = Cast<AQRCharacter>(Causer);
		Self->HurtBy = Player;
		Self->HurtAt = Self->GetWorld()->GetTimeSeconds();
		if (UQRRaidPartyAI* Fighter = Self->FindComponentByClass<UQRRaidPartyAI>()) Fighter->HurtBy(Causer);
		if (Player && Self->Camp && Self->Camp->Folk) Self->Camp->Folk->Hurt(*Self, Player);
		return Amount;
	};
}

EQRNPCUniform AQRCampPerson::ComputeUniform() const
{
	const QRCamp::Kind Kind = Camp ? Camp->Kind() : QRCamp::Kind::Commonwealth;
	// Whoever shoots at sight wears the raiders' dark kit: seen from far off.
	if (!QRCamp::Talks(Kind) && Part() != EPart::Walker) return EQRNPCUniform::Raider;
	if (Part() != EPart::Walker) return EQRNPCUniform::Guard;
	switch (Kind)
	{
	case QRCamp::Kind::Science:   return EQRNPCUniform::Medic;
	case QRCamp::Kind::Engineers: return EQRNPCUniform::Worker;
	default:                      return Number % 2 ? EQRNPCUniform::Worker : EQRNPCUniform::Civilian;
	}
}

bool AQRCampPerson::CanInteract_Implementation(AQRCharacter* By) const
{
	return By && Camp && bPeaceful && Survival && !Survival->bIsDead;
}

FText AQRCampPerson::GetInteractPrompt_Implementation(AQRCharacter* By) const
{
	if (!Camp || (Survival && Survival->bIsDead)) return FText::GetEmpty();
	const FText Place = FText::FromString(Camp->Title());
	FText Who;
	switch (Part())
	{
	case EPart::Leader:
		Who = Camp->Kind() == QRCamp::Kind::Concordat ? FText::FromString(ANSI_TO_TCHAR(QRCampHome::ImrieName))
			: FText::Format(NSLOCTEXT("QR", "CampLeaderWho", "Who leads the {0}"), Place);
		break;
	case EPart::Guard: Who = FText::Format(NSLOCTEXT("QR", "CampGuardWho", "Guard    /    {0}"), Place); break;
	default:           Who = Place; break;
	}
	return CanInteract_Implementation(By) ? FText::Format(NSLOCTEXT("QR", "CampPersonTalk", "Talk    /    {0}"), Who) : Who;
}

void AQRCampPerson::Interact_Implementation(AQRCharacter* By)
{
	if (!HasAuthority() || !CanInteract_Implementation(By)) return;
	const FVector Towards = By->GetActorLocation() - GetActorLocation();
	if (!Towards.IsNearlyZero()) SetActorRotation(FRotator(0.0f, Towards.Rotation().Yaw, 0.0f));
	const char* Words = nullptr;
	const int32 Row = Camp->KindId;
	const AQRGameMode* Mode = GetWorld()->GetAuthGameMode<AQRGameMode>();
	if (Row >= QRCampHome::TalkCount) Words = QRCampHome::Sour;       // the capital, on terms
	else if (Camp->Stance() == EQRFactionStance::Hostile) Words = QRCampHome::Sour;
	else if (Part() == EPart::Leader) Words = QRCampHome::Talks[Row].Leader;
	else if (Part() == EPart::Guard) Words = QRCampHome::Talks[Row].Guard[(Number + Said) % 2];
	else if (Mode && Mode->IsCurrentlyNight()) Words = QRCampHome::AtNight;
	else Words = QRCampHome::Talks[Row].Walker[(Number + Said) % 3];
	++Said;
	Camp->NoteContact();
	By->NotifyHUD(FText::FromString(FString(TEXT("\"")) + ANSI_TO_TCHAR(Words) + TEXT("\"")));
}

void AQRCampPerson::OnNPCDied()
{
	Super::OnNPCDied();
	if (!HasAuthority() || !Camp || !Camp->Folk) return;
	Camp->Folk->Lost(*this, GetWorld()->GetTimeSeconds() - HurtAt <= QRCamp::BlameSeconds ? HurtBy.Get() : nullptr);
}
