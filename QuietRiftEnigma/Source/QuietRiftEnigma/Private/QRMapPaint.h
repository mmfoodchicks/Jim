#pragma once

// Paints the map sheet into a pixel buffer: folded survey paper, a wash per
// kind of country, small pen signs, a faint grid. No engine headers, so the
// real picture can be looked at offline (Tools/Tests/map_rules.cpp --png).

#include "QRMapRules.h"

namespace QRMap
{
	// What one kind of country looks like on paper.
	enum class ESign : std::uint8_t
	{
		None, Cracks, Grass, Ripples, Bowl, Waves, Reeds, Zigzag, Dune, Moss, Ridge, Peak, Frost, Canyon, Slope, Cross
	};
	struct FCountry
	{
		const char*  Id;          // worldgen's biome name
		const char*  Name;        // what people call it
		std::uint8_t R, G, B;     // the wash
		ESign        Sign;
	};
	inline constexpr FCountry Countries[] = {
		{"",              "open ground",     178,166,140, ESign::None},
		{"BasaltShelf",   "basalt shelves",  128,126,130, ESign::Cracks},
		{"WindPlains",    "wind plains",     172,170,128, ESign::Grass},
		{"MeltlineEdges", "meltline edges",  160,138,104, ESign::Ripples},
		{"CraterFloors",  "crater floors",   176,138,108, ESign::Bowl},
		{"WetBasins",     "wet basins",      112,146,132, ESign::Waves},
		{"ShallowFens",   "shallow fens",    112,138, 98, ESign::Reeds},
		{"ThermalCracks", "thermal cracks",  198,150, 78, ESign::Zigzag},
		{"GlassDunes",    "glass dunes",     190,190,172, ESign::Dune},
		{"MossFields",    "moss fields",     116,150,112, ESign::Moss},
		{"MagneticRidges","magnetic ridges", 170, 96, 82, ESign::Ridge},
		{"HighRims",      "high rims",       150,156,160, ESign::Peak},
		{"ColdBasins",    "cold basins",     150,176,188, ESign::Frost},
		{"CanyonWebs",    "canyon webs",     140,112, 92, ESign::Canyon},
		{"RidgeShadows",  "ridge shadows",   116,116,136, ESign::Slope},
		{"HazardBelt",    "dead belt",       140, 74, 66, ESign::Cross},
	};
	constexpr int CountryCount = int(sizeof(Countries)/sizeof(Countries[0]));

	// The world's biome grid as the painter reads it: one country index per
	// cell, X along a row, centred on the origin like UQRWorldGenSubsystem.
	struct FCells
	{
		const std::uint8_t* Tone = nullptr;
		int    W = 0, H = 0;
		double CellM = 128.0;

		std::uint8_t At(double Xm, double Ym) const
		{
			const int X = int(std::floor(Xm/CellM+W*0.5)), Y = int(std::floor(Ym/CellM+H*0.5));
			return Tone && X>=0 && Y>=0 && X<W && Y<H ? Tone[Y*W+X] : std::uint8_t(0);
		}
	};

	struct FView
	{
		double East = 0.0, North = 0.0;   // the middle of the picture, metres
		double MetresPerPixel = 3.0;
		int    W = 512, H = 512;

		double PxOf(double E) const    { return W*0.5+(E-East)/MetresPerPixel; }
		double PyOf(double N) const    { return H*0.5-(N-North)/MetresPerPixel; }
		double EastAt(double Px) const { return East+(Px-W*0.5)*MetresPerPixel; }
		double NorthAt(double Py) const{ return North-(Py-H*0.5)*MetresPerPixel; }

		// Keeps the spot under the cursor where it is.
		void Zoom(double Px, double Py, double Factor, double MinMpp, double MaxMpp)
		{
			const double E = EastAt(Px), N = NorthAt(Py);
			MetresPerPixel = std::clamp(MetresPerPixel*Factor,MinMpp,std::max(MinMpp,MaxMpp));
			East  = E-(Px-W*0.5)*MetresPerPixel;
			North = N+(Py-H*0.5)*MetresPerPixel;
		}
		void Pan(double Dx, double Dy) { East -= Dx*MetresPerPixel; North += Dy*MetresPerPixel; }
		void Keep(double HalfWorldM)
		{
			East  = std::clamp(East,-HalfWorldM,HalfWorldM);
			North = std::clamp(North,-HalfWorldM,HalfWorldM);
		}
	};

