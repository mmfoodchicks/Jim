#pragma once
#include <algorithm>
#include <string_view>

// Engine-free rules for leader directives (DT_MissionsLeaderDirectives).
// A row is bound in data to a few general measures of colony state:
//   trigger    "Stock:MAT_*_LOG < 8"                      any clause, joined by " or "
//   objective  "Peak Stock:MAT_*_LOG >= 8 and Count WallsDone >= 2"   every clause
//   requires   "Pieces:Depot >= 1"                         every clause
// Tested by Tools/Tests/directive_rules.cpp. qr_import_leader_directives.py
// reads the Measures and the lists of kinds below, so the data and
// the code cannot drift.
namespace QRDirective
{
	// What the game can really measure. UQRMissionDirector::ReadMeasure
	// has one branch per name; a clause naming anything else is unknown
	// and its row is never offered.
	inline constexpr std::string_view Measures[] = {
		"Stock",        // :<ids>  items in depots within 80 m of the head's office. Ids: a,b and * wildcards
		"WallsDone",    // walls built or repaired since the directive was issued (Count only)
		"WallsWorn",    // frame pieces whose condition needs repair
		"WallsOpen",    // frame pieces still under construction
		"Pieces",       // :<PieceKinds>  built pieces of a kind
		"Beds",         // :<BedKinds>  farm beds by contamination state
		"Crops",        // :<CropKinds>  different crops: on the beds, known to people, put by in a seed vault
		"DirtyFarmers", // colonists whose hands would contaminate an Earth crop
		"Unhoused",     // recruited colonists with no bunk
		"Roster",       // [:<Role>]  recruited colonists, optionally of one job
		"Tech",         // :<NodeId>  1 when the research node is unlocked
		"Morale",       // colony morale, 0..100
		"FoodDays",     // whole days of unspoiled depot food
		// Stores and what is in them. <StoreKind> is an Id of QRDepot::Kinds (QRDepotRules.h).
		"Kinds",        // :<ids>  different things in the depots near the office
		"Depots",       // :<StoreKind>  stores kept for this
		"Kept",         // [:<StoreKind>]  goods standing in the store they belong in
		"Loose",        // [:<StoreKind>]  goods that have such a place but stand elsewhere
		"Filled",       // kinds of goods the stores hold enough of (QRDepot::Target)
		"Relays",       // stores 40 m or more from the middle of the camp
		"SpoiledFood",  // spoiled food in the stores
		"WornTools",    // crew tools below 30 % of their durability
		"Sleds",        // travois and sleds the colony has
		"Kits",         // militia kits on the racks
		"Posts",        // :<PostKinds>  places to defend from (AQRDefencePiece)
		"Raids",        // :<RaidKinds>  raids on the camp in the last three days
		// Benches, power, research.
		"Waiting",      // [:<ids>]  benches whose next job lacks goods (one of these)
		"Served",       // benches a store can supply
		"Unserved",     // benches no store can supply
		"PowerShort",   // benches with too little power
		"Machines",     // :<MachineKinds>  power pieces and powered benches (QRUpkeepRules.h)
		"StuckProjects",// research that waits for a reference part
		"PartsMissing", // :<NodeId>  reference parts a research node still needs
		"Study",        // :<StudyId>  times a colony study was finished
		"Foods",        // :<FoodKinds>  raw foods in the stores that nobody has tested
		"Protocol",     // :<ProtocolKinds>  research protocol level, 0..10
		"Reports",      // scouts' reports pinned to the Map Board
		// People and animals.
		"Wounded",      // recruited colonists who are hurt
		"Sick",         // poisoned, infected or ill
		"Tired",        // [:<Role>]  very tired or worn out
		"Blocked",      // :<IssueKinds>  people of the asking department whose work is stopped by this
		"Downcast",     // recruited colonists with a morale below 35
		"Packing",      // colonists who have given notice
		"Talked",       // colonists a player has spoken with since issue (Count only)
		"GreenHeads",   // heads of department who are still inexperienced
		"HeadLevel",    // leader level of the head who asks, 1..5
		"Mounts",       // :<MountKinds>  animals of the colony
		// The land around, other camps, the main story (QRMissionCamp.cpp).
		"Pressure",     // how strongly hunters are drawn to the camp, 0..100 (QRPressureRules.h)
		"Visits",       // 1 while hunters circle the camp
		"Readiness",    // how much stands of what a raid asks for: guard, kits, shelter, walls, medicine, light (0..6)
		"Storms",       // days with a storm among the last five
		"Herds",        // herds met again on another pasture (AQRFaunaStreamer)
		"Pins",         // [:<PinKinds>]  pins the players have put on their maps
		"Pens",         // :<PenKinds>  pieces for keeping animals
		"SickAnimals",  // tame animals that are ill
		"Living",       // :<LivingKinds>  what the camp lives with (AQRCampPiece); Unmourned = the dead who had no service
		"Archive",      // :<ArchiveKinds>  different animals or plants somebody has studied
		"Remnants",     // :<RemnantKinds>  sites awake or running away; studies of an awake one
		"Claims",       // :<ClaimKinds>  Remnant sites with our relay, and what stands beside it
		"Camps",        // :<CampKinds>  other camps; Deals = trades and gifts with all of them
		"Outposts",     // :<OutpostKinds>  posts of the capital
		"Rooms",        // :<RoomKinds>  locked wreck rooms without air to breathe
		"Caves",        // :<CaveKinds>  caves within 3 km of the camp; how loose the loosest roof is, 0..100; ways shut by fallen rock
		"Leads",        // leads on where the capital lies (QRObscuraRules.h)
		"Cover",        // trees that stand in the view of a watch post
		"Stumps",       // felled trees near the camp that have not grown back
		"Wish",         // :<good>  what the player wants kept (QRStockRules.h), 1000 = nothing asked
		"Prisoners",    // people held in the camp (UQRCaptiveDirector)
		"Runs",         // supply runs that are set up (UQRRouteDirector); :<RunKinds>  Long = far enough to walk along (Convoys)
		// Acts (Count only).
		"SafeStorms",   // storms that went by with nobody of the crew hurt
		"Drills",       // drills that went well (UQRDefenceDirector::CallDrill)
		"CleanKills",   // kills of our hunters with two shots or fewer
		"Escorted",     // loads cut, dug or shot far from the camp with a player near
		"Shored",       // timber frames put up in caves
		"Cleared",      // falls of rock in caves dug away
		"FacesDug",     // pieces of ore broken out in caves
		"Services",     // held at the memorial for the dead
		"Serviced",     // machines repaired or serviced
		"Questioned",   // questions put to a prisoner
		"Settled",      // prisoners let go or taken in
		"RunsDone",     // supply runs that came home
		"Convoys",      // legs of a supply run, 200 m or longer, walked with a player beside it most of the way
		"Dressings",    // scouts and hunters who set out with a dressing in the pack
		"HerdsWatched", // times somebody stood by a herd that kept calm
		"Days",         // days every other clause has held (Held only, see HeldHours)
	};
	// What only a side quest or a task of the board can ask for: read from that
	// one errand (UQRMissionQuests::ReadOwn), never from the colony. A leader's
	// row that names one of these is never offered.
	inline constexpr std::string_view ErrandReads[] = {
		// About another camp (contracts, QRContractRules.h).
		"Larder",       // :<Food|Water|Medicine>  whole days that store of theirs still lasts
		"Shelf",        // :<ids>  pieces of this on their shelf
		"Headless",     // 1 when the raiders it is about have lost their leader, or are no more
		"PostDown",     // 1 when the capital's post at the place is out of action
		"Garrison",     // 1 while people of a camp hold the Remnant site near the place
		"Studied",      // 1 once that site was studied since this step began
		"Wake",         // how awake it is: 0 asleep, 1 warm, 2 active, 3 overclock, 4 dead
		"Used",         // things of this errand that were seen to: the case found, the readings taken
		"Near",         // :<m>  1 while a player stands within so many metres of the place
		"Quiet",        // :<m>  seconds a player spent within so many metres without being heard there
		"Back",         // 1 once a player spoke with the person after the rest was done
		"Evenings",     // different days on which a player sat with the person after sunset
		"QuietBunk",    // 1 when their bunk stands well away from benches and generators
		"Fits",         // 1 when they work in the trade they know
		"CampWork",     // 1 when their work keeps them in the camp
		"Learned",      // tasks they have finished in the job they have now
		"Out",          // metres they have come from the camp with a player beside them
		"Home",         // :<m>  1 when they, or the animal, are within so many metres of the middle of the camp
		"Arrived",      // :<m>  1 when they are within so many metres of the other camp
		"Joined",       // 1 once they belong to the colony
		"Asked",        // people of the camp a player has spoken with since
		"Hours",        // whole game hours since this step began
		"Opened",       // 1 when the locked room is cleared out
		"Mask",         // 1 while somebody at the place carries a respirator
		"Walls",        // :<m>  frame pieces within so many metres of the place
		"StoresNear",   // :<m>  depots within so many metres of the place
		"LampsNear",    // :<m>  lamps within so many metres of the place
		"RestNear",     // :<m>  bunks, fires and shelters within so many metres of the place
		"Dead",         // 1 when the person or animal is dead
		"Known",        // 1 when the animal or plant stands studied in the codex
		"Dealt",        // trades and gifts between us and that camp
		"Healed",       // 1 when the leader has lost that condition
		"Finished",     // requests and tasks finished since
		"Seen",         // 1 when somebody has had the thing it is about in hand
		"Tested",       // 1 when that food was tested on the Research Bench
		"Supplied",     // 1 when the bench it is about has what it waited for
		"Stalked",      // :<m>  live hunters within so many metres of the place
		"Gate",         // :<m>  1 while a player stands within so many metres of the other camp
		"Beside",       // tasks they finished with a player near who saw it
		"Ready",        // how much stands of what a raid asks for: guard, kits, shelter, walls, medicine, light (0..6),
		                // or a storm: walls, food, bunks (0..3)
		"Passed",       // 1 once the raid or storm is over and nothing was lost to it
	};
	constexpr bool OfErrand(std::string_view Measure)
	{
		for (const auto Name : ErrandReads) if (Name==Measure) return true;
		return false;
	}
	// Lab = Research Bench. Larder = drying rack, food crate or cold store.
	inline constexpr std::string_view PieceKinds[] = { "Depot", "Bench", "Rack", "Plot", "Lamp", "Lab", "Larder" };
	// Earth = planted with a crop that has a mutant cultivar. RawWater = drinks
	// from open water that may carry spores.
	inline constexpr std::string_view BedKinds[] = { "AtRisk", "Mutated", "Earth", "All", "Planted", "RawWater" };
	// Known = no trial bed needed. Vaulted = enough pieces in a seed vault to start again (QRStore::VaultStart).
	inline constexpr std::string_view CropKinds[] = { "Sown", "Known", "Vaulted", "VaultedEarth" };
	// Worn = due for service or broken down. WornBench = the same, benches only.
	inline constexpr std::string_view MachineKinds[] = { "Any", "Worn", "Broken", "WornBench" };
	inline constexpr std::string_view FoodKinds[] = { "Meat", "Plant", "Any" };
	inline constexpr std::string_view ProtocolKinds[] = { "Animal", "Plant" };
	inline constexpr std::string_view MountKinds[] = { "Tame", "Hungry" };
	// Supplied = a safe room or rally point with food, drink or medicine in it.
	inline constexpr std::string_view PostKinds[] = { "WatchPost", "SafeRoom", "RallyPoint", "Locker", "Supplied" };
	inline constexpr std::string_view RaidKinds[] = { "Any", "Loss" };
	inline constexpr std::string_view PinKinds[] = { "Shelter", "Water", "Danger" };
	// Lit = pens with a burning lamp near.
	inline constexpr std::string_view PenKinds[] = { "Any", "Quarantine", "Pit", "Lit" };
	inline constexpr std::string_view LivingKinds[] = { "Cask", "Latrine", "Sickbed", "Table", "Memorial", "Unmourned" };
	inline constexpr std::string_view ArchiveKinds[] = { "Flora", "Fauna", "Hunters" };
	inline constexpr std::string_view RemnantKinds[] = { "Awake", "Runaway", "Understood" };
	inline constexpr std::string_view ClaimKinds[] = { "Any", "Depot", "Power" };
	inline constexpr std::string_view CampKinds[] = { "Friends", "Raiders", "Leaderless", "Deals" };
	inline constexpr std::string_view OutpostKinds[] = { "Standing", "Down" };
	inline constexpr std::string_view RoomKinds[] = { "Airless", "Aired" };
	inline constexpr std::string_view RunKinds[] = { "Long" };
	inline constexpr std::string_view CaveKinds[] = { "Near", "Loose", "Shut" };
	// WorkBlocker of a colonist (AQRNPCColonist::Guidance has the words).
	inline constexpr std::string_view IssueKinds[] = { "Nodes", "Axe", "Pick", "Space", "Inputs" };
	// Counted from what happens (UQRMissionDirector::NoteEvent), never read.
	inline constexpr std::string_view Events[] = { "WallsDone", "Talked", "SafeStorms", "Drills", "CleanKills", "Escorted", "Dressings", "HerdsWatched",
		"Shored", "Cleared", "FacesDug", "Services", "Serviced", "Questioned", "Settled", "RunsDone", "Convoys" };
	constexpr bool IsEvent(std::string_view Measure)
	{
		for (const auto Name : Events) if (Name==Measure) return true;
		return false;
	}
	constexpr bool Known(std::string_view Measure)
	{
		for (const auto Name : Measures) if (Name==Measure) return true;
		return false;
	}

