// Run from QuietRiftEnigma: c++ -std=c++20 Tools/Tests/guest_roster.cpp -o /tmp/qr_guests && /tmp/qr_guests
#include "../../Source/QuietRiftEnigma/Public/QRGuestRoster.h"
#include <cassert>
#include <cmath>

int main()
{
	using namespace QRGuestRoster;
	assert(Key("7656119", true, "Mara") == "id:7656119");
	assert(Key("DESKTOP-1234", false, "Mara") == "name:Mara");   // null subsystem id is not stable
	assert(Key("", true, "Mara") == "name:Mara");
	assert(Key("", false, "").empty());

	FApplied Visits;
	assert(!Visits.BeginVisit(""));                 // unkeyed guests are never tracked
	assert(Visits.BeginVisit("name:Mara"));         // first join: apply
	assert(!Visits.BeginVisit("name:Mara"));        // a second pawn in the same visit: do not apply again
	assert(Visits.IsVisiting("name:Mara"));
	assert(Visits.BeginVisit("name:Ilya"));
	Visits.EndVisit("name:Mara");
	assert(!Visits.IsVisiting("name:Mara") && Visits.IsVisiting("name:Ilya"));
	assert(Visits.BeginVisit("name:Mara"));         // rejoin: apply once more
	Visits.Reset();
	assert(Visits.BeginVisit("name:Ilya"));

	// Nobody lands on the anchor or on each other.
	float Xs[16], Ys[16];
	for (int i = 0; i < 16; ++i)
	{
		RingOffsetCm(i, Xs[i], Ys[i]);
		assert(std::hypot(Xs[i], Ys[i]) >= 249.0f);
		for (int j = 0; j < i; ++j)
			assert(std::hypot(Xs[i] - Xs[j], Ys[i] - Ys[j]) > 100.0f);
	}
	float X = 0, Y = 0;
	RingOffsetCm(-3, X, Y);
	assert(std::hypot(X, Y) >= 249.0f);
	return 0;
}
