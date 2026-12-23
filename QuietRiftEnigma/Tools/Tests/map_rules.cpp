// g++ -std=c++20 -Wall -Wextra -O2 -I../../Source/QuietRiftEnigma/Public -I../../Source/QuietRiftEnigma/Private map_rules.cpp -o map_rules && ./map_rules [--ppm DIR]
// The map: what a walk shows, joining sheets, records, scouts' trips, marks.
// With --ppm it also writes three pictures of the sheet at different scales.
#include "QRMapPaint.h"
#include "QRMapWords.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
using namespace QRMap;

static void Directions()
{
	// The sun rises at world yaw 210 and sets at 30: right edge, then left.
	const double Rise=210.0*3.14159265358979/180.0;
	const double B=BearingDeg(EastOf(std::cos(Rise)),NorthOf(std::sin(Rise)));
	assert(B>90.0 && B<150.0);
	assert(!std::strcmp(Compass(0),"north") && !std::strcmp(Compass(359),"north") && !std::strcmp(Compass(90),"east"));
	assert(!std::strcmp(Compass(180),"south") && !std::strcmp(Compass(270),"west") && !std::strcmp(Compass(46),"north-east"));
	assert(!std::strcmp(Compass(-90),"west") && !std::strcmp(Compass(361),"north"));
	static_assert(EastOf(WorldXOf(12.0))==12.0 && NorthOf(WorldYOf(-7.0))==-7.0);
	// A way's direction and the bearing to a point that way are the same thing.
	for (int S=0; S<Sectors; ++S)
	{
		const FSpot D=SectorDir(S);
		const double Back=SectorTo(100,-50,100+D.X*500,-50+D.Y*500);
		assert(std::fabs(Back-S)<1e-6 || std::fabs(Back-S-Sectors)<1e-6);
	}
	assert(SpokenMetres(44)==40 && SpokenMetres(333)==350 && SpokenMetres(2349)==2300 && SpokenMetres(0)==0);
}

static void Walking()
{
	FGround G;
	assert(G.IsEmpty() && G.Squares()==0 && !G.Knows(0,0));
	std::vector<FBlockKey> Touched;
	const int First=G.Reveal(0,0,WalkRevealM,false,&Touched);
	assert(First>8 && First<16 && G.Squares()==First);           // pi*30^2/256 = 11
	assert(Touched.size()==4);                                  // the corner of four blocks, below zero too
	assert(G.Knows(1,1) && G.Knows(-1,-1) && !G.Knows(45,0) && !G.Knows(-45,0));
	Touched.clear();
	assert(G.Reveal(0,0,WalkRevealM,false,&Touched)==0 && Touched.empty());
	// The same ground seen by a scout is another layer, not new ground.
	assert(G.Reveal(0,0,WalkRevealM,true,&Touched)==0 && Touched.size()==4 && G.Squares()==First);
	assert(G.Reveal(0,0,ScoutRevealM,true)>0 && G.Knows(45,0));
	// Far corners of the largest world keep their own keys.
	std::set<FBlockKey> Keys;
	for (int X : {-32000,-1,0,1,31999}) for (int Y : {-32000,-1,0,1,31999})
	{
		const FBlockKey K=KeyOf(BlockOf(SquareOf(X)),BlockOf(SquareOf(Y)));
		assert(KeyX(K)==int(std::floor(X/256.0)) && KeyY(K)==int(std::floor(Y/256.0)));
		Keys.insert(K);
	}
	assert(Keys.size()==16);
	// A straight walk leaves an unbroken trail as wide as the eye.
	FGround Trail;
	for (int M=0; M<=1000; M+=5) Trail.Reveal(M,-300,WalkRevealM,false);
	for (int M=0; M<=1000; M+=4) assert(Trail.Knows(M,-300) && !Trail.Knows(M,-300+48));
	assert(Trail.SquareKm()>.045 && Trail.SquareKm()<.085);
}

static void Joining()
{
	FGround Mine, Board;
	for (int M=0; M<=400; M+=5) { Mine.Reveal(M,0,WalkRevealM,false); Board.Reveal(0,M,ScoutRevealM,true); }
	const int A=Mine.Squares(), B=Board.Squares();
	const int New=Board.Join(Mine);
	assert(New>0 && New<A && Board.Squares()==B+New);
	assert(Board.Join(Mine)==0);
	std::vector<FBlockKey> Touched;
	const int Back=Mine.Join(Board,&Touched);
	assert(Mine.Squares()==Board.Squares() && Back==Board.Squares()-A && !Touched.empty());
	// Layers stay apart: ground only the scout saw is not walked.
	bool bScoutOnly=false;
	for (const auto& Pair : Mine.All()) for (int I=0; I<256; ++I) bScoutOnly|=Pair.second.IsKnown(I) && !Pair.second.IsWalked(I);
	assert(bScoutOnly);
}

