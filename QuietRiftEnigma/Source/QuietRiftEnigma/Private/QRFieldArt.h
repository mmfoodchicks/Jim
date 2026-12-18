#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <vector>

// Small, texture-independent illustrations for synthesized definitions.
// Model captures take precedence. Colors are sRGB and pixels are BGRA8.
namespace QRFieldArt
{
	using Color = std::uint32_t;
	constexpr Color Edge=0xff142533, Light=0xffd7e9e7, Slate=0xff6388a1, Ice=0xff72dfda,
		Gold=0xffffc476, Shadow=0xff365066, Leaf=0xff96d694, Earth=0xffbd8058;
	struct Point { int X,Y; };
	struct Canvas
	{
		int W,H;
		std::vector<Color> Pixels;
		Canvas(int Width,int Height) : W(Width), H(Height), Pixels(Width*Height,0) {}
		void Box(int X,int Y,int R,int B,Color C)
		{
			for (int J=std::max(0,Y); J<std::min(H,B); ++J)
			for (int I=std::max(0,X); I<std::min(W,R); ++I) Pixels[J*W+I]=C;
		}
		void Oval(int X,int Y,int RX,int RY,Color C)
		{
			for (int J=-RY; J<=RY; ++J)
			{
				const int DX=int(RX*std::sqrt(std::max(0.,1.-double(J*J)/(RY*RY))));
				Box(X-DX,Y+J,X+DX+1,Y+J+1,C);
			}
		}
		void Line(int X,int Y,int R,int B,int Radius,Color C)
		{
			const int N=std::max({1,std::abs(R-X),std::abs(B-Y)});
			for (int J=0; J<=N; ++J) Oval(X+(R-X)*J/N,Y+(B-Y)*J/N,Radius,Radius,C);
		}
		// All faces below are convex.
		void Face(std::initializer_list<Point> P, Color C)
		{
			for (int Y=0; Y<H; ++Y)
			{
				Point A=*(P.end()-1);
				int L=W,R=-1;
				for (auto B:P)
				{
					if ((A.Y>Y)!=(B.Y>Y))
					{
						const int X=A.X+(Y-A.Y)*(B.X-A.X)/(B.Y-A.Y);
						L=std::min(L,X); R=std::max(R,X);
					}
					A=B;
				}
				if (L<=R) Box(L,Y,R+1,Y+1,C);
			}
		}
	};
	// Monochrome masks. Tint in UMG so danger and normal states use
	// the same texture. The symbols differentiate rows without color.
	enum class Mark { Health, Stamina, Food, Water, Air, Count };
	inline Canvas Vital(Mark Kind)
	{
		Canvas A(48,48);
		constexpr Color White=0xffffffff;
		switch (Kind)
		{
		case Mark::Health:
			A.Box(18,5,30,43,White);
			A.Box(5,18,43,30,White);
			break;
		case Mark::Stamina:
			A.Face({{28,2},{7,27},{22,27}},White);
			A.Face({{21,21},{41,21},{18,46}},White);
			A.Box(19,21,25,27,White);
			break;
		case Mark::Food:
			A.Line(9,41,31,19,2,White);
			for (int I : {0,10})
			{
				A.Face({{9+I,19-I},{17+I,24-I},{18+I,32-I},{10+I,28-I}},White);
				A.Face({{21+I,35-I},{28+I,36-I},{33+I,43-I},{24+I,42-I}},White);
			}
			A.Face({{31,16},{32,8},{43,4},{40,15}},White);
			break;
		case Mark::Water:
			A.Face({{24,3},{38,24},{10,24}},White);
			A.Oval(24,28,15,15,White);
			A.Line(15,27,17,33,2,0);
			A.Line(17,33,21,36,2,0);
			break;
		case Mark::Air:
			for (int X : {11,37})
			{
				A.Oval(X,27,8,14,White);
				A.Line(24,15,X,29,2,White);
			}
			A.Box(22,4,27,19,White);
			break;
		default: break;
		}
		return A;
	}

	inline Canvas PauseShade()
	{
		Canvas A(256,1);
		for (int X=0; X<256; ++X)
		{
			const double T=std::clamp((X/255.-.10)/.62,0.,1.);
			const auto Alpha=Color(245-157*T*T*(3-2*T));
			A.Pixels[X]=(Alpha<<24)|0x00050a11;
		}
		return A;
	}