	// Round distance for the grid and the scale bar.
	inline double RoundStep(double Wanted)
	{
		constexpr double Steps[] = {50,100,250,500,1000,2500,5000,10000,25000};
		for (double S : Steps) if (S>=Wanted) return S;
		return 25000;
	}

	// ── Marks in ink ─────────────────────────────────────────────
	// A mark is a few straight strokes in a box from -1 to 1, Y down. The
	// screen and the offline picture draw the same strokes.
	struct FInkLine { float Ax, Ay, Bx, By; };
	struct FInk
	{
		const FInkLine* Lines = nullptr;
		int  Num = 0;
		bool bRing = false;   // set by hand: the sign sits in a ring
	};

	namespace Glyph
	{
		inline constexpr FInkLine Home[]    = {{-1.f,-.05f,0.f,-.9f},{0.f,-.9f,1.f,-.05f},{-.72f,-.2f,-.72f,.8f},{.72f,-.2f,.72f,.8f},{-.72f,.8f,.72f,.8f},{-.18f,.8f,-.18f,.25f},{-.18f,.25f,.2f,.25f},{.2f,.25f,.2f,.8f}};
		inline constexpr FInkLine Cradle[]  = {{-.45f,-.5f,-.15f,-.95f},{-.15f,-.95f,.15f,-.95f},{.15f,-.95f,.45f,-.5f},{.45f,-.5f,.45f,.5f},{.45f,.5f,.15f,.9f},{.15f,.9f,-.15f,.9f},{-.15f,.9f,-.45f,.5f},{-.45f,.5f,-.45f,-.5f},{-.45f,-.2f,.45f,-.2f}};
		inline constexpr FInkLine Wreck[]   = {{-.95f,.55f,-.6f,-.45f},{-.6f,-.45f,.1f,-.7f},{.1f,-.7f,-.05f,-.15f},{-.05f,-.15f,.35f,-.3f},{.35f,-.3f,.25f,.2f},{.25f,.2f,.95f,.05f},{.95f,.05f,.75f,.6f},{.75f,.6f,-.95f,.55f},{-.45f,-.05f,-.2f,.55f}};
		inline constexpr FInkLine Camp[]    = {{-.95f,.75f,-.1f,-.55f},{-.1f,-.55f,.75f,.75f},{-.95f,.75f,.75f,.75f},{-.1f,-.55f,-.1f,-.98f},{-.1f,-.98f,.4f,-.8f},{.4f,-.8f,-.1f,-.62f},{-.1f,.0f,-.35f,.75f},{-.1f,.0f,.15f,.75f}};
		inline constexpr FInkLine Remnant[] = {{0.f,-1.f,.5f,-.05f},{.5f,-.05f,0.f,.95f},{0.f,.95f,-.5f,-.05f},{-.5f,-.05f,0.f,-1.f},{0.f,-.5f,0.f,.5f},{-.95f,-.05f,-.7f,-.05f},{.7f,-.05f,.95f,-.05f}};
		inline constexpr FInkLine Landmark[]= {{-.9f,.7f,-.2f,-.7f},{-.2f,-.7f,.15f,-.05f},{.15f,-.05f,.4f,-.4f},{.4f,-.4f,.95f,.7f},{-.95f,.7f,.95f,.7f}};
		inline constexpr FInkLine Cave[]    = {{-.9f,.7f,-.75f,-.15f},{-.75f,-.15f,-.3f,-.65f},{-.3f,-.65f,.3f,-.65f},{.3f,-.65f,.75f,-.15f},{.75f,-.15f,.9f,.7f},{-.9f,.7f,.9f,.7f},{-.35f,.7f,-.25f,.05f},{-.25f,.05f,.25f,.05f},{.25f,.05f,.35f,.7f},{-.12f,.7f,-.12f,.25f},{.12f,.7f,.12f,.25f}};
		inline constexpr FInkLine Water[]   = {{0.f,-.95f,.5f,.05f},{.5f,.05f,.5f,.45f},{.5f,.45f,.2f,.8f},{.2f,.8f,-.2f,.8f},{-.2f,.8f,-.5f,.45f},{-.5f,.45f,-.5f,.05f},{-.5f,.05f,0.f,-.95f},{-.2f,.3f,-.05f,.52f}};
		inline constexpr FInkLine Shelter[] = {{-.55f,.4f,.35f,-.45f},{.35f,-.45f,.35f,.4f},{-.55f,.4f,.55f,.4f}};
		inline constexpr FInkLine Waves[]   = {{-.55f,-.1f,-.25f,-.35f},{-.25f,-.35f,.05f,-.1f},{.05f,-.1f,.35f,-.35f},{.35f,-.35f,.55f,-.15f},{-.55f,.35f,-.25f,.1f},{-.25f,.1f,.05f,.35f},{.05f,.35f,.35f,.1f},{.35f,.1f,.55f,.3f}};
		inline constexpr FInkLine Leaf[]    = {{-.45f,.5f,.45f,-.5f},{-.3f,.33f,-.35f,-.15f},{-.35f,-.15f,.45f,-.5f},{-.3f,.33f,.2f,.35f},{.2f,.35f,.45f,-.5f}};
		inline constexpr FInkLine Pick[]    = {{-.4f,.5f,.25f,-.25f},{-.25f,-.45f,.2f,-.35f},{.2f,-.35f,.45f,.1f}};
		inline constexpr FInkLine Danger[]  = {{0.f,-.55f,0.f,.12f},{-.05f,.42f,.05f,.42f}};
		inline constexpr FInkLine Arrow[]   = {{-.45f,.45f,.4f,-.4f},{.4f,-.4f,-.05f,-.4f},{.4f,-.4f,.4f,.05f}};
	}

