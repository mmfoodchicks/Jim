#pragma once
#include <algorithm>
#include <string_view>

// Hunters that come to the camp at night. Encyclopedia 4.4: attacks by
// animals follow the local predator pressure, not the raid scheduler; hunters
// answer noise, light, scent and what the camp keeps. The four drivers, the
// shares in a camp's worth (.6 food, .8 animals, .3 remains, -.4 sanitation),
// and each hunter's threshold and night multiplier are the book's. It gives
// no other numbers: those are ours.
// No engine types: Tools/Tests/pressure_rules.cpp runs this file.
namespace QRPressure
{
	constexpr float Unit(float V) { return std::clamp(V, 0.f, 1.f); }

	// ── The camp from out in the dark ───────────────────
	struct Camp
	{
		float Noise = 0.f;     // 0..1: shots lately, generators, benches at work
		float Light = 0.f;     // 0..1: open fires and lamps. Counts at night
		float Carrion = 0.f;   // pieces of meat lying about, on bodies or loose
		float RawKg = 0.f;     // raw meat in stores that let the smell out
		float Food = 0.f;      // portions in the stores
		float Herd = 0.f;      // tame animals; a small one counts half
		float Clean = 0.f;     // 0..1: how much of the waste goes into a pit
	};
	inline constexpr float CarrionFull = 12.f, RawFull = 20.f, FoodFull = 60.f, HerdFull = 4.f;

	inline constexpr float Base = .3f, PerDraw = 1.6f, PerWorth = 1.6f;
	inline constexpr float NightGrowth = 1.3f;
	inline constexpr float FadeHours = 30.f;     // without anything new it falls to a third in this time

	// A pit takes the smell away as well, up to half of it.
	constexpr float Scent(const Camp& C)
	{
		return Unit(.7f*Unit(C.Carrion/CarrionFull)+.3f*Unit(C.RawKg/RawFull))*(1.f-.5f*Unit(C.Clean));
	}
	constexpr float Worth(const Camp& C)
	{
		return Unit(.6f*Unit(C.Food/FoodFull)+.8f*Unit(C.Herd/HerdFull)+.3f*Unit(C.Carrion/CarrionFull)-.4f*Unit(C.Clean));
	}
	// Points an hour before fading.
	constexpr float Growth(const Camp& C, bool bNight)
	{
		const float Draw = .35f*Unit(C.Noise)+(bNight ? .15f*Unit(C.Light) : 0.f)+.5f*Scent(C);
		return (Base+PerDraw*Draw+PerWorth*Worth(C))*(bNight ? NightGrowth : 1.f);
	}
	// Hour by hour, so a long sleep ends where the hours would have.
	inline float Step(float Pressure, const Camp& C, bool bNight, float Hours)
	{
		for (Hours = std::clamp(Hours,0.f,240.f); Hours>0.f; Hours -= 1.f)
			Pressure += (Growth(C,bNight)-Pressure/FadeHours)*std::min(Hours,1.f);
		return std::clamp(Pressure,0.f,100.f);
	}
	// Where it ends up when a camp stays as it is.
	constexpr float Settles(const Camp& C)
	{
		return std::clamp(FadeHours*.5f*(Growth(C,false)+Growth(C,true)),0.f,100.f);
	}

	// ── Why ─────────────────────────────────────────────
	enum class Cause { None, Noise, Light, Carrion, RawMeat, Food, Herd };
	inline constexpr Cause Causes[] = {Cause::Carrion, Cause::RawMeat, Cause::Herd, Cause::Noise, Cause::Food, Cause::Light};
	// Points an hour one thing brings. Food counts half here: everybody has
	// some, and a line that says "you have food" helps nobody.
	constexpr float Brings(Cause What, const Camp& C)
	{
		const float Smell = 1.f-.5f*Unit(C.Clean);
		switch (What)
		{
		case Cause::Noise:   return PerDraw*.35f*Unit(C.Noise);
		case Cause::Light:   return PerDraw*.15f*Unit(C.Light);
		case Cause::Carrion: return (PerDraw*.35f*Smell+PerWorth*.3f)*Unit(C.Carrion/CarrionFull);
		case Cause::RawMeat: return PerDraw*.15f*Smell*Unit(C.RawKg/RawFull);
		case Cause::Food:    return PerWorth*.3f*Unit(C.Food/FoodFull);
		case Cause::Herd:    return PerWorth*.8f*Unit(C.Herd/HerdFull);
		default:             return 0.f;
		}
	}
	// The one or two that matter most, strongest first.
	inline int Why(const Camp& C, Cause (&Out)[2])
	{
		Out[0] = Out[1] = Cause::None;
		for (Cause What : Causes)
		{
			const float V = Brings(What,C);
			if (V<.08f) continue;
			if (V>Brings(Out[0],C)) { Out[1] = Out[0]; Out[0] = What; }
			else if (V>Brings(Out[1],C)) Out[1] = What;
		}
		return Out[1]!=Cause::None ? 2 : Out[0]!=Cause::None ? 1 : 0;
	}
	constexpr const char* Said(Cause What)
	{
		switch (What)
		{
		case Cause::Noise:   return "the noise";
		case Cause::Light:   return "the light";
		case Cause::Carrion: return "the meat and bodies lying about";
		case Cause::RawMeat: return "the raw meat in the stores";
		case Cause::Food:    return "the food in the stores";
		case Cause::Herd:    return "the animals you keep";
		default:             return "";
		}
	}

