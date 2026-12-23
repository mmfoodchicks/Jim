#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// A cave one can walk into: rooms and ways, the rock around them, and the
// skin over both. The ground of the world is a sheet without holes, so a cave
// is hollow rock standing on it, not a hole in it: one goes in at ground
// level, and up inside.
//
// Metres, the middle of the rock at 0, 0, the mouth towards -X, the ground at
// z = 0. The same number always gives the same cave: the host and every guest
// build it for themselves.
//
// The design names the place (CaveMouthDeepVein: ore, ambush, bad air) and
// cave-ins, not the sizes: all numbers here are ours. No engine types:
// Tools/Tests/cave_rules.cpp runs this file as it is.
namespace QRCave
{
	struct FPoint { double X = 0.0, Y = 0.0, Z = 0.0; };

	inline double Rand(std::uint32_t Seed, std::uint32_t A, std::uint32_t B = 0, std::uint32_t C = 0)
	{
		std::uint32_t H = Seed * 0x9E3779B1u ^ A * 0x85EBCA77u ^ B * 0xC2B2AE3Du ^ C * 0x27D4EB2Fu;
		H ^= H >> 15; H *= 0x2C1B3C6Du;
		H ^= H >> 12; H *= 0x297A2D39u;
		H ^= H >> 15;
		return double(H) / 4294967296.0;
	}
	inline double Fade(double T) { T = std::clamp(T, 0.0, 1.0); return T * T * (3.0 - 2.0 * T); }

	// Smooth noise, 0..1, one hill every Every metres.
	inline double Noise(std::uint32_t Seed, const FPoint& P, double Every)
	{
		const double X = P.X / Every, Y = P.Y / Every, Z = P.Z / Every;
		const double Fx = std::floor(X), Fy = std::floor(Y), Fz = std::floor(Z);
		const double U = Fade(X - Fx), V = Fade(Y - Fy), W = Fade(Z - Fz);
		const auto At = [&](int I, int J, int K)
		{
			return Rand(Seed, std::uint32_t(int(Fx) + I + 40000), std::uint32_t(int(Fy) + J + 40000), std::uint32_t(int(Fz) + K + 40000));
		};
		const auto Mix = [](double A, double B, double T) { return A + (B - A) * T; };
		return Mix(Mix(Mix(At(0, 0, 0), At(1, 0, 0), U), Mix(At(0, 1, 0), At(1, 1, 0), U), V),
			Mix(Mix(At(0, 0, 1), At(1, 0, 1), U), Mix(At(0, 1, 1), At(1, 1, 1), U), V), W);
	}

	// How far from the nearest of many points strewn about: 0 in the middle of a
	// block, about 1 in the crease between two.
	inline double Blocks(std::uint32_t Seed, const FPoint& P, double Every)
	{
		const double X = P.X / Every, Y = P.Y / Every, Z = P.Z / Every;
		const int Fx = int(std::floor(X)), Fy = int(std::floor(Y)), Fz = int(std::floor(Z));
		double Near = 9.0;
		for (int K = Fz - 1; K <= Fz + 1; ++K)
			for (int J = Fy - 1; J <= Fy + 1; ++J)
				for (int I = Fx - 1; I <= Fx + 1; ++I)
				{
					const std::uint32_t A = std::uint32_t(I + 40000), B = std::uint32_t(J + 40000), C = std::uint32_t(K + 40000);
					const double Dx = I + Rand(Seed, A, B, C) - X, Dy = J + Rand(Seed ^ 1u, A, B, C) - Y, Dz = K + Rand(Seed ^ 2u, A, B, C) - Z;
					Near = std::min(Near, Dx * Dx + Dy * Dy + Dz * Dz);
				}
		return std::sqrt(Near);
	}

	// ── The plan ─────────────────────────────────────────────────
	enum class ERoom : unsigned char { Hall, Side, Ledge, Deep, Pocket };
	constexpr int MostRooms = 5;
	enum class ESize : unsigned char { Den, Working, Vein };   // two rooms, four, all five

