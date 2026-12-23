#pragma once

#include <algorithm>
#include <string_view>

// Spare magazines. Engine-free; Tools/Tests/magazine_rules.cpp.
//
// The design wants magazines as things you carry, filled in quiet moments. A
// gun always has its own magazine in it, so only the spares are items. What is
// in one: UQRItemInstance::LoadedRounds (-1 and 0 = empty), the kind of round
// in FittedParts, as on a gun. Pump gun and bolt rifles are loaded round by
// round and have none.
namespace QRMag
{
	struct FKind { const char* Id; const char* Round; int Holds; };

	// Holds = what the bare gun holds (UQRWeaponComponent::ConfigureForWeaponId).
	inline constexpr FKind Kinds[] =
	{
		{"MAG_PISTOL", "AMO_PISTOL", 15},
		{"MAG_SMG",    "AMO_SMG",    30},
		{"MAG_RIFLE",  "AMO_RIFLE",  30},
		{"MAG_DMR",    "AMO_DMR",    20},
	};

	constexpr const FKind* Find(std::string_view Id)
	{
		for (const FKind& K : Kinds) if (Id == K.Id) return &K;
		return nullptr;
	}

	// The magazine of a gun, by the plain round it takes.
	constexpr const FKind* ForRound(std::string_view Round)
	{
		for (const FKind& K : Kinds) if (Round == K.Round) return &K;
		return nullptr;
	}

	constexpr int In(const FKind& K, int Loaded) { return Loaded < 0 ? 0 : Loaded > K.Holds ? K.Holds : Loaded; }

	// Whether a spare is worth putting in: more than the gun has left, and not a
	// nearly empty one while loose rounds would fill the gun.
	constexpr bool Helps(const FKind& K, int Spare, int InGun, bool bLooseRounds)
	{
		return Spare > InGun && (!bLooseRounds || Spare * 2 >= K.Holds);
	}

	// Which of several: the fullest, but one within reach goes before one deep in
	// the pack unless that has half a magazine more. Then the kind loaded now.
	constexpr double Worth(const FKind& K, int Spare, bool bClose, bool bSameKind)
	{
		return Spare + (bClose ? K.Holds * 0.5 : 0.0) + (bSameKind ? 0.5 : 0.0);
	}

	// Seconds. Bare is the gun's own reload with its fitted parts.
	constexpr double SwapSeconds(double Bare) { return std::max(1.1, Bare * 0.7); }
	constexpr double LooseSeconds(double Bare, int Rounds) { return Bare + std::min(6.0, 0.15 * std::max(0, Rounds)); }

	// Filling one by hand: five rounds at a time, so that a break keeps what is in.
	inline constexpr int    AtATime = 5;
	inline constexpr double SecondsARound = 0.25;
}
