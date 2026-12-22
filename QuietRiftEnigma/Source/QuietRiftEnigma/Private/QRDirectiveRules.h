#pragma once
#include <algorithm>
#include <string_view>

// Engine-free rules for leader directives (DT_MissionsLeaderDirectives).
// A row is bound in data to a few general measures of colony state:
//   trigger    "Stock:MAT_*_LOG < 8"                      any clause, joined by " or "
//   objective  "Peak Stock:MAT_*_LOG >= 8 and Count WallsDone >= 2"   every clause
//   requires   "Pieces:Depot >= 1"                         every clause
// Tested by Tools/Tests/directive_rules.cpp. qr_import_leader_directives.py
// reads the Measures, PieceKinds and BedKinds lists below, so the data and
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
		"DirtyFarmers", // colonists whose hands would contaminate an Earth crop
		"Unhoused",     // recruited colonists with no bunk
		"Roster",       // [:<Role>]  recruited colonists, optionally of one job
		"Tech",         // :<NodeId>  1 when the research node is unlocked
		"Morale",       // colony morale, 0..100
		"FoodDays",     // whole days of unspoiled depot food
	};
	inline constexpr std::string_view PieceKinds[] = { "Depot", "Bench", "Rack", "Plot" };
	// Earth = planted with a crop that has a mutant cultivar.
	inline constexpr std::string_view BedKinds[] = { "AtRisk", "Mutated", "Earth", "All" };
	constexpr bool Known(std::string_view Measure)
	{
		for (const auto Name : Measures) if (Name==Measure) return true;
		return false;
	}

	enum class Op : unsigned char { Bad, Less, LessEq, Greater, GreaterEq, Equal };
	// How an objective clause reads the measure:
	//   Level  the reading now
	//   Peak   the best reading since issue (moving a stack out and back can't add to it)
	//   Count  events counted since issue (WallsDone)
	enum class Mode : unsigned char { Level, Peak, Count };

	struct Clause
	{
		char Measure[24] = {};
		char Param[96] = {};
		Op Compare = Op::Bad;
		Mode How = Mode::Level;
		int Value = 0;
		constexpr bool Valid() const { return Compare!=Op::Bad && Known(Measure); }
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
		// A count of events only ever rises toward a target.
		if (C.How==Mode::Count && Found!=Op::GreaterEq) return C;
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
	// Best = the peak or event count kept since issue, Start = the reading
	// when the directive was issued.
	constexpr int Reading(const Clause& C, int Now, int Best)
	{
		return C.How==Mode::Level ? Now : std::max(Best,C.How==Mode::Peak ? Now : 0);
	}
	constexpr bool Met(const Clause& C, int Now, int Best)
	{
		return Holds(C.Compare,Reading(C,Now,Best),C.Value);
	}
	// The bar: Done of Target. Never reads full unless Met, never past full.
	constexpr int Target(const Clause& C, int Start)
	{
		if (C.Rising()) return std::max(1,C.Value+(C.Compare==Op::Greater ? 1 : 0));
		const int Goal=C.Compare==Op::Less ? C.Value-1 : C.Value;
		return std::max(1,Start-Goal);
	}
	constexpr int Done(const Clause& C, int Now, int Best, int Start)
	{
		const int Goal=Target(C,Start);
		if (Met(C,Now,Best)) return Goal;
		const int Raw=C.Rising() ? Reading(C,Now,Best) : Start-Now;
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