	enum class Op : unsigned char { Bad, Less, LessEq, Greater, GreaterEq, Equal };
	// How an objective clause reads the measure:
	//   Level  the reading now
	//   Peak   the best reading since issue (moving a stack out and back can't add to it)
	//   Count  events counted since issue (WallsDone, Talked); one a row
	//   Gain   how far the best reading is above the one at issue
	//   Held   "Held Days >= N": the other clauses have held for so many days
	enum class Mode : unsigned char { Level, Peak, Count, Gain, Held };

	struct Clause
	{
		char Measure[24] = {};
		char Param[96] = {};
		Op Compare = Op::Bad;
		Mode How = Mode::Level;
		int Value = 0;
		constexpr bool Valid() const
		{
			return Compare!=Op::Bad && (Known(Measure) || OfErrand(Measure)) && IsEvent(Measure)==(How==Mode::Count) &&
				(std::string_view(Measure)=="Days")==(How==Mode::Held);
		}
		// "Reach at least N" fills a bar upward; "bring down to N" empties one.
		constexpr bool Rising() const { return Compare==Op::Greater || Compare==Op::GreaterEq; }
	};

	constexpr std::string_view Trim(std::string_view S)
	{
		while (!S.empty() && S.front()==' ') S.remove_prefix(1);
		while (!S.empty() && S.back()==' ') S.remove_suffix(1);
		return S;
	}
	constexpr bool Copy(char* Out, size_t Size, std::string_view In)
	{
		if (In.size()>=Size) return false;
		for (size_t I=0; I<In.size(); ++I) Out[I]=In[I];
		Out[In.size()]=0;
		return true;
	}

