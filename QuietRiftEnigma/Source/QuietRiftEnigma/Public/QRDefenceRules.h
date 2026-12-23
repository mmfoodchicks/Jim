#pragma once
#include <algorithm>
#include <cmath>

// Defending the camp: the places people defend from, what a raid comes for,
// how the party splits, what stops it, and what the report advises.
//
// The Master GDD ("Colony defence") says what each place does and what each
// kind of raid wants; the Field Manual gives the strength of a wall (650), a
// doorframe (600) and a door (450). Every other number here is ours. No engine
// types, so Tools/Tests/defence_rules.cpp runs this file as it is.
namespace QRDefence
{
	// ── Places ──────────────────────────────────────────
	enum class Place { None, WatchPost, SafeRoom, RallyPoint, Locker, GunNest, Turret };
	// Somebody stands watch there. / Rifle rounds go in it and come out at the end.
	constexpr bool IsPost(Place P) { return P==Place::WatchPost || P==Place::GunNest; }
	constexpr bool IsGun(Place P) { return P==Place::GunNest || P==Place::Turret; }
	enum class Good { None, Food, Drink, Medicine, Rounds, Kit, Remnant };

	// How many of a thing a place wants in it. People passing by fill it up to
	// this from the depots; anybody may put in more by hand.
	constexpr int Wants(Place P, Good G)
	{
		switch (P)
		{
		case Place::SafeRoom:
			return G==Good::Food ? 6 : G==Good::Drink ? 4 : G==Good::Medicine ? 3 : G==Good::Rounds ? 30 : 0;
		case Place::RallyPoint:
			return G==Good::Food ? 6 : G==Good::Drink ? 4 : G==Good::Medicine ? 2 : 0;
		case Place::Locker:
			return G==Good::Rounds ? 150 : 0;
		case Place::GunNest:
			return G==Good::Rounds ? 120 : 0;
		case Place::Turret:
			return G==Good::Rounds ? 90 : 0;
		default:
			return 0;
		}
	}
	constexpr bool Takes(Place P, Good G) { return Wants(P,G)>0; }
	constexpr float HoldsKg(Place P)
	{
		return P==Place::SafeRoom ? 40.f : P==Place::RallyPoint ? 25.f : P==Place::Locker ? 30.f : IsGun(P) ? 6.f : 0.f;
	}
	constexpr int HoldsStacks(Place P)
	{
		return P==Place::SafeRoom ? 16 : P==Place::RallyPoint ? 12 : P==Place::Locker ? 10 : IsGun(P) ? 4 : 0;
	}
	// What one person carries over in one go.
	constexpr int Armful(Good G) { return G==Good::Rounds ? 60 : 3; }

	inline constexpr int   RoomFor = 6;              // people in one safe room
	inline constexpr float DeckCm = 240.f;           // height of the watch post's deck
	inline constexpr float PlaceReachCm = 8000.f;    // how far somebody runs for a place
	inline constexpr float StoreReachCm = 6000.f;    // depots a place is filled from
	inline constexpr float PassingCm = 1200.f;       // who counts as passing by

	// Taking cover: with a safe room or a rally point people come back when no
	// raider has been near for this long; without one they stay away longer.
	inline constexpr float AllClearSeconds = 12.f;
	inline constexpr float LostSeconds = 30.f;
	// What a stay costs or gives in morale. A place with something in it calms
	// people; one with bare shelves does not.
	constexpr float ShelterMorale(bool bSupplied) { return bSupplied ? 3.f : 0.f; }
	inline constexpr float NowhereMorale = -4.f;     // ran, and had nowhere to run to
	inline constexpr float ShelterHeal = 20.f;       // one dressing from its shelf

