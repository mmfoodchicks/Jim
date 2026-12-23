// g++ -std=c++20 -Wall -Wextra -I Source/QuietRiftEnigma/Public -I Source/QuietRiftEnigma/Private Tools/Tests/eyepiece_rules.cpp -o /tmp/qr_eye && /tmp/qr_eye   (from QuietRiftEnigma)
// The map eyepiece: when it shows the map, how long a charge lasts, what is said,
// which part of a sheet is painted, and that its rows in the tables fit the rules.
#include "QREyepieceRules.h"
#include "QRFieldGeometry.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

static int Bad = 0;
static void Check(bool bOk, const char* What)
{
	if (!bOk) { ++Bad; std::cout << "FAILED: " << What << "\n"; }
}

static std::string Row(const char* File, const std::string& Key)
{
	for (const char* Dir : { "Content/QuietRift/Data/", "../../Content/QuietRift/Data/" })
	{
		std::ifstream In(std::string(Dir)+File);
		for (std::string Line; std::getline(In,Line); )
			if (Line.rfind(Key+",",0)==0) return Line;
	}
	return {};
}

static std::string Cell(const std::string& Line, int N)
{
	std::stringstream In(Line);
	std::string Out;
	for (int I=0; I<=N; ++I) if (!std::getline(In,Out,',')) return {};
	return Out;
}

