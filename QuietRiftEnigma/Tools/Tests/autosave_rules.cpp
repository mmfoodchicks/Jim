// g++ -std=c++17 -Wall -Wextra -Wshadow Tools/Tests/autosave_rules.cpp -o /tmp/autosave_rules && /tmp/autosave_rules
#include "../../Source/QRSaveNet/Public/QRAutosaveRules.h"
#include <cassert>
#include <cstdio>
using namespace QRAutosave;

namespace
{
	struct FRun { int Saves = 0, InDanger = 0, Said = 0; double First = -1.0; };

	// Plays Seconds second by second. Fight(t) says how long ago the last fight was.
	template <typename F>
	FRun Play(double Seconds, F Fight, bool bMidMove = false)
	{
		FKeeper K;
		K.Start(0.0, IntervalSeconds);
		FRun Out;
		for (double T = 0.0; T <= Seconds; T += 1.0)
		{
			FQuiet Q;
			Q.Fight = Fight(T);
			Q.bMidMove = bMidMove;
			const EStep Did = K.Step(T, Q);
			Out.Said += Did == EStep::SayItWaits;
			if (Did != EStep::Save && Did != EStep::SaveInDanger) continue;
			++(Did == EStep::Save ? Out.Saves : Out.InDanger);
			if (Out.First < 0.0) Out.First = T;
			K.Saved(T);
		}
		return Out;
	}
}

int main()
{
	// Quiet: one save every three minutes, and not a word about it.
	{
		const FRun R = Play(1000.0, [](double) { return 1.0e9; });
		assert(R.Saves == 5 && R.InDanger == 0 && R.Said == 0 && R.First == 180.0);
	}
	// Each gate on its own.
	{
		FQuiet Q;
		assert(IsCalm(Q));
		Q.Fight = 19.0; assert(!IsCalm(Q)); Q.Fight = 20.0; assert(IsCalm(Q));
		Q.Blow = 9.0;   assert(!IsCalm(Q)); Q.Blow = 10.0;  assert(IsCalm(Q));
		Q.Goods = 4.0;  assert(!IsCalm(Q)); Q.Goods = 5.0;  assert(IsCalm(Q));
		Q.bMidMove = true; assert(!IsCalm(Q));
	}
	// A short fight when the save is due: it comes 20 s after the last shot, unsaid.
	{
		const FRun R = Play(260.0, [](double T) { return T < 200.0 ? 0.0 : T - 200.0; });
		assert(R.Saves == 1 && R.First == 220.0 && R.Said == 0 && R.InDanger == 0);
	}
	// A long one: said once, saved as soon as it is over.
	{
		const FRun R = Play(330.0, [](double T) { return T < 300.0 ? 0.0 : T - 300.0; });
		assert(R.Saves == 1 && R.First == 320.0 && R.Said == 1 && R.InDanger == 0);
	}
	// It never waits longer than one more interval, and it is never dropped.
	{
		const FRun R = Play(900.0, [](double) { return 0.0; });
		assert(R.Saves == 0 && R.InDanger == 2 && R.First == 360.0 && R.Said == 2);
	}
	// Not even then in the middle of a move; the very next quiet second will do.
	{
		const FRun R = Play(2000.0, [](double) { return 0.0; }, true);
		assert(R.Saves + R.InDanger == 0 && R.Said == 1);
	}
	// A save by hand starts the count again.
	{
		FKeeper K;
		K.Start(0.0, IntervalSeconds);
		K.Saved(100.0);
		assert(!K.IsDue(279.0) && K.IsDue(280.0) && K.Waited(285.0) == 5.0);
		K.TryAgain(290.0, 10.0);   // the world could not be saved just then
		assert(!K.IsDue(299.0) && K.Step(300.0, FQuiet{}) == EStep::Save);
	}
	// Somebody who keeps moving goods all the time still gets their save.
	{
		FKeeper K;
		K.Start(0.0, IntervalSeconds);
		FQuiet Busy;
		Busy.Goods = 1.0;
		assert(K.Step(200.0, Busy) == EStep::Nothing && K.Step(360.0, Busy) == EStep::SaveInDanger);
	}
	std::puts("autosave rules ok");
}
