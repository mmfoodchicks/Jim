// Run from QuietRiftEnigma: g++ -std=c++20 -Wall -Wextra -Werror Tools/Tests/assessment_rules.cpp -o /tmp/qr_assessment && /tmp/qr_assessment
#include "../../Source/QuietRiftEnigma/Public/Prologue/QRAssessmentRules.h"
#include "../../Source/QuietRiftEnigma/Public/Prologue/QRPrologueRules.h"
#include <cstdio>

using namespace QRAssessment;
static int Failures = 0;
#define CHECK(X) do { if (!(X)) { ++Failures; std::printf("FAILED line %d: %s\n", __LINE__, #X); } } while (0)

static void Lockers()
{
	// The three lockers of qr_build_prologue_ship.py.
	const auto Kit = ReadGrants("FOD_FIELD_RATION:1:slot2;EQP_CANTEEN:1:slot3:ml250");
	CHECK(Kit.size() == 2);
	CHECK(Kit[0].Item == "FOD_FIELD_RATION" && Kit[0].Quantity == 1 && Kit[0].QuickSlot == 2 && Kit[0].WaterML == -1);
	CHECK(Kit[1].Item == "EQP_CANTEEN" && Kit[1].QuickSlot == 3 && Kit[1].WaterML == 250);
	const auto Rack = ReadGrants("WPN_SERVICE_PISTOL:1:slot4:rounds4;AMO_PISTOL:12");
	CHECK(Rack.size() == 2 && Rack[0].Rounds == 4 && Rack[0].QuickSlot == 4 && Rack[1].Quantity == 12 && Rack[1].QuickSlot == 0);
	const auto Axe = ReadGrants("EQP_HATCHET_T1:1:slot5");
	CHECK(Axe.size() == 1 && Axe[0].QuickSlot == 5 && Axe[0].Rounds == -1);
	CHECK(ReadGrants("AMO_PISTOL").size() == 1 && ReadGrants("AMO_PISTOL")[0].Quantity == 1);
	CHECK(ReadGrants("A:1;").size() == 1);
	// Anything unreadable: nothing at all.
	for (const char* Bad : {"A:x", "A:0", ":1", "A:1:slot0", "A:1:slot10", "A:1:slot", "A:1:pocket", "A:1;B:"}) CHECK(ReadGrants(Bad).empty());
	CHECK(ReadGrants("").empty());
}

static void Lamps()
{
	CHECK(LooksAt(1.0f, 6.0f) && LooksAt(0.9950f, 6.0f) && !LooksAt(0.99f, 6.0f));
	FHold Hold;
	for (int I = 0; I < 7; ++I) CHECK(!Hold.Step(true, 0.05f, 0.4f));
	CHECK(!Hold.Step(false, 0.05f, 0.4f) && Hold.Held == 0.0f);
	bool bDone = false;
	for (int I = 0; I < 9; ++I) bDone = Hold.Step(true, 0.05f, 0.4f);
	CHECK(bDone);
}

static ERun RunLane(float Speed, float WaitOnLine)
{
	FSprint Run;
	const float Dt = 0.05f;
	for (float T = 0.0f; T < WaitOnLine; T += Dt) CHECK(Run.Step(true, false, Dt, 4.5f) == ERun::Nothing);
	float X = 0.0f;
	for (int I = 0; I < 2000; ++I)
	{
		X += Speed * Dt;
		const ERun R = Run.Step(X < 40.0f, X >= 2000.0f && X < 2040.0f + Speed * Dt, Dt, 4.5f);
		if (R != ERun::Nothing) return R;
	}
	return ERun::Nothing;
}

static void Sprint()
{
	CHECK(RunLane(600.0f, 0.0f) == ERun::Passed);
	CHECK(RunLane(600.0f, 20.0f) == ERun::Passed);     // read the prompt first
	CHECK(RunLane(350.0f, 0.0f) == ERun::TooSlow);     // walked it
	CHECK(RunLane(60.0f, 0.0f) == ERun::Nothing);      // strolled off
	FSprint Late;
	CHECK(Late.Step(false, true, 0.05f, 4.5f) == ERun::Nothing);   // came in from the side
}