	// ── Watch ───────────────────────────────────────────
	// People notice raiders at 50 m. Somebody up on a post sees them from
	// further off and rings the alarm for the whole camp; darkness halves
	// what they gain unless a lamp or a floodlight burns by the post.
	inline constexpr float CallCm = 5000.f;
	// Who the alarm concerns: people this close to the raiders. Somebody at work
	// in the far woods goes on with it.
	inline constexpr float AlarmReachCm = 20000.f;
	constexpr float AlarmCm(bool bPostManned, bool bDark, bool bLit)
	{
		return !bPostManned ? CallCm : (bDark && !bLit) ? 8000.f : 13000.f;
	}
	// From a gun nest, down on the ground, one sees less than from a watch post.
	constexpr float SightCm(Place P, bool bDark, bool bLit)
	{
		return P==Place::GunNest ? ((bDark && !bLit) ? CallCm : 8000.f) : AlarmCm(P==Place::WatchPost,bDark,bLit);
	}
	// Which posts are taken first when there are more than guards: a watch post,
	// a nest, the next watch post, the next nest. Eyes before guns.
	constexpr int PostRank(Place P, int Nth) { return Nth*2+(P==Place::GunNest ? 1 : 0); }
	inline constexpr float PostRange = 1.5f;         // times a fighter's own range
	inline constexpr float PostHit = .15f;           // added to the chance of a hit
	inline constexpr float PostCover = .6f;          // share of a blow that gets through up there
	inline constexpr float LitHit = .10f;            // the raider stands in the light
	inline constexpr float DarkHit = -.15f;          // or in the dark
	inline float HitChance(float Base, bool bOnPost, bool bDark, bool bLit)
	{
		const float Chance = Base + (bOnPost ? PostHit : 0.f) + (bLit ? LitHit : bDark ? DarkHit : 0.f);
		return std::clamp(Chance,.05f,.9f);
	}

	// Two guards share the clock: every second one takes the night. A guard on
	// their own keeps the day, when the work is done outside.
	constexpr bool StandsNights(int Index, int Guards) { return Guards>1 && (Index%2)==1; }
	// Alone at a post, a watch is as long as everybody else's working day (.05
	// to .45 of the day, 0 = sunrise). Two who share a post divide the day
	// between them and change over just before dusk and dawn (ours).
	inline constexpr float ChangeDusk = .48f, ChangeDawn = .98f;
	constexpr bool OnShift(bool bNights, float Progress, bool bShared = false)
	{
		if (bShared) return (Progress>=ChangeDusk && Progress<ChangeDawn)==bNights;
		return bNights ? Progress>=.55f && Progress<.95f : Progress>=.05f && Progress<.45f;
	}
	// Whoever is up there stays until the relief has come, for some two and a
	// half hours at most: then they need their sleep.
	inline constexpr float HoldFor = .10f;
	constexpr bool Holds(bool bNights, float Progress)
	{
		const float Since = Progress-(bNights ? ChangeDawn : ChangeDusk);
		return Since>=0.f ? Since<HoldFor : Since+1.f<HoldFor;
	}
	constexpr bool SleepsNow(bool bNights, float Progress) { return bNights && Progress<.40f; }
	// Standing at a post tires less than work: a shared watch of twelve hours
	// costs what the crew's working day of 9.6 does.
	inline constexpr float WatchEffort = .8f;
	// Real seconds up there that count as one job done, for the guard's experience.
	inline constexpr float WatchCreditSeconds = 200.f;
	// The post for the Nth guard of a shift, -1 = none left, walk the rounds.
	constexpr int PostFor(int Nth, int Posts) { return Nth>=0 && Nth<Posts ? Nth : -1; }

	// ── Rounds ──────────────────────────────────────────
	// A militia kit is a service pistol with one full magazine.
	inline constexpr int KitRounds = 15;
	inline constexpr int DrawRounds = 30;            // one trip to a locker
	inline constexpr float ReloadSeconds = 2.5f;
	inline constexpr float ClubReachCm = 220.f;      // an empty gun is still a club
	inline constexpr float ClubDamage = 7.f;