static void Records()
{
	FGround G;
	for (int I=0; I<900; ++I) G.Reveal(-2000+I*5,std::sin(I*.02)*700,WalkRevealM,false);
	WalkTrip(G,-300,400,3,1800,3400);
	std::vector<std::uint8_t> Data, Again;
	G.Pack(G.Keys(),Data);
	FGround Copy;
	assert(Copy.Unpack(Data.data(),Data.size()));
	Copy.Pack(Copy.Keys(),Again);
	assert(Data==Again && Copy.Squares()==G.Squares());
	assert(Data.size()<40000);
	// Any cut-off record is refused without a crash and what was read stays.
	for (std::size_t N=0; N<Data.size(); N+=7)
	{
		std::vector<std::uint8_t> Cut(Data.begin(),Data.begin()+std::ptrdiff_t(N));
		FGround Part;
		Part.Unpack(Cut.data(),Cut.size());
		assert(Part.Squares()<=G.Squares());
	}
	std::uint8_t Foreign[]={9,1,2,3};
	FGround None;
	assert(!None.Unpack(Foreign,sizeof(Foreign)) && None.IsEmpty());
	std::uint8_t Flags[]={1, 0,0, 0,0, 4};
	assert(!None.Unpack(Flags,sizeof(Flags)) && None.IsEmpty());
	std::uint8_t Empty[]={1, 0,0, 0,0, 0};
	assert(!None.Unpack(Empty,sizeof(Empty)) && None.IsEmpty());
	assert(None.Unpack(nullptr,0));
	// The largest thing a sheet can hold still fits a save: a 4 km dev map in full.
	FGround Full;
	for (int X=-15; X<16; ++X) for (int Y=-15; Y<16; ++Y)
	{
		FBlock B; for (int I=0; I<4; ++I) B.Walked[I]=B.Scouted[I]=~std::uint64_t(0);
		Full.JoinBlock(KeyOf(X,Y),B);
	}
	Full.Pack(Full.Keys(),Data);
	assert(Data.size()==1+961*69);
}

static void Scouting()
{
	// Every trip starts and ends at home, stays inside the circle and shows ground.
	for (double Reach : {ReachM(EReach::Near),ReachM(EReach::Far),ReachM(EReach::Distant)})
	for (int S=0; S<Sectors; ++S)
	{
		const double Hx=-2600, Hy=900, Limit=3400;
		const FSpot Out=TripPoint(Hx,Hy,S,Reach,0,Limit), Home=TripPoint(Hx,Hy,S,Reach,1,Limit);
		assert(std::hypot(Out.X-Hx,Out.Y-Hy)<1e-6 && std::hypot(Home.X-Hx,Home.Y-Hy)<1e-6);
		FSpot Last=Out;
		const int Steps=std::max(8,int(Reach*2.6/32.0));
		for (int I=0; I<=Steps; ++I)
		{
			const FSpot P=TripPoint(Hx,Hy,S,Reach,double(I)/Steps,Limit);
			assert(std::hypot(P.X,P.Y)<=Limit+1e-6);
			assert(std::hypot(P.X-Last.X,P.Y-Last.Y)<ScoutRevealM);   // no gap in what they see
			Last=P;
		}
		FGround G;
		std::vector<FSpot> Way;
		assert(WalkTrip(G,Hx,Hy,S,Reach,Limit,&Way)>150 && DistanceTo(Way,Hx,Hy)<1e-6);
		assert(int(Way.size())==Steps+1);
	}
	// The blankest way first, never the one somebody is on, and no trip when all is known.
	FGround G;
	WalkTrip(G,0,0,0,900,3400);
	std::set<int> Seen;
	std::uint32_t Busy=0;
	for (int I=0; I<Sectors-1; ++I)
	{
		const int S=PickSector(G,0,0,900,3400,Busy,77u);
		assert(S>0 && !(Busy&(1u<<S)) && Seen.insert(S).second);
		Busy|=1u<<S;
	}
	FGround All;
	All.Reveal(0,0,1400,false);
	assert(PickSector(All,0,0,900,3400,0,77u)==-1);
	// Camped at the edge of the habitable ground nobody is sent into the dead belt.
	FGround Edge;
	for (std::uint32_t Seed=0; Seed<64; ++Seed)
	{
		const int S=PickSector(Edge,3300,0,1800,3400,0,Seed);
		const FSpot D=SectorDir(S);
		assert(S>=0 && D.X<0.35);
	}
	// Risk: further is worse, practice helps, strangers add, never more than a fifth.
	for (int L=0; L<12; ++L)
	{
		assert(HurtChance(EReach::Near,L,false)<HurtChance(EReach::Far,L,false));
		assert(HurtChance(EReach::Far,L,false)<HurtChance(EReach::Distant,L,false));
		assert(HurtChance(EReach::Distant,L,true)<.20 && HurtChance(EReach::Near,L,false)>0);
		assert(L==0 || HurtChance(EReach::Far,L,true)<=HurtChance(EReach::Far,L-1,true));
		// A storm on the way adds to it, practice helps there too, and even
		// the worst day on the longest way is far from certain.
		assert(HurtChance(EReach::Near,L,false,.1)>HurtChance(EReach::Near,L,false));
		assert(HurtChance(EReach::Distant,L,true,.2)<.41);
	}
	static_assert(CanLeave(0) && CanLeave(.2) && !CanLeave(.25) && !CanLeave(.9));
	static_assert(ReachHours(EReach::Near)<24*(.5)+1e-9);          // a dawn start is home before dark
	static_assert(ReachFor(400)==EReach::Near && ReachFor(1200)==EReach::Far && ReachFor(9000)==EReach::Distant);
}

