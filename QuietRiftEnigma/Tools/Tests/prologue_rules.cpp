// Run from QuietRiftEnigma: g++ -std=c++20 -Wall -Wextra -Werror Tools/Tests/prologue_rules.cpp -o /tmp/qr_pro && /tmp/qr_pro
#include "../../Source/QuietRiftEnigma/Public/Prologue/QRPrologueRules.h"
#include <cassert>
#include <vector>

using namespace QRPrologueRules;

static void States()
{
	// The whole chain, one step at a time.
	EState S = EState::None;
	int Steps = 0;
	while (S != EState::Done) { assert(CanTransition(S, Next(S))); S = Next(S); ++Steps; }
	assert(Steps == 8);
	assert(!CanTransition(EState::ShipOpen, EState::MedBayWake));       // never back
	assert(!CanTransition(EState::ShipOpen, EState::PodSequence));      // no leaping past the cradle
	assert(!CanTransition(EState::ShipOpen, EState::ShipOpen));
	assert(!CanTransition(EState::Done, EState::TitleCard));
	assert(!CanTransition(EState::Handoff, EState::Handoff));
	// The escape hatch from anywhere before it.
	for (EState From : { EState::None, EState::TitleCard, EState::MedBayWake, EState::ShipOpen, EState::PostAssessment, EState::PodSequence, EState::FallCinematic })
		assert(CanTransition(From, EState::Handoff));
	assert(CanTransition(EState::Handoff, EState::Done));

	assert(ResolveSkip(EState::ShipOpen, ESkip::Station, true) == ESkipResult::PassStation);
	assert(ResolveSkip(EState::ShipOpen, ESkip::Station, false) == ESkipResult::Ignored);
	assert(ResolveSkip(EState::PostAssessment, ESkip::Station, true) == ESkipResult::Ignored);
	assert(ResolveSkip(EState::ShipOpen, ESkip::Assessment, false) == ESkipResult::PassAllStations);
	assert(ResolveSkip(EState::MedBayWake, ESkip::Assessment, false) == ESkipResult::Ignored);
	assert(ResolveSkip(EState::PodSequence, ESkip::Cinematic, false) == ESkipResult::JumpToBridge);
	assert(ResolveSkip(EState::FallCinematic, ESkip::Cinematic, false) == ESkipResult::JumpToBridge);
	assert(ResolveSkip(EState::ShipOpen, ESkip::Cinematic, false) == ESkipResult::Ignored);
	assert(ResolveSkip(EState::TitleCard, ESkip::Prologue, false) == ESkipResult::BridgeThenHandoff);
	assert(ResolveSkip(EState::FallCinematic, ESkip::Prologue, false) == ESkipResult::BridgeThenHandoff);
	assert(ResolveSkip(EState::Handoff, ESkip::Prologue, false) == ESkipResult::Ignored);   // a second click does nothing
	assert(ResolveSkip(EState::None, ESkip::Prologue, false) == ESkipResult::Ignored);

	assert(!CarriesPrologueFlag(EState::TitleCard) && !CarriesPrologueFlag(EState::MedBayWake));
	assert(CarriesPrologueFlag(EState::ShipOpen) && CarriesPrologueFlag(EState::FallCinematic));

	assert(HandoffOptions(false, true, false) == "Mode=Survival?QRStart=New?Start=CrashPod?Prologue=1");
	assert(HandoffOptions(false, false, true) == "Mode=Survival?QRStart=New?Start=CrashPod?listen");
	assert(HandoffOptions(true, false, false) == "Mode=Creative?QRStart=New?Start=CrashPod");
}