	struct FRoom
	{
		ERoom What = ERoom::Hall;
		FPoint At;                          // the middle of its floor
		double Round = 4.0, High = 3.5;
		int From = -1;                      // the room one comes from, -1: from outside
	};
	struct FWay                             // from one room to the next, with one bend
	{
		FPoint A, Bend, B;                  // on the floor
		double Half = 1.4, High = 2.6;
		double Level = 0.0, Rise = 1.0;     // level for so far, then up or down over so far
	};
	struct FPlan
	{
		std::uint32_t Seed = 1;
		ESize Size = ESize::Vein;
		std::vector<FRoom> Rooms;
		std::vector<FWay> Ways;             // Ways[i] leads into Rooms[i]
		FPoint Mouth;                       // the outer end of the way in
		FPoint Sill;                        // where the rock begins over it
	};

	constexpr double RockM = 3.0;           // at least this much round every room, before it is made rough
	constexpr double ReachM = 45.0;         // nothing of it lies further out than this

	inline double Flat(const FPoint& A, const FPoint& B) { return std::hypot(A.X - B.X, A.Y - B.Y); }

	inline FPlan Make(std::uint32_t Seed, ESize Size)
	{
		FPlan P;
		P.Seed = Seed;
		P.Size = Size;
		const auto R = [&](std::uint32_t What, double Low, double Top) { return Low + (Top - Low) * Rand(Seed, 7000u + What); };
		const double Hand = R(0, 0.0, 1.0) < 0.5 ? -1.0 : 1.0;   // the side room left or right
		const auto Off = [](const FPoint& From, double Deg, double Far, double Z)
		{
			const double A = Deg * 0.017453292519943295;
			return FPoint{From.X + Far * std::cos(A), From.Y + Far * std::sin(A), Z};
		};
		const auto Add = [&](ERoom What, const FPoint& At, double Round, double High, int From, double Half, double WayHigh)
		{
			FRoom Room;
			Room.What = What;
			Room.At = At;
			Room.Round = Round;
			Room.High = High;
			Room.From = From;
			P.Rooms.push_back(Room);
			FWay Way;
			Way.A = From < 0 ? P.Mouth : P.Rooms[size_t(From)].At;
			Way.B = At;
			Way.Half = Half;
			Way.High = WayHigh;
			const double Long = std::max(0.1, Flat(Way.A, Way.B));
			const double Aside = (Rand(Seed, 7900u + std::uint32_t(What)) - 0.5) * 0.24 * Long;
			Way.Bend = {(Way.A.X + Way.B.X) / 2.0 - (Way.B.Y - Way.A.Y) / Long * Aside,
				(Way.A.Y + Way.B.Y) / 2.0 + (Way.B.X - Way.A.X) / Long * Aside, (Way.A.Z + Way.B.Z) / 2.0};
			// It climbs between the two rooms, not in them: no step at a wall.
			const double Path = Flat(Way.A, Way.Bend) + Flat(Way.Bend, Way.B);
			Way.Level = From < 0 ? 0.0 : P.Rooms[size_t(From)].Round;
			Way.Rise = std::max(1.0, Path - Way.Level - Round);
			P.Ways.push_back(Way);
		};

		const FPoint Hall{Size == ESize::Den ? -4.0 : -9.0, R(1, -1.5, 1.5), 0.25};
		P.Mouth = {Hall.X - 18.0, Hall.Y + R(2, -3.0, 3.0), -0.12};
		Add(ERoom::Hall, Hall, R(3, 4.6, 5.4), R(4, 3.7, 4.4), -1, 1.9, 2.9);
		Add(ERoom::Side, Off(Hall, Hand * R(5, 78.0, 104.0), R(6, 11.6, 12.6), R(7, 0.25, 0.7)), R(8, 3.4, 4.1), R(9, 3.0, 3.5), 0, 1.35, 2.4);
		if (Size != ESize::Den)
		{
			Add(ERoom::Ledge, Off(Hall, -Hand * R(10, 72.0, 92.0), R(11, 13.2, 14.2), R(12, 1.4, 1.9)), R(13, 3.2, 3.8), R(14, 2.9, 3.3), 0, 1.35, 2.4);
			const FPoint Deep = Off(Hall, R(15, -9.0, 9.0), R(16, 16.4, 17.8), R(17, 0.2, 0.5));
			Add(ERoom::Deep, Deep, R(18, 5.4, 6.4), R(19, 4.4, 5.2), 0, 1.6, 2.7);
			if (Size == ESize::Vein) Add(ERoom::Pocket, Off(Deep, R(20, -48.0, 48.0), R(21, 12.6, 13.4), R(22, 0.4, 1.0)), R(23, 2.8, 3.3), R(24, 2.6, 2.9), 3, 1.1, 2.25);
		}
		// The rock begins 3.6 m in from the mouth.
		const FWay& In = P.Ways[0];
		const double Along = 3.6 / std::max(0.1, Flat(In.A, In.Bend));
		P.Sill = {In.A.X + (In.Bend.X - In.A.X) * Along, In.A.Y + (In.Bend.Y - In.A.Y) * Along, 0.0};
		return P;
	}