	template <std::size_t N>
	constexpr FInk InkOf(const FInkLine (&Lines)[N], bool bRing) { return {Lines,int(N),bRing}; }

	constexpr FInk MarkInk(EMark K)
	{
		switch (K)
		{
		case EMark::Home:       return InkOf(Glyph::Home,false);
		case EMark::Cradle:     return InkOf(Glyph::Cradle,false);
		case EMark::Wreck:      return InkOf(Glyph::Wreck,false);
		case EMark::Camp:       return InkOf(Glyph::Camp,false);
		case EMark::Remnant:    return InkOf(Glyph::Remnant,false);
		case EMark::Landmark:   return InkOf(Glyph::Landmark,false);
		case EMark::Cave:       return InkOf(Glyph::Cave,false);
		case EMark::Water:      return InkOf(Glyph::Water,false);
		case EMark::PinShelter: return InkOf(Glyph::Shelter,true);
		case EMark::PinWater:   return InkOf(Glyph::Waves,true);
		case EMark::PinFood:    return InkOf(Glyph::Leaf,true);
		case EMark::PinOre:     return InkOf(Glyph::Pick,true);
		case EMark::PinDanger:  return InkOf(Glyph::Danger,true);
		case EMark::PinScout:   return InkOf(Glyph::Arrow,true);
		default:                return {};
		}
	}

	// Found = dark ink, set by hand = red pencil, from a scout = blue pencil.
	struct FInkColour { std::uint8_t R, G, B; };
	constexpr FInkColour MarkColour(EMark K, std::uint8_t Flags)
	{
		if (Flags&FromScout) return {38,70,112};
		return IsPin(K) ? FInkColour{146,44,30} : FInkColour{44,37,32};
	}

	// Farther out only the marks that matter most keep their name.
	constexpr int MarkWeight(EMark K)
	{
		return K==EMark::Home ? 4 : K==EMark::Camp || K==EMark::Remnant ? 3
			: K==EMark::Water || K==EMark::Landmark ? 1 : 2;
	}
	constexpr double LabelFrom(EMark K)   // drawn at this many metres per pixel and closer
	{
		return MarkWeight(K)==4 ? 60.0 : MarkWeight(K)==3 ? 20.0 : MarkWeight(K)==2 ? 6.0 : 3.0;
	}

