#pragma once
#include <algorithm>
#include <cmath>
#include <string_view>

// The hunter's trade: which weapon, whether to go, finding and hitting game
// and what comes home. No engine types: Tools/Tests/hunt_rules.cpp runs it.
//
// "book" = JIM Final Encyclopedia, "Hunting Model". "ours" = not in a design
// document. The probabilities are the book's, one scan cycle = one game hour.
namespace QRHunt
{
	constexpr float Clamp(float V,float Lo,float Hi) { return std::clamp(V,Lo,Hi); }

	// ── Weapons ────────────────────────────────────────────────────
	// Tokens as in UQRWeaponComponent::ConfigureForWeaponId, which also owns the
	// round and the damage. Fit = what a hunter reaches for first: quiet and
	// cheap before loud and dear. Everything else here is ours.
	struct FArm
	{
		std::string_view Token;
		int Fit;
		float RangeCm;     // walks this close before the first shot
		float Pause;       // seconds between shots
		float Gear;        // the book's GearQ, 0..1
		float Overkill;    // share of the meat a heavy round spoils
		bool bLoud;
		int Carry;         // rounds taken along; 0 = needs none
	};
	inline constexpr FArm Arms[]=
	{
		{"SMG",      35,3000.f,1.2f,.3f,.10f,true, 8},
		{"CARBINE",  60,5500.f,1.6f,.7f,.05f,true, 6},
		{"LONGRANGE", 0,9000.f,4.0f,1.f,.25f,true, 4},   // too dear to feed to a grazer
		{"SHOTGUN",  50,1800.f,2.0f,.5f,.20f,true, 5},
		{"DMR",      65,7500.f,2.0f,.9f,.10f,true, 5},
		{"SNIPER",   70,8000.f,2.6f,.9f,.15f,true, 4},
		{"PISTOL",   40,1800.f,1.2f,.2f,.0f, true, 8},
		{"CROSSBOW", 80,3000.f,3.0f,.7f,.0f, false,8},
		{"BOW",      90,2600.f,2.2f,.6f,.0f, false,10},
		{"SPEAR",    30, 900.f,4.0f,.3f,.0f, false,0},   // thrown; the pause is the walk to fetch it
	};
	constexpr bool Has(std::string_view Text,std::string_view Token) { return Text.find(Token)!=std::string_view::npos; }
	// Null = nobody hunts with it. Remnant pieces stay in the locker.
	constexpr const FArm* ArmFor(std::string_view WeaponId)
	{
		if (Has(WeaponId,"REMNANT") || Has(WeaponId,"EXOTIC")) return nullptr;
		for (const FArm& A : Arms)
			if (Has(WeaponId,A.Token)) return A.Fit>0 ? &A : nullptr;
		return nullptr;
	}
	constexpr bool NeedsRounds(const FArm& A) { return A.Carry>0; }
	constexpr int LeastRounds=3;    // ours: nobody walks out with less

	// ── Whether to go ──────────────────────────────────────────────
	// Stop when the stores hold fresh meat for everybody and some hides.
	// A wish is what the player wants kept (QRStockRules.h), below 0 = none.
	// Focus is the head's: 0 balanced, 1 meat, 2 hides (the doubling is ours).
	constexpr bool Wanted(int RawMeat,int Hides,int Mouths,int MeatWish=-1,int HideWish=-1,int Focus=0)
	{
		const int Usual=std::max(4,Mouths);
		const int Enough=MeatWish>=0 ? MeatWish : Focus==1 ? 2*Usual : Usual;
		if (RawMeat<Enough) return true;
		if (HideWish>=0) return Hides<HideWish;
		// Hides nobody asked for are a reason to go while the meat still finds eaters.
		return Hides<(Focus==2 ? 6 : 3) && RawMeat<(MeatWish>=0 ? MeatWish : (Focus==2 ? 3 : 2)*Usual);
	}
	// Day progress 0 = sunrise, 0.5 = sunset; work runs from .05 to .45. A
	// trip of up to five hours must be home by dusk.
	constexpr bool LightEnough(float DayProgress) { return DayProgress>=.04f && DayProgress<=.27f; }
	constexpr float TripHours(float Roll) { return 3.f+2.f*Roll; }    // ours
	constexpr float RestHours=2.f;                                    // ours, between two hunts
	constexpr float TiredAt=55.f;                                     // ours: no hunt after this