	// ── How far from rock and air ────────────────────────────────
	// Below nought inside. Not exact far away, exact enough at the skin.
	inline double Egg(double X, double Y, double Z, double Rx, double Ry, double Rz)
	{
		const double K0 = std::sqrt(X * X / (Rx * Rx) + Y * Y / (Ry * Ry) + Z * Z / (Rz * Rz));
		const double K1 = std::sqrt(X * X / (Rx * Rx * Rx * Rx) + Y * Y / (Ry * Ry * Ry * Ry) + Z * Z / (Rz * Rz * Rz * Rz));
		return K1 < 1.0e-9 ? -std::min(Rx, std::min(Ry, Rz)) : K0 * (K0 - 1.0) / K1;
	}
	struct FAlong { double Aside = 0.0, Floor = 0.0; };
	// One half of a way; its first half may begin further on, at From.
	inline FAlong Beside(const FWay& W, int Part, const FPoint& From, const FPoint& P)
	{
		const FPoint& A = Part ? W.Bend : From;
		const FPoint& B = Part ? W.B : W.Bend;
		const double Dx = B.X - A.X, Dy = B.Y - A.Y, Long = Dx * Dx + Dy * Dy;
		const double T = Long < 1.0e-9 ? 0.0 : std::clamp(((P.X - A.X) * Dx + (P.Y - A.Y) * Dy) / Long, 0.0, 1.0);
		const FPoint On{A.X + T * Dx, A.Y + T * Dy, 0.0};
		const double Gone = Part ? Flat(W.A, W.Bend) + Flat(W.Bend, On) : Flat(W.A, On);
		return {Flat(P, On), W.A.Z + (W.B.Z - W.A.Z) * std::clamp((Gone - W.Level) / W.Rise, 0.0, 1.0)};
	}

	// The air in it. Walls are eaten out here and there, never narrower than
	// the plan; floors are only a little uneven.
	inline double Air(const FPlan& C, const FPoint& P)
	{
		// The rough skin only matters near it.
		double Rough = -1.0;
		const double Uneven = 0.07 * (Noise(C.Seed ^ 0x52u, {P.X, P.Y, 0.0}, 1.4) - 0.5);
		double Best = 1.0e9;
		const auto Under = [&](double D, double Floor)
		{
			const double Up = P.Z - Floor - Uneven;
			if (D > 0.0 && D < 0.7 && Up > 0.1)
			{
				if (Rough < 0.0) Rough = 0.35 * Noise(C.Seed ^ 0x51u, P, 2.6) + 0.25 * Noise(C.Seed ^ 0x53u, P, 1.3);
				D -= Rough * Fade((Up - 0.15) / 0.9);
			}
			Best = std::min(Best, std::max(D, -Up));
		};
		for (const FRoom& R : C.Rooms) Under(Egg(P.X - R.At.X, P.Y - R.At.Y, P.Z - R.At.Z, R.Round, R.Round, R.High), R.At.Z);
		for (const FWay& W : C.Ways)
			for (int Part = 0; Part < 2; ++Part)
			{
				const FAlong S = Beside(W, Part, W.A, P);
				Under(Egg(S.Aside, 0.0, P.Z - S.Floor, W.Half, W.Half, W.High), S.Floor);
			}
		return Best;
	}

