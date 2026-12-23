#pragma once
#include "QRMoraleRules.h"
#include <algorithm>
#include <string>
#include <vector>

// People who break away together, and what is left when nobody is. No engine
// types: Tools/Tests/legacy_rules.cpp runs this file. The game side is
// UQRLegacyDirector.
//
// Master GDD 7 and 14, Encyclopedia 4.2: morale that stays collapsed brings
// "faction fracture", people who ran from one raid after another desert in
// bands, such bands become small camps or come back, and a colony that is gone
// is a place that "may later be reclaimed". The design gives no numbers: every
// count, hour and point below is ours.
namespace QRLegacy
{
	// ── A group that means to go ─────────────────────────────────

	// One of them has to be in the design's lowest band. The others follow
	// with a little more heart left, and unpack when it gets better than that.
	inline constexpr float SpeakerBelow=QRMorale::LeaveBelow, FollowBelow=30.f, EaseAbove=35.f;
	inline constexpr int GroupLeast=3, GroupMost=6;
	inline constexpr int StayLeast=3;             // never the last ones
	inline constexpr double StirHours=24.;        // the same trouble this long: people begin to talk
	inline constexpr double BrewHours=48.;        // and this long: they say that they will go
	inline constexpr double WarnHours=72.;        // three full days between that and the evening
	inline constexpr double LastCallHours=24.;
	inline constexpr double RestHours=240.;       // ten days before anybody thinks of it again
	inline constexpr double FadeRestHours=72.;    // and three when it came to nothing
	inline constexpr double StayersHours=48.;     // those who stayed when the others went have made up their minds
	inline constexpr float PartingMorale=-4.f;    // for everybody who stays, once, not for each who goes

	// At most half of the camp, and three always stay. Below six people nobody
	// goes as a group; one alone may still pack (QRMoraleRules.h).
	constexpr int MostToGo(int Crew)
	{
		const int Half=Crew/2, Room=Crew-StayLeast, Most=Half<Room ? Half : Room;
		return Most<GroupLeast ? 0 : Most<GroupMost ? Most : GroupMost;
	}

	// One person at one look.
	struct FHead
	{
		float Mood=50.f;
		std::uint8_t Causes=0;    // QRMorale::Cause bits
		bool bFree=true;          // at home, and nothing going on
		bool bGoing=false;        // one of the group that has said it will go
		bool bBound=false;        // gave their word to stay a while, or was content lately
	};

	// Cause 0 = no single thing: they have stopped believing in the place.
	// That takes the lowest band for each of them.
	constexpr bool Follows(const FHead& Who,std::uint8_t Cause)
	{
		return !Who.bBound && (Cause ? (Who.Causes&Cause) && Who.Mood<FollowBelow : Who.Mood<SpeakerBelow);
	}
	constexpr bool Eases(const FHead& Who,std::uint8_t Cause)
	{
		return Who.Mood>=EaseAbove || (Cause && !(Who.Causes&Cause));
	}

	struct FShared { std::uint8_t Cause=0; int Count=0; };
	inline FShared SharedOver(const std::vector<FHead>& Crew,std::uint8_t Cause)
	{
		FShared Out{Cause,0};
		bool bSpeaker=false;
		for (const FHead& Who : Crew)
			if (Follows(Who,Cause))
			{
				++Out.Count;
				bSpeaker|=Who.Mood<SpeakerBelow;
			}
		if (!bSpeaker) Out.Count=0;
		return Out;
	}
	// The trouble most of them have in common, the heavier one when two weigh the same.
	inline FShared Shared(const std::vector<FHead>& Crew)
	{
		FShared Best;
		for (const QRMorale::Cause One : QRMorale::ByWeight)
			if (const FShared Try=SharedOver(Crew,One); Try.Count>Best.Count) Best=Try;
		if (Best.Count>=GroupLeast) return Best;
		return SharedOver(Crew,0);
	}

	struct FTrouble
	{
		std::uint8_t Cause=0;
		float Brewing=0.f;        // hours, 0 = nothing
		double GoAt=0.;           // 0 = nobody has said anything
		double QuietUntil=0.;
		int Told=0;               // 1 = people were heard talking, 2 = the last call
	};
	enum class Step : std::uint8_t { Nothing, Stirs, Warns, LastCall, Fades, Goes };

