// g++ -std=c++20 -Wall -Wextra -Wshadow Tools/Tests/task_rules.cpp -o /tmp/task_rules && /tmp/task_rules
// The repeatable missions: every kind of the design sheet has a row, words,
// goals, prices and effects parse, nobody is paid with goods, and the pace
// lets what is urgent through.
#include "../../Source/QuietRiftEnigma/Private/QRMissionTaskRules.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <set>
#include <string>
#include <vector>

#define CHECK(X) do { if (!(X)) { std::printf("FAILED line %d: %s\n",__LINE__,#X); std::exit(1); } } while (0)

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

static std::set<std::string> Items;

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
		for (const auto Name : QRTask::Names) bKnown|=End!=std::string_view::npos && Name==Text.substr(At+1,End-At-1);
		if (!bKnown) { std::printf("unknown name in: %.*s\n",int(Text.size()),Text.data()); return false; }
	}
	return true;
}

// The goal with something in place of its names: what the game reads.
static QRDirective::List Goal(const char* Text)
{
	static char Full[192];
	if (!QRTask::Put(Full,Text,"TN_SOMETHING_LONG_ENOUGH_T2",12)) return {};
	return QRDirective::ParseList(Full," and ",true);
}

static bool GoalFits(const char* Text, const QRQuest::Prop& Things)
{
	if (!*Text) return true;
	const auto List=Goal(Text);
	if (!List.Usable()) { std::printf("goal: %s\n",Text); return false; }
	bool bUsed=false;
	for (int I=0; I<List.Num; ++I)
	{
		const std::string_view Name(List.Items[I].Measure);
		if (!QRDirective::Known(Name) && !QRDirective::OfErrand(Name)) { std::printf("measure: %s\n",List.Items[I].Measure); return false; }
		if (QRDirective::IsEvent(Name)) return false;      // the board of the leader counts those, errands do not
		if (Name=="Used") { bUsed=true; if (List.Items[I].Value>Things.Count) return false; }
	}
	return bUsed==(Things.Count>0);
}

// Everything but the pulled-apart remains a way leaves behind: nobody is paid with goods.
static bool Lawful(const char* Effects)
{
	bool bGoods=false;
	const bool bAll=QRQuest::EachEffect(Effects,[&](const QRQuest::Effect& E) { bGoods|=QRQuest::WordOf(E)=="Yield" || QRQuest::WordOf(E)=="Wake"; });
	if (!bAll) std::printf("effects: %s\n",Effects);
	return bAll && !bGoods;
}

