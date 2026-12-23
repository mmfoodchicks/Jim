// Run from QuietRiftEnigma: g++ -std=c++20 -Wall -Wextra -Werror Tools/Tests/prologue_scene.cpp -o /tmp/qr_scene && /tmp/qr_scene
#include "../../Source/QuietRiftEnigma/Public/Prologue/QRPrologueSceneRules.h"
#include "../../Source/QuietRiftEnigma/Public/Prologue/QRPrologueRules.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using namespace QRPrologueScene;

static bool Near(double A, double B, double Slack = 1e-6) { return std::fabs(A - B) <= Slack; }

static void Keys()
{
	const FShotKey Track[] = {
		{ 10.f, { 0, 0, 0 }, 0, 0, 0, 90, EEase::EaseIn },
		{ 12.f, { 100, 0, 0 }, 10, -150, 0, 80, EEase::Linear },
		{ 14.f, { 100, 0, -200 }, 0, 60, 180, 80, EEase::Cut },
		{ 16.f, { 0, 0, -200 }, 0, 60, 180, 90, EEase::EaseInOut },
	};
	FShotKey Now;
	assert(!SampleKeys(nullptr, 0, 1.f, Now));
	assert(SampleKeys(Track, 4, 2.f, Now) && Near(Now.At.X, 0) && Near(Now.Fov, 90));
	assert(SampleKeys(Track, 4, 11.f, Now) && Near(Now.At.X, 50) && Near(Now.Yaw, -75) && Near(Now.Fov, 85));
	// A cut holds the old view up to its moment.
	assert(SampleKeys(Track, 4, 13.99f, Now) && Near(Now.At.Z, 0) && Near(Now.Yaw, -150));
	assert(SampleKeys(Track, 4, 14.f, Now) && Near(Now.At.Z, -200) && Near(Now.Yaw, 60));
	assert(SampleKeys(Track, 4, 99.f, Now) && Near(Now.At.X, 0) && Near(Now.At.Z, -200));
	for (int E = 0; E < 5; ++E)
	{
		assert(Near(Eased(EEase(E), 0.0), 0) && Near(Eased(EEase(E), 1.0), 1));
		for (double U = 0; U < 1.0; U += 0.05) assert(Eased(EEase(E), U + 0.05) >= Eased(EEase(E), U) - 1e-9);
	}
	const float Starts[] = { 0.f, 9.f, 18.f };
	assert(ShotAt(Starts, 3, -1.f) == -1 && ShotAt(Starts, 3, 0.f) == 0 && ShotAt(Starts, 3, 8.99f) == 0);
	assert(ShotAt(Starts, 3, 9.f) == 1 && ShotAt(Starts, 3, 500.f) == 2);
}

static void Head()
{
	assert(Near(ClampYaw(80), YawLimit) && Near(ClampYaw(-80), -YawLimit) && Near(ClampPitch(-90), PitchLow) && Near(ClampPitch(45), PitchHigh));
	assert(Near(TurnBetween(170, -170), 20) && Near(TurnBetween(-170, 170), -20) && Near(TurnBetween(0, 720), 0));
	// 614's neighbour lies about fifty degrees to the left.
	const double To = AssistYaw(-52, -25);
	assert(To < -25 && To > -YawLimit && std::fabs(To - -52) <= KeepWithin + 1e-9);
	assert(AssistYaw(52, -25) > 25);            // the other side, if they lie there
	assert(Near(AssistYaw(-10, -25), -10));     // never past the person
	assert(Near(AssistYaw(-120, -25), -YawLimit));
}

static void Spin()
{
	FRamp Rate;
	Rate.Set(1.0);
	assert(Near(Rate.Value(), 1));
	Rate.Go(0.0, 6.0);
	double Last = 1.0;
	for (int I = 0; I < 60; ++I) { Rate.Tick(0.1); assert(Rate.Value() <= Last + 1e-12); Last = Rate.Value(); }
	assert(Near(Rate.Value(), 0, 1e-9));
	Rate.Go(1.0, 4.0); Rate.Tick(2.0);
	assert(Near(Rate.Value(), 0.5));
	Rate.Go(0.0, 0.0);
	assert(Near(Rate.Value(), 0));
	assert(Near(2 * Pi / SpinRadPerSecond, 21.2, 0.05));   // one lap, as the design counts it
}