	inline Step Look(FTrouble& Now,const std::vector<FHead>& Crew,double Hour,float Hours)
	{
		const int Most=MostToGo(int(Crew.size()));
		if (Now.GoAt>0.)
		{
			int Going=0, Free=0;
			for (const FHead& Who : Crew)
				if (Who.bGoing)
				{
					++Going;
					Free+=Who.bFree ? 1 : 0;
				}
			if (Going<GroupLeast || Most==0)
			{
				Now=FTrouble{0,0.f,0.,Hour+FadeRestHours,0};
				return Step::Fades;
			}
			if (Hour<Now.GoAt)
			{
				if (Now.Told>=2 || Now.GoAt-Hour>LastCallHours) return Step::Nothing;
				Now.Told=2;
				return Step::LastCall;
			}
			// Not in the middle of a raid, and not without the one who is out scouting.
			if (Free<Going)
			{
				Now.GoAt=QRMorale::EveningAfter(Hour+1.);
				return Step::Nothing;
			}
			Now=FTrouble{0,0.f,0.,Hour+RestHours,0};
			return Step::Goes;
		}
		if (Hour<Now.QuietUntil || Most==0)
		{
			Now.Brewing=0.f;
			Now.Cause=0;
			Now.Told=0;
			return Step::Nothing;
		}
		// What they have been talking about stays the matter while enough of them share it.
		FShared Matter=Now.Brewing>0.f ? SharedOver(Crew,Now.Cause) : FShared{};
		if (Matter.Count<GroupLeast) Matter=Shared(Crew);
		if (Matter.Count<GroupLeast)
		{
			// Talk dies down twice as fast as it grew.
			Now.Brewing-=2.f*Hours;
			if (Now.Brewing<=0.f)
			{
				Now.Brewing=0.f;
				Now.Cause=0;
				Now.Told=0;
			}
			return Step::Nothing;
		}
		Now.Cause=Matter.Cause;
		Now.Brewing+=Hours;
		if (Now.Brewing>=float(BrewHours) && Now.Told>=1)
		{
			Now.GoAt=QRMorale::EveningAfter(Hour+WarnHours);
			return Step::Warns;
		}
		if (Now.Brewing>=float(StirHours) && Now.Told<1)
		{
			Now.Told=1;
			return Step::Stirs;
		}
		return Step::Nothing;
	}

	// Who goes, the unhappiest first: that one speaks for the rest.
	inline std::vector<int> Pick(const std::vector<FHead>& Crew,std::uint8_t Cause)
	{
		std::vector<int> Out;
		for (int I=0; I<int(Crew.size()); ++I) if (Follows(Crew[size_t(I)],Cause)) Out.push_back(I);
		std::stable_sort(Out.begin(),Out.end(),[&Crew](int A,int B) { return Crew[size_t(A)].Mood<Crew[size_t(B)].Mood; });
		if (const size_t Most=size_t(MostToGo(int(Crew.size()))); Out.size()>Most) Out.resize(Most);
		return Out;
	}
	// Some have died since: how many of the group can still go.
	constexpr int MayStillGo(int Going,int Crew) { const int Most=MostToGo(Crew); return Going<Most ? Going : Most; }

	// Asked to stay (QRMorale::StayShare) while the others are listening. Once
	// the one who spoke for them has unpacked, the rest are easier to win.
	constexpr float InGroup(float Share,bool bSpeakerGoes)
	{
		const float Now=Share+(bSpeakerGoes ? -.1f : .2f);
		return Now<.05f ? .05f : Now>.95f ? .95f : Now;
	}

	// "tonight", "tomorrow night", "in 3 days".
	inline std::string When(double Hours)
	{
		if (Hours<QRMorale::SlipAwayAt) return "tonight";
		if (Hours<QRMorale::SlipAwayAt+24.) return "tomorrow night";
		return "in "+std::to_string(int((Hours-QRMorale::SlipAwayAt)/24.)+1)+" days";
	}