int main()
{
	using namespace QRTask;
	{
		std::ifstream In=Open("Content/QuietRift/Data/DT_ItemStats.csv");
		std::string Line;
		std::getline(In,Line);
		while (std::getline(In,Line)) if (!Line.empty()) Items.insert(Row(Line)[0]);
		CHECK(Items.size()>400);
	}
	// The sheet's kinds are ours, and each of them can come.
	{
		std::ifstream In=Open("Content/QuietRift/Data/DT_ProceduralMissionTemplates.csv");
		std::string Line;
		int Sheet=0;
		while (std::getline(In,Line))
		{
			const auto Cells=Row(Line);
			if (Cells.empty() || Cells[0].rfind("PT_",0)!=0) continue;
			++Sheet;
			const int Kind=KindOf(Cells[0]);
			CHECK(Kind>=0 && Kinds[Kind]==Cells[0]);
			int Rows=0;
			for (const Case& C : Table) Rows+=KindOf(C.Rule.Id)==Kind;
			if (!Rows) std::printf("nothing of the kind %s\n",Cells[0].c_str());
			CHECK(Rows>0);
		}
		CHECK(Sheet==KindCount && KindCount==12);
	}
	std::set<std::string> Roles;
	{
		std::ifstream In=Open("Source/QRCore/Public/QRTypes.h");
		std::string Line;
		bool bIn=false;
		while (std::getline(In,Line))
		{
			if (Line.find("enum class EQRNPCRole")!=std::string::npos) bIn=true;
			else if (bIn && Line.find("};")!=std::string::npos) break;
			else if (bIn && Line.find("UMETA")!=std::string::npos)
			{
				const size_t From=Line.find_first_not_of(" \t");
				Roles.insert(Line.substr(From,Line.find_first_of(" \t,",From)-From));
			}
		}
		CHECK(Roles.count("Guard") && Roles.count("Unassigned"));
	}

	std::set<std::string> Seen;
	bool bUrgent=false;
	for (int I=0; I<Count; ++I)
	{
		const Case& C=Table[I];
		const QRQuest::Quest& Q=C.Rule;
		const std::string Id(Q.Id);
		if (std::getenv("SHOW")) std::printf("%s  \"%s\"  %d\n",Q.Id,Q.Name,C.Weight);
		CHECK(Seen.insert(Id).second && KindOf(Id)>=0 && Id.size()>Kinds[KindOf(Id)].size());
		CHECK(QRQuest::Ready(Q) && RowOf(Id)==QRQuest::Count+I && RowAt(RowOf(Id))==&Q && IsTask(RowOf(Id)) && IsTask(Q));
		if (!Roles.count(C.Role)) std::printf("%s: no role %s\n",Q.Id,C.Role);
		CHECK(Roles.count(C.Role) && C.Weight>=25 && C.Weight<=100);
		bUrgent|=Urgent(C);
		// A row that never ends by itself would hold its slot for good.
		CHECK(Q.Hours>=24.f && Q.Hours<=120.f && Q.RestDays>0.f && *Q.Lapsed);
		for (const char* Text : { Q.Name, Q.Word, Q.Line, Q.Ask, Q.Lapsed, Q.End }) CHECK(Readable(Text));
		CHECK(*Q.Word && std::string_view(Q.Line).size()<120);
		CHECK(GoalFits(Q.Goal,Q.Things) && Lawful(Q.Effects) && Lawful(Q.LapsedEffects));
		const auto Needs=QRDirective::ParseList(Q.Needs," and ",false);
		CHECK(Needs.bValid);
		for (int N=0; N<Needs.Num; ++N) CHECK(QRDirective::Known(Needs.Items[N].Measure));
		CHECK(bool(*Q.Goal)==bool(*Q.Line));
		CHECK((Q.WayCount==0)==bool(*Q.Effects) && (Q.WayCount==0)==bool(*Q.End));
		CHECK(*Q.Goal || Q.WayCount>0);
		CHECK(Q.WayCount==0 || Q.WayCount>=2);
		for (int W=0; W<Q.WayCount; ++W)
		{
			const QRQuest::Way& Way=Q.Ways[W];
			for (const char* Text : { Way.Label, Way.Price, Way.Line, Way.End, Way.OnlyWhy }) CHECK(Readable(Text));
			CHECK(*Way.Label && *Way.Price && *Way.End && *Way.Effects && Way.Chance==0);
			CHECK(bool(*Way.Goal)==bool(*Way.Line) && GoalFits(Way.Goal,Way.Things) && Lawful(Way.Effects));
			CHECK(bool(*Way.Only)==bool(*Way.OnlyWhy));
			if (*Way.Cost)
			{
				const QRQuest::Price P=QRQuest::ReadCost(Way.Cost);
				CHECK(P.Count>0 && HasItem(P.Ids));
			}
		}
		// The place is only told roughly where the text says where it lies.
		if (Rumoured(Q)) CHECK(QRQuest::Mentions(Q.Word,"{Dir}"));
	}
	CHECK(bUrgent);
	CHECK(RowCount<255);                       // a thing out there keeps its row in a byte
	CHECK(!RowAt(-1) && !RowAt(RowCount) && RowOf("SQ_SURV_001")>=0 && !IsTask(RowOf("SQ_SURV_001")) && RowOf("PT_NOTHING")==-1);
	CHECK(KindOf("PT_CLASSIFYING")==-1 && KindOf("PT_BUILD_INFRA")==3 && KindOf("PMT_FETCH_FIBER")==-1);

	// Names into goals.
	{
		char Out[64];
		CHECK(Put(Out,"Level Kept:{Item} >= {N} and Held Days >= 1","Pantry",30) && std::string(Out)=="Level Kept:Pantry >= 30 and Held Days >= 1");
		CHECK(Put(Out,"Peak Ready >= {N}","",0) && std::string(Out)=="Peak Ready >= 0");
		CHECK(!Put(Out,"Peak Tech:{Item} >= 1","",0) && !Put(Out,"Peak {What} >= 1","A",1) && !Put(Out,"Peak {N","A",1));
		char Tiny[8];
		CHECK(!Put(Tiny,"Level Kept:{Item} >= 1","Pantry",1));
	}
	// The one thing that lacks most is asked for; what ran often steps back.
	const Case& Raid=Table[RowOf("PT_DEFEND_RAID")-QRQuest::Count];
	const Case& Study=Table[RowOf("PT_MICRO_RESEARCH_STUDY")-QRQuest::Count];
	CHECK(Score(Raid,1.f,4,0)>Score(Study,1.f,0,9) && Score(Study,0.f,0,9)==0);
	for (const Case& C : Table)
	{
		CHECK(Score(C,1.f,0,0)>=LeastScore);   // every one of them can come when it is bad enough
		CHECK(Score(C,1.f,0,0)>Score(C,.2f,0,0) && Score(C,1.f,1,0)<Score(C,1.f,0,0));
	}
	CHECK(MayBegin(0,GapHours,false) && !MayBegin(MaxOpen,GapHours,false) && !MayBegin(0,1.f,false));
	CHECK(MayBegin(MaxOpen,1.f,true) && !MayBegin(MaxOpen+1,100.f,true) && !MayBegin(0,.2f,true));
	{
		int Days=0;
		for (unsigned Day=1; Day<=90; ++Day) Days+=Smoke(Day,1234u);
		CHECK(!Smoke(1,7u) && !Smoke(2,7u) && Days>15 && Days<45);
	}
	CHECK(Lack(0,4)==1.f && Lack(4,4)==0.f && Lack(9,4)==0.f && Lack(3,0)==0.f && Lack(1,4)>.7f);
	CHECK(KitsFor(1)==2 && KitsFor(40)==6 && LampsFor(2)==2 && BedsFor(3)==2 && ReadyFor(0)==3 && ReadyFor(6)==ReadyMost);
	// What stands on top of the tracker: a raid, a storm, somebody alone out there.
	{
		const auto OnTop=[](const char* Id) { const int Row=QRTask::RowOf(Id); CHECK(Row>=0); return QRTask::Urgent(*QRTask::RowAt(Row)); };
		CHECK(OnTop("PT_DEFEND_RAID") && OnTop("PT_DEFEND_STORM") && OnTop("PT_RESCUE_SURVIVOR"));
		CHECK(!OnTop("PT_BUILD_INFRA_BUNKS") && !QRTask::Urgent(*QRTask::RowAt(0)));
	}
	std::printf("task rules ok: %d rows of %d kinds\n",Count,KindCount);
	return 0;
}
