#pragma once

// The map's arithmetic: what a walk shows, how sheets are joined at the
// board, where scouts go and what the trip costs them. No engine headers:
// Tools/Tests/map_rules.cpp runs exactly this code. The paper itself is
// painted by QRMapPaint.h.
//
// Design (GDD 15, Encyclopedia 18.7): the map only holds ground somebody
// has walked. Scouts' ground is a layer of its own, joined to the base
// sheet at the cartography board and only once the scout is back. No live
// tracking, no remote updates, marks are set by hand.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace QRMap
{
	// ── Numbers ──────────────────────────────────────────────────
	constexpr int    SquareM      = 16;                  // one square of the sheet
	constexpr int    BlockSide    = 16;                  // squares along a block
	constexpr int    BlockM       = SquareM*BlockSide;   // 256 m
	constexpr double WalkRevealM  = 30.0;                // MapPlayerRevealRadiusMeters
	constexpr double ScoutRevealM = 60.0;                // MapScoutRevealRadiusMeters
	constexpr double PlaceSightM  = 60.0;                // come this close and the place is on your sheet
	constexpr double CampSightM   = 250.0;               // smoke and walls show from further off
	constexpr double ScoutSightM  = 150.0;               // a scout looks around properly
	constexpr int    MaxPins      = 40;                  // set by hand, per sheet
	constexpr int    MaxMarks     = 400;                 // everything on one sheet
	constexpr int    MaxReports   = 24;                  // cards kept on the board
	constexpr int    MaxRemoved   = 64;                  // rubbed-out marks still remembered
	constexpr double SameSpotM    = 25.0;                // two pins of a kind this close are one
	constexpr int    ReportSquares = 60;                 // walking home with this much new ground is a report too

	// ── Directions ───────────────────────────────────────────────
	// The top of the sheet is +Y: the sun comes up over the right edge and
	// goes down over the left one.
	constexpr double EastOf(double WorldX)   { return -WorldX; }
	constexpr double NorthOf(double WorldY)  { return WorldY; }
	constexpr double WorldXOf(double East)   { return -East; }
	constexpr double WorldYOf(double North)  { return North; }

	inline double BearingDeg(double East, double North)
	{
		const double Deg = std::atan2(East,North)*180.0/3.14159265358979323846;
		return Deg<0.0 ? Deg+360.0 : Deg;
	}

	inline const char* Compass(double Deg)
	{
		static const char* const Names[8] = {"north","north-east","east","south-east",
			"south","south-west","west","north-west"};
		const int I = int(std::floor(Deg/45.0+0.5));
		return Names[((I%8)+8)%8];
	}

	// Distances people say: 40 m, 350 m, 2.3 km.
	inline int SpokenMetres(double Metres)
	{
		const double Step = Metres<100.0 ? 10.0 : Metres<1000.0 ? 50.0 : 100.0;
		return int(std::floor(Metres/Step+0.5)*Step);
	}

	// ── Small hash, the same on every machine ────────────────────
	constexpr std::uint32_t Mix(std::uint32_t H)
	{
		H ^= H>>16; H *= 0x85ebca6bu; H ^= H>>13; H *= 0xc2b2ae35u; H ^= H>>16;
		return H;
	}
	constexpr std::uint32_t Hash(std::uint32_t A, std::uint32_t B, std::uint32_t C=0)
	{
		return Mix(Mix(Mix(A+0x9e3779b9u)^(B+0x7f4a7c15u))^(C+0x94d049bbu));
	}
	constexpr double Unit(std::uint32_t H) { return double(H>>8)/16777216.0; }

	// ── Ground ───────────────────────────────────────────────────
	inline int SquareOf(double Metres) { return int(std::floor(Metres/double(SquareM))); }
	constexpr int BlockOf(int Square) { return Square>>4; }      // floors, below zero too
	constexpr int InBlock(int Square) { return Square&15; }

	using FBlockKey = std::int64_t;
	constexpr FBlockKey KeyOf(int BlockX, int BlockY)
	{
		return FBlockKey((std::uint64_t(std::uint32_t(BlockX))<<32) | std::uint64_t(std::uint32_t(BlockY)));
	}
	constexpr int KeyX(FBlockKey K) { return int(std::int32_t(std::uint32_t(std::uint64_t(K)>>32))); }
	constexpr int KeyY(FBlockKey K) { return int(std::int32_t(std::uint32_t(std::uint64_t(K)))); }

	struct FBlock
	{
		std::uint64_t Walked[4]  = {};
		std::uint64_t Scouted[4] = {};

		static constexpr int BitOf(int Sx, int Sy) { return InBlock(Sy)*BlockSide+InBlock(Sx); }
		bool IsWalked(int Bit) const { return (Walked[Bit>>6]>>(Bit&63))&1u; }
		bool IsScouted(int Bit) const { return (Scouted[Bit>>6]>>(Bit&63))&1u; }
		bool IsKnown(int Bit) const  { return ((Walked[Bit>>6]|Scouted[Bit>>6])>>(Bit&63))&1u; }
		int  Count() const
		{
			int N = 0;
			for (int I=0; I<4; ++I) N += std::popcount(Walked[I]|Scouted[I]);
			return N;
		}
	};

	// Everything one sheet knows of the ground: two layers of squares.
	class FGround
	{
	public:
		using FBlocks = std::unordered_map<FBlockKey,FBlock>;

		const FBlocks& All() const { return Blocks; }
		bool IsEmpty() const { return Blocks.empty(); }
		void Clear() { Blocks.clear(); }

		bool Knows(double Xm, double Ym) const
		{
			const int Sx = SquareOf(Xm), Sy = SquareOf(Ym);
			const auto It = Blocks.find(KeyOf(BlockOf(Sx),BlockOf(Sy)));
			return It!=Blocks.end() && It->second.IsKnown(FBlock::BitOf(Sx,Sy));
		}

		int Squares() const
		{
			int N = 0;
			for (const auto& Pair : Blocks) N += Pair.second.Count();
			return N;
		}
		double SquareKm() const { return double(Squares())*SquareM*SquareM/1.0e6; }

		// Opens the squares whose middle lies within RadiusM. Returns how many
		// nobody knew before; blocks that changed are added to Touched.
		int Reveal(double Xm, double Ym, double RadiusM, bool bScout, std::vector<FBlockKey>* Touched=nullptr)
		{
			int Fresh = 0;
			const double R2 = RadiusM*RadiusM;
			const int X0 = SquareOf(Xm-RadiusM), X1 = SquareOf(Xm+RadiusM);
			const int Y0 = SquareOf(Ym-RadiusM), Y1 = SquareOf(Ym+RadiusM);
			for (int Sy=Y0; Sy<=Y1; ++Sy)
			for (int Sx=X0; Sx<=X1; ++Sx)
			{
				const double Dx = (Sx+0.5)*SquareM-Xm, Dy = (Sy+0.5)*SquareM-Ym;
				if (Dx*Dx+Dy*Dy>R2) continue;
				const FBlockKey Key = KeyOf(BlockOf(Sx),BlockOf(Sy));
				FBlock& B = Blocks[Key];
				const int Bit = FBlock::BitOf(Sx,Sy);
				std::uint64_t* Layer = bScout ? B.Scouted : B.Walked;
				const std::uint64_t Mask = std::uint64_t(1)<<(Bit&63);
				if (Layer[Bit>>6]&Mask) continue;
				if (!B.IsKnown(Bit)) ++Fresh;
				Layer[Bit>>6] |= Mask;
				if (Touched && std::find(Touched->begin(),Touched->end(),Key)==Touched->end()) Touched->push_back(Key);
			}
			return Fresh;
		}

		// Joins another sheet to this one, layer by layer. Returns the squares
		// this sheet didn't know.
		int Join(const FGround& Other, std::vector<FBlockKey>* Touched=nullptr)
		{
			int Fresh = 0;
			for (const auto& Pair : Other.Blocks) Fresh += JoinBlock(Pair.first,Pair.second,Touched);
			return Fresh;
		}

		int JoinBlock(FBlockKey Key, const FBlock& From, std::vector<FBlockKey>* Touched=nullptr)
		{
			FBlock& B = Blocks[Key];
			const int Before = B.Count();
			bool bChanged = false;
			for (int I=0; I<4; ++I)
			{
				bChanged |= (From.Walked[I]&~B.Walked[I])!=0 || (From.Scouted[I]&~B.Scouted[I])!=0;
				B.Walked[I]  |= From.Walked[I];
				B.Scouted[I] |= From.Scouted[I];
			}
			if (bChanged && Touched && std::find(Touched->begin(),Touched->end(),Key)==Touched->end()) Touched->push_back(Key);
			return B.Count()-Before;
		}

		std::vector<FBlockKey> Keys() const
		{
			std::vector<FBlockKey> Out;
			Out.reserve(Blocks.size());
			for (const auto& Pair : Blocks) Out.push_back(Pair.first);
			std::sort(Out.begin(),Out.end());   // the same file whatever the hash order
			return Out;
		}

		// One flat record for saves and for the wire: a version byte, then per
		// block X and Y (16 bits each), which layers follow, and 32 bytes each.
		void Pack(const std::vector<FBlockKey>& Which, std::vector<std::uint8_t>& Out) const
		{
			Out.clear();
			Out.push_back(PackVersion);
			for (const FBlockKey Key : Which)
			{
				const auto It = Blocks.find(Key);
				if (It==Blocks.end()) continue;
				const FBlock& B = It->second;
				std::uint8_t Flags = 0;
				for (int I=0; I<4; ++I) { Flags |= B.Walked[I] ? 1 : 0; Flags |= B.Scouted[I] ? 2 : 0; }
				if (!Flags) continue;
				PutShort(Out,KeyX(Key));
				PutShort(Out,KeyY(Key));
				Out.push_back(Flags);
				if (Flags&1) PutLayer(Out,B.Walked);
				if (Flags&2) PutLayer(Out,B.Scouted);
			}
		}

		// Adds a packed record to this sheet. A cut-off or foreign record adds
		// what could be read and answers false.
		bool Unpack(const std::uint8_t* Data, std::size_t Size, std::vector<FBlockKey>* Touched=nullptr)
		{
			if (Size==0) return true;
			if (!Data || Data[0]!=PackVersion) return false;
			std::size_t At = 1;
			while (At<Size)
			{
				if (Size-At<5) return false;
				const int X = GetShort(Data+At), Y = GetShort(Data+At+2);
				const std::uint8_t Flags = Data[At+4];
				At += 5;
				const std::size_t Need = std::size_t(32)*(((Flags&1) ? 1 : 0)+((Flags&2) ? 1 : 0));
				if (!Need || (Flags&~3) || Size-At<Need) return false;
				FBlock B;
				if (Flags&1) { GetLayer(Data+At,B.Walked);  At += 32; }
				if (Flags&2) { GetLayer(Data+At,B.Scouted); At += 32; }
				JoinBlock(KeyOf(X,Y),B,Touched);
			}
			return true;
		}

	private:
		static constexpr std::uint8_t PackVersion = 1;

		static void PutShort(std::vector<std::uint8_t>& Out, int V)
		{
			const std::uint16_t U = std::uint16_t(std::int16_t(std::clamp(V,-32768,32767)));
			Out.push_back(std::uint8_t(U&255));
			Out.push_back(std::uint8_t(U>>8));
		}
		static int GetShort(const std::uint8_t* P) { return std::int16_t(std::uint16_t(P[0]|(P[1]<<8))); }
		static void PutLayer(std::vector<std::uint8_t>& Out, const std::uint64_t* Layer)
		{
			for (int I=0; I<4; ++I) for (int B=0; B<8; ++B) Out.push_back(std::uint8_t(Layer[I]>>(B*8)));
		}
		static void GetLayer(const std::uint8_t* P, std::uint64_t* Layer)
		{
			for (int I=0; I<4; ++I)
			{
				Layer[I] = 0;
				for (int B=0; B<8; ++B) Layer[I] |= std::uint64_t(P[I*8+B])<<(B*8);
			}
		}

		FBlocks Blocks;
	};

	// Calls Fn(X, Y) for the middle of every square From knows and Base does not.
	template <class TFn>
	void EachNew(const FGround& From, const FGround& Base, TFn&& Fn)
	{
		for (const auto& Pair : From.All())
		{
			const auto Old = Base.All().find(Pair.first);
			for (int Bit=0; Bit<BlockSide*BlockSide; ++Bit)
			{
				if (!Pair.second.IsKnown(Bit) || (Old!=Base.All().end() && Old->second.IsKnown(Bit))) continue;
				Fn((KeyX(Pair.first)*BlockSide+(Bit&15)+0.5)*SquareM,(KeyY(Pair.first)*BlockSide+(Bit>>4)+0.5)*SquareM);
			}
		}
	}

	// ── Marks ────────────────────────────────────────────────────
	enum class EMark : std::uint8_t
	{
		// Found by being there.
		Home, Cradle, Wreck, Camp, Remnant, Landmark, Cave, Water,
		// Set by hand.
		PinShelter, PinWater, PinFood, PinOre, PinDanger, PinScout,
		Count
	};
	constexpr int  MarkCount = int(EMark::Count);
	constexpr bool IsPin(EMark K) { return K>=EMark::PinShelter && K<EMark::Count; }

	inline const char* MarkName(EMark K)
	{
		switch (K)
		{
		case EMark::Home:       return "Our camp";
		case EMark::Cradle:     return "Cradle 614";
		case EMark::Wreck:      return "Wreck";
		case EMark::Camp:       return "Other people's camp";
		case EMark::Remnant:    return "Remnant site";
		case EMark::Landmark:   return "Landmark";
		case EMark::Cave:       return "Cave";
		case EMark::Water:      return "Water";
		case EMark::PinShelter: return "Shelter";
		case EMark::PinWater:   return "Good water";
		case EMark::PinFood:    return "Food";
		case EMark::PinOre:     return "Ore";
		case EMark::PinDanger:  return "Danger";
		case EMark::PinScout:   return "Scout here";
		default:                return "Mark";
		}
	}

	enum EMarkFlag : std::uint8_t
	{
		FromScout = 1,   // copied from a report card; read-only
		Rumour    = 2,   // somebody said so; somewhere in the ring
	};

	// The same thing found twice gets the same number, on every machine.
	inline std::int32_t MarkId(EMark Kind, double Xm, double Ym)
	{
		const std::uint32_t H = Hash(std::uint32_t(Kind)+1u,
			std::uint32_t(std::int32_t(std::floor(Xm/4.0+0.5))),std::uint32_t(std::int32_t(std::floor(Ym/4.0+0.5))));
		return std::int32_t(H&0x7fffffffu)|1;
	}

	// ── Scouts ───────────────────────────────────────────────────
	constexpr int Sectors = 16;

	enum class EReach : std::uint8_t { Near, Far, Distant, Count };
	constexpr double ReachM(EReach R)     { return R==EReach::Near ? 900.0 : R==EReach::Far ? 1800.0 : 3600.0; }
	constexpr double ReachHours(EReach R) { return R==EReach::Near ? 10.0 : R==EReach::Far ? 24.0 : 48.0; }
	constexpr double ReachRisk(EReach R)  { return R==EReach::Near ? 0.04 : R==EReach::Far ? 0.08 : 0.12; }

	// How far a scout trusts themselves to go, by practice (QRWork::Level).
	constexpr EReach MaxReach(int Level) { return Level<2 ? EReach::Near : Level<5 ? EReach::Far : EReach::Distant; }

	// Practice halves the risk by level 8; a camp of strangers near the way
	// adds to it.
	constexpr double HurtChance(EReach R, int Level, bool bNearStrangers, double Weather=0.0)
	{
		const double Skill = 1.0-0.06*double(Level<0 ? 0 : Level>8 ? 8 : Level);
		return (ReachRisk(R)+(bNearStrangers ? 0.06 : 0.0)+Weather)*Skill;
	}

	// They leave between first light and noon, so a near trip is home the
	// same evening. Progress 0 is dawn, .25 noon, .5 dusk.
	constexpr double LeaveUntil = 0.25;
	constexpr bool CanLeave(double DayProgress) { return DayProgress>=0.0 && DayProgress<LeaveUntil; }
	constexpr double HoursToDawn(double DayProgress) { return (1.0-DayProgress)*24.0; }

	struct FSpot { double X = 0.0, Y = 0.0; };

	inline FSpot SectorDir(double Sector)
	{
		const double A = Sector*(2.0*3.14159265358979323846/Sectors);
		return {WorldXOf(std::sin(A)), WorldYOf(std::cos(A))};   // 0 = north, clockwise
	}

	// Out on one side of the line and home on the other. T runs 0..1. The way
	// bends back at the edge of the habitable ground.
	inline FSpot TripPoint(double HomeX, double HomeY, double Sector, double Reach, double T, double PlayableM)
	{
		const FSpot D = SectorDir(Sector);
		const double Along = Reach*(1.0-std::fabs(2.0*T-1.0));
		const double Across = 0.22*Reach*std::sin(2.0*3.14159265358979323846*T);
		FSpot P{HomeX+D.X*Along-D.Y*Across, HomeY+D.Y*Along+D.X*Across};
		const double R = std::sqrt(P.X*P.X+P.Y*P.Y);
		if (PlayableM>0.0 && R>PlayableM) { P.X *= PlayableM/R; P.Y *= PlayableM/R; }
		return P;
	}

	// How much of a trip that way would be old news, 0..1. Ground outside the
	// habitable circle counts as old: nobody is sent there.
	inline double KnownShare(const FGround& Ground, double HomeX, double HomeY, double Sector, double Reach, double PlayableM)
	{
		const FSpot D = SectorDir(Sector);
		constexpr int Steps = 24;
		int Old = 0;
		for (int I=0; I<Steps; ++I)
		{
			const double T = (I+0.5)/Steps;
			const double Along = Reach*(1.0-std::fabs(2.0*T-1.0));
			const double Across = 0.22*Reach*std::sin(2.0*3.14159265358979323846*T);
			const double X = HomeX+D.X*Along-D.Y*Across, Y = HomeY+D.Y*Along+D.X*Across;
			if ((PlayableM>0.0 && X*X+Y*Y>PlayableM*PlayableM) || Ground.Knows(X,Y)) ++Old;
		}
		return double(Old)/Steps;
	}

	// The way with the most blank paper. Busy has one bit per way another
	// scout is already on. -1 when everything that far is known.
	inline int PickSector(const FGround& Ground, double HomeX, double HomeY, double Reach, double PlayableM,
		std::uint32_t Busy, std::uint32_t Seed)
	{
		int Best = -1;
		double BestScore = 0.80;   // four fifths known is not worth a day
		for (int S=0; S<Sectors; ++S)
		{
			double Score = KnownShare(Ground,HomeX,HomeY,S,Reach,PlayableM);
			if (Score>=0.80) continue;
			if (Busy&(1u<<S)) continue;
			if (Busy&(1u<<((S+1)%Sectors))) Score += 0.15;
			if (Busy&(1u<<((S+Sectors-1)%Sectors))) Score += 0.15;
			Score += 0.05*Unit(Hash(Seed,std::uint32_t(S),0x5c0u));
			if (Best<0 || Score<BestScore) { Best = S; BestScore = Score; }
		}
		return Best;
	}

	// The way and the distance to a pinned spot; short pins still get a walk.
	inline double SectorTo(double HomeX, double HomeY, double X, double Y)
	{
		return BearingDeg(EastOf(X)-EastOf(HomeX),NorthOf(Y)-NorthOf(HomeY))/360.0*Sectors;
	}
	constexpr EReach ReachFor(double Metres)
	{
		return Metres<=ReachM(EReach::Near) ? EReach::Near : Metres<=ReachM(EReach::Far) ? EReach::Far : EReach::Distant;
	}

	// Opens everything a finished trip saw. Returns the new squares.
	inline int WalkTrip(FGround& Ground, double HomeX, double HomeY, double Sector, double Reach, double PlayableM,
		std::vector<FSpot>* Way=nullptr)
	{
		int Fresh = 0;
		const int Steps = std::max(8,int(Reach*2.6/32.0));
		for (int I=0; I<=Steps; ++I)
		{
			const FSpot P = TripPoint(HomeX,HomeY,Sector,Reach,double(I)/Steps,PlayableM);
			Fresh += Ground.Reveal(P.X,P.Y,ScoutRevealM,true);
			if (Way) Way->push_back(P);
		}
		return Fresh;
	}

	inline double DistanceTo(const std::vector<FSpot>& Way, double X, double Y)
	{
		double Best = 1.0e18;
		for (const FSpot& P : Way) Best = std::min(Best,(P.X-X)*(P.X-X)+(P.Y-Y)*(P.Y-Y));
		return std::sqrt(Best);
	}
}
