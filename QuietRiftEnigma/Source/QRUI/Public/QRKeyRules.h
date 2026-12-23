#pragma once

// Every key of the game in one table: what it does, its default on keyboard
// and mouse, its button on a pad, and the word texts use for it. Plus the rules
// for a pad's sticks and for texts that name a key the player has changed.
// Engine-free; tested by Tools/Tests/key_rules.cpp.

#include <cmath>
#include <cstddef>

enum class EQRKey : unsigned char
{
	Forward, Back, Left, Right, Jump, Sprint, Crouch, Prone, LeanLeft, LeanRight,
	Interact, Fire, Aim, Reload, Rounds, Drop, Light, Whistle, Study,
	Craft, Inventory, Codex, Map, Browser, Night, BeltNext, BeltPrev,
	Slot1, Slot2, Slot3, Slot4, Slot5, Slot6, Slot7, Slot8, Slot9,
	Pause, Count
};

namespace QRKeyRules
{
	constexpr int Rows = static_cast<int>(EQRKey::Count);

	struct FRow
	{
		const char* Id;       // in GameUserSettings.ini
		const char* Label;    // on the settings page
		const char* Key;      // the engine's name of the key
		const char* Also;     // a second default, as long as nobody else wants it
		const char* Word;     // how texts call the default
		const char* Pad;      // button on a pad, "" = none
		bool bHold;           // held a moment; the same button tapped does something else
	};

	inline constexpr FRow Table[Rows] = {
		{ "Forward",   "Walk forward",             "W",                "", "W",     "", false },
		{ "Back",      "Walk back",                "S",                "", "S",     "", false },
		{ "Left",      "Walk left",                "A",                "", "A",     "", false },
		{ "Right",     "Walk right",               "D",                "", "D",     "", false },
		{ "Jump",      "Jump, climb over",         "SpaceBar",         "", "Space", "Gamepad_FaceButton_Bottom", false },
		{ "Sprint",    "Run",                      "LeftShift",        "", "Shift", "Gamepad_LeftThumbstick", false },
		{ "Crouch",    "Crouch",                   "LeftControl",      "C", "Ctrl", "Gamepad_FaceButton_Right", false },
		{ "Prone",     "Lie flat",                 "Z",                "", "Z",     "Gamepad_FaceButton_Right", true },
		{ "LeanLeft",  "Lean left",                "Q",                "", "Q",     "Gamepad_LeftShoulder", false },
		{ "LeanRight", "Lean right",               "E",                "", "E",     "Gamepad_RightShoulder", false },
		{ "Interact",  "Use, take, talk",          "F",                "", "F",     "Gamepad_FaceButton_Left", false },
		{ "Fire",      "Shoot, swing",             "LeftMouseButton",  "", "LMB",   "Gamepad_RightTrigger", false },
		{ "Aim",       "Aim, use what you hold",   "RightMouseButton", "", "RMB",   "Gamepad_LeftTrigger", false },
		{ "Reload",    "Reload, turn an item",     "R",                "", "R",     "Gamepad_FaceButton_Top", false },
		{ "Rounds",    "Kind of round",            "T",                "", "T",     "Gamepad_FaceButton_Top", true },
		{ "Drop",      "Put down what you hold",   "G",                "", "G",     "Gamepad_RightThumbstick", true },
		{ "Light",     "Torch or headlamp",        "L",                "", "L",     "Gamepad_DPad_Down", false },
		{ "Whistle",   "Whistle for an animal",    "H",                "", "H",     "Gamepad_DPad_Down", true },
		{ "Study",     "Study an animal (hold)",   "V",                "", "V",     "Gamepad_DPad_Up", true },
		{ "Craft",     "Craft and build",          "B",                "", "B",     "Gamepad_Special_Left", true },
		{ "Inventory", "Pack",                     "I",                "", "I",     "Gamepad_Special_Left", false },
		{ "Codex",     "Journal",                  "K",                "", "K",     "Gamepad_Special_Right", true },
		{ "Map",       "Map",                      "M",                "", "M",     "Gamepad_RightThumbstick", false },
		{ "Browser",   "Item list (creative)",     "Tab",              "", "Tab",   "Gamepad_DPad_Left", true },
		{ "Night",     "Answer: sleep until dawn", "Y",                "", "Y",     "Gamepad_DPad_Up", false },
		{ "BeltNext",  "Next on the belt",         "MouseScrollDown",  "", "wheel", "Gamepad_DPad_Right", false },
		{ "BeltPrev",  "Last on the belt",         "MouseScrollUp",    "", "wheel", "Gamepad_DPad_Left", false },
		{ "Slot1", "Belt 1", "One",   "", "1", "", false }, { "Slot2", "Belt 2", "Two",   "", "2", "", false },
		{ "Slot3", "Belt 3", "Three", "", "3", "", false }, { "Slot4", "Belt 4", "Four",  "", "4", "", false },
		{ "Slot5", "Belt 5", "Five",  "", "5", "", false }, { "Slot6", "Belt 6", "Six",   "", "6", "", false },
		{ "Slot7", "Belt 7", "Seven", "", "7", "", false }, { "Slot8", "Belt 8", "Eight", "", "8", "", false },
		{ "Slot9", "Belt 9", "Nine",  "", "9", "", false },
		{ "Pause",     "Menu",                     "Escape",           "", "Esc",   "Gamepad_Special_Right", false },
	};

