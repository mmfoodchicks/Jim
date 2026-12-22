#pragma once

// Prologue rules with no engine types (Tools/Tests/prologue_rules.cpp):
// which state may follow which, what a skip does, how long a line stays
// up, the hold-to-skip ring, station unlock order, the PA schedule and
// the beat-table cursor. The director, cue player and widgets call these.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>

namespace QRPrologueRules
{
	// Same order as EQRPrologueState.
	enum class EState : int { None, TitleCard, MedBayWake, ShipOpen, PostAssessment, PodSequence, FallCinematic, Handoff, Done };

	constexpr EState Next(EState S)
	{
		return S == EState::Done ? EState::Done : static_cast<EState>(static_cast<int>(S) + 1);
	}

	// One step forward, or straight to Handoff (a skip, a time-out or a
	// missing piece). Nothing goes backwards and Done is final.
	constexpr bool CanTransition(EState From, EState To)
	{
		if (From == To || From == EState::Done || To == EState::None) return false;
		if (To == Next(From)) return true;
		return To == EState::Handoff && From < EState::Handoff;
	}

	enum class ESkip : int { Station, Assessment, Cinematic, Prologue };
	enum class ESkipResult : int { Ignored, PassStation, PassAllStations, JumpToBridge, BridgeThenHandoff };

	constexpr ESkipResult ResolveSkip(EState S, ESkip What, bool bStationSkipOffered)
	{
		switch (What)
		{
		case ESkip::Station:    return S == EState::ShipOpen && bStationSkipOffered ? ESkipResult::PassStation : ESkipResult::Ignored;
		case ESkip::Assessment: return S == EState::ShipOpen ? ESkipResult::PassAllStations : ESkipResult::Ignored;
		case ESkip::Cinematic:  return S == EState::PodSequence || S == EState::FallCinematic ? ESkipResult::JumpToBridge : ESkipResult::Ignored;
		case ESkip::Prologue:   return S >= EState::TitleCard && S <= EState::FallCinematic ? ESkipResult::BridgeThenHandoff : ESkipResult::Ignored;
		}
		return ESkipResult::Ignored;
	}

	// The surface only refers back to the ship (Okafor's echo, the codex
	// entries) when the med bay scene was finished.
	constexpr bool CarriesPrologueFlag(EState FurthestReached) { return FurthestReached >= EState::ShipOpen; }

	// ── Sequences ────────────────────────────────────────────────
	constexpr float PodSeconds = 60.0f;
	constexpr float FallSeconds = 99.0f;
	constexpr float BridgeStartSeconds = 92.0f;   // F11: black, silence, then the ground
	constexpr float WatchdogSlackSeconds = 12.0f;

	constexpr bool SequenceTimedOut(float Elapsed, float Length) { return Elapsed > Length + WatchdogSlackSeconds; }

	// Rows sorted by time. Advance() gives the half-open range of rows that
	// became due; JumpTo() moves the clock without firing what it passes.
	struct FTimelineCursor
	{
		float Time = 0.0f;
		std::size_t NextRow = 0;

		template <class TTimeOf>
		void Advance(TTimeOf&& TimeOf, std::size_t Count, float NewTime, std::size_t& OutFirst, std::size_t& OutEnd)
		{
			OutFirst = NextRow;
			if (NewTime > Time) Time = NewTime;
			while (NextRow < Count && TimeOf(NextRow) <= Time) ++NextRow;
			OutEnd = NextRow;
		}

		template <class TTimeOf>
		void JumpTo(TTimeOf&& TimeOf, std::size_t Count, float NewTime)
		{
			Time = NewTime;
			NextRow = 0;
			while (NextRow < Count && TimeOf(NextRow) < NewTime) ++NextRow;
		}
	};

	// ── Cues and subtitles ───────────────────────────────────────
	constexpr float LoopingSoundSeconds = 10000.0f;   // the engine's "indefinitely looping"

	// A real sound sets the length. Without one the row's FallbackSeconds
	// does, or else reading speed, so a text-only prologue paces itself.
	inline float CueSeconds(float SoundSeconds, float FallbackSeconds, int Characters)
	{
		if (SoundSeconds > 0.05f && SoundSeconds < LoopingSoundSeconds) return SoundSeconds;
		if (FallbackSeconds > 0.0f) return FallbackSeconds;
		return 0.9f + 0.06f * static_cast<float>(std::max(0, Characters));
	}

	inline float DbToLinear(float Db) { return Db <= -80.0f ? 0.0f : std::pow(10.0f, Db / 20.0f); }

