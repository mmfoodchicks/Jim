// What the camp is known for, and what the crew thinks of that. The table and
// the numbers are in QRCreedRules.h; the vector is the colony leader's, saved
// with them, and quests and captives move it as well.
#include "QRCampLife.h"
#include "QRColonyStateComponent.h"
#include "QRCreedRules.h"
#include "QRGameMode.h"
#include "QRLeaderComponent.h"
#include "QRMissionQuestRules.h"
#include "QRNPCColonist.h"
#include "QRPeople.h"
#include "QRResearchComponent.h"

static_assert(int(std::size(QRQuest::Axes)) == QRCreed::Axes && int(QRQuest::Axis::Remnant) == QRCreed::Remnant && int(QRQuest::Axis::Isolation) == QRCreed::Isolation);

namespace QRCreedWork
{
	static bool Read(const AQRGameMode* GM, float (&Out)[QRCreed::Axes])
	{
		const UQRLeaderComponent* Leader = GM ? GM->ColonyLeader.Get() : nullptr;
		if (!Leader || Leader->CampPolicyVector.Num() < QRCreed::Axes) return false;
		for (int32 I = 0; I < QRCreed::Axes; ++I) Out[I] = Leader->CampPolicyVector[I];
		return true;
	}
	static QRCreed::FHeart HeartOf(const AQRNPCColonist& Who) { return QRCreed::HeartOf(QRPeople::NameOf(Who)); }
	static FString Listed(const TArray<FString>& Names)
	{
		if (Names.Num() > 3) return FString::Printf(TEXT("%s, %s and %d more"), *Names[0], *Names[1], Names.Num() - 2);
		return Names.Num() < 2 ? (Names.Num() ? Names[0] : FString())
			: Names.Num() == 2 ? Names[0] + TEXT(" and ") + Names[1] : Names[0] + TEXT(", ") + Names[1] + TEXT(" and ") + Names[2];
	}
	static FString Capital(const FString& Line) { return Line.Left(1).ToUpper() + Line.Mid(1); }
}

float UQRCampLife::FitOf(const AQRNPCColonist& Who) const
{
	const AQRGameMode* GM = Mode();
	float Camp[QRCreed::Axes];
	return GM && !GM->bCreativeMode && QRCreedWork::Read(GM, Camp) ? QRCreed::Fit(QRCreedWork::HeartOf(Who), Camp) : 0.0f;
}

// "here it's always one person giving the orders, and I've had enough of it"
FString UQRCampLife::Quarrel(const AQRNPCColonist& Who) const
{
	const AQRGameMode* GM = Mode();
	float Camp[QRCreed::Axes];
	if (!GM || !QRCreedWork::Read(GM, Camp)) return FString();
	const QRCreed::FQuarrel Out = QRCreed::QuarrelOf(QRCreedWork::HeartOf(Who), Camp);
	return Out.Axis < 0 ? FString() : FString::Printf(TEXT("here it's always %s, and I've had enough of it"), UTF8_TO_TCHAR(QRCreed::Words(Out.Axis, Camp[Out.Axis])));
}

// What would change their mind, as an order: "Care more about taking people in".
FString UQRCampLife::Amends(const AQRNPCColonist& Who) const
{
	const AQRGameMode* GM = Mode();
	float Camp[QRCreed::Axes];
	if (!GM || !QRCreedWork::Read(GM, Camp)) return FString();
	const QRCreed::FQuarrel Out = QRCreed::QuarrelOf(QRCreedWork::HeartOf(Who), Camp);
	return Out.Axis < 0 ? FString() : FString::Printf(TEXT("Care %s about %s"), Out.bMore ? TEXT("more") : TEXT("less"), UTF8_TO_TCHAR(QRCreed::Words(Out.Axis, 1.0f)));
}

void UQRCampLife::Deed(QRCreed::EDeed What)
{
	const AQRGameMode* GM = Mode();
	UQRLeaderComponent* Leader = GM ? GM->ColonyLeader.Get() : nullptr;
	if (!Leader || GM->bCreativeMode) return;
	const QRCreed::FDeed& Row = QRCreed::Deeds[int32(What)];
	for (const QRCreed::FMove& Each : { Row.First, Row.Second })
		if (Each.Points != 0.0f && Leader->CampPolicyVector.IsValidIndex(Each.Axis))
			Leader->CampPolicyVector[Each.Axis] = FMath::Clamp(Leader->CampPolicyVector[Each.Axis] + Each.Points * QRQuest::CompassStep, -1.0f, 1.0f);
}

void UQRCampLife::HandleTech(FName Id)
{
	// The first nodes come by picking things up; nobody calls that science.
	if (!Id.ToString().StartsWith(TEXT("TN_PRIM"))) Deed(QRCreed::EDeed::Researched);
}