	// ── The book's odds ────────────────────────────────────────────
	struct FHunter { float Perception=5.f, Dexterity=5.f; int Skill=0; };
	constexpr float Spot(const FHunter& H,float Sight,float Noise)
	{
		return Clamp(.25f+.06f*H.Perception+.05f*float(H.Skill),.10f,.92f)*Sight*(1.f-Noise);
	}
	constexpr float Miss(const FHunter& H,float Gear)
	{
		return Clamp(.60f-.05f*H.Dexterity-.04f*float(H.Skill)-.05f*Gear,.08f,.85f);
	}
	constexpr float Spotted(const FHunter& H,bool bNight)
	{
		return Clamp(.35f-.04f*H.Perception-.03f*float(H.Skill)+(bNight ? .08f : 0.f),.05f,.70f);
	}
	constexpr float Waste(int Skill) { return std::max(0.f,.12f*(1.f-.07f*float(Skill))); }
	constexpr float MeatShare(int Skill,float Overkill) { return (.85f+.03f*float(Skill))*(1.f-Overkill); }
	constexpr float Hide(const FHunter& H) { return Clamp(.3f+.06f*H.Dexterity+.04f*float(H.Skill),.2f,.95f); }

	// Whole units out of a share: 3.4 is 3, or 4 with a roll under 0.4.
	inline int Units(float Amount,float Roll)
	{
		const float Whole=std::floor(std::max(0.f,Amount));
		return int(Whole)+(Roll<Amount-Whole ? 1 : 0);
	}

	// Somebody who can hunt puts the shot where it counts. A scope on the
	// weapon's own damage in a hunt you can watch. Ours.
	constexpr float Aim(const FHunter& H) { return 1.2f+.05f*float(H.Skill); }
	// An arrow that hit is found again half of the time (ours).
	constexpr float ArrowBack=.5f;

	// ── A trip nobody watches ──────────────────────────────────────
	struct FHaul
	{
		int Meat=0, Hides=0, Bones=0, Sinew=0;
		int Rounds=0;          // used up
		float Wound=0.f;       // health lost
		bool bKill=false, bSeen=false;
		int Hours=0;           // until the kill, or the whole trip
	};
	constexpr float WoundChance=.35f;     // ours: of the times an animal notices them first
	constexpr float CloseWork=2.f;        // ours: a spear hunt is this much likelier to hurt

	// Roll() gives 0..1. Sight 1 on a clear day.
	template <typename TRoll>
	FHaul Trip(const FHunter& H,const FArm& Arm,int Rounds,float HoursOut,float Sight,TRoll&& Roll)
	{
		FHaul Out;
		int Left=NeedsRounds(Arm) ? Rounds : 1000;
		float Noise=.1f;
		const int Scans=std::max(1,int(HoursOut));
		for (int I=0; I<Scans && !Out.bKill && Left>0; ++I)
		{
			Out.Hours=I+1;
			if (Roll()>=Spot(H,Sight,Noise)) continue;
			Out.bSeen=true;
			if (Roll()<Spotted(H,false))
			{
				// It bolted, or it turned on them.
				if (Out.Wound<=0.f && Roll()<WoundChance*(NeedsRounds(Arm) ? 1.f : CloseWork)) Out.Wound=10.f+20.f*Roll();
				continue;
			}
			for (int Shot=0; Shot<3 && Left>0 && !Out.bKill; ++Shot)
			{
				const int Fired=std::min(Left,Roll()<Waste(H.Skill) ? 2 : 1);
				Left-=Fired;
				Out.Rounds+=NeedsRounds(Arm) ? Fired : 0;
				if (Arm.bLoud) Noise=std::min(.6f,Noise+.15f);
				Out.bKill=Roll()>=Miss(H,Arm.Gear);
			}
		}
		if (!Out.bKill) return Out;
		// Something between a Runner and a Grazer: 3 to 7 kg of plain meat.
		const float Body=3.f+4.f*Roll();
		Out.Meat=std::max(1,Units(Body*MeatShare(H.Skill,Arm.Overkill),Roll()));
		Out.Hides=Roll()<Hide(H) ? (Body>5.5f ? 2 : 1) : 0;
		Out.Bones=1+(Body>5.f ? 1 : 0);
		Out.Sinew=1+(Roll()<Hide(H) ? 1 : 0);
		return Out;
	}
}
