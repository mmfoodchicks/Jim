// A Remnant site in the last undertaking of the Root Cause ending: the part in
// its relay, what F does in the middle, and the state it is held in. When and
// for how long is the story's business (QRRootCause.cpp); the numbers are in
// QRRootCauseRules.h.
#include "QRRemnantSite.h"
#include "QRCampSimComponent.h"
#include "QRCharacter.h"
#include "QRColonyBoardComponent.h"
#include "QRFactionCamp.h"
#include "QRGameMode.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRMissionDirector.h"
#include "QRNPCActor.h"
#include "QROutpostRules.h"
#include "QRRemnantLayout.h"
#include "QRStoryDirector.h"
#include "QRStoryRules.h"
#include "QRSurvivalComponent.h"
#include "QRWildlifeAIController.h"
#include "Engine/World.h"

namespace QRRemnantRooted
{
	static FString Said(const char* Text) { return FString(ANSI_TO_TCHAR(Text)); }
	static FName Named(const char* Text) { return FName(ANSI_TO_TCHAR(Text)); }
	static const TCHAR* Gap = TEXT("   /   ");

	static FString Amount(const QRRemnant::FCost& C)
	{
		const UQRItemDefinition* Def = UQRItemDefinition::FindById(Named(C.Item));
		return FString::Printf(TEXT("%d %s"), C.Count, *(Def && !Def->DisplayName.IsEmpty() ? Def->DisplayName.ToString() : Said(C.Item)));
	}
	static int32 Carried(const AQRCharacter& By, const char* Item) { return By.Inventory ? By.Inventory->CountItem(Named(Item)) : 0; }

	// The undertaking as everybody reads it. Null while the story is elsewhere.
	static const FQRRootBoard* Undertaking(const UObject* Near)
	{
		const UQRColonyBoardComponent* Board = UQRColonyBoardComponent::Get(Near);
		return Board && Board->Story.bOn && Board->Story.Mission == QRStory::RootHold ? &Board->Story.Root : nullptr;
	}
}

UQRStoryDirector* AQRRemnantSite::Story() const
{
	const AQRGameMode* Mode = Game();
	return Mode && Mode->MissionDirector ? Mode->MissionDirector->GetStory() : nullptr;
}

// ── What F does ────────────────────────────────────────────────

bool AQRRemnantSite::ReadyFor(QRRoot::EWay Way, FString* OutWhy) const
{
	using namespace QRRoot;
	const auto No = [OutWhy](const FString& Why) { if (OutWhy) *OutWhy = Why; return false; };
	if (!Real(Way) || GetHold() != QRRemnant::EHold::Claimed || bBurning || GetWake() == EWake::Dead) return No(TEXT("No relay of yours runs there."));
	if (GetRootPart() != Way) return No(FString::Printf(TEXT("The relay still needs %s in it."), *QRRemnantRooted::Amount(Of(Way).Part)));
	if (Way == EWay::Provoke && bRelayStabilizer) return No(TEXT("The stabilizer in the relay holds the site back. Crouch at the relay to take it out."));
	if (Way == EWay::Quiet && bRelayCore) return No(TEXT("The power core in the relay keeps the site warm. Crouch at the relay to take it out."));
	return true;
}

// At the relay. False with a text when there is something to say, but nothing
// to do about it here.
bool AQRRemnantSite::PartOffer(const AQRCharacter& By, FOffer& Out) const
{
	using namespace QRRemnantRooted;
	const FQRRootBoard* Board = Undertaking(this);
	if (!Board || Board->Way == 0 || GetHold() != QRRemnant::EHold::Claimed) return false;
	const QRRoot::EWay Way = QRRoot::EWay(Board->Way);
	const QRRemnant::FCost& Part = QRRoot::Of(Way).Part;
	FString Why;
	if (GetRootPart() == Way)
	{
		Out.Text = ReadyFor(Way, &Why) ? FString(TEXT("ready for All at Once")) : Why;
		return !Why.IsEmpty();
	}
	if (Carried(By, Part.Item) < Part.Count)
	{
		Out.Text = TEXT("All at Once needs ") + Amount(Part) + TEXT(" in it");
		return false;
	}
	Out.Job = QRRemnant::EJob::Part;
	Out.Text = TEXT("Fit ") + Amount(Part) + TEXT(" into the relay") + Gap + TEXT("for All at Once")
		+ (RootPart != 0 ? FString(TEXT(", in place of what is in it")) : FString());
	return true;
}

