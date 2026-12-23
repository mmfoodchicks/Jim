// What weighs on the heads of department and on those who lost somebody, and
// the memorial where the dead are remembered. The table is in QRStrainRules.h.
#include "QRCampLife.h"
#include "QRCharacter.h"
#include "QRColonyStateComponent.h"
#include "QRCreedRules.h"
#include "QRDefenceDirector.h"
#include "QRGameMode.h"
#include "QRLeaderComponent.h"
#include "QRLegacyDirector.h"
#include "QRMissionDirector.h"
#include "QRNPCBrainComponent.h"
#include "QRNPCColonist.h"
#include "QRPeople.h"
#include "QRStormShelter.h"
#include "QRStrainRules.h"
#include "QRSurvivalComponent.h"
#include "Engine/World.h"

namespace QRStrainWork
{
	static QRStrain::EKind KindOf(const AQRNPCColonist& Who)
	{
		using QRStrain::EKind;
		// A save from before the kinds knows the hours alone.
		if (Who.Career.ShakenHours <= 0.0f) return EKind::None;
		return Who.Career.StrainKind > 0 && Who.Career.StrainKind < uint8(EKind::Count) ? EKind(Who.Career.StrainKind) : EKind::Shaken;
	}
	static bool Weighs(AQRNPCColonist& Who, QRStrain::EKind Kind, const FString& About)
	{
		const float Lasts = QRStrain::Hours(Kind, Who.Aptitude(), Who.Career.bProven);
		if (!QRStrain::Replaces(Lasts, Who.Career.ShakenHours)) return false;
		Who.Career.ShakenHours = Lasts;
		Who.Career.StrainKind = uint8(Kind);
		Who.Career.StrainAbout = About;
		return true;
	}
	static void Lift(AQRNPCColonist& Who)
	{
		Who.Career.ShakenHours = 0.0f;
		Who.Career.StrainKind = 0;
		Who.Career.StrainAbout.Reset();
		Who.Career.bProven = true;
	}
	// The last few by name, then "and 3 more".
	static FString Names(const TArray<FString>& All, int32 Most)
	{
		if (All.Num() <= Most)
		{
			if (All.Num() < 2) return All.Num() ? All[0] : FString();
			return FString::Join(TConstArrayView<FString>(All.GetData(), All.Num() - 1), TEXT(", ")) + TEXT(" and ") + All.Last();
		}
		TArray<FString> Last;
		for (int32 I = All.Num() - Most; I < All.Num(); ++I) Last.Add(All[I]);
		return FString::Join(Last, TEXT(", ")) + FString::Printf(TEXT(" and %d more"), All.Num() - Most);
	}
}

void UQRCampLife::Strain(AQRNPCColonist& Who, QRStrain::EKind Kind, const FString& About)
{
	const AQRGameMode* GM = Mode();
	if (!GM || GM->bCreativeMode || !QRStrainWork::Weighs(Who, Kind, About)) return;
	if (Who.Leads())
		Tell(FString::Printf(TEXT("%s, %s lead, is %s %s. What helps: %s."), *Who.DisplayName.ToString(), *AQRNPCColonist::RoleName(AQRNPCColonist::Department(Who.ColonistRole)),
			*QRPeople::Wide(QRStrain::Of(Kind).Name).ToLower(), *About, *QRPeople::Wide(QRStrain::Of(Kind).Helps)));
}

void UQRCampLife::Relieve(uint32 With, EQRNPCRole Desk)
{
	TArray<FString> Better;
	for (AQRNPCColonist* Person : Crew())
	{
		if (Desk != EQRNPCRole::Unassigned && (!Person->Leads() || AQRNPCColonist::Department(Person->ColonistRole) != Desk)) continue;
		if (!QRStrain::Helps(QRStrainWork::KindOf(*Person), With)) continue;
		QRStrainWork::Lift(*Person);
		Better.Add(Person->DisplayName.ToString());
	}
	if (!Better.IsEmpty()) Tell(QRStrainWork::Names(Better, 3) + (Better.Num() > 1 ? TEXT(" are doing better.") : TEXT(" is doing better.")));
}

