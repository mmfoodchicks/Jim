#pragma once

// The posts the capital keeps around it, engine-free: what each ring is,
// where its posts stand, who holds them, how long one takes to put out of
// action and what its loss costs the capital. Tested by
// Tools/Tests/outpost_rules.cpp.
//
// The story sheet (MQ_023) names four satellite systems: relay, power tap,
// recruitment hold, armory cache. Each ring keeps one of them. The rings'
// distances are the ones AQRSatelliteOutpost always had; every other number
// here is ours.

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace QROutpost
{
	// Same order as EQRVanguardHardpointTier, which has the capital as a fifth.
	enum class Ring : int { Listening, Forward, Hardpoint, Sanctum, Count };
	inline constexpr int RingCount = int(Ring::Count);

	// How far out each ring reaches, in metres from the capital.
	inline constexpr float SanctumM = 1000.f, HardpointM = 2500.f, ForwardM = 5000.f, ListeningM = 8000.f;

	constexpr int TierAt(float Metres)
	{
		return Metres <= 1.f ? RingCount : Metres <= SanctumM ? int(Ring::Sanctum) : Metres <= HardpointM ? int(Ring::Hardpoint)
			: Metres <= ForwardM ? int(Ring::Forward) : int(Ring::Listening);
	}

	struct Post
	{
		const char* Name;         // as a player reads it
		float NearM, FarM;        // where in the ring its posts stand
		int Posts;                // how many, on a map with room for the ring
		int Guards;
		float WorkSeconds;        // to put it out of action
		bool bCalls;              // its loss makes raids rarer; otherwise it makes them smaller
		const char* Do;           // the prompt
		const char* Doing;
		const char* Lost;         // told to everybody
	};
	inline constexpr Post Posts[RingCount] = {
		{ "Listening post", 5400.f, 7400.f, 3, 2, 20.f, true, "Cut the relay", "Cutting the relay",
			"The capital hears less of what moves out here. Its raids will come less often." },
		{ "Forward post", 2700.f, 4600.f, 2, 3, 25.f, false, "Break open the holding pen", "Breaking open the holding pen",
			"The people they were pressing into service are gone. The capital's raids will be smaller." },
		{ "Hardpoint", 1300.f, 2300.f, 2, 4, 30.f, false, "Wreck the armory", "Wrecking the armory",
			"The capital has fewer weapons to hand out. Its raids will be smaller." },
		{ "Inner sanctum", 600.f, 900.f, 1, 5, 40.f, true, "Cut the power tap", "Cutting the power tap",
			"The capital is short of power. Its raids will come less often." },
	};
	constexpr const Post& Of(int Tier) { return Posts[std::clamp(Tier, 0, RingCount - 1)]; }

	inline constexpr int MostPosts = 8;
	inline constexpr float ApartM = 500.f;       // between two posts
	inline constexpr float ClearM = 300.f;       // from any other place on the map
	inline constexpr float EdgeM = 100.f;        // from where the playable land ends

	constexpr std::uint32_t Mix(std::uint32_t A, std::uint32_t B)
	{
		std::uint32_t H = A ^ (B + 0x9e3779b9u + (A << 6) + (A >> 2));
		H ^= H >> 16; H *= 0x85ebca6bu; H ^= H >> 13; H *= 0xc2b2ae35u; H ^= H >> 16;
		return H;
	}
	constexpr float Unit(std::uint32_t Dice) { return float(Dice % 10000u) / 10000.f; }

	struct Place
	{
		int Tier = 0, Index = 0;
		float X = 0.f, Y = 0.f;   // metres from the capital
	};

	// Where the posts stand in this world: the same for the same seed. A ring
	// the map has no room for is left out. IsFree(X, Y) says whether a spot is
	// clear of everything else and far enough from where players start.
	template<typename Free>
	int Plan(std::uint32_t Seed, float PlayableM, Free IsFree, Place (&Out)[MostPosts])
	{
		int Found = 0;
		for (int Tier = RingCount - 1; Tier >= 0; --Tier)
		{
			const Post& Kind = Posts[Tier];
			const float Far = std::min(Kind.FarM, PlayableM - EdgeM);
			if (Far < Kind.NearM + 100.f) continue;
			const float Turn = Unit(Mix(Seed, 101u + std::uint32_t(Tier))) * 360.f;
			for (int I = 0; I < Kind.Posts && Found < MostPosts; ++I)
			{
				for (int Try = 0; Try < 72; ++Try)
				{
					// Out from its own bearing, left and right in turn, once around.
					const float Aside = float((Try + 1) / 2) * 5.f * (Try % 2 ? 1.f : -1.f);
					const float Bearing = (Turn + 360.f * float(I) / float(Kind.Posts) + Aside) * 3.14159265f / 180.f;
					const std::uint32_t Dice = Mix(Mix(Seed, std::uint32_t(Tier * 16 + I)), std::uint32_t(Try));
					const float Reach = Kind.NearM + (Far - Kind.NearM) * Unit(Dice);
					const float X = std::cos(Bearing) * Reach, Y = std::sin(Bearing) * Reach;
					bool bOk = IsFree(X, Y);
					for (int P = 0; P < Found && bOk; ++P)
						bOk = (Out[P].X - X) * (Out[P].X - X) + (Out[P].Y - Y) * (Out[P].Y - Y) >= ApartM * ApartM;
					if (!bOk) continue;
					Out[Found].Tier = Tier; Out[Found].Index = I; Out[Found].X = X; Out[Found].Y = Y;
					++Found;
					break;
				}
			}
		}
		return Found;
	}

	// ── What a lost post costs the capital ──────────────────────
	inline constexpr float GapAllLost = 2.f;     // every post that calls raids out is gone: twice as long between raids
	inline constexpr float SizeAllLost = .5f;    // every post that fills the ranks is gone: half the party
	struct Toll { float Gap = 1.f, Size = 1.f; };
	constexpr Toll Cost(int CallsLost, int Calls, int RanksLost, int Ranks)
	{
		Toll Out;
		if (Calls > 0) Out.Gap = 1.f + (GapAllLost - 1.f) * float(std::clamp(CallsLost, 0, Calls)) / float(Calls);
		if (Ranks > 0) Out.Size = 1.f - (1.f - SizeAllLost) * float(std::clamp(RanksLost, 0, Ranks)) / float(Ranks);
		return Out;
	}

	// ── The guards ──────────────────────────────────────────────
	inline constexpr float SeeCm = 25000.f;      // they are there once a player is this near
	inline constexpr float LeaveCm = 40000.f;    // and put away again this far off
	inline constexpr int   WaryGuards = 1;       // more at every post once somebody looks for the capital (QRObscuraRules.h)
	inline constexpr float LeashCm = 6000.f;     // how far one follows you from the post
	inline constexpr float AngryLeashCm = 15000.f, AngrySeconds = 20.f;   // after being hit
	inline constexpr float StrollCmS = 130.f;
	inline constexpr float ReliefHours = 24.f;   // one fallen guard is replaced each day, while nobody is about

	constexpr void Relieve(int& Left, float& Waited, int Full, float Hours, bool bNobodyNear)
	{
		if (Left >= Full) { Left = Full; Waited = 0.f; return; }
		if (!bNobodyNear) return;
		Waited += Hours;
		while (Waited >= ReliefHours && Left < Full) { Waited -= ReliefHours; ++Left; }
		if (Left >= Full) Waited = 0.f;
	}

	// The spot one of them walks to next: round the post, an eighth at a time.
	inline void Beat(int Who, int Many, int Step, float RadiusCm, float& X, float& Y)
	{
		const float Bearing = (float(Who) / float(std::max(Many, 1)) + float(Step) / 8.f) * 2.f * 3.14159265f;
		X = std::cos(Bearing) * RadiusCm;
		Y = std::sin(Bearing) * RadiusCm;
	}

	// ── Posts nobody stands in ──────────────────────────────────
	// The addendum (9.2) gives the faction a budget to bring its places online
	// with. Half of the posts are empty at first, never the inner sanctum and
	// never the last of a ring. One day earns one, a post costs its ring's
	// price, and the empty one nearest to the colony is manned first.
	constexpr bool EmptyAtFirst(std::uint32_t Seed, int Tier, int Index)
	{
		const int Many = Of(Tier).Posts;
		return Many > 1 && Index != int(Mix(Seed, 911u + std::uint32_t(Tier)) % std::uint32_t(Many));
	}
	inline constexpr float WakeDays[RingCount] = { 4.f, 5.f, 6.f, 7.f };
	inline constexpr int WakeCrew = 1;           // so many guards on the first day, the rest as reliefs
	// An angry capital finds the people sooner: up to twice as many a day.
	constexpr float Budget(float Days, float Anger) { return Days * (1.f + std::clamp(Anger, 0.f, 100.f) / 100.f); }

	// One that was put out of action is manned again after ten to fourteen
	// days, unless somebody burns it out with a cutting torch.
	constexpr float BackAfterHours(std::uint32_t Dice) { return 240.f + float(Dice % 97u); }
	inline constexpr float BurnSeconds = 45.f;

	// ── The job at the post ─────────────────────────────────────
	inline constexpr float WorkReachCm = 350.f;  // how far you may move from where you began
	constexpr float Worked(float Done, float Seconds, int Tier)
	{
		return std::clamp(Done + Seconds / Of(Tier).WorkSeconds, 0.f, 1.f);
	}
}