// In the middle. While the site is held there is nothing else to do with it.
bool AQRRemnantSite::RootOffer(const AQRCharacter& By, FOffer& Out) const
{
	using namespace QRRemnantRooted;
	if (HeldFor != 0)
	{
		const QRRoot::EWay Way = QRRoot::EWay(HeldFor);
		Out.Text = StateWords() + Gap;
		if (Grip == 0) Out.Text += TEXT("stay near, it can be held again soon");
		else if (!bPushes) Out.Text += TEXT("stay near, it will push back");
		else if (Way == QRRoot::EWay::Provoke && Carried(By, QRRoot::FeedItem) < 1) Out.Text += TEXT("it wants feeding, and you have no battery cell");
		else
		{
			Out.Job = QRRemnant::EJob::Answer;
			Out.Text = Said(QRRoot::Of(Way).Answer) + TEXT(" the") + GetSiteName().Mid(3) + Gap + FString::Printf(TEXT("held %d %%"), int32(Grip))
				+ (Way == QRRoot::EWay::Provoke ? FString(TEXT(", takes a battery cell")) : FString());
		}
		return true;
	}
	const FQRRootBoard* Board = Undertaking(this);
	if (!Board || Board->Stage != uint8(QRRoot::EStage::Preparing) || Board->Ready < Board->Need || By.bIsCrouched) return false;
	const QRRoot::EWay Way = QRRoot::EWay(Board->Way);
	if (!ReadyFor(Way)) return false;
	if (!Board->Wait.IsEmpty()) Out.Text = StateWords() + Gap + Board->Wait + Gap + TEXT("crouch for anything else");
	else
	{
		Out.Job = QRRemnant::EJob::Start;
		Out.Text = Said(QRRoot::Of(Way).Start) + Gap + FString::Printf(TEXT("%d of %d sites ready"), int32(Board->Ready), int32(Board->Need))
			+ Gap + TEXT("crouch for anything else");
	}
	return true;
}

void AQRRemnantSite::SetRootPart(QRRoot::EWay Way)
{
	if (!HasAuthority() || GetRootPart() == Way) return;
	RootPart = static_cast<uint8>(Way);
	OnRep_Look();
	ForceNetUpdate();
}

void AQRRemnantSite::FitPart(AQRCharacter& By)
{
	using namespace QRRemnantRooted;
	const FQRRootBoard* Board = Undertaking(this);
	const QRRoot::EWay Way = Board ? QRRoot::EWay(Board->Way) : QRRoot::EWay::None;
	if (!QRRoot::Real(Way) || GetHold() != QRRemnant::EHold::Claimed || GetRootPart() == Way || !By.Inventory) return;
	const QRRemnant::FCost& Part = QRRoot::Of(Way).Part;
	if (Carried(By, Part.Item) < Part.Count) return;
	By.Inventory->TryRemoveItem(Named(Part.Item), Part.Count);
	if (RootPart != 0)
	{
		const QRRemnant::FCost& Old = QRRoot::Of(GetRootPart()).Part;
		Give(By, Named(Old.Item), Old.Count);
	}
	SetRootPart(Way);
	FString Why;
	const bool bReady = ReadyFor(Way, &Why);
	By.NotifyHUD(FText::FromString(FString::Printf(TEXT("%s: the part is in the relay. "), *GetSiteName())
		+ (bReady ? FString(TEXT("This site is ready. Other camps can tell that something is going on.")) : Why)), EQRNote::Good);
}

// ── Held by the story ──────────────────────────────────────────

void AQRRemnantSite::ShowAs(QRRemnant::EWake State)
{
	using namespace QRRemnant;
	if (Machine.State == State || Machine.State == EWake::Dead) return;
	const bool bWoke = Awake(State) && !Awake(Machine.State);
	const FDesign& D = Of(GetDesign());
	Machine.State = State;
	Machine.Level = State == EWake::Overclock ? 100.0f : State == EWake::Active ? D.Active + 5.0f : State == EWake::Warm ? D.Warm + 5.0f : 0.0f;
	Machine.OverLeft = State == EWake::Overclock ? D.OverSeconds : 0.0f;
	WakeState = EQRRemnantWakeState(SavedOf(State));
	EyeInto = 0.0f;
	UpdateOpen();
	OnRep_State();
	ForceNetUpdate();
	if (bWoke) AQRWildlifeAIController::ReportDisturbance(GetWorld(), this, GetActorLocation(), State == EWake::Overclock ? 15000.0f : 6000.0f, false);
}