	// ── Guns on a mount ─────────────────────────────────
	// The encyclopedia has nests and turrets late, as something that "adds
	// capability but requires ammo + maintenance", and prices a turret as tier 4.
	// Every figure is ours. For comparison: a guard with a rack pistol lands
	// about 5.5 damage a second, and a raider takes 100.
	struct Gun
	{
		float ReachCm;       // by day or in the light
		int   Burst;         // rounds a second
		float Hit;           // chance of each, before light, dark and dirt
		float Damage;        // of each
		float DrawKW;        // 0 = needs no power
		float WearShot;      // condition lost with each round
		float WearDay;       // and with each day out in the weather
		float HalfArc;       // degrees to each side of the way it was built
	};
	constexpr Gun GunOf(Place P)
	{
		return P==Place::GunNest ? Gun{4500.f,3,.35f,18.f,0.f,1.f/1500.f,.01f,80.f}
			: P==Place::Turret ? Gun{3500.f,2,.30f,18.f,.4f,1.f/600.f,.03f,180.f}
			: Gun{0.f,0,0.f,0.f,0.f,0.f,0.f,0.f};
	}
	// What raiders have to beat out of a turret before it stops.
	inline constexpr float TurretHp = 500.f;
	inline constexpr float GunNoiseCm = 20000.f;     // how far animals hear it, as a rifle
	inline constexpr float DarkReach = .6f;          // without a lamp by the gun or on the target
	constexpr float GunReach(const Gun& G, bool bDark, bool bLit) { return G.ReachCm*(bDark && !bLit ? DarkReach : 1.f); }

	// Care. A gun cleaning kit puts half of it right; one that was wrecked needs
	// a plate panel first. Under StopsAt it no longer fires.
	inline constexpr float CareGives = .5f, CareAt = .75f, StopsAt = .2f;
	inline constexpr float CrewCaresAt = .5f;        // people who pass see to it from here on
	constexpr bool NeedsCare(float Condition) { return Condition<=CareAt; }
	constexpr const char* CareItem(float Condition) { return Condition<=0.f ? "CMP_PLATE_PANEL" : "CON_GUN_CLEANING_KIT"; }
	constexpr float Cared(float Condition) { return Condition+CareGives>1.f ? 1.f : Condition+CareGives; }
	inline constexpr float RoughWear = 2.f;          // rounds loaded by hand foul it twice as fast
	constexpr float AfterUse(const Gun& G, float Condition, float Shots, float Days)
	{
		// Dirt alone never wrecks it: that takes raiders.
		const float Left = Condition-Shots*G.WearShot-Days*G.WearDay;
		return Condition<=0.f ? 0.f : Left<.01f ? .01f : Left;
	}
	// A dirty gun shoots worse, down to six in ten of what it did.
	constexpr float Fouled(float Condition)
	{
		return Condition>=CareAt ? 1.f : Condition<=StopsAt ? .6f : .6f+.4f*(Condition-StopsAt)/(CareAt-StopsAt);
	}
	inline float GunHit(const Gun& G, float Condition, bool bDark, bool bLit)
	{
		return std::max(.05f,HitChance(G.Hit,false,bDark,bLit)*Fouled(Condition));
	}

	// Why it fires or does not, the first reason that counts.
	enum class GunState : unsigned char { Ready, Off, Wrecked, Dirty, NoPower, Empty, Alone };
	constexpr GunState StateOf(Place P, bool bOn, float Condition, bool bPower, int Rounds, bool bManned)
	{
		if (P==Place::Turret && !bOn) return GunState::Off;
		if (Condition<=0.f) return GunState::Wrecked;
		if (Condition<=StopsAt) return GunState::Dirty;
		if (GunOf(P).DrawKW>0.f && !bPower) return GunState::NoPower;
		if (Rounds<=0) return GunState::Empty;
		return P==Place::GunNest && !bManned ? GunState::Alone : GunState::Ready;
	}
	constexpr const char* GunWord(GunState S)
	{
		switch (S)
		{
		case GunState::Off:     return "switched off";
		case GunState::Wrecked: return "wrecked";
		case GunState::Dirty:   return "too dirty to fire";
		case GunState::NoPower: return "no power";
		case GunState::Empty:   return "no rounds";
		case GunState::Alone:   return "nobody at the gun";
		default:                return "ready";
		}
	}
	// Silent for want of something the camp could have given it.
	constexpr bool Neglected(GunState S) { return S==GunState::Dirty || S==GunState::NoPower || S==GunState::Empty; }

