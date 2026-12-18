#include "../../Source/QuietRiftEnigma/Private/QRLocomotion.h"
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace QRLocomotion;

static FGaitInput Move(double Vx, double Vy, double Fx = 1, double Fy = 0, bool bRun = false)
{
	FGaitInput In;
	In.VelX = Vx; In.VelY = Vy; In.FwdX = Fx; In.FwdY = Fy;
	In.WalkAt = 20; In.RunAt = 450; In.bRunWhenMoving = bRun;
	return In;
}

int main()
{
	// Standing still and creeping under the threshold stay idle.
	assert(PickGait(Move(0, 0), EGait::Idle).Gait == EGait::Idle);
	assert(PickGait(Move(15, 0), EGait::Idle).Gait == EGait::Idle);

	// Forward walk and run, with the clip running forward.
	FGaitPick P = PickGait(Move(120, 0), EGait::Idle);
	assert(P.Gait == EGait::Walk && !P.bBackward && ClipRate(P, 120) == 1.0);
	P = PickGait(Move(600, 0), EGait::Walk);
	assert(P.Gait == EGait::Run && !P.bBackward);

	// Hysteresis: a body easing to a stop or rubbing a wall keeps its clip.
	assert(PickGait(Move(15, 0), EGait::Walk).Gait == EGait::Walk);
	assert(PickGait(Move(11, 0), EGait::Walk).Gait == EGait::Idle);
	assert(PickGait(Move(400, 0), EGait::Run).Gait == EGait::Run);
	assert(PickGait(Move(400, 0), EGait::Walk).Gait == EGait::Walk);
	assert(PickGait(Move(380, 0), EGait::Run).Gait == EGait::Walk);
	// Speed flickering around the walk threshold settles on one clip.
	{
		EGait G = EGait::Idle;
		int Changes = 0;
		for (int i = 0; i < 40; ++i)
		{
			const double Speed = 20 + ((i % 2) ? 6 : -6);
			const EGait Next = PickGait(Move(Speed, 0), G).Gait;
			if (Next != G) ++Changes;
			G = Next;
		}
		assert(Changes <= 1);
	}

	// Moving straight backward: reversed walk, never a run, even when fast
	// or when the state asks for running.
	P = PickGait(Move(-150, 0), EGait::Idle);
	assert(P.Gait == EGait::Walk && P.bBackward);
	assert(ClipRate(P, 150) < 0);
	P = PickGait(Move(-700, 0, 1, 0, true), EGait::Run);
	assert(P.Gait == EGait::Walk && P.bBackward);

	// Backward relative to the facing, in any world direction.
	for (int Deg = 0; Deg < 360; Deg += 15)
	{
		const double R = Deg * 3.14159265358979 / 180.0;
		const double Fx = std::cos(R), Fy = std::sin(R);
		const FGaitPick B = PickGait(Move(-Fx * 200, -Fy * 200, Fx, Fy), EGait::Walk);
		assert(B.bBackward && B.Gait == EGait::Walk);
		const FGaitPick F = PickGait(Move(Fx * 200, Fy * 200, Fx, Fy), EGait::Walk);
		assert(!F.bBackward && F.Gait == EGait::Walk);
	}

	// Sideways (strafing / mid-turn): a forward walk, never a run start.
	P = PickGait(Move(0, 600), EGait::Walk);
	assert(P.Gait == EGait::Walk && !P.bBackward && P.bSideways);
	// A runner turning through 80 deg keeps running instead of flickering.
	{
		const double R = 80 * 3.14159265358979 / 180.0;
		P = PickGait(Move(std::cos(R) * 600, std::sin(R) * 600), EGait::Run);
		assert(P.Gait == EGait::Run);
		P = PickGait(Move(std::cos(R) * 600, std::sin(R) * 600), EGait::Walk);
		assert(P.Gait == EGait::Walk);
	}

	// Fleeing / charging run as soon as moving forward, walk otherwise.
	assert(PickGait(Move(100, 0, 1, 0, true), EGait::Walk).Gait == EGait::Run);
	assert(PickGait(Move(5, 0, 1, 0, true), EGait::Idle).Gait == EGait::Idle);

	// A 180 deg turn at 360 deg/s: the body slides backward briefly, so the
	// clip reverses instead of a forward walk moonwalking against travel.
	{
		int Backward = 0;
		for (int Step = 0; Step <= 10; ++Step)
		{
			const double FacingDeg = Step * 18.0; // 0.05 s steps at 360 deg/s
			const double R = FacingDeg * 3.14159265358979 / 180.0;
			const FGaitPick T = PickGait(Move(-200, 0, std::cos(R), std::sin(R)), EGait::Walk);
			if (T.bBackward) ++Backward;
			if (FacingDeg >= 120) assert(!T.bBackward);
		}
		assert(Backward > 0 && Backward < 11);
	}

	// Clip rate scales with speed and clamps.
	P = PickGait(Move(60, 0), EGait::Walk);
	assert(std::fabs(ClipRate(P, 120) - 0.65) < 1e-9);
	P = PickGait(Move(400, 0), EGait::Walk);
	assert(std::fabs(ClipRate(P, 120) - 1.6) < 1e-9);
	assert(ClipRate(PickGait(Move(0, 0), EGait::Idle), 120) == 1.0);

	// Mesh facing from a skeleton forward vector.
	double Yaw = 99;
	assert(YawFromForward(10, 0, 2, Yaw) && Yaw == 0);       // Blender creatures: nose +X
	assert(YawFromForward(0, 12, 2, Yaw) && Yaw == -90);     // UE mannequin: toes +Y
	assert(YawFromForward(0, -8, 2, Yaw) && Yaw == 90);      // faces -Y
	assert(YawFromForward(-30, 1, 2, Yaw) && Yaw == 180);    // authored backward
	assert(YawFromForward(9, 3, 2, Yaw) && Yaw == 0);        // splayed toes snap
	assert(!YawFromForward(1, 0.5, 2, Yaw));                 // too short to trust
	assert(!YawFromForward(10, 9, 2, Yaw));                  // diagonal: no guess

	// Chase progress: steady approach never stalls, a blocked chaser does.
	{
		FChaseProgress C;
		double Dist = 2000;
		for (double T = 0; T < 20; T += 0.25)
		{
			assert(!C.Stalled(T, Dist));
			Dist -= 50 * 0.25; // 50 cm/s: slow but steady
		}
		C.Reset();
		bool bStalled = false;
		double At = -1;
		for (double T = 0; T < 10; T += 0.25)
		{
			// Swaying at the shoreline: distance wobbles, never closes.
			const double D = 900 + ((int)(T * 4) % 2 ? 40 : -40);
			if (C.Stalled(T, D)) { bStalled = true; At = T; break; }
		}
		assert(bStalled && At >= 5.0 && At <= 5.5);
		// A target that outruns the chaser also ends the chase.
		C.Reset();
		bStalled = false;
		for (double T = 0; T < 10 && !bStalled; T += 0.25)
			bStalled = C.Stalled(T, 500 + T * 60);
		assert(bStalled);
	}

	std::puts("locomotion: all checks passed");
	return 0;
}
