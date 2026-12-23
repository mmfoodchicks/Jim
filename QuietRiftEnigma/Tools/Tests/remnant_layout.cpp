// g++ -std=c++20 -O2 -Wall -Wextra -Wshadow -ISource/QuietRiftEnigma/Public Tools/Tests/remnant_layout.cpp -o /tmp/remnant_layout && /tmp/remnant_layout
// With a file name it also draws the four designs of seed 1 as an SVG.
#include "../../Source/QuietRiftEnigma/Private/QRRemnantLayout.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
using namespace QRRemnant;

namespace
{
	constexpr float Body=40.f;          // a person is this wide
	constexpr float Cell=25.f, Half=3700.f;
	constexpr int Across=int(2.f*Half/Cell);

	// Is a point (over flat ground) within Pad of a stone?
	bool Inside(const FStone& S, float X, float Y, float Z, float Pad)
	{
		const float RX=X-S.X, RY=Y-S.Y, RZ=Z-S.Z;
		const float F=RX*Cos(S.Yaw)+RY*Sin(S.Yaw), L=-RX*Sin(S.Yaw)+RY*Cos(S.Yaw);
		const float A=F*Cos(S.Pitch)+RZ*Sin(S.Pitch), U=-F*Sin(S.Pitch)+RZ*Cos(S.Pitch);
		return std::fabs(A)<=S.DX*.5f+Pad && std::fabs(L)<=S.DY*.5f+Pad && std::fabs(U)<=S.DZ*.5f+Pad*.2f;
	}
	// Somebody whose feet are at Feet stands in a stone. Lids: as if open.
	bool Blocked(const FPlan& P, float X, float Y, float Feet, bool bShut=false)
	{
		if (std::hypot(X,Y)<P.BodyReach*1.1f+Body && Feet<P.BodyHigh) return true;
		for (int I=0;I<P.StoneCount;++I)
		{
			const FStone& S=P.Stones[I];
			if (!S.bSolid || (S.Lid>=0 && !bShut)) continue;
			// The capsule's side starts above what the feet step over.
			for (const float Z : {62.f,100.f,140.f,178.f}) if (Inside(S,X,Y,Feet+Z,Body)) return true;
		}
		return false;
	}
	float TopAt(const FPlan& P, float X, float Y)
	{
		float Top=0.f;
		for (float Z=5.f;Z<900.f;Z+=5.f)
			for (int I=0;I<P.StoneCount;++I)
				if (P.Stones[I].bSolid && P.Stones[I].Lid<0 && Inside(P.Stones[I],X,Y,Z,0.f)) Top=Z;
		return Top;
	}

	// Where somebody can walk who comes from outside.
	std::vector<char> Walk(const FPlan& P)
	{
		std::vector<char> Map(std::size_t(Across)*Across,0);
		std::vector<int> Open{0};
		Map[0]=1;
		while (!Open.empty())
		{
			const int At=Open.back(); Open.pop_back();
			const int I=At%Across, J=At/Across;
			for (const auto& D : {std::pair{1,0},std::pair{-1,0},std::pair{0,1},std::pair{0,-1}})
			{
				const int A=I+D.first, B=J+D.second;
				if (A<0 || B<0 || A>=Across || B>=Across || Map[std::size_t(B)*Across+A]) continue;
				const float X=-Half+Cell*(float(A)+.5f), Y=-Half+Cell*(float(B)+.5f);
				const bool bWall=std::hypot(X,Y)<3300.f && Blocked(P,X,Y,0.f);
				Map[std::size_t(B)*Across+A]=bWall ? 2 : 1;
				if (!bWall) Open.push_back(B*Across+A);
			}
		}
		return Map;
	}
	bool Reached(const std::vector<char>& Map, float X, float Y)
	{
		const int A=int((X+Half)/Cell), B=int((Y+Half)/Cell);
		return A>=0 && B>=0 && A<Across && B<Across && Map[std::size_t(B)*Across+A]==1;
	}
	// Can the eye hit somebody's chest there?
	bool Seen(const FPlan& P, float X, float Y)
	{
		for (int K=4;K<120;++K)
		{
			const float T=float(K)/120.f;
			const float Z=P.EyeUp+(110.f-P.EyeUp)*T;
			for (int I=0;I<P.StoneCount;++I)
				if (P.Stones[I].bSolid && Inside(P.Stones[I],X*T,Y*T,Z,0.f)) return false;
		}
		return true;
	}