	// An ammunition locker this close keeps the gun in rounds during a fight too.
	inline constexpr float FeedCm = 1000.f;
	inline constexpr int FeedRounds = 30;
	// A turret that is firing draws raiders as if it stood this much nearer than
	// somebody on foot.
	inline constexpr float GunDraw = .6f;

	// ── What a raid comes for ───────────────────────────
	enum class Tier { Inexperienced, Competent, Veteran, Fanatic };
	enum class Goal { None, Food, Medicine, Ammo, Armory, Remnant };
	inline constexpr Goal Goals[] = {Goal::Food, Goal::Medicine, Goal::Ammo, Goal::Armory, Goal::Remnant};

	// The colony as a camp's lookouts see it.
	struct Look
	{
		int Food=0, Medicine=0, Rounds=0, Kits=0, Remnant=0;   // out in the depots and racks
		int Guards=0;        // up and about, or on a post
		int Lights=0;        // lamps and floodlights burning
		int Guns=0;          // nests and turrets that would fire
		int Weak=0;          // worn or broken walls and doors
		int Open=0;          // doorways without a door, doors and gates left open
		bool bNight=false, bStorm=false, bPowerFailing=false;
		int Have(Goal G) const
		{
			switch (G)
			{
			case Goal::Food: return Food;
			case Goal::Medicine: return Medicine;
			case Goal::Ammo: return Rounds;
			case Goal::Armory: return Kits;
			case Goal::Remnant: return Remnant;
			default: return 0;
			}
		}
	};
	// So much of it is as good as they could wish for.
	constexpr int Plenty(Goal G)
	{
		switch (G)
		{
		case Goal::Food: return 40;
		case Goal::Medicine: return 8;
		case Goal::Ammo: return 150;
		case Goal::Armory: return 3;
		default: return 1;
		}
	}
	// Below this the colony would miss it badly.
	constexpr int Scarce(Goal G)
	{
		switch (G)
		{
		case Goal::Food: return 12;
		case Goal::Medicine: return 4;
		case Goal::Ammo: return 60;
		case Goal::Armory: return 2;
		default: return 1;
		}
	}
	constexpr float Taste(Goal G, Tier T)
	{
		// Food, medicine, rounds, armory, remnant things.
		constexpr float Table[4][5] = {
			{1.f, .5f, .5f, .4f, 0.f},      // take what they see; do not know a relic from scrap
			{1.f, .95f, .9f, 1.f, .3f},     // pantry, medicine, rounds or the armory
			{.7f, 1.1f, 1.f, 1.1f, 1.6f},   // what the colony cannot replace
			{.4f, .5f, .4f, .4f, 2.f}};     // data and modules before bread
		return G==Goal::None ? 0.f : Table[int(T)][int(G)-1];
	}
	inline float Worth(Goal G, const Look& L, Tier T, bool bHungry)
	{
		const int Have = L.Have(G);
		if (Have<=0) return 0.f;
		float Value = Taste(G,T)*std::min(1.f,.35f+.65f*float(Have)/float(Plenty(G)));
		if (G==Goal::Food && bHungry) Value *= 2.f;
		// Veterans hit where it hurts: the last of something.
		if (T==Tier::Veteran && Have<=Scarce(G)) Value *= 1.25f;
		return Value;
	}
	inline Goal PickGoal(const Look& L, Tier T, bool bHungry)
	{
		Goal Best = Goal::None;
		float Most = 0.f;
		for (Goal G : Goals)
		{
			const float Value = Worth(G,L,T,bHungry);
			if (Value>Most) { Most = Value; Best = G; }
		}
		return Best;
	}

