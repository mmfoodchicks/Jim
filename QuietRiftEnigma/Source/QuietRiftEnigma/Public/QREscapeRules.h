#pragma once

#include <algorithm>
#include <string_view>

// The escape craft (MQ_025 "Escape Hardware"): a frame put up in the yard, and
// three ship parts out of locked wreck rooms that are fitted into it one by
// one. Finished, it opens the Escape ending at the council (QRStoryRules.h).
//
// The sheet asks for launch, guidance and cryopod parts from high-tier sites,
// bulky, wanted by raiders, and for no magic ship parts. It gives no figures:
// every number here is ours. No engine types, so Tools/Tests/escape_rules.cpp
// tests it on its own.
namespace QREscape
{
	struct FPart
	{
		std::string_view Item;   // the item, and the reference the research asks for
		const char* Name;        // as in DT_ReferenceComponents.csv
		const char* From;        // the wreck to look in
	};
	// In the order they go in when more than one is at hand.
	inline constexpr FPart Parts[] = {
		{"REF_LAUNCH_DRIVE",  "Launch Drive",  "Engineering Core"},
		{"REF_GUIDANCE_CORE", "Guidance Core", "Command Bridge"},
		{"REF_CRYO_CRADLE",   "Cryo Cradle",   "MedBay"}};
	inline constexpr int PartCount = int(std::size(Parts));
	inline constexpr unsigned AllParts = (1u << PartCount) - 1u;

	constexpr bool Has(unsigned Bits, int Part) { return Part >= 0 && Part < PartCount && ((Bits >> Part) & 1u); }
	constexpr int Count(unsigned Bits)
	{
		int Total = 0;
		for (int I = 0; I < PartCount; ++I) Total += Has(Bits, I) ? 1 : 0;
		return Total;
	}
	constexpr int Find(std::string_view Item)
	{
		for (int I = 0; I < PartCount; ++I) if (Parts[I].Item == Item) return I;
		return -1;
	}

	// What stands in the yard, and what a save keeps of it.
	struct State
	{
		unsigned Fitted = 0;   // bit per part that is bolted in
		int Now = 0;           // 1..PartCount: this part hangs in the frame, not bolted yet
		float Work = 0.f;      // 0..1 of that job
	};

	constexpr bool Finished(const State& S) { return (S.Fitted & AllParts) == AllParts; }
	// Parts used up, bolted or not. With one of them in, the craft stays.
	constexpr int InFrame(const State& S) { return Count(S.Fitted) + (S.Now > 0 ? 1 : 0); }
	// Bits of the parts that still have to be brought.
	constexpr unsigned Missing(const State& S)
	{
		return AllParts & ~(S.Fitted | (S.Now > 0 ? 1u << (S.Now - 1) : 0u));
	}
	// A save may hold anything.
	constexpr State Clean(State S)
	{
		S.Fitted &= AllParts;
		if (S.Now < 0 || S.Now > PartCount || Has(S.Fitted, S.Now - 1)) S.Now = 0;
		if (S.Now == 0 || !(S.Work > 0.f)) S.Work = 0.f;
		S.Work = std::min(S.Work, 1.f);
		return S;
	}
	// The part to lift in next out of those at hand. -1: none, or one hangs in
	// the frame already.
	constexpr int Next(const State& S, unsigned AtHand)
	{
		if (S.Now > 0) return -1;
		for (int I = 0; I < PartCount; ++I) if (Has(Missing(S) & AtHand, I)) return I;
		return -1;
	}

	// ── The job ───────────────────────────────────────────────────────────
	// Two game hours a part for one person who stays with it. Engineers in the
	// camp lend a hand. What is done stays done when the work is broken off.
	inline constexpr float FitSeconds = 100.f;
	inline constexpr int HelpersAtMost = 2;
	constexpr float Pace(int Engineers) { return 1.f + .5f * float(std::clamp(Engineers, 0, HelpersAtMost)); }
	// True when the part is in.
	constexpr bool Worked(State& S, float Seconds, int Engineers)
	{
		if (S.Now <= 0 || !(Seconds > 0.f)) return false;
		S.Work = std::min(1.f, S.Work + Seconds * Pace(Engineers) / FitSeconds);
		if (S.Work < 1.f) return false;
		S.Fitted |= 1u << (S.Now - 1);
		S.Now = 0;
		S.Work = 0.f;
		return true;
	}
	constexpr int SecondsLeft(const State& S, int Engineers)
	{
		return int(FitSeconds * (1.f - S.Work) / Pace(Engineers) + .5f);
	}

	// ── Distances, cm ─────────────────────────────────────────────────────
	inline constexpr double HalfWidthCm = 210.0;   // the frame on the ground is a square
	inline constexpr double HeightCm = 560.0;      // and wants this much open air
	inline constexpr double StepCm = 45.0;         // its feet make up for this much slope
	inline constexpr double WorkReachCm = 350.0;   // how far the worker may drift from the spot
	inline constexpr double HandReachCm = 800.0;   // a sled, or a part on the ground, beside it
	inline constexpr double CampCm = 6000.0;       // this near a depot counts as in camp
	inline constexpr double WatchCm = 6000.0;      // somebody has to be this near at dawn

	// ── Raids ─────────────────────────────────────────────────────────────
	// Camps that raid come more often while a ship part lies in camp, while the
	// frame stands unfinished, and in the night it is fuelled for the course the
	// council chose. As often as for a beacon on the air (QRPower::BeaconRaidGap),
	// and no more than that for both.
	constexpr bool DrawsRaids(bool bPartInCamp, bool bUnfinished, bool bFuelling)
	{
		return bPartInCamp || bUnfinished || bFuelling;
	}

	// ── Words ─────────────────────────────────────────────────────────────
	// Told to everybody when a part is in.
	constexpr const char* Left(int PartsToGo)
	{
		return PartsToGo <= 0 ? "The Escape Craft is finished. It is one of the courses the council can choose." :
			PartsToGo == 1 ? "One part to go." : "Two parts to go.";
	}
	inline constexpr const char* Warning =
		"Ship parts in camp do not stay a secret. Raiders will come more often until the Escape Craft is finished.";
}
