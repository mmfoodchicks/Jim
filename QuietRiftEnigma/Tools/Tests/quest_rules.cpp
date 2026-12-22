// g++ -std=c++20 -Wall -Wextra -Wshadow Tools/Tests/quest_rules.cpp -o /tmp/quest_rules && /tmp/quest_rules
// The side quests: every row of the design sheet is in the table, the words
// and clauses parse, and every hard choice has a price on every side.
#include "../../Source/QuietRiftEnigma/Private/QRMissionQuestRules.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#define CHECK(X) do { if (!(X)) { std::printf("FAILED line %d: %s\n",__LINE__,#X); std::exit(1); } } while (0)

static std::ifstream Data(const std::string& Name)
{
	for (const char* Base : { "Content/QuietRift/Data/", "../../Content/QuietRift/Data/", "QuietRiftEnigma/Content/QuietRift/Data/" })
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

// Every {Name} in a text is one the game fills in, and it is plain ASCII.
static bool Readable(std::string_view Text)
{
	for (size_t At=0; At<Text.size(); ++At)
	{
		if (static_cast<unsigned char>(Text[At])>126) return false;
		if (Text[At]!='{') continue;
		const size_t End=Text.find('}',At);
		if (End==std::string_view::npos) return false;
		bool bKnown=false;
		for (const auto Name : QRQuest::Names) bKnown|=Name==Text.substr(At+1,End-At-1);
		if (!bKnown) { std::printf("unknown {%.*s}\n",int(End-At-1),Text.data()+At+1); return false; }
	}
	return true;
}

static bool Things(const QRQuest::Prop& P, std::string_view Goal)
{
	const bool bUsed=Goal.find("Used")!=std::string_view::npos;
	if (P.Count==0) return !bUsed;
	if (!P.Verb[0] || !P.Name[0] || std::string_view(P.Mesh).substr(0,6)!="/Game/" || P.RingM<=0.f || P.Count>31 || P.SizeM<.1f || P.SizeM>5.f) return false;
	// Either everything of a kind holds something or none of it does.
	if (P.Items[0])
		for (int I=0; I<P.Count; ++I)
		{
			const QRQuest::Load L=LoadOf(P,I);
			if (!Items.count(std::string(L.Id)) || L.Count<1 || L.Count>20) return false;
		}
	return LoadOf(P,P.Count).Id.empty();
}

static bool Needed(std::string_view Goal, int Count)
{
	const auto List=QRDirective::ParseList(Goal," and ",true);
	if (!List.bValid) return false;
	for (int I=0; I<List.Num; ++I)
		if (std::string_view(List.Items[I].Measure)=="Used" && List.Items[I].Value>Count) return false;
	return true;
}

int main()
{
	using namespace QRQuest;
	{
		std::ifstream In=Data("DT_ItemStats.csv");
		std::string Line;
		std::getline(In,Line);
		while (std::getline(In,Line)) if (!Line.empty()) Items.insert(Row(Line)[0]);
		CHECK(Items.size()>400);
	}
	// The sheet and the table are the same 25 rows.
	int Sheet=0;
	{
		std::ifstream In=Data("DT_MissionsSideQuests.csv");
		std::string Line;
		while (std::getline(In,Line))
		{
			const auto Cells=Row(Line);
			if (Cells.empty() || Cells[0].rfind("SQ_",0)!=0) continue;
			++Sheet;
			const int At=Find(Cells[0]);
			if (At<0) std::printf("%s is not in the table\n",Cells[0].c_str());
			CHECK(At>=0);
			bool bName=false;
			for (const auto& Cell : Cells) bName|=Cell==Table[At].Name;
			if (!bName) std::printf("%s has another name in the sheet\n",Cells[0].c_str());
			CHECK(bName);
			const std::string Id=Cells[0];
			const Sort Of=Id.find("SURV")!=std::string::npos ? Sort::Person : Id.find("WORLD")!=std::string::npos ? Sort::World :
				Id.find("MORAL")!=std::string::npos ? Sort::Choice : Id.find("FAUNA")!=std::string::npos ? Sort::Animal : Sort::Site;
			CHECK(Table[At].Of==Of);
		}
	}
	CHECK(Sheet==25 && Count==25);

	int Runs=0, Sorts[5]={};
	for (const Quest& Q : Table)
	{
		std::string Where=Q.Id;
		auto Good=[&](bool bOk,const char* What)
		{
			if (!bOk) { std::printf("%s: %s\n",Where.c_str(),What); std::exit(1); }
		};
		Runs+=Ready(Q);
		Sorts[int(Q.Of)]+=Ready(Q);
		Good(QRDirective::ParseList(Q.Needs," and ",false).bValid,"needs");
		const auto Goal=QRDirective::ParseList(Q.Goal," and ",true);
		Good(Goal.bValid,"goal");
		for (const char* Text : { Q.Word, Q.Line, Q.Ask, Q.Lapsed, Q.End }) Good(Readable(Text),"text");
		Good(Q.Word[0]!=0,"no words to begin with");
		Good(Goal.Num==0 || Q.Line[0],"a goal without a line");
		Good(Goal.Num>0 || Q.WayCount>0,"nothing to do");
		Good(Q.Holder==Voice::Thing || Things(Q.Things,Q.Goal),"things of the first step");
		Good(Needed(Q.Goal,Q.Things.Count),"asks for more things than there are");
		Good(EachEffect(Q.Effects,[](const Effect&) {}) && EachEffect(Q.LapsedEffects,[](const Effect&) {}),"effects");
		Good((Q.Hours>0.f)==(Q.Lapsed[0]!=0),"a time limit has an end that is told, and only then");
		// An end that somebody notices, and something that follows from it.
		if (Q.WayCount==0) Good(Q.End[0] && Q.Effects[0],"no end");
		else Good(!Q.End[0] && !Q.Effects[0],"the end belongs to the ways");
		Good(Q.WayCount!=1 && Q.WayCount<=4,"one way is no choice");
		for (int I=0; I<Q.WayCount; ++I)
		{
			const Way& W=Q.Ways[I];
			Where=std::string(Q.Id)+" way "+std::to_string(I+1);
			for (const char* Text : { W.Label, W.Price, W.Line, W.End, W.AltEnd, W.OnlyWhy }) Good(Readable(Text),"text");
			Good(W.Label[0] && W.Price[0],"label and price");
			Good(W.End[0] && W.Effects[0],"an end and an effect");
			Good(QRDirective::ParseList(W.Goal," and ",true).bValid,"goal");
			Good(QRDirective::ParseList(W.Only," and ",false).bValid,"only");
			Good((W.Only[0]!=0)==(W.OnlyWhy[0]!=0),"says why it is shut");
			Good((W.Goal[0]!=0)==(W.Line[0]!=0),"line");
			Good(Things(W.Things,W.Goal) && Needed(W.Goal,W.Things.Count),"things");
			Good(EachEffect(W.Effects,[](const Effect&) {}) && EachEffect(W.AltEffects,[](const Effect&) {}),"effects");
			Good((W.AltEnd[0]!=0)==(W.AltEffects[0]!=0) && (W.Chance==0 || W.AltEnd[0]),"the other end");
			if (W.Cost[0])
			{
				const Price P=ReadCost(W.Cost);
				Good(P.Count>0 && HasItem(P.Ids),"cost");
			}
			auto Checked=[&](const Effect& E)
			{
				const std::string_view Word=WordOf(E);
				if (Word=="Compass") Good(AxisOf(E.Param)>=0,"axis");
				if (Word=="Yield") Good(Items.count(E.Param)>0,"yield");
			};
			EachEffect(W.Effects,Checked);
			EachEffect(W.AltEffects,Checked);
		}
		// At least one answer is always open: no way out of a sheet with only shut doors.
		bool bOpen=Q.WayCount==0;
		for (int I=0; I<Q.WayCount; ++I) bOpen|=!Q.Ways[I].Only[0] && !Q.Ways[I].Cost[0];
		Where=Q.Id;
		Good(bOpen,"needs one way that is always open");
		// The five hard ones: every side costs something people feel, and each
		// says something about who we are.
		if (Q.Of==Sort::Choice)
		{
			Good(Q.WayCount>=3,"a real choice");
			std::set<std::string> Stands;
			for (int I=0; I<Q.WayCount; ++I)
				EachEffect(Q.Ways[I].Effects,[&Stands](const Effect& E) { if (WordOf(E)=="Compass") Stands.insert(E.Param); });
			Good(Stands.size()>=2,"the ways stand for different things");
		}
	}
	std::printf("%d of %d side quests run\n",Runs,Count);
	CHECK(Runs>=24);
	for (const int N : Sorts) CHECK(N>=2);

	// Effects and prices read right.
	{
		const Effect A=ReadEffect(" Compass Compassion 2 ");
		CHECK(WordOf(A)=="Compass" && std::string_view(A.Param)=="Compassion" && A.Value==2);
		CHECK(ReadEffect("Morale -4").Value==-4 && ReadEffect("Calm").Word>=0);
		CHECK(ReadEffect("Morale").Word<0 && ReadEffect("Calm 2").Word<0 && ReadEffect("Gold 5").Word<0 && ReadEffect("").Word<0);
		CHECK(!EachEffect("Morale 1; Gold 2",[](const Effect&) {}));
		CHECK(ReadCost("FOD_*=6").Count==6 && ReadCost("FOD_*=6").Ids=="FOD_*" && ReadCost("FOD_*").Count==0);
		CHECK(!ReadCost("FOD_*=6").bKept && ReadCost("?TOL_LIGHTER=1").bKept && ReadCost("?TOL_LIGHTER=1").Ids=="TOL_LIGHTER");
		// What can wait leaves the last place and the first hours to what happens.
		CHECK(Presses(From::Event,2,GapHours) && Presses(From::Place,0,GapHours) && !Presses(From::Person,0,GapHours));
		CHECK(Presses(From::Person,1,2.f*GapHours) && !Presses(From::Person,2,99.f));
		int Strangers=0;
		for (const Quest& Q : Table) Strangers+=HasStranger(Q);
		CHECK(Strangers==2);
		CHECK(PlaceKey("SQ_POI_003",1,2)!=PlaceKey("SQ_POI_003",2,1) && PlaceKey("SQ_POI_003",1,2)!=PlaceKey("SQ_POI_004",1,2));
		CHECK(Mentions("{Camp} sent word","{Camp}") && !Mentions("","{Camp}") && !Mentions(nullptr,"{Camp}"));
	}
	// Three at once, a pause between two, and never the same sort twice running.
	CHECK(MayBegin(2,GapHours) && !MayBegin(3,100.f) && !MayBegin(0,GapHours-1.f));
	for (const Quest& Q : Table) CHECK(!Allowed(Q,int(Q.Of)) && Allowed(Q,(int(Q.Of)+1)%5)==Ready(Q) && Allowed(Q,-1)==Ready(Q));
	{
		const Quest& Once=Table[Find("SQ_SURV_002")];
		const Quest& Again=Table[Find("SQ_SURV_004")];
		CHECK(Rested(Once,0,0.f) && !Rested(Once,1,9999.f));
		CHECK(!Rested(Again,1,Again.RestDays*24.f-1.f) && Rested(Again,1,Again.RestDays*24.f));
	}
	// Leaving things out: a place in front of somebody comes before an old story.
	CHECK(Rank(Table[Find("SQ_POI_002")],0,0u)>Rank(Table[Find("SQ_SURV_001")],0,29u));
	CHECK(Turns(Table[Find("SQ_SURV_003")].Ways[2],149u) && !Turns(Table[Find("SQ_SURV_003")].Ways[2],150u));
	CHECK(!Turns(Table[0].Ways[0],0u));
	CHECK(IsEvening(.6f) && !IsEvening(.4f) && !IsEvening(.9f));
	// The compass: every axis moves somebody, and no camp is on both sides of a deed.
	for (int A=0; A<8; ++A)
	{
		int Moved=0;
		for (int F=0; F<6; ++F) Moved+=Pull(Axis(A),Folk(F))!=0;
		CHECK(Moved>0);
	}
	CHECK(Pull(Axis::Compassion,Folk::Commonwealth)==1 && Pull(Axis::Extraction,Folk::Commonwealth)==-1);
	std::puts("quest rules: ok");
	return 0;
}