	// How inviting the colony looks. Above 1 the next raid comes sooner, below
	// it later. Beginners see only what lies open; a scout reads the walls and
	// the weather, a veteran also the state of the power.
	inline constexpr float MostTempting = 1.6f;
	inline float Temptation(const Look& L, Tier T)
	{
		float V = 1.f;
		if (L.bNight) V += .10f;
		V += L.Guards==0 ? .20f : -.06f*float(std::min(L.Guards,5));
		V -= .04f*float(std::min(L.Lights,5));
		V -= .05f*float(std::min(L.Guns,3));
		if (L.Food>=Plenty(Goal::Food)) V += .10f;
		if (L.Open>0) V += .10f;
		if (T!=Tier::Inexperienced)
		{
			if (L.Weak>0) V += .10f+.02f*float(std::min(L.Weak,5));
			if (L.bStorm) V += .10f;
			if (L.Kits+L.Remnant>0) V += .05f;
		}
		if ((T==Tier::Veteran || T==Tier::Fanatic) && L.bPowerFailing) V += .15f;
		return std::clamp(V,.6f,MostTempting);
	}

	// ── The party ───────────────────────────────────────
	// Take: go for the goods. Cover: keep the defenders busy beside them.
	// Flank: come in from the side, then take. Decoy: make noise on the far side.
	enum class Part { Take, Cover, Flank, Decoy };
	// bLed: the camp's leader is out with them, as number 0.
	constexpr Part PartOf(int Number, int Size, Tier T, bool bDecoyRaid, bool bLed)
	{
		if (T==Tier::Inexperienced || Size<3) return Part::Take;
		// A leader does not carry sacks.
		if (bLed && Number==0) return Part::Cover;
		if (T==Tier::Fanatic) return Number%3==2 ? Part::Cover : Part::Take;
		if (T==Tier::Competent)
			// One side show only, and only when enough are left to carry.
			return Size>=4 && Number%4==3 ? (bDecoyRaid ? Part::Decoy : Part::Flank) : Part::Take;
		switch (Number%5)
		{
		case 1: return bLed ? Part::Take : Part::Cover;
		case 3: return Part::Decoy;
		case 4: return Part::Flank;
		default: return Part::Take;
		}
	}
	// A decoy keeps it up this long after it got there.
	inline constexpr float DecoySeconds = 50.f;

	constexpr float CarryKg(Tier T)
	{
		return T==Tier::Inexperienced ? 8.f : T==Tier::Competent ? 14.f : T==Tier::Veteran ? 20.f : 14.f;
	}
	// One thing too heavy for a sack (a ship part) is dragged off all the same,
	// slowly, by those who know what it is worth.
	constexpr float HeavyKg(Tier T) { return T==Tier::Veteran || T==Tier::Fanatic ? 40.f : 0.f; }
	inline float LadenPace(float Kg, Tier T)
	{
		if (Kg<=0.f) return 1.f;
		return Kg>CarryKg(T) ? .55f : 1.f-.25f*Kg/CarryKg(T);
	}
	constexpr float LootSeconds(Tier T)
	{
		return T==Tier::Inexperienced ? 9.f : T==Tier::Competent ? 6.f : T==Tier::Veteran ? 4.f : 6.f;
	}
	// The whole party never empties the colony: this share of what there was of
	// a thing is the most that goes. The first piece may always go.
	constexpr float Share(Tier T)
	{
		return T==Tier::Inexperienced ? .20f : T==Tier::Competent ? .30f : T==Tier::Veteran ? .40f : .30f;
	}
	// Goods that feed nobody (rounds, kits, ship parts) make the camp stronger:
	// a full sack of them is worth about one more fighter to it.
	inline constexpr float HaulPerKg = .4f;