	inline double Rock(const FPlan& C, const FPoint& P)
	{
		constexpr double Soft = 3.2;
		double Best = 1.0e9;
		const auto With = [&](double D)
		{
			const double H = std::max(0.0, Soft - std::abs(Best - D)) / Soft;
			Best = std::min(Best, D) - H * H * Soft * 0.25;
		};
		for (const FRoom& R : C.Rooms)
			With(Egg(P.X - R.At.X, P.Y - R.At.Y, P.Z - R.At.Z, R.Round + RockM, R.Round + RockM, R.High + RockM));
		for (size_t I = 0; I < C.Ways.size(); ++I)
			for (int Part = 0; Part < 2; ++Part)
			{
				const FWay& W = C.Ways[I];
				const FAlong S = Beside(W, Part, I == 0 ? C.Sill : W.A, P);
				With(Egg(S.Aside, 0.0, P.Z - S.Floor, W.Half + RockM, W.Half + RockM, W.High + RockM));
			}
		if (std::abs(Best) > 3.2) return Best;
		// Broken rock: blocks with creases between them, in layers that lie a
		// little askew, each standing out over the next one down.
		const double Askew = P.Z + 0.12 * P.X + 1.5 * Noise(C.Seed ^ 0x61u, P, 9.0);
		const double Layer = Askew / 1.9 - std::floor(Askew / 1.9);
		return Best + 1.9 * (Blocks(C.Seed ^ 0x62u, P, 4.4) - 0.55) + 0.8 * (0.45 - Layer) + 0.5 * (Noise(C.Seed ^ 0x63u, P, 1.7) - 0.5) - 0.35;
	}
	// Below nought: in the rock. The edge at the mouth is worn round.
	inline double Solid(const FPlan& C, const FPoint& P)
	{
		constexpr double Worn = 0.9;
		const double A = Rock(C, P), B = -Air(C, P), H = std::max(0.0, Worn - std::abs(A - B)) / Worn;
		return std::max(A, B) + H * H * Worn * 0.25;
	}

	// Which room a point lies in, or in the way to it. -1: outside.
	inline int RoomAt(const FPlan& C, const FPoint& P)
	{
		if (Air(C, P) > 0.6 || Rock(C, P) > 0.0) return -1;
		int Best = -1;
		double Near = 1.0e9;
		for (size_t I = 0; I < C.Rooms.size(); ++I)
		{
			const double Gap = std::hypot(Flat(P, C.Rooms[I].At), 2.0 * (P.Z - C.Rooms[I].At.Z)) - C.Rooms[I].Round;
			if (Gap < Near) { Near = Gap; Best = int(I); }
		}
		return Best;
	}

	// 0 under the sky, 1 where no daylight comes.
	inline double Dark(const FPlan& C, const FPoint& P)
	{
		if (Flat(P, {}) > ReachM || P.Z > 14.0 || Air(C, P) > 0.6 || Rock(C, P) > 0.4) return 0.0;
		return Fade((P.X - C.Sill.X - 0.5 + std::max(0.0, std::abs(P.Y - C.Sill.Y) - 3.0)) / 9.0);
	}

	// ── Where things stand ───────────────────────────────────────
	struct FSpot { FPoint At; double Yaw = 0.0; int Room = 0; };

	// Which way the ways leave a room, in degrees.
	inline std::vector<double> Openings(const FPlan& C, int Room)
	{
		std::vector<double> Out;
		const FPoint& At = C.Rooms[size_t(Room)].At;
		for (size_t I = 0; I < C.Ways.size(); ++I)
			if (int(I) == Room || C.Rooms[I].From == Room)
				Out.push_back(std::atan2(C.Ways[I].Bend.Y - At.Y, C.Ways[I].Bend.X - At.X) * 57.29577951308232);
		return Out;
	}
	inline double Turn(double A, double B) { return std::abs(std::remainder(A - B, 360.0)); }

	// Places along a room's wall that no way leads through, Apart degrees from
	// one another; Out is how far to the wall, 1 on it.
	inline std::vector<FSpot> Along(const FPlan& C, int Room, int Count, double Out, double Clear, double Apart, std::uint32_t Salt)
	{
		std::vector<FSpot> Spots;
		const FRoom& R = C.Rooms[size_t(Room)];
		const std::vector<double> Open = Openings(C, Room);
		const double First = 360.0 * Rand(C.Seed, 8100u + Salt, std::uint32_t(Room));
		for (int Try = 0; Try < 72 && int(Spots.size()) < Count; ++Try)
		{
			const double Deg = First + Try * 5.0;
			bool bFree = std::none_of(Open.begin(), Open.end(), [&](double O) { return Turn(O, Deg) < Clear; });
			for (const FSpot& S : Spots) bFree &= Turn(S.Yaw + 180.0, Deg) >= Apart;
			if (!bFree) continue;
			const double A = Deg * 0.017453292519943295;
			FSpot S;
			S.At = {R.At.X + R.Round * Out * std::cos(A), R.At.Y + R.Round * Out * std::sin(A), R.At.Z};
			S.Yaw = Deg - 180.0;            // it looks into the room
			S.Room = Room;
			Spots.push_back(S);
		}
		return Spots;
	}