static void Moon()
{
	assert(Near(2 * AngularRadiusDeg(MoonRadiusKm, RangeFarKm), 10.2, 0.1));
	const double Close = 2 * AngularRadiusDeg(MoonRadiusKm, RangeNearKm);
	assert(Close > 38 && Close < 43);
	assert(Near(AngularRadiusDeg(10, 5), 90));
	assert(Near(RangeAtClock(17.0), RangeFarKm) && Near(RangeAtClock(17 + 52 / 60.0), RangeFarKm) && Near(RangeAtClock(23 + 56 / 60.0), RangeNearKm, 1e-6));
	assert(RangeAtClock(20.7) < RangeFarKm && RangeAtClock(20.7) > RangeNearKm);
	assert(Near(HorizonDipDeg(20), 4.5, 0.1) && HorizonDipDeg(-1) == 0);
	double Least = 9, Most = 0;
	for (int I = 0; I < 4000; ++I)
	{
		const double Z = -1 + 2 * Noise01(I * 3 + 1), A = 2 * Pi * Noise01(I * 3 + 2), F = std::sqrt(1 - Z * Z);
		for (const FTone& T : { MoonTone({ F * std::cos(A), F * std::sin(A), Z }), JupiterTone({ F * std::cos(A), F * std::sin(A), Z }) })
		{
			assert(T.R >= 0 && T.R <= 1 && T.G >= 0 && T.G <= 1 && T.B >= 0 && T.B <= 1);
			Least = std::min(Least, Light(T)); Most = std::max(Most, Light(T));
		}
	}
	assert(Least < 0.12 && Most > 0.7);   // seas and cloud, not one grey ball
	for (double V : { 0.0, 0.3, 7.7, -12.4 }) { const double N = Fractal(V, -V, 2 * V, 6, 5u); assert(N >= 0 && N <= 1); }
}

static void Stone()
{
	assert(Near(StoneTrueKm(31), 352) && Near(StoneTrueKm(56), 0, 0.6));
	// What the bracket says is what the rules say.
	assert(Near(StoneTrueKm(38), 252, 2) && Near(StoneTrueKm(44), 172, 4) && Near(StoneTrueKm(50), 87, 3));
	double Last = 1e12;
	for (double T = 31; T <= 56.2; T += 0.05) { const double D = StoneDrawnM(T); assert(D < Last && D > 0); Last = D; }
	assert(Near(StoneDrawnM(56.2), StoneEndM, 1e-6) && Near(StoneDrawnM(80), StoneEndM, 1e-6));
	const auto Wide = [](double T) { return Deg(2.5 / StoneDrawnM(T)); };
	assert(Wide(52.5) < 0.01 && Wide(55.2) > 0.5 && Wide(56.15) > 8);   // a point, then a stone, for about a second
	assert(StonePointDeg(31) < StonePointDeg(50) && StonePointDeg(99) <= 0.2401);
}

static void Wreckage()
{
	for (int I = 0; I < 200; ++I)
	{
		const FVec P = Scatter(I, 200, 90.0, 4u);
		assert(Length(P) <= 90.0001);
		assert(Near(P.X, Scatter(I, 200, 90.0, 4u).X));
	}
	assert(Length(Scatter(0, 1, 90.0, 4u)) == 0);
	const FVec A = PieceAt({ 100, 0, 0 }, { -10, 0, 2 }, {}, 5.0);
	assert(Near(A.X, 50) && Near(A.Z, 10));
	assert(Near(PieceAt({ 100, 0, 0 }, { -10, 0, 2 }, {}, -3.0).X, 100));
	assert(Opened(0) < 0.2 && Opened(8) > 0.98 && Opened(1) > Opened(0.5));
	assert(IsFlying(0, 5) && !IsFlying(-0.1, 5) && !IsFlying(5, 5));
	assert(TrailKind(860, 1, 45) == ETrail::Leak && TrailKind(160000, 9, 8) == ETrail::ShootingStar && TrailKind(300000, 3, 10) == ETrail::Fireball);
	// Every shooting star of a shower gets its turn inside the shower's life.
	for (int I = 0; I < 9; ++I)
	{
		bool bSeen = false;
		double Own = 0;
		for (double Age = 0; Age < 8; Age += 0.02) { const double P = StarPhase(I, 9, 8, Age, 3u, Own); if (P >= 0) { bSeen = true; assert(P < 1 && StarGlow(P) >= 0 && StarGlow(P) <= 1); } }
		assert(bSeen && StarPhase(I, 9, 8, 8.0, 3u, Own) < 0);
	}
}