	// Whoever is after goods leaves people alone who are farther off than this
	// and have not hurt them. Beginners pick a fight with everybody they see.
	inline constexpr float KeepClearCm = 800.f;
	// Those who cover the others, and anybody whose target stands on a watch
	// post, shoot. They are bad shots; it is meant to keep heads down.
	inline constexpr float ShotReachCm = 2600.f;
	inline constexpr float ShotSeconds = 2.6f;
	inline constexpr float ShotDamage = 9.f;
	constexpr float ShotChance(Tier T)
	{
		return T==Tier::Inexperienced ? .12f : T==Tier::Competent ? .22f : T==Tier::Veteran ? .35f : .30f;
	}
	inline int MayTake(int HadAtFirst, int Taken, Tier T)
	{
		if (HadAtFirst<=0) return 0;
		const int Most = std::max(1,int(std::floor(Share(T)*float(HadAtFirst))));
		return std::max(0,Most-Taken);
	}

	// ── Walls ───────────────────────────────────────────
	enum class Piece { Other, Wall, Frame, Door, Half, Gate };
	// What a piece is made of. The Math Bible's wall tiers (1400, 2200, 3200, 4200
	// for timber to composite) against the timber wall of the Field Manual.
	enum class Grade { Timber, Plated, Stone, Steel, Composite };
	constexpr float Times(Grade G)
	{
		return G==Grade::Plated ? 1.6f : G==Grade::Stone ? 1.7f : G==Grade::Steel ? 2.5f : G==Grade::Composite ? 3.4f : 1.f;
	}
	constexpr float Strength(Piece P, Grade G)
	{
		const float Hp = P==Piece::Wall ? 650.f : P==Piece::Frame ? 600.f : P==Piece::Door ? 450.f :
			P==Piece::Half ? 325.f : P==Piece::Gate ? 1100.f : 0.f;
		return Hp*Times(G);
	}
	// One swing with what they brought: hands and clubs, axes and bars, cutters.
	constexpr float Blow(Tier T)
	{
		return T==Tier::Inexperienced ? 14.f : T==Tier::Competent ? 26.f : T==Tier::Veteran ? 60.f : 40.f;
	}
	inline float Battered(float Condition, float Hp, float Damage)
	{
		if (Hp<=0.f) return Condition;
		const float Left = Condition-Damage/Hp;
		return Left<=.001f ? 0.f : Left;
	}
	// Hammering longer than this without getting through: they lose heart.
	constexpr float BreakSeconds(Tier T)
	{
		return T==Tier::Inexperienced ? 40.f : T==Tier::Competent ? 75.f : T==Tier::Veteran ? 120.f : 240.f;
	}

	// ── When it ends ────────────────────────────────────
	// From the moment they come out of the trees. Then the rest go home, and
	// whoever has not got there in time is taken off the field.
	inline constexpr float PushSeconds = 540.f;
	inline constexpr float HomeSeconds = 240.f;
	constexpr float LossLimit(Tier T, bool bHungry)
	{
		switch (T)
		{
		case Tier::Inexperienced: return .2f;
		case Tier::Competent: return bHungry ? .5f : .35f;
		case Tier::Veteran: return .5f;
		default: return 2.f;                         // they do not break
		}
	}
	enum class Leave { Stay, HaveIt, Beaten, LeaderDown, TimeUp, Gone };
	struct Party
	{
		int Size=0, Lost=0;
		int Takers=0;           // still up and still after goods
		int Laden=0;            // on the way home with something
		bool bLeaderDown=false;
		bool bNothingLeft=false;   // no store left worth going for
		float Seconds=0.f;
	};
	inline Leave ShouldLeave(const Party& P, Tier T, bool bHungry)
	{
		if (P.Seconds>=PushSeconds+HomeSeconds) return Leave::Gone;
		if (P.Seconds>=PushSeconds) return Leave::TimeUp;
		if (P.bLeaderDown && T!=Tier::Fanatic && T!=Tier::Veteran) return Leave::LeaderDown;
		if (P.Size>0 && float(P.Lost)/float(P.Size)>=LossLimit(T,bHungry)) return Leave::Beaten;
		if (P.Laden>0 && P.Takers==0) return Leave::HaveIt;
		if (P.bNothingLeft && P.Takers==0) return Leave::HaveIt;
		return Leave::Stay;
	}

	// What everybody near hears of it.
	enum class Sound { Shot, Blow, Breach, Alarm };

