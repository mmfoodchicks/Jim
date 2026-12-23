#pragma once

#include <algorithm>

// When bad weather comes, how it shows beforehand, and what it does to people,
// guns, eyes, crops, walls and the power grid.
//
// The design documents name the six kinds and a few effects (dust fouls
// machinery, acid eats structures, heat doubles thirst, "+tier% yield
// stability during bad weather"). They give no strengths: the numbers here are
// ours, set so that a storm is a reason to go indoors, not a death sentence.
//
// No engine types: Tools/Tests/weather_rules.cpp runs this file as it is.
namespace QRWeather
{
	// Same order as EQRWeatherEvent.
	enum class ESky : unsigned char { Clear, DustStorm, AcidRain, VentEruption, HeatWave, IceFog, MagneticStorm };
	constexpr int Kinds=6;

	// ── What comes next ──────────────────────────────────────────
	// Settled as soon as the last one is over, so its signs can be read. Heat
	// comes by day, ice fog by night, and nothing twice in a row.
	constexpr int Weight(ESky Kind, bool bNight)
	{
		return Kind==ESky::DustStorm ? (bNight ? 2 : 3) : Kind==ESky::AcidRain ? 3
			: Kind==ESky::VentEruption ? 1 : Kind==ESky::HeatWave ? (bNight ? 0 : 3)
			: Kind==ESky::IceFog ? (bNight ? 4 : 0) : Kind==ESky::MagneticStorm ? (bNight ? 2 : 1) : 0;
	}
	constexpr ESky Pick(float Dice, bool bNight, ESky Last)
	{
		int Sum=0;
		for (int I=1; I<=Kinds; ++I) if (ESky(I)!=Last) Sum+=Weight(ESky(I),bNight);
		int At=std::clamp(int(Dice*float(Sum)),0,Sum-1);
		for (int I=1; I<=Kinds; ++I)
		{
			if (ESky(I)==Last) continue;
			At-=Weight(ESky(I),bNight);
			if (At<0) return ESky(I);
		}
		return ESky::AcidRain;
	}
	constexpr float WeakestStrength=.3f, ShortestHours=2.f, LongestHours=8.f;
	constexpr float StrengthOf(float Dice) { return WeakestStrength+(1.f-WeakestStrength)*std::clamp(Dice,0.f,1.f); }

	// ── Signs ────────────────────────────────────────────────────
	// Anybody can read the sky two game hours ahead: a hundred real seconds to
	// reach a roof. A wind spire that turns on the grid feels it much earlier.
	constexpr float SignHours=2.f, SpireHours=10.f;
	enum class ESign : unsigned char { None, Spire, Sky };
	constexpr ESign SignAt(float HoursLeft, bool bSpire)
	{
		return HoursLeft<=SignHours ? ESign::Sky : bSpire && HoursLeft<=SpireHours ? ESign::Spire : ESign::None;
	}

	// ── People ───────────────────────────────────────────────────
	// Cover: 0 open sky, a half under trees, 1 under a roof.
	constexpr float Trees=.5f;
	struct FBody
	{
		float Air=0.f, Taint=0.f;   // 1 = as bad as in a locked wreck room (QRHazardRules.h)
		float Shift=0.f;            // degrees on the temperature the body settles at
		float Thirst=1.f;           // times the usual
		constexpr bool Harms() const { return Air>0.f || Taint>0.f; }
	};
	// Vents: 1 on hot ground, 0 far from it. Gas creeps in under a roof, dust
	// and rain do not. The temperature is the open air's: what a roof and a
	// fire make of it is QRFirstNight::Target's.
	constexpr FBody On(ESky Now, float Strength, float Cover, float Vents)
	{
		const float S=std::clamp(Strength,0.f,1.f), Open=1.f-std::clamp(Cover,0.f,1.f);
		const float Hot=std::clamp(Vents,0.f,1.f), Seep=.5f+.5f*Open;
		FBody Out;
		switch (Now)
		{
		case ESky::DustStorm: Out.Air=.12f*S*Open; break;
		case ESky::AcidRain:  Out.Taint=.08f*S*Open; break;
		case ESky::VentEruption:
			Out.Air=std::max(.04f*Open,.5f*Hot*Seep)*S;
			Out.Taint=.1f*Hot*Seep*S;
			Out.Shift=(1.f+3.f*Hot)*S;
			break;
		case ESky::HeatWave:
			Out.Shift=2.f*S;
			Out.Thirst=1.f+S*Seep;
			break;
		case ESky::IceFog: Out.Shift=-3.f*S; break;
		default: break;
		}
		return Out;
	}
	// On cracked ground or beside a vent field: all of it. Gone at 900 m.
	constexpr float VentShare(bool bHotGround, float NearestFieldM)
	{
		return bHotGround ? 1.f : 1.f-std::clamp((NearestFieldM-300.f)/600.f,0.f,1.f);
	}

	// ── Eyes ─────────────────────────────────────────────────────
	// How far animals, raiders and guards still see. The player's own eyes
	// have the real haze.
	constexpr float Sight(ESky Now, float Strength)
	{
		const float Lost=Now==ESky::IceFog ? .7f : Now==ESky::DustStorm ? .55f : Now==ESky::VentEruption ? .25f
			: Now==ESky::AcidRain ? .2f : 0.f;
		return 1.f-Lost*std::clamp(Strength,0.f,1.f);
	}

	// People see less, too: 13 m from 50 in the thickest fog. What stands right
	// before them they see in any weather.
	constexpr float SeenAt(float Cm, float Share) { return std::max(std::min(Cm,1200.f),Cm*std::clamp(Share,0.f,1.f)); }
	constexpr float Blind=.6f;   // below this a lamp helps nobody to aim

