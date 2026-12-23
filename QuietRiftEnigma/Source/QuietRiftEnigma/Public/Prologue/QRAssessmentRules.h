#pragma once

// The ship before the crash, with no engine types (Tools/Tests/assessment_rules.cpp):
// what each of the fourteen stations counts as done, what a locker hands out,
// and how one of the crew gets through what they have to say.
// Used by AQRAssessmentStation, AQRIssueLocker, AQRAssessmentTarget and AQRPrologueNPC.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

namespace QRAssessment
{
	// ── What a locker hands out ──────────────────────────────────
	// "WPN_SERVICE_PISTOL:1:slot4:rounds4;AMO_PISTOL:12"
	struct FGrant
	{
		std::string Item;
		int Quantity = 1;
		int QuickSlot = 0;     // 1 to 9, 0 = none
		int WaterML = -1;      // canteens: what is in it, clean
		int Rounds = -1;       // guns: what is loaded
	};

	inline bool ReadNumber(const std::string& Text, size_t From, int& Out)
	{
		if (From >= Text.size()) return false;
		for (size_t I = From; I < Text.size(); ++I) if (Text[I] < '0' || Text[I] > '9') return false;
		Out = std::atoi(Text.c_str() + From);
		return true;
	}

	// Empty when any part of it can't be read: a half-filled locker would leave a station that can't be passed.
	inline std::vector<FGrant> ReadGrants(const std::string& Spec)
	{
		std::vector<FGrant> Out;
		size_t At = 0;
		while (At < Spec.size())
		{
			const size_t End = std::min(Spec.find(';', At), Spec.size());
			const std::string Entry = Spec.substr(At, End - At);
			At = End + 1;
			if (Entry.empty()) continue;
			FGrant G;
			size_t Field = 0;
			int Index = 0;
			while (Field <= Entry.size())
			{
				const size_t Stop = std::min(Entry.find(':', Field), Entry.size());
				const std::string Word = Entry.substr(Field, Stop - Field);
				Field = Stop + 1;
				bool bRead = true;
				if (Index == 0) { G.Item = Word; bRead = !Word.empty(); }
				else if (Index == 1) bRead = ReadNumber(Word, 0, G.Quantity) && G.Quantity > 0;
				else if (Word.rfind("slot", 0) == 0) bRead = ReadNumber(Word, 4, G.QuickSlot) && G.QuickSlot >= 1 && G.QuickSlot <= 9;
				else if (Word.rfind("ml", 0) == 0) bRead = ReadNumber(Word, 2, G.WaterML);
				else if (Word.rfind("rounds", 0) == 0) bRead = ReadNumber(Word, 6, G.Rounds);
				else bRead = false;
				if (!bRead) return {};
				++Index;
			}
			Out.push_back(G);
		}
		return Out;
	}

	// ── Looking at something ─────────────────────────────────────
	// Cosine is that of the angle between the look and the thing.
	inline bool LooksAt(float Cosine, float ConeDegrees)
	{
		return Cosine >= std::cos(ConeDegrees * 3.14159265f / 180.0f);
	}

	// Held on it without a break for as long as asked.
	struct FHold
	{
		float Held = 0.0f;
		bool Step(bool bOnIt, float Dt, float Need)
		{
			Held = bOnIt ? Held + Dt : 0.0f;
			return Held >= Need;
		}
	};

	// S06: how close the look has to be, and for how long, to read a number out loud.
	constexpr float PlacardConeDegrees = 6.0f, PlacardSeconds = 0.25f;

	// ── S02, the sprint ──────────────────────────────────────────
	enum class ERun { Nothing, Passed, TooSlow };

	// The clock starts when the foot leaves the line, not when it first
	// touches it: standing there to read the prompt costs nobody the run.
	struct FSprint
	{
		bool bArmed = false;
		float Seconds = 0.0f;

		ERun Step(bool bOnStart, bool bOnFinish, float Dt, float Limit)
		{
			if (bOnStart) { bArmed = true; Seconds = 0.0f; return ERun::Nothing; }
			if (!bArmed) return ERun::Nothing;
			Seconds += Dt;
			if (bOnFinish) { bArmed = false; return Seconds <= Limit ? ERun::Passed : ERun::TooSlow; }
			if (Seconds > Limit * 4.0f) bArmed = false;   // wandered off
			return ERun::Nothing;
		}
	};

	// ── S03, the gap ─────────────────────────────────────────────
	// From one edge to the other with no foot in the foam. Either way round:
	// whoever climbed out on the far side may jump back.
	enum class ESide { None, Near, Far };
	enum class EJump { Nothing, Passed, FellIn };

	struct FGap
	{
		ESide From = ESide::None;

