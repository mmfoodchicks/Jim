#pragma once

// What can be chosen when a player's person is made, with the limits and the
// colours (engine-free; Tools/Tests/look_rules.cpp). The design documents say
// nothing about making a person, so every list and number here is ours.
//
// A row is only offered when the project can show at least two answers to it:
// Kit says what the packs hold for this body, Options() counts the answers.

#include <cstdint>
#include <cstdlib>
#include <string>

namespace QRLook
{
	struct Rgb { float R, G, B; };
	struct Shade { const char* Name; Rgb Colour; };

	// Cloth and leather: the colour the material reads as, linear. The first
	// nine shirts, the trousers and the gear are what the villagers wear too.
	inline constexpr Shade Shirts[] = {
		{"Navy", {.10f,.13f,.20f}}, {"Olive", {.20f,.20f,.12f}}, {"Rust", {.30f,.13f,.07f}},
		{"Charcoal", {.07f,.07f,.08f}}, {"Sand", {.33f,.28f,.20f}}, {"Forest", {.08f,.16f,.10f}},
		{"Slate", {.18f,.20f,.25f}}, {"Maroon", {.20f,.07f,.07f}}, {"Ash", {.25f,.25f,.24f}},
	};
	inline constexpr Shade Trousers[] = {
		{"Denim", {.05f,.08f,.14f}}, {"Grey", {.12f,.12f,.12f}}, {"Khaki", {.18f,.15f,.10f}},
		{"Black", {.06f,.06f,.05f}}, {"Brown", {.15f,.09f,.05f}},
	};
	inline constexpr Shade Gear[] = {
		{"Brown", {.18f,.12f,.06f}}, {"Grey green", {.12f,.12f,.10f}}, {"Sand", {.22f,.19f,.13f}},
	};

	// Skin, hair and eyes are display colours (what a paint program shows), as
	// FQRCharacterAppearance keeps them. The scanned person in the pack has the
	// tone ScannedSkin; other tones shift the scan by the ratio to it, so the
	// scan's lips, brows and pores stay.
	inline constexpr int ScannedSkin = 2;
	inline constexpr Shade Skins[] = {
		{"Very fair", {.93f,.79f,.70f}}, {"Fair", {.87f,.71f,.60f}}, {"Medium", {.78f,.62f,.50f}},
		{"Olive", {.72f,.57f,.42f}}, {"Tan", {.66f,.49f,.37f}}, {"Brown", {.54f,.38f,.28f}},
		{"Dark brown", {.42f,.29f,.21f}}, {"Deep", {.33f,.225f,.17f}},
	};
	inline constexpr Shade Hairs[] = {
		{"Dark brown", {.20f,.10f,.05f}}, {"Black", {.06f,.05f,.05f}}, {"Brown", {.33f,.20f,.12f}},
		{"Auburn", {.42f,.19f,.10f}}, {"Dark blond", {.55f,.42f,.26f}}, {"Blond", {.78f,.64f,.42f}},
		{"Grey", {.50f,.49f,.47f}}, {"White", {.82f,.80f,.75f}},
	};
	inline constexpr Shade Eyes[] = {
		{"Grey blue", {.30f,.40f,.50f}}, {"Dark brown", {.17f,.15f,.10f}}, {"Brown", {.32f,.20f,.12f}},
		{"Hazel", {.40f,.33f,.17f}}, {"Green", {.26f,.38f,.24f}}, {"Blue", {.20f,.38f,.62f}},
	};
	template<int N> constexpr int CountOf(const Shade (&)[N]) { return N; }

	// The capsule and the camera stay as they are, so the height only runs over
	// what still fits them.
	inline constexpr int MinHeightCm = 160, MaxHeightCm = 195, HeightStepCm = 5;
	// How tall the two stock bodies are at scale 1 (UE5 Manny and Quinn, rounded).
	inline constexpr float BodyCm[2] = { 181.f, 169.f };
	inline constexpr int MostHeads = 6, MostHairs = 8, MostBeards = 6;
	inline constexpr int LongestName = 20;   // the engine cuts a player's name there

	enum Piece : int { Cap = 1, Pouches = 2, Holster = 4, Patch = 8, EveryPiece = 15 };

