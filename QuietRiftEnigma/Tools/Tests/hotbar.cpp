// Hotbar swap rules, outside Unreal.
//   g++ -std=c++17 -Wall -Wextra -Wshadow -I../../Source/QuietRiftEnigma/Private hotbar.cpp -o hotbar && ./hotbar
//
// Sim mirrors UQRHotbarComponent's server side (SelectSlot, StepSelection,
// BeginOrRetargetSwap, OnSwapMidpoint, OnSwapFinished) and the inventory's
// hand equip / stow, with the timer manager replaced by a single pending
// event. Items are ints; every item is always in exactly one place.
#include "QRHotbarLogic.h"

#include <cmath>
#include <cstdio>
#include <map>
#include <vector>

namespace
{
	int Failures = 0;
	void Check(bool bOk, const char* What)
	{
		std::printf("  %s %s\n", bOk ? "ok  " : "FAIL", What);
		if (!bOk) ++Failures;
	}

	enum class Where { Grid, NeedsSpace, Hand, Offhand, Gone };

	constexpr float Lower = 0.45f;
	constexpr float Raise = 0.55f;

	struct Sim
	{
		int Slots[9] = {};
		std::map<int, Where> Loc;
		int Hand = 0;
		int Offhand = 0;
		int FreeCells = 10;          // grid room, one cell per item here

		unsigned char Phase = QRHotbarLogic::PhaseNone;
		int SwapTarget = -1;
		int Active = -1;

		double Now = 0.0;
		double EventAt = -1.0;
		int EventKind = 0;           // 1 midpoint, 2 finished

		unsigned char Vis = QRHotbarLogic::PhaseNone;
		double VisStart = 0.0;
		float VisA0 = 0.f;

		int HandChanges = 0;
		int NoRoomNotices = 0;
		float MaxAlphaJump = 0.f;    // largest alpha change across one 1/120 s frame

		void Give(int Item, Where At)
		{
			Loc[Item] = At;
			if (At == Where::Grid) --FreeCells;
			if (At == Where::Hand) Hand = Item;
			if (At == Where::Offhand) Offhand = Item;
		}
		bool Carried(int Item) const
		{
			auto It = Loc.find(Item);
			return It != Loc.end() && It->second != Where::Gone;
		}
		int HandSlotIndex() const
		{
			if (!Hand) return -1;
			for (int i = 0; i < 9; ++i) if (Slots[i] == Hand) return i;
			return -1;
		}
		int Display() const { return Phase == QRHotbarLogic::PhaseLower ? SwapTarget : Active; }
		float Alpha() const
		{
			return QRHotbarLogic::LowerAlpha(Vis, VisA0, float(Now - VisStart), Lower, Raise);
		}
		void SetVis(unsigned char P)
		{
			VisA0 = Alpha();
			VisStart = Now;
			Vis = P;
		}

		// Inventory side ------------------------------------------------
		void Stow(int Item)
		{
			if (FreeCells > 0) { --FreeCells; Loc[Item] = Where::Grid; }
			else { Loc[Item] = Where::NeedsSpace; ++NoRoomNotices; }
		}
		void TakeOut(int Item)
		{
			if (Loc[Item] == Where::Grid) ++FreeCells;
			if (Loc[Item] == Where::Offhand) Offhand = 0;
		}
		void EquipToHand(int Want)
		{
			const int Prev = Hand;
			TakeOut(Want);                 // frees its cells first
			if (Prev) Stow(Prev);
			Hand = Want;
			Loc[Want] = Where::Hand;
			++HandChanges;
		}
		void ClearHand()
		{
			if (!Hand) return;
			Stow(Hand);
			Hand = 0;
			++HandChanges;
		}
		void Drop(int Item)
		{
			if (Loc[Item] == Where::Grid) ++FreeCells;
			if (Hand == Item) Hand = 0;
			if (Offhand == Item) Offhand = 0;
			Loc[Item] = Where::Gone;
			for (int& S : Slots) if (S == Item) S = 0;
		}

