// g++ -std=c++17 -Wall -Wextra -Wshadow -ISource/QRItems/Public Tools/Tests/sickness_rules.cpp -o /tmp/sick && /tmp/sick   (from QuietRiftEnigma)
#include "../../Source/QRItems/Public/QRSicknessRules.h"
#include <cassert>
#include <cstdio>

using namespace QRSick;

static void Courses()
{
	// The design's two rows: a day at three quarters, four days at 85 %.
	static_assert(SymptomOf(EKind::BadFood,0).Hours==24.f && WorkOf(EKind::BadFood,0)==.75f);
	static_assert(SymptomOf(EKind::Worms,0).Hours==96.f && WorkOf(EKind::Worms,0)==.85f);
	static_assert(FeltAfter(EKind::Worms)==48.f && FeltAfter(EKind::BadFood)==4.8f);
	for (int K=1; K<=Kinds; ++K)
	{
		const auto Minor=SymptomOf(EKind(K),0), Worse=SymptomOf(EKind(K),1), Severe=SymptomOf(EKind(K),2);
		assert(Minor.Hours>0 && Worse.Hours>=Minor.Hours && Worse.Water>=Minor.Water && Worse.Food>=Minor.Food);
		assert(Worse.Health>=Minor.Health && Worse.Speed<=Minor.Speed && WorkOf(EKind(K),1)<WorkOf(EKind(K),0));
		assert(Severe.Hours==Worse.Hours);   // nothing worse than moderate
		// None of them kills somebody who was whole (50 real seconds are a game hour).
		assert(Worse.Health*50.f*Worse.Hours<50.f);
		assert(FeltAfter(EKind(K))>0.f);
	}
	// Bad data from a save does nothing.
	static_assert(SymptomOf(EKind(9),0).Hours==0.f && SymptomOf(EKind::None,1).Hours==0.f && SymptomOf(EKind::Worms,-1).Hours==0.f);
	static_assert(WorkOf(EKind(9),1)==1.f && WorkPoisoned(-1)==1.f && WorkPoisoned(2)<WorkPoisoned(1));
}

static void Helps()
{
	// A night in bed ends a mild illness, clean water halves it, worms wait.
	assert(8.f*RestCounts(EKind::Queasy)>=SymptomOf(EKind::Queasy,0).Hours);
	assert(8.f*RestCounts(EKind::BadFood)>=SymptomOf(EKind::BadFood,0).Hours);
	static_assert(RestCounts(EKind::Worms)==1.f && WaterCounts(EKind::Worms,500.f)==0.f);
	static_assert(WaterCounts(EKind::Queasy,250.f)==2.f && WaterCounts(EKind::BadFood,-1.f)==0.f);

	static_assert(MedicineOf("med_nullmint")==EMedicine::Nullmint && MedicineOf("MED_BANDAGE")==EMedicine::Other);
	static_assert(MedicineOf("MED_ANTIPARASITIC")==EMedicine::Antiparasitic && MedicineOf("MED_ANTITOXIN")==EMedicine::Antitoxin);
	// Each sickness has exactly one medicine; the antibiotic ends bad food and camp fever.
	for (int K=1; K<=Kinds; ++K)
	{
		int Cures=0;
		for (int M=0; M<=4; ++M) Cures+=Ends(EMedicine(M),EKind(K));
		assert(Cures==1);
	}
	static_assert(!Ends(EMedicine::Antitoxin,EKind::Worms) && !Ends(EMedicine::Other,EKind::Queasy));

	static_assert(PoisonAfter(EMedicine::Antitoxin,2)==-1 && PoisonAfter(EMedicine::Nullmint,0)==-1);
	static_assert(PoisonAfter(EMedicine::Nullmint,2)==1 && PoisonAfter(EMedicine::Antibiotic,1)==1);
	// What a step off leaves in the body feels like the severity that is left.
	assert(QRFood::HarmOf(MostFor(0))==QRFood::EHarm::Mild && QRFood::HarmOf(MostFor(1))==QRFood::EHarm::Moderate);
	assert(MostFor(-1)==0.f && MostFor(2)>100.f);
}

static void Worms()
{
	// Nobody catches anything from the first night's food, or from milk.
	for (const char* Id : {"FOD_LATTICE_TUBER","FOD_LANTERN_BERRY_RIPE","FOD_RAW_MEAT","FOD_HERDLING_MILK","FOD_REED_GRAIN","FOD_POTATO_MUTATED"})
		assert(WormRisk(QRFood::SourceOr(Id))==0.f);
	static_assert(WormRisk(QRFood::SourceOr("FOD_STRIDER_MEAT"))>.5f && FromTheWet(QRFood::SourceOr("FOD_STRIDER_MEAT")));
	static_assert(WormRisk(QRFood::SourceOr("FOD_RUNNER_MEAT"))==WormBaseRisk && !FromTheWet(QRFood::SourceOr("FOD_COURSER_MEAT")));
	for (const FHost& H : Hosts) assert(QRFood::FindFood(H.Food));   // no typing mistakes
	// "Cook it" must be something people can do.
	for (const QRFood::FSource& S : QRFood::Sources) assert(WormRisk(S)==0.f || S.bCooks);

	// Over many worlds the share of carriers is the risk, and one world always says the same.
	const auto Strider=QRFood::SourceOr("FOD_STRIDER_MEAT"), Runner=QRFood::SourceOr("FOD_RUNNER_MEAT");
	int S=0, R=0;
	for (int World=1; World<=4000; ++World)
	{
		const float Load=WormsIn(World,Strider);
		assert(Load==WormsIn(World,Strider) && (Load==0.f || (Load>=.35f && Load<=1.2f)));
		S+=Load>0.f; R+=WormsIn(World,Runner)>0.f;
	}
	assert(S>2680 && S<2920 && R>400 && R<560);

	static_assert(WormDose(1.f,1.f,false,0)==0.f && WormDose(0.f,5.f,true,0)==0.f);
	assert(WormDose(1.f,1.f,true,5)<.71f && WormDose(1.f,1.f,true,5)>.69f);
	// A careful taste never does it; one serving of the worst does, three of the mildest.
	assert(WormSeverity(WormDose(1.2f,QRFood::TasteShare,true,0))==-1);
	assert(WormSeverity(WormDose(1.2f,1.f,true,0))==0 && WormSeverity(WormDose(1.2f,3.f,true,0))==1);
	assert(WormSeverity(WormDose(.35f,2.f,true,0))==-1 && WormSeverity(WormDose(.35f,3.f,true,0))==0);
	assert(WormsAfter(1.f,24.f)>.49f && WormsAfter(1.f,24.f)<.51f && WormsAfter(1.f,300.f)==0.f && WormsAfter(.5f,0.f)==.5f);
}

static void GoneOff()
{
	static_assert(SpoiledSeverity(0.f)==-1 && SpoiledSeverity(.74f)==-1 && SpoiledSeverity(.75f)==0 && SpoiledSeverity(1.f)==1);
}

int main()
{
	Courses();
	Helps();
	Worms();
	GoneOff();
	std::puts("sickness rules: ok");
}
