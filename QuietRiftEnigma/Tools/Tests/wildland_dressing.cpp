#include "../../Source/QuietRiftEnigma/Private/QRWildlandDressing.h"
#include "../../Source/QuietRiftEnigma/Private/QRForaging.h"
#include "../../Source/QuietRiftEnigma/Private/QRForestForage.h"
#include <cassert>
#include <cstdio>
#include <vector>
#include <array>

int main()
{
	using namespace QRDressing;
	using Points = std::vector<std::array<double,5>>;
	int Least=10000, Most=0, MaxCover=0, BankLeast=1000, BankMost=0;
	for (unsigned Run=0; Run<128; ++Run)
	{
		const unsigned Seed = Run * 0x9e3779b9u;
		const auto Plant = [Seed]()
		{
			Points Plants;
			Shore(Seed,[&](bool Reed,double X,double Y,double Size,double Yaw)
			{
				if (QRForaging::Depth(Seed,X,Y)>0) return;
				assert(!QRWildlands::CreekPath(X,Y) && std::abs(Y-4*std::sin(X/16))>=6.5);
				assert(std::abs(QRWildlands::Bank(Seed,X,Y))<5.);
				assert(Size>=31 && Size<=126 && Yaw>=0 && Yaw<360);
				Plants.push_back({Reed ? 1. : 0.,X,Y,Size,Yaw});
			});
			return Plants;
		};
		const auto A=Plant();
		assert(A==Plant());
		int Reeds=0, West=0;
		for (const auto& P:A)
		{
			if (P[0]>0) ++Reeds;
			if (P[1]<QRWildlands::ChannelX(Seed,P[2])) ++West;
		}
		const int Count=int(A.size());
		assert(Reeds>15 && Count-Reeds>40 && West>50 && Count-West>50);
		Least=std::min(Least,Count);
		Most=std::max(Most,Count);
		for (int I=0; I<=Steps; ++I)
		for (int J=0; J<Ribs; ++J)
		{
			const auto P=Track(Seed,I,J);
			assert(P.X>9. && P.X<45. && std::abs(P.Y+.48*P.X)<7.);
			assert(P.LiftCm>=1. && P.LiftCm<=18.);
			assert(P.Basalt>=0 && P.Basalt<=1 && P.Silt>=0 && P.Silt<=1);
			assert(QRWildlands::LocalHeight(Seed,P.X,P.Y)==QRClearing::Pad);
			if (I) assert(P.X>Track(Seed,I-1,J).X);
			if (J) assert(P.Y>Track(Seed,I,J-1).Y);
		}
		Fringe(Seed,[&](double X,double Y,double Height,double Yaw)
		{
			assert(!QRClearing::Open(X,Y) && !QRWildlands::CreekPath(X,Y));
			assert(std::hypot(X,Y)>=48 && std::hypot(X,Y)<=66 && Height>400 && Yaw<360);
			for (int Slot=0; Slot<QRClearing::TreeCount; ++Slot)
			{
				double TX,TY;
				if (QRClearing::Tree(Seed,Slot,TX,TY)) assert(std::hypot(X-TX,Y-TY)>=3.5);
			}
		});
		int Cover=0, HalfCover=0;
		for (int J=-48; J<48; ++J)
		for (int I=-48; I<48; ++I)
		{
			const double X=(I+Random(Seed^0x7f24u,I,J))*4;
			const double Y=(J+Random(Seed^0x12afu,I,J))*4;
			Tufts(Seed,I,J,X,Y,X,Y,.88,0,0.,[](auto...){ assert(false); });
			Tufts(Seed,I,J,X,Y,X,Y,.88,0,.5,[&](auto...){ ++HalfCover; });
			Tufts(Seed,I,J,X,Y,X,Y,.88,0,1.,[&](int Kind,double U,double V,double Height,double Yaw)
			{
				assert(Kind>=0 && Kind<3 && std::hypot(U,V)<1.24);
				assert(std::hypot(X+U,Y+V)>10. && std::isfinite(Yaw));
				assert(Height>0 && Height<54.);
				assert(!QRWildlands::CreekPath(X+U,Y+V));
				assert(QRForaging::Depth(Seed,X+U,Y+V)<=0.);
				++Cover;
			});
		}
		MaxCover=std::max(MaxCover,Cover);
		int Wet=0, Dry=0, EastBank=0;
		CreekBanks(Seed,[&](bool IsDry,double X,double Y,double Yaw,double Scale)
		{
			const double B=QRWildlands::Bank(Seed,X,Y);
			assert(B>=(IsDry ? 4.4 : 1.25) && B<(IsDry ? 4.4 : 1.25)+.6);
			assert(QRForaging::Depth(Seed,X,Y)<=0 && !NearFord(X,Y) && !QRWildlands::CreekPath(X,Y));
			assert(Yaw>=0 && Yaw<360 && Scale>=.92 && Scale<=1.08);
			// Local +Y is the wet edge: one metre that way is nearer the water.
			const double R=Yaw/57.29577951308232;
			assert(QRWildlands::Bank(Seed,X-std::sin(R),Y+std::cos(R))<B-.5);
			if (X>QRWildlands::ChannelX(Seed,std::clamp(Y,-126.,126.))) ++EastBank;
			++(IsDry ? Dry : Wet);
		});
		assert(Wet>=10 && Wet<=26 && Dry>=4 && Dry<=12 && EastBank>=5 && Wet+Dry-EastBank>=5);
		BankLeast=std::min(BankLeast,Wet+Dry);
		BankMost=std::max(BankMost,Wet+Dry);
		assert(Cover>3000 && Cover<23500);
		assert(HalfCover>Cover*.4 && HalfCover<Cover*.6);
	}
	assert(QRForestForage::Classify("SM_Debris_Shore_Rocks_3",32)==QRForestForage::Kind::Gravel);
	assert(QRForestForage::Classify("SM_MWAM_GrassC",29)==QRForestForage::Kind::Ignore);
	const auto Noon=Atmosphere(1,0,0,0), Dawn=Atmosphere(0,0,0,0);
	assert(Noon.Density<Dawn.Density && Noon.Sun==1. && Dawn.Sun==1.);
	for (int H=-100; H<=100; ++H)
	for (int I=0; I<=10; ++I)
	{
		const double E=H*.01, S=I*.1;
		for (const auto& M : {Atmosphere(E,S,0,0),Atmosphere(E,0,S,0),Atmosphere(E,0,0,S)})
		{
			assert(M.Opacity>=.4 && M.Opacity<1. && M.StartCm>=450 && M.StartCm<=2100);
			assert(M.Sun>=.5 && M.Sun<=1. && M.Density>=Noon.Density && M.Density<=.061);
		}
	}
	std::printf("128 seeds: %d..%d shore candidates, %d..%d creek banks, <=%d tufts across 9 full tiles, track and haze OK\n",Least,Most,BankLeast,BankMost,MaxCover);
}