static void Marks()
{
	std::set<std::int32_t> Ids;
	for (int K=0; K<MarkCount; ++K) for (int X=-20; X<20; ++X) for (int Y=-20; Y<20; ++Y)
	{
		const std::int32_t Id=MarkId(EMark(K),X*30.0,Y*30.0);
		assert(Id>0);
		Ids.insert(Id);
	}
	assert(Ids.size()==std::size_t(MarkCount)*1600);
	// The number is a 4 m square; a spot a hair over its edge is caught by distance (SameSpotM).
	assert(MarkId(EMark::Wreck,100.2,49.0)==MarkId(EMark::Wreck,100.4,48.9));
	for (int K=0; K<MarkCount; ++K)
	{
		const FInk Ink=MarkInk(EMark(K));
		assert(Ink.Lines && Ink.Num>1 && Ink.bRing==IsPin(EMark(K)) && std::strlen(MarkName(EMark(K)))>2);
		for (int I=0; I<Ink.Num; ++I)
		{
			const FInkLine& L=Ink.Lines[I];
			assert(std::fabs(L.Ax)<=1 && std::fabs(L.Ay)<=1 && std::fabs(L.Bx)<=1 && std::fabs(L.By)<=1);
			if (Ink.bRing) assert(std::hypot(L.Ax,L.Ay)<.8 && std::hypot(L.Bx,L.By)<.8);
		}
	}
	assert(!MarkInk(EMark::Count).Lines && !IsPin(EMark::Water) && IsPin(EMark::PinScout));
}

static void Views()
{
	FView V; V.W=560; V.H=560; V.MetresPerPixel=4; V.East=120; V.North=-60;
	for (double Px : {0.0,133.0,560.0}) assert(std::fabs(V.PxOf(V.EastAt(Px))-Px)<1e-9 && std::fabs(V.PyOf(V.NorthAt(Px))-Px)<1e-9);
	assert(V.EastAt(10)<V.EastAt(20) && V.NorthAt(10)>V.NorthAt(20));   // right is east, up is north
	const double E=V.EastAt(100), N=V.NorthAt(400);
	V.Zoom(100,400,.5,.5,40);
	assert(std::fabs(V.EastAt(100)-E)<1e-9 && std::fabs(V.NorthAt(400)-N)<1e-9 && V.MetresPerPixel==2);
	V.Zoom(100,400,1e-4,.5,40); assert(V.MetresPerPixel==.5);
	V.Zoom(100,400,1e6,.5,40);  assert(V.MetresPerPixel==40);
	V.Keep(1000); assert(std::fabs(V.East)<=1000 && std::fabs(V.North)<=1000);
	V.MetresPerPixel=4; V.East=0; V.North=0;
	V.Pan(10,0); assert(V.East==-40); V.Pan(0,10); assert(V.North==40);
	assert(RoundStep(60)==100 && RoundStep(100)==100 && RoundStep(1e9)==25000);
}

