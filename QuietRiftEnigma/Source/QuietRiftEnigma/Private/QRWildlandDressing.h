#pragma once

#include "QRWildlands.h"

// Cosmetic draws only. Coordinates in metres relative to the pod unless
// explicitly world space. The resource/POI streams never consume these draws.
namespace QRDressing
{
	using QRClearing::Random;
	using QRClearing::Noise;
	using QRClearing::Fade;

	// Fill selected gaps in the existing harvestable lattice. Every tree
	// sits halfway between the 7 m resource rows, outside the 40 m settlement.
	template<class Emit>
	void Fringe(std::uint32_t Seed,Emit Add)
	{
		for (int J=-10; J<10; ++J)
		for (int I=-10; I<10; ++I)
		{
			const double X=(I+.5)*7., Y=(J+.5)*7.;
			const double R=std::hypot(X,Y);
			const double Grove=Noise(Seed^0x9631u,X/24,Y/24);
			if (R<48 || R>66 || QRClearing::Open(X,Y) || QRWildlands::CreekPath(X,Y) ||
				Grove<.46 || Random(Seed^0x681u,I,J)>.65) continue;
			// The nearest reserved trees can jitter 2 m along each axis.
			bool Crowded=false;
			for (int V=J; V<=J+1; ++V)
			for (int U=I; U<=I+1; ++U)
			{
				if (std::abs(V)>9 || std::abs(U)>9) continue;
				double TX,TY;
				if (QRClearing::Tree(Seed,(V+9)*19+U+9,TX,TY) && std::hypot(X-TX,Y-TY)<3.5)
					Crowded=true;
			}
			if (!Crowded) Add(X,Y,480.+580.*Grove+290.*Random(Seed^0x38bu,I,J),360.*Random(Seed^0x717u,I,J));
		}
	}

	// Low, wind-combed fans in moist pockets. Return offsets from a world
	// lattice anchor. Leave the arrival, worn tracks and the water approach bare.
	template<class Emit>
	void Tufts(std::uint32_t Seed, int I, int J, double WorldX, double WorldY,
		double X, double Y, double Lush, double Frost, double Density, Emit Add)
	{
		const double R = std::hypot(X,Y);
		if (Lush < .20 || Frost > .48 || R < 12 || QRWildlands::Bank(Seed,X,Y) < 4. ||
			QRWildlands::CreekPath(X,Y) || (X > 7 && X < 48 && std::abs(Y+.48*X)<8) ||
			std::hypot(X-12,Y-11)<5 || std::hypot(X-23,Y-19)<6) return;
		const double Stand = Noise(Seed^0xdba2u, (WorldX+.42*WorldY)/22., WorldY/9.);
		const double Cover = Fade((Stand-.22)/.52) * Lush * (1.-Frost) * Density;
		if (Random(Seed^0x7355u,I,J) >= Cover) return;
		const bool Low = R < 26 || (R>34 && R<47) || QRClearing::Open(X,Y);
		const double Angle = 1.7*Noise(Seed^0x1961u,WorldX/35.,WorldY/35.) - 1.25;
		const double C = std::cos(Angle), S = std::sin(Angle);
		const int Count = 2 + int(4*Stand);
		for (int K=0; K<Count; ++K)
		{
			const std::uint32_t Key = Seed ^ (0xa3fe72u * (K+1));
			const double U = 2.2*(Random(Key,I,J)-.5);
			const double V = 1.1*(Random(Key^0xa534u,I,J)-.5);
			const double DX = C*U-S*V, DY = S*U+C*V;
			if (QRWildlands::CreekPath(X+DX,Y+DY)) continue;
			const double Height = (Low ? 9.+10.*Stand : 19.+31.*Stand) *
				(.58+.48*Random(Key^0xdeu,I,J)) * (1.-.22*std::abs(U));
			Add(int(3*Random(Key^0x553u,I,J)),DX,DY,Height,
				Angle*57.29578+Random(Key^0xabdu,I,J)*105.);
		}
	}