// Whoever moved it, a quest, a captive or a deed: people talk about a big step.
void UQRCampLife::CreedHours()
{
	const AQRGameMode* GM = Mode();
	float Now[QRCreed::Axes];
	if (GM->bCreativeMode || !QRCreedWork::Read(GM, Now)) return;
	if (GM->Research) GM->Research->OnTechNodeUnlocked.AddUniqueDynamic(this, &UQRCampLife::HandleTech);
	const TArray<AQRNPCColonist*> People = Crew();
	if (CreedSeen.Num() == QRCreed::Axes)
		for (int32 Axis = 0; Axis < QRCreed::Axes; ++Axis)
		{
			const float Step = Now[Axis] - CreedSeen[Axis];
			if (FMath::Abs(Step) < QRCreed::NoticedFrom) continue;
			TArray<FString> Glad, Cross;
			for (const AQRNPCColonist* Person : People)
			{
				const float Cares = QRCreed::Cares(QRCreedWork::HeartOf(*Person), Axis) * Step;
				if (Cares == 0.0f) continue;
				(Cares > 0.0f ? Glad : Cross).Add(Person->DisplayName.ToString());
				if (UQRColonyStateComponent* Colony = GM->ColonyState)
					for (FQRSurvivorRecord& Record : Colony->SurvivorRecords)
						if (Record.SurvivorId == Person->GetFName())
							Record.Morale = FMath::Clamp(Record.Morale + (Cares > 0.0f ? QRCreed::DeedMorale : -QRCreed::DeedMorale), 0.0f, 100.0f);
			}
			if (Glad.IsEmpty() && Cross.IsEmpty()) continue;
			FString Line = QRCreedWork::Capital(QRPeople::Wide(QRCreed::Words(Axis, Step))) + TEXT(":");
			if (!Glad.IsEmpty()) Line += TEXT(" ") + QRCreedWork::Listed(Glad) + (Glad.Num() > 1 ? TEXT(" like it.") : TEXT(" likes it."));
			if (!Cross.IsEmpty()) Line += TEXT(" ") + QRCreedWork::Listed(Cross) + (Cross.Num() > 1 ? TEXT(" don't.") : TEXT(" doesn't."));
			Tell(Line);
		}
	CreedSeen = TArray<float>(Now, QRCreed::Axes);
	// The leader's own card reads it as one number.
	float Sum = 0.0f;
	for (const AQRNPCColonist* Person : People) Sum += QRCreed::Fit(QRCreedWork::HeartOf(*Person), Now);
	GM->ColonyLeader->CampAlignmentScore = People.IsEmpty() ? 0.0f : Sum / People.Num();
}

void UQRCampLife::CreedDay(int32 Days)
{
	const AQRGameMode* GM = Mode();
	if (!GM->ColonyLeader || GM->bCreativeMode) return;
	const float Kept = FMath::Pow(QRCreed::KeptPerDay, float(FMath::Min(Days, 30)));
	for (float& Each : GM->ColonyLeader->CampPolicyVector) Each *= Kept;
	// Fading is no deed.
	for (float& Each : CreedSeen) Each *= Kept;
}

FString UQRCampLife::CreedLine(const AQRNPCColonist& Who) const
{
	const QRCreed::FHeart Heart = QRCreedWork::HeartOf(Who);
	FString Out = FString::Printf(TEXT("Cares about %s and %s. Against %s."), *QRPeople::Wide(QRCreed::Words(Heart.First, 1.0f)),
		*QRPeople::Wide(QRCreed::Words(Heart.Second, 1.0f)), *QRPeople::Wide(QRCreed::Words(Heart.Not, 1.0f)));
	if (Who.bRecruited)
		if (const float Fit = FitOf(Who); Fit >= QRCreed::AtHome) Out += TEXT(" Likes what this camp does.");
		else if (Fit <= QRCreed::Against) Out += TEXT(" Doesn't like what this camp does.");
	return Out;
}

int32 UQRCampLife::WhoFits(const TArray<FString>& Names) const
{
	float Camp[QRCreed::Axes];
	if (Names.Num() < 2 || !QRCreedWork::Read(Mode(), Camp)) return 0;
	TArray<uint32> Seeds;
	for (const FString& Name : Names) Seeds.Add(GetTypeHash(Name));
	return QRCreed::WhoComes(Seeds, Seeds.Num(), Camp);
}

FQRCampLine UQRCampLife::CreedBoardLine() const
{
	FQRCampLine Out;
	Out.Head = TEXT("KNOWN FOR");
	float Camp[QRCreed::Axes];
	if (!QRCreedWork::Read(Mode(), Camp)) { Out.Head.Reset(); return Out; }
	const QRCreed::FNames Most = QRCreed::KnownFor(Camp);
	if (Most.First < 0)
	{
		Out.Text = TEXT("Nothing yet. It changes with who you take in or turn away");
		return Out;
	}
	Out.Text = QRCreedWork::Capital(QRPeople::Wide(QRCreed::Words(Most.First, Camp[Most.First])));
	if (Most.Second >= 0) Out.Text += TEXT(", ") + QRPeople::Wide(QRCreed::Words(Most.Second, Camp[Most.Second]));
	int32 AtHome = 0, Many = 0;
	TArray<FString> Against;
	for (const AQRNPCColonist* Person : Crew())
	{
		const float Fit = QRCreed::Fit(QRCreedWork::HeartOf(*Person), Camp);
		++Many;
		AtHome += Fit >= QRCreed::AtHome;
		if (Fit <= QRCreed::Against) Against.Add(Person->DisplayName.ToString());
	}
	Out.Text += FString::Printf(TEXT("    /    %d of %d like that"), AtHome, Many);
	if (!Against.IsEmpty()) Out.Text += TEXT("    /    Against it: ") + QRCreedWork::Listed(Against);
	Out.bWorry = Against.Num() * 3 > Many;
	return Out;
}
