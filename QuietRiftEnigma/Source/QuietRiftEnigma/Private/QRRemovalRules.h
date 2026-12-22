#pragma once

// Engine-free rules for dismantling camp stations (depot, bench, cookfire,
// farm plot, armory rack, map board, places to defend from). Frame pieces keep AQRFramePiece::RemovalBlocker.
// Tested by Tools/Tests/removal_rules.cpp.
namespace QRRemoval
{
	enum class Kind { None, Depot, Bench, Plot, Rack, Board, Defence, Pen };

	struct State
	{
		int  StoredUnits=0;      // items in the station's own storage
		bool bCrafting=false;    // a recipe is running
		int  Queued=0;           // recipes waiting behind it
		bool bResearching=false; // a research project sits on the bench
		int  KitsOut=0;          // armory kits in colonists' hands
		int  PeopleIn=0;         // taking cover in a safe room, or on watch
	};

	// Null = may be dismantled. Otherwise the reason shown to the player, which
	// names the thing they can do about it. A refusal is for whatever could not
	// be given back: depot stock has a panel to take it out, a running craft has
	// a cancel that refunds it, a checked-out kit comes home by itself.
	// Bench storage and a ripe crop are not refusals: they are set on the ground.
	// Nor is a worker on the way: their run is released and they plan another.
	constexpr const char* Blocker(Kind K, const State& S)
	{
		if (K==Kind::None) return "Only camp structures can be dismantled.";
		switch (K)
		{
		case Kind::Depot:
			return S.StoredUnits>0 ? "Take everything out of the stockpile first." : nullptr;
		case Kind::Bench:
			if (S.bCrafting || S.Queued>0) return "Cancel the running craft and clear the queue first.";
			if (S.bResearching) return "Stop the research project first.";
			return nullptr;
		case Kind::Rack:
			return S.KitsOut>0 ? "Kits are checked out. Wait until they are back on the rack." : nullptr;
		case Kind::Defence:
			return S.PeopleIn>0 ? "People are in there. Wait until they come out." : nullptr;
		default:
			return nullptr;
		}
	}

	// The refund rule frame pieces use: half of each cost, rounded down, and
	// nothing for a cost of one.
	constexpr int Refund(int Paid) { return Paid>=2 ? Paid/2 : 0; }
}