static void Screen()
{
	assert(Lids(-1, .6, .8, .8) == 0 && Near(Lids(0.6, .6, .8, .8), 1) && Near(Lids(1.2, .6, .8, .8), 1) && Lids(2.2, .6, .8, .8) == 0);
	assert(Lids(0.3, .6, .8, .8) > 0.4 && Lids(1.8, .6, .8, .8) < 0.6);
	assert(Near(FlashWhite(0, .12, .4, false), 1) && FlashWhite(1.2, .12, .4, false) < 0.01);
	double Most = 0;
	for (double T = 0; T < 3; T += 0.01)
	{
		const double W = FlashWhite(T, .12, .4, true), Next = FlashWhite(T + 0.01, .12, .4, true);
		Most = std::max(Most, W);
		assert(std::fabs(Next - W) < 0.04);   // no jump anywhere: that is the point of the setting
	}
	assert(Near(Most, ReducedWhite, 1e-3) && FlashWhite(FlashSeconds, .12, .4, true) < 0.01 && FlashWhite(FlashSeconds, .5, .8, false) < 0.01);
	for (double T = 0; T < 20; T += 0.01)
	{
		for (double S : { 0.8, 1.2, 8.0, 12.0 }) assert(ShakeNow(T, S) >= 0 && ShakeNow(T, S) <= 1);
		const FShake K = ShakeAt(T, 1.0);
		assert(std::fabs(K.Pitch) <= 1.11 && std::fabs(K.Yaw) <= 0.81 && std::fabs(K.Roll) <= 1.51);
	}
	assert(ShakeNow(12, 12) == 0 && ShakeNow(6, 12) == 1 && ShakeNow(0.79, 0.8) < 0.1);
	assert(BreathFov(1, 0, 1, 12) == 0 && std::fabs(BreathFov(11.25, 1.5, 1, 12)) <= 1.5);
	assert(BlurFStop(0.35) > BlurFStop(0.7) && BlurFStop(0) > 30);
}

static void WayDown()
{
	assert(Air(44) == 0 && Air(50) < 0.1 && Air(BlueAt) > 0.999 && Heat(44) == 0 && Heat(52) > 0.95 && Heat(58) == 0);
	assert(HeatTone(0).G < HeatTone(0.5).G && HeatTone(1).B > HeatTone(0.5).B);
	assert(CloudVeil(74) == 0 && CloudVeil(CloudAt + 0.2) > 0.99 && CloudVeil(78) == 0);
	// Black, indigo, blue; and always brighter towards the sun than away from it.
	assert(Light(SkyTone(60, 90, 0)) < 0.002);
	double Last = -1;
	for (double A = 0; A <= 1.0; A += 0.05) { const double L = Light(SkyTone(50, 90, A)); assert(L >= Last - 1e-9); Last = L; }
	const FTone Noon = SkyTone(50, 90, 1);
	assert(Noon.B > Noon.G && Noon.G > Noon.R);
	for (double A = 0.2; A <= 1.0; A += 0.2) assert(SkyTone(2, 0, A).R > SkyTone(2, 150, A).R);
	assert(Light(SkyTone(-60, 90, 1)) < Light(SkyTone(1, 90, 1)));
	for (double E = -89; E < 89; E += 1) assert(std::fabs(Light(SkyTone(E, 30, 1)) - Light(SkyTone(E + 1, 30, 1))) < 0.08);   // no edge in the sky
	double Least = 9, Most = 0;
	for (double X = -3000; X < 3000; X += 61) for (double Y = -900; Y < 900; Y += 37)
	{
		const double L = Light(GroundTone(X, Y));
		assert(L >= 0 && L <= 1);
		Least = std::min(Least, L); Most = std::max(Most, L);
	}
	assert(Least < 0.09 && Most > 0.35);
}

// ── The tables these rules are fed with ──────────────────────────
static std::vector<std::vector<std::string>> Csv(const char* Name)
{
	// From QuietRiftEnigma or from Tools/Tests.
	std::ifstream In(std::string("Content/QuietRift/Data/Prologue/") + Name);
	if (!In) In.open(std::string("../../Content/QuietRift/Data/Prologue/") + Name);
	assert(In.good());
	std::vector<std::vector<std::string>> Rows;
	std::string Line;
	while (std::getline(In, Line))
	{
		while (!Line.empty() && (Line.back() == '\r' || Line.back() == '\n')) Line.pop_back();
		if (Line.empty()) continue;
		std::vector<std::string> Cells(1);
		bool bQuoted = false;
		for (char C : Line)
		{
			if (C == '"') bQuoted = !bQuoted;
			else if (C == ',' && !bQuoted) Cells.emplace_back();
			else Cells.back() += C;
		}
		Rows.push_back(Cells);
	}
	Rows.erase(Rows.begin());
	return Rows;
}

static double Number(const std::string& Cell, const char* Name)
{
	const std::size_t At = Cell.find(std::string(Name) + "=");
	assert(At != std::string::npos);
	return std::stod(Cell.substr(At + std::string(Name).size() + 1));
}

