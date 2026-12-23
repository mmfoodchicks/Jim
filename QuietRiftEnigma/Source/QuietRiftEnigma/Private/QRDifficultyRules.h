#pragma once

// How hard the world is (DIFFICULTY_MULT of the design: .85 / 1 / 1.15).
// One number for each of the four things it touches: blows a player takes,
// raids, hunters that come to the camp, and what lies about at the wrecks.
// Engine-free; tested by Tools/Tests/difficulty_rules.cpp.

namespace QRDifficulty
{
	enum ELevel : int { Easy = 0, Normal = 1, Hard = 2, Levels = 3 };

	inline int Clean(int Level) { return Level < Easy || Level >= Levels ? int(Normal) : Level; }
	inline int Next(int Level) { return (Clean(Level) + 1) % Levels; }

	inline float Threat(int Level)
	{
		const int L = Clean(Level);
		return L == Easy ? 0.85f : L == Hard ? 1.15f : 1.0f;
	}

	// How long another camp waits between two raids.
	inline float RaidGap(int Level) { return 1.0f / Threat(Level); }

	// The chance that something lies at a wreck. What is certain stays certain:
	// a key or a part the story needs must not depend on the difficulty.
	inline float LootChance(float Chance, int Level)
	{
		if (Chance >= 1.0f || Chance <= 0.0f) return Chance;
		const float Scaled = Chance / Threat(Level);
		return Scaled > 0.98f ? 0.98f : Scaled;
	}

	inline const char* Name(int Level)
	{
		const int L = Clean(Level);
		return L == Easy ? "Easy" : L == Hard ? "Hard" : "Normal";
	}

	// What the menu says under the name.
	inline const char* Means(int Level)
	{
		const int L = Clean(Level);
		return L == Easy ? "softer blows, smaller raids, fuller wrecks"
			: L == Hard ? "harder blows, bigger raids, emptier wrecks" : "as it was made";
	}

	// From a travel option or a file. Anything unknown is Normal.
	inline int FromName(const char* Text)
	{
		const char C = Text && Text[0] ? Text[0] : 'N';
		return C == 'E' || C == 'e' ? int(Easy) : C == 'H' || C == 'h' ? int(Hard) : int(Normal);
	}
}
