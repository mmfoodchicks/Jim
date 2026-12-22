#pragma once

#include <algorithm>

// What animals give may be used in place of what a recipe asks for: any hide
// for raw hide, a Glasshorn for glass shards. A recipe names one thing; the
// crafting component takes that first and these after it, in the order below.
//
// The design documents count every animal's yield as "Hide: N units" and call
// the Glasshorn an optics resource; which part stands for what is ours. The
// counts go by weight, a hide by its size.
//
// Not in the list on purpose: the hide and chest plate of an Ironstag and the
// ribbons of a Suture Wisp. They have gear of their own, and nobody should find
// one cut up for a satchel.
//
// Rules for a new line: no recipe may name both sides of it, and no recipe may
// name two things one part stands for. Tools/Tests/stand_ins.cpp checks that,
// and test_dismantle.py that nothing is gained by it.
//
// No engine types, so the tests run this file.
namespace QRStandIn
{
	// Take pieces of Uses count as For pieces of Wants.
	struct FRow { const char* Wants; const char* Uses; int Take; int For; };

	inline constexpr FRow Rows[] = {
		// A small hide is one raw hide, a large one two, a Pillarback's three.
		{"MAT_RAW_HIDE",      "MAT_RUNNER_HIDE",      1, 1},
		{"MAT_RAW_HIDE",      "MAT_STALKER_HIDE",     1, 1},
		{"MAT_RAW_HIDE",      "MAT_BOAR_HIDE",        1, 1},
		{"MAT_RAW_HIDE",      "MAT_COURSER_HIDE",     1, 1},
		{"MAT_RAW_HIDE",      "MAT_GRAZER_HIDE",      1, 2},
		{"MAT_RAW_HIDE",      "MAT_DRAY_HIDE",        1, 2},
		{"MAT_RAW_HIDE",      "MAT_VAULT_HIDE",       1, 2},
		{"MAT_RAW_HIDE",      "MAT_HAULER_HIDE_HEAVY",1, 3},
		// "Skin layered like tire tread": cut into strips it is as good as rubber.
		{"MAT_RUBBER_STRIP",  "MAT_VAULT_HIDE",       1, 4},
		{"MAT_SINEW_STRAND",  "MAT_FILAMENT_CORD",    1, 2},
		{"MAT_MEMBRANE_FIN",  "MAT_VANE_QUILL",       1, 1},
		{"MAT_BONE_MEDIUM",   "MAT_BOAR_TUSK",        1, 1},
		{"MAT_BONE_MEDIUM",   "MAT_BONE_LARGE",       1, 2},
		{"MAT_BONE_DENSE",    "MAT_BOAR_TUSK",        1, 1},
		{"MAT_BONE_DENSE",    "MAT_BONE_HEAVY",       1, 2},
		{"MAT_BONE_LARGE",    "MAT_BONE_HEAVY",       1, 1},
		{"MAT_BONE_LARGE",    "MAT_PILLAR_BONE",      1, 2},
		{"MAT_CERAMIC_PLATE", "MAT_DIGGER_CARAPACE",  1, 1},
		{"MAT_CERAMIC_PLATE", "MAT_SHELLMAW_PLATE",   1, 1},
		{"MAT_SHELLMAW_PLATE","MAT_DIGGER_CARAPACE",  1, 1},
		{"MAT_GLASS_SHARD",   "MAT_GLASSHORN",        1, 2},
		{"MAT_CLEAR_GRIT",    "MAT_MINERAL_CRUST",    1, 1},
		{"MAT_FLUX_PEBBLE",   "MAT_MINERAL_SHARD",    1, 1},
		{"MAT_MAGNET_GRAIN",  "MAT_FERRIC_ANTLER",    1, 2},
		{"CON_FILTER_MEMBRANE","MAT_LEECH_MEMBRANE",  1, 1},
	};
	inline constexpr int RowCount = int(sizeof(Rows) / sizeof(Rows[0]));

	// How many of Wants this many pieces stand for.
	constexpr int Worth(const FRow& R, int Have) { return Have <= 0 ? 0 : Have / R.Take * R.For; }

	// Pieces to take for what is still missing. A piece is not cut in two: the
	// last one may be more than was asked for, and the rest of it is waste.
	constexpr int Pieces(const FRow& R, int Missing, int Have)
	{
		if (Missing <= 0 || Have < R.Take) return 0;
		return std::min(Have / R.Take, (Missing + R.For - 1) / R.For) * R.Take;
	}
}
