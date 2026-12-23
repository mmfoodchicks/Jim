#pragma once

#include "QRCampRules.h"
#include "QRDirectorName.h"

// Who is about at another camp while somebody is near, who fights when it is
// attacked and when the rest have had enough. The people themselves are
// UQRCampPeople; the numbers behind them stay the camp's own (UQRCampSim).
// Engine-free; tested by Tools/Tests/camp_home.cpp.

namespace QRCampHome
{
	using Kind = QRCamp::Kind;

	// ── Who is there ────────────────────────────────────────────
	struct Row
	{
		float Militia;      // of those who are no soldiers, how many take a gun when it comes to it
		int   GuardsOut;    // up at the same time, at the most
		int   WalkersOut;
		int   ShootOneOf;   // one guard in so many fires from afar, the rest come close
		float Nerve;        // they give up with this share of the fighters left
	};
	inline constexpr Row Rows[] =
	{
		{ .40f, 4, 4, 2, .25f },   // Commonwealth
		{ .20f, 3, 4, 2, .45f },   // Science
		{ .40f, 4, 3, 2, .30f },   // Engineers
		{ .55f, 4, 4, 2, .30f },   // Scavengers
		{ 1.0f, 6, 1, 2, .20f },   // Splinter: whoever can hold a gun has one
		{ .30f, 8, 3, 1, .35f },   // Concordat: drilled, and nobody runs while the Director stands
	};
	static_assert(sizeof(Rows)/sizeof(Rows[0]) == int(Kind::Count));
	constexpr const Row& Life(Kind K) { return Rows[int(K) < int(Kind::Count) ? int(K) : int(Kind::Splinter)]; }

	// Neither soldier nor out on a raid, the one who leads them and whoever
	// stands at the gate left out.
	constexpr int Idle(int People, int Soldiers, int Out, bool bLeader, bool bGate)
	{
		const int Left = People - Soldiers - Out - (bLeader ? 1 : 0) - (bGate ? 1 : 0);
		return Left > 0 ? Left : 0;
	}
	// All who would pick up a gun here, the leader left out.
	constexpr int Fighters(Kind K, int Soldiers, int IdleHands)
	{
		return (Soldiers > 0 ? Soldiers : 0) + int(float(IdleHands) * Life(K).Militia + .001f);
	}
	// On their feet and outside. In peace not everybody has the watch, and at
	// night even fewer: that is when to come.
	constexpr int GuardsUp(Kind K, int Soldiers, int All, bool bNight, bool bAlarm)
	{
		const int Cap = Life(K).GuardsOut;
		if (bAlarm) return All < Cap ? All : Cap;
		// Somebody always looks out, a soldier or not.
		const int Watch = Soldiers > 0 ? Soldiers : All > 0 ? 1 : 0;
		const int Most = Watch < Cap ? Watch : Cap;
		return bNight ? (Most + 1) / 2 : (Most * 3 + 3) / 4;
	}
	constexpr int WalkersUp(Kind K, int IdleHands, bool bNight, bool bAlarm)
	{
		if (bAlarm) return 0;
		const int Most = IdleHands < Life(K).WalkersOut ? IdleHands : Life(K).WalkersOut;
		return bNight ? (Most > 2 ? 1 : 0) : Most;
	}
	constexpr bool Shoots(Kind K, int Number) { return Number % Life(K).ShootOneOf == 0; }

	// ── Friend or foe ───────────────────────────────────────────
	// Splinters and the capital shoot at sight. The others leave people alone
	// who leave them alone, unless they are at war or were just attacked.
	constexpr bool ShootsAtSight(Kind K, bool bAtWar, bool bProvoked, bool bTerms)
	{
		if (bProvoked) return true;
		if (K == Kind::Concordat) return !bTerms;
		return !QRCamp::Talks(K) || bAtWar;
	}
	constexpr float ProvokedHours = 6.f;      // so long they remember an attack
	constexpr double AlarmCm      = 7000.;    // the shout carries this far to the others
	constexpr double CalmCm       = 12000.;   // nobody of ours this near for CalmSeconds: stand down
	constexpr double CalmSeconds  = 45.;

	// Those inside come out one after the other, slower out of their beds.
	constexpr float ReserveSeconds(bool bNight) { return bNight ? 22.f : 13.f; }

	// ── Losses ──────────────────────────────────────────────────
	constexpr float TrainPauseHours = 24.f;   // no new soldiers for so long after a death at home
	constexpr float HomeLossHeat    = .03f;   // what each does to a camp's anger
	constexpr float PostAnger       = 6.f;    // and to the capital's, 0 to 100, for each of its garrison

	// Start and Left count the leader. The capital holds until its Director is
	// gone, whatever it costs.
	constexpr bool Breaks(Kind K, int Start, int Left, bool bLeaderUp)
	{
		if (Start <= 0) return false;
		if (Left <= 0) return true;
		if (K == Kind::Concordat && bLeaderUp) return false;
		const float Nerve = Life(K).Nerve + (bLeaderUp ? 0.f : .15f);
		return Left <= int(float(Start) * Nerve);
	}

