#pragma once

#include <cmath>
#include <initializer_list>

// Wreck-local metres. Positive X extends from the fallen central hull
// into a broken section with four entrances and two salvage stations.
namespace QRSalvage
{
	enum class Part { Floor, Wall, Rib, Roof, Terminal, Screen, Chair,
		Generator, Vent, Truss, Radar, Antenna, Container, Conduit, Cylinder };
	struct Piece
	{
		Part Kind;
		double X,Y,Z; // centre, centre, base
		double Width,Depth,Height;
		double Yaw = 0;
	};
	constexpr double Deck = .08;
	constexpr double BayX[] = {18,30};
	constexpr double BayY[] = {-2.1,2.1};

	inline bool InSection(double X, double Y)
	{
		return X >= 12 && X <= 36 && std::abs(Y) <= 11;
	}

	template<class Emit>
	void Plan(bool Bridge, Emit Add)
	{
		using P = Part;
		const double High = Bridge ? 4.4 : 6;
		for (int I=0; I<5; ++I)
		{
			const int X = 16+4*I;
			for (int J=-1; J<=1; ++J)
			{
				Add(Piece{P::Floor,double(X),4.*J,Deck-.23,4,4,.23});
				// The middle roof bay is torn open. Offset the other gaps
				// between sites for distinct daylight and shadow patterns.
				if (I!=2 && !((I==0 && J==1) || (I==3 && J==(Bridge ? -1 : 0))))
					Add(Piece{P::Roof,double(X),4.*J,High,4,4,.24});
			}
			for (double S : {-1.,1.})
			{
				if (I!=2) Add(Piece{P::Wall,double(X),S*6,0,4,.35,High,S>0 ? 180. : 0.});
				Add(Piece{P::Rib,X-1.9,S*5.65,0,.52,.58,High+.4});
				if (I!=2) Add(Piece{P::Conduit,double(X),S*4.9,High-.55,4,.55,.48});
			}
		}
		for (double S : {-1.,1.})
		{
			for (double End : {14.,34.})
				Add(Piece{P::Wall,End,S*4,0,.35,4,High,End>20 ? 90. : -90.});
			Add(Piece{P::Rib,33.85,S*5.65,0,.52,.58,High+.4});
			Add(Piece{P::Container,16.1,S*4.3,Deck,1.8,1.55,1.2});
			if (Bridge)
			{
				for (double X : {20.,28.,32.})
				{
					Add(Piece{P::Terminal,X,S*4.35,Deck,1.8,1.05,1.42,S*90});
					Add(Piece{P::Screen,X,S*5.5,1.9,2.8,.25,1.36,S*90});
					Add(Piece{P::Chair,X,S*3.1,Deck,.77,.79,1.23,-S*90});
				}
				Add(Piece{P::Antenna,20,S*4,High+.24,.85,.85,S<0 ? 7. : 10.});
			}
			else
			{
				for (double X : {20.,28.,32.})
				{
					Add(Piece{P::Generator,X,S*4.25,Deck,2.85,2.3,2.45,S*90});
					Add(Piece{P::Vent,X,S*5.55,3.38,3,.45,2.14,S*90});
				}
				// Two exposed heat exchanger stacks outside the torn hull.
				const double Top = S<0 ? 15.5 : 11.8;
				Add(Piece{P::Cylinder,28,S*8,0,3,3,Top});
				for (int K=0; K<3; ++K)
					Add(Piece{P::Vent,28,S*8,Top-1-K*3,3.45,3.45,.83});
			}
		}
		if (Bridge)
		{
			Add(Piece{P::Truss,32,0,High+.24,2.85,2.85,7.4});
			Add(Piece{P::Radar,32,0,High+7.64,6.4,6.4,5.5});
			Add(Piece{P::Antenna,32,4,High+.24,.82,.82,16});
		}
	}
}
