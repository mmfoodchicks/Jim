// g++ -std=c++17 -Wall -Wextra -Wshadow -ISource/QRItems/Public Tools/Tests/food_rules.cpp -o /tmp/food && /tmp/food   (from QuietRiftEnigma)
#include "../../Source/QRItems/Public/QRFoodRules.h"
#include "../../Source/QRItems/Public/QRCampFood.h"
#include "../../Source/QuietRiftEnigma/Private/QRFoodWords.h"
#include <algorithm>
#include <cassert>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <set>
#include <string>
using namespace QRFood;

int main()
{
	// ── The table ────────────────────────────────────────────────
	std::set<std::string> Foods, Species;
	for (const FSource& S : Sources)
	{
		assert(Foods.insert(std::string(S.Food)).second);
		if (!S.Species.empty()) assert(Species.insert(std::string(S.Species)).second && FindSpecies(S.Species)==&S);
		float Sum=0.f;
		for (float W : S.Weight) { assert(W>=0.f); Sum+=W; }
		assert(std::abs(Sum-1.f)<.011f);
		assert(S.Risk>0.f && S.Risk<=.70f && S.Depth>=0.f && S.Depth<=1.f && S.Servings>0.f && S.Servings<=2.f);
		assert(OriginOf(S.Food)==EOrigin::Alien && FindFood(S.Food)==&S);
	}
	static_assert(FindFood("fod_boar_meat") && FindSpecies("plt_rustcapfungus") && !FindSpecies("") && !FindFood("FOD_MRE"));
	static_assert(RawOf("FOD_TUBER_CRATE")=="FOD_LATTICE_TUBER" && ServingsIn("FOD_TUBER_CRATE")>1.f && ServingsIn("FOD_GRAZER_MEAT_LARGE")==2.f);
	static_assert(OriginOf("FOD_MRE")==EOrigin::Sealed && OriginOf("FOD_CAMP_ROAST")==EOrigin::Dish && OriginOf("FOD_POTATO_EARTH")==EOrigin::EarthCrop);
	static_assert(OriginOf("FOD_JERKY_STRIP")==EOrigin::Dried && OriginOf("FOD_DRIED_SLICES")==EOrigin::Dried);
	static_assert(SourceOr("FOD_MRE").Risk==0.f && SourceOr("FOD_AROMA_POD").Risk==UnlistedRisk && SourceOr("FOD_NEW_MEAT").Body==EBody::Animal);

	// Every food the game has is one of: a source, bulk, sealed, a dish, an
	// Earth crop, or the one herb parcel that takes the general rule.
	std::ifstream Stats("Content/QuietRift/Data/DT_ItemStats.csv");
	if (!Stats.good()) Stats.open("../../Content/QuietRift/Data/DT_ItemStats.csv");   // from Tools/Tests
	assert(Stats.good() && "run from the QuietRiftEnigma folder or Tools/Tests");
	std::string Row;
	int Known=0;
	while (std::getline(Stats,Row))
	{
		const std::string Id=Row.substr(0,Row.find(','));
		if (Id.rfind("FOD_",0)!=0) continue;
		++Known;
		assert(FindFood(Id) || OriginOf(Id)!=EOrigin::Alien || Id=="FOD_AROMA_POD");
	}
	assert(Known>30);

	// ── One world, one answer; another world, another ────────────
	constexpr int Worlds=4000;
	int Fewest=99, Most=0;
	double Average=0.;
	for (int Seed=1; Seed<=Worlds; ++Seed)
	{
		int Bad=0;
		for (const FSource& S : Sources) Bad+=NatureOf(Seed,S).Poison!=EPoison::None;
		Fewest=std::min(Fewest,Bad); Most=std::max(Most,Bad); Average+=Bad;
	}
	Average/=Worlds;
	assert(Average>4.5 && Average<8.5 && Most<=16);
	std::printf("poisonous foods per world: %d to %d, %.1f of %d on average\n",Fewest,Most,Average,int(std::size(Sources)));

	int Hits[Kinds+1][4]={};
	double HeatSum=0., RiskSum=0.;
	for (const FSource& S : Sources)
	{
		int Bad=0, Of[Kinds+1]={}, Tells=0;
		for (int Seed=1; Seed<=Worlds; ++Seed)
		{
			const FNature N=NatureOf(Seed,S), Again=NatureOf(Seed,S);
			assert(N.Poison==Again.Poison && N.Mg==Again.Mg && N.Sign==Again.Sign);
			assert(N.Strength>=0.f && N.Strength<=1.f);
			++Of[int(N.Poison)];
			Tells+=N.Sign!=ESign::Nothing;
			if (N.Poison==EPoison::None) { assert(N.Mg==0.f && N.Sign!=ESign::Avoided); continue; }
			++Bad;
			assert(N.Sign!=ESign::Eaten);   // a sign never lies
			assert(N.Mg>=BaseDose[int(N.Poison)]*.6f-.001f && N.Mg<=BaseDose[int(N.Poison)]*1.6f+.001f);
			assert(S.Weight[int(N.Poison)-1]>0.f);
			++Hits[int(N.Poison)][int(HarmOf(DoseOf(N,1.f,false,0)))];
		}
		// BaseRisk is the share of worlds; the profiles follow the weights.
		assert(std::abs(double(Bad)/Worlds-S.Risk)<.03);
		for (int K=0; K<Kinds && Bad>300; ++K) assert(std::abs(double(Of[K+1])/Bad-S.Weight[K])<.09);
		assert(std::abs(double(Tells)/Worlds-.70)<.03);
		for (int K=0; K<Kinds; ++K) HeatSum+=S.Risk*S.Weight[K]*Heat(EPoison(K+1));
		RiskSum+=S.Risk;
	}
	std::puts("one raw serving, by kind: none / mild / moderate / severe");
	for (int K=1; K<=Kinds; ++K) std::printf("  %d: %5d %5d %5d %5d\n",K,Hits[K][0],Hits[K][1],Hits[K][2],Hits[K][3]);
	// One serving of a stomach, spore, dream or skin poison is never an emergency.
	for (EPoison P : {EPoison::Gut,EPoison::Spore,EPoison::Dream,EPoison::Burn}) assert(Hits[int(P)][3]==0);
	assert(Hits[int(EPoison::Nerve)][3]>0 && Hits[int(EPoison::Blood)][3]>0 && Hits[int(EPoison::Blood)][0]==0);
	// The design's CookedRiskMult.
	std::printf("cooking leaves %.2f on average (design .55)\n",HeatSum/RiskSum);
	assert(std::abs(HeatSum/RiskSum-.55)<.08);

	// ── Dose and severity ────────────────────────────────────────
	assert(std::abs(Severity(Tolerance)-.5f)<1e-6f);
	EHarm Was=EHarm::None;
	for (float D=0.f; D<60.f; D+=.25f) { const EHarm Now=HarmOf(D); assert(Now>=Was); Was=Now; }
	assert(Was==EHarm::Severe && HarmOf(0.f)==EHarm::None);
	assert(HarmOf(MildDose()+.01f)==EHarm::Mild && HarmOf(MildDose()-.01f)==EHarm::None);
	assert(HarmOf(GentleCeiling)==EHarm::Mild);
	assert(std::abs(AfterHours(8.f,HalfLifeHours)-4.f)<1e-3f && AfterHours(8.f,0.f)==8.f && AfterHours(.06f,24.f)==0.f);

	// Protocols only ever help, and never make poison into food by themselves.
	for (int L=1; L<=12; ++L) assert(Handling(L)<=Handling(L-1));
	static_assert(Handling(0)==1.f && Handling(-4)==1.f && Handling(10)>.39f && Handling(99)==Handling(10));
	int Plants=0, Animals=0;
	for (const FProtocol& P : Protocols) { Plants+=P.bPlants ? P.Levels : 0; Animals+=P.bAnimals ? P.Levels : 0; }
	assert(Plants<=MostProtocols && Animals<=MostProtocols && Plants>=7 && Animals>=7);

	// A serving is a roast's worth: the campfire list and this table agree.
	for (const auto& Dish : QRCampFood::Ingredients)
	{
		const FSource* S=FindFood(Dish.Id);
		if (OriginOf(Dish.Id)==EOrigin::EarthCrop) continue;
		assert(S && std::abs(S->Servings-float(Dish.Roasts)/float(Dish.Count))<.001f);
	}

	// ── The fair start, and any dish, in every world ─────────────
	for (int Seed=1; Seed<=Worlds; ++Seed)
		for (const FSource& S : Sources)
		{
			const FNature N=NatureOf(Seed,S);
			float Raw=0.f, Cooked=0.f;
			for (int Piece=0; Piece<24; ++Piece)
			{
				Raw=AfterDose(Raw,DoseOf(N,S.Servings,false,0),Gentle(S,false));
				Cooked=AfterDose(Cooked,DoseOf(N,1.f,true,0),Gentle(S,true));
				if (S.bOpening) assert(HarmOf(Raw)<=EHarm::Mild);
				assert(HarmOf(Cooked)<=EHarm::Mild);
			}
			// Fire makes a serving of a poison it can break harmless.
			if (CookingHelps(N.Poison)) assert(HarmOf(DoseOf(N,1.f,true,0))<=EHarm::Mild);
			// A taste alone never makes anybody ill.
			assert(HarmOf(DoseOf(N,TasteShare,false,0))==EHarm::None);
			assert(TasteCost(N.Mg)<=5.f && (TasteCost(N.Mg)>0.f)==(N.Mg>0.f));
			// What the card promises holds, and one more would not.
			for (int L : {0,5,10})
			{
				const float D=DoseOf(N,S.Servings,false,L);
				const int Safe=SafePieces(D);
				if (D<=0.f) { assert(Safe==99); continue; }
				assert(HarmOf(D*float(Safe))==EHarm::None && HarmOf(D*float(Safe+1)+.01f)!=EHarm::None);
			}
		}
	// A dose already past the ceiling is not lowered by a harmless meal.
	assert(AfterDose(20.f,1.f,true)==20.f && AfterDose(5.f,1.f,false)==6.f);

	// ── Symptoms ─────────────────────────────────────────────────
	for (int K=1; K<=Kinds; ++K)
	{
		float Cost=-1.f;
		for (EHarm H : {EHarm::Mild,EHarm::Moderate,EHarm::Severe})
		{
			const FSymptom S=SymptomOf(EPoison(K),H);
			const float Lost=S.Health*S.Hours*50.f;      // 50 real seconds to the game hour
			assert(S.Hours>0.f && S.Speed>=.5f && S.Speed<=1.f && Lost>=Cost);
			Cost=Lost;
			if (H==EHarm::Mild) assert(Lost<=30.f && !S.bNoRunning);
			if (H==EHarm::Moderate) assert(Lost<=75.f);   // a healthy body lives through it
		}
	}
	static_assert(SymptomOf(EPoison::None,EHarm::Severe).Hours==0.f && SymptomOf(EPoison::Gut,EHarm::None).Speed==1.f);
	static_assert(Learned(EKnown::Tested,EKnown::Observed)==EKnown::Tested && Learned(EKnown::Unknown,EKnown::Tasted)==EKnown::Tasted);

	// ── Whatever a fire can help, there is a fire recipe for ─────
	for (const FSource& S : Sources)
	{
		if (!S.bCooks || Same(S.Food,"FOD_HERDLING_MILK") || Same(S.Food,"FOD_DRIFTER_EGG")) continue;   // they cook in a porridge
		bool bFound=false;
		for (const auto& Dish : QRCampFood::Ingredients) bFound|=Same(Dish.Id,S.Food);
		if (!bFound) std::printf("no fire recipe for %s\n",std::string(S.Food).c_str());
		assert(bFound);
	}

	// ── The words: every state says something, and never too much ─
	const auto Clean=[](const std::string& T)
	{
		return !T.empty() && T.size()<200 && T.back()=='.' && T.find("  ")==std::string::npos && T.find("..")==std::string::npos
			&& (std::isupper((unsigned char)T[0]) || std::isdigit((unsigned char)T[0]));
	};
	std::set<std::string> Said;
	for (const FSource& S : Sources)
		for (int Seed=1; Seed<=200; ++Seed)
		{
			const FNature N=NatureOf(Seed,S);
			for (int State=0; State<4*2*3*3; ++State)
			{
				FFacts F;
				F.Known=EKnown(State%4); F.bCookedTried=(State/4)%2; F.Waiting=EWait((State/8)%3); F.Worms=EWorms(State/24);
				if (F.Known==EKnown::Tested && F.Worms==EWorms::Unknown) F.Worms=EWorms::Clean;   // the bench tells
				if (F.Known>=EKnown::Observed) F.Sign=N.Sign;
				if (F.Known>=EKnown::Tasted) F.Poison=N.Poison;
				const float RawDose=DoseOf(N,S.Servings,false,0), CookedDose=DoseOf(N,1.f,true,0);
				F.Raw=HarmOf(AfterDose(0.f,RawDose,Gentle(S,false)));
				F.Cooked=HarmOf(AfterDose(0.f,CookedDose,true));
				F.RawSafe=SafePieces(RawDose); F.CookedSafe=SafePieces(CookedDose);
				const std::string Card=RawCard(F,S);
				assert(Clean(Card));
				// Nothing on the card gives away what nobody has found out.
				if (F.Known<EKnown::Tasted) for (int K=1; K<=Kinds; ++K)
					assert(Card.find(TasteOf(EPoison(K)))==std::string::npos && Card.find(PoisonName(EPoison(K)))==std::string::npos);
				if (F.Known==EKnown::Unknown && N.Sign==ESign::Avoided) assert(Card.find("alone")==std::string::npos);
				// "Safe" is only ever said of what is harmless.
				const bool bWormy=F.Worms==EWorms::Carries || (F.Worms==EWorms::Unknown && QRSick::WormRisk(S)>0.f);
				if (Card.find("Safe to eat raw")!=std::string::npos) assert(N.Poison==EPoison::None && !bWormy);
				if (Card.find("Raw it carries parasites")!=std::string::npos || Card.find("also carries")!=std::string::npos)
					assert(F.Worms==EWorms::Carries);
				else assert(F.Worms!=EWorms::Carries || F.Known<EKnown::Tasted);
				if (F.Worms!=EWorms::Carries && QRSick::WormRisk(S)<=0.f) assert(Card.find("parasites")==std::string::npos);
				if (Card.find("Cooked, it is safe")!=std::string::npos) assert(F.Cooked==EHarm::None);
				if (Card.find("Cook it.")!=std::string::npos) assert(CookingHelps(N.Poison) && S.bCooks);
				const std::string Dish=DishCard(F,"Boar Meat"), Dried=DriedCard(F,"Boar Meat");
				assert(Dish.empty() ? F.Cooked==EHarm::None : Clean(Dish));
				assert(Dried.empty() ? KnowsRaw(F) && N.Poison==EPoison::None : Clean(Dried));
				if (S.Food=="FOD_BOAR_MEAT") Said.insert(Card);
				for (bool bCooked : {false,true}) for (bool bTaste : {false,true}) for (bool bNews : {false,true})
				{
					const std::string Note=FeltNote("Boar Meat",N.Poison,bCooked ? F.Cooked : F.Raw,F,S,bCooked,bTaste,bNews);
					assert(Note.empty() ? !bNews : Clean(Note));
					if (Note.find("safe to eat")!=std::string::npos) assert(bCooked || Note.find("Cooked, it is")!=std::string::npos
						? F.Cooked==EHarm::None : N.Poison==EPoison::None && !bWormy);
				}
				if (F.Raw!=EHarm::None) assert(Clean(WarnNote("Boar Meat",F,F.Raw,false,false)) && Clean(WarnNote("Boar Meat",F,EHarm::Mild,true,true)));
			}
		}
	for (int K=1; K<=Kinds; ++K) for (EHarm H : {EHarm::Mild,EHarm::Moderate,EHarm::Severe}) assert(Clean(Feeling(EPoison(K),H)));
	// The other sicknesses: a status line short enough for the display, a note
	// when they break out, a warning before.
	std::set<std::string> Lines;
	for (int K=1; K<=Kinds; ++K) for (int H=0; H<3; ++H) Lines.insert(std::string(Complaint(EPoison(K)))+PoisonCure(H));
	for (int K=1; K<=QRSick::Kinds; ++K)
	{
		Lines.insert(SickLine(QRSick::EKind(K)));
		for (bool bWorse : {false,true}) assert(Clean(SickNote(QRSick::EKind(K),bWorse,"Large Thornhide Dray Meat")));
	}
	for (const std::string& Line : Lines) { assert(Line.size()>8 && Line.size()<=52); if (std::getenv("SAY")) std::puts(Line.c_str()); }
	assert(SickNote(QRSick::EKind::None,false,"X").empty() && *SickLine(QRSick::EKind(7))==0);
	assert(Clean(WormWarnNote("Boar Meat")) && Clean(SpoiledWarnNote("Boar Meat",true)) && Clean(SpoiledWarnNote("Boar Meat",false)));
	assert(Clean(DoseNote("Nullmint",true)) && Clean(DoseNote("Antitoxin",false)) && Clean(CampWormNote("Mira Okafor","Strider Meat")));
	assert(CampNote("Mira","Rustcap",EPoison::Gut,false)=="Mira is ill from the raw Rustcap in the stores: stomach cramps.");
	if (std::getenv("SAY")) for (const std::string& Line : Said) std::puts(Line.c_str());
	std::puts("food_rules ok");
}
