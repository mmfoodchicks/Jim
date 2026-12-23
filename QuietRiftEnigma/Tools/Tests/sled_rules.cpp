// g++ -std=c++17 -Wall -Wextra -Wshadow Tools/Tests/sled_rules.cpp -o /tmp/sled && /tmp/sled
#include "../../Source/QuietRiftEnigma/Private/QRSledRules.h"
#include <cassert>
#include <cstdio>
using namespace QRSled;

int main()
{
	const FKind& Poles=*Find("EQP_TRAVOIS");
	const FKind& Boards=*Find("EQP_DRAG_SLED");
	static_assert(Find("EQP_TRAVOIS") && Find("EQP_DRAG_SLED") && !Find("EQP_CANTEEN") && !Find(""));

	// Worth making: each holds more than twice a person's own load (38 kg),
	// and there are slots for that many logs (3.5 kg, one to a slot).
	for (const FKind& K : Kinds)
	{
		assert(K.CapacityKg>=2.f*38.f && float(K.Stacks)*3.5f>=K.CapacityKg);
		assert(K.TowCm>=K.ForeCm && K.HalfWidthCm>0.f && K.RopeCm>=50.f);
	}
	assert(Boards.CapacityKg>Poles.CapacityKg && Poles.CarryCm>0.f && Boards.CarryCm==0.f);

	// Heavier is slower, never faster than without it, never a standstill.
	static_assert(ShareOf(40,80)==.5f && ShareOf(500,80)==1.f && ShareOf(5,0)==0.f && ShareOf(-3,80)==0.f);
	for (float Pack : {1.f,.8f,.45f,.35f,.2f})
	{
		float Was=2.f;
		for (int i=0;i<=20;++i)
		{
			const float Now=Pace(Pack,Drag(Boards,float(i)/20.f));
			assert(Now<=Was && Now<=Pack && Now>=std::min(Pack,SlowestPace));
			Was=Now;
		}
	}
	for (const FKind& K : Kinds)
	{
		assert(Pace(1.f,Drag(K,0.f))>.9f && Pace(1.f,Drag(K,1.f))<=.65f);
		// A full pack and a full sled still cover a metre a second (350 cm/s walk).
		assert(350.f*Pace(.45f,Drag(K,1.f))>=95.f);
		// Up or down a slope a sled goes as before and a cart gets slow.
		assert(Drag(K,.5f,20.f)==Drag(K,.5f,-20.f) && (K.Climb>0.f)==(Drag(K,.5f,20.f)<Drag(K,.5f)));
	}
	const FKind& Cart=*Find("EQP_HAND_CART");
	assert(Cart.CapacityKg>=2.f*Boards.CapacityKg && Drag(Cart,.5f)>Drag(Boards,.5f) && Cart.BallCm>Boards.BallCm);
	// The strong ones pull a full cart at a walk; nothing small is harnessed.
	assert(PullsKg(0)==0.f && PullsKg(1)==0.f && PullsKg(2)<PullsKg(3) && PullsKg(3)<PullsKg(4));
	assert(TeamPace(Cart,260.f,PullsKg(4))>.7f && TeamPace(Cart,260.f,PullsKg(2))>=.6f && TeamPace(Cart,0.f,0.f)<=.6f+1e-6f);

	for (const FKind& K : Kinds)
	{
		const double Reach=double(K.TowCm)+double(K.RopeCm);
		// Straight ahead: ten metres on, the sled lies a line's length behind
		// and points at the puller.
		FTrail T;
		FPoint P{Reach,0.};
		for (int i=0;i<600;++i) { P.X+=1000./600.; T=Follow(T,P,K,1./60.); }
		assert(std::fabs(Between(T.At,P)-Reach)<1. && std::fabs(T.Yaw)<.01 && std::fabs(T.At.Y)<.1);

		// Come back towards it, stand on it, turn about: it does not stir.
		const FTrail Rest=T;
		for (double Step : {-40.,-90.,-200.})
		{
			const FTrail Now=Follow(T,{P.X+Step,P.Y+10.},K,1./60.);
			if (Between(Ahead(T,K.TowCm),{P.X+Step,P.Y+10.})>K.RopeCm) continue;
			assert(Now.At.X==Rest.At.X && Now.At.Y==Rest.At.Y && Now.Yaw==Rest.Yaw);
		}

		// Walk past it and on: it turns on its own ground, is not shoved along
		// ahead of the walker, and trails again within a few metres.
		FPoint Q{P.X,P.Y+30.};
		FTrail Back=Follow(T,Q,K,1./60.);   // the step to the side already took up a little line
		const double Start=Back.At.X;
		double Furthest=Start;
		for (int i=0;i<60*8;++i)
		{
			Q.X-=250./60.;
			const FTrail Next=Follow(Back,Q,K,1./60.);
			assert(std::fabs(Wrap(Next.Yaw-Back.Yaw))<=TurnPerSecond/60.+1e-6);
			Back=Next;
			Furthest=std::max(Furthest,Back.At.X);
		}
		assert(Furthest-Start<1.);
		assert(std::fabs(Wrap(Back.Yaw-Pi))<.25 && Between(Back.At,Q)<Reach+1.);

		// A tight circle: always within the line, always behind, cutting the
		// corner inside the walker's own ring.
		FTrail Ring;
		FPoint W{Reach,0.};
		Ring.At={0.,0.};
		const double R=400.;
		for (int i=0;i<60*20;++i)
		{
			const double A=double(i)/60.*.6;
			W={Reach+R*std::sin(A),R-R*std::cos(A)};
			Ring=Follow(Ring,W,K,1./60.);
			assert(Strain(Ring,W,K)<30. && !Lost(Ring,W,K));
			if (i>600) assert(Between(Ring.At,{Reach,R})<R);
		}

		// The same path at 20 and at 144 frames a second ends in the same place.
		FTrail Ends[2];
		for (int k=0;k<2;++k)
		{
			const double Fps=k ? 144. : 20.;
			FTrail V;
			for (int i=0;i<=int(Fps*6.);++i)
			{
				const double S=double(i)/Fps;
				V=Follow(V,{Reach+S*160.,120.*std::sin(S)},K,1./Fps);
			}
			Ends[k]=V;
		}
		assert(Between(Ends[0].At,Ends[1].At)<12. && std::fabs(Wrap(Ends[0].Yaw-Ends[1].Yaw))<.08);

		// Far beyond the line it is let go; a hitch, a zero step or a puller on
		// the very same spot changes nothing for the worse.
		assert(Lost(FTrail{},{Reach+LostCm+1.,0.},K) && !Lost(FTrail{},{Reach+SnagCm,0.},K));
		const FTrail Same=Follow(FTrail{},{0.,0.},K,.016);
		assert(std::isfinite(Same.At.X) && std::isfinite(Same.Yaw));
		const FTrail Hitch=Follow(FTrail{},{Reach+300.,0.},K,5.);
		assert(std::fabs(Hitch.At.X-300.)<1.);
		// Freed after a snag it catches up over several frames.
		FTrail Freed;
		int Frames=0;
		for (; Strain(Freed,{Reach+SnagCm,0.},K)>.1; ++Frames)
		{
			const double Was=Freed.At.X;
			Freed=Follow(Freed,{Reach+SnagCm,0.},K,1./60.);
			assert(Freed.At.X-Was<=CatchUpPerSecond/60.+.01);
		}
		assert(Frames>=8 && Frames<=20);
	}

	// The heap grows with the load and fills from the middle of the bed.
	static_assert(Shown(0.f)==0 && Shown(.01f)==1 && Shown(1.f)==Pieces && Shown(.5f)==4);
	for (int i=1;i<Pieces;++i) assert(SpotOf(i).Layer>=SpotOf(i-1).Layer && std::fabs(SpotOf(i).Side)<=1.f);
	for (int a=0;a<Pieces;++a) for (int b=0;b<a;++b)
		assert(SpotOf(a).Layer!=SpotOf(b).Layer || std::fabs(SpotOf(a).Side-SpotOf(b).Side)>=1.f);

	std::puts("Sleds: room, pace, trailing, turning, slack, circles, frame rates and the visible load passed");
}
