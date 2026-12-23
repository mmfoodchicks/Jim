// g++ -std=c++20 -Wall -Wextra -Wshadow Tools/Tests/contract_rules.cpp -o /tmp/contract_rules && /tmp/contract_rules
// The 24 contracts of the other camps: every row of the design sheet is there
// under its name, words, goals, prices and effects parse, what a camp pays
// with lies on a shelf of its kind, everybody has at least two ways out, and
// the numbers behind trust, people and shares hold.
#include "../../Source/QuietRiftEnigma/Private/QRMissionTaskRules.h"
#include "../../Source/QuietRiftEnigma/Public/QRTradeRules.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <set>
#include <string>
#include <vector>

#define CHECK(X) do { if (!(X)) { std::printf("FAILED line %d: %s\n",__LINE__,#X); return 1; } } while (0)

static std::ifstream Open(const std::string& Name)
{
	for (const char* Base : { "", "../../", "QuietRiftEnigma/" })
	{
		std::ifstream In(Base+Name);
		if (In) return In;
	}
	std::printf("no %s\n",Name.c_str());
	std::exit(1);
}

static std::vector<std::string> Row(const std::string& Line)
{
	std::vector<std::string> Out(1);
	bool bIn=false;
	for (const char C : Line)
	{
		if (C=='"') bIn=!bIn;
		else if (C==',' && !bIn) Out.emplace_back();
		else if (C!='\r') Out.back()+=C;
	}
	return Out;
}

static std::set<std::string> Items, Nodes;

static bool HasItem(std::string_view Patterns)
{
	while (true)
	{
		const size_t Cut=Patterns.find(',');
		bool bFound=false;
		for (const auto& Id : Items) bFound|=QRDirective::Match(Patterns.substr(0,Cut),Id);
		if (!bFound) { std::printf("no item %.*s\n",int(Patterns.size()),Patterns.data()); return false; }
		if (Cut==std::string_view::npos) return true;
		Patterns.remove_prefix(Cut+1);
	}
}

static bool Readable(std::string_view Text)
{
	for (size_t At=0; At<Text.size(); ++At)
	{
		if (static_cast<unsigned char>(Text[At])>126) return false;
		if (Text[At]!='{') continue;
		const size_t End=Text.find('}',At);
		bool bKnown=false;
		for (const auto Name : QRContract::Names) bKnown|=End!=std::string_view::npos && Name==Text.substr(At+1,End-At-1);
		if (!bKnown) { std::printf("unknown name in: %.*s\n",int(Text.size()),Text.data()); return false; }
	}
	return true;
}

// A shelf of this kind of people can hold something of it.
static bool OnTheirShelf(QRContract::Side With, std::string_view Ids)
{
	using QRContract::Side;
	using QRCamp::Kind;
	std::vector<Kind> Kinds;
	if (With==Side::Commonwealth) Kinds={ Kind::Commonwealth };
	else if (With==Side::Science) Kinds={ Kind::Science };
	else if (With==Side::Engineers) Kinds={ Kind::Engineers };
	else if (With==Side::Scavengers) Kinds={ Kind::Scavengers };
	else if (With==Side::Wary) Kinds={ Kind::Commonwealth, Kind::Science };
	if (Kinds.empty()) return false;
	for (const Kind Each : Kinds)
	{
		bool bHas=false;
		for (const QRTrade::Good& G : QRTrade::Goods) bHas|=G.Who==Each && QRDirective::Match(Ids,G.Id);
		if (!bHas) { std::printf("nothing like %.*s on that shelf\n",int(Ids.size()),Ids.data()); return false; }
	}
	return true;
}

static bool GoalFits(const QRQuest::Quest& Q, const char* Text, const QRQuest::Prop& Things)
{
	if (!*Text) return true;
	const auto List=QRDirective::ParseList(Text," and ",true);
	if (!List.Usable()) { std::printf("goal: %s\n",Text); return false; }
	bool bUsed=false;
	for (int I=0; I<List.Num; ++I)
	{
		const std::string_view Name(List.Items[I].Measure);
		if (!QRDirective::Known(Name) && !QRDirective::OfErrand(Name)) { std::printf("measure: %s\n",List.Items[I].Measure); return false; }
		if (QRDirective::IsEvent(Name)) return false;
		if (Name=="Used") { bUsed=true; if (List.Items[I].Value!=Things.Count) return false; }
		// Somebody has to be there to be told.
		if (Name=="Back" && Q.Holder!=QRQuest::Voice::Gate && Q.Holder!=QRQuest::Voice::Subject) return false;
	}
	return bUsed==(Things.Count>0);
}