		// Hotbar side ---------------------------------------------------
		void Select(int Slot)
		{
			const bool bHas = Slot >= 0 && Slots[Slot] != 0;
			const int T = QRHotbarLogic::ResolveSelect(Slot, bHas, HandSlotIndex(), Hand == 0, Phase, SwapTarget);
			if (T == QRHotbarLogic::NoChange) return;
			Begin(T);
		}
		void Step(int Dir)
		{
			bool Filled[9];
			for (int i = 0; i < 9; ++i) Filled[i] = Slots[i] != 0;
			const int N = QRHotbarLogic::StepFrom(Display(), Dir, Filled, 9);
			if (N >= 0) Select(N);
		}
		void Begin(int T)
		{
			SwapTarget = T;
			if (Phase == QRHotbarLogic::PhaseLower)
			{
				if (QRHotbarLogic::KeepsHand(T, HandSlotIndex(), Hand == 0))
				{
					Phase = QRHotbarLogic::PhaseRaise;
					const float Up = QRHotbarLogic::RaiseTimeFrom(Alpha(), Raise);
					SetVis(QRHotbarLogic::PhaseRaise);
					EventAt = Now + Up;
					EventKind = 2;
				}
				return;
			}
			const float Rem = QRHotbarLogic::LowerTimeFrom(Alpha(), Lower);
			Phase = QRHotbarLogic::PhaseLower;
			SetVis(QRHotbarLogic::PhaseLower);
			EventAt = Now + Rem;
			EventKind = 1;
		}
		void Midpoint()
		{
			const int Prev = Hand;
			if (SwapTarget < 0) ClearHand();
			else
			{
				const int Want = Slots[SwapTarget];
				if (Want && Want != Prev && Carried(Want)) EquipToHand(Want);
			}
			(void)Prev;
			Active = HandSlotIndex();
			SwapTarget = Active;
			Phase = QRHotbarLogic::PhaseRaise;
			SetVis(QRHotbarLogic::PhaseRaise);
			EventAt = Now + QRHotbarLogic::RaiseTimeFrom(1.f, Raise);
			EventKind = 2;
		}
		void Finish()
		{
			Phase = QRHotbarLogic::PhaseNone;
			Active = HandSlotIndex();
			EventAt = -1.0;
		}
		void Run(double Seconds)
		{
			const double End = Now + Seconds;
			const double Frame = 1.0 / 120.0;
			while (Now < End - 1e-9)
			{
				const float A0 = Alpha();
				double Next = Now + Frame < End ? Now + Frame : End;
				if (EventAt >= 0.0 && EventAt <= Next)
				{
					Now = EventAt;
					const int K = EventKind;
					EventAt = -1.0;
					if (K == 1) Midpoint(); else Finish();
				}
				else Now = Next;
				const float Jump = std::fabs(Alpha() - A0);
				if (Jump > MaxAlphaJump) MaxAlphaJump = Jump;
			}
		}

		bool Conserved(int Expected) const
		{
			int N = 0;
			int InHand = 0;
			for (const auto& KV : Loc)
			{
				if (KV.second == Where::Gone) continue;
				++N;
				if (KV.second == Where::Hand) { ++InHand; if (KV.first != Hand) return false; }
				if (KV.second == Where::Offhand && KV.first != Offhand) return false;
			}
			return N == Expected && InHand == (Hand ? 1 : 0);
		}
	};

	constexpr int Pick = 1, Axe = 2, Knife = 3, Food = 4;

	Sim Kit()
	{
		Sim S;
		S.Give(Pick, Where::Hand);
		S.Give(Axe, Where::Grid);      // in the backpack
		S.Give(Knife, Where::Grid);
		S.Slots[0] = Pick;
		S.Slots[1] = Axe;
		S.Slots[2] = Knife;
		S.Active = 0;
		return S;
	}
}