// A made-up colony's sheet, for looking at.
static void Draw(const char* Folder)
{
	FGround G;
	const double Hx=300, Hy=-200;
	double X=Hx, Y=Hy, Way=0.4;
	for (int I=0; I<5200; ++I)
	{
		Way+=(Unit(Hash(std::uint32_t(I/40),5u))-.5)*.05;
		if (std::hypot(X-Hx,Y-Hy)>900) Way=std::atan2(Hy-Y,Hx-X)+.3;
		X+=std::cos(Way)*1.6; Y+=std::sin(Way)*1.6;
		G.Reveal(X,Y,WalkRevealM,false);
	}
	for (int S : {2,6,11}) WalkTrip(G,Hx,Hy,S,1800,3400);
	std::vector<std::uint8_t> Tone(63*63);
	for (int Cy=0; Cy<63; ++Cy) for (int Cx=0; Cx<63; ++Cx)
		Tone[std::size_t(Cy)*63+Cx]=std::uint8_t(1+Hash(std::uint32_t(Cx/5),std::uint32_t(Cy/4))%15u);
	const FCells Cells{Tone.data(),63,63,128.0};
	FPainter P;
	std::vector<std::uint32_t> Out;
	for (double Mpp : {1.2,4.0,14.0})
	{
		FView V; V.W=560; V.H=560; V.MetresPerPixel=Mpp; V.East=EastOf(Hx); V.North=NorthOf(Hy);
		P.Paint(G,V,Cells,Out);
		const auto Sign=[&](EMark K,double Dx,double Dy,std::uint8_t Flags)
		{
			const double Cx=V.W*.5+Dx, Cy=V.H*.5+Dy, S=IsPin(K) ? 10.0 : 9.0;
			const FInk Ink=MarkInk(K);
			const FInkColour C=MarkColour(K,Flags);
			for (int Pass=0; Pass<2; ++Pass)
			{
				const FInkColour Pen=Pass ? C : FInkColour{222,210,184};
				const float Alpha=Pass ? .95f : .6f, Wide=Pass ? 1.7f : 5.f;
				for (int I=0; I<Ink.Num; ++I)
					FPainter::Stroke(Out,V.W,V.H,Cx+Ink.Lines[I].Ax*S,Cy+Ink.Lines[I].Ay*S,Cx+Ink.Lines[I].Bx*S,Cy+Ink.Lines[I].By*S,Alpha,Wide,Pen);
				if (Ink.bRing) for (int I=0; I<20; ++I)
				{
					const double A0=I*.314159265, A1=(I+1)*.314159265;
					FPainter::Stroke(Out,V.W,V.H,Cx+std::cos(A0)*S,Cy+std::sin(A0)*S,Cx+std::cos(A1)*S,Cy+std::sin(A1)*S,Alpha,Wide,Pen);
				}
			}
		};
		for (int K=0; K<MarkCount; ++K) Sign(EMark(K),(K%7-3)*46.0,(K/7-.5)*80.0,K==MarkCount-1 ? FromScout : 0);
		char Name[512];
		std::snprintf(Name,sizeof(Name),"%s/map_%g.ppm",Folder,Mpp);
		if (FILE* F=std::fopen(Name,"wb"))
		{
			std::fprintf(F,"P6 %d %d 255\n",V.W,V.H);
			for (const std::uint32_t C : Out) { const unsigned char Rgb[3]={(unsigned char)(C>>16),(unsigned char)(C>>8),(unsigned char)C}; std::fwrite(Rgb,1,3,F); }
			std::fclose(F);
			std::printf("%s\n",Name);
		}
	}
}