	enum class Mood { Quiet, Curious, Tracks, Circling, Bold };
	constexpr Mood MoodAt(float P)
	{
		return P<20.f ? Mood::Quiet : P<30.f ? Mood::Curious : P<50.f ? Mood::Tracks : P<70.f ? Mood::Circling : Mood::Bold;
	}
	constexpr const char* Said(Mood M)
	{
		switch (M)
		{
		case Mood::Curious:  return "something keeps an eye on the camp";
		case Mood::Tracks:   return "tracks near the camp";
		case Mood::Circling: return "hunters circle the camp at night";
		case Mood::Bold:     return "hunters have lost their fear of the camp";
		default:             return "nothing comes near";
		}
	}
	inline constexpr float TracksAt = 30.f, HowlAt = 50.f;

	// ── Who comes ───────────────────────────────────────
	// The book's thresholds and night multipliers. Hookjaw and Ironstag are not
	// in its table; theirs are ours. Needle Maws and Glassjaws are (35), but
	// neither comes to the camp: the first are rooted, the others hunt from
	// their cracks. Elites keep to their ground.
	enum class Want { Meat, Herd, Stores };
	struct Visitor
	{
		std::string_view Species;
		const char* One;
		const char* Many;
		float Threshold, Night;
		Want First;
	};
	inline constexpr Visitor Visitors[] = {
		{"ANM_HookjawStalker",   "Hookjaw",       "Hookjaws",       35.f, 1.20f, Want::Meat},
		{"PRD_SILT_HOUNDS",      "Silt Hound",    "Silt Hounds",    55.f, 1.40f, Want::Meat},
		{"PRD_DRIFT_STALKER",    "Drift Stalker", "Drift Stalkers", 55.f, 1.30f, Want::Herd},
		{"PRD_VANE_RIPPERS",     "Vane Ripper",   "Vane Rippers",   55.f, 1.35f, Want::Herd},
		{"PRD_SUTURE_WISP",      "Suture Wisp",   "Suture Wisps",   55.f, 1.35f, Want::Herd},
		{"PRD_IRONSTAG_STALKER", "Ironstag",      "Ironstags",      65.f, 1.30f, Want::Herd},
		{"PRD_TRENCH_DIGGERS",   "Trench Digger", "Trench Diggers", 75.f, 1.35f, Want::Stores},
	};
	constexpr const Visitor* Find(std::string_view Species)
	{
		for (const Visitor& V : Visitors) if (V.Species==Species) return &V;
		return nullptr;
	}
	// Above 0 it dares. The camp has one pressure; a hunter bolder at night
	// than the average feels a little more of it.
	constexpr float Dares(const Visitor& V, float Pressure) { return Pressure*V.Night/NightGrowth-V.Threshold; }
	// How far off its ground may lie. Hungrier ones come from further.
	constexpr float RangeKm(float Pressure) { return 1.2f+.02f*std::clamp(Pressure,0.f,100.f); }
	// Nobody lives that near: at this much more pressure one passes through.
	inline constexpr float StrayExtra = 10.f;

	// Hours of peace after a visit. Fed, they may be back the next night;
	// driven off, that night is quiet.
	constexpr float RestHours(bool bFed) { return bFed ? 20.f : 44.f; }
	// For each hour of the night. Lamps make them think twice.
	constexpr float Chance(float Dare, int Lamps)
	{
		if (Dare<0.f) return 0.f;
		return std::min(.12f+.012f*Dare,.5f)*std::max(.4f,1.f-.1f*float(std::max(Lamps,0)));
	}
	// The camp's name afterwards: a place that bites, or a place that feeds.
	constexpr float After(float Pressure, bool bFed) { return Pressure*(bFed ? .6f : .35f); }