	// ── The camp ─────────────────────────────────────────────────
	// Work under the open sky stops, and people go under a roof. Heat and fog
	// only make it slower.
	constexpr bool DrivesIn(ESky Now, float Strength)
	{
		return Strength>=.4f && (Now==ESky::DustStorm || Now==ESky::AcidRain || Now==ESky::VentEruption);
	}
	constexpr float NoRoofMorale=-3.f;          // each, for a storm without one
	// Scouts out in it sit it out where they are: later home, and not without risk.
	constexpr bool HoldsUp(ESky Now, float Strength)
	{
		return DrivesIn(Now,Strength) || (Now==ESky::IceFog && Strength>=.4f);
	}
	constexpr double StormRisk(double Hours) { return std::min(.2,.03*std::max(0.,Hours)); }

	// ── Guns and electronics ─────────────────────────────────────
	// Dust doubles what a shot leaves in the gun, ash half as much again.
	constexpr float Fouling(ESky Now, float Strength, float Cover)
	{
		const float More=Now==ESky::DustStorm ? 1.f : Now==ESky::VentEruption ? .5f : 0.f;
		return 1.f+More*std::clamp(Strength,0.f,1.f)*(1.f-std::clamp(Cover,0.f,1.f));
	}
	// A strong magnetic storm: lit sights go dark, and currents nobody asked
	// for run in every wire, so the grid has to carry more.
	constexpr bool Jams(ESky Now, float Strength) { return Now==ESky::MagneticStorm && Strength>=.5f; }
	constexpr float GridLoad(ESky Now, float Strength)
	{
		return Now==ESky::MagneticStorm ? 1.f+std::clamp(Strength,0.f,1.f) : 1.f;
	}

	// ── Beds and walls ───────────────────────────────────────────
	// Share of a bed's crop lost per game hour under the open sky. What grows
	// here anyway takes it better; a watered bed stands the heat.
	constexpr float CropHarm(ESky Now, float Strength, bool bNative, bool bWatered)
	{
		const float Base=Now==ESky::AcidRain ? .10f : Now==ESky::IceFog ? .09f
			: Now==ESky::HeatWave ? (bWatered ? .03f : .07f) : Now==ESky::DustStorm ? .05f
			: Now==ESky::VentEruption ? .04f : 0.f;
		return Base*std::clamp(Strength,0.f,1.f)*(bNative ? .4f : 1.f);
	}
	// There is always something left to pick.
	constexpr float WorstCropLoss=.8f;
	constexpr float WallWear(ESky Now, float Strength)
	{
		const float More=Now==ESky::AcidRain ? 4.f : Now==ESky::DustStorm ? 1.5f : 0.f;
		return 1.f+More*std::clamp(Strength,0.f,1.f);
	}

	// ── Words ────────────────────────────────────────────────────
	constexpr const char* Name(ESky Now)
	{
		switch (Now)
		{
		case ESky::DustStorm:     return "dust storm";
		case ESky::AcidRain:      return "acid rain";
		case ESky::VentEruption:  return "vent eruption";
		case ESky::HeatWave:      return "heat wave";
		case ESky::IceFog:        return "ice fog";
		case ESky::MagneticStorm: return "magnetic storm";
		default:                  return "clear sky";
		}
	}
	constexpr const char* Article(ESky Now)
	{
		return Now==ESky::AcidRain || Now==ESky::IceFog || Now==ESky::Clear ? "" : "a ";
	}
	// What the sky shows a while before.
	constexpr const char* Sign(ESky Next)
	{
		switch (Next)
		{
		case ESky::DustStorm:     return "The horizon has gone brown and the wind is turning. Dust is on its way.";
		case ESky::AcidRain:      return "Yellow clouds, and the air stings a little. Rain is coming, and not a good one.";
		case ESky::VentEruption:  return "The ground hums and it smells of sulphur. The vents are about to blow.";
		case ESky::HeatWave:      return "Not a breath of wind, and the stones are warm already. Fill your water.";
		case ESky::IceFog:        return "Frost creeps along the ground and the hills are going white. Find warmth soon.";
		case ESky::MagneticStorm: return "The hair on your arms stands up. Something is wrong with the sky.";
		default:                  return "";
		}
	}
	// When it is there: what it does, and what helps.
	constexpr const char* Start(ESky Now)
	{
		switch (Now)
		{
		case ESky::DustStorm:     return "A dust storm. It chokes you in the open: get under a roof or wear a respirator.";
		case ESky::AcidRain:      return "Acid rain. It burns through cloth: get under a roof or wear a sealed suit.";
		case ESky::VentEruption:  return "The vents have blown. Ash falls everywhere; near hot ground the gas can kill.";
		case ESky::HeatWave:      return "A heat wave. You will need twice the water, and shade helps.";
		case ESky::IceFog:        return "Ice fog. Nobody sees far in it, and the cold bites: stay by a fire.";
		case ESky::MagneticStorm: return "A magnetic storm. Lit sights fail and the power grid strains.";
		default:                  return "";
		}
	}
	constexpr const char* End(ESky Was)
	{
		switch (Was)
		{
		case ESky::DustStorm:     return "The dust has settled.";
		case ESky::AcidRain:      return "The acid rain has stopped.";
		case ESky::VentEruption:  return "The vents have gone quiet.";
		case ESky::HeatWave:      return "The heat has broken.";
		case ESky::IceFog:        return "The ice fog has lifted.";
		case ESky::MagneticStorm: return "The magnetic storm has passed.";
		default:                  return "";
		}
	}
	// "light", "" or "heavy", for lists.
	constexpr const char* Size(float Strength) { return Strength<.5f ? "light " : Strength>=.8f ? "heavy " : ""; }
}