	// Which ground to show: a player's own walks, what scouts saw, or both.
	enum ELayer : int { WalkedLayer = 1, ScoutLayer = 2, BothLayers = 3 };

	class FPainter
	{
	public:
		// Pixels are 0xAARRGGBB, the layout of FColor in memory. Without its
		// folds the picture can slide under them (see Wear).
		void Paint(const FGround& Ground, const FView& View, const FCells& Cells, std::vector<std::uint32_t>& Out,
			int Layers=BothLayers, bool bFolds=true)
		{
			const int W = View.W, H = View.H;
			if (int(PaperTone.size())!=PaperSide*PaperSide) MakePaper();
			Out.resize(std::size_t(W)*H);
			Splat(Ground,View,Layers);
			// Squares become rounded shapes: blurred, then cut at the half.
			const int R = std::clamp(int(9.0/View.MetresPerPixel+0.5),1,12);
			Blur(Known,W,H,R);
			Blur(Walked,W,H,R);
			const float Px = 1.f/(2*R+1);   // how much the soft mask changes per pixel at a border

			// Country borders wander by about a third of a cell.
			const double Mpp = View.MetresPerPixel;
			WarpAcross.resize(std::size_t(W)/WarpStep+2);
			const int OffX = int(std::floor(View.East/Mpp)), OffY = int(std::floor(-View.North/Mpp));
			for (int Y=0; Y<H; ++Y)
			{
				const double N = View.NorthAt(Y+0.5);
				bool bWarped = false;
				for (int X=0; X<W; ++X)
				{
					const std::size_t I = std::size_t(Y)*W+X;
					const float Grain = PaperTone[((Y+OffY)&(PaperSide-1))*PaperSide+((X+OffX)&(PaperSide-1))];
					float Cr = 203.f+Grain, Cg = 191.f+Grain, Cb = 164.f+Grain*.9f;
					const float K = Known[I]/255.f;
					if (K>.02f)
					{
						if (!bWarped) { WarpRow(View,N); bWarped = true; }
						const int Wx = X/WarpStep;
						const float F = float(X%WarpStep)/WarpStep;
						const FSpot A = WarpAcross[Wx], B = WarpAcross[Wx+1];
						const double E = View.EastAt(X+0.5);
						const FCountry& C = Countries[std::min<int>(CountryCount-1,
							Cells.At(WorldXOf(E+A.X+(B.X-A.X)*F),WorldYOf(N+A.Y+(B.Y-A.Y)*F)))];
						const float Edge = Smooth(.5f-.9f*Px,.5f+.9f*Px,K);
						const float Own = Smooth(.5f-1.5f*Px,.5f+1.5f*Px,Walked[I]/255.f);
						// Ground only a scout saw is a thinner wash with a slant hatch.
						const float Wash = Edge*(.42f+.30f*Own);
						const float Pool = 1.f-Smooth(.5f,std::min(.98f,.5f+8.f*Px),K);   // pigment gathers at the rim
						const float Tint = 1.f-.17f*Pool;
						Cr += (C.R*Tint+Grain*.8f-Cr)*Wash;
						Cg += (C.G*Tint+Grain*.8f-Cg)*Wash;
						Cb += (C.B*Tint+Grain*.8f-Cb)*Wash;
						if (Own<.5f && Edge>.9f && ((X+OffX+Y+OffY)&7)==0) { Cr -= 13; Cg -= 13; Cb -= 12; }
						const float Rim = 1.f-Smooth(.6f*Px,1.5f*Px,std::fabs(K-.5f));    // the pen line round it
						Cr += (70.f-Cr)*Rim*.62f; Cg += (60.f-Cg)*Rim*.62f; Cb += (50.f-Cb)*Rim*.62f;
					}
					Out[I] = Pixel(Cr,Cg,Cb);
				}
			}
			Grid(View,Out);
			Signs(View,Cells,Out);
			if (!bFolds) return;
			std::vector<float> Tone;
			WearTone(W,H,Tone);
			for (std::size_t I=0; I<Out.size(); ++I)
			{
				if (Tone[I]==0.f) continue;
				const std::uint32_t P = Out[I];
				Out[I] = Pixel(float((P>>16)&255)+Tone[I],float((P>>8)&255)+Tone[I],float(P&255)+Tone[I]);
			}
		}