	constexpr int OreIn(ERoom R) { return R == ERoom::Hall ? 2 : R == ERoom::Deep ? 4 : R == ERoom::Pocket ? 2 : 3; }
	inline std::vector<FSpot> Ore(const FPlan& C)
	{
		std::vector<FSpot> All;
		for (int Room = 0; Room < int(C.Rooms.size()); ++Room)
			for (const FSpot& S : Along(C, Room, OreIn(C.Rooms[size_t(Room)].What), 0.8, 38.0, 34.0, 1)) All.push_back(S);
		return All;
	}

	// Mold on the floor of the rooms behind the first, and lichen on the rock in
	// cold country. At most ten.
	struct FGrowth { FSpot Spot; bool bLichen; };
	inline std::vector<FGrowth> Growth(const FPlan& C, bool bCold)
	{
		std::vector<FGrowth> All;
		for (int Room = 1; Room < int(C.Rooms.size()); ++Room)
		{
			for (const FSpot& S : Along(C, Room, C.Rooms[size_t(Room)].What == ERoom::Deep ? 2 : 1, 0.45, 40.0, 90.0, 5)) All.push_back({S, false});
			if (!bCold) continue;
			for (const FSpot& S : Along(C, Room, 1, 0.82, 30.0, 40.0, 6)) All.push_back({S, true});
		}
		if (All.size() > 10) All.resize(10);
		return All;
	}

	// What the ore is. Deeper in it is better; cold country has its own.
	enum class EFind : unsigned char { Stone, Flux, Razor, Glass, Frost, Magnet, Sunwire, Darkglass };
	inline EFind Find(std::uint32_t Seed, ERoom Room, int Nth, bool bCold)
	{
		const double Roll = Rand(Seed, 8400u + std::uint32_t(Room), std::uint32_t(Nth));
		switch (Room)
		{
		case ERoom::Hall:   return Nth == 0 ? EFind::Flux : Roll < 0.6 ? EFind::Stone : EFind::Razor;
		case ERoom::Side:   return Roll < 0.45 ? EFind::Flux : Roll < 0.7 ? EFind::Glass : EFind::Razor;
		case ERoom::Ledge:  return bCold || Roll < 0.4 ? EFind::Frost : Roll < 0.75 ? EFind::Magnet : EFind::Glass;
		case ERoom::Deep:   return Nth == 0 ? EFind::Magnet : Nth == 1 ? EFind::Sunwire : bCold && Roll < 0.5 ? EFind::Frost
			: Roll < 0.45 ? EFind::Darkglass : Roll < 0.75 ? EFind::Magnet : EFind::Sunwire;
		default:            return Nth == 0 ? EFind::Darkglass : EFind::Sunwire;
		}
	}

	// ── Where in the world ───────────────────────────────────────
	// Metres from where the players start. The first one is close: a small one
	// to learn in. Every world has them in this order; the others lie further
	// out and go deeper.
	struct FWant { ESize Size; double Near, Far; };
	inline constexpr FWant Wanted[] = {
		{ESize::Den, 620.0, 1500.0}, {ESize::Working, 900.0, 2600.0}, {ESize::Den, 1300.0, 3600.0}, {ESize::Vein, 1500.0, 4500.0},
		{ESize::Working, 2000.0, 6000.0}, {ESize::Vein, 2500.0, 9000.0}, {ESize::Den, 3000.0, 14000.0}, {ESize::Vein, 3500.0, 20000.0},
	};
	constexpr int Count = int(sizeof(Wanted) / sizeof(Wanted[0]));
	constexpr double ApartM = 900.0, ClearM = 260.0;   // from the next cave, from anything else