	// "[Mode ]Measure[:Param] Op Number". A clause that does not parse
	// comes back with Compare == Bad.
	constexpr Clause Parse(std::string_view Text, bool bWithMode)
	{
		Clause C;
		Text=Trim(Text);
		if (bWithMode)
		{
			const size_t Space=Text.find(' ');
			if (Space==std::string_view::npos) return C;
			const std::string_view Word=Text.substr(0,Space);
			if (Word=="Level") C.How=Mode::Level;
			else if (Word=="Peak") C.How=Mode::Peak;
			else if (Word=="Count") C.How=Mode::Count;
			else if (Word=="Gain") C.How=Mode::Gain;
			else if (Word=="Held") C.How=Mode::Held;
			else return C;
			Text=Trim(Text.substr(Space));
		}
		const size_t At=Text.find_first_of("<>=");
		if (At==std::string_view::npos || At==0) return C;
		std::string_view Left=Trim(Text.substr(0,At));
		std::string_view Right=Text.substr(At);
		Op Found=Op::Bad;
		if (Right.starts_with("<=")) { Found=Op::LessEq; Right.remove_prefix(2); }
		else if (Right.starts_with(">=")) { Found=Op::GreaterEq; Right.remove_prefix(2); }
		else if (Right.starts_with("==")) { Found=Op::Equal; Right.remove_prefix(2); }
		else if (Right.starts_with("<")) { Found=Op::Less; Right.remove_prefix(1); }
		else if (Right.starts_with(">")) { Found=Op::Greater; Right.remove_prefix(1); }
		else return C;
		Right=Trim(Right);
		if (Right.empty() || Right.size()>6) return C;
		int Number=0;
		for (const char Digit : Right)
		{
			if (Digit<'0' || Digit>'9') return C;
			Number=Number*10+(Digit-'0');
		}
		const size_t Colon=Left.find(':');
		const std::string_view Name=Colon==std::string_view::npos ? Left : Left.substr(0,Colon);
		const std::string_view Arg=Colon==std::string_view::npos ? std::string_view() : Left.substr(Colon+1);
		if (Name.empty() || !Copy(C.Measure,sizeof(C.Measure),Name) || !Copy(C.Param,sizeof(C.Param),Arg)) return C;
		// A count of events only ever rises toward a target, and so do a gain and days.
		if ((C.How==Mode::Count || C.How==Mode::Gain || C.How==Mode::Held) && Found!=Op::GreaterEq) return C;
		C.Value=Number;
		C.Compare=Found;
		return C;
	}

