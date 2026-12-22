#pragma once
#include <cmath>

// Mount rules with no engine types, so Tools/Tests/mount_rules.cpp can run
// them. Centimetres, seconds and kilograms; stress is 0..100.
// Numbers follow the Mounts addendum (GDD chapters 22-23) where it gives one.
namespace QRMountRules
{
	constexpr double RiderKg      = 80.0;
	constexpr double CalmStress   = 45.0;   // a panic ends below this
	constexpr double MinCareHours = 8.0;    // one counted feed per this many game-hours
	constexpr double RunAgainAt   = 0.25;   // a winded mount runs again at this share of stamina

	inline double Clamp(double V, double Lo, double Hi) { return V < Lo ? Lo : V > Hi ? Hi : V; }

	// A feed always calms. It adds a day of trust only this often.
	inline bool CareCounts(double HoursSinceCare, bool bEverCared)
	{
		return !bEverCared || HoursSinceCare >= MinCareHours;
	}

	// Does a mount animal let this person walk up to it?
	// Wild: only someone crouched who carries fodder. After the first feed:
	// anyone who isn't running. Never the one who just hurt it.
	inline bool Tolerates(bool bTamed, double DaysTamed, bool bCarriesFodder, bool bCrouched,
		double Speed, bool bPanicking, bool bHurtByThem)
	{
		if (bPanicking || bHurtByThem) return false;
		if (bTamed) return true;
		if (Speed > 450.0) return false;
		if (DaysTamed >= 1.0) return true;
		return bCarriesFodder && bCrouched;
	}

	// 1 at or under capacity, 1.9 at double (GDD 8.1 EncumbranceFactor).
	inline double Encumbrance(double LoadKg, double CapacityKg)
	{
		if (CapacityKg <= 0.0) return 1.9;
		return 1.0 + 0.9 * Clamp(LoadKg / CapacityKg - 1.0, 0.0, 1.0);
	}

	enum class EPace { Stand, Walk, Run };

	inline EPace Pace(bool bInput, bool bWantsRun, bool bWinded)
	{
		if (!bInput) return EPace::Stand;
		return bWantsRun && !bWinded ? EPace::Run : EPace::Walk;
	}

	struct FStamina
	{
		double Value = 100.0;
		bool bWinded = false;
	};

	inline FStamina StepStamina(FStamina S, EPace P, double Dt, double Max, double DrainRun,
		double Regen, double Enc)
	{
		if (P == EPace::Run) S.Value -= DrainRun * Enc * Dt;
		else S.Value += Regen * (P == EPace::Stand ? 1.0 : 0.5) * Dt;
		S.Value = Clamp(S.Value, 0.0, Max);
		if (S.Value <= 0.0) S.bWinded = true;
		else if (S.Value >= Max * RunAgainAt) S.bWinded = false;
		return S;
	}

	// An overloaded mount is slower: about two thirds speed at double load.
	inline double Speed(EPace P, double Walk, double Run, double Enc)
	{
		const double Base = P == EPace::Run ? Run : P == EPace::Walk ? Walk : 0.0;
		return Base / (1.0 + (Enc - 1.0) * 0.6);
	}

	// A gunshot beside the mount is 30 stress and fades to nothing at Radius.
	inline double NoiseStress(double Distance, double Radius, bool bLoud)
	{
		if (Radius <= 0.0 || Distance >= Radius) return 0.0;
		return (bLoud ? 30.0 : 9.0) * (1.0 - Distance / Radius);
	}

	inline double DamageStress(double Damage, double MaxHealth)
	{
		if (Damage <= 0.0 || MaxHealth <= 0.0) return 0.0;
		return Clamp(15.0 + 60.0 * Damage / MaxHealth, 0.0, 60.0);
	}

	// Panic has hysteresis: in at the threshold, out below CalmStress.
	inline bool Panicking(bool bWas, double Stress, double Threshold)
	{
		return bWas ? Stress >= CalmStress : Stress >= Threshold;
	}

	// Sides to try when getting off, in degrees from the mount's facing.
	// Left first, never straight ahead of a running animal until last.
	constexpr double DismountAngles[] = {90.0, -90.0, 135.0, -135.0, 180.0, 45.0, -45.0, 0.0};
	constexpr int DismountAngleCount = 8;

	struct FVec2 { double X = 0.0, Y = 0.0; };

	// Stick axes (forward, right) to a world direction for a view yaw in
	// radians. Length is at most 1; a dead stick gives zero.
	inline FVec2 Steer(double Forward, double Right, double Cos, double Sin)
	{
		FVec2 Out{Forward * Cos - Right * Sin, Forward * Sin + Right * Cos};
		const double Len2 = Out.X * Out.X + Out.Y * Out.Y;
		if (Len2 < 0.01) return {};
		if (Len2 > 1.0)
		{
			const double Inv = 1.0 / std::sqrt(Len2);
			Out.X *= Inv; Out.Y *= Inv;
		}
		return Out;
	}
}