	// What a survey crew left in the last room, once: the design has crews in
	// the caves, not their list.
	struct FLeft { const char* Item; int Low, High; double Chance; };
	inline constexpr FLeft Crew[] = {
		{"MAT_BINDING_ROPE", 1, 3, 1.0}, {"MED_BANDAGE", 1, 2, 0.8}, {"FOD_RATION_BAR", 1, 2, 0.7}, {"CON_BATTERY_CELL", 1, 1, 0.45},
		{"MAT_SPARKSTONE_CORE", 1, 2, 0.6}, {"CMP_FASTENER_SET", 1, 2, 0.5}, {"MED_SPLINT", 1, 1, 0.5},
	};

	// ── The roof ─────────────────────────────────────────────────
	// Every piece of ore broken out loosens it. Frames of timber hold it: with all of a
	// room's frames up nothing comes down, however long somebody digs there.
	constexpr int Frames(ERoom R) { return R == ERoom::Deep ? 3 : R == ERoom::Hall ? 2 : 1; }
	constexpr double PerBlow = 10.0, CreakAt = 50.0, CracksAt = 75.0, FallsAt = 100.0;
	constexpr double SettlesPerHour = 4.0, FrameTakes = 15.0, AfterFall = 20.0;
	constexpr double WarnSeconds = 2.4;     // from the first stones to the roof
	constexpr double FallHurts = 42.0, FrameSavesCm = 170.0;
	// Share: what the colony's study leaves of it (1 = nothing studied).
	inline double Blow(double Strain, int Up, int Need, double Share)
	{
		const double Open = Need <= 0 ? 0.0 : 1.0 - double(std::min(Up, Need)) / Need;
		return std::min(FallsAt, Strain + PerBlow * Open * std::clamp(Share, 0.1, 1.0));
	}
	inline double Settled(double Strain, double Hours) { return std::max(0.0, Strain - SettlesPerHour * std::max(0.0, Hours)); }
	// 0 quiet, 1 creaks, 2 cracks, 3 comes down.
	constexpr int Says(double Strain) { return Strain >= FallsAt ? 3 : Strain >= CracksAt ? 2 : Strain >= CreakAt ? 1 : 0; }

	// A frame: two posts and a beam under the roof, a third of the way in from
	// the wall, its broad side to the middle. One walks through under it.
	struct FFrame { FSpot Spot; double High = 2.4; };
	constexpr double FrameHalf = 0.95;
	inline std::vector<FFrame> FramesOf(const FPlan& C)
	{
		std::vector<FFrame> All;
		for (int Room = 0; Room < int(C.Rooms.size()); ++Room)
			for (const FSpot& S : Along(C, Room, Frames(C.Rooms[size_t(Room)].What), 0.52, 34.0, 46.0, 2))
			{
				FFrame F;
				F.Spot = S;
				// As high as the lower of the roofs over its two posts.
				const double A = (S.Yaw + 90.0) * 0.017453292519943295;
				double High = 9.0;
				for (const double Side : {-FrameHalf, 0.0, FrameHalf})
				{
					FPoint P{S.At.X + Side * std::cos(A), S.At.Y + Side * std::sin(A), S.At.Z + 1.2};
					while (P.Z < S.At.Z + 7.0 && Air(C, P) < 0.0) P.Z += 0.05;
					High = std::min(High, P.Z - S.At.Z);
				}
				F.High = High;
				All.push_back(F);
			}
		return All;
	}

	// Where the way out of a room is blocked when its roof came down.
	inline FSpot Rubble(const FPlan& C, int Room)
	{
		const FWay& W = C.Ways[size_t(Room)];
		// Between the bend and the room, but clear of the room itself.
		const double Long = std::max(0.1, Flat(W.Bend, W.B));
		const double Back = std::min(0.95, (C.Rooms[size_t(Room)].Round + 0.4) / Long);
		FSpot S;
		S.At = {W.B.X + (W.Bend.X - W.B.X) * Back, W.B.Y + (W.Bend.Y - W.B.Y) * Back, 0.0};
		S.At.Z = Beside(W, 1, W.A, S.At).Floor;
		S.Yaw = std::atan2(W.B.Y - W.Bend.Y, W.B.X - W.Bend.X) * 57.29577951308232;
		S.Room = Room;
		return S;
	}