	// Up to four clauses a row; more is a data error, reported as invalid.
	struct List
	{
		Clause Items[4];
		int Num = 0;
		bool bValid = true;
		constexpr bool Usable() const { return bValid && Num>0; }
	};
	constexpr List ParseList(std::string_view Text, std::string_view Joiner, bool bWithMode)
	{
		List L;
		Text=Trim(Text);
		if (Text.empty()) return L;   // valid and empty: "requires nothing"
		while (true)
		{
			const size_t Cut=Text.find(Joiner);
			const std::string_view One=Cut==std::string_view::npos ? Text : Text.substr(0,Cut);
			if (L.Num>=4) { L.bValid=false; return L; }
			L.Items[L.Num]=Parse(One,bWithMode);
			if (!L.Items[L.Num].Valid()) L.bValid=false;
			++L.Num;
			if (Cut==std::string_view::npos) return L;
			Text=Text.substr(Cut+Joiner.size());
		}
	}

	constexpr bool Holds(Op Compare, int Reading, int Value)
	{
		return Compare==Op::Less ? Reading<Value : Compare==Op::LessEq ? Reading<=Value :
			Compare==Op::Greater ? Reading>Value : Compare==Op::GreaterEq ? Reading>=Value :
			Compare==Op::Equal ? Reading==Value : false;
	}

