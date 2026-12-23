#pragma once
#include <cmath>
#include <cstring>

// Pens, what the animals in them need, and the gear a mount wears. No engine
// types, so Tools/Tests/pen_rules.cpp can run it. Centimetres, kilograms,
// litres and game hours; stress is 0..100 as in QRMountRules.h.
// "Book" = the husbandry addendum of the JIM Final Encyclopedia. A number
// marked "ours" is not in it.
namespace QRPen
{
	inline double Clamp(double V, double Lo, double Hi) { return V < Lo ? Lo : V > Hi ? Hi : V; }
	inline double Lerp(double A, double B, double T) { return A + (B - A) * T; }

	// ── Who can be kept ─────────────────────────────────────────
	struct FBeast
	{
		const char* Species;   // an elite's id starts with its parent's
		double Meals;          // a day
		double Litres;         // a day
		int Places;            // it takes in a pen
		double BreedDays;      // two calm adults, one young
		double GrowDays;       // until the young one is grown
		double PerDay;         // milk or eggs (book)
	};
	constexpr FBeast Beasts[] = {
		{"ANI_NESTWEAVER_DRIFTER",    0.5,  0.5, 1,  4.0,  3.0, 0.6},
		{"ANI_MILKBLADDER_HERDLING",  1.0,  2.0, 2,  6.0,  5.0, 0.9},
		{"ANI_RIDGE_COURSER",         3.0, 12.0, 3, 10.0,  8.0, 0.0},
		{"ANI_TETHERBACK_PACKGRAZER", 5.0, 25.0, 4, 12.0,  9.0, 0.0},
		{"ANI_VAULTBACK_DRAY",        6.0, 30.0, 5, 14.0, 10.0, 0.0},
	};
	constexpr int BeastCount = 5;
	constexpr int Drifter = 0, Herdling = 1, Courser = 2, Tetherback = 3, Dray = 4;
	// Row in Beasts, -1 for an animal nobody keeps.
	inline int BeastOf(const char* Species)
	{
		for (int I = 0; I < BeastCount; ++I)
			if (Species && std::strncmp(Species, Beasts[I].Species, std::strlen(Beasts[I].Species)) == 0) return I;
		return -1;
	}
	// The young eat and take up half as much.
	constexpr double YoungShare = 0.5;
	inline int PlacesOf(int Beast, bool bYoung)
	{
		if (Beast < 0 || Beast >= BeastCount) return 1;
		return bYoung ? (Beasts[Beast].Places + 1) / 2 : Beasts[Beast].Places;
	}

	// ── What is built ───────────────────────────────────────────
	enum class EPiece : unsigned char { None, Corral, Stable, Quarantine, Chute, Trough, Waterer, Pit };
	inline bool IsPen(EPiece P) { return P == EPiece::Corral || P == EPiece::Stable || P == EPiece::Quarantine; }
	inline double Quality(EPiece P)   // book: corral, stable
	{
		return P == EPiece::Stable ? 1.0 : P == EPiece::Corral ? 0.75 : P == EPiece::Quarantine ? 0.85 : 0.0;
	}
	inline int Places(EPiece P) { return P == EPiece::Corral ? 16 : P == EPiece::Stable ? 12 : P == EPiece::Quarantine ? 5 : 0; }
	constexpr double ServeCm = 800.0;     // from a pen's edge to its trough, waterer or chute
	constexpr double PitCm   = 6000.0;    // a sanitation pit serves the pens this near
	constexpr double GateCm  = 340.0;     // a Dray is 250 wide
	// Half its length and width, its height, how uneven the ground may be, how
	// far ahead of the builder its middle may lie, how far from the middle the
	// animals wander.
	struct FYard { double HalfX, HalfY, High, StepCm, AheadCm, LeashCm; };
	inline FYard Yard(EPiece P)
	{
		switch (P)
		{
		case EPiece::Corral:     return {600, 600, 150, 120, 1400, 380};
		case EPiece::Stable:     return {450, 300, 330,  60, 1200, 170};
		case EPiece::Quarantine: return {300, 300, 190,  80,  950, 150};
		case EPiece::Chute:      return {250, 230, 140,  60,  800,   0};
		case EPiece::Trough:     return {120,  38,  60,  35,    0,   0};
		case EPiece::Waterer:    return {150,  45,  95,  35,    0,   0};
		case EPiece::Pit:        return {150, 150,  70,  35,  500,   0};
		default:                 return {0, 0, 0, 0, 0, 0};
		}
	}