	// The matter in other mouths than one person's own (QRMorale::Words).
	constexpr const char* Matter(std::uint8_t Cause)
	{
		switch (Cause)
		{
		case QRMorale::Hungry:   return "there is nothing to eat";
		case QRMorale::Hurt:     return "nobody looks after the wounded";
		case QRMorale::Worn:     return "they cannot work like this and go on";
		case QRMorale::NoBed:    return "there are no beds for them";
		case QRMorale::Disorder: return "the heads change every other day";
		case QRMorale::Raids:    return "they run from every raid, and there is always another one";
		case QRMorale::Thirsty:  return "there is nothing to drink";
		case QRMorale::Beliefs:  return "they can't live with how things are run here";
		default:                 return "they have stopped believing in this place";
		}
	}
	constexpr const char* WasMatter(std::uint8_t Cause)
	{
		switch (Cause)
		{
		case QRMorale::Hungry:   return "there was nothing to eat";
		case QRMorale::Hurt:     return "nobody looked after the wounded";
		case QRMorale::Worn:     return "nobody could work like that and go on";
		case QRMorale::NoBed:    return "there were no beds for us";
		case QRMorale::Disorder: return "the heads changed every other day";
		case QRMorale::Raids:    return "we ran from every raid, and there was always another one";
		case QRMorale::Thirsty:  return "there was nothing to drink";
		case QRMorale::Beliefs:  return "we couldn't live with how things were run there";
		default:                 return "we had stopped believing in it";
		}
	}
	// What has to hold at home before they think of coming back (PutRight).
	constexpr const char* Wanted(std::uint8_t Cause)
	{
		switch (Cause)
		{
		case QRMorale::Hungry:   return "food for two days in the stores";
		case QRMorale::Hurt:     return "hardly anybody wounded";
		case QRMorale::Worn:     return "hardly anybody worn out";
		case QRMorale::NoBed:    return "a bunk for everybody";
		case QRMorale::Disorder: return "heads who stay in their offices";
		case QRMorale::Raids:    return "no raid that people had to run from";
		case QRMorale::Thirsty:  return "water for two days in the casks";
		case QRMorale::Beliefs:  return "a camp run more the way they'd want it";
		default:                 return "a camp in good spirits";
		}
	}

	// ── The camp they make ───────────────────────────────────────

	// At its gate, to somebody from the colony they left.
	inline constexpr const char* GateHello="You found us, then. I did mean to leave a note. What do you want?";
	inline constexpr const char* GateFriend="Look who it is. Sit down. We've still got your cups, you can have them back.";
	inline constexpr const char* GateSour="That's close enough. You watched us pack, and you didn't say one word.";

	inline constexpr double CampNearM=900., CampFarM=1800.;
	inline constexpr double CampApartM=600.;      // from every other camp
	inline constexpr float RaisingHours=20.f;     // from the evening they go to the evening it stands
	inline constexpr int CampCap=14;              // it stays a small camp
	inline constexpr int RaidFrom=2;              // fighters it takes before they come for us
	inline constexpr float RaidEveryHours=72.f;   // and no more often than this
	inline constexpr float GrudgeHeat=.35f, CalmHeat=.05f;   // of 1; a raid needs .55 (UQRCampSimComponent)

	// What they think of the colony on the evening they go (-100 to 100; below
	// -20 they are enemies). Nobody asked them to stay: they are bitter, and
	// they may come for what they feel is theirs. Two of them asked is enough
	// for an open door on both sides.
	constexpr float PartingTrust(int Asked)
	{
		return -40.f+12.f*float(Asked<0 ? 0 : Asked>3 ? 3 : Asked);
	}
	// Where they come to rest when nobody does anything: a grudge fades.
	inline constexpr float MendPerDay=1.f, MendsTo=10.f;
	constexpr float RestingTrust(float Parting,double DaysGone)
	{
		const float Now=Parting+MendPerDay*float(DaysGone>0. ? DaysGone : 0.);
		return Now<MendsTo ? Now : MendsTo>Parting ? MendsTo : Parting;
	}

	// ── Coming home ──────────────────────────────────────────────

	inline constexpr double AwayLeastHours=96.;   // pride
	inline constexpr float  RightLeastHours=48.f; // it has to last before they hear of it and believe it
	inline constexpr double AskAgainHours=192.;   // sent away: eight days
	inline constexpr float  RefusedTrust=-10.f;
	inline constexpr float  AskTrust=-20.f;       // enemies do not ask
	inline constexpr float  HomeMood=40.f;        // nobody goes back to a miserable camp
	inline constexpr float  BackMorale=55.f, BackCampMorale=4.f;