	// One objective clause against what was measured. Now = the reading,
	// Held Days: a lapse costs three times its length, not everything, so one
	// empty minute at a bench does not wipe out two good days.
	constexpr float HeldHours(float Before, float Hours, bool bHolds)
	{
		return bHolds ? Before+Hours : std::max(0.f,Before-3.f*Hours);
	}
	// Best = the peak or event count kept since issue (Held: whole hours),
	// Start = the reading when the directive was issued.
	inline constexpr int HoursPerDay=24;
	constexpr int Reading(const Clause& C, int Now, int Best, int Start=0)
	{
		if (C.How==Mode::Level) return Now;
		if (C.How==Mode::Gain) return std::max(0,std::max(Best,Now)-Start);
		return std::max(Best,C.How==Mode::Peak ? Now : 0);
	}
	constexpr bool Met(const Clause& C, int Now, int Best, int Start=0)
	{
		return Holds(C.Compare,Reading(C,Now,Best,Start),C.Value*(C.How==Mode::Held ? HoursPerDay : 1));
	}
	// The bar: Done of Target. Never reads full unless Met, never past full.
	constexpr int Target(const Clause& C, int Start)
	{
		if (C.How==Mode::Held) return std::max(1,C.Value*HoursPerDay);
		if (C.Rising()) return std::max(1,C.Value+(C.Compare==Op::Greater ? 1 : 0));
		const int Goal=C.Compare==Op::Less ? C.Value-1 : C.Value;
		return std::max(1,Start-Goal);
	}
	constexpr int Done(const Clause& C, int Now, int Best, int Start)
	{
		const int Goal=Target(C,Start);
		if (Met(C,Now,Best,Start)) return Goal;
		const int Raw=C.Rising() ? Reading(C,Now,Best,Start) : Start-Now;
		return std::clamp(Raw,0,Goal-1);
	}