	constexpr const FRow& Of(EQRKey What) { return Table[static_cast<int>(What)]; }

	// ── Short names ──────────────────────────────────────────────────
	struct FShort { const char* Key; const char* Name; };
	inline constexpr FShort Shorts[] = {
		{ "SpaceBar", "Space" }, { "LeftShift", "Shift" }, { "RightShift", "Right Shift" }, { "LeftControl", "Ctrl" },
		{ "RightControl", "Right Ctrl" }, { "LeftAlt", "Alt" }, { "Escape", "Esc" }, { "LeftMouseButton", "LMB" },
		{ "RightMouseButton", "RMB" }, { "MiddleMouseButton", "MMB" }, { "ThumbMouseButton", "Mouse 4" },
		{ "ThumbMouseButton2", "Mouse 5" }, { "MouseScrollDown", "Wheel down" }, { "MouseScrollUp", "Wheel up" },
		{ "One", "1" }, { "Two", "2" }, { "Three", "3" }, { "Four", "4" }, { "Five", "5" }, { "Six", "6" },
		{ "Seven", "7" }, { "Eight", "8" }, { "Nine", "9" }, { "Zero", "0" },
		{ "Gamepad_FaceButton_Bottom", "A" }, { "Gamepad_FaceButton_Right", "B" }, { "Gamepad_FaceButton_Left", "X" },
		{ "Gamepad_FaceButton_Top", "Y" }, { "Gamepad_LeftShoulder", "LB" }, { "Gamepad_RightShoulder", "RB" },
		{ "Gamepad_LeftTrigger", "LT" }, { "Gamepad_RightTrigger", "RT" }, { "Gamepad_LeftThumbstick", "Left stick" },
		{ "Gamepad_RightThumbstick", "Right stick" }, { "Gamepad_Special_Left", "View" }, { "Gamepad_Special_Right", "Menu" },
		{ "Gamepad_DPad_Up", "Pad up" }, { "Gamepad_DPad_Down", "Pad down" }, { "Gamepad_DPad_Left", "Pad left" },
		{ "Gamepad_DPad_Right", "Pad right" },
	};
	constexpr bool Same(const char* A, const char* B)
	{
		while (*A && *A == *B) { ++A; ++B; }
		return *A == *B;
	}
	// Null = the engine's own display name will do.
	constexpr const char* ShortOf(const char* Key)
	{
		for (const FShort& S : Shorts) if (Same(S.Key, Key)) return S.Name;
		return nullptr;
	}

	// ── A new key ────────────────────────────────────────────────────
	// Whoever had it takes the old one in exchange, so nothing is left without
	// a key. Keys are any comparable names. Returns who had it, or Count.
	template <class TKey>
	EQRKey Swap(TKey (&Keys)[Rows], EQRKey What, const TKey& Wanted)
	{
		const int Me = static_cast<int>(What);
		for (int I = 0; I < Rows; ++I)
		{
			if (I == Me || !(Keys[I] == Wanted)) continue;
			Keys[I] = Keys[Me];
			Keys[Me] = Wanted;
			return static_cast<EQRKey>(I);
		}
		Keys[Me] = Wanted;
		return EQRKey::Count;
	}

	// ── Texts that name a key ────────────────────────────────────────
	// "Press F", "[F] Take", "R to rotate", "crouch and F": the word becomes
	// whatever the player has put there. "I" the person and "2 B" stay.
	namespace Text
	{
		template <class C> constexpr bool Alnum(C X)
		{
			return (X >= 'a' && X <= 'z') || (X >= 'A' && X <= 'Z') || (X >= '0' && X <= '9') || X == '\'' || X == '-' || X == '_';
		}
		template <class C> constexpr C Lower(C X) { return X >= 'A' && X <= 'Z' ? C(X + ('a' - 'A')) : X; }

		// Does Word stand at At, any case?
		template <class S> bool Here(const S& In, std::size_t At, const char* Word)
		{
			for (; *Word; ++Word, ++At)
			{
				if (At >= In.size() || Lower(In[At]) != typename S::value_type(*Word)) return false;
			}
			return true;
		}
		// Does the word before At (after blanks) read one of these?
		template <class S> bool After(const S& In, std::size_t At, bool bPerson)
		{
			std::size_t End = At;
			while (End > 0 && In[End - 1] == ' ') --End;
			if (End == At) return false;
			std::size_t Begin = End;
			while (Begin > 0 && Alnum(In[Begin - 1])) --Begin;
			constexpr const char* Words[] = { "press", "hold", "with", "key", "tap", "in", "and" };
			for (int I = 0; I < 7; ++I)
			{
				// "you and I": only the pack's own letter is a word in English too.
				if (bPerson && I == 6) break;
				if (!bPerson && I == 5) continue;
				std::size_t N = 0;
				while (Words[I][N]) ++N;
				if (N == End - Begin && Here(In, Begin, Words[I])) return true;
			}
			return false;
		}
		template <class S> bool Before(const S& In, std::size_t End)
		{
			constexpr const char* Words[] = { ": ", " to ", " again", " lets", " twice", " takes", " rotates", " cancels", " + ", " on ", " at " };
			for (const char* W : Words) if (Here(In, End, W)) return true;
			return false;
		}
	}