	// The colony as they hear about it.
	struct FHome
	{
		int Crew=0;
		float Mood=50.f;          // of all of them together
		float FoodDays=0.f;
		int Hurt=0, Worn=0, NoBed=0, Running=0;   // people with that trouble
		float Disorder=0.f;       // of 100
		int Astray=0;             // people who cannot stand behind the camp
		float WaterDays=9.f;
	};
	constexpr bool PutRight(std::uint8_t Cause,const FHome& Home)
	{
		if (Home.Crew<1 || Home.Mood<HomeMood) return false;
		switch (Cause)
		{
		case QRMorale::Hungry:   return Home.FoodDays>=2.f;
		case QRMorale::Hurt:     return Home.Hurt*4<=Home.Crew;
		case QRMorale::Worn:     return Home.Worn*4<=Home.Crew;
		case QRMorale::NoBed:    return Home.NoBed==0;
		case QRMorale::Disorder: return Home.Disorder<20.f;
		case QRMorale::Raids:    return Home.Running==0;
		case QRMorale::Thirsty:  return Home.WaterDays>=2.f;
		case QRMorale::Beliefs:  return Home.Astray*4<=Home.Crew;
		default:                 return Home.Mood>=50.f;
		}
	}
	// One look from their side. RightHours counts how long it has been well at home.
	inline bool WantsHome(float& RightHours,bool bRight,float Hours,double HoursGone,double HoursToAsk,float Trust)
	{
		RightHours=bRight ? RightHours+Hours : 0.f;
		return RightHours>=RightLeastHours && HoursGone>=AwayLeastHours && HoursToAsk<=0. && Trust>=AskTrust;
	}

	// ── The end of a colony, and a new beginning ─────────────────

	inline constexpr int ColonyLeast=3;           // fewer than this were never a colony
	inline constexpr float EmptyLeastHours=24.f;  // nobody for a whole day: it is over
	inline constexpr float ComeHours=72.f;        // three days later somebody comes by
	inline constexpr float ComeAgainHours=120.f;  // turned away or killed: five days until the next
	inline constexpr float MoveInHours=12.f;      // nobody answers them: they move in
	inline constexpr float MostHours=2.f;         // one look never counts for more: a jump of the clock ends nothing

	struct FLife
	{
		int Most=0;               // most people at once, the player not counted
		float Empty=0.f;          // hours without anybody
		bool bOver=false;
		int EndDay=0;             // 0 = it never ended
		int Ends=0;
		float Lonely=0.f;         // hours since the end, towards somebody coming
	};
	enum class Turn : std::uint8_t { Nothing, LastGone, Ends, SomebodyComes, BeginsAgain };

	// bWaiting: people stand at the edge of the camp or are on their way to it.
	inline Turn Live(FLife& Life,int Crew,int Day,float Hours,bool bWaiting)
	{
		Hours=std::clamp(Hours,0.f,MostHours);
		if (Crew>0)
		{
			const bool bAgain=Life.bOver;
			Life.bOver=false;
			Life.Empty=Life.Lonely=0.f;
			Life.Most=bAgain ? Crew : std::max(Life.Most,Crew);
			return bAgain ? Turn::BeginsAgain : Turn::Nothing;
		}
		if (bWaiting || Hours<=0.f) return Turn::Nothing;
		if (Life.bOver)
		{
			Life.Lonely+=Hours;
			if (Life.Lonely<ComeHours) return Turn::Nothing;
			Life.Lonely=ComeHours-ComeAgainHours;
			return Turn::SomebodyComes;
		}
		if (Life.Most<ColonyLeast) return Turn::Nothing;
		const bool bFirst=Life.Empty<=0.f;
		Life.Empty+=Hours;
		if (Life.Empty<EmptyLeastHours) return bFirst ? Turn::LastGone : Turn::Nothing;
		Life.bOver=true;
		Life.EndDay=std::max(Day,1);
		++Life.Ends;
		Life.Lonely=0.f;
		return Turn::Ends;
	}

	// ── What remains: the page ───────────────────────────────────

	inline std::string List(const std::vector<std::string>& Names,size_t Most=8)
	{
		std::string Out;
		const size_t Shown=std::min(Names.size(),Most);
		for (size_t I=0; I<Shown; ++I)
			Out+=(I==0 ? "" : I+1==Shown && Shown==Names.size() ? " and " : ", ")+Names[I];
		if (Names.size()>Shown) Out+=" and "+std::to_string(Names.size()-Shown)+" more";
		return Out;
	}
	inline std::string Count(int N,const char* One,const char* Many) { return std::to_string(N)+" "+(N==1 ? One : Many); }