	struct Choice
	{
		int Body = 0;        // 0 masculine, 1 feminine: the build, not the pronoun
		int HeightCm = 175;
		int Head = 0;
		int Skin = ScannedSkin;
		int Eyes = 0;
		int Hair = 0;        // 0 none, else the hair with that number
		int HairColour = 0;
		int Beard = 0;       // 0 none
		int Shirt = 0;
		int Trousers = 0;
		int Gear = 0;
		int Pieces = 0;      // bits of Piece
		bool operator==(const Choice&) const = default;
	};

	enum class Row : int
	{
		Body, Height, Head, Skin, Eyes, Hair, HairColour, Beard,
		Shirt, Trousers, Cap, Pouches, Holster, Patch, Gear, Count
	};
	inline constexpr int Rows = int(Row::Count);

	// What the project can show for one body. Filled by QRAppearance::KitFor.
	struct Kit
	{
		int Bodies = 0;       // 0: not even a mannequin, so there is no picture
		bool Dressed = false; // this body has its photoreal kit
		int Heads = 0, Hairs = 0, Beards = 0;
		bool Skin = false, Eyes = false;
		bool ShirtDye = false, TrousersDye = false, GearDye = false;
		int Pieces = 0;       // bits of Piece that exist
	};

	constexpr int BitOf(Row R)
	{
		return R == Row::Cap ? int(Cap) : R == Row::Pouches ? int(Pouches)
			: R == Row::Holster ? int(Holster) : R == Row::Patch ? int(Patch) : 0;
	}

	// How many answers a row has. Fewer than two: the row is not shown.
	constexpr int Options(Row R, const Kit& K)
	{
		const int Bit = BitOf(R);
		if (Bit) return (K.Pieces & Bit) ? 2 : 1;
		switch (R)
		{
		case Row::Body:       return K.Bodies > 0 ? K.Bodies : 1;
		case Row::Height:     return K.Bodies > 0 ? (MaxHeightCm - MinHeightCm) / HeightStepCm + 1 : 1;
		case Row::Head:       return K.Heads > 0 ? K.Heads : 1;
		case Row::Skin:       return K.Skin ? CountOf(Skins) : 1;
		case Row::Eyes:       return K.Eyes ? CountOf(Eyes) : 1;
		case Row::Hair:       return K.Hairs + 1;
		case Row::HairColour: return K.Hairs + K.Beards > 0 ? CountOf(Hairs) : 1;
		case Row::Beard:      return K.Beards + 1;
		case Row::Shirt:      return K.ShirtDye ? CountOf(Shirts) : 1;
		case Row::Trousers:   return K.TrousersDye ? CountOf(Trousers) : 1;
		case Row::Gear:       return K.GearDye && (K.Pieces & EveryPiece & ~Patch) ? CountOf(Gear) : 1;
		default:              return 1;
		}
	}
	constexpr bool Shown(Row R, const Kit& K) { return Options(R, K) > 1; }

	// Rows seen best from close by: the picture goes to the face.
	constexpr bool OfTheFace(Row R)
	{
		return R == Row::Head || R == Row::Skin || R == Row::Eyes || R == Row::Hair
			|| R == Row::HairColour || R == Row::Beard || R == Row::Cap;
	}

	// The row's answer as a number from 0.
	constexpr int Get(const Choice& C, Row R)
	{
		const int Bit = BitOf(R);
		if (Bit) return (C.Pieces & Bit) ? 1 : 0;
		switch (R)
		{
		case Row::Body:       return C.Body;
		case Row::Height:     return (C.HeightCm - MinHeightCm) / HeightStepCm;
		case Row::Head:       return C.Head;
		case Row::Skin:       return C.Skin;
		case Row::Eyes:       return C.Eyes;
		case Row::Hair:       return C.Hair;
		case Row::HairColour: return C.HairColour;
		case Row::Beard:      return C.Beard;
		case Row::Shirt:      return C.Shirt;
		case Row::Trousers:   return C.Trousers;
		case Row::Gear:       return C.Gear;
		default:              return 0;
		}
	}
	constexpr void Put(Choice& C, Row R, int Value)
	{
		if (const int Bit = BitOf(R)) { C.Pieces = Value ? (C.Pieces | Bit) : (C.Pieces & ~Bit); return; }
		switch (R)
		{
		case Row::Body:       C.Body = Value; break;
		case Row::Height:     C.HeightCm = MinHeightCm + Value * HeightStepCm; break;
		case Row::Head:       C.Head = Value; break;
		case Row::Skin:       C.Skin = Value; break;
		case Row::Eyes:       C.Eyes = Value; break;
		case Row::Hair:       C.Hair = Value; break;
		case Row::HairColour: C.HairColour = Value; break;
		case Row::Beard:      C.Beard = Value; break;
		case Row::Shirt:      C.Shirt = Value; break;
		case Row::Trousers:   C.Trousers = Value; break;
		case Row::Gear:       C.Gear = Value; break;
		default: break;
		}
	}