const QRStrain::FRow* UQRCampLife::StrainOf(const AQRNPCColonist& Who)
{
	const QRStrain::EKind Kind = QRStrainWork::KindOf(Who);
	return Kind == QRStrain::EKind::None ? nullptr : &QRStrain::Of(Kind);
}

const QRStrain::FRow* UQRCampLife::HeadOver(const AQRNPCColonist& Who) const
{
	if (!Who.bRecruited) return nullptr;
	const EQRNPCRole Desk = AQRNPCColonist::Department(Who.ColonistRole);
	for (const AQRNPCColonist* Person : Crew())
		if (Person->Leads() && AQRNPCColonist::Department(Person->ColonistRole) == Desk) return Person->AtDesk() ? StrainOf(*Person) : nullptr;
	return nullptr;
}

float UQRCampLife::Reach(const AQRNPCColonist& Who) const
{
	const QRStrain::FRow* Over = HeadOver(Who);
	return Over ? Over->Reach : 1.0f;
}

float UQRCampLife::Unanswered(EQRNPCRole Desk) const
{
	const AQRGameMode* GM = Mode();
	return !GM || !GM->ColonyLeader ? 0.0f : FMath::Clamp(GM->ColonyLeader->GetTotalDebuff(FName(*AQRNPCColonist::RoleName(Desk))), 0.0f, QRStrain::PerUnanswered);
}

FString UQRCampLife::StrainLine(const AQRNPCColonist& Who) const
{
	FString Out;
	if (const QRStrain::FRow* Row = StrainOf(Who))
	{
		Out = QRPeople::Wide(Row->Name).ToUpper();
		if (!Who.Career.StrainAbout.IsEmpty()) Out += TEXT(" ") + Who.Career.StrainAbout;
		Out += FString::Printf(TEXT("    /    %s\nWhat helps: %s, or %.0f h"), *QRPeople::Wide(Row->Does), *QRPeople::Wide(Row->Helps), FMath::Max(1.0f, Who.Career.ShakenHours));
	}
	if (const float Off = Who.Leads() ? Unanswered(AQRNPCColonist::Department(Who.ColonistRole)) : 0.0f; Off > 0.0f)
		Out += FString::Printf(TEXT("%sRequests nobody answered: the team works %d%% slower for two days"), Out.IsEmpty() ? TEXT("") : TEXT("\n"), FMath::RoundToInt32(Off * 100.0f));
	return Out;
}

// ── Where it comes from ──────────────────────────────────────────────

void UQRCampLife::NoteDeath(const AQRNPCColonist& Dead)
{
	const UQRDefenceDirector* Defence = UQRDefenceDirector::Get(this);
	const bool bRaid = Defence && Defence->UnderAttack();
	const FString About = FString::Printf(TEXT("since %s died"), *Dead.DisplayName.ToString());
	const EQRNPCRole Desk = AQRNPCColonist::Department(Dead.ColonistRole);
	TArray<AQRNPCColonist*> Close;
	for (AQRNPCColonist* Person : Crew())
	{
		if (Person == &Dead) continue;
		if (!Person->Leads()) { Close.Add(Person); continue; }
		if (AQRNPCColonist::Department(Person->ColonistRole) == Desk && FMath::FRand() < QRStrain::Chance(Person->Career.Composure, Person->Aptitude()))
			Strain(*Person, QRStrain::AfterDeath(bRaid, Person->Career.Composure), About);
	}
	// Those who worked beside them, the softest first.
	Close.Sort([Desk](const AQRNPCColonist& A, const AQRNPCColonist& B)
	{
		const bool bA = AQRNPCColonist::Department(A.ColonistRole) == Desk, bB = AQRNPCColonist::Department(B.ColonistRole) == Desk;
		return bA != bB ? bA : A.Career.Composure < B.Career.Composure;
	});
	for (int32 I = 0; I < FMath::Min(Close.Num(), QRStrain::Mourners); ++I) Strain(*Close[I], QRStrain::EKind::Grief, About);
}