	struct FRemains
	{
		int Day=1, Most=0, Ends=1;
		std::vector<std::string> Dead, Gone;      // names; Gone = left one by one or together
		int GoneMore=0;                           // left, and nobody knows the names any more
		struct FCamp { std::string Name; std::uint8_t Cause=0; bool bStands=false; bool bEnemies=false; };
		std::vector<FCamp> Camps;                 // made by our own people
		int Walls=0, Beds=0, Benches=0, Fields=0; // what still stands
		float Meals=0.f;                          // person-days in the stores
		int Relays=0, Projects=0, Species=0, Places=0;
		std::string Friends;                      // the camp that trusted them most, empty = none
	};

	// Plain sentences, one per line. A line with nothing to say is left out.
	inline std::vector<std::string> Remains(const FRemains& Was)
	{
		std::vector<std::string> Out;
		Out.push_back((Was.Ends>1 ? "On day " : "The colony lasted until day ")+std::to_string(std::max(Was.Day,1))+
			(Was.Ends>1 ? " the camp was empty again. " : ". ")+"At its best "+
			Count(std::max(Was.Most,1),"person","people")+" lived here.");
		const int Left=int(Was.Gone.size())+Was.GoneMore, Died=int(Was.Dead.size());
		if (Died>0) Out.push_back((Died==1 ? "One died here: " : std::to_string(Died)+" died here: ")+List(Was.Dead,12)+".");
		if (Left>0 && !Was.Gone.empty())
			Out.push_back((Left==1 ? "One left: " : std::to_string(Left)+" left: ")+List(Was.Gone,12)+
				(Was.GoneMore>0 ? ", and some before anybody kept a list" : "")+".");
		else if (Left>0) Out.push_back(Count(Left,"person","people")+" left.");
		for (const FRemains::FCamp& Camp : Was.Camps)
			Out.push_back(!Camp.bStands ? "Some of those who left made a camp of their own, "+Camp.Name+". Nobody lives there any more."
				: Camp.bEnemies ? "Some of those who left live in "+Camp.Name+". They want nothing to do with this place."
				: "Some of those who left live in "+Camp.Name+". They still speak of this place.");
		std::string Stands;
		const auto Add=[&Stands](int N,const char* One,const char* Many)
		{
			if (N<=0) return;
			Stands+=(Stands.empty() ? "" : ", ")+Count(N,One,Many);
		};
		Add(Was.Walls,"piece of wall, floor and roof","pieces of wall, floor and roof");
		Add(Was.Beds,"bed","beds");
		Add(Was.Benches,"workbench","workbenches");
		Add(Was.Fields,"field","fields");
		Out.push_back(Stands.empty() ? "Nothing that was built here still stands." : "What still stands: "+Stands+".");
		Out.push_back(Was.Meals<1.f ? "The stores are empty."
			: "The stores would feed one person for "+Count(int(Was.Meals),"more day","more days")+".");
		if (Was.Relays>0) Out.push_back("Out there "+Count(Was.Relays,"relay still answers","relays still answer")+" from the old sites.");
		if (Was.Projects+Was.Species+Was.Places>0)
			Out.push_back("What they learned is written down: "+Count(Was.Projects,"piece","pieces")+" of research, "+
				Count(Was.Species,"living thing","living things")+", "+Count(Was.Places,"place","places")+".");
		if (!Was.Friends.empty()) Out.push_back(Was.Friends+" asked after them for a while.");
		Out.push_back(Died>Left ? "More of them died than left." : Left>Died ? "More of them left than died."
			: "Nobody can say what ended it.");
		return Out;
	}
	// The line under it when somebody lives here again.
	inline std::string FireAgain(int Day,const std::vector<std::string>& Names)
	{
		return "On day "+std::to_string(std::max(Day,1))+" "+(Names.empty() ? std::string("somebody") : List(Names,4))+" lit the fire again.";
	}
	constexpr const char* PageFooter(bool bOver)
	{
		return bOver ? "You are still here. Take somebody in, and it can begin again. If nobody lives here, somebody may come by in time."
			: "The camp goes on.";
	}
}