	// ── The skin ─────────────────────────────────────────────────
	// One point for every small cube the skin runs through, one square for
	// every edge it crosses (naive surface nets).
	class FSkin
	{
	public:
		std::vector<FPoint> Points, Out;     // and which way is out of the rock
		std::vector<int> Triangles;

		explicit FSkin(const FPlan& InPlan, double InCell = 0.7) : Plan(InPlan), Cell(InCell)
		{
			Low = {1.0e9, 1.0e9, -1.05};
			FPoint Top{-1.0e9, -1.0e9, 0.0};
			const auto Take = [&](const FPoint& At, double Round, double High)
			{
				const double Far = Round + RockM + 1.8;
				Low.X = std::min(Low.X, At.X - Far); Low.Y = std::min(Low.Y, At.Y - Far);
				Top.X = std::max(Top.X, At.X + Far); Top.Y = std::max(Top.Y, At.Y + Far);
				Top.Z = std::max(Top.Z, At.Z + High + RockM + 1.8);
			};
			for (const FRoom& R : Plan.Rooms) Take(R.At, R.Round, R.High);
			for (const FWay& W : Plan.Ways) Take(W.Bend, W.Half, W.High);
			Take(Plan.Sill, Plan.Ways[0].Half, Plan.Ways[0].High);
			Nx = int(std::ceil((Top.X - Low.X) / Cell)) + 1;
			Ny = int(std::ceil((Top.Y - Low.Y) / Cell)) + 1;
			Nz = int(std::ceil((Top.Z - Low.Z) / Cell)) + 1;
			Field.reserve(size_t(Nx) * Ny * Nz);
		}

		// A slice of the work; Stop() says when it is enough for now. True: done.
		template<class StopT>
		bool Work(StopT&& Stop)
		{
			const size_t All = size_t(Nx) * Ny * Nz;
			while (Field.size() < All)
			{
				for (int I = 0; I < 256 && Field.size() < All; ++I)
				{
					const int N = int(Field.size());
					Field.push_back(float(Solid(Plan, Corner(N % Nx, N / Nx % Ny, N / Nx / Ny))));
				}
				if (Field.size() < All && Stop()) return false;
			}
			if (Row < 0) { Index.assign(All, -1); Row = 0; }
			while (Row < 2 * (Nz - 1))
			{
				if (Row < Nz - 1) Place(Row); else Join(Row - (Nz - 1));
				++Row;
				if (Row < 2 * (Nz - 1) && Stop()) return false;
			}
			if (Row == 2 * (Nz - 1)) { Clear(); ++Row; }
			return true;
		}

		// What the skin was made of, between the corners.
		double At(const FPoint& P) const
		{
			const double X = (P.X - Low.X) / Cell, Y = (P.Y - Low.Y) / Cell, Z = (P.Z - Low.Z) / Cell;
			const int I = int(std::floor(X)), J = int(std::floor(Y)), K = int(std::floor(Z));
			if (I < 0 || J < 0 || K < 0 || I + 1 >= Nx || J + 1 >= Ny || K + 1 >= Nz) return 1.0;
			const double U = X - I, V = Y - J, W = Z - K;
			double Sum = 0.0;
			for (int N = 0; N < 8; ++N)
				Sum += Got(I + (N & 1), J + (N >> 1 & 1), K + (N >> 2)) * (N & 1 ? U : 1.0 - U) * (N >> 1 & 1 ? V : 1.0 - V) * (N >> 2 ? W : 1.0 - W);
			return Sum;
		}

	private:
		FPlan Plan;
		double Cell;
		FPoint Low;
		int Nx = 0, Ny = 0, Nz = 0, Row = -1;
		std::vector<float> Field;
		std::vector<int> Index;

		FPoint Corner(int I, int J, int K) const { return {Low.X + I * Cell, Low.Y + J * Cell, Low.Z + K * Cell}; }
		int Of(int I, int J, int K) const { return (K * Ny + J) * Nx + I; }
		double Got(int I, int J, int K) const { return Field[size_t(Of(I, J, K))]; }

