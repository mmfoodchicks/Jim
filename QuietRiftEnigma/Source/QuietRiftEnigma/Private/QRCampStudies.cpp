// The three small studies a Research Bench proposes. The rules and which
// reading speaks for which study are in QRStudyRules.h; the list itself sits on
// UQRResearchComponent, where guests can read it.
#include "QRCampLife.h"
#include "QRGameMode.h"
#include "QRMissionDirector.h"
#include "QRMissionErrand.h"
#include "QRMissionMeasure.h"
#include "QRMissionQuests.h"
#include "QRResearchComponent.h"
#include "QRStudyRules.h"

static_assert(QRStudy::Three == 3, "the text on the bench says three");

void UQRMissionQuests::StudiesAsked(TArray<FName>& Out) const
{
	for (const TSharedPtr<FQRErrand>& E : Open)
		if (E && !E->bOver && E->Saved.Id == TEXT("PT_MICRO_RESEARCH_STUDY")) Out.AddUnique(E->Saved.Item);
}

void UQRCampLife::StudyHours()
{
	const AQRGameMode* GM = Mode();
	UQRResearchComponent* Desk = GM->Research;
	if (!Desk || GM->IsWorldBuildActive()) return;
	Desk->bStudyChoice = !GM->bCreativeMode;
	if (GM->bCreativeMode) return;

	const auto Open = [Desk](FName Id)
	{
		const QRMicro::Def* Def = QRMicro::Find(std::string_view(TCHAR_TO_UTF8(*Id.ToString())));
		return Def && QRMicro::CanBuy(*Def, Desk->GetMicroResearchStacks(Id), Desk->IsMicroPaid(Id));
	};
	// Reading the whole board of requests each second would be a waste.
	if (--AskedIn <= 0)
	{
		AskedIn = 8;
		TArray<FName> Asked;
		if (GM->MissionDirector) GM->MissionDirector->StudiesAsked(Asked);
		if (const UQRMissionQuests* Quests = UQRMissionQuests::Get(this)) Quests->StudiesAsked(Asked);
		Asked.RemoveAll([&Open](FName Id) { return !Open(Id); });
		if (Desk->StudiesAsked != Asked) Desk->StudiesAsked = MoveTemp(Asked);
	}

	// One of the three was paid for: the bench thinks of three new ones.
	if (Desk->StudyOffers.IsEmpty() || Desk->StudyOffers.ContainsByPredicate([&Open](FName Id) { return !Open(Id); })) DrawStudies();
}

void UQRCampLife::DrawStudies()
{
	UQRResearchComponent* Desk = Mode()->Research;
	QRMissionMeasure::FColony Colony;
	const bool bCamp = QRMissionMeasure::FromCamp(this, Colony);
	std::array<QRStudy::FState, QRStudy::Count> All{};
	for (int32 I = 0; I < QRStudy::Count; ++I)
	{
		const QRMicro::Def& Def = QRMicro::Table[I];
		const FName Id(ANSI_TO_TCHAR(Def.Id));
		QRStudy::FState& One = All[I];
		One.bOpen = QRMicro::CanBuy(Def, Desk->GetMicroResearchStacks(Id), Desk->IsMicroPaid(Id));
		One.bBefore = Desk->StudyOffers.Contains(Id);
		const QRStudy::FFit* Fit = One.bOpen && bCamp ? QRStudy::FitOf(Def.Id) : nullptr;
		if (!Fit) continue;
		One.bLack = *Fit->Lack && QRMissionMeasure::Holds(Colony, Fit->Lack, true);
		One.bBuilt = *Fit->Built && QRMissionMeasure::Holds(Colony, Fit->Built, true);
	}
	const QRStudy::FList Now = QRStudy::Draw(All, { FMath::FRand(), FMath::FRand(), FMath::FRand() });
	Desk->StudyOffers.Reset();
	Desk->StudyWhy.Reset();
	for (const QRStudy::FPick& Pick : Now)
	{
		if (Pick.Study < 0) continue;
		Desk->StudyOffers.Add(FName(ANSI_TO_TCHAR(QRMicro::Table[Pick.Study].Id)));
		Desk->StudyWhy.Add(uint8(Pick.Why));
	}
}

bool UQRCampLife::OtherStudies()
{
	UQRResearchComponent* Desk = Mode() ? Mode()->Research.Get() : nullptr;
	if (!Desk || !Desk->bStudyChoice || Desk->StudyOthersLeft <= 0) return false;
	--Desk->StudyOthersLeft;
	DrawStudies();
	return true;
}

void UQRCampLife::StudyDay()
{
	if (UQRResearchComponent* Desk = Mode()->Research)
		Desk->StudyOthersLeft = FMath::RoundToInt32(QRStudy::OthersADay * Desk->StatScalar(FName(TEXT("StudyLists"))));
}