	enum class Glyph { Parcel, Stick, Stone, Gem, Cord, Log, Fiber, Bottle, Pack, Vest, Helm,
		Grain, Meal, LeafBud, Metal, Circuit, Cloth, Pick, Key, Shell, Block, Hardware, Kit, Count };

	inline Canvas Icon(Glyph G)
	{
		Canvas A(64,64);
		switch (G)
		{
		case Glyph::Stick:
			A.Line(12,54,49,9,4,Earth); A.Line(24,38,48,31,2,Earth); A.Line(32,28,30,12,2,Earth);
			A.Line(11,52,47,9,1,Gold); A.Oval(12,54,3,3,Gold); break;
		case Glyph::Stone:
			A.Face({{4,36},{14,17},{36,9},{57,24},{59,43},{40,55},{14,51}},Slate);
			A.Face({{4,36},{14,17},{36,9},{25,31}},Light);
			A.Face({{25,31},{57,24},{59,43},{40,55}},Shadow); A.Line(25,31,36,11,1,Ice); break;
		case Glyph::Gem:
			A.Face({{11,30},{42,4},{52,29},{25,60}},Ice);
			A.Face({{11,30},{42,4},{28,32}},Light); A.Face({{28,32},{52,29},{25,60}},Slate); break;
		case Glyph::Cord:
			for (int J=0; J<3; ++J)
			{ A.Oval(32,28+J*5,24,17,Earth); A.Oval(32,26+J*5,23,15,Gold); A.Oval(32,26+J*5,16,10,Edge); }
			A.Line(40,42,57,55,3,Gold); A.Box(15,36,20,54,Ice); break;
		case Glyph::Log:
			A.Face({{8,31},{36,8},{55,30},{28,54}},Earth);
			A.Oval(45,19,12,13,Earth); A.Line(11,33,40,10,2,Gold); A.Line(27,47,53,24,2,Shadow);
			A.Oval(18,42,14,14,Gold); A.Oval(18,42,9,9,Earth); A.Oval(18,42,6,6,Gold); break;
		case Glyph::Fiber:
		case Glyph::Grain:
			for(int I=-2; I<=2; ++I) A.Line(32+I*4,54,32+I*10,10+I*I,2,I%2 ? Earth : Gold);
			if (G==Glyph::Grain) for (int I=-2; I<=2; ++I) A.Oval(32+I*10,10+I*I,4,7,Gold);
			A.Box(17,33,48,42,Slate); A.Box(17,33,48,36,Ice); break;
		case Glyph::Bottle:
			A.Box(23,6,41,21,Slate); A.Box(22,5,42,11,Gold); A.Oval(32,35,18,20,Light);
			A.Box(14,34,51,55,Slate); A.Box(14,33,51,38,Ice); A.Box(20,23,24,47,Light); break;
		case Glyph::Pack:
			A.Box(22,5,42,16,Light); A.Box(26,8,38,15,Edge); A.Oval(32,25,20,15,Slate);
			A.Box(12,26,53,56,Slate); A.Box(16,33,49,53,Shadow); A.Box(16,32,49,37,Gold);
			A.Box(20,16,24,29,Ice); A.Box(40,16,44,29,Ice); break;
		case Glyph::Vest:
			A.Face({{10,9},{54,9},{50,55},{14,55}},Slate); A.Oval(32,10,10,12,Edge);
			A.Oval(7,17,10,16,Edge); A.Oval(57,17,10,16,Edge);
			for (int Y=27;Y<53;Y+=9) A.Box(20,Y,44,Y+5,Y==27?Ice:Shadow);
			break;
		case Glyph::Helm:
			A.Oval(32,31,24,24,Light); A.Box(10,22,55,42,Shadow); A.Box(16,26,48,36,Ice);
			A.Face({{19,44},{45,44},{39,57},{25,57}},Slate); break;
		case Glyph::Meal:
			A.Oval(32,32,26,22,Slate); A.Box(5,5,59,30,0); A.Oval(32,30,26,8,Light); A.Oval(32,30,21,5,Gold);
			A.Line(34,28,47,8,2,Earth); A.Line(21,19,18,12,1,Light); break;
		case Glyph::LeafBud:
			A.Face({{12,48},{14,25},{31,12},{55,7},{49,34},{31,49}},Leaf);
			A.Face({{12,48},{55,7},{49,34},{31,49}},Slate); A.Line(7,56,49,13,2,Light); break;
		case Glyph::Metal:
		case Glyph::Block:
			A.Face({{6,31},{39,12},{55,18},{58,35},{24,55},{6,48}},Slate);
			A.Face({{6,31},{39,12},{55,18},{23,38}},G==Glyph::Metal?Light:Earth);
			A.Face({{23,38},{55,18},{58,35},{24,55}},Shadow); break;
		case Glyph::Circuit:
			for(int I=17;I<52;I+=10) { A.Box(6,I,58,I+3,Gold); A.Box(I,6,I+3,58,Gold); }
			A.Box(12,12,52,52,Shadow); A.Box(18,18,46,46,Ice); A.Box(25,25,39,39,Slate); break;
		case Glyph::Cloth:
			A.Face({{6,23},{36,7},{58,24},{50,46},{23,56},{6,44}},Slate);
			A.Face({{6,23},{36,7},{58,24},{25,39}},Light); A.Line(10,35,25,45,2,Ice); A.Line(25,45,53,33,2,Ice); break;
		case Glyph::Pick:
			A.Line(13,54,45,10,4,Earth); A.Line(12,53,44,9,1,Gold);
			A.Face({{14,9},{34,10},{52,23},{57,42},{38,25}},Light); A.Line(28,26,39,33,2,Ice); break;
		case Glyph::Key:
			A.Oval(42,20,15,15,Gold); A.Oval(42,20,7,7,Edge); A.Line(10,53,34,29,4,Gold);
			A.Line(16,47,22,53,3,Gold); break;
		case Glyph::Shell:
			A.Oval(32,32,23,23,Slate); A.Oval(32,32,18,18,Shadow); A.Oval(32,32,11,11,Ice); break;
		case Glyph::Hardware:
			for (int I=0; I<8; ++I) A.Line(32,32,32+int(24*std::cos(I*.7854)),32+int(24*std::sin(I*.7854)),4,Light);
			A.Oval(32,32,21,21,Slate); A.Oval(32,32,13,13,Edge); A.Oval(32,32,7,7,Gold); break;
		case Glyph::Kit:
			A.Box(8,14,56,53,Slate); A.Box(13,18,51,49,Shadow); A.Box(28,21,36,46,Light); A.Box(20,29,44,37,Light); break;
		default:
			A.Face({{7,18},{32,6},{57,18},{57,46},{32,58},{7,46}},Slate);
			A.Face({{7,18},{32,6},{57,18},{32,30}},Light); A.Face({{32,30},{57,18},{57,46},{32,58}},Shadow);
			A.Line(21,13,45,24,3,Gold); A.Line(45,24,45,36,3,Gold); break;
		}
		return A;
	}