static void Timeline()
{
	const std::vector<float> T = { 0.0f, 0.5f, 0.5f, 3.0f, 56.2f, 60.0f };
	auto At = [&T](std::size_t I) { return T[I]; };
	FTimelineCursor C;
	std::size_t A = 0, B = 0;
	C.Advance(At, T.size(), 0.0f, A, B);   assert(A == 0 && B == 1);
	C.Advance(At, T.size(), 0.49f, A, B);  assert(A == B);
	C.Advance(At, T.size(), 0.6f, A, B);   assert(A == 1 && B == 3);   // both rows at 0.5, in table order
	C.Advance(At, T.size(), 0.2f, A, B);   assert(A == B && C.Time == 0.6f);   // time never runs back
	C.Advance(At, T.size(), 59.0f, A, B);  assert(A == 3 && B == 5);   // a long hitch fires everything it covered
	C.Advance(At, T.size(), 500.0f, A, B); assert(A == 5 && B == 6);
	C.Advance(At, T.size(), 501.0f, A, B); assert(A == B);

	// A skip lands on the bridge without replaying the alarm.
	const std::vector<float> F = { 2.0f, 44.5f, 92.0f, 93.5f, 97.5f };
	auto AtF = [&F](std::size_t I) { return F[I]; };
	FTimelineCursor J;
	J.JumpTo(AtF, F.size(), BridgeStartSeconds);
	assert(J.NextRow == 2);
	J.Advance(AtF, F.size(), 92.0f, A, B); assert(A == 2 && B == 3);
	J.Advance(AtF, F.size(), 99.0f, A, B); assert(A == 3 && B == 5);

	assert(!SequenceTimedOut(60.0f, PodSeconds) && SequenceTimedOut(72.5f, PodSeconds));
	assert(BridgeStartSeconds < FallSeconds);
}

static void Cues()
{
	assert(CueSeconds(3.2f, 4.0f, 50) == 3.2f);                       // a real sound wins
	assert(CueSeconds(0.0f, 4.2f, 50) == 4.2f);                       // then the row
	assert(std::fabs(CueSeconds(0.0f, 0.0f, 50) - 3.9f) < 1e-4f);     // then reading speed
	assert(CueSeconds(LoopingSoundSeconds, 12.0f, 0) == 12.0f);       // a loop has no length of its own
	assert(std::fabs(CueSeconds(0.0f, 0.0f, 0) - 0.9f) < 1e-6f);
	assert(std::fabs(DbToLinear(0.0f) - 1.0f) < 1e-6f);
	assert(std::fabs(DbToLinear(-6.0f) - 0.5012f) < 1e-3f);
	assert(DbToLinear(-120.0f) == 0.0f);
	assert(DbToLinear(DuckDb) > 0.39f && DbToLinear(DuckDb) < 0.40f);
	assert(SubtitleSeconds(0.2f) == 1.2f && SubtitleSeconds(60.0f) == 14.0f);
	assert(std::fabs(SubtitleSeconds(4.0f) - 4.35f) < 1e-5f);

	FSubtitleStack S;
	assert(S.IsEmpty());
	assert(S.Push(0.0f, 5.0f) == 0);
	assert(S.Push(1.0f, 2.0f) == 1);
	assert(S.TopRow() == 0);
	assert(!S.Tick(2.9f));
	assert(S.Tick(3.0f) && S.Id[1] == 0 && S.Id[0] != 0);   // the short line leaves first
	assert(S.Push(3.5f, 4.0f) == 1);
	assert(S.Push(3.6f, 4.0f) == 0);                         // full: the older line gives way
	assert(S.TopRow() == 1);                                 // and the survivor is now the older one
	assert(S.Tick(100.0f) && S.IsEmpty());

	assert(TypewriterChars(0.0f, 40, 30.0f) == 0);
	assert(TypewriterChars(1.0f, 40, 30.0f) == 30);
	assert(TypewriterChars(9.0f, 40, 30.0f) == 40);
	assert(CardAlpha(0.0f, 4.0f, 1.0f, 1.0f) == 0.0f);
	assert(std::fabs(CardAlpha(0.5f, 4.0f, 1.0f, 1.0f) - 0.5f) < 1e-5f);
	assert(CardAlpha(2.0f, 4.0f, 1.0f, 1.0f) == 1.0f);
	assert(std::fabs(CardAlpha(3.75f, 4.0f, 1.0f, 1.0f) - 0.25f) < 1e-5f);
	assert(CardAlpha(4.0f, 4.0f, 1.0f, 1.0f) == 0.0f);
	assert(TitleCardSkipAfter < TitleCardSeconds);
}