	// ── Fodder and water ────────────────────────────────────────
	struct FFodder { const char* Id; double Meals; double Quality; bool bPeopleEatIt; };
	// First what nobody else wants.
	constexpr FFodder Fodders[] = {
		{"MAT_REED_FIBER",     0.5, 0.75, false},
		{"MAT_FIBER_BUNDLE",   1.0, 0.80, false},
		{"FOD_LATTICE_TUBER",  1.0, 1.00, true},
		{"FOD_POTATO_EARTH",   1.0, 0.95, true},
		{"FOD_AROMA_POD",      1.0, 1.05, true},
		{"FOD_GRAIN_SACK",     8.0, 1.10, true},
	};
	constexpr int FodderCount = 6;
	inline int FodderOf(const char* Id)
	{
		for (int I = 0; I < FodderCount; ++I)
			if (Id && std::strcmp(Id, Fodders[I].Id) == 0) return I;
		return -1;
	}
	constexpr double TroughMeals   = 40.0;
	constexpr double WatererLitres = 120.0;
	constexpr double DewPerHour    = 1.25;    // under open sky, by itself
	constexpr double PoolPerHour   = 40.0;    // with a pool this near
	constexpr double PoolCm        = 6000.0;
	constexpr double CarryLitres   = 20.0;    // a farmer with two buckets
	constexpr double SpareFoodDays = 3.0;     // below this the farmers keep people's food for people

	// 0 fed .. 1 starving. Got is the share of what it wanted, 0..1.
	constexpr double EmptyHours = 24.0;
	constexpr double DryHours   = 16.0;
	inline double StepNeed(double Need, double Hours, double Got, double FullToEmpty)
	{
		Got = Clamp(Got, 0.0, 1.0);
		return Clamp(Need + Hours / FullToEmpty * (1.0 - Got) - Hours / (FullToEmpty * 0.25) * Got, 0.0, 1.0);
	}
	// Meals or litres it goes for in that time, eating back what it missed.
	inline double Wanted(double Need, double Hours, double PerDay, double FullToEmpty)
	{
		const double Behind = Need * FullToEmpty, Most = Hours * 4.0;
		return PerDay * (Hours + (Behind < Most ? Behind : Most)) / 24.0;
	}
	constexpr double HungryAt = 0.35;
	// How much want weighs on it: a late meal is nothing, a missed day is all.
	inline double Want(double Hunger, double Thirst)
	{
		const double Worst = Hunger > Thirst ? Hunger : Thirst;
		return Clamp((Worst - HungryAt) / (1.0 - HungryAt), 0.0, 1.0);
	}

	// ── Mood ────────────────────────────────────────────────────
	struct FMood
	{
		bool bHunters = false;   // a hunter near the pen
		bool bDark    = false;   // night and no lamp
		bool bHurt    = false;
		bool bRoof    = false;   // the stable
		bool bHandler = false;   // a farmer or a player close by
		bool bSick    = false;
		double Want   = 0.0;
		double Crowding = 0.0;   // places taken / places, over 1 is too many
	};
	// The book adds these up in one go. Ours: a quarter of it each game hour,
	// so a bad night ends in a broken gate and one bad hour doesn't.
	constexpr double StressScale = 25.0;
	inline double StressPerHour(const FMood& M)
	{
		const double Up = 0.35 * M.bHunters + 0.15 * M.bDark + 0.25 * M.Want + 0.30 * M.bHurt + 0.10 * M.bSick
			+ 0.20 * Clamp((M.Crowding - 1.0) * 2.0, 0.0, 1.0);
		const double Down = 0.25 * M.bRoof + 0.20 * M.bHandler + 0.20 * !M.bDark;
		return StressScale * (Up - Down);
	}
	constexpr double DarkMost = 70.0;            // ours
	// Darkness alone keeps it on its feet, it doesn't break a gate: driven in
	// at dusk, fed and left in peace, it is still there in the morning.
	inline double StepStress(double Stress, const FMood& M, double Hours)
	{
		FMood Light = M;
		Light.bDark = false;
		const double Step = StressPerHour(M) * Hours;
		const bool bOnlyDark = M.bDark && StressPerHour(Light) <= -0.20 * StressScale + 1e-9;
		const double Most = bOnlyDark ? (Stress > DarkMost ? Stress : DarkMost) : 100.0;
		return Clamp(Stress + Step, 0.0, Most);
	}
	inline double Calmness(double Stress) { return Clamp(1.0 - Stress / 100.0, 0.20, 1.0); }   // book
	constexpr double CaughtStress      = 70.0;   // ours: just driven in
	constexpr double CaughtChuteStress = 45.0;   // ours: through a chute gate
	constexpr double BreachStress      = 85.0;   // book
	constexpr double BreachHours       = 2.0;    // book
	constexpr double BreachTrust       = 0.03;   // book: of the whole way