	// One press of an arrow. Runs round at both ends.
	constexpr void Step(Choice& C, Row R, int By, const Kit& K)
	{
		const int Many = Options(R, K);
		if (Many < 2) return;
		int At = (Get(C, R) + By) % Many;
		if (At < 0) At += Many;
		Put(C, R, At);
	}

	constexpr int Within(int V, int Lo, int Hi) { return V < Lo ? Lo : V > Hi ? Hi : V; }

	// The server's check of what another machine sent, and of an old settings
	// line: every answer inside its list, whatever the packs hold here.
	constexpr Choice Sane(Choice C)
	{
		C.Body = Within(C.Body, 0, 1);
		C.HeightCm = MinHeightCm + (Within(C.HeightCm, MinHeightCm, MaxHeightCm) - MinHeightCm
			+ HeightStepCm / 2) / HeightStepCm * HeightStepCm;
		C.Head = Within(C.Head, 0, MostHeads - 1);
		C.Skin = Within(C.Skin, 0, CountOf(Skins) - 1);
		C.Eyes = Within(C.Eyes, 0, CountOf(Eyes) - 1);
		C.Hair = Within(C.Hair, 0, MostHairs);
		C.HairColour = Within(C.HairColour, 0, CountOf(Hairs) - 1);
		C.Beard = Within(C.Beard, 0, MostBeards);
		C.Shirt = Within(C.Shirt, 0, CountOf(Shirts) - 1);
		C.Trousers = Within(C.Trousers, 0, CountOf(Trousers) - 1);
		C.Gear = Within(C.Gear, 0, CountOf(Gear) - 1);
		C.Pieces &= EveryPiece;
		return C;
	}

	// The random button: a new answer for every row on the screen. Rows that
	// are not shown keep what they had. Every piece is worn one time in three.
	inline void Roll(Choice& C, const Kit& K, std::uint32_t Seed)
	{
		std::uint64_t S = Seed;
		auto Next = [&S](int Many)
		{
			S += 0x9E3779B97F4A7C15ull;
			std::uint64_t Z = S;
			Z = (Z ^ (Z >> 30)) * 0xBF58476D1CE4E5B9ull;
			Z = (Z ^ (Z >> 27)) * 0x94D049BB133111EBull;
			return int((Z ^ (Z >> 31)) % std::uint64_t(Many));
		};
		for (int I = 0; I < Rows; ++I)
		{
			const Row R = Row(I);
			const int Many = Options(R, K);
			if (Many < 2) continue;
			Put(C, R, BitOf(R) ? (Next(3) == 0 ? 1 : 0) : Next(Many));
		}
	}

	// The nearest shade of a list: how a stored colour finds its name again,
	// also after a list has changed.
	template<int N> constexpr int Nearest(const Shade (&List)[N], Rgb Want)
	{
		int Best = 0;
		float Least = 1e9f;
		for (int I = 0; I < N; ++I)
		{
			const float R = List[I].Colour.R - Want.R, G = List[I].Colour.G - Want.G, B = List[I].Colour.B - Want.B;
			const float Off = R * R + G * G + B * B;
			if (Off < Least) { Least = Off; Best = I; }
		}
		return Best;
	}