	// Consume the zero-depth segments of the actual clipped water triangles.
	// The centroid is on the wet side, so it disambiguates the dry normal
	// even around hairpins and at the two rounded tributary ends.
	template<class Emit>
	void Shore(std::uint32_t Seed, Emit Add)
	{
		using QRWildlands::WaterVertex;
		QRWildlands::WaterSurface(Seed,[&](WaterVertex A,WaterVertex B,WaterVertex C)
		{
			if (A.Depth>0) std::swap(A,C);
			if (B.Depth>0) std::swap(B,C);
			if (A.Depth!=0 || B.Depth!=0 || C.Depth<=0) return;
			const double U=B.X-A.X, V=B.Y-A.Y, Length=std::hypot(U,V);
			if (Length<.32) return;
			const double Sign = U*(C.Y-A.Y)-V*(C.X-A.X)>0 ? 1. : -1.;
			const int I=int(std::round((A.X+B.X)*50)), J=int(std::round((A.Y+B.Y)*50));
			const int Count=1+int(Length/1.15);
			for (int K=0; K<Count; ++K)
			{
				const auto Key = Seed ^ (0x13ec5u*(K+1));
				const double T=(K+.12+.76*Random(Key,I,J))/Count;
				const double X=A.X+U*T, Y=A.Y+V*T;
				const double Patch=Noise(Seed^0x44fu,X/11,Y/8);
				if (Random(Key^0x78u,I,J)>.34+.64*Patch) continue;
				const bool Reed=Patch>.46 && Random(Key^0x2bu,I,J)<.63;
				const double Out=Reed ? .75+1.55*Random(Key^0x861u,I,J) : .14+.61*Random(Key^0x4cu,I,J);
				const double PX=X+Sign*V*Out/Length, PY=Y-Sign*U*Out/Length;
				if (QRWildlands::CreekPath(PX,PY) || std::abs(PY-4*std::sin(PX/16))<6.5) continue;
				const double Size=Random(Key^0x5bd1u,I,J);
				Add(Reed,PX,PY,Reed ? 39.+61.*Size : 31.+95.*Size,360.*Random(Key^0x6d39u,I,J));
			}
		});
	}

	// Paired shear lines taper away from the buried cradle. Raise only a
	// shallow lip above the walkable plane, keeping collision and saves intact.
	constexpr int Steps = 72, Ribs = 11;
	struct TrackPoint { double X, Y, LiftCm, Silt, Basalt; };
	inline TrackPoint Track(std::uint32_t Seed,int Row,int Rib)
	{
		const double T=double(Row)/Steps, U=double(Rib-5)/5.;
		const double X=9.5+35*T;
		const double Envelope=Fade(T*6)*Fade((1-T)*4);
		const double Width=.16+Envelope*(4.95-2.6*T);
		const double Side=.78+.40*Noise(Seed^0x849u, X/2., U<0 ? 1. : 5.);
		const double Y=-.48*X + .57*std::sin(T*7.) + U*Width*Side;
		const double Lip=Rib==1 || Rib==9 ? 1. : Rib==5 ? .38 : 0.;
		const double Cut=Rib==3 || Rib==7 ? 1. : .18;
		const double Churn=Noise(Seed^0xa582u,X/1.6,Y/.73);
		return {X,Y,1.4+Envelope*Lip*(6.+10.*Churn),
			.28+.55*Churn,Envelope*(.68*Cut+.31*Churn)};
	}

	// Haze ramps at both horizons. Preserve the clear daytime sun and
	// the constant Jovian key. All inputs are normalized.
	struct Air { double Density, Opacity, Sun, StartCm; };
	inline Air Atmosphere(double Elevation,double Ice,double Dust,double Rain)
	{
		const double Horizon=1.-Fade(std::abs(Elevation)/.32);
		const double Storm=std::clamp(Ice+Dust+.5*Rain,0.,1.);
		return {.006+.009*Horizon+.045*Ice+.03*Dust+.012*Rain,
			.44+.12*Horizon+.36*Storm, 1.-.48*Storm, 2100.-1650.*Storm};
	}
}