	// Driving a camp out: what our own people think of it, and the other camps.
	constexpr float RaidersOutMorale = 4.f;
	constexpr float RaidersOutTrust  = 4.f;
	constexpr float PeopleOutMorale  = -8.f;
	constexpr float PeopleOutTrust   = -12.f;

	// ── What lies about in a camp that was driven out ───────────
	struct Find { const char* Id; int Least, Most; };
	inline constexpr Find Loot[] =
	{
		{ "FOD_RATION_BAR", 2, 6 }, { "MED_BANDAGE", 1, 3 }, { "AMO_PISTOL", 10, 30 }, { "AMO_RIFLE", 0, 16 },
		{ "MAT_SCRAP_METAL", 4, 12 }, { "CMP_FASTENER_SET", 1, 4 }, { "CMP_CIRCUIT_BOARD", 0, 2 },
	};
	constexpr int Share(const Find& F, float Roll) { return F.Least + int(float(F.Most - F.Least) * Roll + .5f); }

	// ── What they say when you walk up (F) ──────────────────────
	// Two from the guards, three from the others.
	struct Talk { const char* Guard[2]; const char* Walker[3]; const char* Leader; };
	inline constexpr Talk Talks[] =
	{
		{ { "Point the gun at the ground and you can come in. Are you from the wreck?",
			"If the bell goes, get behind the water tanks. Last week it was a drill, I think." },
		  { "You didn't bring any filters, did you? We're on the last box.",
			"I used to sell houses. You'd get a good price for this one, if it had a roof.",
			"Soup's at six. Bring your own bowl, we're four short." },
		  "Trade is at the gate. If it's about water, you can ask me." },
		{ { "Go round the flags, please. The last visitor cost us a week of readings.",
			"They gave me the rifle because I own boots. I do rocks." },
		  { "Did you come over the ridge around noon? What did your shadow do?",
			"Leave the blue ones alone. Ask in the end tent, if you want to see why.",
			"I haven't slept since the humming started. Ask me tomorrow." },
		  "You can see our numbers if I can see yours. I need the depth, and the hour you took it." },
		{ { "Watch the cable. And your head.",
			"Don't lean on that, it's live." },
		  { "You've got a lathe at the wreck, haven't you? What do you want for a day on it?",
			"Can any of you cook? I'm asking for all of us.",
			"That rattle's new. Do you hear it? Hold on." },
		  "If you buy something here and it breaks, bring it back. Don't open it." },
		{ { "On guard? Me? I'm minding this gun for a friend.",
			"That crate's spoken for. So is the one behind it." },
		  { "Nice hat. I'll give you a can of peas for it.",
			"I know a wreck nobody has opened. What have you got on you?",
			"Who's in charge? Who's asking?" },
		  "If you've lost a thing, I can ask around. It costs." },
	};
	constexpr int TalkCount = int(sizeof(Talks) / sizeof(Talks[0]));   // Commonwealth to Scavengers
	inline constexpr const char* Sour = "After what you did? Go away.";
	inline constexpr const char* AtNight = "Come back when it's light. People are asleep.";

	// ── The Director ────────────────────────────────────────────
	// The man himself, beside the capital (PROLOGUE_DESIGN.md 2.1 and his
	// orders in QRPaperRules.h). His own guard stands with him.
	enum class Fate : unsigned char { InOffice, Dead, Held, Terms, Count };
	constexpr int   ImrieGuards  = 2;
	constexpr float BrokenWordAnger = 25.f;   // of the capital, 0 to 100, when we break the terms
	constexpr float BrokenWordHeat  = .30f;   // and of its garrison
	// What everybody is told when it is decided.
	constexpr const char* Decided(Fate F)
	{
		switch (F)
		{
		case Fate::Dead: return QR_DIRECTOR " is dead. The Concordat can still raid, with nobody to plan it.";
		case Fate::Held: return QR_DIRECTOR " is your prisoner. The Concordat can still raid, with nobody to plan it.";
		case Fate::Terms: return QR_DIRECTOR " gave you his word. The Concordat leaves the colony alone until you hurt one of his people.";
		default:          return "You broke the truce with " QR_DIRECTOR ". The Concordat will raid again.";
		}
	}
	inline constexpr const char* StoodDown = "The capital's garrison has laid down its arms. It will not raid the colony again.";
	constexpr double HeardCm    = 7000.;    // whoever is this near hears him
	inline constexpr const char* ImrieName   = QR_DIRECTOR;
	inline constexpr const char* ImrieSees   = "\"You walked up here yourself. Put the gun on the ground and go home, and I'll have you seen as far as the ridge.\"";
	inline constexpr const char* ImrieFights = "\"Keep them off the doors! Leave me, get to the doors!\"";
	inline constexpr const char* ImrieAlone  = "\"Those doors have to stay shut after me. Can any of you weld? Are you listening?\"";
}