	constexpr const char* Caption(Row R)
	{
		switch (R)
		{
		case Row::Body:       return "Build";
		case Row::Height:     return "Height";
		case Row::Head:       return "Head";
		case Row::Skin:       return "Skin";
		case Row::Eyes:       return "Eyes";
		case Row::Hair:       return "Hair";
		case Row::HairColour: return "Hair colour";
		case Row::Beard:      return "Beard";
		case Row::Shirt:      return "Shirt";
		case Row::Trousers:   return "Trousers";
		case Row::Cap:        return "Cap";
		case Row::Pouches:    return "Belt pouches";
		case Row::Holster:    return "Holster";
		case Row::Patch:      return "Back patch";
		case Row::Gear:       return "Cap and belt colour";
		default:              return "";
		}
	}

	// The swatch beside an answer; false for rows without a colour.
	constexpr bool ColourOf(const Choice& C, Row R, Rgb& Out, bool& bDisplay)
	{
		bDisplay = R == Row::Skin || R == Row::Eyes || R == Row::HairColour;
		switch (R)
		{
		case Row::Skin:       Out = Skins[C.Skin].Colour; return true;
		case Row::Eyes:       Out = Eyes[C.Eyes].Colour; return true;
		case Row::HairColour: Out = Hairs[C.HairColour].Colour; return true;
		case Row::Shirt:      Out = Shirts[C.Shirt].Colour; return true;
		case Row::Trousers:   Out = Trousers[C.Trousers].Colour; return true;
		case Row::Gear:       Out = Gear[C.Gear].Colour; return true;
		default:              return false;
		}
	}

	inline std::string Answer(const Choice& C, Row R, const Kit& K)
	{
		if (BitOf(R)) return Get(C, R) ? "Worn" : "Not worn";
		switch (R)
		{
		case Row::Body:       return C.Body ? "Feminine" : "Masculine";
		case Row::Height:     return std::to_string(C.HeightCm) + " cm";
		case Row::Head:       return std::to_string(C.Head + 1) + " of " + std::to_string(Options(R, K));
		case Row::Hair:       return C.Hair ? std::to_string(C.Hair) + " of " + std::to_string(K.Hairs) : "None";
		case Row::Beard:      return C.Beard ? std::to_string(C.Beard) + " of " + std::to_string(K.Beards) : "None";
		case Row::Skin:       return Skins[C.Skin].Name;
		case Row::Eyes:       return Eyes[C.Eyes].Name;
		case Row::HairColour: return Hairs[C.HairColour].Name;
		case Row::Shirt:      return Shirts[C.Shirt].Name;
		case Row::Trousers:   return Trousers[C.Trousers].Name;
		case Row::Gear:       return Gear[C.Gear].Name;
		default:              return "";
		}
	}

	// The last look, as one line in the settings file.
	inline std::string Write(const Choice& C)
	{
		std::string Out = "1";   // the form of the line
		for (int V : { C.Body, C.HeightCm, C.Head, C.Skin, C.Eyes, C.Hair, C.HairColour, C.Beard,
			C.Shirt, C.Trousers, C.Gear, C.Pieces }) Out += " " + std::to_string(V);
		return Out;
	}
	inline bool Read(const char* Line, Choice& Out)
	{
		if (!Line) return false;
		int V[13];
		for (int& One : V)
		{
			char* End = nullptr;
			const long Number = std::strtol(Line, &End, 10);
			if (End == Line) return false;
			One = Number < -9999 ? -9999 : Number > 9999 ? 9999 : int(Number);
			Line = End;
		}
		if (V[0] != 1) return false;
		const Choice C{ V[1], V[2], V[3], V[4], V[5], V[6], V[7], V[8], V[9], V[10], V[11], V[12] };
		Out = Sane(C);
		return true;
	}

	// Given when the name was left empty.
	inline constexpr const char* Names[] = { "Alder", "Brook", "Casey", "Dana", "Ellis", "Finley", "Harper",
		"Indra", "Jules", "Kai", "Lane", "Morgan", "Noor", "Quinn", "Reese", "Robin", "Sasha", "Toni", "Val", "Wren" };
	inline const char* NameFor(std::uint32_t Seed) { return Names[Seed % (sizeof(Names) / sizeof(Names[0]))]; }
}