		// Crumbs that hang in the air by themselves go: only the largest piece
		// stays.
		void Clear()
		{
			std::vector<int> Up(Points.size());
			for (size_t I = 0; I < Up.size(); ++I) Up[I] = int(I);
			const auto Top = [&Up](int N) { while (Up[size_t(N)] != N) N = Up[size_t(N)] = Up[size_t(Up[size_t(N)])]; return N; };
			for (size_t I = 0; I < Triangles.size(); I += 3)
				for (const size_t O : {I + 1, I + 2}) Up[size_t(Top(Triangles[O]))] = Top(Triangles[I]);
			std::vector<int> Size(Points.size(), 0);
			for (const int N : Triangles) ++Size[size_t(Top(N))];
			const int Rest = int(std::max_element(Size.begin(), Size.end()) - Size.begin());
			size_t Kept = 0;
			for (size_t I = 0; I < Triangles.size(); I += 3)
				if (Top(Triangles[I]) == Rest) for (int N = 0; N < 3; ++N) Triangles[Kept++] = Triangles[I + size_t(N)];
			Triangles.resize(Kept);
		}

		void Place(int K)
		{
			for (int J = 0; J + 1 < Ny; ++J)
				for (int I = 0; I + 1 < Nx; ++I)
				{
					double Here[8];
					int In = 0;
					for (int N = 0; N < 8; ++N) { Here[N] = Got(I + (N & 1), J + (N >> 1 & 1), K + (N >> 2)); In += Here[N] < 0.0; }
					if (In == 0 || In == 8) continue;
					FPoint Sum;
					int Cut = 0;
					for (int N = 0; N < 8; ++N)
						for (const int Bit : {1, 2, 4})
						{
							if (N & Bit || (Here[N] < 0.0) == (Here[N | Bit] < 0.0)) continue;
							const double T = Here[N] / (Here[N] - Here[N | Bit]);
							Sum.X += (N & 1) + (Bit == 1 ? T : 0.0);
							Sum.Y += (N >> 1 & 1) + (Bit == 2 ? T : 0.0);
							Sum.Z += (N >> 2) + (Bit == 4 ? T : 0.0);
							++Cut;
						}
					const FPoint Base = Corner(I, J, K);
					Index[size_t(Of(I, J, K))] = int(Points.size());
					Points.push_back({Base.X + Sum.X / Cut * Cell, Base.Y + Sum.Y / Cut * Cell, Base.Z + Sum.Z / Cut * Cell});
					FPoint G;
					for (int N = 0; N < 8; ++N)
					{
						G.X += (N & 1 ? 1.0 : -1.0) * Here[N];
						G.Y += (N >> 1 & 1 ? 1.0 : -1.0) * Here[N];
						G.Z += (N >> 2 ? 1.0 : -1.0) * Here[N];
					}
					const double Long = std::max(1.0e-9, std::sqrt(G.X * G.X + G.Y * G.Y + G.Z * G.Z));
					Out.push_back({G.X / Long, G.Y / Long, G.Z / Long});
				}
		}

		void Join(int K)
		{
			const auto Square = [&](int A, int B, int C, int D, bool bFlip)
			{
				if (A < 0 || B < 0 || C < 0 || D < 0) return;
				// Nothing under the ground is ever seen.
				const auto Deep = [&](int N) { return Points[size_t(N)].Z < -0.45; };
				if (Deep(A) && Deep(B) && Deep(C) && Deep(D)) return;
				if (bFlip) std::swap(B, D);
				for (const int N : {A, B, C, A, C, D}) Triangles.push_back(N);
			};
			const auto Cube = [&](int I, int J, int L) { return I < 0 || J < 0 || L < 0 ? -1 : Index[size_t(Of(I, J, L))]; };
			for (int J = 0; J + 1 < Ny; ++J)
				for (int I = 0; I + 1 < Nx; ++I)
				{
					const bool bIn = Got(I, J, K) < 0.0;
					if (bIn != (Got(I + 1, J, K) < 0.0)) Square(Cube(I, J, K), Cube(I, J - 1, K), Cube(I, J - 1, K - 1), Cube(I, J, K - 1), bIn);
					if (bIn != (Got(I, J + 1, K) < 0.0)) Square(Cube(I, J, K), Cube(I, J, K - 1), Cube(I - 1, J, K - 1), Cube(I - 1, J, K), bIn);
					if (bIn != (Got(I, J, K + 1) < 0.0)) Square(Cube(I, J, K), Cube(I - 1, J, K), Cube(I - 1, J - 1, K), Cube(I, J - 1, K), bIn);
				}
		}
	};
}
