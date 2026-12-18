// Copyright Quiet Rift: Enigma
//
// Shared locomotion maths for single-node animated bodies (wildlife, the
// colony dog, villagers, the player's third-person body). Standard library
// only, so Tools/Tests/locomotion.cpp can check it without the engine.
//
// Two questions every body asks each anim tick:
//   1. Which gait (idle / walk / run), and which way does the clip play?
//      Speed alone is not enough: a body that slides backward while it
//      turns, or a player backpedalling, must not play a forward walk.
//   2. Which way does the mesh face? Assets disagree (the UE mannequin
//      looks down +Y, the Blender creatures down +X, Fab animals vary),
//      so the yaw that lines the mesh up with the actor's +X comes from the
//      skeleton's own reference pose, snapped to a quarter turn.
#pragma once

#include <cmath>

namespace QRLocomotion
{
	enum class EGait : unsigned char { Idle, Walk, Run };

	struct FGaitInput
	{
		double VelX = 0, VelY = 0;   // planar velocity, cm/s
		double FwdX = 1, FwdY = 0;   // actor forward (any length)
		double WalkAt = 20;          // speed that starts the walk clip
		double RunAt = 450;          // speed that starts the run clip
		bool bRunWhenMoving = false; // fleeing / charging: run as soon as moving forward
	};

	struct FGaitPick
	{
		EGait Gait = EGait::Idle;
		double Speed = 0;     // planar speed, cm/s
		double Along = 0;     // signed speed along the actor's forward
		bool bBackward = false; // clip plays in reverse
		bool bSideways = false;
	};

	// Leave the walk below this share of WalkAt and the run below this
	// share of RunAt, so a body that hovers at a threshold (blocked against
	// a wall, easing into a stop) does not flicker between clips.
	constexpr double WalkHold = 0.6;
	constexpr double RunHold = 0.85;
	// Moving backward: the forward component is below -BackShare of speed
	// (about 110 deg or more off the facing).
	constexpr double BackShare = 0.35;
	// Run only while the facing roughly follows the travel (within 60 deg
	// to start, 90 deg to keep going).
	constexpr double RunEnterShare = 0.5;
	constexpr double RunKeepShare = 0.0;

	inline FGaitPick PickGait(const FGaitInput& In, EGait Prev)
	{
		FGaitPick Out;
		Out.Speed = std::sqrt(In.VelX * In.VelX + In.VelY * In.VelY);
		const double FLen = std::sqrt(In.FwdX * In.FwdX + In.FwdY * In.FwdY);
		const double Fx = FLen > 1e-6 ? In.FwdX / FLen : 1.0;
		const double Fy = FLen > 1e-6 ? In.FwdY / FLen : 0.0;
		Out.Along = In.VelX * Fx + In.VelY * Fy;

		const double WalkEnter = In.WalkAt;
		const double WalkLeave = In.WalkAt * WalkHold;
		const bool bMoving = Prev == EGait::Idle ? Out.Speed >= WalkEnter : Out.Speed >= WalkLeave;
		if (!bMoving) return Out;

		Out.bBackward = Out.Along < -BackShare * Out.Speed;
		Out.bSideways = !Out.bBackward && Out.Along < RunEnterShare * Out.Speed;
		if (Out.bBackward)
		{
			// Never run backward: a reversed walk reads as a backpedal.
			Out.Gait = EGait::Walk;
			return Out;
		}
		const double Share = Prev == EGait::Run ? RunKeepShare : RunEnterShare;
		const double RunLeave = In.RunAt * RunHold;
		const double RunFrom = Prev == EGait::Run ? RunLeave : In.RunAt;
		const bool bFacingTravel = Out.Along >= Share * Out.Speed;
		const bool bFast = Out.Speed >= RunFrom || In.bRunWhenMoving;
		Out.Gait = bFacingTravel && bFast ? EGait::Run : EGait::Walk;
		return Out;
	}

	// Clip rate for a gait: actual speed over the clip's authored speed,
	// clamped, negative when the body moves backward.
	inline double ClipRate(const FGaitPick& Pick, double Nominal, double Lo = 0.65, double Hi = 1.6)
	{
		if (Pick.Gait == EGait::Idle) return 1.0;
		const double Rate = Nominal > 1 ? Pick.Speed / Nominal : 1.0;
		const double Clamped = Rate < Lo ? Lo : (Rate > Hi ? Hi : Rate);
		return Pick.bBackward ? -Clamped : Clamped;
	}

	// Yaw in degrees that turns a mesh whose forward points along (X, Y)
	// in its own space onto +X, snapped to a quarter turn. Returns false
	// when the vector is too short or too far from an axis to trust.
	inline bool YawFromForward(double X, double Y, double MinLength, double& OutYaw)
	{
		const double Len = std::sqrt(X * X + Y * Y);
		if (Len < MinLength) return false;
		const double Ax = std::fabs(X) / Len, Ay = std::fabs(Y) / Len;
		// Within ~30 deg of an axis; a diagonal answer is noise, not intent.
		if ((Ax > Ay ? Ax : Ay) < 0.866) return false;
		double Facing = std::atan2(Y, X) * 180.0 / 3.14159265358979323846;
		Facing = std::round(Facing / 90.0) * 90.0;
		double Yaw = -Facing;
		if (Yaw <= -180.0) Yaw += 360.0;
		if (Yaw > 180.0) Yaw -= 360.0;
		if (Yaw == 0.0) Yaw = 0.0; // no negative zero in logs
		OutYaw = Yaw;
		return true;
	}

	// Pursuit progress: a chaser that has not closed at least MinGain on
	// its target in Window seconds while trying is stalled (blocked by
	// water, a cliff or a wall the nav mesh does not cross). Closing
	// MinGain opens a fresh window, so a slow but steady approach never
	// counts as a stall. WindowStart < 0 means no window yet.
	inline bool ChaseStalled(double& Anchor, double& WindowStart, double Now, double Distance,
		double Window = 5.0, double MinGain = 150.0)
	{
		if (WindowStart < 0 || Distance <= Anchor - MinGain)
		{
			Anchor = Distance;
			WindowStart = Now;
			return false;
		}
		return Now - WindowStart >= Window;
	}

	struct FChaseProgress
	{
		double Anchor = 0;
		double WindowStart = -1;
		void Reset() { Anchor = 0; WindowStart = -1; }
		bool Stalled(double Now, double Distance) { return ChaseStalled(Anchor, WindowStart, Now, Distance); }
	};
}