	constexpr float DuckDb = -8.0f;
	constexpr float DuckFadeDown = 0.2f;
	constexpr float DuckFadeUp = 0.6f;

	// A line stays a moment after the voice stops, never flashes by and
	// never squats on the screen.
	inline float SubtitleSeconds(float LineSeconds) { return std::clamp(LineSeconds + 0.35f, 1.2f, 14.0f); }

	// Two rows on screen. A third line replaces the older one.
	struct FSubtitleStack
	{
		static constexpr int Rows = 2;
		int   Id[Rows] = { 0, 0 };          // 0 = empty row
		float Expire[Rows] = { 0.0f, 0.0f };
		int   LastId = 0;

		// Returns the row the line went to.
		int Push(float Now, float Seconds)
		{
			const int Row = Id[0] == 0 ? 0 : (Id[1] == 0 ? 1 : (Id[0] < Id[1] ? 0 : 1));
			Id[Row] = ++LastId;
			Expire[Row] = Now + Seconds;
			return Row;
		}

		// Clears rows whose time is up; true if anything changed.
		bool Tick(float Now)
		{
			bool bChanged = false;
			for (int R = 0; R < Rows; ++R)
			{
				if (Id[R] != 0 && Now >= Expire[R]) { Id[R] = 0; bChanged = true; }
			}
			return bChanged;
		}

		bool IsEmpty() const { return Id[0] == 0 && Id[1] == 0; }
		// Older line on top.
		int TopRow() const { return Id[0] != 0 && (Id[1] == 0 || Id[0] < Id[1]) ? 0 : 1; }
		void Clear() { Id[0] = Id[1] = 0; }
	};

	// ── Cards ────────────────────────────────────────────────────
	inline int TypewriterChars(float Elapsed, int Total, float CharsPerSecond)
	{
		if (Total <= 0 || Elapsed <= 0.0f) return 0;
		return std::min(Total, static_cast<int>(Elapsed * CharsPerSecond));
	}

	inline float CardAlpha(float Elapsed, float Duration, float FadeIn, float FadeOut)
	{
		if (Elapsed <= 0.0f || Duration <= 0.0f || Elapsed >= Duration) return 0.0f;
		float Alpha = 1.0f;
		if (FadeIn > 0.0f) Alpha = std::min(Alpha, Elapsed / FadeIn);
		if (FadeOut > 0.0f) Alpha = std::min(Alpha, (Duration - Elapsed) / FadeOut);
		return std::clamp(Alpha, 0.0f, 1.0f);
	}

	constexpr float TitleCardSeconds = 8.0f;
	constexpr float TitleCardSkipAfter = 2.0f;

	// ── Hold to skip ─────────────────────────────────────────────
	// Available from one second into a sequence. The ring fills while the
	// key is down and drains when it is let go; a paused game is ignored.
	struct FHoldSkip
	{
		static constexpr float HoldSeconds = 1.5f;
		static constexpr float ArmAfterSeconds = 1.0f;
		static constexpr float DrainRate = 2.0f;

		float Held = 0.0f;
		bool  bHintShown = false;   // the prompt appears on the first press
		bool  bFired = false;

		// True exactly once, when the hold completes.
		bool Tick(float Dt, bool bKeyDown, bool bPaused, float SequenceSeconds)
		{
			if (bFired || bPaused || Dt <= 0.0f) return false;
			if (SequenceSeconds < ArmAfterSeconds) { Held = 0.0f; return false; }
			if (bKeyDown)
			{
				bHintShown = true;
				Held += Dt;
				if (Held >= HoldSeconds) { Held = HoldSeconds; bFired = true; return true; }
			}
			else
			{
				Held = std::max(0.0f, Held - Dt * DrainRate);
			}
			return false;
		}

		float Fraction() const { return std::clamp(Held / HoldSeconds, 0.0f, 1.0f); }
		void Reset() { Held = 0.0f; bHintShown = false; bFired = false; }
	};

	// ── Assessment ───────────────────────────────────────────────
	// Stations in Order. A strict station needs every earlier one passed.
	// A free station needs the strict ones before it. The last station
	// (sign-off) needs all the others.
	struct FStationPlan
	{
		static constexpr int Max = 24;
		int  Count = 0;
		bool bStrict[Max] = {};
		bool bPassed[Max] = {};

		bool Add(bool bStrictOrder)
		{
			if (Count >= Max) return false;
			bStrict[Count] = bStrictOrder;
			bPassed[Count] = false;
			++Count;
			return true;
		}

