#pragma once

#include "QRRemnantRules.h"
#include <cmath>

// Where every stone of a Remnant site stands. The same seed gives the same
// place on every machine and after every load.
//
// Centimetres, from the middle of the site; +X is the way in. A site is drawn
// for flat ground and set on the real one afterwards: every stone belongs to a
// foot, a point whose ground is measured once, and all heights count from
// there. What stands goes deep into the ground, rooms get a floor and a ramp,
// so a slope opens no gap and makes no step that is too high.
//
// Looks: repeating ribs, standing slabs, precise seams (Visual World Bible,
// "Remnant Visual Language"). Every measure here is ours.
//
// No engine types: Tools/Tests/remnant_layout.cpp runs this file as it is.
namespace QRRemnant
{
	enum class EMatter : unsigned char { Stone, Dark, Glow, Count };

	struct FStone
	{
		// Its middle; Z over the ground of its foot. Turned by Yaw, then tipped
		// by Pitch (up is plus, as the engine counts). A plain box.
		float X=0.f, Y=0.f, Z=0.f, Yaw=0.f, Pitch=0.f;
		float DX=0.f, DY=0.f, DZ=0.f;
		EMatter Matter=EMatter::Stone;
		signed char Lid=-1;      // covers this spot: rises when the spot opens
		bool bSolid=true;        // stands in the way
		bool bAlways=false;      // a seam that is lit even while the site sleeps
		short Foot=0;
	};

	// How the ground of a foot is measured: at its middle, or the lowest or the
	// highest of its middle and four points as far away as Reach.
	enum class ESeat : unsigned char { Middle, Lowest, Highest };
	struct FFoot { float X=0.f, Y=0.f, Reach=0.f; ESeat Seat=ESeat::Middle; };

	struct FSpotAt
	{
		bool bThere=false;
		float X=0.f, Y=0.f, Z=0.f;       // the thing itself, Z over its foot's ground
		float StandX=0.f, StandY=0.f;    // where somebody stands who takes it
		float Yaw=0.f;                   // the way its front looks
		float Reach=0.f;                 // its danger is felt this near to the thing
		short Foot=0;
	};
	struct FVentAt { float X=0.f, Y=0.f; short Foot=0; };

	constexpr int MostStones=200, MostFeet=64, MostVents=8;
	struct FPlan
	{
		FStone Stones[MostStones];
		FFoot Feet[MostFeet];
		FSpotAt Spots[int(ESpot::Count)];
		FVentAt Vents[MostVents];
		int StoneCount=0, FootCount=0, VentCount=0;
		float BodyReach=0.f;    // the thing in the middle: half as wide as this
		float BodyHigh=0.f;     // and this high
		float EyeUp=0.f;        // the eye, over the middle's ground
		float Edge=0.f;         // the outermost stone's distance
	};

	// ─── Measures ─────────────────────────────────────────────────────────

	constexpr float Sunk=70.f;                 // how deep what stands goes in
	constexpr float StepUp=80.f;               // a plain jump makes 90
	constexpr int LoftSteps=7;                 // and then the top
	constexpr float LoftTop=StepUp*float(LoftSteps+1);
	constexpr float LidLift=150.f, SlabLift=228.f;   // how far a cover rises
	constexpr float RoomDeep=340.f, RoomWide=300.f, RoomHigh=250.f, WallThick=30.f, SillUp=8.f;
	constexpr float DoorWide=140.f, DoorHigh=214.f;
	constexpr float ThingBehind=112.f;         // the thing stands this far behind the room's middle
	constexpr float RampRun=340.f, RampDrop=170.f;
	constexpr float VentReach=170.f;           // hot this near to a blowing vent
	constexpr float PitReach=330.f;

	inline float Sin(float Deg) { return std::sin(Deg*3.14159265f/180.f); }
	inline float Cos(float Deg) { return std::cos(Deg*3.14159265f/180.f); }

	class FPlanner
	{
	public:
		FPlanner(EDesign D, std::uint32_t Seed) : Design(D), Rng(Mix(Seed,31u)) {}