		// The folds and the worn rim alone, as a see-through picture that lies
		// still while the sheet is dragged under it.
		static void Wear(int W, int H, std::vector<std::uint32_t>& Out)
		{
			std::vector<float> Tone;
			WearTone(W,H,Tone);
			Out.resize(Tone.size());
			for (std::size_t I=0; I<Tone.size(); ++I)
			{
				const float V = Tone[I];
				const std::uint32_t A = std::uint32_t(std::clamp(V<0.f ? -V/190.f : V/70.f,0.f,1.f)*255.f+.5f);
				Out[I] = (A<<24)|(V<0.f ? 0u : 0xffffffu);
			}
		}

		// A short pen stroke, softened at the edge.
		static void Stroke(std::vector<std::uint32_t>& Out, int W, int H,
			double X0, double Y0, double X1, double Y1, float Alpha, float Width, FInkColour Pen={58,50,44})
		{
			const int L = std::max(0,int(std::floor(std::min(X0,X1)-Width-1))), R = std::min(W-1,int(std::ceil(std::max(X0,X1)+Width+1)));
			const int T = std::max(0,int(std::floor(std::min(Y0,Y1)-Width-1))), B = std::min(H-1,int(std::ceil(std::max(Y0,Y1)+Width+1)));
			const double Dx = X1-X0, Dy = Y1-Y0, Len2 = std::max(1.0e-6,Dx*Dx+Dy*Dy);
			for (int Y=T; Y<=B; ++Y)
			for (int X=L; X<=R; ++X)
			{
				const double S = std::clamp(((X+.5-X0)*Dx+(Y+.5-Y0)*Dy)/Len2,0.0,1.0);
				const double Ex = X+.5-(X0+Dx*S), Ey = Y+.5-(Y0+Dy*S);
				const float D = float(std::sqrt(Ex*Ex+Ey*Ey));
				const float A = Alpha*std::clamp(Width*.5f+.5f-D,0.f,1.f);
				if (A>0.f) Ink(Out[std::size_t(Y)*W+X],A,Pen);
			}
		}

	private:
		static constexpr int PaperSide = 512;   // a power of two: the grain wraps
		static constexpr int WarpStep  = 8;

		static float Smooth(float Lo, float Hi, float V)
		{
			const float T = std::clamp((V-Lo)/(Hi-Lo),0.f,1.f);
			return T*T*(3.f-2.f*T);
		}
		static std::uint32_t Pixel(float R, float G, float B)
		{
			const auto C = [](float V) { return std::uint32_t(std::clamp(V,0.f,255.f)+.5f); };
			return 0xff000000u|(C(R)<<16)|(C(G)<<8)|C(B);
		}
		static void Ink(std::uint32_t& P, float A, FInkColour Pen={58,50,44})
		{
			const float R = float((P>>16)&255), G = float((P>>8)&255), B = float(P&255);
			P = Pixel(R+(Pen.R-R)*A,G+(Pen.G-G)*A,B+(Pen.B-B)*A);
		}
		static double Lattice(int X, int Y, std::uint32_t Salt)
		{
			return Unit(Hash(std::uint32_t(X),std::uint32_t(Y),Salt))*2.0-1.0;
		}
		static double Noise(double X, double Y, std::uint32_t Salt)
		{
			const int Ix = int(std::floor(X)), Iy = int(std::floor(Y));
			double Fx = X-Ix, Fy = Y-Iy;
			Fx = Fx*Fx*(3-2*Fx); Fy = Fy*Fy*(3-2*Fy);
			const double A = Lattice(Ix,Iy,Salt), B = Lattice(Ix+1,Iy,Salt), C = Lattice(Ix,Iy+1,Salt), D = Lattice(Ix+1,Iy+1,Salt);
			return (A+(B-A)*Fx)*(1-Fy)+(C+(D-C)*Fx)*Fy;
		}