static void Painting()
{
	// Blank paper stays paper; known ground is painted; the buffer is opaque.
	FGround G;
	FView V; V.W=160; V.H=120; V.MetresPerPixel=3;
	FPainter P;
	std::vector<std::uint32_t> Blank, Out;
	P.Paint(G,V,FCells{},Blank);
	G.Reveal(0,0,100,false);
	P.Paint(G,V,FCells{},Out);
	assert(Out.size()==160u*120u);
	for (const std::uint32_t C : Out) assert((C>>24)==255);
	assert(Out[60*160+80]!=Blank[60*160+80] && Out[2*160+2]==Blank[2*160+2]);
	// One layer at a time: a scout's ground is not the walker's.
	FGround Two;
	Two.Reveal(-120,0,60,false);
	Two.Reveal(120,0,60,true);
	const auto At=[&](double Xm) { return Out[60*160+std::size_t(V.PxOf(EastOf(Xm)))]; };
	P.Paint(Two,V,FCells{},Out,WalkedLayer,false);
	assert(At(-120)!=Blank[60*160+std::size_t(V.PxOf(EastOf(-120)))]);
	const std::uint32_t Hidden=At(120);
	P.Paint(Two,V,FCells{},Out,ScoutLayer,false);
	assert(At(120)!=Hidden);
	P.Paint(Two,V,FCells{},Out,BothLayers,false);
	assert(At(120)!=Hidden && At(-120)!=Hidden);
	// Folds painted in, or laid over the picture: the same to the eye on paper.
	std::vector<std::uint32_t> Over, Bare;
	const FGround None;
	P.Paint(None,V,FCells{},Bare,BothLayers,false);
	P.Paint(None,V,FCells{},Out);
	FPainter::Wear(V.W,V.H,Over);
	assert(Over.size()==Bare.size());
	for (std::size_t I=0; I<Over.size(); ++I)
	{
		const double A=double(Over[I]>>24)/255., Tone=double(Over[I]&255);
		const double Laid=double(Bare[I]&255)*(1-A)+Tone*A;
		assert(std::fabs(Laid-double(Out[I]&255))<12.0);   // most where two folds cross
	}
	// Odd sizes and extreme scales do not run off the picture.
	for (int W : {1,7,33}) for (double Mpp : {.3,200.0})
	{
		V.W=W; V.H=5; V.MetresPerPixel=Mpp;
		P.Paint(G,V,FCells{},Out);
		assert(int(Out.size())==W*5);
	}
}

static void Words()
{
	assert(Far(44)=="40 m" && Far(960)=="950 m" && Far(1000)=="1 km" && Far(1740)=="1.7 km" && Far(12000)=="12 km");
	FReport R;
	R.Bearing=45; R.OutM=1700; R.Country="wind plains"; R.Then="crater floors";
	assert(Say(R)=="Went north-east, 1.7 km out. Wind plains, then crater floors. Nothing worth a mark.");
	R.Seen.push_back({EMark::Wreck,"",1200,90});
	R.Seen.push_back({EMark::Landmark,"Razorstone Ridge",640,2});
	R.bHurt=true;
	assert(Say(R)=="Went north-east, 1.7 km out. Wind plains, then crater floors. Found: a wreck, 1.2 km east; Razorstone Ridge, 650 m north. Came back hurt.");
	for (int I=0; I<4; ++I) R.Seen.push_back({EMark::Cave,"",300,180});
	assert(Say(R).find("; 1 more place.")!=std::string::npos);
	R.Seen.push_back({EMark::Cave,"",300,180});
	assert(Say(R).find("; 2 more places.")!=std::string::npos);
	FReport Own; Own.bScout=false; Own.NewKm2=.42; Own.Bearing=270;
	assert(Say(Own)=="Walked 0.42 km\xc2\xb2 of new ground, mostly west of camp.");
	assert(Tip({EMark::Camp,"",2100,225},true)=="There's somebody's camp out south-west of here, 2.1 km or so. Put a ring on your map.");
	// Clock: hour 0 is dawn of day 1.
	assert(BackWhen(2,12)=="tonight" && BackWhen(2,8)=="this afternoon" && BackWhen(1,4)=="this morning");
	assert(BackWhen(2,26)=="tomorrow morning" && BackWhen(3,51)=="in 2 days" && BackWhen(9,9.2)=="any minute");
	// Every kind of mark can be spoken of, and what is new is found square by square.
	for (int K=0; K<MarkCount; ++K) assert(Spoken({EMark(K),"",10,0}).size()>3);
	FGround A, B;
	A.Reveal(0,0,100,false); B.Reveal(0,0,40,true);
	int N=0; double Far2=0;
	EachNew(A,B,[&](double X,double Y){ ++N; Far2=std::max(Far2,X*X+Y*Y); assert(A.Knows(X,Y) && !B.Knows(X,Y)); });
	assert(N>0 && N==B.Join(A) && Far2<=100*100);
	static_assert(MaxReach(0)==EReach::Near && MaxReach(2)==EReach::Far && MaxReach(9)==EReach::Distant);
}

int main(int Argc,char** Argv)
{
	Directions(); Walking(); Joining(); Records(); Scouting(); Marks(); Views(); Painting(); Words();
	if (Argc==3 && std::string(Argv[1])=="--ppm") Draw(Argv[2]);
	std::puts("map rules ok");
	return 0;
}
