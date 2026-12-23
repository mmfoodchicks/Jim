#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

// Numbers for what a guest asks for, engine-free (Tools/Tests/request_rules.cpp).
//
// A guest's machine changes nothing itself. It asks, the host does it and the
// result comes back (GDD 16: "All inventory mutations use server-authored
// transaction IDs to prevent dupes/desync"). Every such request carries a
// number that only goes up, one row of numbers per player whatever is asked:
//
//   guest  FAsker  gives the number. A second press on the same thing is held
//                  back until the first one has an answer.
//   host   FBook   does a number once. One it has seen, or one older than the
//                  last, does nothing, however late or often it comes.
//
// Things never leave the host's hands: what is not done stays where it was.
// Used by UQRInventoryComponent (Ask / Accept), which every guest request to
// touch goods goes through. The numbers below are ours.
namespace QRRequest
{
	// More presses than a quick hand makes are dropped and said so.
	constexpr double PerSecond = 10.0;
	constexpr double Burst     = 20.0;
	// After so long without an answer a press asks again, under the same number.
	constexpr double Patience  = 8.0;
	// Things that may wait for an answer at once.
	constexpr int MostOpen = 24;

	using FKey = std::uint64_t;   // what the request is about: an item, a station, a thing on the ground

	class FAsker
	{
	public:
		// The number to send, or 0: hold the press back. About 0 is nothing in
		// particular (one more in a queue) and is never held back.
		int Ask(FKey About, double Now)
		{
			for (FOpen& One : Open)
			{
				if (!About || One.About != About) continue;
				if (Now - One.Asked < Patience) return 0;
				One.Asked = Now;
				return One.Number;
			}
			if (static_cast<int>(Open.size()) >= MostOpen) return 0;
			Open.push_back({About, ++Last, Now});
			return Last;
		}

		// The host has dealt with every number up to this one.
		void Answered(int Number)
		{
			Open.erase(std::remove_if(Open.begin(), Open.end(),
				[Number](const FOpen& One) { return One.Number <= Number; }), Open.end());
			Last = std::max(Last, Number);   // somebody who comes back to their body goes on from its count
		}

		bool Waits(FKey About) const
		{
			return std::any_of(Open.begin(), Open.end(), [About](const FOpen& One) { return One.About == About; });
		}
		bool Idle() const { return Open.empty(); }

	private:
		struct FOpen { FKey About = 0; int Number = 0; double Asked = 0.0; };
		std::vector<FOpen> Open;
		int Last = 0;
	};

	enum class EVerdict { Do, Seen, TooFast };

	class FBook
	{
	public:
		EVerdict Judge(int Number, double Now)
		{
			if (Number <= Last) return EVerdict::Seen;
			Last = Number;
			Left = std::min(Burst, Left + std::max(0.0, Now - Filled) * PerSecond);
			Filled = Now;
			if (Left < 1.0) return EVerdict::TooFast;
			Left -= 1.0;
			return EVerdict::Do;
		}
		// Every number up to this one has been dealt with.
		int Answer() const { return Last; }

	private:
		int Last = 0;
		double Left = Burst, Filled = 0.0;
	};
}