		FPlan Draw()
		{
			switch (Design)
			{
			case EDesign::Engine:  DrawEngine(); break;
			case EDesign::Archive: DrawArchive(); break;
			case EDesign::Chamber: DrawChamber(); break;
			default:               DrawChoir(); break;
			}
			// Half of all worlds have it the other way round.
			if (Rng.Frac()<.5f) Mirror();
			for (int I=0;I<P.StoneCount;++I)
				P.Edge=std::max(P.Edge,std::hypot(P.Stones[I].X,P.Stones[I].Y));
			return P;
		}

	private:
		EDesign Design;
		FRng Rng;
		FPlan P;

		// ── Stones ──

		short Foot(float X, float Y, float Reach, ESeat Seat)
		{
			if (P.FootCount>=MostFeet) return 0;
			P.Feet[P.FootCount]={X,Y,Reach,Seat};
			return short(P.FootCount++);
		}
		FStone& Put(short On, float X, float Y, float Z, float Yaw, float DX, float DY, float DZ, EMatter Matter=EMatter::Stone)
		{
			FStone& S=P.Stones[P.StoneCount<MostStones ? P.StoneCount++ : MostStones-1];
			S=FStone();
			S.Foot=On; S.X=X; S.Y=Y; S.Z=Z; S.Yaw=Yaw; S.DX=DX; S.DY=DY; S.DZ=DZ; S.Matter=Matter;
			return S;
		}
		// A box from below the ground up to Top, or from Bottom.
		FStone& Block(short On, float X, float Y, float Yaw, float DX, float DY, float Top, EMatter Matter=EMatter::Stone, float Bottom=-Sunk)
		{
			return Put(On,X,Y,(Top+Bottom)*.5f,Yaw,DX,DY,Top-Bottom,Matter);
		}
		void Shine(FStone& S) { S.Matter=EMatter::Glow; S.bSolid=false; }

		// A rib: bars on end, each leaning further over than the last, towards
		// Yaw. A lit seam runs up its inner side.
		void Rib(float X, float Y, float Yaw, float High, int Bars, float Lean, float Wide, float Thick, bool bLit)
		{
			const short On=Foot(X,Y,110.f,ESeat::Lowest);
			float Out=0.f, Up=-Sunk;
			for (int I=0;I<Bars;++I)
			{
				const float Share=1.f-.16f*float(I), Tip=Lean*(.25f+float(I)*(1.f+.12f*float(I)));
				const float Long=(High/float(Bars))*(I==0 ? 1.1f : 1.f)+(I==0 ? Sunk : 0.f)+14.f;
				const float MidOut=Out+Sin(Tip)*Long*.5f, MidUp=Up+Cos(Tip)*Long*.5f;
				FStone& S=Put(On,X+Cos(Yaw)*MidOut,Y+Sin(Yaw)*MidOut,MidUp,Yaw,Thick*Share,Wide*Share,Long,(I&1) ? EMatter::Dark : EMatter::Stone);
				S.Pitch=-Tip;
				if (bLit && I<2)
				{
					const float Off=Thick*Share*.5f+1.f;
					FStone& L=Put(On,X+Cos(Yaw)*(MidOut+Cos(Tip)*Off),Y+Sin(Yaw)*(MidOut+Cos(Tip)*Off),MidUp-Sin(Tip)*Off,
						Yaw,3.f,9.f,Long*.82f);
					L.Pitch=-Tip; Shine(L);
				}
				Out+=Sin(Tip)*(Long-14.f); Up+=Cos(Tip)*(Long-14.f);
			}
		}
		// A slab on end, a little taller or shorter each time.
		void Slab(float X, float Y, float Yaw, float High, float Wide, float Thick, float Lean, bool bLit)
		{
			const short On=Foot(X,Y,Wide*.4f,ESeat::Lowest);
			const float Mid=(High-Sunk)*.5f;
			FStone& S=Put(On,X,Y,Mid,Yaw,Thick,Wide,High+Sunk);
			S.Pitch=-Lean;
			if (!bLit) return;
			const float Off=Thick*.5f+1.f;
			FStone& L=Put(On,X+Cos(Yaw)*Off*Cos(Lean),Y+Sin(Yaw)*Off*Cos(Lean),Mid-Sin(Lean)*Off,Yaw,3.f,7.f,High*.7f);
			L.Pitch=-Lean; Shine(L);
		}

