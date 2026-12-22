#pragma once
#include <cstring>

// Rules for working a carcass. Engine-free (Tools/Tests/butcher_rules.cpp).
// A body is taken apart in cuts, one tool stroke each. Each cut hands over a
// share of what is left on it, so a big animal is many strokes and more than
// one walk home.
namespace QRButcher
{
	// Meat and bone come off under any edge. Fine parts (hide, sinew,
	// glands, quills) need a knife: an axe or pick ruins that cut's share.
	enum class EPart { Meat, Fine, Bone };

	inline bool Has(const char* Id, const char* Word) { return std::strstr(Id, Word) != nullptr; }

	// Item ids are upper case (FOD_BOAR_MEAT, MAT_BONE_LARGE...).
	inline EPart PartOf(const char* Id)
	{
		if (!Id) return EPart::Fine;
		if (std::strncmp(Id, "FOD_", 4) == 0 || Has(Id, "_MEAT")) return EPart::Meat;
		if (Has(Id, "BONE") || Has(Id, "ANTLER") || Has(Id, "TUSK") || Has(Id, "TOOTH")
			|| Has(Id, "PLATE") || Has(Id, "CARAPACE") || Has(Id, "GLASSHORN") || Has(Id, "CRUST"))
			return EPart::Bone;
		return EPart::Fine;
	}

	// Strokes to take the body apart: 2 for a 20 kg runner, 12 for the giants.
	inline int Cuts(double MassKg)
	{
		const int N = 2 + int((MassKg > 0.0 ? MassKg : 0.0) / 45.0);
		return N < 2 ? 2 : N > 12 ? 12 : N;
	}

	// Bare hands tear off a scrap of meat this many times, no more.
	inline int HandTears(double MassKg) { return MassKg >= 120.0 ? 2 : 1; }

	// How much of Left comes off with this cut when CutsLeft remain
	// (this one included). Early parts come off first, late parts (bone)
	// once the meat is mostly gone. The last cut always takes the rest.
	inline int Share(int Left, int CutsLeft, bool bLate)
	{
		if (Left <= 0) return 0;
		if (CutsLeft <= 1) return Left;
		return bLate ? Left / CutsLeft : (Left + CutsLeft - 1) / CutsLeft;
	}

	// Meat left after scavengers and rot, never above what is on the body.
	inline int Spoil(int Left, int Loss) { return Loss <= 0 ? Left : Loss >= Left ? 0 : Left - Loss; }
}