void UQRCampLife::RaidEnded(bool bLoss)
{
	if (!bLoss)
	{
		Relieve(QRStrain::RaidBeaten);
		Deed(QRCreed::EDeed::RaidBeaten);
		return;
	}
	for (AQRNPCColonist* Person : Crew())
		if (Person->Leads() && AQRNPCColonist::Department(Person->ColonistRole) == EQRNPCRole::Guard) Strain(*Person, QRStrain::EKind::Panic, TEXT("since the last raid"));
}

void UQRCampLife::HeadHours(double Hours)
{
	TendService(Hours);
	StrainOwed += Hours;
	if (StrainOwed < 0.2) return;
	StrainOwed = 0.0;
	for (AQRNPCColonist* Person : Crew())
	{
		if (!Person->Survival || !Person->Leads()) continue;
		using QRStrain::EKind;
		const EKind Now = QRStrainWork::KindOf(*Person);
		const float Health = Person->Survival->GetHealthPercent();
		const FQRColonistCareer& Job = Person->Career;
		if ((Now == EKind::Hesitant && Health > QRStrain::WellAbove) || (Now == EKind::Burnout && !Job.bSpent && Job.Tiredness < QRStrain::RestedBelow) ||
			(Now == EKind::TunnelVision && Job.Bottleneck.IsNone()))
		{
			QRStrainWork::Lift(*Person);
			Tell(FString::Printf(TEXT("%s is doing better."), *Person->DisplayName.ToString()));
		}
		// What they already have is not renewed for as long as it lasts.
		else if (Now != EKind::None) continue;
		else if (Health < QRStrain::HurtBelow) Strain(*Person, EKind::Hesitant, TEXT("since they were hurt"));
		else if (Job.bSpent) Strain(*Person, EKind::Burnout, TEXT("from working without rest"));
		else if (!Job.Bottleneck.IsNone() && Job.BlockedHours >= QRStrain::BlockedHours) Strain(*Person, EKind::TunnelVision, TEXT("over what their team lacks"));
	}
}

// ── The memorial ─────────────────────────────────────────────────────

TArray<FString> UQRCampLife::TheDead() const
{
	const UQRLegacyDirector* Legacy = UQRLegacyDirector::Get(this);
	return Legacy ? Legacy->Record.Dead : TArray<FString>();
}

void UQRCampLife::HoldService(AQRCharacter& By)
{
	const TArray<FString> Dead = TheDead();
	const AQRGameMode* GM = Mode();
	const UQRDefenceDirector* Defence = UQRDefenceDirector::Get(this);
	const auto Say = [&By](const FString& Line) { By.NotifyHUD(FText::FromString(Line), EQRNote::Plain); };
	if (Dead.IsEmpty()) Say(TEXT("There is nobody to remember here yet."));
	else if (ServiceLeft > 0.0) Say(TEXT("Some of them are still on the way."));
	else if (Dead.Num() <= Served) Say(TEXT("You read the names: ") + QRStrainWork::Names(Dead, 6) + TEXT("."));
	else if (Defence && Defence->UnderAttack()) Say(TEXT("Not while raiders are here."));
	else if (QRStormShelter::IsOn(&By)) Say(TEXT("Not in this storm."));
	else if (!GM || GM->GetDayProgress() > 0.5) Say(TEXT("The others are asleep. Hold it by day."));
	else
	{
		const TArray<AQRCampPiece*> Stones = Things(EQRCampThing::Memorial);
		const AQRCampPiece* Here = nullptr;
		for (const AQRCampPiece* One : Stones)
			if (!Here || One->GetDistanceTo(&By) < Here->GetDistanceTo(&By)) Here = One;
		if (!Here) return;
		ServiceAt = Here;
		ServiceLeft = QRStrain::ServiceHours;
		TArray<FString> New;
		for (int32 I = FMath::Max(0, Served); I < Dead.Num(); ++I) New.Add(Dead[I]);
		ServiceFor = QRStrainWork::Names(New, 4);
		ServiceCount = Dead.Num();
		Tell(FString::Printf(TEXT("A service for %s. Whoever can comes to the memorial."), *ServiceFor));
	}
}