static bool Lawful(const QRContract::Case& C, const char* Effects)
{
	using QRContract::Side;
	bool bFine=true;
	const bool bAll=QRQuest::EachEffect(Effects,[&](const QRQuest::Effect& E)
	{
		const auto Word=QRQuest::WordOf(E);
		const std::string_view Param(E.Param);
		// Goods only from where they are: their shelf, their stock, the ground.
		if (Word=="Yield") bFine=false;
		if (Word=="Pay") bFine=bFine && E.Value>0 && OnTheirShelf(C.With,Param);
		if (Word=="Arms") bFine=bFine && C.With==Side::Concordat;
		if (Word=="Haul" || Word=="Crew") bFine=bFine && C.With==Side::Scavengers && E.Value>0 && E.Value<=100;
		if (Word=="Pact") bFine=bFine && QRContract::PactOf(Param)!=QRContract::Pact::None && C.Rule.Holder==QRQuest::Voice::Gate;
		if (Word=="Compass") bFine=bFine && QRQuest::AxisOf(Param)>=0;
		if (Word=="Heard")
		{
			bool bKind=false;
			for (const char* Name : { "Commonwealth","Science","Engineers","Scavengers","Splinter","Concordat" }) bKind|=Param==Name;
			bFine=bFine && bKind;
		}
		if (Word=="Join" || Word=="Part") bFine=bFine && (QRQuest::HasStranger(C.Rule) || QRContract::HasWalker(C.Rule));
	});
	if (!bAll || !bFine) std::printf("%s, effects: %s\n",C.Rule.Id,Effects);
	return bAll && bFine;
}