		// ── Spots ──

		FSpotAt& Spot(ESpot Which, short On, float X, float Y, float Z, float Yaw, float Stand, float Reach)
		{
			FSpotAt& S=P.Spots[int(Which)];
			S.bThere=true; S.Foot=On; S.X=X; S.Y=Y; S.Z=Z; S.Yaw=Yaw; S.Reach=Reach;
			S.StandX=X+Cos(Yaw)*Stand; S.StandY=Y+Sin(Yaw)*Stand;
			return S;
		}
		// A tower to climb: blocks wind up round a square core, each a jump
		// higher than the last. Yaw: where the first one stands.
		void Loft(float X, float Y, float Yaw)
		{
			const short On=Foot(X+Cos(Yaw)*360.f,Y+Sin(Yaw)*360.f,0.f,ESeat::Middle);
			constexpr float Deep=-220.f;
			Block(On,X,Y,Yaw,250.f,250.f,LoftTop,EMatter::Stone,Deep);
			for (int I=0;I<LoftSteps;++I)
			{
				// Sides and corners of the core in turn.
				const float A=Yaw+45.f*float(I), Off=(I&1) ? 300.f : 216.f;
				Block(On,X+Cos(A)*Off,Y+Sin(A)*Off,Yaw,176.f,176.f,StepUp*float(I+1),(I&1) ? EMatter::Dark : EMatter::Stone,Deep);
			}
			// The last step stands at the core's left front corner; the thing at
			// the far side of the top.
			const float Back=Yaw+90.f;
			Block(On,X+Cos(Back)*88.f,Y+Sin(Back)*88.f,Yaw,60.f,60.f,LoftTop+62.f,EMatter::Dark,LoftTop-10.f);
			Spot(ESpot::Loft,On,X+Cos(Back)*88.f,Y+Sin(Back)*88.f,LoftTop+78.f,Back+180.f,110.f,0.f);
		}
		// A small room: floor, three walls, a doorway and a roof; a ramp leads
		// up to the sill. A vault has a slab before the doorway.
		void Room(ESpot Which, float X, float Y, float Yaw)
		{
			const short On=Foot(X,Y,(RoomDeep+WallThick)*.62f,ESeat::Highest);
			const float C=Cos(Yaw), S=Sin(Yaw);
			const auto At=[&](float Ahead, float Side, float DX, float DY, float Bottom, float Top, EMatter M) -> FStone&
			{
				return Block(On,X+C*Ahead-S*Side,Y+S*Ahead+C*Side,Yaw,DX,DY,Top,M,Bottom);
			};
			const float Front=RoomDeep*.5f+WallThick, Side=(RoomWide+WallThick)*.5f, Roof=SillUp+RoomHigh;
			At(0.f,0.f,Front*2.f,RoomWide+WallThick*2.f,-240.f,SillUp,EMatter::Dark);
			for (const float W : {-1.f,1.f})
			{
				At(0.f,Side*W,Front*2.f,WallThick,-Sunk,Roof,EMatter::Stone);
				const float Jamb=(RoomWide-DoorWide)*.5f;
				At(Front-WallThick*.5f,(DoorWide+Jamb)*.5f*W,WallThick,Jamb,-Sunk,Roof,EMatter::Stone);
			}
			At(-(Front-WallThick*.5f),0.f,WallThick,RoomWide,-Sunk,Roof,EMatter::Stone);
			At(Front-WallThick*.5f,0.f,WallThick,DoorWide,SillUp+DoorHigh,Roof,EMatter::Stone);
			At(-10.f,0.f,Front*2.f+20.f-2.f,RoomWide+WallThick*2.f+40.f,Roof,Roof+42.f,EMatter::Dark);
			// The ramp: its upper edge is the sill.
			const float Tip=std::atan2(RampDrop,RampRun)*180.f/3.14159265f, Long=std::hypot(RampRun,RampDrop);
			constexpr float Thick=60.f;
			const float Mid=Front+Cos(Tip)*Long*.5f-Sin(Tip)*Thick*.5f;
			FStone& R=Put(On,X+C*Mid,Y+S*Mid,SillUp-Sin(Tip)*Long*.5f-Cos(Tip)*Thick*.5f,Yaw,Long,DoorWide+50.f,Thick,EMatter::Dark);
			R.Pitch=-Tip;
			// Lit seams beside the doorway say from outside that this is one.
			for (const float W : {-1.f,1.f})
				Shine(At(Front+1.f,(DoorWide*.5f+14.f)*W,3.f,6.f,SillUp+20.f,SillUp+DoorHigh-10.f,EMatter::Glow));
			if (Which==ESpot::Vault)
				At(Front+16.f,0.f,28.f,DoorWide+8.f,SillUp-4.f,SillUp+DoorHigh+2.f,EMatter::Dark).Lid=(signed char)(Which);
			At(-ThingBehind,0.f,74.f,90.f,SillUp-2.f,SillUp+62.f,EMatter::Dark);
			Spot(Which,On,X-C*ThingBehind,Y-S*ThingBehind,SillUp+80.f,Yaw,95.f,RoomDeep);
		}
		// A box of stone with a lid. The heart's stands before the thing in the
		// middle, the cache's by itself.
		void Casket(ESpot Which, float X, float Y, float Yaw, float DX, float DY, float High, short On)
		{
			Block(On,X,Y,Yaw,DX,DY,High,EMatter::Dark);
			FStone& Lid=Block(On,X,Y,Yaw,DX+14.f,DY+14.f,High+74.f,EMatter::Stone,High);
			Lid.Lid=(signed char)(Which);
			Shine(Block(On,X+Cos(Yaw)*(DX*.5f+1.f),Y+Sin(Yaw)*(DX*.5f+1.f),Yaw,3.f,DY*.8f,High-10.f,EMatter::Glow,High-16.f));
			Spot(Which,On,X,Y,High+18.f,Yaw,DX*.5f+70.f,0.f);
		}
		void Cache(float X, float Y, float Yaw)
		{
			Casket(ESpot::Cache,X,Y,Yaw,110.f,200.f,78.f,Foot(X,Y,90.f,ESeat::Highest));
		}
		// Heat or radiation in the open: a lit floor in a ring of low stones,
		// the thing on a block in its middle.
		void Pit(float X, float Y, float Yaw)
		{
			const short On=Foot(X,Y,200.f,ESeat::Highest);
			for (int I=0;I<3;++I) Block(On,X,Y,Yaw+30.f*float(I),PitReach*1.2f,PitReach*1.2f,6.f+.4f*float(I),EMatter::Glow,-200.f);
			for (int I=0;I<8;++I)
			{
				if (I==0 || I==4) continue;   // two ways in
				const float A=Yaw+45.f*float(I);
				Block(On,X+Cos(A)*PitReach,Y+Sin(A)*PitReach,A,60.f,150.f,Rng.Range(70.f,120.f),(I&1) ? EMatter::Dark : EMatter::Stone,-200.f);
			}
			Block(On,X,Y,Yaw,70.f,70.f,70.f,EMatter::Dark,0.f);
			Spot(ESpot::Pit,On,X,Y,88.f,Yaw,95.f,PitReach);
		}
		void Vent(float X, float Y)
		{
			if (P.VentCount>=MostVents) return;
			const short On=Foot(X,Y,40.f,ESeat::Highest);
			Block(On,X,Y,Rng.Range(0.f,90.f),84.f,84.f,14.f,EMatter::Dark);
			Shine(Block(On,X,Y,0.f,34.f,34.f,16.f,EMatter::Glow,0.f));
			P.Vents[P.VentCount++]={X,Y,On};
		}
		// Low stones outside the edge: the first thing somebody walks past.
		void Threshold(float X, float Y, float Yaw)
		{
			const short On=Foot(X,Y,40.f,ESeat::Lowest);
			const float High=Rng.Range(95.f,150.f);
			Block(On,X,Y,Yaw,46.f,70.f,High,EMatter::Dark);
			FStone& Seam=Block(On,X,Y,Yaw,48.f,72.f,High-18.f,EMatter::Glow,High-22.f);
			Shine(Seam); Seam.bAlways=true;
		}
		// The first foot, and the heart before the thing in the middle.
		void Middle(float BodyReach, float BodyHigh, float EyeUp)
		{
			P.BodyReach=BodyReach; P.BodyHigh=BodyHigh; P.EyeUp=EyeUp;
			const short On=Foot(0.f,0.f,BodyReach*.8f,ESeat::Highest);
			Casket(ESpot::Heart,BodyReach+75.f,0.f,0.f,92.f,92.f,84.f,On);
		}