	// Front elevation of the expedition suit. Bits match EEquipKind.
	inline Canvas GearMark(int Kind)
	{
		if (Kind==1) return Icon(Glyph::Helm);
		if (Kind==2) return Icon(Glyph::Vest);
		if (Kind==5) return Icon(Glyph::Pack);
		if (Kind==6) return Icon(Glyph::Pick);
		Canvas A(64,64);
		if (Kind==3)
		{
			A.Face({{14,7},{50,7},{54,57},{37,57},{32,28},{27,57},{10,57}},Light);
			A.Box(14,12,50,16,Slate);
			for(int X : {13,39}) A.Box(X,39,X+12,46,Slate);
		}
		else if (Kind==4)
		{
			for(int X : {14,43}) A.Box(X,6,X+7,45,Light);
			A.Box(5,27,59,51,Slate);
			for(int X : {8,25,42}) { A.Box(X,30,X+14,54,Light); A.Box(X,36,X+14,39,Shadow); }
		}
		else
		{
			A.Face({{8,14},{32,5},{56,14},{52,40},{32,59},{12,40}},Light);
			A.Face({{15,18},{32,12},{49,18},{45,37},{32,50},{19,37}},Shadow);
			A.Line(32,15,32,46,2,Slate);
		}
		return A;
	}