	void DrawSvg(const char* File)
	{
		std::FILE* F=std::fopen(File,"w");
		std::fprintf(F,"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 1480 1480'><rect width='1480' height='1480' fill='#222'/>\n");
		for (int D=0;D<4;++D)
		{
			const FPlan P=Draw(EDesign(D),SeedOf(1,D));
			std::fprintf(F,"<g transform='translate(%d %d) scale(.1 -.1)'>\n",370+740*(D&1),370+740*(D>>1));
			std::fprintf(F,"<circle r='%.0f' fill='#665'/>\n",double(P.BodyReach));
			for (int I=0;I<P.StoneCount;++I)
			{
				const FStone& S=P.Stones[I];
				const float DX=std::fabs(S.DX*Cos(S.Pitch))+std::fabs(S.DZ*Sin(S.Pitch));
				const char* Fill=S.Lid>=0 ? "#c55" : S.Matter==EMatter::Glow ? "#6cf" : S.Matter==EMatter::Dark ? "#777" : "#aaa";
				std::fprintf(F,"<rect x='%.0f' y='%.0f' width='%.0f' height='%.0f' transform='translate(%.0f %.0f) rotate(%.1f)' fill='%s' fill-opacity='.6' stroke='#000' stroke-width='6'/>\n",
					double(-DX*.5f),double(-S.DY*.5f),double(DX),double(S.DY),double(S.X),double(S.Y),double(S.Yaw),Fill);
			}
			for (int I=0;I<P.VentCount;++I) std::fprintf(F,"<circle cx='%.0f' cy='%.0f' r='%.0f' fill='#f80' fill-opacity='.4'/>\n",double(P.Vents[I].X),double(P.Vents[I].Y),double(VentReach));
			for (const FSpotAt& S : P.Spots) if (S.bThere) std::fprintf(F,"<circle cx='%.0f' cy='%.0f' r='40' fill='#5f5'/><circle cx='%.0f' cy='%.0f' r='25' fill='#ff5'/>\n",
				double(S.X),double(S.Y),double(S.StandX),double(S.StandY));
			std::fprintf(F,"</g>\n");
		}
		std::fprintf(F,"</svg>\n");
		std::fclose(F);
	}
}