int main()
{
	using namespace QRContract;
	{
		std::ifstream In=Open("Content/QuietRift/Data/DT_ItemStats.csv");
		std::string Line;
		std::getline(In,Line);
		while (std::getline(In,Line)) if (!Line.empty()) Items.insert(Row(Line)[0]);
		CHECK(Items.size()>400);
		std::ifstream Tech=Open("Content/QuietRift/Data/DT_TechNodes.csv");
		while (std::getline(Tech,Line)) if (!Line.empty()) Nodes.insert(Row(Line)[0]);
		CHECK(Nodes.size()>30);
	}

	// The sheet, row by row: same ids, same names, same people.
	{
		static const char* const Folk[int(Side::Count)]={ "Commonwealth","Security Junta","Science","Engineer","Scavenger","Isolationist","Raider","Remnant" };
		std::ifstream In=Open("Content/QuietRift/Data/DT_MissionsFactionContracts.csv");
		std::string Line;
		int Rows=0;
		while (std::getline(In,Line))
		{
			if (Line.rfind("FQ_",0)!=0) continue;
			const auto Cells=Row(Line);
			CHECK(Cells.size()>=4 && Rows<Count);
			const Case& Mine=Table[Rows];
			if (Cells[0]!=Mine.Rule.Id || Cells[2]!=Mine.Rule.Name) std::printf("%s %s\n",Cells[0].c_str(),Cells[2].c_str());
			CHECK(Cells[0]==Mine.Rule.Id);
			CHECK(Cells[2]==Mine.Rule.Name);
			CHECK(int(Mine.With)==Rows/3);
			CHECK(Cells[1].find(Folk[Rows/3])!=std::string::npos);
			++Rows;
		}
		CHECK(Rows==24 && Count==24);
	}

	int Run=0;
	std::set<std::string> Titles;
	for (int I=0; I<QRTask::RowCount; ++I) CHECK(QRTask::RowOf(QRTask::RowAt(I)->Id)==I);
	CHECK(QRTask::RowAt(QRTask::RowCount)==nullptr);
	for (const Case& C : Table)
	{
		const QRQuest::Quest& Q=C.Rule;
		std::printf("%s",QRQuest::Ready(Q) ? "" : (std::string(Q.Id)+" stays out: "+Q.Missing+"\n").c_str());
		Run+=QRQuest::Ready(Q);
		CHECK(Titles.insert(Q.Name).second);
		CHECK(Is(Q) && !QRTask::IsTask(Q) && !QRTask::IsTask(QRTask::RowOf(Q.Id)));
		// What the sheet has to say: what, until when, and what if not.
		CHECK(*Q.Ask && *Q.Lapsed && *Q.LapsedEffects && Q.Hours>=12.f && std::string_view(C.IfNot).rfind("If ",0)==0);
		CHECK(*Q.Word || QRQuest::HasStranger(Q));
		CHECK(Q.WayCount>=2 && Q.WayCount<=4);
		for (const char* Text : { Q.Word,Q.Goal,Q.Line,Q.Ask,Q.Lapsed,C.IfNot })
			if (Text!=Q.Goal && !Readable(Text)) { std::printf("%s: %s\n",Q.Id,Text); return 1; }
		CHECK(!*Q.Needs || QRDirective::ParseList(Q.Needs," and ",false).Usable());
		if (!GoalFits(Q,Q.Goal,*Q.Goal && !QRQuest::Mentions(Q.Goal,"Used") ? QRQuest::Prop{} : Q.Things)) { std::printf("%s\n",Q.Id); return 1; }
		CHECK(Q.Holder!=QRQuest::Voice::Thing || Q.Things.Count==1);
		CHECK(Lawful(C,Q.LapsedEffects));
		// Whoever has no gate comes to us or is spoken of here.
		const bool bGate=C.With!=Side::Concordat && C.With!=Side::Splinter && C.With!=Side::Touched;
		CHECK(bGate==(Q.Holder==QRQuest::Voice::Gate));
		CHECK(Q.Holder==QRQuest::Voice::Camp || Q.Holder==QRQuest::Voice::Thing || !QRQuest::Mentions(Q.Ask,"{Who}"));
		int Free=0;
		for (int W=0; W<Q.WayCount; ++W)
		{
			const QRQuest::Way& Way=Q.Ways[W];
			if (!*Way.Label || !*Way.Price || !*Way.Effects || !*Way.End || (*Way.Goal!=0)!=(*Way.Line!=0)) { std::printf("%s way %d\n",Q.Id,W); return 1; }
			for (const char* Text : { Way.Label,Way.Price,Way.Line,Way.End,Way.AltEnd,Way.OnlyWhy })
				if (!Readable(Text)) { std::printf("%s way %d\n",Q.Id,W); return 1; }
			if (!GoalFits(Q,Way.Goal,Way.Things)) { std::printf("%s way %d\n",Q.Id,W); return 1; }
			CHECK(Lawful(C,Way.Effects) && Lawful(C,Way.AltEffects));
			CHECK((Way.Chance>0)==(*Way.AltEnd!=0) && (Way.Chance>0)==(*Way.AltEffects!=0));
			CHECK((*Way.Only!=0)==(*Way.OnlyWhy!=0));
			CHECK(!*Way.Only || QRDirective::ParseList(Way.Only," and ",false).Usable());
			CHECK(!*Way.Bring || EndsWithThem(Way));
			for (const char* Cost : { Way.Cost,Way.Bring })
			{
				if (!*Cost) continue;
				char Full[96];
				CHECK(QRTask::Put(Full,Cost,"FOD_RATION_BAR",SamplePieces));
				const auto Price=QRQuest::ReadCost(Full);
				CHECK(Price.Count>0 && HasItem(Price.Ids));
			}
			for (int N=0; N<Way.Things.Count; ++N)
				if (const auto L=QRQuest::LoadOf(Way.Things,N); !L.Id.empty()) CHECK(HasItem(L.Id) && L.Count>0);
			// The words that ask for goods name the right number.
			const auto Price=QRQuest::ReadCost(*Way.Cost ? Way.Cost : Way.Bring);
			if (Price.Count>1) CHECK(QRQuest::Mentions(Way.Price,std::to_string(Price.Count)));
			// They pay, and the sheet says so; {For} is what it was.
			bool bPays=false;
			QRQuest::EachEffect(Way.Effects,[&](const QRQuest::Effect& E)
				{ const auto Word=QRQuest::WordOf(E); bPays|=Word=="Pay" || Word=="Arms" || Word=="Crew"; });
			CHECK(bPays==QRQuest::Mentions(Way.End,"{For}"));
			if (*Way.Only && std::string_view(Way.Only).find("Tech:")!=std::string_view::npos)
			{
				const auto List=QRDirective::ParseList(Way.Only," and ",false);
				CHECK(Nodes.count(List.Items[0].Param)==1);
			}
			Free+=!*Way.Cost && !*Way.Only;
			// Whoever joins us or is seen off at the end has to be there still.
			if (*Way.Goal && QRQuest::HasStranger(Q)) CHECK(Stays(Way) || !QRQuest::Mentions(Way.Effects,"Join"));
			CHECK(!Escorts(Way) || Travels(Way));
		}
		CHECK(Free>=1);     // nobody is stuck with a sheet that asks for goods only
	}
	CHECK(Run==24);

	// Who waits out there, who stands at the fence.
	CHECK(HasWalker(*QRTask::RowAt(QRTask::RowOf("FQ_002"))) && HasWalker(*QRTask::RowAt(QRTask::RowOf("FQ_010"))));
	CHECK(!HasWalker(*QRTask::RowAt(QRTask::RowOf("FQ_004"))) && !HasWalker(*QRTask::RowAt(QRTask::RowOf("SQ_MORAL_002"))));
	CHECK(QRTask::OutThere(*QRTask::RowAt(QRTask::RowOf("FQ_002"))) && !QRTask::OutThere(*QRTask::RowAt(QRTask::RowOf("FQ_019"))));
	CHECK(QRTask::Rumoured(*QRTask::RowAt(QRTask::RowOf("FQ_013"))) && !QRTask::Rumoured(*QRTask::RowAt(QRTask::RowOf("FQ_001"))));

	// Pace.
	CHECK(!MayBegin(0,FirstAfterHours-1.f,99.f) && MayBegin(1,FirstAfterHours,GapHours) && !MayBegin(MaxOpen,500.,99.f) && !MayBegin(0,500.,1.f));
	CHECK(!CampRested(12.f) && CampRested(CampRestHours));

	// Time for the way there on top of the work, and never without end.
	CHECK(TravelHours(4000.)==20.f && TravelHours(0.)==0.f && TravelHours(1e6)==MostTravelHours);
	// Whoever is taken to a camp gets there at a jog, 6 km away and all.
	int Brought=0;
	for (int I=0; I<QRTask::RowCount; ++I)
	{
		const QRQuest::Quest& Q=*QRTask::RowAt(I);
		for (int J=0; J<Q.WayCount; ++J)
		{
			if (!TakesThere(Q.Ways[J])) continue;
			++Brought;
			CHECK(6000./((QRQuest::LimitOf(Q)+TravelHours(6000.))*50.)<=FollowMps);
		}
	}
	CHECK(Brought>=3);
	CHECK(PieceOf("AMO_RIFLE")==5 && PieceOf("MED_BANDAGE")==1);
	CHECK(PactOf("Bell")==Pact::Bell && PactOf("None")==Pact::None && PactOf("Nothing")==Pact::None);
	CHECK(!IsDark(.3f) && IsDark(.75f) && !IsDark(.5f));

	// People and soldiers.
	CHECK(PeopleAfter(20,-2,0,40)==18 && PeopleAfter(5,-3,0,40)==LeastPeople && PeopleAfter(3,-2,0,40)==3 && PeopleAfter(20,-9,15,40)==15 && PeopleAfter(39,4,0,40)==40);
	CHECK(SoldiersAfter(8,3,20,0)==5 && SoldiersAfter(2,3,20,0)==0 && SoldiersAfter(8,-3,10,0)==10 && SoldiersAfter(4,-3,12,6)==6);
	CHECK(RoundsFrom(80.f,8.f,30)==30 && RoundsFrom(8.f,8.f,30)==10 && RoundsFrom(0.f,8.f,30)==0);
	CHECK(CostOf(30,8.f)==24.f);

	// Half of a pile of one goes to one of the two, and nothing gets lost.
	for (int Pile=1; Pile<12; ++Pile)
		for (int Percent : { 50,60,75,100 })
			for (int I=0; I<2; ++I) { const int Mine=ShareOf(Pile,Percent,I); CHECK(Mine>=0 && Mine<=Pile); }
	CHECK(ShareOf(1,50,0)==1 && ShareOf(1,50,1)==0 && ShareOf(4,50,1)==2 && ShareOf(7,100,1)==7);

	std::printf("contract rules ok: %d of 24 run\n",Run);
	return 0;
}