	// ── Trust and training ──────────────────────────────────────
	inline double FeedQuality(bool bFed, double Of) { return bFed ? Clamp(Of, 0.7, 1.1) : 0.7; }
	inline double WaterQuality(bool bWatered, bool bFresh) { return !bWatered ? 0.7 : bFresh ? 1.1 : 1.0; }
	struct FHand
	{
		double Farming = 0.0;      // best farmer who minds this pen
		double PenQuality = 0.75;
		double Feed = 1.0, Water = 1.0;
		double Leader = 1.0;       // 0.85..1.15
		double Stress = 0.0;
	};
	// Days of trust a wild animal gains in one day behind a gate (book).
	inline double TrustPerDay(const FHand& H)
	{
		return (1.0 + 0.10 * H.Farming) * H.PenQuality * H.Feed * H.Water * H.Leader * Calmness(H.Stress);
	}
	constexpr double MaxTraining = 3.0;
	inline int Level(double Training) { return int(std::floor(Clamp(Training, 0.0, MaxTraining) + 1e-6)); }
	// Levels a day while a farmer works with it (book).
	inline double TrainPerDay(double BaseTrainDays, const FHand& H)
	{
		return BaseTrainDays <= 0.0 ? 0.0
			: 1.0 / BaseTrainDays * (1.0 + 0.08 * H.Farming) * H.PenQuality * H.Leader * Calmness(H.Stress);
	}
	constexpr double TrainPerRiddenHour = 0.10;   // ours
	inline double PanicAt(double Base, double Training, bool bReins)
	{
		return Clamp(Base + 10.0 * Level(Training) + (bReins ? 5.0 : 0.0), 0.0, 98.0);
	}
	inline double StaminaScale(double Training) { return 1.0 + 0.10 * Level(Training); }
	// It doesn't come when called (book).
	inline double CallFails(double Training, double Farming, bool bReins)
	{
		return Clamp(Clamp(0.30 - 0.08 * Level(Training) - 0.02 * Farming, 0.02, 0.30) - (bReins ? 0.05 : 0.0), 0.02, 0.30);
	}

