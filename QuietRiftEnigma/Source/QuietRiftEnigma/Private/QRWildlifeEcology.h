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

	// How far a hunter picks a person out as prey, in cm. Stance and pace
	// matter: creeping gets you to about a tenth of its range, sprinting
	// is noticed at most of it. Hunters see better than people at night.
	inline double HuntNotice(double Radius, double Speed, bool Crouched, bool Night)
	{
		double Share = Crouched ? (Speed < 15. ? .10 : .20) : Speed < 15. ? .30 : Speed < 450. ? .45 : .70;
		if (Night) Share *= 1.3;
		return Radius * (Share > 1. ? 1. : Share);
	}

	// Voice pitch from body mass: a 30 kg ripper yaps, a 600 kg stag rumbles.
	inline float VoicePitch(float MassKg)
	{
		const float P = 1.45f - .0016f * MassKg;
		return P < .55f ? .55f : P > 1.5f ? 1.5f : P;
	}
}