int main()
{
	using namespace QREyepiece;

	// What it takes, one thing after the other.
	Check(Now(false,true,Full,true,EState::On)==EState::Nothing,"not carried: nothing");
	Check(Now(true,false,Full,true,EState::Nothing)==EState::NoLens,"no engineer's lens: nothing to see");
	Check(Now(true,true,Spent,true,EState::On)==EState::Flat,"no power: nothing to see");
	Check(Now(true,true,Full,false,EState::On)==EState::Off,"switched off in the settings");
	Check(Now(true,true,Full,true,EState::NoLens)==EState::On,"lens, power, wanted: the map");
	Check(Now(true,true,WakesAt-1,true,EState::Flat)==EState::Flat,"a spent one waits for a little more");
	Check(Now(true,true,WakesAt-1,true,EState::On)==EState::On,"a low one goes on to the end");
	Check(Now(true,true,WakesAt+1,true,EState::Flat)==EState::On,"and then comes back");

	// A charge, in steps of a second (1/50 of a game hour).
	double Charge = Full;
	int Seconds = 0;
	while (Charge>Spent && Seconds<100000) { Charge = ChargeAfter(Charge,1.0/50.0,true,false); ++Seconds; }
	Check(std::abs(Seconds/50.0-RunsHours)<0.1,"a charge lasts as long as it says");
	Seconds = 0;
	while (Charge<Full && Seconds<100000) { Charge = ChargeAfter(Charge,1.0/50.0,false,true); ++Seconds; }
	Check(std::abs(Seconds/50.0-FillsHours)<0.1,"and fills as fast as it says");
	Check(ChargeAfter(50.0,8.0,true,false)>50.0-1.0,"a night's sleep away from camp hardly uses any");
	Check(ChargeAfter(Spent,8.0,false,true)==Full,"a night's sleep in camp fills it");
	Check(ChargeAfter(50.0,1.0,false,false)==50.0,"switched off it keeps its charge");
	Check(ChargeAfter(50.0,-3.0,true,true)==50.0,"a clock set back changes nothing");
	Check(ChargeAfter(Spent,1.0,true,false)==Spent && Spent>0.0,"never so far down that the pack calls it broken");

	Check(Rank(true,2.0)>Rank(false,100.0) && Rank(true,60.0)>Rank(true,50.0),"the one with a lens, then the fullest");

	// Said once each, and only where there is something to do about it.
	int Lines = 0;
	for (int A=0; A<=int(EState::On); ++A)
	for (int B=0; B<=int(EState::On); ++B)
	{
		const char* Line = Says(EState(A),EState(B));
		if (!Line) continue;
		++Lines;
		Check(A!=B && EState(B)!=EState::Off && EState(B)!=EState::Nothing,"no news without a change to act on");
		Check(std::string(Line).size()<=96 && std::string(Line).back()=='.',"a line fits the notice");
	}
	Check(Lines==4+4+1,"no lens, run dry, and the first time it works");

	// The picture slides under the sheet before the next one is painted.
	const double SheetE = Wide*MetresPerUnit*0.5, SheetN = High*MetresPerUnit*0.5;
	const double PictureE = SheetE*(1.0+2.0*Spare), PictureN = SheetN*(1.0+2.0*Spare);
	Check(!Outgrown(0,0,SheetE,SheetN,PictureE,PictureN),"a fresh picture is good");
	Check(!Outgrown(40,-40,SheetE,SheetN,PictureE,PictureN),"and still is forty metres on");
	Check(Outgrown(PictureE-SheetE,0,SheetE,SheetN,PictureE,PictureN) && Outgrown(0,-(PictureN-SheetN),SheetE,SheetN,PictureE,PictureN),
		"it is painted anew before its edge comes into sight");
	// Running at 7 m/s, straight up the short side, with the longest wait between two pictures.
	Check((PictureN-SheetN)*(1.0-RedrawAt)>7.0*(SecondsPerGround+1.0),"fast enough for somebody who runs");

	// Its corner of the screen is nobody else's.
	const QRFieldGeometry::Region Mine{AtLeft,AtTop,AtRight,AtBottom};
	for (const QRFieldGeometry::Region& R : { QRFieldGeometry::Vitals, QRFieldGeometry::Belt, QRFieldGeometry::Readout, QRFieldGeometry::Objectives })
		Check(Mine.Right<=R.Left || Mine.Left>=R.Right || Mine.Bottom<=R.Top || Mine.Top>=R.Bottom,"it covers no other part of the HUD");
	Check((Mine.Right-Mine.Left)*1920>=Wide+6 && (Mine.Bottom-Mine.Top)*1080>=High+6,"and it fits in there at full size");

	// The cut has all of the view and little else.
	QRMap::FGround All;
	for (double D=-9000; D<=9000; D+=12) { All.Reveal(D,D*0.4,QRMap::WalkRevealM,false); All.Reveal(-D*0.3,D,QRMap::WalkRevealM,false); }
	int Seen = 0;
	for (double East=-6000; East<=6000; East+=1500)
	for (double North=-4000; North<=4000; North+=1000)
	{
		const QRMap::FGround Part = Cut(All,East,North,PictureE,PictureN);
		Check(Part.All().size()<=64,"a cut is small");
		for (double E=East-PictureE; E<=East+PictureE; E+=20)
		for (double N=North-PictureN; N<=North+PictureN; N+=20)
		{
			const double Xm = QRMap::WorldXOf(E), Ym = QRMap::WorldYOf(N);
			if (Part.Knows(Xm,Ym)!=All.Knows(Xm,Ym)) { Check(false,"the cut shows what the sheet shows"); E = 1e9; break; }
			Seen += All.Knows(Xm,Ym);
		}
	}
	Check(Seen>500 && All.All().size()>150,"the test walked somewhere");

	// The tables.
	const std::string Stats = Row("DT_ItemStats.csv",ItemId);
	Check(!Stats.empty() && std::atof(Cell(Stats,6).c_str())==Full,"its durability is a full charge");
	Check(Cell(Stats,20)=="CON_BATTERY_CELL" && Cell(Stats,22)=="100","a Battery Cell fills it");
	Check(!Row("DT_ItemStats.csv",LensId).empty(),"the lens is an item");
	Check(Row("DT_Recipes.csv","RC_EQP_MAP_EYEPIECE").find("Electronics Bench")!=std::string::npos,"made at a bench that needs power");
	Check(Row("DT_TechNodes.csv","TN_CARTOGRAPHY_T2").find("RC_EQP_MAP_EYEPIECE")!=std::string::npos,"research unlocks it");

	if (!Bad) std::cout << "eyepiece rules ok\n";
	return Bad ? 1 : 0;
}