	inline Canvas Suit(unsigned Mask)
	{
		Canvas A(184,404);
		const Color Deck=0xff23384b, Base=0xff415c73, Seam=0xff192c3e;
		const bool Helmet=Mask&2, Body=Mask&4, Legs=Mask&8;
		A.Oval(92,382,66,7,Seam);
		for (int Y=29; Y<380; Y+=14) { A.Box(4,Y,8,Y+1,Base); A.Box(176,Y,180,Y+1,Base); }
		if (Mask&32)
		{
			A.Box(38,65,146,161,Gold); A.Box(42,62,142,165,Earth);
			A.Box(35,81,149,132,Slate);
		}
		A.Box(79,55,105,94,Base);
		A.Face({{58,78},{126,78},{122,179},{62,179}},Deck);
		A.Face({{62,166},{122,166},{128,206},{92,222},{56,206}},Base);
		for (int Side : {-1,1})
		{
			auto X=[Side](int Offset){ return 92+Side*Offset; };
			A.Line(X(18),207,X(25),280,17,Deck);
			A.Line(X(25),283,X(30),360,13,Deck);
			A.Face({{X(5),202},{X(34),196},{X(39),247},{X(32),268},{X(13),265}},Legs?Slate:Base);
			A.Face({{X(12),207},{X(32),202},{X(34),240},{X(16),246}},Legs?Light:Shadow);
			A.Oval(X(25),279,14,16,Seam); A.Oval(X(25),277,11,11,Legs?Gold:Base);
			A.Face({{X(13),294},{X(40),290},{X(42),328},{X(34),349},{X(21),347}},Legs?Slate:Base);
			A.Line(X(22),301,X(26),331,2,Legs?Ice:Shadow);
			A.Face({{X(18),348},{X(41),348},{X(52),369},{X(51),378},{X(17),378}},Seam);
			A.Line(X(20),373,X(48),373,2,Slate);
			A.Line(X(38),98,X(52),154,13,Deck); A.Line(X(53),155,X(64),207,11,Deck);
			A.Oval(X(40),98,18,19,Body?Light:Base);
			A.Face({{X(33),101},{X(56),96},{X(63),126},{X(40),131}},Body?Slate:Shadow);
			A.Line(X(40),107,X(55),104,2,Body?Gold:Base);
			A.Line(X(55),165,X(61),190,12,Base);
			A.Line(X(51),181,X(70),177,2,Ice);
			A.Oval(X(66),216,10,15,(Mask&(Side<0?64:128))?Gold:Seam);
			A.Face({{X(2),87},{X(34),77},{X(38),122},{X(27),141},{X(3),135}},Body?Slate:Base);
			A.Face({{X(5),95},{X(27),88},{X(32),112},{X(5),124}},Body?Light:Shadow);
			A.Line(X(9),128,X(27),118,1,Body?Ice:Slate);
			A.Line(X(33),211,X(37),245,1,Slate);
			A.Box(X(25)-8,273,X(25)+8,277,Legs?Earth:Shadow);
			for(int Y : {352,358,364}) A.Line(X(23),Y,X(38),Y-2,1,Slate);
			A.Line(X(60),196,X(69),194,2,Shadow);
			if (Mask&16) A.Line(X(23),80,X(16),148,4,Gold);
		}
		for(int Y=144;Y<172;Y+=10) A.Box(66,Y,118,Y+6,Body?Slate:Base);
		A.Box(58,174,126,189,Seam); A.Box(82,176,102,187,Slate); A.Box(87,179,97,184,Ice);
		for(int X : {61,109}) { A.Box(X,174,X+14,193,Shadow); A.Box(X,176,X+14,180,Slate); }
		A.Box(90,89,94,173,Seam); A.Box(90,96,94,106,Ice);
		if (Mask&16) for(int X=62;X<122;X+=16)
		{ A.Box(X,135,X+13,164,Earth); A.Box(X,135,X+13,142,Gold); }
		A.Oval(92,79,24,9,Seam);
		A.Oval(92,46,Helmet?26:20,Helmet?31:27,Helmet?Light:Base);
		A.Face({{70,42},{114,42},{107,69},{92,75},{77,69}},Helmet?Slate:Base);
		A.Line(78,37,91,33,1,Slate); A.Line(93,33,106,37,1,Slate);
		A.Line(82,61,92,66,1,Shadow); A.Line(92,66,102,61,1,Shadow);
		if (Helmet)
		{
			A.Box(65,38,120,57,Seam); A.Oval(92,45,21,10,Shadow);
			A.Line(76,42,105,39,2,Ice); A.Box(85,62,99,67,Edge);
		}
		return A;
	}
}