		// ── The four designs ──

		void DrawChoir()
		{
			Middle(180.f,1400.f,640.f);
			constexpr float Ring=2150.f;
			const int Broken=Rng.Range(0,5)*2+1, Other=(Broken+Rng.Range(2,5)*2)%12;
			for (int I=0;I<12;++I)
			{
				const float A=15.f+30.f*float(I)+Rng.Range(-2.f,2.f);
				const bool bShort=I==Broken || I==Other;
				Rib(Cos(A)*Ring,Sin(A)*Ring,A+180.f,Rng.Range(1020.f,1240.f)*(bShort ? .42f : 1.f),bShort ? 2 : 4,9.5f,150.f,86.f,true);
			}
			// Stones to stand behind.
			for (int I=0;I<4;++I)
			{
				const float A=90.f*float(I)+Rng.Range(-8.f,8.f)+(I==0 ? 22.f : 0.f), R=Rng.Range(760.f,860.f);
				Slab(Cos(A)*R,Sin(A)*R,A+180.f,320.f,190.f,48.f,6.f,false);
			}
			const int Turn=Rng.Range(0,3);
			for (int I=0;I<4;++I)
			{
				const float A=45.f+90.f*float((I+Turn)&3)+Rng.Range(-6.f,6.f), R=1330.f, X=Cos(A)*R, Y=Sin(A)*R;
				const float Side=Rng.Frac()<.5f ? 70.f : -70.f;
				if (I==0) Loft(X,Y,A+180.f);
				else if (I==1) Room(ESpot::Cell,X,Y,A+Side);
				else if (I==2) Room(ESpot::Vault,X,Y,A+Side);
				else Cache(X,Y,A+float(Rng.Range(0,1))*180.f);
			}
			for (int I=0;I<6;++I) { const float A=60.f*float(I); Threshold(Cos(A)*2850.f,Sin(A)*2850.f,A); }
		}
		void DrawEngine()
		{
			Middle(360.f,580.f,800.f);
			for (int I=0;I<7;++I)
				for (const float S : {-1.f,1.f})
				{
					const float X=-2400.f+800.f*float(I)+Rng.Range(-60.f,60.f), Y=1330.f*S;
					Rib(X,Y,-90.f*S,Rng.Range(720.f,980.f)*(I==3 ? 1.15f : 1.f),3,12.f,230.f,110.f,true);
				}
			const float S=Rng.Frac()<.5f ? 1.f : -1.f;
			Loft(1500.f,640.f*S,180.f-S*90.f);
			Room(ESpot::Vault,1500.f,-680.f*S,0.f);
			Pit(-1330.f,0.f,0.f);
			Cache(-2230.f,Rng.Range(-260.f,260.f),0.f);
			// They stand on every way to the heart and to the pit.
			Vent(800.f,Rng.Range(170.f,260.f)); Vent(760.f,-Rng.Range(170.f,260.f));
			Vent(120.f,620.f); Vent(-60.f,-640.f); Vent(-700.f,Rng.Range(-280.f,-140.f)); Vent(-740.f,Rng.Range(140.f,280.f));
			for (const float X : {620.f,-560.f}) Slab(X,760.f*(X>0.f ? -S : S),90.f,340.f,200.f,60.f,0.f,false);
			for (int I=0;I<2;++I) for (const float Y : {-420.f,420.f}) Threshold(I ? 3000.f : -3000.f,Y,0.f);
		}
		void DrawArchive()
		{
			Middle(260.f,640.f,820.f);
			constexpr float Half=2150.f;
			for (int Side=0;Side<4;++Side)
			{
				const float A=90.f*float(Side), C=Cos(A), S=Sin(A);
				for (int I=0;I<5;++I)
				{
					if (I==2) continue;   // a way in on every side
					const float Along=-1760.f+880.f*float(I);
					Slab(C*Half-S*Along,S*Half+C*Along,A+180.f,Rng.Range(600.f,840.f),540.f,70.f,0.f,true);
				}
				// A half slab further in covers the way in: nobody looks
				// straight through the court.
				Slab(C*1330.f,S*1330.f,A+180.f,Rng.Range(330.f,400.f),360.f,56.f,0.f,false);
			}
			const int Turn=Rng.Range(0,3);
			for (int I=0;I<4;++I)
			{
				const float A=45.f+90.f*float((I+Turn)&3), X=Cos(A)*1570.f, Y=Sin(A)*1570.f;
				// Doors look along a wall of the court.
				const float Look=Rng.Frac()<.5f ? A+135.f : A-135.f;
				if (I==0) Loft(X,Y,A+180.f);
				else if (I==1) Room(ESpot::Cell,X,Y,Look);
				else if (I==2) Room(ESpot::Vault,X,Y,Look);
				else Cache(X,Y,A+180.f);
			}
			for (int I=0;I<4;++I) for (const float Y : {-260.f,260.f})
			{
				const float A=90.f*float(I);
				Threshold(Cos(A)*2800.f-Sin(A)*Y,Sin(A)*2800.f+Cos(A)*Y,A);
			}
		}
		void DrawChamber()
		{
			Middle(420.f,400.f,620.f);
			// The ribs wind inward, one and a third times round.
			constexpr int Ribs=24;
			constexpr float Outer=2650.f, Inner=1010.f, Turns=1.33f;
			for (int I=0;I<Ribs;++I)
			{
				const float T=float(I)/float(Ribs-1), A=360.f*Turns*(1.f-(1.f-T)*(1.f-.18f*T))+18.f, R=Outer+(Inner-Outer)*(A-18.f)/(360.f*Turns);
				Rib(Cos(A)*R,Sin(A)*R,A+180.f,(200.f+720.f*T)*Rng.Range(.94f,1.06f),T<.35f ? 2 : 3,T<.35f ? 10.f : 13.f,120.f,70.f,(I&1)==0);
			}
			const auto Set=[&](float A, float R) { return FFoot{Cos(A)*R,Sin(A)*R,A,ESeat::Middle}; };
			const FFoot L=Set(62.f+Rng.Range(-5.f,5.f),1830.f), C=Set(166.f+Rng.Range(-4.f,4.f),1400.f);
			const FFoot G=Set(236.f+Rng.Range(-4.f,4.f),1190.f), H=Set(306.f+Rng.Range(-4.f,4.f),960.f);
			Loft(L.X,L.Y,L.Reach+90.f);
			Room(ESpot::Cell,C.X,C.Y,C.Reach+100.f);
			Pit(G.X,G.Y,G.Reach);
			Cache(H.X,H.Y,H.Reach+180.f);
			for (const float A : {150.f,214.f}) Slab(Cos(A)*790.f,Sin(A)*790.f,A+180.f,300.f,180.f,46.f,5.f,false);
			for (int I=0;I<3;++I) { const float A=-22.f+22.f*float(I); Threshold(Cos(A)*3050.f,Sin(A)*3050.f,A); }
		}

