#pragma once

#include "QRDirectorName.h"

// People who put the gun down, people who were locked up, and what the colony
// does with either (UQRCaptiveDirector). Engine-free; tested by
// Tools/Tests/captive_rules.cpp.

namespace QRCaptive
{
	// The number is saved: new ones at the end.
	enum class Who : unsigned char { Raider, Guard, Commander, Leader, Director, LockedUp, Count };
	enum class State : unsigned char
	{
		Beaten,      // hands up, waiting for a word
		Along,       // comes with somebody of ours
		Held,        // in our camp
		Leaving,     // sent home, or freed and on their way
		Count
	};

	// ── Giving up ───────────────────────────────────────────────
	constexpr double AloneCm  = 2500.;   // nobody of theirs this near
	constexpr double ThreatCm = 2200.;   // and one of ours this near
	// Below this share of their health somebody thinks about it, once.
	// Tier = EQRRaidExperienceTier, 0 to 3. Fanatics do not, unless they lead.
	constexpr float Line(Who W, int Tier)
	{
		if (W == Who::Director) return .40f;
		if (W == Who::Commander || W == Who::Leader) return .35f;
		return Tier <= 0 ? .55f : Tier == 1 ? .40f : Tier == 2 ? .25f : 0.f;
	}
	constexpr float Chance(Who W, int Tier)
	{
		if (W == Who::Director) return 1.f;       // he has something to say
		if (W == Who::Commander || W == Who::Leader) return .75f;
		return Tier <= 0 ? .80f : Tier == 1 ? .60f : Tier == 2 ? .40f : 0.f;
	}
	constexpr bool Considers(Who W, int Tier, float HealthShare, bool bAlone, bool bThreat)
	{
		return bAlone && bThreat && HealthShare > 0.f && HealthShare < Line(W, Tier);
	}
	constexpr float WaitSeconds = 180.f;   // nobody says a word for so long: they walk away
	constexpr double WaitCm     = 6000.;   // or we did

	// ── What can be said to them ────────────────────────────────
	// The number goes over the wire (UQRColonyRelayComponent::Server_Order).
	enum Ask : int { Go = 80, Come, Question, Stay, Terms, Free, Here };
	constexpr int Bit(int A) { return 1 << (A - Go); }

	constexpr int MostHeld = 4;            // under one roof
	constexpr int Offers(Who W, State S, bool bAskedToday, bool bAtHome)
	{
		if (S == State::Leaving) return 0;
		if (W == Who::LockedUp) return S == State::Beaten ? Bit(Free) : bAtHome ? 0 : Bit(Here);
		int Out = Bit(Go);
		if (!bAskedToday) Out |= Bit(Question);
		if (W == Who::Director && S == State::Beaten) Out |= Bit(Terms);
		if (S != State::Along) Out |= Bit(Come);
		if (S == State::Along) Out |= Bit(Here);
		if (S == State::Held && W != Who::Director) Out |= Bit(Stay);
		return Out;
	}

	// ── Held in our camp ────────────────────────────────────────
	// 0 to 100: how far they have come round to us.
	constexpr float StartTrust(Who W) { return W == Who::Director ? 0.f : W == Who::Leader ? 5.f : W == Who::Commander ? 10.f : 20.f; }
	constexpr float PerDay(Who W, bool bFed, bool bSpokenWith)
	{
		if (!bFed) return -12.f;
		const float Base = W == Who::Director ? 1.f : W == Who::Leader ? 6.f : W == Who::Commander ? 8.f : 14.f;
		return Base + (bSpokenWith ? Base * .5f : 0.f);
	}
	constexpr float WonAt(Who W) { return W == Who::Director ? 1000.f : W == Who::Leader ? 80.f : W == Who::Commander ? 70.f : 50.f; }
	// A night without anybody on guard is a chance they do not miss.
	constexpr float EscapeChance(Who W, int Guards, float Trust)
	{
		if (Trust >= WonAt(W)) return 0.f;
		const float Loose = W >= Who::Commander ? .30f : .20f;
		return Guards <= 0 ? Loose : Guards == 1 ? Loose * .25f : Loose * .08f;
	}