		void WarpRow(const FView& View, double N)
		{
			for (std::size_t I=0; I<WarpAcross.size(); ++I)
			{
				const double E = View.EastAt(double(I)*WarpStep+0.5);
				WarpAcross[I] = {Noise(E/70.0,N/70.0,11u)*38.0+Noise(E/23.0,N/23.0,13u)*11.0,
					Noise(E/70.0,N/70.0,17u)*38.0+Noise(E/23.0,N/23.0,19u)*11.0};
			}
		}

		void MakePaper()
		{
			PaperTone.resize(std::size_t(PaperSide)*PaperSide);
			for (int Y=0; Y<PaperSide; ++Y)
			for (int X=0; X<PaperSide; ++X)
			{
				const double Cloud = Noise(X/61.0,Y/47.0,101u)*3.2+Noise(X/17.0,Y/19.0,103u)*1.8;
				const double Fibre = Noise(X/9.0,Y/1.6,107u)*1.5+Noise(X/1.7,Y/11.0,109u)*1.1;
				const double Fleck = Hash(std::uint32_t(X),std::uint32_t(Y),113u)%997u==0u ? -16.0 : 0.0;
				PaperTone[std::size_t(Y)*PaperSide+X] = float(Cloud+Fibre+Fleck);
			}
		}

		// Marks every square of the sheet that is in view. Neighbours share
		// their rounded edge, so there is never a gap between two squares; far
		// out a square still covers one pixel, so a narrow trail stays a line.
		void Splat(const FGround& Ground, const FView& View, int Layers)
		{
			const int W = View.W, H = View.H;
			Known.assign(std::size_t(W)*H,0);
			Walked.assign(std::size_t(W)*H,0);
			for (const auto& Pair : Ground.All())
			{
				const double Bx = double(KeyX(Pair.first))*BlockM, By = double(KeyY(Pair.first))*BlockM;
				const double Left = View.PxOf(EastOf(Bx+BlockM)), Right = View.PxOf(EastOf(Bx));
				const double Top = View.PyOf(NorthOf(By+BlockM)), Bottom = View.PyOf(NorthOf(By));
				if (Right<0 || Bottom<0 || Left>=W || Top>=H) continue;
				for (int Bit=0; Bit<BlockSide*BlockSide; ++Bit)
				{
					const bool bOwn = (Layers&WalkedLayer) && Pair.second.IsWalked(Bit);
					if (!bOwn && !((Layers&ScoutLayer) && Pair.second.IsScouted(Bit))) continue;
					const double X = Bx+(Bit&15)*SquareM, Y = By+(Bit>>4)*SquareM;
					const int L = int(std::floor(View.PxOf(EastOf(X+SquareM)))), R = std::max(L+1,int(std::floor(View.PxOf(EastOf(X)))));
					const int T = int(std::floor(View.PyOf(NorthOf(Y+SquareM)))), B = std::max(T+1,int(std::floor(View.PyOf(NorthOf(Y)))));
					for (int Py=std::max(0,T); Py<std::min(H,B); ++Py)
					for (int Px=std::max(0,L); Px<std::min(W,R); ++Px)
					{
						Known[std::size_t(Py)*W+Px] = 255;
						if (bOwn) Walked[std::size_t(Py)*W+Px] = 255;
					}
				}
			}
		}

