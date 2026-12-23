// g++ -std=c++20 -Wall -Wextra -Werror -I../../Source/QRUI/Public key_rules.cpp -o /tmp/key_rules && /tmp/key_rules
#include "QRKeyRules.h"
#include <cassert>
#include <cstdio>
#include <set>
#include <string>

using namespace QRKeyRules;

static std::string Say(std::string In, EQRKey What, const char* Name)
{
	Reword(In, [&](int Row) { return Row == int(What) ? std::string(Name) : std::string(); });
	return In;
}

int main()
{
	// One default each, no two the same, on a pad neither (tap and hold are two).
	std::set<std::string> Keys, Ids, Pads;
	for (const FRow& R : Table)
	{
		assert(R.Id && R.Label && R.Word && *R.Id && *R.Label);
		assert(Keys.insert(R.Key).second && Ids.insert(R.Id).second);
		if (*R.Also) assert(Keys.insert(R.Also).second);
		if (*R.Pad)
		{
			assert(Pads.insert(std::string(R.Pad) + (R.bHold ? "+" : "")).second);
			assert(ShortOf(R.Pad));
		}
	}
	assert(Same(Of(EQRKey::Interact).Key, "F") && Same(Of(EQRKey::Pause).Key, "Escape") && Same(Of(EQRKey::Slot9).Key, "Nine"));

	// Taking somebody's key gives them the old one.
	std::string Now[Rows];
	for (int I = 0; I < Rows; ++I) Now[I] = Table[I].Key;
	assert(Swap(Now, EQRKey::Interact, std::string("E")) == EQRKey::LeanRight);
	assert(Now[int(EQRKey::Interact)] == "E" && Now[int(EQRKey::LeanRight)] == "F");
	assert(Swap(Now, EQRKey::Interact, std::string("P")) == EQRKey::Count);
	assert(Swap(Now, EQRKey::Interact, std::string("P")) == EQRKey::Count);   // again: nothing to swap with itself

	// The texts of the game.
	const auto F = EQRKey::Interact;
	assert(Say("[F] Take the tool case", F, "E") == "[E] Take the tool case");
	assert(Say("Press F at a depot to store what you carry.", F, "X") == "Press X at a depot to store what you carry.");
	assert(Say("At dusk, press F twice at your shelter", F, "X") == "At dusk, press X twice at your shelter");
	assert(Say("Not with the rope in hand. F lets go.", F, "X") == "Not with the rope in hand. X lets go.");
	assert(Say("F again to dismantle", F, "X") == "X again to dismantle");
	assert(Say("Crouch and F: the whole grid", F, "Pad up") == "Crouch and Pad up: the whole grid");
	assert(Say("F: put in 5 rifle rounds", F, "X") == "X: put in 5 rifle rounds");
	assert(Say("stand in the middle and hold F to begin.", F, "X") == "stand in the middle and hold X to begin.");
	assert(Say("One resident   /   F to assign", F, "X") == "One resident   /   X to assign");
	assert(Say("R to rotate", EQRKey::Reload, "Y") == "Y to rotate");
	assert(Say("Build more depots with B where the work is.", EQRKey::Craft, "N") == "Build more depots with N where the work is.");
	assert(Say("sip safe water with RMB.", EQRKey::Aim, "LT") == "sip safe water with LT.");
	assert(Say("Move or press Y to get up", EQRKey::Night, "U") == "Move or press U to get up");
	assert(Say("Equip your stone axe in I. Press F", EQRKey::Inventory, "P") == "Equip your stone axe in P. Press F");
	assert(Say("F", F, "X") == "X" && Say("Knap a stone flake (B).", EQRKey::Craft, "N") == "Knap a stone flake (N).");
	assert(Say("Click to place. R rotates. G cancels.", EQRKey::Drop, "J") == "Click to place. R rotates. J cancels.");
	assert(Say("3", EQRKey::Slot3, "J") == "3");
	// Not a key.
	assert(Say("I am not sure. You and I to the end.", EQRKey::Inventory, "P") == "I am not sure. You and I to the end.");
	assert(Say("Ship F-14 to orbit", F, "X") == "Ship F-14 to orbit");
	assert(Say("Bench A to D", F, "X") == "Bench A to D");
	assert(Say("Slots 1 to 4", EQRKey::Slot1, "X") == "Slots 1 to 4");
	assert(Say("Flask", F, "X") == "Flask");
	// Twice in one text, and a longer name than the old one.
	assert(Say("[F] or press F", F, "Middle") == "[Middle] or press Middle");

	// The stick: still in the middle, full before the rim, no jump between.
	using namespace QRPadRules;
	assert(Clean({ .1f, .1f }).X == 0.0f);
	assert(std::fabs(Clean({ 1.0f, 0.0f }).X - 1.0f) < 1e-5f && Clean({ .0f, -1.0f }).Y < -.99f);
	assert(Clean({ DeadZone + .01f, 0.0f }).X < .03f);
	assert(Clean({ .6f, 0.0f }, 2.0f).X < Clean({ .6f, 0.0f }).X);

	// Tap and hold.
	FButton B;
	bool A1 = false, A2 = false;
	Press(B);
	for (int I = 0; I < 5; ++I) { Step(B, .016f, true, A1, A2); assert(!A1 && !A2); }
	Release(B);
	int Told = 0;
	for (int I = 0; I < 5; ++I) { Step(B, .016f, true, A1, A2); Told += A1; assert(!A2); }
	assert(Told == int(TapFrames));
	Press(B);
	for (int I = 0; I < 30; ++I) Step(B, .016f, true, A1, A2);
	assert(A2 && !A1);
	Release(B);
	Step(B, .016f, true, A1, A2);
	assert(!A1 && !A2);   // a long press is no tap
	// One meaning only: at once, and as long as it is down.
	Press(B);
	Step(B, .016f, false, A1, A2);
	assert(A1);
	for (int I = 0; I < 60; ++I) { Step(B, .016f, false, A1, A2); assert(A1 && !A2); }
	Release(B);
	Step(B, .016f, false, A1, A2);
	assert(!A1);          // let go is let go
	Press(B);
	Release(B);           // both between two frames: still heard
	Step(B, .016f, false, A1, A2);
	assert(A1);
	std::puts("key_rules: ok");
}
