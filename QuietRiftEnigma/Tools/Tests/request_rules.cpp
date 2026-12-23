// g++ -std=c++17 -Wall -Wextra -Wshadow Tools/Tests/request_rules.cpp -o /tmp/request_rules && /tmp/request_rules
#include "../../Source/QRItems/Public/QRRequestRules.h"
#include <cassert>
#include <cstdio>
#include <map>
#include <random>
using namespace QRRequest;

int main()
{
	// One press, one number, one answer.
	{
		FAsker Me;
		FBook Host;
		const int A = Me.Ask(7, 0.0);
		assert(A == 1 && Me.Waits(7) && !Me.Waits(8) && !Me.Idle());
		assert(Me.Ask(7, 0.1) == 0);                 // the second press on the same thing waits
		const int B = Me.Ask(8, 0.1);
		assert(B == 2);                              // another thing does not
		assert(Host.Judge(A, 0.2) == EVerdict::Do);
		assert(Host.Judge(A, 0.3) == EVerdict::Seen);   // the same one again does nothing
		assert(Host.Judge(B, 0.3) == EVerdict::Do);
		assert(Host.Judge(A, 9.0) == EVerdict::Seen);   // nor does an old one that comes late
		assert(Host.Judge(0, 9.0) == EVerdict::Seen && Host.Judge(-4, 9.0) == EVerdict::Seen);
		Me.Answered(Host.Answer());
		assert(Me.Idle() && Me.Ask(7, 0.5) == 3);
	}
	// No answer: after a while the same number goes out again, never a new one.
	{
		FAsker Me;
		FBook Host;
		const int A = Me.Ask(7, 0.0);
		assert(Me.Ask(7, Patience - 0.1) == 0 && Me.Ask(7, Patience + 0.1) == A);
		assert(Me.Ask(7, Patience + 0.2) == 0);
		assert(Host.Judge(A, 20.0) == EVerdict::Do && Host.Judge(A, 20.0) == EVerdict::Seen);
	}
	// Five quick presses of "one more" are five requests.
	{
		FAsker Me;
		FBook Host;
		int Done = 0;
		for (int N = 0; N < 5; ++N) Done += Host.Judge(Me.Ask(0, 0.0), 0.0) == EVerdict::Do;
		assert(Done == 5 && !Me.Idle() && !Me.Waits(7));
		Me.Answered(Host.Answer());
		assert(Me.Idle());
	}
	// Somebody who comes back to their body goes on where its count stands.
	{
		FBook Host;
		for (int N = 1; N <= 57; ++N) Host.Judge(N, N);
		FAsker Fresh;
		Fresh.Answered(Host.Answer());
		assert(Fresh.Ask(1, 100.0) == 58 && Host.Judge(58, 100.0) == EVerdict::Do);
	}
	// The host's own orders are answered on the spot: a whole evening of them goes through.
	{
		FAsker Me;
		FBook Host;
		for (int N = 0; N < 10 * MostOpen; ++N)
		{
			assert(Host.Judge(Me.Ask(0, N), N) == EVerdict::Do);
			Me.Answered(Host.Answer());
		}
		assert(Me.Idle());
	}
	// Quick hands pass, a flood does not, and it is over in two seconds.
	{
		FBook Host;
		int Done = 0;
		for (int N = 1; N <= 200; ++N) Done += Host.Judge(N, 10.0) == EVerdict::Do;
		assert(Done == int(Burst));
		assert(Host.Judge(201, 10.05) == EVerdict::TooFast);
		assert(Host.Judge(202, 12.05) == EVerdict::Do);
		FBook Steady;
		for (int N = 1; N <= 500; ++N) assert(Steady.Judge(N, N / PerSecond) == EVerdict::Do);
	}
	// No more things wait at once than there is any use for.
	{
		FAsker Me;
		for (int N = 1; N <= MostOpen; ++N) assert(Me.Ask(FKey(N), 0.0) == N);
		assert(Me.Ask(1000, 0.0) == 0);
		Me.Answered(1);
		assert(Me.Ask(1000, 0.0) == MostOpen + 1);
	}
	// A bad line: requests come twice, late and out of order, or not at all, and
	// so do the answers. Two people move the same forty things between a pack and
	// a store. Nothing doubles, nothing vanishes, and nothing is done twice.
	std::mt19937 Dice(20261222);
	for (int Round = 0; Round < 200; ++Round)
	{
		struct FMail { int Who, Number, Thing; bool bStore; double When; };
		std::vector<FMail> Wire;
		FAsker Guest[2];
		FBook Host[2];
		int Where[40];                               // -1 = the store, 0 / 1 = whose pack
		for (int& W : Where) W = int(Dice() % 3) - 1;
		std::map<std::pair<int, int>, int> Times;    // (who, number) -> how often it was done
		for (int Step = 0; Step < 400; ++Step)
		{
			const double Now = Step * 0.1;
			const int Who = int(Dice() % 2), Thing = int(Dice() % 40);
			if (const int N = Guest[Who].Ask(FKey(Thing + 1), Now))
				for (int Copy = 0, Copies = int(Dice() % 4); Copy < Copies; ++Copy)
					Wire.push_back({Who, N, Thing, (Dice() & 1u) != 0, Now + double(Dice() % 30) * 0.1});
			for (std::size_t I = 0; I < Wire.size();)
			{
				if (Wire[I].When > Now) { ++I; continue; }
				const FMail Mail = Wire[I];
				Wire.erase(Wire.begin() + long(I));
				if (Host[Mail.Who].Judge(Mail.Number, Now) != EVerdict::Do) continue;
				++Times[{Mail.Who, Mail.Number}];
				int& At = Where[Mail.Thing];
				if (Mail.bStore && At == Mail.Who) At = -1;
				else if (!Mail.bStore && At == -1) At = Mail.Who;   // somebody else was first: nothing happens
			}
			if (Dice() % 3 == 0) Guest[Who].Answered(Host[Who].Answer());
		}
		for (const auto& Entry : Times) assert(Entry.second == 1);
		for (const int W : Where) assert(W >= -1 && W <= 1);
		for (int Who = 0; Who < 2; ++Who)
		{
			Guest[Who].Answered(Host[Who].Answer());
			assert(Guest[Who].Ask(500, 1000.0) > Host[Who].Answer());
		}
	}
	std::puts("request rules ok");
}
