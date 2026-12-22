#include "../../Source/QRItems/Private/QRGridPlan.h"
#include <cassert>
#include <random>
int main()
{
	using namespace QRGridPlan;
	for (int Q=2; Q<101; ++Q)
	for (int N=-1; N<=Q+1; ++N)
	{
		assert(SplitAllowed(Q,N,100,3,4,0,-1)==(N>0 && N<Q));
		assert(!SplitAllowed(Q,N,100,4,4,0,-1));
		assert(!SplitAllowed(Q,N,100,3,4,10,-1));
		assert(!SplitAllowed(Q,N,100,3,4,0,1));
	}
	std::mt19937 R(1224);
	for (int Case=0; Case<3000; ++Case)
	{
		const int W=1+int(R()%10), H=1+int(R()%8), N=1+int(R()%18);
		std::vector<Piece> Input;
		for (int I=0; I<N; ++I) Input.push_back({I,1+int(R()%3),1+int(R()%3),int(R()%7)});
		std::vector<Spot> Out{{-1,0,0,1,1,false}};
		if (!Pack(Input,W,H,Out)) { assert(Out.size()==1 && Out.front().Index==-1); continue; }
		assert(Out.size()==Input.size());
		std::vector<int> Seen(N), Grid(W*H);
		for (const auto& S : Out)
		{
			const auto& P = Input.at(S.Index);
			assert(!Seen.at(S.Index)++);
			assert(S.W==(S.Rotated?P.Height:P.Width) && S.H==(S.Rotated?P.Width:P.Height));
			assert(S.X>=0 && S.Y>=0 && S.X+S.W<=W && S.Y+S.H<=H);
			for (int Y=S.Y; Y<S.Y+S.H; ++Y)
			for (int X=S.X; X<S.X+S.W; ++X) assert(!Grid.at(Y*W+X)++);
		}
	}
	std::vector<Spot> Out;
	assert(Pack({{0,1,1,8},{1,1,3,2}},4,1,Out));
	assert(Out.front().Index==1 && Out.front().Rotated);

	// Several grids: nothing overlaps, nothing already lying there moves, and
	// a plan that cannot hold everything changes nothing.
	for (int Case=0; Case<3000; ++Case)
	{
		const std::vector<Grid> Grids{{2,1+int(R()%5),1+int(R()%5)},{1,4,1},{3,1+int(R()%6),1+int(R()%6)}};
		std::vector<Put> Taken;
		std::vector<Piece> Lying, Moving;
		for (int I=0; I<int(R()%5); ++I) Lying.push_back({100+I,1+int(R()%2),1+int(R()%2),0});
		for (const Piece& P : Lying) PlaceIn(P,Grids,Taken);
		const std::vector<Put> Before=Taken;
		const int N=int(R()%12);
		for (int I=0; I<N; ++I) Moving.push_back({I,1+int(R()%3),1+int(R()%3),0});
		const bool bFits=PlaceAll(Moving,Grids,Taken);
		assert(Taken.size()==Before.size()+(bFits?N:0));
		for (size_t I=0; I<Before.size(); ++I)
			assert(Taken[I].Index==Before[I].Index && Taken[I].X==Before[I].X && Taken[I].Y==Before[I].Y && Taken[I].Kind==Before[I].Kind);
		for (const Grid& G : Grids)
		{
			std::vector<int> Cells(G.Width*G.Height);
			for (const Put& T : Taken)
			{
				if (T.Kind!=G.Kind) continue;
				assert(T.X>=0 && T.Y>=0 && T.X+T.W<=G.Width && T.Y+T.H<=G.Height);
				for (int Y=T.Y; Y<T.Y+T.H; ++Y)
				for (int X=T.X; X<T.X+T.W; ++X) assert(!Cells.at(Y*G.Width+X)++);
			}
		}
	}
	// A 3x3 sling's contents move to a 5x5 pack; a pack never swaps down when
	// they would not all fit.
	std::vector<Put> Held;
	assert(PlaceAll({{0,1,3,0},{1,1,3,0},{2,1,3,0}},{{3,5,5},{1,4,1}},Held) && Held.size()==3);
	Held.clear();
	assert(!PlaceAll({{0,2,3,0},{1,2,3,0},{2,2,3,0}},{{3,3,3},{1,4,1}},Held) && Held.empty());
}