static void HoldSkip()
{
	FHoldSkip H;
	assert(!H.Tick(0.5f, true, false, 0.5f) && H.Fraction() == 0.0f && !H.bHintShown);   // not armed in the first second
	assert(!H.Tick(0.5f, true, false, 1.2f) && H.bHintShown);
	assert(!H.Tick(0.5f, true, true, 1.7f));                 // paused: nothing moves
	assert(std::fabs(H.Fraction() - 0.5f / 1.5f) < 1e-5f);
	assert(!H.Tick(0.1f, false, false, 1.8f));               // let go: drains
	assert(H.Fraction() < 0.5f / 1.5f);
	bool bFired = false;
	int Fires = 0;
	for (int I = 0; I < 40; ++I) { bFired = H.Tick(0.1f, true, false, 2.0f + 0.1f * I); Fires += bFired ? 1 : 0; }
	assert(Fires == 1 && H.bFired && H.Fraction() == 1.0f);  // fires once however long it is held
	FHoldSkip Tap;
	for (int I = 0; I < 100; ++I) { assert(!Tap.Tick(0.1f, I % 4 == 0, false, 5.0f)); }   // tapping never skips
}

static void Stations()
{
	// S01-S06 strict, S07-S13 free, S14 last.
	FStationPlan P;
	for (int I = 0; I < 14; ++I) assert(P.Add(I < 6 || I == 13));
	assert(P.IsUnlocked(0) && !P.IsUnlocked(1) && !P.IsUnlocked(6) && !P.IsUnlocked(13));
	for (int I = 0; I < 6; ++I) { assert(P.IsUnlocked(I)); assert(P.Pass(I)); assert(!P.Pass(I)); }
	for (int I = 6; I < 13; ++I) assert(P.IsUnlocked(I));    // the free block opens together
	assert(!P.IsUnlocked(13));
	assert(P.Pass(9) && P.FirstOpen() == 6);                 // any order inside the block
	for (int I = 6; I < 13; ++I) P.Pass(I);
	assert(P.IsUnlocked(13) && !P.AllPassed() && P.PassedCount() == 13);
	P.Pass(13);
	assert(P.AllPassed() && P.FirstOpen() == -1);
	assert(!P.IsUnlocked(14) && !P.IsUnlocked(-1));
	FStationPlan Empty;
	assert(!Empty.AllPassed());
}

static void Announcements()
{
	FPaScheduler Pa;
	assert(Pa.Tick(149.0f, false) == -1);
	assert(Pa.Tick(2.0f, true) == -1);        // due, but someone is talking
	assert(Pa.Tick(0.1f, false) == 0);        // plays as soon as it is quiet
	for (int Line = 1; Line < 7; ++Line) assert(Pa.Tick(150.0f, false) == Line % FPaScheduler::LineCount);

	FPostReminders R;
	assert(R.Tick(0.0f) == 0 && R.Tick(1.0f) == -1);
	assert(R.Tick(89.0f) == -1 && R.Tick(90.0f) == 1);
	assert(R.Tick(400.0f) == 2 && R.Tick(900.0f) == -1);
	assert(std::string(FPostReminders::Clock(0)) == "20:40" && std::string(FPostReminders::Clock(2)) == "20:50");
	assert(std::string(StateClock(EState::ShipOpen)) == "18:10" && std::string(StateClock(EState::Handoff)).empty());
	assert(PostAutoAdvanceSeconds > FPostReminders::At(2));
}

static void Tokens()
{
	const std::string S = "Hold {key:Sprint} Sprint, {key:Hotbar2} Ration {key:} {key:Bro{ken";
	std::size_t B = 0, E = 0;
	std::string Name;
	assert(FindKeyToken(S, 0, B, E, Name) && Name == "Sprint" && S.substr(B, E - B) == "{key:Sprint}");
	assert(FindKeyToken(S, E, B, E, Name) && Name == "Hotbar2");
	assert(HotbarSlotNumber(Name) == 2);
	assert(!FindKeyToken(S, E, B, E, Name));   // an empty or unclosed token is left as text
	assert(HotbarSlotNumber(std::string("Hotbar0")) == 0 && HotbarSlotNumber(std::string("Hotbar10")) == 0 && HotbarSlotNumber(std::string("Sprint")) == 0);
	const std::wstring W = L"{key:Jump} Jump";
	std::wstring WName;
	assert(FindKeyToken(W, 0, B, E, WName) && WName == L"Jump" && B == 0 && E == 10);
	assert(!FindKeyToken(std::string("{key"), 0, B, E, Name));
}

int main()
{
	States();
	Timeline();
	Cues();
	HoldSkip();
	Stations();
	Announcements();
	Tokens();
	return 0;
}
