#pragma once

// The picture of the prologue in numbers, with no engine types
// (Tools/Tests/prologue_scene.cpp): camera keys, which shot runs, how far the
// head turns in a cradle, the spin that stops, how big the moon is at a range,
// the stone, wreckage in flight, lids, flashes and shaking, the colours of the
// sky on the way down. AQRPrologueCinematic, AQRCryoPodActor, AQRSpaceBackdrop
// and AQRScreenFX call these. Lengths in centimetres unless a name says otherwise.
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace QRPrologueScene
{
	constexpr double Pi = 3.14159265358979323846;
	constexpr double Rad(double Degrees) { return Degrees * Pi / 180.0; }
	constexpr double Deg(double Radians) { return Radians * 180.0 / Pi; }

	constexpr double Unit(double X) { return X < 0.0 ? 0.0 : (X > 1.0 ? 1.0 : X); }
	constexpr double Mix(double A, double B, double T) { return A + (B - A) * T; }
	constexpr double Smooth(double X) { const double U = Unit(X); return U * U * (3.0 - 2.0 * U); }
	// 0 before From, 1 after To, a soft step between.
	constexpr double Step(double X, double From, double To) { return To <= From ? (X >= To ? 1.0 : 0.0) : Smooth((X - From) / (To - From)); }

	struct FVec { double X = 0.0, Y = 0.0, Z = 0.0; };
	constexpr FVec operator+(const FVec& A, const FVec& B) { return { A.X + B.X, A.Y + B.Y, A.Z + B.Z }; }
	constexpr FVec operator*(const FVec& A, double S) { return { A.X * S, A.Y * S, A.Z * S }; }
	inline double Length(const FVec& V) { return std::sqrt(V.X * V.X + V.Y * V.Y + V.Z * V.Z); }

	struct FTone { double R = 0.0, G = 0.0, B = 0.0; };
	constexpr FTone Mix(const FTone& A, const FTone& B, double T) { return { Mix(A.R, B.R, T), Mix(A.G, B.G, T), Mix(A.B, B.B, T) }; }
	constexpr double Light(const FTone& T) { return 0.2126 * T.R + 0.7152 * T.G + 0.0722 * T.B; }

	// ── Camera keys ──────────────────────────────────────────────
	// Same order as EQRCineInterp. A key's ease says how it is REACHED from
	// the one before; Cut keeps the old view until its moment and then jumps.
	enum class EEase : int { Linear, EaseIn, EaseOut, EaseInOut, Cut };

	constexpr double Eased(EEase How, double U)
	{
		const double X = Unit(U);
		switch (How)
		{
		case EEase::EaseIn:    return X * X;
		case EEase::EaseOut:   return 1.0 - (1.0 - X) * (1.0 - X);
		case EEase::EaseInOut: return Smooth(X);
		case EEase::Cut:       return X >= 1.0 ? 1.0 : 0.0;
		default:               return X;
		}
	}

	struct FShotKey
	{
		float Time = 0.f;
		FVec At;
		double Pitch = 0.0, Yaw = 0.0, Roll = 0.0;   // written out in full: -150 to 60 turns the long way round, on purpose
		double Fov = 90.0;
		EEase Ease = EEase::EaseInOut;
	};

	// Keys sorted by time. Before the first and after the last the view holds.
	inline bool SampleKeys(const FShotKey* Keys, int Count, float Time, FShotKey& Out)
	{
		if (!Keys || Count <= 0) return false;
		if (Time <= Keys[0].Time) { Out = Keys[0]; Out.Time = Time; return true; }
		int Next = 1;
		while (Next < Count && Keys[Next].Time <= Time) ++Next;
		if (Next >= Count) { Out = Keys[Count - 1]; Out.Time = Time; return true; }
		const FShotKey& A = Keys[Next - 1];
		const FShotKey& B = Keys[Next];
		const double T = Eased(B.Ease, double(Time - A.Time) / std::max(0.0001, double(B.Time - A.Time)));
		Out = B;
		Out.Time = Time;
		Out.At = { Mix(A.At.X, B.At.X, T), Mix(A.At.Y, B.At.Y, T), Mix(A.At.Z, B.At.Z, T) };
		Out.Pitch = Mix(A.Pitch, B.Pitch, T);
		Out.Yaw = Mix(A.Yaw, B.Yaw, T);
		Out.Roll = Mix(A.Roll, B.Roll, T);
		Out.Fov = Mix(A.Fov, B.Fov, T);
		return true;
	}

	// Shots sorted by their start: the last one that has begun. -1 before the first.
	inline int ShotAt(const float* Starts, int Count, float Time)
	{
		int Found = -1;
		for (int I = 0; I < Count && Starts[I] <= Time; ++I) Found = I;
		return Found;
	}

	// ── The head in the cradle ───────────────────────────────────
	constexpr double YawLimit = 50.0;
	constexpr double PitchLow = -30.0, PitchHigh = 20.0;

	inline double TurnBetween(double From, double To)
	{
		double D = std::fmod(To - From, 360.0);
		if (D > 180.0) D -= 360.0;
		if (D < -180.0) D += 360.0;
		return D;
	}
	constexpr double ClampYaw(double Yaw) { return Yaw < -YawLimit ? -YawLimit : (Yaw > YawLimit ? YawLimit : Yaw); }
	constexpr double ClampPitch(double Pitch) { return Pitch < PitchLow ? PitchLow : (Pitch > PitchHigh ? PitchHigh : Pitch); }

	// Where the look assist brings the eyes: at least the table's angle, to the
	// side the person is really on, and on until they are in the middle third of
	// the picture. Never past what the neck can do.
	constexpr double KeepWithin = 18.0;
	inline double AssistYaw(double TargetYaw, double TableDegrees)
	{
		const double Side = TargetYaw < 0.0 ? -1.0 : 1.0;
		const double Least = std::min(std::fabs(TableDegrees), std::fabs(TargetYaw));
		return ClampYaw(Side * std::max(Least, std::fabs(TargetYaw) - KeepWithin));
	}

	// ── The spin that stops ──────────────────────────────────────
	constexpr double SpinRadPerSecond = 0.296;   // Ring B: 0.90 g at 112 m less a deck
	struct FRamp
	{
		double From = 0.0, To = 0.0;
		double Seconds = 0.0, Age = 0.0;

		double Value() const { return Seconds <= 0.0 ? To : Mix(From, To, Smooth(Age / Seconds)); }
		void Go(double Target, double Over) { From = Value(); To = Target; Seconds = std::max(0.0, Over); Age = 0.0; }
		void Set(double Now) { From = To = Now; Seconds = Age = 0.0; }
		void Tick(double Dt) { Age = std::min(Age + std::max(0.0, Dt), 1.0e6); }
	};

	// ── The moon out there ───────────────────────────────────────
	constexpr double MoonRadiusKm = 6371.0;
	constexpr double RangeFarKm = 71400.0;    // the title card, 17:52
	constexpr double RangeNearKm = 18000.0;   // the impact, 23:56
	constexpr double JupiterDegrees = 4.25;

	// Half the angle a ball fills, seen from Range to its middle.
	inline double AngularRadiusDeg(double Radius, double Range)
	{
		return Range <= Radius ? 90.0 : Deg(std::asin(Radius / Range));
	}
	constexpr double RangeAtClock(double Hours) { return Mix(RangeFarKm, RangeNearKm, Unit((Hours - (17.0 + 52.0 / 60.0)) / (6.0 + 4.0 / 60.0))); }
	// How far below level the edge of the world lies from this height.
	inline double HorizonDipDeg(double HeightKm) { return HeightKm <= 0.0 ? 0.0 : Deg(std::acos(MoonRadiusKm / (MoonRadiusKm + HeightKm))); }

	// ── The stone ────────────────────────────────────────────────
	// The bracket on the glass tells the true range. In the last 3.7 seconds the
	// player's own time runs slow, and the picture with it: at 14.1 km/s a stone
	// of this size is a point until the last frame, so the approach is drawn as
	// an even swelling that shows it for what it is in the last second.
	constexpr double StoneSeenAt = 31.0, StoneSlowAt = 52.5, StoneHitsAt = 56.2;
	constexpr double StoneRangeKm = 352.0, StoneSpeedKmS = 14.1;
	constexpr double StoneEndM = 14.0;

	constexpr double StoneTrueKm(double Time) { return std::max(0.0, StoneRangeKm - StoneSpeedKmS * std::max(0.0, Time - StoneSeenAt)); }
	inline double StoneDrawnM(double Time, double SlowFrom = StoneSlowAt, double SlowSeconds = StoneHitsAt - StoneSlowAt)
	{
		if (Time <= SlowFrom) return StoneTrueKm(Time) * 1000.0;
		const double Start = std::max(StoneEndM, StoneTrueKm(SlowFrom) * 1000.0);
		return Start * std::pow(StoneEndM / Start, Unit((Time - SlowFrom) / std::max(0.01, SlowSeconds)));
	}
	// A point of light has a size on the screen before it has one in the sky.
	constexpr double StonePointDeg(double Time) { return Mix(0.09, 0.24, Unit((Time - StoneSeenAt) / (StoneSlowAt - StoneSeenAt))); }

	// ── Wreckage ─────────────────────────────────────────────────
	// Everything moves as a function of time alone: a pause, a slow frame or a
	// skip never puts a piece somewhere else.
	inline double Noise01(std::uint32_t Seed)
	{
		std::uint32_t H = Seed * 747796405u + 2891336453u;
		H = ((H >> ((H >> 28u) + 4u)) ^ H) * 277803737u;
		H = (H >> 22u) ^ H;
		return double(H) / 4294967296.0;
	}

	// One piece's place in a cluster: even through the ball, never outside it.
	inline FVec Scatter(int Index, int Count, double Spread, std::uint32_t Seed)
	{
		if (Count <= 1 || Spread <= 0.0) return {};
		const std::uint32_t S = Seed * 131u + std::uint32_t(Index) * 7u;
		const double Up = 2.0 * Noise01(S + 1u) - 1.0, Round = 2.0 * Pi * Noise01(S + 2u);
		const double Out = Spread * std::cbrt(Noise01(S + 3u)), Flat = std::sqrt(std::max(0.0, 1.0 - Up * Up));
		return { Out * Flat * std::cos(Round), Out * Flat * std::sin(Round), Out * Up };
	}

	// A cluster leaves close together and opens out.
	constexpr double BurstSeconds = 2.5;
	inline double Opened(double Age) { return Mix(0.12, 1.0, 1.0 - std::exp(-std::max(0.0, Age) * 2.2 / BurstSeconds)); }

	inline FVec PieceAt(const FVec& From, const FVec& Velocity, const FVec& InCluster, double Age)
	{
		return From + Velocity * std::max(0.0, Age) + InCluster * Opened(Age);
	}
	constexpr bool IsFlying(double Age, double Life) { return Age >= 0.0 && Age < Life; }

	// Trails. Slow: a leak of ice. Many in a short time: shooting stars, each
	// its own flash. Few and long: something big coming down.
	enum class ETrail : int { Leak, ShootingStar, Fireball };
	inline ETrail TrailKind(double Speed, int Count, double Life)
	{
		if (Speed < 5000.0) return ETrail::Leak;
		return Life / std::max(1, Count) < 2.0 ? ETrail::ShootingStar : ETrail::Fireball;
	}
	// Where a shooting star is in its own second of life, 0..1; below 0 when it is not in the sky.
	inline double StarPhase(int Index, int Count, double Life, double Age, std::uint32_t Seed, double& OutAge)
	{
		const std::uint32_t S = Seed * 977u + std::uint32_t(Index) * 13u;
		const double Lasts = 0.55 + 0.65 * Noise01(S + 5u);
		const double Begins = std::max(0.0, Life - Lasts) * (Index + 0.8 * Noise01(S + 6u)) / std::max(1, Count);
		OutAge = Age - Begins;
		return OutAge < 0.0 || OutAge >= Lasts ? -1.0 : OutAge / Lasts;
	}
	constexpr double StarGlow(double Phase) { return Phase < 0.0 ? 0.0 : Unit(Phase / 0.25) * Unit((1.0 - Phase) / 0.45); }

	// ── Eyes, light, shaking ─────────────────────────────────────
	// 0 = open, 1 = shut.
	constexpr double Lids(double Age, double Close, double Black, double Open)
	{
		if (Age < 0.0 || Age >= Close + Black + Open) return 0.0;
		if (Age < Close) return Smooth(Age / Close);
		if (Age < Close + Black) return 1.0;
		return 1.0 - Smooth((Age - Close - Black) / Open);
	}

	// A flash is white at once and gone quickly. With Reduce Flashing it is one
	// slow rise and fall to 60 % instead, no longer than the table's C on the way up.
	constexpr double ReducedWhite = 0.6;
	inline double FlashWhite(double Age, double Hold, double SoftRise, bool bReduced)
	{
		if (Age < 0.0) return 0.0;
		if (!bReduced) return Age <= Hold ? 1.0 : std::exp(-(Age - Hold) * 6.0);
		const double Rise = std::max(0.4, SoftRise);
		return ReducedWhite * (Age < Rise ? Smooth(Age / Rise) : 1.0 - Smooth((Age - Rise) / 0.9));
	}
	constexpr double FlashSeconds = 2.2;

	// Short shakes are a blow and die away; long ones come up, stay and go.
	inline double ShakeNow(double Age, double Seconds)
	{
		if (Age < 0.0 || Seconds <= 0.0 || Age >= Seconds) return 0.0;
		if (Seconds < 2.0) return std::exp(-3.2 * Age / Seconds) * (1.0 - Unit(Age / Seconds - 0.8) * 5.0);
		return Unit(Age / 0.6) * Unit((Seconds - Age) / 0.9);
	}
	constexpr double ReducedShake = 0.25;
	struct FShake { double Pitch = 0.0, Yaw = 0.0, Roll = 0.0, Up = 0.0; };   // degrees, centimetres
	inline FShake ShakeAt(double Time, double Strength)
	{
		const auto Wave = [Time](double A, double B, double C) { return 0.5 * std::sin(A * Time) + 0.32 * std::sin(B * Time + 1.3) + 0.18 * std::sin(C * Time + 2.9); };
		return { 1.1 * Strength * Wave(37.0, 61.0, 97.0), 0.8 * Strength * Wave(31.0, 53.0, 89.0),
			1.5 * Strength * Wave(23.0, 47.0, 71.0), 1.6 * Strength * Wave(41.0, 67.0, 103.0) };
	}

	// The breathing: the field of view opens and closes, a little more with each breath.
	inline double BreathFov(double Age, double Degrees, double Hz, double Seconds)
	{
		if (Age < 0.0 || Degrees <= 0.0 || (Seconds > 0.0 && Age > Seconds + 6.0)) return 0.0;
		return Degrees * Mix(0.25, 1.0, Seconds > 0.0 ? Unit(Age / Seconds) : 1.0) * std::sin(2.0 * Pi * Hz * Age);
	}

	// Lens settings for "eyes out of focus", 0..1: the wider the lens, the softer the room.
	constexpr double BlurFStop(double Amount) { return 1.0 / std::max(0.03, Unit(Amount)); }

	// ── The way down (seconds into the fall) ─────────────────────
	constexpr double DescentAt = 44.0, AirAt = 56.0, BlueAt = 66.0, CloudAt = 76.2;

	// How much air is above the window: 0 black sky, 1 a morning.
	inline double Air(double Time) { return 0.06 * Step(Time, 45.0, 54.0) + 0.94 * Step(Time, 55.0, BlueAt); }

	// The fire of the entry: dull red, orange, nearly white, gone.
	inline double Heat(double Time) { return Step(Time, 45.0, 51.0) * (1.0 - Step(Time, 53.0, 57.5)); }
	constexpr FTone HeatTone(double H)
	{
		const FTone Red{ 0.55, 0.05, 0.01 }, Orange{ 1.0, 0.34, 0.06 }, Pale{ 1.0, 0.78, 0.48 };
		return H < 0.5 ? Mix(Red, Orange, Unit(H * 2.0)) : Mix(Orange, Pale, Unit(H * 2.0 - 1.0));
	}

	// Inside the cloud nothing is to be seen for a moment.
	inline double CloudVeil(double Time) { return Step(Time, CloudAt - 0.9, CloudAt) * (1.0 - Step(Time, CloudAt + 0.35, CloudAt + 1.5)); }

	// The sky towards a point: height above level and angle away from the sun, in degrees.
	inline FTone SkyTone(double Elevation, double FromSun, double AirAmount)
	{
		const double A = Unit(AirAmount);
		const double Low = std::exp(-std::max(0.0, Elevation) / Mix(3.0, 16.0, A));      // the bright band over the horizon thickens
		const double Dawn = std::exp(-(FromSun * FromSun) / (2.0 * 48.0 * 48.0));
		const FTone Black{ 0.0, 0.0, 0.0 }, Indigo{ 0.020, 0.030, 0.115 }, Blue{ 0.085, 0.165, 0.37 };
		const FTone High = A < 0.5 ? Mix(Black, Indigo, A * 2.0) : Mix(Indigo, Blue, A * 2.0 - 1.0);
		const FTone Band = Mix(FTone{ 0.13, 0.22, 0.42 }, FTone{ 0.95, 0.56, 0.27 }, Dawn);
		const FTone Up = Mix(High, Band, Low * Mix(0.55, 0.85, A));
		if (Elevation >= 0.0) return Up;
		// Below level: ground in its own morning haze.
		const FTone Haze = Mix(FTone{ 0.030, 0.038, 0.052 }, FTone{ 0.12, 0.13, 0.15 }, A);
		return Mix(Mix(High, Band, Mix(0.55, 0.85, A)), Haze, Step(-Elevation, 0.0, Mix(3.0, 9.0, A)));
	}

	// ── Painting a moon ──────────────────────────────────────────
	inline double Lattice(int X, int Y, int Z, std::uint32_t Seed)
	{
		return Noise01(std::uint32_t(X) * 73856093u ^ std::uint32_t(Y) * 19349663u ^ std::uint32_t(Z) * 83492791u ^ Seed);
	}
	// Smooth noise in 0..1.
	inline double Noise(double X, double Y, double Z, std::uint32_t Seed)
	{
		const double FX = std::floor(X), FY = std::floor(Y), FZ = std::floor(Z);
		const int IX = int(FX), IY = int(FY), IZ = int(FZ);
		const double UX = Smooth(X - FX), UY = Smooth(Y - FY), UZ = Smooth(Z - FZ);
		const auto Row = [&](int DY, int DZ) { return Mix(Lattice(IX, IY + DY, IZ + DZ, Seed), Lattice(IX + 1, IY + DY, IZ + DZ, Seed), UX); };
		return Mix(Mix(Row(0, 0), Row(1, 0), UY), Mix(Row(0, 1), Row(1, 1), UY), UZ);
	}
	inline double Fractal(double X, double Y, double Z, int Octaves, std::uint32_t Seed)
	{
		double Sum = 0.0, Size = 0.5, Total = 0.0;
		for (int O = 0; O < Octaves; ++O)
		{
			Sum += Size * Noise(X, Y, Z, Seed + std::uint32_t(O) * 101u);
			Total += Size;
			X *= 2.03; Y *= 2.03; Z *= 2.03; Size *= 0.5;
		}
		return Total > 0.0 ? Sum / Total : 0.0;
	}

	// Semele from orbit: basalt, two dark seas' worth of water, polar ice, broken cloud. N is a unit vector.
	inline FTone MoonTone(const FVec& N)
	{
		const double Land = Fractal(N.X * 2.1 + 4.0, N.Y * 2.1, N.Z * 2.1, 6, 11u);
		const double Rough = Fractal(N.X * 9.0, N.Y * 9.0, N.Z * 9.0 + 7.0, 4, 29u);
		const FTone Sea{ 0.030, 0.062, 0.110 }, Basalt{ 0.135, 0.125, 0.120 }, Dust{ 0.300, 0.250, 0.200 }, White{ 0.78, 0.80, 0.83 };
		const FTone Ground = Land < 0.47 ? Sea : Mix(Basalt, Dust, Unit((Land - 0.47) * 5.0) * Rough * 1.4);
		const double Ice = Step(std::fabs(N.Z) + 0.12 * (Rough - 0.5), 0.80, 0.88);
		const double Swirl = Fractal(N.X * 3.1 + 1.4 * Land, N.Y * 3.1 + 1.4 * Rough, N.Z * 5.4, 6, 47u);
		return Mix(Mix(Ground, White, Ice), White, 0.92 * Step(Swirl, 0.50, 0.66));
	}

	// Jupiter's bands, cream and tan, by the height on the ball (-1..1).
	inline FTone JupiterTone(const FVec& N)
	{
		const double Wobble = 0.02 * (Fractal(N.X * 6.0, N.Y * 6.0, N.Z * 22.0, 4, 71u) - 0.5);
		const double Band = 0.5 + 0.5 * std::sin((N.Z + Wobble) * 17.0) * std::cos((N.Z + Wobble) * 5.0);
		return Mix(FTone{ 0.46, 0.32, 0.21 }, FTone{ 0.88, 0.79, 0.64 }, Unit(Band * 1.1));
	}

	// Sunlight on a ball in space: a sharp evening line on rock, a softer one through air.
	constexpr double DayShare(double Facing, double Softness) { return Softness <= 0.0 ? std::max(0.0, Facing) : Unit((Facing + Softness) / (1.0 + Softness)); }

	// The ground at the landing place from above, in metres: grey rock, frost in the hollows, one thread of meltwater.
	inline FTone GroundTone(double X, double Y)
	{
		const double Big = Fractal(X / 2600.0, Y / 2600.0, 0.3, 5, 131u), Small = Fractal(X / 95.0, Y / 95.0, 1.7, 5, 137u);
		FTone Tone = Mix(FTone{ 0.055, 0.058, 0.064 }, FTone{ 0.165, 0.165, 0.170 }, Unit(0.5 * Big + 0.7 * Small - 0.1));
		Tone = Mix(Tone, FTone{ 0.42, 0.46, 0.52 }, 0.7 * Step(Big + 0.35 * Small, 0.74, 0.86));                 // frost
		const double Woods = Step(Fractal(X / 700.0 + 9.0, Y / 700.0, 2.9, 4, 139u), 0.52, 0.62);
		Tone = Mix(Tone, FTone{ 0.070, 0.135, 0.130 }, 0.75 * Woods * Unit(2.2 * Fractal(X / 14.0, Y / 14.0, 5.1, 2, 149u) - 0.5));
		const double Bend = 420.0 * (Fractal(X / 1900.0, 3.3, 0.9, 4, 151u) - 0.5) + 60.0 * (Fractal(X / 210.0, 8.1, 0.2, 3, 157u) - 0.5);
		const double Water = std::exp(-std::pow((Y - 140.0 - Bend) / Mix(9.0, 26.0, Big), 2.0));
		return Mix(Tone, FTone{ 0.55, 0.62, 0.70 }, 0.9 * Water);
	}
}