		// Two passes of a running mean, along rows and then down columns. The
		// columns are summed a row at a time, which keeps to the cache.
		void Blur(std::vector<std::uint8_t>& Mask, int W, int H, int R)
		{
			Scratch.resize(Mask.size());
			Sums.resize(std::size_t(W));
			const std::uint32_t Share = 65536u/std::uint32_t(2*R+1)+1u;
			for (int Pass=0; Pass<2; ++Pass)
			{
				for (int Y=0; Y<H; ++Y)
				{
					const std::uint8_t* From = &Mask[std::size_t(Y)*W];
					std::uint8_t* To = &Scratch[std::size_t(Y)*W];
					std::uint32_t Sum = 0;
					for (int I=-R; I<=R; ++I) Sum += From[std::clamp(I,0,W-1)];
					for (int X=0; X<W; ++X)
					{
						To[X] = std::uint8_t(std::min(255u,(Sum*Share)>>16));
						Sum += From[std::min(W-1,X+R+1)];
						Sum -= From[std::max(0,X-R)];
					}
				}
				std::fill(Sums.begin(),Sums.end(),0u);
				for (int I=-R; I<=R; ++I) AddRow(Scratch,std::clamp(I,0,H-1),W,1u);
				for (int Y=0; Y<H; ++Y)
				{
					std::uint8_t* To = &Mask[std::size_t(Y)*W];
					for (int X=0; X<W; ++X) To[X] = std::uint8_t(std::min(255u,(Sums[std::size_t(X)]*Share)>>16));
					AddRow(Scratch,std::min(H-1,Y+R+1),W,1u);
					AddRow(Scratch,std::max(0,Y-R),W,0u-1u);
				}
			}
		}
		void AddRow(const std::vector<std::uint8_t>& From, int Y, int W, std::uint32_t Times)
		{
			const std::uint8_t* Row = &From[std::size_t(Y)*W];
			for (int X=0; X<W; ++X) Sums[std::size_t(X)] += Times*Row[X];   // Times is 1 or -1
		}

		static void Grid(const FView& View, std::vector<std::uint32_t>& Out)
		{
			const double Step = RoundStep(View.MetresPerPixel*62.0);
			for (double E=std::ceil(View.EastAt(0)/Step)*Step; E<View.EastAt(View.W); E+=Step)
			{
				const int X = int(View.PxOf(E));
				if (X<0 || X>=View.W) continue;
				for (int Y=0; Y<View.H; ++Y) Ink(Out[std::size_t(Y)*View.W+X],.10f);
			}
			for (double N=std::ceil(View.NorthAt(View.H)/Step)*Step; N<View.NorthAt(0); N+=Step)
			{
				const int Y = int(View.PyOf(N));
				if (Y<0 || Y>=View.H) continue;
				for (int X=0; X<View.W; ++X) Ink(Out[std::size_t(Y)*View.W+X],.10f);
			}
		}

		void Signs(const FView& View, const FCells& Cells, std::vector<std::uint32_t>& Out) const
		{
			// The signs keep their size and their distance on paper; which spot
			// of the ground carries one only changes when the scale doubles.
			double Step = 16.0;
			while (Step/View.MetresPerPixel<25.0) Step *= 2.0;
			const int E0 = int(std::floor(View.EastAt(0)/Step)), E1 = int(std::floor(View.EastAt(View.W)/Step));
			const int N0 = int(std::floor(View.NorthAt(View.H)/Step)), N1 = int(std::floor(View.NorthAt(0)/Step));
			for (int N=N0; N<=N1; ++N)
			for (int E=E0; E<=E1; ++E)
			{
				const std::uint32_t H = Hash(std::uint32_t(E),std::uint32_t(N),std::uint32_t(Step));
				if (H%100u<26u) continue;
				const double Em = (E+.5+.34*(Unit(Mix(H+1u))*2-1))*Step, Nm = (N+.5+.34*(Unit(Mix(H+2u))*2-1))*Step;
				const double X = View.PxOf(Em), Y = View.PyOf(Nm);
				if (X<6 || Y<6 || X>=View.W-6 || Y>=View.H-6) continue;
				if (Known[std::size_t(int(Y))*View.W+int(X)]<215) continue;
				const FCountry& C = Countries[std::min<int>(CountryCount-1,Cells.At(WorldXOf(Em),WorldYOf(Nm)))];
				Draw(C.Sign,X,Y,5.8+2.0*Unit(Mix(H+3u)),Out,View.W,View.H);
			}
		}