		void Mirror()
		{
			for (int I=0;I<P.StoneCount;++I) { P.Stones[I].Y=-P.Stones[I].Y; P.Stones[I].Yaw=-P.Stones[I].Yaw; }
			for (int I=0;I<P.FootCount;++I) P.Feet[I].Y=-P.Feet[I].Y;
			for (int I=0;I<P.VentCount;++I) P.Vents[I].Y=-P.Vents[I].Y;
			for (FSpotAt& S : P.Spots) { S.Y=-S.Y; S.StandY=-S.StandY; S.Yaw=-S.Yaw; }
		}
	};

	inline FPlan Draw(EDesign D, std::uint32_t Seed) { return FPlanner(D,Seed).Draw(); }

	// ─── Where somebody is ────────────────────────────────────────────────

	// How far before a spot's thing somebody stands, and how far to its side.
	inline float Ahead(const FSpotAt& S, float X, float Y) { return (X-S.X)*Cos(S.Yaw)+(Y-S.Y)*Sin(S.Yaw); }
	inline float Aside(const FSpotAt& S, float X, float Y) { return std::fabs(-(X-S.X)*Sin(S.Yaw)+(Y-S.Y)*Cos(S.Yaw)); }
	constexpr float DoorAhead=ThingBehind+RoomDeep*.5f+WallThick;
	inline bool InRoom(const FSpotAt& S, float X, float Y)
	{
		const float A=Ahead(S,X,Y);
		return S.bThere && A>ThingBehind-RoomDeep*.5f && A<DoorAhead && Aside(S,X,Y)<RoomWide*.5f;
	}
	// Is a point, over flat ground, within Pad of a stone?
	inline bool InStone(const FStone& S, float X, float Y, float Z, float Pad)
	{
		const float RX=X-S.X, RY=Y-S.Y, RZ=Z-S.Z;
		const float F=RX*Cos(S.Yaw)+RY*Sin(S.Yaw), L=-RX*Sin(S.Yaw)+RY*Cos(S.Yaw);
		const float A=F*Cos(S.Pitch)+RZ*Sin(S.Pitch), U=-F*Sin(S.Pitch)+RZ*Cos(S.Pitch);
		return std::fabs(A)<=S.DX*.5f+Pad && std::fabs(L)<=S.DY*.5f+Pad && std::fabs(U)<=S.DZ*.5f+Pad*.2f;
	}
	// People who keep the relay stand round it on free ground: the spot of the
	// Number-th of them, looked for from the relay outwards.
	inline bool KeeperAt(const FPlan& P, int Number, float& OutX, float& OutY)
	{
		const float R=P.BodyReach+RelayOut, RX=R*Cos(RelayTurn), RY=R*Sin(RelayTurn);
		for (float Far=230.f;Far<1000.f;Far+=130.f)
			for (const float Turn : {0.f,45.f,-45.f,90.f,-90.f,135.f,-135.f})
			{
				const float X=RX+Far*Cos(RelayTurn+Turn), Y=RY+Far*Sin(RelayTurn+Turn);
				bool bFree=std::hypot(X,Y)>P.BodyReach*1.1f+60.f;
				for (int I=0;I<P.StoneCount && bFree;++I)
					for (const float Z : {30.f,90.f,150.f})
						bFree=bFree && !(P.Stones[I].bSolid && InStone(P.Stones[I],X,Y,Z,50.f));
				for (int I=0;I<P.VentCount;++I) bFree=bFree && std::hypot(P.Vents[I].X-X,P.Vents[I].Y-Y)>260.f;
				for (const FSpotAt& S : P.Spots) bFree=bFree && (!S.bThere || std::hypot(S.X-X,S.Y-Y)>260.f);
				if (bFree && Number--<=0) { OutX=X; OutY=Y; return true; }
			}
		return false;
	}
	// In front of a room's door, near enough to work on it.
	inline bool AtDoor(const FSpotAt& S, float X, float Y)
	{
		const float A=Ahead(S,X,Y);
		return S.bThere && A>=DoorAhead-WallThick && A<DoorAhead+230.f && Aside(S,X,Y)<DoorWide;
	}
}