	// ── Gear ────────────────────────────────────────────────────
	enum class EGear : unsigned char { None, Saddle, PackFrame, Harness, Reins, CalmBand, HoofPads, Respirator, Barding };
	enum class EPlace : unsigned char { Back, Head, Feet, Body };
	constexpr int PlaceCount = 4;
	struct FGear { const char* Id; EGear What; EPlace Where; double Kg; };
	constexpr FGear Gears[] = {   // weights: book
		{"EQP_SADDLE_FRAME",  EGear::Saddle,    EPlace::Back, 6.0},
		{"EQP_PACK_FRAME",    EGear::PackFrame, EPlace::Back, 5.0},
		{"EQP_MOUNT_HARNESS", EGear::Harness,   EPlace::Back, 7.5},
		{"EQP_REINS",         EGear::Reins,     EPlace::Head, 0.8},
		{"EQP_CALM_BAND",     EGear::CalmBand,  EPlace::Head, 0.6},
		{"EQP_HOOF_PADS",     EGear::HoofPads,  EPlace::Feet, 1.2},
		{"EQP_BEAST_RESPIRATOR", EGear::Respirator, EPlace::Head, 2.6},
		{"EQP_HEAVY_BARDING", EGear::Barding,   EPlace::Body, 22.0},
	};
	constexpr int GearCount = 8;
	inline int GearOf(const char* Id)
	{
		for (int I = 0; I < GearCount; ++I)
			if (Id && std::strcmp(Id, Gears[I].Id) == 0) return I;
		return -1;
	}
	// The small ones wear nothing. The Tetherback isn't ridden, and its back
	// is a pack frame already.
	inline bool Fits(EGear What, int Beast)
	{
		if (Beast < Courser || What == EGear::None) return false;
		return Beast != Tetherback || (What != EGear::Saddle && What != EGear::PackFrame);
	}
	inline double CapacityScale(EGear Back) { return Back == EGear::Harness ? 1.15 : 1.0; }        // book
	inline double PackKg(int Beast) { return Beast == Courser ? 60.0 : Beast == Dray ? 160.0 : 0.0; }   // ours: with a frame on
	// Riding a bare back is fine at a walk.
	inline double RideStressScale(double Training, EGear Back, bool bRunning)
	{
		return (Back == EGear::Saddle ? 0.5 : bRunning ? 2.0 : 1.0) * (1.0 - 0.15 * Level(Training));
	}
	inline double NoiseScale(EGear Head) { return Head == EGear::CalmBand ? 0.6 : 1.0; }
	inline double RunDrainScale(EGear Feet) { return Feet == EGear::HoofPads ? 0.75 : 1.0; }
	inline double HurtScale(EGear Body) { return Body == EGear::Barding ? 0.6 : 1.0; }             // ours
	// Ours: a mount without a respirator stands two minutes in the hazard belt
	// at most, a calm and trained one included, and then bolts with its rider.
	constexpr double BeltStressPerHour = 60.0;

	// ── Dirt and sickness ───────────────────────────────────────
	constexpr double FilthDays = 4.0;     // ours: a full pen is foul after this
	constexpr double MuckStep  = 0.25;    // one go with the fork
	constexpr double MuckAt    = 0.40;    // the farmers start here
	inline double FilthPerDay(double Crowding, bool bPit)
	{
		return Clamp(Crowding, 0.0, 1.5) / FilthDays * (bPit ? 0.5 : 1.0);
	}
	struct FHygiene
	{
		double Farming = 0.0;
		double Protocol = 0.0;     // 0..5; a quarantine pen in the camp counts 2
		double Filth = 0.0;
		bool bPit = false;
		double Crowding = 0.0;
		double Spore = 0.0;        // 0..0.25
		bool bUnseen = false;      // a fresh catch stands among them
		bool bSickOne = false;     // so does a sick one
	};
	// Share of the way to the next sick animal, per day (book).
	inline double SickPerDay(const FHygiene& F)
	{
		const double Clean = Clamp(1.0 - F.Filth, 0.0, 1.0) * (F.bPit ? 1.0 : 0.6);
		return 0.25 * Clamp(1.0 - 0.07 * F.Farming, 0.2, 1.0) * Clamp(1.0 - 0.10 * F.Protocol, 0.5, 1.0)
			* Lerp(1.25, 0.75, Clean) * Clamp(0.85 + 0.30 * F.Crowding, 0.85, 1.25) * (1.0 + Clamp(F.Spore, 0.0, 0.25))
			* (F.bUnseen ? 1.5 : 1.0) * (F.bSickOne ? 1.5 : 1.0);
	}
	inline double IllHours(bool bTreated, double Farming, double Protocol)
	{
		if (!bTreated) return 96.0;   // ours
		return Clamp(48.0 * (1.0 - 0.05 * Farming) / ((1.0 + 0.08 * Farming) * (1.0 + 0.10 * Protocol)), 12.0, 48.0);
	}
	// Medicine that helps an animal; first what people need least.
	constexpr const char* Cures[] = {"MED_ANTIPARASITIC", "MED_ANTIBIOTIC", "MED_ANTITOXIN"};
	inline bool IsCure(const char* Id)
	{
		for (const char* Cure : Cures) if (Id && std::strcmp(Id, Cure) == 0) return true;
		return false;
	}
	constexpr double HealPerDay      = 0.30;   // ours: fed, watered and well
	constexpr double IllHealthPerDay = 0.10;   // of its full health
	constexpr double IllHealthFloor  = 0.35;   // never below: an animal isn't lost to a bug
	constexpr double UnseenHours     = 36.0;   // book: a day or two of watching
	inline double UnseenRate(EPiece P) { return P == EPiece::Quarantine ? 1.0 : 1.0 / 3.0; }

