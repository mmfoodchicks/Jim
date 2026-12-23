#pragma once

// What somebody short of breath is told, and when. The numbers of the breath
// itself are in QRHazardRules.h and QRSurvivalComponent: 100 is a full breath,
// below 5 health goes at 2 a second, clean air gives 8 a second back.
//
// The seconds below are ours. No engine types: Tools/Tests/air_rules.cpp runs
// this file as it is.
namespace QRAir
{
	enum class EFrom : unsigned char { Room, Dust, Vents, Rim };   // where the bad air is
	enum class EWord : unsigned char { Nothing, Short, Out, Back };

	constexpr float ChokeAt = 5.f;        // UQRSurvivalComponent::SuffocationThreshold
	constexpr float ToldSeconds = 40.f;   // this long before it hurts, at the latest
	constexpr float BackAt = 50.f;        // breath enough to say that it is over
	constexpr float AgainSeconds = 25.f, OutAgainSeconds = 8.f;

	// Seconds until it hurts. Clean air: never.
	constexpr float SecondsLeft(float Breath, float DrainPerSecond)
	{
		return DrainPerSecond <= 0.f ? 1.e9f : Breath <= ChokeAt ? 0.f : (Breath - ChokeAt) / DrainPerSecond;
	}

	struct FTold
	{
		bool bShort = false;     // has been told, and it is not over yet
		bool bOut = false;       // has been without any
		double At = -1000.;      // when it was last said
	};

	// Asked once a second. Now is any clock in seconds.
	constexpr EWord Next(FTold& Told, float Breath, float DrainPerSecond, double Now)
	{
		if (Breath <= ChokeAt && DrainPerSecond > 0.f)
		{
			if (Told.bOut && Now - Told.At < OutAgainSeconds) return EWord::Nothing;
			Told.bShort = Told.bOut = true;
			Told.At = Now;
			return EWord::Out;
		}
		if (DrainPerSecond <= 0.f)
		{
			if (!Told.bShort || Breath < BackAt) return EWord::Nothing;
			Told.bShort = Told.bOut = false;
			Told.At = -1000.;   // the next bad air is news again
			return EWord::Back;
		}
		if (SecondsLeft(Breath, DrainPerSecond) > ToldSeconds || (Told.bShort && Now - Told.At < AgainSeconds)) return EWord::Nothing;
		Told.bShort = true;
		Told.At = Now;
		return EWord::Short;
	}

	constexpr const char* Line(EWord Word, EFrom From)
	{
		switch (Word)
		{
		case EWord::Short:
			switch (From)
			{
			case EFrom::Room:  return "There is no air to breathe here. Get out, or wear a respirator.";
			case EFrom::Dust:  return "The dust takes your breath. Get under a roof, or wear a respirator.";
			case EFrom::Vents: return "Gas from the ground takes your breath. Get away from the vents, or wear a respirator.";
			case EFrom::Rim:   return "The air out here is running you short of breath. Turn back, or wear a respirator.";
			}
			return "";
		case EWord::Out:
			switch (From)
			{
			case EFrom::Room:  return "You are suffocating. Get out of here now.";
			case EFrom::Dust:  return "You are suffocating. Get under a roof now.";
			case EFrom::Vents: return "You are suffocating. Get away from the vents now.";
			case EFrom::Rim:   return "You are suffocating. Turn back now.";
			}
			return "";
		case EWord::Back: return "You can breathe again.";
		default: return "";
		}
	}
}