		EJump Step(bool bNear, bool bFar, bool bInPit, bool bOnGround)
		{
			if (bInPit)
			{
				const bool bCounted = From != ESide::None;
				From = ESide::None;
				return bCounted ? EJump::FellIn : EJump::Nothing;
			}
			if (!bOnGround) return EJump::Nothing;
			const ESide Here = bNear ? ESide::Near : bFar ? ESide::Far : ESide::None;
			const bool bAcross = Here != ESide::None && From != ESide::None && Here != From;
			From = Here;
			return bAcross ? EJump::Passed : EJump::Nothing;
		}
	};

	// ── S10, the range ───────────────────────────────────────────
	struct FRange
	{
		int Hits = 0, Aimed = 0, Reloads = 0;

		void Hit(bool bDownSights) { ++Hits; if (bDownSights) ++Aimed; }
		bool Done(int Need) const { return Hits >= Need && Aimed > 0 && Reloads > 0; }

		// Not enough left in the gun and the pocket to finish: more goes on the rack.
		bool NeedsMore(int Need, int Loaded, int Spare) const
		{
			const int Shots = std::max(Need - Hits, Aimed > 0 ? 0 : 1);
			// A reload needs a round to put in.
			return Loaded + Spare < Shots || (Reloads == 0 && Spare == 0);
		}
	};

	// Seconds the shortage has to last: rounds are in neither place for a moment while the magazine changes.
	constexpr float ShortForSeconds = 1.5f;

	// ── Targets ──────────────────────────────────────────────────
	constexpr float TargetFallSeconds = 0.18f, TargetDownSeconds = 2.0f, TargetRiseSeconds = 0.4f;

	// Degrees it leans back, that long after the hit.
	inline float TargetLean(float SinceHit)
	{
		if (SinceHit < 0.0f) return 0.0f;
		if (SinceHit < TargetFallSeconds) return 90.0f * SinceHit / TargetFallSeconds;
		if (SinceHit < TargetDownSeconds) return 90.0f;
		return 90.0f * std::max(0.0f, 1.0f - (SinceHit - TargetDownSeconds) / TargetRiseSeconds);
	}
	// A target on its back does not count again.
	inline bool TargetStands(float SinceHit)
	{
		return SinceHit < 0.0f || SinceHit >= TargetDownSeconds + TargetRiseSeconds;
	}

	// ── Whose turn it is ─────────────────────────────────────────
	// Several stations share a piece of floor. The first of them that is open
	// and still to do has the player; the others wait and stay quiet.
	struct FTurn { int Order = 0; bool bPlayerIn = false, bOpen = false, bDone = false; };

	inline int WhoseTurn(const std::vector<FTurn>& All)
	{
		int Best = -1;
		for (int I = 0; I < static_cast<int>(All.size()); ++I)
		{
			const FTurn& T = All[static_cast<size_t>(I)];
			if (!T.bPlayerIn || !T.bOpen || T.bDone) continue;
			if (Best < 0 || T.Order < All[static_cast<size_t>(Best)].Order) Best = I;
		}
		return Best;
	}

	// ── Help ─────────────────────────────────────────────────────
	// Counted only while the station has the player and the game is not paused.
	enum class EHelp { None, Hint, Skip };

	struct FHelp
	{
		float Seconds = 0.0f;
		bool bHinted = false, bOffered = false;

		EHelp Step(float Dt, float HintAfter, float SkipAfter)
		{
			Seconds += Dt;
			if (!bOffered && SkipAfter > 0.0f && Seconds >= SkipAfter) { bOffered = bHinted = true; return EHelp::Skip; }
			if (!bHinted && HintAfter > 0.0f && Seconds >= HintAfter) { bHinted = true; return EHelp::Hint; }
			return EHelp::None;
		}
		// Back after walking away: the offer is made again, the hint is not.
		void WalkedOff() { bOffered = false; }
	};

	// How long the speaker must have been quiet before a station's first line.
	// Matos's briefing has pauses of a third of a second between its lines.
	constexpr float QuietBeforeIntro = 0.6f;

	// ── The crew ─────────────────────────────────────────────────
	enum class ETalk { First, Again, After };

	// First meeting until they have said it all, then the short line, and
	// after the assessment what they say last. Those with nothing left to
	// say after it go on with the short line.
	inline ETalk WhichTalk(bool bAssessmentOver, bool bHasAfter, bool bSaidFirst)
	{
		if (bAssessmentOver && bHasAfter) return ETalk::After;
		return bSaidFirst ? ETalk::Again : ETalk::First;
	}

	constexpr float TalkRangeCm = 600.0f, NoticeRangeCm = 260.0f, PauseAfterLine = 0.35f;

	// Which line to begin with when someone comes back after walking off in
	// the middle: the one they missed the end of.
	inline int ResumeLine(int NextLine, float SecondsLeft)
	{
		return std::max(0, SecondsLeft > PauseAfterLine + 0.5f ? NextLine - 1 : NextLine);
	}
}