	// ── Questions ───────────────────────────────────────────────
	constexpr int   MostLeads = 2;           // to the capital, from prisoners (QRObscura::EClue::Prisoners)
	constexpr float TalkChance(Who W, float Trust)
	{
		const float C = (W == Who::Commander || W == Who::Leader ? .55f : .30f) + Trust * .006f;
		return C > .95f ? .95f : C;
	}
	// Only the capital's own people, and whoever leads, know the way.
	constexpr bool KnowsTheWay(Who W, bool bCapital) { return bCapital || W == Who::Leader; }

	// ── What it costs and brings ────────────────────────────────
	constexpr float LetGoTrust    = 6.f;     // of a camp that talks
	constexpr float LetGoHeat     = -.06f;   // of one that raids
	constexpr float LetGoLeaderHeat = -.20f; // it got its leader back
	constexpr float HeldHeatPerDay = .02f;   // for each of theirs we hold
	constexpr float HeldLeaderHeat = .06f;   // more for the one who led them
	constexpr float KilledMorale  = -6.f;    // somebody who had put the gun down
	constexpr float KilledTrust   = -10.f;   // of every camp that talks
	constexpr float WonMorale     = 3.f;
	constexpr float FreedMorale   = 4.f;     // somebody brought home
	constexpr int   CompassMercy  = 1;       // quarter steps, QRQuest::Compassion
	constexpr int   CompassKilled = -2;
	constexpr double HomeCm       = 4000.;   // this near to our camp counts as there

	// ── Locked up ───────────────────────────────────────────────
	// The forward posts of the capital are holding pens (QROutpost::Ring).
	constexpr int Penned(unsigned Roll) { return 1 + int(Roll % 2u); }
	constexpr bool SiteHasOne(unsigned Roll) { return Roll % 3u == 0u; }

	// ── Commanders ──────────────────────────────────────────────
	constexpr float CommanderHealth = 1.4f;
	constexpr double CommanderXP    = 160.;  // what they bring along when won over

	// ── Words ───────────────────────────────────────────────────
	constexpr const char* Opening(Who W, State S)
	{
		if (S == State::Held)
			return W == Who::Director ? "I left my glasses on the hill. Has anybody been back up there?" :
				W == Who::Leader ? "They'll have picked somebody by now, and picked badly. Is there news?" : "I dug your ditch this morning. Is there any food left?";
		if (S == State::Along) return W == Who::LockedUp ? "Can you slow down? I haven't walked this far in months." : "I'm coming. Point that somewhere else, will you?";
		switch (W)
		{
		case Who::Director:  return "That's enough. Let my people carry their wounded in, and then you can tell me what you want.";
		case Who::Leader:    return "All right. Can the rest of them go home?";
		case Who::Commander: return "It's on the ground. One of mine is back there with a bad leg, let me see to it.";
		case Who::LockedUp:  return "Have they gone? Pull the bolt up first, it sticks.";
		default:             return "Don't shoot! It's on the ground, look, I put it on the ground.";
		}
	}
	// What a question brings when it brings no lead.
	inline constexpr const char* Nothing[] = {
		"They tell me where to stand. Ask somebody who gets to see a map.",
		"My arm's still bleeding. Can we do this after?",
	};
	inline constexpr const char* Something[] = {
		"I pulled a sled for them. We went out loaded and came back empty, by the same gap every time. I can draw you the gap.",
		"I got as far as the second ridge. You could smell the fuel from there, and they sent me back down.",
	};
	inline constexpr const char* DirectorSays[] = {
		"I've buried twenty three of mine out here. The youngest was nineteen. Ask me about them, or leave me alone.",
		"What have your people carried out of the wrecks? Write me a list and I'll tell you what to put back.",
		"I told them to rob you and to leave you enough to eat. Did they?",
	};
	constexpr const char* Label(int A, Who W)
	{
		switch (A)
		{
		case Go:       return W == Who::Director ? "Go back inside. We're done." : "Go home, and stay away from us.";
		case Come:     return "You're coming with us.";
		case Question: return W == Who::Director ? "What's behind those doors?" : "Where do your orders come from?";
		case Stay:     return "You could stay here and work.";
		case Terms:    return "Call your people off and we'll leave them alone.";
		case Free:     return "You're out. Do you want to come home with us?";
		case Here:     return "Wait here.";
		default:       return "";
		}
	}
	constexpr const char* Name(Who W)
	{
		return W == Who::Director ? QR_DIRECTOR : W == Who::Leader ? "The leader of a camp" : W == Who::Commander ? "A commander" :
			W == Who::LockedUp ? "Somebody who was locked up" : W == Who::Guard ? "A guard" : "A raider";
	}
}