	// ── The report ──────────────────────────────────────
	enum class Advice { None, MendWalls, WatchThere, LightThere, ShutTheWay, ArmoryInside, SpreadStores,
		Locker, MoreKits, SafeRoom, StockPlaces, RallyPoint, WatchPost, Guards, TendGuns };
	struct Facts
	{
		int Stolen=0;               // stacks they got away with
		int Broken=0;               // walls and doors they went through
		bool bWasWorn=false;        // one of those was worn before they came
		bool bCameByOpenWay=false;  // they walked in by an open door or an empty doorway
		bool bDarkThere=false;      // no light where they broke in or stole
		bool bArmoryRobbed=false;
		bool bArmoryFarOut=false;
		bool bAllInOneStore=false;
		int RanDry=0;               // fighters who fired their last round
		int NoKit=0;                // would have fought, found no kit
		bool bGunSilent=false;      // a nest or turret had them in reach and could not fire
		int HurtHiding=0;           // people hit while hiding or running
		int HurtOrDead=0;
		int BareShelter=0;          // hid or gathered where the shelves were bare
		bool bSafeRoom=false, bRallyPoint=false, bLocker=false, bPost=false, bPostManned=false;
		int Guards=0;               // with the guard's job, on shift or not
	};
	// Up to two, the most telling first. Returns how many.
	inline int Advise(const Facts& F, Advice (&Out)[2])
	{
		Out[0] = Out[1] = Advice::None;
		int N = 0;
		auto Say = [&](bool bIf, Advice What)
		{
			if (bIf && N<2 && Out[0]!=What) Out[N++] = What;
		};
		Say(F.Broken>0 && F.bWasWorn, Advice::MendWalls);
		Say(F.bCameByOpenWay && F.Stolen>0, Advice::ShutTheWay);
		Say(F.bArmoryRobbed && F.bArmoryFarOut, Advice::ArmoryInside);
		Say(F.HurtHiding>0 && !F.bSafeRoom, Advice::SafeRoom);
		Say(F.RanDry>0 && !F.bLocker, Advice::Locker);
		Say(F.NoKit>0, Advice::MoreKits);
		Say(F.bGunSilent, Advice::TendGuns);
		Say(F.bDarkThere && (F.Stolen>0 || F.Broken>0), Advice::LightThere);
		Say(F.RanDry>0 && F.bLocker, Advice::StockPlaces);
		Say(F.BareShelter>0, Advice::StockPlaces);
		Say(F.Guards==0, Advice::Guards);
		Say(!F.bPost, Advice::WatchPost);
		Say(F.bPost && !F.bPostManned && F.Guards<2, Advice::Guards);
		Say(F.Stolen>0 && F.bAllInOneStore, Advice::SpreadStores);
		Say(F.Broken>0, Advice::WatchThere);
		Say(F.HurtOrDead>0 && !F.bRallyPoint, Advice::RallyPoint);
		return N;
	}
	// What the outcome itself does to everybody's morale, on top of what the
	// dead already cost: a raid thrown back lifts it, a theft lowers it.
	inline float OutcomeMorale(bool bWipedOut, int StolenStacks, int Broken, int Hurt)
	{
		float V = bWipedOut ? 6.f : StolenStacks==0 ? 4.f : 0.f;
		V -= 2.f*float(std::min(StolenStacks,3));
		V -= 1.f*float(std::min(Broken,3));
		V -= 1.f*float(std::min(Hurt,3));
		return std::clamp(V,-10.f,6.f);
	}
	inline constexpr int ReportsKept = 12;

	// ── A drill ─────────────────────────────────────────────────
	// Called at a leader's desk: everybody but the watch runs to the place they
	// would run to in a raid. All ours. It costs the time it takes and tells
	// who has nowhere to go; it went well when nine in ten got there.
	inline constexpr float DrillSeconds = 90.f, DrillGapHours = 12.f;
	inline bool DrillWentWell(int Called, int Safe) { return Called > 0 && Safe*10 >= Called*9; }
}