int main()
{
	// Per-frame alpha step at 120 fps for a full-speed lower is 1/(120*0.45) ~ 0.0185.
	const float Smooth = 1.f / (120.f * Lower) + 1e-3f;

	std::printf("pick -> axe\n");
	{
		Sim S = Kit();
		S.Select(1);
		S.Run(0.2);
		Check(S.Hand == Pick && S.Alpha() > 0.4f && S.Alpha() < 0.5f, "0.2 s: pick still in hand, going down");
		S.Run(0.26);
		Check(S.Hand == Axe && S.Loc[Pick] == Where::Grid, "0.46 s: axe in hand, pick in the backpack");
		Check(S.Alpha() > 0.95f, "swap happens out of view");
		S.Run(0.53);
		Check(S.Phase == QRHotbarLogic::PhaseRaise, "0.99 s: still raising");
		S.Run(0.02);
		Check(S.Phase == QRHotbarLogic::PhaseNone && S.Alpha() == 0.f, "1.01 s: done, axe up");
		Check(S.Active == 1 && S.HandChanges == 1, "one hand change, slot 2 active");
		Check(S.MaxAlphaJump <= Smooth, "no pops");
		Check(S.Conserved(3), "3 items, each in one place");
	}

	std::printf("draw indicator\n");
	{
		Sim S = Kit();
		Check(QRHotbarLogic::SwapProgress(S.Vis, S.Alpha()) < 0.f, "at rest: no indicator");
		S.Select(1);
		float Last = -1.f, AtEnd = -1.f;
		bool bRising = true;
		for (int F = 0; F < 119; ++F)   // 0.99 s of a 1.0 s swap
		{
			S.Run(1.0 / 120.0);
			const float P = QRHotbarLogic::SwapProgress(S.Vis, S.Alpha());
			if (P < Last - 1e-5f) bRising = false;
			Last = P;
		}
		AtEnd = Last;
		Check(bRising, "fills steadily through lower and raise");
		Check(AtEnd > 0.97f && AtEnd <= 1.f, "nearly full as the axe comes up");
		S.Run(0.05);
		Check(QRHotbarLogic::SwapProgress(S.Vis, S.Alpha()) < 0.f, "clears once the axe is up");
	}

	std::printf("rapid scroll\n");
	{
		Sim S = Kit();
		S.Step(+1);  S.Run(0.04);   // -> axe
		S.Step(+1);  S.Run(0.04);   // -> knife
		Check(S.SwapTarget == 2 && S.Phase == QRHotbarLogic::PhaseLower, "retargets while lowering");
		S.Run(1.0);
		Check(S.Hand == Knife && S.HandChanges == 1, "lands on the knife with one hand change");
		Check(S.Conserved(3), "conserved");

		Sim W = Kit();
		W.Step(+1); W.Run(0.03);
		W.Step(+1); W.Run(0.03);
		W.Step(+1); W.Run(0.03);    // wraps back to the pick in hand
		Check(W.Phase == QRHotbarLogic::PhaseRaise, "wrapping back to the item in hand turns it around");
		W.Run(1.0);
		Check(W.Hand == Pick && W.HandChanges == 0 && W.Phase == QRHotbarLogic::PhaseNone, "pick kept, nothing moved");
		Check(W.MaxAlphaJump <= Smooth, "no pops on turnaround");

		Sim E = Kit();
		E.Slots[1] = 0; E.Slots[2] = 0;
		E.Step(+1); E.Step(-1);
		Check(E.Phase == QRHotbarLogic::PhaseNone, "one filled slot: the wheel does nothing");
	}

	std::printf("cancel and repeats\n");
	{
		Sim S = Kit();
		S.Select(1); S.Run(0.3);
		const float At = S.Alpha();
		S.Select(0);                // the slot in hand
		Check(S.Phase == QRHotbarLogic::PhaseRaise && std::fabs(S.Alpha() - At) < 1e-4f, "cancel turns back up from where it is");
		S.Run(At * Raise + 0.02);
		Check(S.Phase == QRHotbarLogic::PhaseNone && S.Hand == Pick && S.HandChanges == 0, "cancel: back up in under the full time, nothing moved");

		Sim R = Kit();
		R.Select(1); R.Run(0.1); R.Select(1); R.Run(0.1); R.Select(1);
		R.Run(0.4); R.Select(1);    // raising
		R.Run(0.1); R.Select(1);
		Check(R.Hand == Axe && R.Phase != QRHotbarLogic::PhaseLower, "repeat presses of the target do not restart or holster");
		R.Run(1.0);
		Check(R.Hand == Axe && R.HandChanges == 1, "one hand change");
		R.Select(1);
		R.Run(1.1);
		Check(R.Hand == 0 && R.Loc[Axe] == Where::Grid, "idle press of the slot in hand puts it away");
		R.Select(1);
		R.Run(1.1);
		Check(R.Hand == Axe, "and again takes it out");
		Check(R.Conserved(3), "conserved");
	}

	std::printf("retarget mid-raise\n");
	{
		Sim S = Kit();
		S.Select(1); S.Run(0.7);    // axe coming up
		const float At = S.Alpha();
		S.Select(2);
		Check(S.Phase == QRHotbarLogic::PhaseLower && std::fabs(S.Alpha() - At) < 1e-4f, "turns down from where it is");
		S.Run(QRHotbarLogic::LowerTimeFrom(At, Lower) + 0.01);
		Check(S.Hand == Knife, "knife in hand at the new midpoint");
		S.Run(1.0);
		Check(S.HandChanges == 2 && S.MaxAlphaJump <= Smooth, "two changes, no pops");
		Check(S.Conserved(3), "conserved");
	}

	std::printf("full storage\n");
	{
		Sim S = Kit();
		S.FreeCells = 0;            // the axe's own cell frees when it comes out
		S.Select(1); S.Run(1.1);
		Check(S.Hand == Axe && S.Loc[Pick] == Where::Grid && S.NoRoomNotices == 0, "the pick takes the axe's place");

		Sim F = Kit();
		F.Give(Food, Where::Offhand);
		F.Slots[3] = Food;
		F.FreeCells = 0;
		F.Select(3); F.Run(1.1);    // offhand item frees no grid room
		Check(F.Hand == Food && F.Offhand == 0, "offhand item moves to the hand, not copied");
		Check(F.Loc[Pick] == Where::NeedsSpace && F.NoRoomNotices == 1, "no room: the pick waits under Needs space, with a notice");
		Check(F.Conserved(4), "nothing lost or duplicated");
	}

	std::printf("target gone mid-swap\n");
	{
		Sim S = Kit();
		S.Select(1); S.Run(0.2);
		S.Drop(Axe);
		S.Run(1.0);
		Check(S.Hand == Pick && S.HandChanges == 0 && S.Phase == QRHotbarLogic::PhaseNone, "dropped target: pick stays in hand");
		Check(S.Active == 0, "active slot back on the pick");
		Check(S.Conserved(2), "conserved");

		Sim H = Kit();
		H.Select(0); H.Run(0.2);    // put the pick away
		H.Drop(Pick);
		H.Run(1.0);
		Check(H.Hand == 0 && H.Active == -1 && H.Conserved(2), "dropping the item being put away is safe");
	}

	std::printf("holster and draw from empty hands\n");
	{
		Sim S = Kit();
		S.Select(5);                // an empty slot
		S.Run(1.1);
		Check(S.Hand == 0 && S.Loc[Pick] == Where::Grid, "empty slot puts the hands away");
		S.Select(6);
		Check(S.Phase == QRHotbarLogic::PhaseNone, "another empty slot with empty hands: nothing");
		S.Step(+1);
		Check(S.SwapTarget == 0, "wheel from empty hands picks the first filled slot");
		S.Run(1.1);
		Check(S.Hand == Pick && S.Conserved(3), "pick back out");
	}

	std::printf("%s (%d failure%s)\n", Failures ? "FAILED" : "PASSED", Failures, Failures == 1 ? "" : "s");
	return Failures ? 1 : 0;
}