void AQRRemnantSite::HoldFor(QRRoot::EWay Way, float NewGrip, bool bPushNow)
{
	if (!HasAuthority() || !QRRoot::Real(Way) || bBurning || Machine.State == QRRemnant::EWake::Dead) return;
	const QRRoot::FWay& How = QRRoot::Of(Way);
	HeldFor = static_cast<uint8>(Way);
	Grip = static_cast<uint8>(NewGrip <= 0.0f ? 0 : FMath::Clamp(FMath::CeilToInt32(NewGrip), 1, 100));
	if (bPushes != bPushNow)
	{
		bPushes = bPushNow;
		OnRep_Pushes();
		ForceNetUpdate();
	}
	ShowAs(Grip > 0 ? How.State : How.Loose);
}

// Left to itself again. Spent: the part is burned out, and the site with it.
void AQRRemnantSite::LetGo(bool bSpent)
{
	if (!HasAuthority()) return;
	if (bSpent) SetRootPart(QRRoot::EWay::None);
	if (HeldFor == 0) return;
	HeldFor = 0;
	Grip = 0;
	bPushes = false;
	NoiseOwed = 0.0f;
	if (bSpent) Machine.SpentHours = QRRemnant::SpentAfter;
	ShowAs(QRRemnant::EWake::Warm);
	ForceNetUpdate();
}

void AQRRemnantSite::SetSettled(QRRoot::EWay Way)
{
	if (!HasAuthority() || GetSettled() == Way) return;
	Settled = static_cast<uint8>(Way);
	if (Way == QRRoot::EWay::Quiet) ShowAs(QRRemnant::EWake::Dormant);
	if (QRRoot::NobodyComes(Way) && Party > 0) PartyOver(false);
	UpdateOpen();
	ForceNetUpdate();
}

void AQRRemnantSite::OnRep_Pushes()
{
	if (!bPushes || !HasActorBegunPlay()) return;
	Flash = 0.6f;
	Sound(TEXT("Magical_Interface_8-1"), 1.0f, 1.3f);
}

// ── People there ───────────────────────────────────────────────

bool AQRRemnantSite::IsWatched() const
{
	return !Guards.IsEmpty() || NearestCm() < QROutpost::SeeCm;
}

AQRNPCActor* AQRRemnantSite::NearestGuard(const FVector& From, double WithinCm) const
{
	AQRNPCActor* Best = nullptr;
	double Near = FMath::Square(WithinCm);
	for (const TWeakObjectPtr<AQRNPCActor>& Entry : Guards)
	{
		AQRNPCActor* Guard = Entry.Get();
		if (!Guard || !Guard->Survival || Guard->Survival->bIsDead) continue;
		const double Away = FVector::DistSquared(Guard->GetActorLocation(), From);
		if (Away >= Near) continue;
		Near = Away;
		Best = Guard;
	}
	return Best;
}

void AQRRemnantSite::ThinParty(int32 Fell)
{
	if (!HasAuthority() || Party <= 0 || Fell <= 0) return;
	Party = FMath::Max(0, Party - Fell);
	if (Party == 0) PartyOver(true);
}

void AQRRemnantSite::GiveUp()
{
	if (HasAuthority() && Party > 0) SettleIn(Party);
}

void AQRRemnantSite::Vacate()
{
	if (!HasAuthority() || !QRRemnant::Garrisoned(GetHold())) return;
	if (const AQRFactionCamp* Camp = FindCamp(HolderCamp); Camp && Camp->Sim) Camp->Sim->State.Population += GuardsLeft;
	SetHold(QRRemnant::EHold::Unoccupied);
}

FVector AQRRemnantSite::KeepersSpot(int32 Number) const
{
	const QRRemnant::FPlan* P = Plan.Get();
	float X = 0.0f, Y = 0.0f;
	if (!P || !QRRemnant::KeeperAt(*P, FMath::Max(0, Number), X, Y)) return WayIn();
	FVector At = GetActorTransform().TransformPositionNoScale(FVector(X, Y, 0.0));
	double Z = At.Z;
	GroundUnder(At.X, At.Y, Z);
	At.Z = Z;
	return At;
}
