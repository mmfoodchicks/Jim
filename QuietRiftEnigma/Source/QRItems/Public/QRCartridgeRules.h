#pragma once

#include <string>
#include <string_view>

// How well a cartridge is loaded. Engine-free; Tools/Tests/cartridge_rules.cpp.
//
//   rough   made by hand at the Camp Workbench: cheap, dirty and uneven
//   good    from the Anvil Forge or the Armory Bench, and all that is found
//   match   weighed one by one at the Armory Bench: dear and tight
//
// The same item id serves all three. What differs is one word, LOAD_ROUGH or
// LOAD_MATCH (none for good), in UQRItemInstance::FittedParts: on a stack it
// says how the rounds are loaded, on a gun what is in its magazine. That list
// already goes through stacks, the ground, saves, guests, lockers and trade.
//
// The design gives two numbers. Chance to jam = base x condition x ammo dirt x
// fouling (master GDD, weapon formulas), and dirty rounds foul five times as
// fast (merge patch v1.17). The others are ours.
namespace QRCartridge
{
	enum class ELoad : unsigned char { Good, Rough, Match };

	inline constexpr std::string_view RoughWord = "LOAD_ROUGH";
	inline constexpr std::string_view MatchWord = "LOAD_MATCH";

	constexpr std::string_view WordOf(ELoad Load)
	{
		return Load == ELoad::Rough ? RoughWord : Load == ELoad::Match ? MatchWord : std::string_view();
	}

	// Anything that is not one of the two words is a good round.
	constexpr ELoad LoadOf(std::string_view Word)
	{
		return Word == RoughWord ? ELoad::Rough : Word == MatchWord ? ELoad::Match : ELoad::Good;
	}

	// Cartridges only: an arrow has a head instead (QRArmoryRules).
	constexpr bool IsCartridge(std::string_view Id)
	{
		return Id.substr(0, 4) == "AMO_" && Id.substr(0, 9) != "AMO_ARROW" && Id.substr(0, 8) != "AMO_BOLT";
	}

	struct FLoad
	{
		float Wear;          // times the fouling of each shot
		float Jam;           // ammo dirt in the jam formula
		float Spread;        // times the gun's own spread
		float AimedDegrees;  // spread of a marksman's gun while aiming, which otherwise has none
		float Range;         // times the distance it hits at full strength
		float CrewHit;       // times a colonist's chance to hit
		float CrewJam;       // chance per shot that a colonist's gun stops
		float Worth;         // times the price of a good round
	};

	constexpr FLoad Of(ELoad Load)
	{
		switch (Load)
		{
		case ELoad::Rough: return { 5.0f, 3.0f, 1.25f, 0.12f, 1.0f, 0.9f, 0.03f, 0.5f };
		case ELoad::Match: return { 1.0f, 0.5f, 0.65f, 0.0f, 1.2f, 1.15f, 0.0f, 2.0f };
		default:           return { 1.0f, 1.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f };
		}
	}

	// As long as the player needs to clear one (MalfunctionClearSeconds).
	inline constexpr float CrewJamSeconds = 4.0f;

	// What the reader is told. The words follow the numbers above; the test
	// holds them together.
	constexpr const char* Adjective(ELoad Load)
	{
		return Load == ELoad::Rough ? "Rough" : Load == ELoad::Match ? "Match" : "";
	}
	constexpr const char* Explain(ELoad Load)
	{
		switch (Load)
		{
		case ELoad::Rough: return "Rough rounds, loaded by hand. They foul the gun five times as fast, jam three times as often and spread a quarter wider.";
		case ELoad::Match: return "Match rounds, weighed one by one. A third less spread, half the jams, and full strength a fifth farther out.";
		default:           return "Good rounds. They load clean and shoot straight.";
		}
	}

	// ── Recipes ──────────────────────────────────────────────────
	// The recipe decides how its rounds are loaded. Marksman Rounds (REC_018)
	// are the older name of match rounds for the designated marksman's rifle.
	constexpr ELoad LoadOfRecipe(std::string_view RecipeId)
	{
		const auto EndsIn = [RecipeId](std::string_view Tail)
		{
			return RecipeId.size() > Tail.size() && RecipeId.substr(RecipeId.size() - Tail.size()) == Tail;
		};
		return EndsIn("_ROUGH") ? ELoad::Rough : (EndsIn("_MATCH") || RecipeId == "REC_018") ? ELoad::Match : ELoad::Good;
	}

	// ── A kind of round in one word ──────────────────────────────
	// "AMO_RIFLE" for good ones, "AMO_RIFLE+LOAD_ROUGH" for the others: what
	// the "next type" key and the item menu ask the gun to load.
	inline std::string KeyOf(std::string_view Id, ELoad Load)
	{
		std::string Key(Id);
		if (Load != ELoad::Good) Key.append("+").append(WordOf(Load));
		return Key;
	}
	constexpr std::string_view IdOfKey(std::string_view Key)
	{
		return Key.substr(0, Key.find('+'));
	}
	constexpr ELoad LoadOfKey(std::string_view Key)
	{
		const std::size_t At = Key.find('+');
		return At == std::string_view::npos ? ELoad::Good : LoadOf(Key.substr(At + 1));
	}

	// Which kind goes in next when nobody chooses: the gun's own round before
	// a special one, then good, rough, and the dear ones last.
	constexpr int Order(bool bOwnRound, ELoad Load)
	{
		return (bOwnRound ? 0 : 3) + (Load == ELoad::Good ? 0 : Load == ELoad::Rough ? 1 : 2);
	}
}
