#pragma once

#include <string>
#include <vector>

// Sleeping when more than one person plays, engine-free
// (Tools/Tests/night_rules.cpp).
//
// Time is the same for everybody, so it jumps only when everybody who is alive
// has lain down or agreed to it. Until then nothing happens but a line on every
// screen that says who is waited for. Whoever gets up is waited for again; a
// blow to anybody who is in on it ends the whole thing. Played alone there is
// nobody to wait for. Numbers are ours.
namespace QRNight
{
	constexpr double DarkSeconds = 1.6;    // the screen goes dark, then the time has passed
	constexpr double StirCm      = 70.0;   // this far from where they lay down: got up

	struct FPerson
	{
		bool bLies = false, bAgrees = false;
		double MovedCm = 0.0;        // since they lay down
		double SinceIn = 0.0;        // seconds since they lay down or agreed
		double SinceHurt = 1.0e9;    // seconds since a blow
		double SinceFight = 1.0e9;   // seconds since a shot, or since something was after them

		bool IsIn() const { return bLies || bAgrees; }
		bool WasHurt() const { return IsIn() && SinceHurt < SinceIn; }
		// Got up, or has something else to do now than let the night pass.
		bool IsOut() const { return (bLies && MovedCm > StirCm) || (IsIn() && SinceFight < SinceIn); }
	};

	enum class EStep
	{
		Nobody,      // nobody lies down: there is nothing to wait for
		Hurt,        // somebody was hurt: everybody is up
		Waits,
		Everybody,   // it goes dark now
	};

	inline EStep Judge(const std::vector<FPerson>& Alive)
	{
		bool bAnyLies = false, bAll = true;
		for (const FPerson& P : Alive)
		{
			if (P.WasHurt()) return EStep::Hurt;
			const bool bIn = P.IsIn() && !P.IsOut();
			bAnyLies = bAnyLies || (bIn && P.bLies);
			bAll = bAll && bIn;
		}
		return !bAnyLies ? EStep::Nobody : bAll ? EStep::Everybody : EStep::Waits;
	}

	// "Ana", "Ana and Ben", "Ana, Ben and Cleo"
	inline std::string Names(const std::vector<std::string>& Who)
	{
		std::string Out;
		for (std::size_t I = 0; I < Who.size(); ++I)
			Out += (I == 0 ? "" : I + 1 == Who.size() ? " and " : ", ") + Who[I];
		return Out;
	}

	inline std::string Line(const std::vector<std::string>& Lying, const std::vector<std::string>& Awaited, bool bNight)
	{
		if (Lying.empty()) return {};
		std::string Out = Names(Lying) + (Lying.size() == 1 ? " wants" : " want")
			+ (bNight ? " to sleep until dawn." : " to rest for a while.");
		if (!Awaited.empty()) Out += "  Waiting for " + Names(Awaited) + ".";
		return Out;
	}
}