	// ── Milk, eggs, young ───────────────────────────────────────
	constexpr int MaxWaiting = 2;
	inline bool Gives(bool bTame, bool bYoung, bool bSick, double Hunger, double Thirst, double Stress)
	{
		return bTame && !bYoung && !bSick && Hunger < 0.6 && Thirst < 0.6 && Stress < 70.0;
	}
	// Clock in hours. Returns how many more wait now.
	inline int StepProduct(double& Clock, int Waiting, double Hours, double PerDay)
	{
		if (PerDay <= 0.0) return 0;
		if (Waiting >= MaxWaiting) { Clock = 0.0; return 0; }
		Clock += Hours;
		const double Each = 24.0 / PerDay;
		int More = 0;
		while (Clock >= Each && Waiting + More < MaxWaiting) { Clock -= Each; ++More; }
		if (Waiting + More >= MaxWaiting) Clock = 0.0;
		return More;
	}
	inline bool Courts(bool bTame, bool bYoung, bool bSick, double Hunger, double Thirst, double Stress)
	{
		return bTame && !bYoung && !bSick && Hunger < 0.5 && Thirst < 0.5 && Stress < 35.0;
	}

	// ── Catching ────────────────────────────────────────────────
	constexpr double LureCm = 25000.0;
	constexpr double LureStayHours = 1.0;    // it eats and is gone again
	// Animals come to feed at first and last light. Progress as in the day
	// clock: 0 sunrise, 0.5 sunset.
	inline bool FeedingHour(double DayProgress)
	{
		const double P = DayProgress - std::floor(DayProgress);
		return P > 0.93 || P < 0.07 || (P > 0.43 && P < 0.57);
	}
	inline bool CanHobble(bool bYoung, double HealthShare) { return bYoung || HealthShare < 0.40; }   // book

	// ── What a keeper hears about ───────────────────────────────
	enum class EWorry : unsigned char { None, Hungry, Thirsty, Upset, Dirty, Sick, Unseen, Open, Broken };
	inline const char* Said(EWorry W)
	{
		switch (W)
		{
		case EWorry::Hungry:  return "hungry";
		case EWorry::Thirsty: return "thirsty";
		case EWorry::Upset:   return "upset";
		case EWorry::Dirty:   return "standing in dirt";
		case EWorry::Sick:    return "sick";
		case EWorry::Unseen:  return "in quarantine";
		case EWorry::Open:    return "gate open";
		case EWorry::Broken:  return "gate broken";
		default:              return "";
		}
	}
	// The worst first.
	inline EWorry WorryOf(double Hunger, double Thirst, double Stress, bool bSick, bool bUnseen)
	{
		if (bSick) return EWorry::Sick;
		if (Thirst >= HungryAt && Thirst >= Hunger) return EWorry::Thirsty;
		if (Hunger >= HungryAt) return EWorry::Hungry;
		if (Stress >= 60.0) return EWorry::Upset;
		return bUnseen ? EWorry::Unseen : EWorry::None;
	}

	// ── A pen as the camp sees it ───────────────────────────────
	// Share of the camp's dirt that goes into a pit: what draws hunters less
	// (QRPressure::Camp::Clean). Heads are places taken.
	inline double Clean(double HeadsServed, double Heads, bool bAnyPit)
	{
		if (Heads <= 0.0) return bAnyPit ? 0.6 : 0.0;
		return Clamp(HeadsServed / Heads, 0.0, 1.0);
	}
}
