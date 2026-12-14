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
}