		bool IsUnlocked(int Index) const
		{
			if (Index < 0 || Index >= Count) return false;
			const bool bLast = Index == Count - 1;
			for (int I = 0; I < Index; ++I)
			{
				if (!bPassed[I] && (bLast || bStrict[Index] || bStrict[I])) return false;
			}
			return true;
		}

		bool Pass(int Index)
		{
			if (Index < 0 || Index >= Count || bPassed[Index]) return false;
			bPassed[Index] = true;
			return true;
		}

		int PassedCount() const
		{
			int N = 0;
			for (int I = 0; I < Count; ++I) N += bPassed[I] ? 1 : 0;
			return N;
		}

		bool AllPassed() const { return Count > 0 && PassedCount() == Count; }

		// The station the objective line points at; -1 when done.
		int FirstOpen() const
		{
			for (int I = 0; I < Count; ++I) if (!bPassed[I]) return I;
			return -1;
		}
	};

	// ── Ship announcements ───────────────────────────────────────
	// One line every Interval, in turn. A line that falls due while a
	// voice is speaking waits for quiet instead of being dropped.
	struct FPaScheduler
	{
		static constexpr float IntervalSeconds = 150.0f;
		static constexpr int   LineCount = 5;
		float Since = 0.0f;
		int   NextLine = 0;

		// Index of the line to play now, or -1.
		int Tick(float Dt, bool bVoiceBusy)
		{
			Since += Dt;
			if (Since < IntervalSeconds || bVoiceBusy) return -1;
			Since = 0.0f;
			const int Line = NextLine;
			NextLine = (NextLine + 1) % LineCount;
			return Line;
		}
	};

	// After the assessment: three calls to the cradle, each stepping the wall clocks.
	struct FPostReminders
	{
		static constexpr int Count = 3;
		int Sent = 0;

		static constexpr float At(int Index) { return Index == 0 ? 0.0f : (Index == 1 ? 90.0f : 180.0f); }
		static constexpr const char* Clock(int Index) { return Index <= 0 ? "20:40" : (Index == 1 ? "20:45" : "20:50"); }

		int Tick(float SecondsInState)
		{
			if (Sent >= Count || SecondsInState < At(Sent)) return -1;
			return Sent++;
		}
	};

	constexpr const char* StateClock(EState S)
	{
		switch (S)
		{
		case EState::TitleCard:      return "17:52";
		case EState::MedBayWake:     return "17:58";
		case EState::ShipOpen:       return "18:10";
		case EState::PostAssessment: return "20:40";
		case EState::PodSequence:    return "20:52";
		default:                     return "";
		}
	}

	// With no cradle to climb into, the player is moved on this long after the last call.
	constexpr float PostAutoAdvanceSeconds = 240.0f;
	// With no doctor in the room, the med bay scene is narrated after this.
	constexpr float NarrateAfterSeconds = 2.5f;

	// ── Travel ───────────────────────────────────────────────────
	inline std::string HandoffOptions(bool bCreative, bool bShipPlayed, bool bListen)
	{
		std::string Options = bCreative ? "Mode=Creative" : "Mode=Survival";
		Options += "?QRStart=New?Start=CrashPod";
		if (bShipPlayed) Options += "?Prologue=1";
		if (bListen) Options += "?listen";
		return Options;
	}

	// ── {key:Name} tokens ────────────────────────────────────────
	// Finds the next token at or after From. Begin..End spans the braces.
	template <class TStr>
	bool FindKeyToken(const TStr& S, std::size_t From, std::size_t& Begin, std::size_t& End, TStr& Name)
	{
		const std::size_t N = S.size();
		for (std::size_t I = From; I + 5 < N; ++I)
		{
			if (S[I] == '{' && S[I + 1] == 'k' && S[I + 2] == 'e' && S[I + 3] == 'y' && S[I + 4] == ':')
			{
				std::size_t Close = I + 5;
				while (Close < N && S[Close] != '}' && S[Close] != '{') ++Close;
				if (Close < N && S[Close] == '}' && Close > I + 5)
				{
					Begin = I;
					End = Close + 1;
					Name = S.substr(I + 5, Close - (I + 5));
					return true;
				}
			}
		}
		return false;
	}

	// "Hotbar3" -> 3; 0 when the name is not a hotbar slot.
	template <class TStr>
	int HotbarSlotNumber(const TStr& Name)
	{
		const char Prefix[] = "Hotbar";
		if (Name.size() != 7) return 0;
		for (int I = 0; I < 6; ++I) if (Name[I] != Prefix[I]) return 0;
		const auto Digit = Name[6];
		return Digit >= '1' && Digit <= '9' ? static_cast<int>(Digit - '0') : 0;
	}
}