int main(int Count, char** Args)
{
	if (Count>1) DrawSvg(Args[1]);
	int MostOf=0, MostFeetOf=0;
	for (int World=1;World<=40;++World)
		for (int D=0;D<int(EDesign::Count);++D)
		{
			const EDesign Id=EDesign(D);
			const FPlan P=Draw(Id,SeedOf(World,D)), Again=Draw(Id,SeedOf(World,D));
			assert(P.StoneCount==Again.StoneCount && !std::memcmp(&P.Stones[P.StoneCount/2],&Again.Stones[P.StoneCount/2],sizeof(float)*8));
			MostOf=std::max(MostOf,P.StoneCount); MostFeetOf=std::max(MostFeetOf,P.FootCount);
			assert(P.StoneCount<MostStones && P.FootCount<MostFeet);
			// The relay's place: free ground with room to stand, away from the
			// vents and from what else F would mean.
			{
				const float R=P.BodyReach+RelayOut, RX=R*Cos(RelayTurn), RY=R*Sin(RelayTurn);
				for (float A=-75.f;A<=75.f;A+=25.f)
					for (float B=-75.f;B<=75.f;B+=25.f)
						for (int I=0;I<P.StoneCount;++I)
							for (const float Z : {30.f,90.f,150.f})
								assert(!P.Stones[I].bSolid || !Inside(P.Stones[I],RX+A,RY+B,Z,20.f));
				for (int I=0;I<P.VentCount;++I) assert(std::hypot(P.Vents[I].X-RX,P.Vents[I].Y-RY)>250.f);
				for (const FSpotAt& S : P.Spots) assert(!S.bThere || std::hypot(S.X-RX,S.Y-RY)>250.f);
				// Room beside it for three who keep it, not in each other's way.
				float KX[3]={}, KY[3]={};
				for (int I=0;I<3;++I)
				{
					assert(KeeperAt(P,I,KX[I],KY[I]) && !Blocked(P,KX[I],KY[I],0.f) && std::hypot(KX[I]-RX,KY[I]-RY)<1000.f);
					for (int J=0;J<I;++J) assert(std::hypot(KX[I]-KX[J],KY[I]-KY[J])>120.f);
				}
			}
			// 30 to 60 m across, and something tall at its edge.
			assert(P.Edge>1500.f && P.Edge<3150.f);
			float Tall=0.f;
			for (int I=0;I<P.StoneCount;++I)
			{
				const FStone& S=P.Stones[I];
				assert(S.Foot>=0 && S.Foot<P.FootCount && S.DX>0.f && S.DY>0.f && S.DZ>0.f && S.Lid<int(ESpot::Count));
				if (std::hypot(S.X,S.Y)>1200.f) Tall=std::max(Tall,S.Z+S.DZ*.5f*Cos(S.Pitch));
			}
			assert(Tall>560.f);

			const std::vector<char> Map=Walk(P);
			for (int K=0;K<int(ESpot::Count);++K)
			{
				const FSpotAt& S=P.Spots[K];
				assert(S.bThere==Has(Id,ESpot(K)));
				if (!S.bThere) continue;
				const float Away=std::hypot(S.X-S.StandX,S.Y-S.StandY);
				assert(Away<200.f);   // within an arm's length of the crosshair
				if (ESpot(K)==ESpot::Loft) continue;
				if (!Reached(Map,S.StandX,S.StandY)) { std::printf("world %d design %d: no way to %s\n",World,D,SpotName[K]); assert(false); }
			}
			// A shut vault really is shut, an open one is not.
			const FSpotAt& V=P.Spots[int(ESpot::Vault)];
			if (V.bThere)
			{
				const float X=V.X+Cos(V.Yaw)*(DoorAhead+16.f), Y=V.Y+Sin(V.Yaw)*(DoorAhead+16.f);
				assert(Blocked(P,X,Y,SillUp,true) && !Blocked(P,X,Y,SillUp,false));
				// Raised, the slab hangs clear of the doorway.
				assert(SlabLift>DoorHigh+SillUp-4.f);
			}
			// Rooms: whoever takes the thing is in them, whoever stands at the
			// back wall outside is not, and before the door is before the door.
			for (const ESpot K : {ESpot::Cell,ESpot::Vault})
			{
				const FSpotAt& R=P.Spots[int(K)];
				if (!R.bThere) continue;
				const float C=Cos(R.Yaw), S=Sin(R.Yaw), Out=DoorAhead+90.f;
				assert(InRoom(R,R.StandX,R.StandY) && !AtDoor(R,R.StandX,R.StandY));
				assert(!InRoom(R,R.X-C*130.f,R.Y-S*130.f) && !AtDoor(R,R.X-C*130.f,R.Y-S*130.f));
				assert(!InRoom(R,R.X+C*Out,R.Y+S*Out) && AtDoor(R,R.X+C*Out,R.Y+S*Out) && Reached(Map,R.X+C*Out,R.Y+S*Out));
			}
			// The tower: the ground before it is reached, every step is one
			// jump, has room to stand on, and is next to the one before.
			const FSpotAt& T=P.Spots[int(ESpot::Loft)];
			if (T.bThere)
			{
				const FFoot& F=P.Feet[T.Foot];
				assert(Reached(Map,F.X,F.Y));
				std::vector<const FStone*> Steps;
				for (int I=0;I<P.StoneCount;++I) if (P.Stones[I].Foot==T.Foot && P.Stones[I].DX==176.f) Steps.push_back(&P.Stones[I]);
				assert(int(Steps.size())==LoftSteps);
				assert(std::hypot(Steps[0]->X-F.X,Steps[0]->Y-F.Y)<160.f);
				for (int I=0;I<LoftSteps;++I)
				{
					const float Top=Steps[std::size_t(I)]->Z+Steps[std::size_t(I)]->DZ*.5f;
					assert(std::fabs(Top-StepUp*float(I+1))<.5f);
					assert(!Blocked(P,Steps[std::size_t(I)]->X,Steps[std::size_t(I)]->Y,Top));
					if (I) assert(std::hypot(Steps[std::size_t(I)]->X-Steps[std::size_t(I-1)]->X,Steps[std::size_t(I)]->Y-Steps[std::size_t(I-1)]->Y)<260.f);
				}
				assert(!Blocked(P,T.StandX,T.StandY,LoftTop) && std::fabs(TopAt(P,T.StandX,T.StandY)-LoftTop)<8.f);
				assert(LoftTop>500.f && LoftTop<700.f);   // a fall from it hurts and does not kill
			}
			// Vents stand free, on the engine alone, and some cover the way to its heart.
			assert((P.VentCount>0)==(Id==EDesign::Engine));
			for (int I=0;I<P.VentCount;++I) assert(!Blocked(P,P.Vents[I].X,P.Vents[I].Y,0.f));
			// The eye: a good part of the court lies open to it, and there is
			// always something to stand behind.
			int Open=0, All=0;
			for (float R=900.f;R<=1900.f;R+=200.f)
				for (float A=0.f;A<360.f;A+=6.f)
				{
					const float X=Cos(A)*R, Y=Sin(A)*R;
					if (!Reached(Map,X,Y)) continue;
					++All; Open+=Seen(P,X,Y) ? 1 : 0;
				}
			assert(All>100 && Open*100>All*40 && Open*100<All*95);
		}
	// Not all worlds look the same.
	{
		const FPlan A=Draw(EDesign::Choir,SeedOf(1,0)), B=Draw(EDesign::Choir,SeedOf(2,0));
		assert(std::memcmp(&A.Spots[0],&B.Spots[0],sizeof(FSpotAt)));
	}
	std::printf("remnant_layout: ok (at most %d stones, %d feet)\n",MostOf,MostFeetOf);
	return 0;
}