		static void Draw(ESign Sign, double X, double Y, double S, std::vector<std::uint32_t>& Out, int W, int H)
		{
			const auto L = [&](double Ax, double Ay, double Bx, double By, float A=.42f)
			{
				Stroke(Out,W,H,X+Ax*S,Y+Ay*S,X+Bx*S,Y+By*S,A,1.05f);
			};
			switch (Sign)
			{
			case ESign::Cracks:  L(-1,.3,-.1,0); L(-.1,0,.5,-.6); L(-.1,0,.8,.5); break;
			case ESign::Grass:   L(-.6,.5,-.3,-.5); L(0,.5,.3,-.6); L(.6,.5,.9,-.4); break;
			case ESign::Ripples: L(-1,0,-.5,-.3); L(-.5,-.3,0,0); L(0,0,.5,-.3); L(.5,-.3,1,0); break;
			case ESign::Bowl:    L(-.9,-.2,-.5,.35); L(-.5,.35,.5,.35); L(.5,.35,.9,-.2); break;
			case ESign::Waves:   L(-.9,-.3,.2,-.3); L(-.3,.25,.9,.25); break;
			case ESign::Reeds:   L(-.8,.5,.8,.5); L(-.4,.5,-.5,-.4); L(0,.5,0,-.7); L(.4,.5,.55,-.35); break;
			case ESign::Zigzag:  L(-.9,.4,-.3,-.4); L(-.3,-.4,.2,.4); L(.2,.4,.9,-.4); break;
			case ESign::Dune:    L(-1,.3,-.3,-.3); L(-.3,-.3,.3,-.25); L(.3,-.25,1,.35); break;
			case ESign::Moss:    L(-.6,.2,-.45,.2,.55f); L(.1,-.35,.25,-.35,.55f); L(.55,.3,.7,.3,.55f); break;
			case ESign::Ridge:   L(-1,.5,0,-.6); L(0,-.6,1,.5); L(.25,-.3,.05,.3); L(.6,.08,.45,.5); break;
			case ESign::Peak:    L(-.9,.6,-.1,-.8); L(-.1,-.8,.9,.6); L(-.1,-.8,.1,-.1); break;
			case ESign::Frost:   L(-.6,0,.6,0); L(-.3,-.5,.3,.5); L(.3,-.5,-.3,.5); break;
			case ESign::Canyon:  L(-.9,-.6,-.2,.0); L(-.2,.0,-.5,.7); L(.1,-.7,.45,.0); L(.45,.0,.2,.7); break;
			case ESign::Slope:   L(-.9,-.3,.9,-.3); L(-.6,-.3,-.75,.35); L(-.1,-.3,-.25,.35); L(.4,-.3,.25,.35); break;
			case ESign::Cross:   L(-.55,-.55,.55,.55); L(.55,-.55,-.55,.55); break;
			default: break;
			}
		}

		// It has been folded twice and lived in a pocket: how much lighter or
		// darker that leaves each spot.
		static void WearTone(int W, int H, std::vector<float>& Tone)
		{
			Tone.assign(std::size_t(W)*H,0.f);
			const auto Crease = [](int D) { return D<0 ? -2.5f*(4+D) : D==0 ? 9.f : 2.f*(4-D); };
			for (int D=-3; D<=3; ++D)
			{
				for (int Fold=1; Fold<=2; ++Fold)
				{
					const int X = W*Fold/3+D;
					if (X>=0 && X<W) for (int Y=0; Y<H; ++Y) Tone[std::size_t(Y)*W+X] += Crease(D);
				}
				const int Y = H/2+D;
				if (Y>=0 && Y<H) for (int X=0; X<W; ++X) Tone[std::size_t(Y)*W+X] += Crease(D);
			}
			for (int Y=0; Y<H; ++Y) for (int X=0; X<W; ++X)
			{
				const int Rim = std::min(std::min(X,W-1-X),std::min(Y,H-1-Y));
				if (Rim<26) Tone[std::size_t(Y)*W+X] -= .55f*float(26-Rim);
			}
		}

		std::vector<std::uint8_t> Known, Walked, Scratch;
		std::vector<std::uint32_t> Sums;
		std::vector<float> PaperTone;
		std::vector<FSpot> WarpAcross;
	};
}