	// NameOf(row) gives the new name, empty = as it was. True = something changed.
	template <class S, class F>
	bool Reword(S& In, F&& NameOf)
	{
		bool bChanged = false;
		for (std::size_t At = 0; At < In.size(); )
		{
			if (!Text::Alnum(In[At]) || (At > 0 && Text::Alnum(In[At - 1]))) { ++At; continue; }
			std::size_t End = At;
			while (End < In.size() && Text::Alnum(In[End])) ++End;
			int Row = -1;
			for (int I = 0; I < Rows && Row < 0; ++I)
			{
				const char* W = Table[I].Word;
				std::size_t N = 0;
				bool bSame = true;
				for (; W[N]; ++N) if (At + N >= End || In[At + N] != typename S::value_type(W[N])) { bSame = false; break; }
				if (bSame && At + N == End) Row = I;
			}
			if (Row < 0) { At = End; continue; }
			const bool bButton = End - At == 3 && In[At + 1] == 'M' && In[At + 2] == 'B';
			const bool bPerson = End - At == 1 && In[At] == 'I';
			const bool bDigit  = In[At] >= '0' && In[At] <= '9';
			const bool bAlone  = At == 0 && End == In.size() && !bDigit;
			const bool bFramed = bAlone || (At > 0 && End < In.size()
				&& ((In[At - 1] == '[' && In[End] == ']') || (!bDigit && In[At - 1] == '(' && In[End] == ')')));
			if (!bButton && !bFramed && (bDigit || (!Text::After(In, At, bPerson) && (bPerson || !Text::Before(In, End))))) { At = End; continue; }
			const S Name = NameOf(Row);
			if (Name.empty()) { At = End; continue; }
			In.replace(At, End - At, Name);
			At += Name.size();
			bChanged = true;
		}
		return bChanged;
	}
}

// ── A pad ────────────────────────────────────────────────────────────
namespace QRPadRules
{
	constexpr float HoldSeconds   = 0.35f;   // longer = the button's second meaning
	constexpr float TapFrames     = 2;       // a tap is sent for so many frames
	constexpr float DeadZone      = 0.22f;
	constexpr float FullAt        = 0.95f;
	constexpr float LookPerSecond = 62.0f;   // in mouse counts at full tilt: about 155 degrees
	constexpr float LookRiseShare = 0.72f;   // up and down is slower
	constexpr float CursorCm      = 1150.0f; // the menu cursor, pixels a second at 1080 lines
	constexpr float WheelPerSecond = 9.0f;

	struct FStick { float X = 0.0f, Y = 0.0f; };

	// Nothing near the middle, all of it before the rim, and the same in every direction.
	inline FStick Clean(FStick In, float Power = 1.0f)
	{
		const float Length = std::sqrt(In.X * In.X + In.Y * In.Y);
		if (Length <= DeadZone) return {};
		float Share = (Length - DeadZone) / (FullAt - DeadZone);
		if (Share > 1.0f) Share = 1.0f;
		Share = std::pow(Share, Power);
		return { In.X / Length * Share, In.Y / Length * Share };
	}

	// One button with two meanings. bTap: what it does when let go at once.
	struct FButton
	{
		bool  bDown = false;
		bool  bLong = false;    // it has been held long enough
		bool  bSaid = false;    // its first meaning has been told already
		float Held  = 0.0f;
		int   Tap   = 0;        // frames the tap still goes on
	};
	inline void Press(FButton& B) { if (!B.bDown) { B.bDown = true; B.bLong = B.bSaid = false; B.Held = 0.0f; } }
	inline void Release(FButton& B)
	{
		if (B.bDown && !B.bLong && !B.bSaid) B.Tap = int(TapFrames);
		B.bDown = B.bLong = false;
	}
	// What it says this frame. bTwo = it has a second meaning; without one the
	// first counts from the moment it is pressed until it is let go.
	inline void Step(FButton& B, float Seconds, bool bTwo, bool& bFirst, bool& bSecond)
	{
		bFirst = bSecond = false;
		if (B.bDown)
		{
			B.Held += Seconds;
			if (B.Held >= HoldSeconds) B.bLong = true;
			if (!bTwo) bFirst = B.bSaid = true;
			else bSecond = B.bLong;
		}
		if (B.Tap > 0)
		{
			--B.Tap;
			bFirst = true;
		}
	}
}