	// Item selector: alternatives split by ',' and '*' matches any run.
	constexpr bool MatchOne(std::string_view Pattern, std::string_view Id)
	{
		const size_t Star=Pattern.find('*');
		if (Star==std::string_view::npos) return Pattern==Id;
		const std::string_view Head=Pattern.substr(0,Star), Tail=Pattern.substr(Star+1);
		if (!Id.starts_with(Head)) return false;
		Id.remove_prefix(Head.size());
		if (Tail.find('*')==std::string_view::npos) return Id.size()>=Tail.size() && Id.ends_with(Tail);
		for (size_t Skip=0; Skip<=Id.size(); ++Skip)
			if (MatchOne(Tail,Id.substr(Skip))) return true;
		return false;
	}
	constexpr bool Match(std::string_view Patterns, std::string_view Id)
	{
		while (true)
		{
			const size_t Cut=Patterns.find(',');
			if (MatchOne(Trim(Patterns.substr(0,Cut)),Id)) return true;
			if (Cut==std::string_view::npos) return false;
			Patterns.remove_prefix(Cut+1);
		}
	}

	// ── The board ─────────────────────────────────────────────────
	// A couple at once, one per department, the most pressing first: the
	// row's own priority, then the lower tier.
	constexpr int MaxActive=2;
	// Hunger and wounds do not wait until another request is done (ours).
	constexpr int UrgentFrom=8;
	constexpr bool RoomFor(int Out, int Priority) { return Out<MaxActive+(Priority>=UrgentFrom ? 1 : 0); }
	// BlockerSeverity of the design's IssueEscalationScore (QRWork::Escalation):
	// a head asks after some 16 hours at the desk, and after 9 when it is urgent.
	constexpr float BlockerSeverity(int Priority) { return Priority>=UrgentFrom ? 36.f : 12.f; }
	// How often a head goes through everything that could be asked for, in
	// game hours: ten real seconds. A request that is out is watched all the time.
	constexpr float LookHours=.2f;
	constexpr int Rank(int Priority, int Tier) { return Priority*10-std::clamp(Tier,0,9); }

	// Failure pressure. Each time the leader's patience runs out the
	// department loses morale and its head is shaken; the third time the
	// request is withdrawn and leaves a condition behind.
	constexpr int MaxEscalations=3;
	constexpr float DefaultEscalateHours(int Tier) { return 72.f+24.f*std::clamp(Tier,0,5); }
	constexpr float PressureMorale(float Severity) { return 2.f+4.f*std::clamp(Severity,0.f,1.f); }
	constexpr float ShakenHours=12.f;
	constexpr bool Withdrawn(int Escalations) { return Escalations>=MaxEscalations; }
	// A withdrawn request is not asked again for two days.
	constexpr float QuietHours=48.f;
}