static void Gap()
{
	FGap G;
	CHECK(G.Step(true, false, false, true) == EJump::Nothing);
	CHECK(G.Step(false, false, false, false) == EJump::Nothing);   // in the air
	CHECK(G.Step(false, true, false, false) == EJump::Nothing);    // over the edge, not down yet
	CHECK(G.Step(false, true, false, true) == EJump::Passed);
	FGap In;
	In.Step(true, false, false, true);
	CHECK(In.Step(false, false, true, false) == EJump::FellIn);
	CHECK(In.Step(false, false, true, true) == EJump::Nothing);    // told once
	CHECK(In.Step(false, true, false, true) == EJump::Nothing);    // climbing out on the far side is not a jump
	CHECK(In.Step(false, false, false, false) == EJump::Nothing);
	CHECK(In.Step(true, false, false, true) == EJump::Passed);     // jumping back is
	FGap Round;
	Round.Step(true, false, false, true);
	Round.Step(false, false, false, true);                         // walked round
	CHECK(Round.Step(false, true, false, true) == EJump::Nothing);
}

static void Range()
{
	FRange R;
	CHECK(!R.NeedsMore(5, 4, 12));
	for (int I = 0; I < 5; ++I) R.Hit(false);
	CHECK(!R.Done(5));
	CHECK(!R.NeedsMore(5, 0, 1));
	CHECK(R.NeedsMore(5, 6, 0));       // nothing to reload with
	R.Reloads = 1;
	CHECK(!R.Done(5) && R.NeedsMore(5, 0, 0) && !R.NeedsMore(5, 1, 0));
	R.Hit(true);
	CHECK(R.Done(5));
	FRange Missing;
	Missing.Hit(true); Missing.Reloads = 1;
	CHECK(Missing.NeedsMore(5, 2, 1) && !Missing.NeedsMore(5, 3, 1));
}

static void Targets()
{
	CHECK(TargetStands(-1.0f) && !TargetStands(0.1f) && !TargetStands(2.1f) && TargetStands(2.5f));
	CHECK(TargetLean(-1.0f) == 0.0f && TargetLean(0.5f) == 90.0f && TargetLean(3.0f) == 0.0f);
	float Last = 0.0f;
	for (float T = 0.0f; T < TargetDownSeconds; T += 0.01f) { CHECK(TargetLean(T) >= Last); Last = TargetLean(T); }
}

static void Turns()
{
	// The gantry: S12, S13 and S14 on the same boards.
	std::vector<FTurn> Desk = {{12, true, true, false}, {13, true, true, false}, {14, true, false, false}};
	CHECK(WhoseTurn(Desk) == 0);
	Desk[0].bDone = true;
	CHECK(WhoseTurn(Desk) == 1);
	Desk[1].bDone = true;
	CHECK(WhoseTurn(Desk) == -1);   // sign-off opens when the other thirteen are done
	Desk[2].bOpen = true;
	CHECK(WhoseTurn(Desk) == 2);
	Desk[2].bPlayerIn = false;
	CHECK(WhoseTurn(Desk) == -1 && WhoseTurn({}) == -1);
}

static void Help()
{
	FHelp H;
	int Hints = 0, Offers = 0;
	for (float T = 0.0f; T < 200.0f; T += 0.5f)
	{
		const EHelp Now = H.Step(0.5f, 45.0f, 150.0f);
		Hints += Now == EHelp::Hint; Offers += Now == EHelp::Skip;
	}
	CHECK(Hints == 1 && Offers == 1);
	H.WalkedOff();
	CHECK(H.Step(0.5f, 45.0f, 150.0f) == EHelp::Skip);
	FHelp Never;
	for (int I = 0; I < 1000; ++I) CHECK(Never.Step(1.0f, 0.0f, 0.0f) == EHelp::None);
}

static void Talk()
{
	CHECK(WhichTalk(false, true, false) == ETalk::First);
	CHECK(WhichTalk(false, true, true) == ETalk::Again);
	CHECK(WhichTalk(true, true, false) == ETalk::After);
	CHECK(WhichTalk(true, false, true) == ETalk::Again);    // Sayegh has no last word
	CHECK(ResumeLine(2, 3.0f) == 1 && ResumeLine(2, 0.2f) == 2 && ResumeLine(0, 9.0f) == 0);
	// Someone has to have begun before the director reads the line out himself.
	CHECK(0.2f < QRPrologueRules::NarrateAfterSeconds);
}

int main()
{
	Lockers(); Lamps(); Sprint(); Gap(); Range(); Targets(); Turns(); Help(); Talk();
	if (Failures == 0) std::printf("assessment rules: all good\n");
	return Failures ? 1 : 0;
}