bool UQRCampLife::ServiceSpot(const AQRNPCColonist& Who, FVector& Out) const
{
	const AQRCampPiece* Stone = ServiceAt.Get();
	// The guards keep the watch.
	if (ServiceLeft <= 0.0 || !Stone || !Who.Brain || Who.IsOnTrip() || Who.IsHunting() || AQRNPCColonist::Department(Who.ColonistRole) == EQRNPCRole::Guard
		|| FVector::DistSquared2D(Who.Brain->HomePosition, Stone->GetActorLocation()) > FMath::Square(QRStrain::ServiceCm)) return false;
	const int32 Place = FMath::Max(0, Crew().IndexOfByKey(&Who));
	// In half circles in front of it, seven to a row.
	const double Angle = FMath::DegreesToRadians(-75.0 + 25.0 * (Place % 7) + (Place / 7 % 2) * 12.0), Away = 230.0 + 120.0 * (Place / 7);
	Out = Stone->GetActorTransform().TransformPosition(FVector(FMath::Cos(Angle) * Away, FMath::Sin(Angle) * Away, 0.0));
	return true;
}

void UQRCampLife::TendService(double Hours)
{
	if (ServiceLeft <= 0.0) return;
	const UQRDefenceDirector* Defence = UQRDefenceDirector::Get(this);
	const AQRCampPiece* Stone = ServiceAt.Get();
	if (!Stone || (Defence && Defence->UnderAttack()) || QRStormShelter::IsOn(Stone))
	{
		ServiceLeft = 0.0;
		Tell(TEXT("The service is broken off."));
		return;
	}
	if ((ServiceLeft -= Hours) > 0.0) return;
	ServiceLeft = 0.0;
	const TArray<AQRNPCColonist*> People = Crew();
	int32 Came = 0;
	for (const AQRNPCColonist* Person : People) Came += Person->GetDistanceTo(Stone) < QRStrain::ThereCm;
	Served = ServiceCount;
	if (const AQRGameMode* GM = Mode(); GM && GM->ColonyState) GM->ColonyState->ApplyColonyMoraleEvent(QRStrain::ServiceMorale(Came, People.Num()));
	Tell(FString::Printf(TEXT("%d of %d came to the memorial for %s."), Came, People.Num(), *ServiceFor));
	Relieve(QRStrain::Service);
	UQRMissionDirector::Note(this, "Services");
}

FQRCampLine UQRCampLife::StrainsLine() const
{
	FQRCampLine Out;
	TArray<FString> Heads, Mourn;
	for (const AQRNPCColonist* Person : Crew())
		if (const QRStrain::FRow* Row = StrainOf(*Person))
		{
			if (Person->Leads()) Heads.Add(FString::Printf(TEXT("%s, %s lead: %s"), *Person->DisplayName.ToString(),
				*AQRNPCColonist::RoleName(AQRNPCColonist::Department(Person->ColonistRole)), *QRPeople::Wide(Row->Name).ToLower()));
			else Mourn.Add(Person->DisplayName.ToString());
		}
	Out.bWorry = !Heads.IsEmpty();
	if (!Mourn.IsEmpty()) Heads.Add(TEXT("In grief: ") + QRStrainWork::Names(Mourn, 3));
	const TArray<FString> Dead = TheDead();
	if (Dead.Num() > Served) Heads.Add(Things(EQRCampThing::Memorial).IsEmpty() ? TEXT("No memorial for the dead") : TEXT("The dead have had no service yet"));
	if (Heads.IsEmpty()) return Out;
	Out.Head = TEXT("ON THEIR MINDS");
	Out.Text = FString::Join(Heads, TEXT("    /    "));
	return Out;
}

void UQRCampLife::NameTheDead()
{
	const FString Names = QRStrainWork::Names(TheDead(), 3);
	for (AQRCampPiece* Stone : Things(EQRCampThing::Memorial)) Stone->SetSign(Names);
}
