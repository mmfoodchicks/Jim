#pragma once

// Centimetres and seconds. Keep simulation rules independent of animation
// availability so a missing optional take never changes perception or timing.
namespace QRWildlifeEcology
{
	constexpr float YoungScale = .72f;

	inline bool Senses(double Distance, double Radius, double Speed, bool Crouched, bool Visible, bool Sleeping)
	{
		if (Distance > Radius) return false;
		const double Hearing = Speed < 15. ? 160. : Crouched ? 400. : Speed < 450. ? 1000. : 2400.;
		if (Distance <= Hearing) return true;
		const double Vision = Radius * (Crouched ? .4 : Speed < 15. ? .75 : 1.);
		return Visible && !Sleeping && Distance <= Vision;
	}

	inline bool CanSleep(bool Night, bool Forager, bool Guarding)
	{
		return Night && Forager && !Guarding;
	}

	inline float GaitRate(float Speed, float Nominal, bool Young)
	{
		if (Nominal <= 0.f) return 1.f;
		const float Rate = Speed / (Nominal * (Young ? YoungScale : 1.f));
		return Rate < .65f ? .65f : Rate > 1.6f ? 1.6f : Rate;
	}

	// A controller uses centre coordinates. Tall, wide animals may touch
	// before their centres are within the authored reach.
	inline double Reach(double Authored, double RadiusA, double RadiusB)
	{
		const double Contact = RadiusA + RadiusB + 25.;
		return Authored > Contact ? Authored : Contact;
	}

	inline bool InReach(double Horizontal, double Vertical, double HalfHeightSum, double Range)
	{
		return Horizontal <= Range && Vertical <= HalfHeightSum + 15.;
	}
}