static void Tables()
{
	std::map<std::string, std::vector<FShotKey>> Tracks;
	const std::map<std::string, EEase> Eases = { { "Linear", EEase::Linear }, { "EaseIn", EEase::EaseIn }, { "EaseOut", EEase::EaseOut }, { "EaseInOut", EEase::EaseInOut }, { "Cut", EEase::Cut } };
	for (const auto& Row : Csv("DT_PrologueCameraKeys.csv"))
	{
		FShotKey Key;
		Key.Time = std::stof(Row[2]);
		Key.At = { Number(Row[3], "X"), Number(Row[3], "Y"), Number(Row[3], "Z") };
		Key.Pitch = Number(Row[4], "Pitch"); Key.Yaw = Number(Row[4], "Yaw"); Key.Roll = Number(Row[4], "Roll");
		Key.Fov = std::stod(Row[5]);
		Key.Ease = Eases.at(Row[6]);
		std::vector<FShotKey>& Track = Tracks[Row[1]];
		assert(Track.empty() || Track.back().Time < Key.Time);
		Track.push_back(Key);
	}
	float Until = 0.f;
	for (const auto& Row : Csv("DT_PrologueShots.csv"))
	{
		const float Start = std::stof(Row[1]), End = std::stof(Row[2]);
		assert(Start == Until && End > Start);   // no gap, no overlap
		Until = End;
		if (Row[3] == "Black") { assert(Row[4].empty()); continue; }
		const std::vector<FShotKey>& Track = Tracks.at(Row[4]);
		assert(Track.front().Time <= Start && Track.back().Time >= End);
	}
	assert(Until == QRPrologueRules::FallSeconds);

	// The two shots from outside look at what they are about.
	const auto Aim = [&](const char* Track, float Time, const FVec& At, double& OutYaw, double& OutPitch)
	{
		FShotKey Eye;
		assert(SampleKeys(Tracks.at(Track).data(), int(Tracks.at(Track).size()), Time, Eye));
		const FVec To = At + Eye.At * -1.0;
		OutYaw = TurnBetween(Eye.Yaw, Deg(std::atan2(To.Y, To.X)));
		OutPitch = Deg(std::atan2(To.Z, std::hypot(To.X, To.Y))) - Eye.Pitch;
		return Length(To);
	};
	double Yaw = 0, Pitch = 0;
	std::map<std::string, std::vector<std::string>> Debris;
	for (const auto& Row : Csv("DT_PrologueDebris.csv")) Debris[Row[0]] = Row;
	const auto Place = [&](const char* Id, double Age) { const auto& R = Debris.at(Id); return PieceAt({ Number(R[7], "X"), Number(R[7], "Y"), Number(R[7], "Z") }, { Number(R[9], "X"), Number(R[9], "Y"), Number(R[9], "Z") }, {}, Age); };
	const auto Merged = [&](float Time) { FShotKey K; const std::vector<FShotKey>& A = Tracks.at("POD_F07"), & B = Tracks.at("POD_F09"); const FShotKey Two[] = { A.back(), B.front() }; SampleKeys(Two, 2, Time, K); return K; };
	for (float T = 64.2f; T < 72.f; T += 0.5f)
	{
		const FVec Pod = Merged(T).At;
		assert(Aim("F08_Wide", T, Pod, Yaw, Pitch) < 20000 && std::fabs(Yaw) < 15 && std::fabs(Pitch) < 9);      // the pod under its drogue
		if (T < 71.f) { Aim("F08_Wide", T, Merged(64.f).At + Place("F08_Streak_01", T - 64.0), Yaw, Pitch); assert(std::fabs(Yaw) < 17 && std::fabs(Pitch) < 10); }   // and the streak behind it
	}
	// The aft half and its pods stand in F05.
	const FVec Let{ 0, 0, -20000 };
	for (float T = 34.2f; T < 44.f; T += 0.7f)
	{
		const double Away = Aim("F05_Wide", T, Let + Place("F04_Pods_01", T - 32.2), Yaw, Pitch);
		assert(std::fabs(Yaw) < 18 && std::fabs(Pitch) < 11 && Away < 400000);
	}
	// 613 is in the window at the end of F04.
	FShotKey Pod;
	SampleKeys(Tracks.at("POD_F04").data(), int(Tracks.at("POD_F04").size()), 33.9f, Pod);
	const FVec Neighbour = Let + Place("F04_Pods_03", 33.9 - 32.6) + Pod.At * -1.0;
	assert(std::fabs(TurnBetween(Pod.Yaw, Deg(std::atan2(Neighbour.Y, Neighbour.X)))) < 40 && Length(Neighbour) > 400);
	// The crate bursts where the seed potatoes start, and they pass close by.
	const double Burst = std::stod(Debris.at("F02_Field_26")[2]);
	const FVec Crate = Place("F02_Field_25", Burst - std::stod(Debris.at("F02_Field_25")[2])), Seeds = Place("F02_Field_26", 0);
	assert(Length(Crate + Seeds * -1.0) < 80);
	const FVec Passing = Place("F02_Field_26", 9.0 - Burst);
	assert(Passing.X < 150 && std::fabs(Passing.Y) < 260);
}

int main()
{
	Keys(); Head(); Spin(); Moon(); Stone(); Wreckage(); Screen(); WayDown(); Tables();
	std::puts("prologue scene: OK");
	return 0;
}