	// ── The visit ───────────────────────────────────────
	inline constexpr float StageMinCm = 12000.f, StageMaxCm = 19000.f;   // where they come out of the dark
	inline constexpr float CampCm = 8000.f;        // what counts as the camp
	// Meat put out beyond the camp, as far as this from its middle, draws
	// nobody, but a pack on its way in takes it first (the book's decoy pits).
	inline constexpr float DecoyCm = 22000.f;
	inline constexpr float SeenFromCm = 20000.f;   // somebody this near: it happens for real
	inline constexpr float EatSeconds = 5.f;
	inline constexpr float NoWaySeconds = 10.f;    // no headway for this long: no way in
	inline constexpr float VisitSeconds = 240.f;
	inline constexpr float LampCm = 1600.f, FireCm = 700.f;   // they keep out of this light
	inline constexpr int   Prowls = 2;             // nothing to get at: they look round this often
	inline constexpr int   AtOneGoal = 2;          // animals going for the same thing

	// Raw meat or other food one animal makes off with, in kg, and what a
	// whole pack is content with.
	constexpr float MealKg(float MassKg) { return std::clamp(MassKg*.03f,1.f,6.f); }
	inline constexpr float PackKg = 10.f;
	// A pack turns back when half of it is down or running.
	constexpr bool HadEnough(int Size, int DownOrRunning) { return Size>0 && 2*DownOrRunning>=Size; }

	// Nobody there to see it: whether they get to something at all.
	constexpr float GetsThrough(int Guards, int Lamps, bool bDog)
	{
		return std::clamp(.8f-.15f*float(Guards)-.08f*float(Lamps)-(bDog ? .1f : 0.f),.1f,.8f);
	}
	// An animal they got at while everybody was away is hurt, not lost.
	inline constexpr float MauledTo = .4f;

	// ── Our people and them ─────────────────────────────
	// A hunter goes for one of us who is alone. With this many more people so
	// near it looks for something easier. Below that much health it lets go: it
	// mauls people, and only a big one kills (all ours).
	inline constexpr float CompanyCm = 1000.f;
	inline constexpr int   Company = 2;
	inline constexpr float LetsGoBelow = .35f;
	constexpr bool GoesFor(int OthersNear, float Health) { return OthersNear<Company && Health>=LetsGoBelow; }
	// How near one has to be for them to act. A guard goes to meet it, the
	// others wait until it is upon them.
	constexpr float MindedCm(bool bGuard, bool bOnPost, bool bSeesFar)
	{
		return !bGuard ? 1500.f : bOnPost ? (bSeesFar ? 8000.f : 4000.f) : (bSeesFar ? 5000.f : 2500.f);
	}
	// People run this far from an animal, or back off three quarters of it. A raid
	// chases them much further, and only a raid is held against the camp.
	inline constexpr float RunFromCm = 3000.f;
	// Nearer than this they hear it through a wall; further off they must see it.
	inline constexpr float ThroughWallsCm = 400.f;
	// A hunter this near the middle is in the camp, whatever it is after.
	inline constexpr float AmongUsCm = 4000.f;

	// Trench Diggers: held up that long by one of our walls, they go through it.
	inline constexpr float HeldUpSeconds = 2.f;
	inline constexpr float DigReachCm = 220.f;
	inline constexpr float DigSeconds = 90.f;      // no way through by then: they leave it
	inline constexpr int   DigTogether = 2;        // at one piece of wall

	// ── Noise ───────────────────────────────────────────
	inline constexpr float HeardFromCm = 2500.f;   // quieter blows do not carry
	inline constexpr float NoiseHalfHours = 2.f;
	// One shot, by how far it is heard: four or five rifle shots fill it.
	constexpr float OfShot(float RadiusCm) { return RadiusCm<HeardFromCm ? 0.f : std::min(.25f,RadiusCm/48000.f); }
	constexpr float OfMachines(int Generators, int Benches)
	{
		return std::min(.6f,(Generators>0 ? .25f : 0.f)+.1f*float(std::max(Generators-1,0))+.04f*float(Benches));
	}
	constexpr float OfLights(int Fires, int Lamps) { return Unit(.2f*float(Fires)+.12f*float(Lamps)); }

	// ── Meat ────────────────────────────────────────────
	// Raw meat by its id: every cut is a FOD_..._MEAT, cooked and dried ones
	// have their own names.
	constexpr bool IsRawMeat(std::string_view Item)
	{
		return Item=="MAT_BULK_MEAT_SACK" || (Item.substr(0,4)=="FOD_" && Item!="FOD_COOKED_MEAT" &&
			Item.find("_MEAT")!=std::string_view::npos);
	}
	// Stores that let no smell out and nothing in.
	constexpr bool KeepsShut(std::string_view PieceId)
	{
		return PieceId=="PL_SEALED_CRATE_T0" || PieceId=="PL_COLD_STORE_T1" || PieceId=="PL_SEED_VAULT_T1";
	}
}
