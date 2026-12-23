#pragma once

#include <cmath>
#include <cstdint>
#include <string_view>

// What alien food does to people. Every wild plant, mushroom and animal gets
// a poison (or none) and a strength from the world seed, so the same plant is
// harmless in one world and dangerous in the next, and always the same within
// a world. Nothing here is rolled per bite: the dose decides.
//
// From the master GDD (sections 6 and 14) and the bestiary in the
// encyclopedia: BaseRisk, ToxinWeights and B_depth per species, and
//   ToxinProfileId = WeightedChoice(ToxinWeights, Hash01(Seed, Species, "TP"))
//   TSI            = Clamp(Hash01(Seed, Species, "TSI") + 0.25*(d - 0.5), 0, 1)
//   mg per serving = BaseDose[Profile] * Lerp(0.6, 1.6, TSI)
//   Dose           = mg per serving * servings
//   Severity       = Sigmoid((Dose - Tolerance) / Scale)
//   P_poison       = BaseRisk * (1 - 0.06*ResearchProtocols)
// P_poison as a chance per meal would say nothing about the plant, so it is
// taken apart: BaseRisk decides once per world whether a species is poisonous
// at all, and each protocol level takes the same 6 % off the dose.
// The design names BaseDose, Tolerance and Scale but gives no numbers: those,
// the symptoms and the times are ours.
//
// No engine types: Tools/Tests/food_rules.cpp runs this file as it is.
namespace QRFood
{
	// The design's profiles, in the order of the weights below:
	// TP_GI, TP_NEURO, TP_HEMO, TP_SPORE, TP_HALLU, TP_IRRIT.
	enum class EPoison : std::uint8_t { None, Gut, Nerve, Blood, Spore, Dream, Burn };
	inline constexpr int Kinds = 6;

	enum class EBody : std::uint8_t { Plant, Mushroom, Animal };

	// How sick a dose makes somebody.
	enum class EHarm : std::uint8_t { None, Mild, Moderate, Severe };

	// What the people of a world know about a food. Safe or poisonous is the
	// answer that comes with a taste or a test.
	enum class EKnown : std::uint8_t { Unknown, Observed, Tasted, Tested };

	// What a look at the living thing tells: a hint that never lies, and
	// often says nothing.
	enum class ESign : std::uint8_t { Nothing, Eaten, Avoided };

	// Dried: off the drying rack or the smoke. It keeps for weeks and its
	// parasites are dead (QRSicknessRules.h), but no poison leaves it.
	enum class EOrigin : std::uint8_t { Alien, Sealed, EarthCrop, Dish, Dried };

	// ── Names ────────────────────────────────────────────────────
	constexpr char Upper(char C) { return C >= 'a' && C <= 'z' ? char(C - 'a' + 'A') : C; }

	// Engine names keep whatever case was seen first.
	constexpr bool Same(std::string_view A, std::string_view B)
	{
		if (A.size() != B.size()) return false;
		for (std::size_t I = 0; I < A.size(); ++I)
			if (Upper(A[I]) != Upper(B[I])) return false;
		return true;
	}

	constexpr bool Has(std::string_view Id, std::string_view Part)
	{
		if (Part.size() > Id.size()) return false;
		for (std::size_t I = 0; I + Part.size() <= Id.size(); ++I)
			if (Same(Id.substr(I, Part.size()), Part)) return true;
		return false;
	}

	// ── Where food comes from ────────────────────────────────────
	struct FSource
	{
		std::string_view Food;       // the raw food
		std::string_view Species;    // what it was cut or picked from ("" = no one species)
		EBody Body = EBody::Plant;
		float Risk = 0.0f;           // BaseRisk
		float Depth = 0.5f;          // middle of B_depth
		float Weight[Kinds] = {};    // ToxinWeights
		float Servings = 1.0f;       // in one piece; a serving is a meal, one roast's worth
		bool  bCooks = true;         // a fire can do something with it
		bool  bOpening = false;      // what the first night tells people to eat
	};

	// Weights by the design where it has the species; the rest (ours) follow
	// its averages: grazers irritate, hunters go for nerves and blood.
	inline constexpr FSource Sources[] = {
		// Plants and mushrooms
		{"FOD_LATTICE_TUBER",      "PLT_LATTICE_BULB",         EBody::Plant,    0.22f, 0.20f,  {0.45f,0.10f,0.10f,0.05f,0.20f,0.10f}, 0.5f, true, true},
		{"FOD_LANTERN_BERRY_RIPE", "PLT_SourLanternBerry",     EBody::Plant,    0.03f, 0.20f,  {0.50f,0.05f,0.00f,0.00f,0.10f,0.35f}, 0.2f, true, true},
		{"FOD_REED_GRAIN",         "PLT_SPIRAL_REED",          EBody::Plant,    0.18f, 0.175f, {0.30f,0.05f,0.05f,0.10f,0.10f,0.40f}, 1.0f/3.0f},
		{"FOD_REED_PORRIDGE",      "PLT_BlackstemReed",        EBody::Plant,    0.18f, 0.20f,  {0.40f,0.05f,0.05f,0.20f,0.05f,0.25f}, 0.5f},
		{"FOD_MELTPOD_GEL",        "PLT_MELTPOD_RIND",         EBody::Plant,    0.28f, 0.325f, {0.35f,0.25f,0.10f,0.05f,0.15f,0.10f}, 0.5f, false},
		{"FOD_NULLMINT_NODE",      "PLT_NULLMINT_NODES",       EBody::Plant,    0.34f, 0.25f,  {0.10f,0.45f,0.05f,0.05f,0.10f,0.25f}, 0.25f, false},
		{"FOD_MAWCAP_CAP",         "PLT_MAWCAP_BLOOM",         EBody::Mushroom, 0.55f, 0.40f,  {0.05f,0.10f,0.00f,0.70f,0.10f,0.05f}, 0.5f},
		{"FOD_RUSTCAP_CAP",        "PLT_RustcapFungus",        EBody::Mushroom, 0.30f, 0.35f,  {0.30f,0.10f,0.15f,0.30f,0.10f,0.05f}, 0.25f},
		{"FOD_EMBER_LACE",         "PLT_EMBER_LACE",           EBody::Plant,    0.40f, 0.40f,  {0.10f,0.35f,0.10f,0.05f,0.25f,0.15f}, 0.25f, false},
		{"FOD_LICHEN_GEL",         "PLT_CRYSTAL_LICHEN",       EBody::Plant,    0.26f, 0.60f,  {0.15f,0.10f,0.10f,0.10f,0.45f,0.10f}, 0.25f, false},
		// A potato the local biology got into: no species of its own.
		{"FOD_POTATO_MUTATED",     "",                         EBody::Plant,    0.25f, 0.50f,  {0.50f,0.20f,0.00f,0.10f,0.10f,0.10f}, 1.0f/3.0f},
		// Animals
		{"FOD_BOAR_MEAT",          "ANM_AshbackBoar",          EBody::Animal,   0.26f, 0.40f,  {0.35f,0.05f,0.05f,0.25f,0.05f,0.25f}},
		{"FOD_COURSER_MEAT",       "ANI_RIDGE_COURSER",        EBody::Animal,   0.24f, 0.50f,  {0.20f,0.05f,0.05f,0.15f,0.05f,0.50f}},
		{"FOD_DRAY_MEAT",          "ANM_ThornhideDray",        EBody::Animal,   0.26f, 0.40f,  {0.35f,0.05f,0.10f,0.20f,0.05f,0.25f}},
		{"FOD_DRAY_MEAT_LARGE",    "ANI_VAULTBACK_DRAY",       EBody::Animal,   0.18f, 0.60f,  {0.15f,0.05f,0.05f,0.20f,0.10f,0.45f}, 2.0f},
		{"FOD_DRIFTER_MEAT",       "ANI_NESTWEAVER_DRIFTER",   EBody::Animal,   0.18f, 0.275f, {0.20f,0.05f,0.00f,0.10f,0.05f,0.60f}},
		{"FOD_GRAZER_MEAT_LARGE",  "ANM_RidgebackGrazer",      EBody::Animal,   0.22f, 0.35f,  {0.25f,0.05f,0.05f,0.20f,0.05f,0.40f}, 2.0f},
		{"FOD_HAULER_MEAT_LARGE",  "ANI_PILLARBACK_HAULER",    EBody::Animal,   0.20f, 0.625f, {0.20f,0.10f,0.10f,0.15f,0.10f,0.35f}, 2.0f},
		{"FOD_IRONSTAG_MEAT",      "PRD_IRONSTAG_STALKER",     EBody::Animal,   0.20f, 0.60f,  {0.15f,0.10f,0.45f,0.10f,0.05f,0.15f}},
		{"FOD_RIPPER_MEAT",        "PRD_VANE_RIPPERS",         EBody::Animal,   0.35f, 0.45f,  {0.20f,0.25f,0.20f,0.10f,0.10f,0.15f}},
		{"FOD_RUNNER_MEAT",        "ANM_GlasshornRunner",      EBody::Animal,   0.18f, 0.30f,  {0.25f,0.05f,0.05f,0.10f,0.15f,0.40f}},
		{"FOD_SHARDBACK_MEAT",     "ANI_SHARDBACK_GRAZER",     EBody::Animal,   0.25f, 0.35f,  {0.25f,0.05f,0.05f,0.25f,0.05f,0.35f}},
		{"FOD_SHELLMAW_MEAT",      "PRD_SHELLMAW_AMBUSHER",    EBody::Animal,   0.28f, 0.50f,  {0.20f,0.30f,0.15f,0.10f,0.05f,0.20f}},
		{"FOD_STALKER_MEAT",       "ANM_HookjawStalker",       EBody::Animal,   0.32f, 0.45f,  {0.20f,0.25f,0.20f,0.15f,0.05f,0.15f}},
		{"FOD_STRIDER_MEAT",       "ANI_SILT_STRIDER",         EBody::Animal,   0.28f, 0.45f,  {0.20f,0.10f,0.05f,0.40f,0.05f,0.20f}},
		{"FOD_HERDLING_MILK",      "ANI_MILKBLADDER_HERDLING", EBody::Animal,   0.20f, 0.35f,  {0.20f,0.10f,0.05f,0.20f,0.05f,0.40f}},
		// Its yolk is not its meat: what is known of one says nothing about the other.
		{"FOD_DRIFTER_EGG",        "",                         EBody::Animal,   0.12f, 0.20f,  {0.20f,0.05f,0.00f,0.10f,0.05f,0.60f}, 0.5f},
		// Trimmings of many animals in one heap: no one poison is ever strong
		// in it, and the first night sends people out for fresh meat.
		{"FOD_RAW_MEAT",           "",                         EBody::Animal,   0.30f, 0.30f,  {0.45f,0.05f,0.05f,0.20f,0.05f,0.20f}, 1.0f, true, true},
	};

	// The same food in bulk: what is known of one is known of the other.
	struct FBulk { std::string_view Item, Food; float Servings; };
	inline constexpr FBulk Bulk[] = {
		{"FOD_TUBER_CRATE", "FOD_LATTICE_TUBER", 1.2f},
		{"FOD_GRAIN_SACK",  "FOD_REED_GRAIN",    4.0f/3.0f},
	};

	constexpr std::string_view RawOf(std::string_view Item)
	{
		for (const FBulk& B : Bulk)
			if (Same(B.Item, Item)) return B.Food;
		return Item;
	}

	constexpr const FSource* FindFood(std::string_view Item)
	{
		const std::string_view Food = RawOf(Item);
		for (const FSource& S : Sources)
			if (Same(S.Food, Food)) return &S;
		return nullptr;
	}

	constexpr const FSource* FindSpecies(std::string_view Species)
	{
		if (Species.empty()) return nullptr;
		for (const FSource& S : Sources)
			if (Same(S.Species, Species)) return &S;
		return nullptr;
	}

	constexpr float ServingsIn(std::string_view Item)
	{
		for (const FBulk& B : Bulk)
			if (Same(B.Item, Item)) return B.Servings;
		const FSource* S = FindFood(Item);
		return S ? S->Servings : 1.0f;
	}

	constexpr EOrigin OriginOf(std::string_view Item)
	{
		for (std::string_view Id : {"FOD_MRE", "FOD_MRE_ASSORTED", "FOD_FIELD_RATION", "FOD_RATION_BAR", "FOD_SHIPBOARD_FOOD", "FOD_DRIED_FRUIT"})
			if (Same(Id, Item)) return EOrigin::Sealed;
		for (std::string_view Id : {"FOD_CAMP_ROAST", "FOD_COOKED_MEAT", "FOD_TUBER_STEW", "FOD_HOT_PORRIDGE"})
			if (Same(Id, Item)) return EOrigin::Dish;
		for (std::string_view Id : {"FOD_JERKY_STRIP", "FOD_DRIED_SLICES"})
			if (Same(Id, Item)) return EOrigin::Dried;
		return Same("FOD_POTATO_EARTH", Item) ? EOrigin::EarthCrop : EOrigin::Alien;
	}

	// GDD 6: sealed food is safe while its package is more than 80 % whole.
	inline constexpr float PackageWholeAbove = 0.80f;

	// A food nobody wrote a row for still gets a nature of its own, at about
	// the average risk. Item must outlive the result.
	inline constexpr float UnlistedRisk = 0.20f;
	constexpr FSource SourceOr(std::string_view Item)
	{
		if (const FSource* S = FindFood(Item)) return *S;
		FSource Own{Item, "", Has(Item, "MEAT") ? EBody::Animal : Has(Item, "_CAP") ? EBody::Mushroom : EBody::Plant,
			OriginOf(Item) == EOrigin::Alien ? UnlistedRisk : 0.0f, 0.5f, {0.30f,0.10f,0.08f,0.17f,0.10f,0.25f}};
		return Own;
	}

	// ── The world's roll ─────────────────────────────────────────
	constexpr std::uint64_t Stir(std::uint64_t H)
	{
		H ^= H >> 33; H *= 0xff51afd7ed558ccdull;
		H ^= H >> 33; H *= 0xc4ceb9fe1a85ec53ull;
		return H ^ (H >> 33);
	}

	constexpr std::uint64_t Hash(std::uint64_t Seed, std::string_view Name, std::string_view Tag)
	{
		std::uint64_t H = 1469598103934665603ull ^ Stir(Seed + 0x9e3779b97f4a7c15ull);
		for (char C : Name) { H ^= std::uint64_t(std::uint8_t(Upper(C))); H *= 1099511628211ull; }
		H ^= 0x1full; H *= 1099511628211ull;
		for (char C : Tag)  { H ^= std::uint64_t(std::uint8_t(C)); H *= 1099511628211ull; }
		return Stir(H);
	}

	// EcologyVariantSeed = Hash(WorldSeed, "ECOLOGY")
	constexpr double Hash01(int WorldSeed, std::string_view Name, std::string_view Tag)
	{
		const std::uint64_t Ecology = Hash(std::uint64_t(std::uint32_t(WorldSeed)), "ECOLOGY", "");
		return double(Hash(Ecology, Name, Tag) >> 11) * (1.0 / 9007199254740992.0);
	}

	constexpr float Clamp01(float V) { return V < 0.0f ? 0.0f : V > 1.0f ? 1.0f : V; }

	inline constexpr float BaseDose[Kinds + 1] = {0.0f, 10.0f, 13.0f, 14.0f, 10.0f, 9.0f, 8.0f};   // mg, ours

	// What this world made of a species.
	struct FNature
	{
		EPoison Poison = EPoison::None;
		float   Strength = 0.0f;         // TSI
		float   Mg = 0.0f;               // per serving, raw
		ESign   Sign = ESign::Nothing;
	};

	constexpr FNature NatureOf(int WorldSeed, const FSource& S)
	{
		FNature N;
		const std::string_view Name = S.Species.empty() ? S.Food : S.Species;
		const bool bTells = Hash01(WorldSeed, Name, "SIGN") < 0.70;
		N.Sign = bTells ? ESign::Eaten : ESign::Nothing;
		if (Hash01(WorldSeed, Name, "RISK") >= double(S.Risk)) return N;

		float Total = 0.0f;
		for (float W : S.Weight) Total += W;
		if (Total <= 0.0f) return N;
		float Pick = float(Hash01(WorldSeed, Name, "TP")) * Total;
		int Kind = 0;
		for (; Kind < Kinds - 1; ++Kind)
		{
			if (Pick < S.Weight[Kind]) break;
			Pick -= S.Weight[Kind];
		}
		while (Kind > 0 && S.Weight[Kind] <= 0.0f) --Kind;   // a rounding step past the last weight

		N.Poison   = EPoison(Kind + 1);
		N.Strength = Clamp01(float(Hash01(WorldSeed, Name, "TSI")) + 0.25f * (S.Depth - 0.5f));
		N.Mg       = BaseDose[Kind + 1] * (0.6f + (1.6f - 0.6f) * N.Strength);
		N.Sign     = bTells ? ESign::Avoided : ESign::Nothing;
		return N;
	}

	// ── What takes the poison out ────────────────────────────────
	// "Default cooking reduces BaseRisk by 0.55; some toxin profiles still
	// persist": 0.55 is about the average of these (ours). Fire kills spores
	// and breaks most stomach, nerve and skin poisons; it leaves blood and
	// dream poisons nearly whole.
	inline constexpr float HeatLeaves[Kinds + 1] = {0.0f, 0.45f, 0.50f, 0.95f, 0.25f, 0.85f, 0.50f};
	constexpr float Heat(EPoison P) { return HeatLeaves[int(P)]; }
	constexpr bool  CookingHelps(EPoison P) { return P != EPoison::None && Heat(P) <= 0.60f; }

	// ResearchProtocolLevel, 0..10, from projects and studies that exist. The
	// design has the level but not what gives it: the shares are ours.
	inline constexpr int MostProtocols = 10;
	struct FProtocol { std::string_view Node; int Levels; bool bAnimals, bPlants; };
	inline constexpr FProtocol Protocols[] = {
		{"TN_FOOD_BASICS",    2, true,  true},
		{"TN_ECOLOGY_FAUNA",  2, true,  false},
		{"TN_ECOLOGY_FLORA",  2, false, true},
		{"TN_CHEMISTRY_T1",   2, true,  true},   // extracts toxins
		{"TN_MEDICINE_T1",    1, true,  true},
		{"TN_AGRICULTURE_T1", 1, false, true},
		{"TN_WATER_SAFETY",   1, true,  true},   // clean water to wash and boil in
	};
	// The Clean Rows farm studies teach clean hands: a level for the first
	// one, another from the third on.
	constexpr int CleanRowLevels(int StudiesDone) { return StudiesDone >= 3 ? 2 : StudiesDone >= 1 ? 1 : 0; }
	// A tested food counts as three more levels: people know what to cut away.
	inline constexpr int TestedLevels = 3;

	constexpr float Handling(int Level)
	{
		const int L = Level < 0 ? 0 : Level > MostProtocols ? MostProtocols : Level;
		return 1.0f - 0.06f * float(L);
	}

	constexpr float DoseOf(const FNature& N, float Servings, bool bCooked, int Level)
	{
		return N.Mg * Servings * Handling(Level) * (bCooked ? Heat(N.Poison) : 1.0f);
	}

	// ── Dose and severity ────────────────────────────────────────
	// The dose is what is in the body now: servings add up, and half of it is
	// gone after six hours.
	inline constexpr float Tolerance = 12.0f, Scale = 3.0f, HalfLifeHours = 6.0f;   // mg, mg, game hours
	inline constexpr float MildFrom = 0.20f, ModerateFrom = 0.50f, SevereFrom = 0.85f;

	inline float Severity(float Dose) { return 1.0f / (1.0f + std::exp((Tolerance - Dose) / Scale)); }

	inline EHarm HarmOf(float Dose)
	{
		const float S = Severity(Dose);
		return Dose <= 0.0f || S < MildFrom ? EHarm::None : S < ModerateFrom ? EHarm::Mild
			: S < SevereFrom ? EHarm::Moderate : EHarm::Severe;
	}

	// The dose at which people first feel ill (Severity == MildFrom).
	inline float MildDose() { return Tolerance + Scale * std::log(MildFrom / (1.0f - MildFrom)); }

	// The fair start: what the first night tells people to eat, and anything
	// off a fire, never takes anybody past mildly ill, however much they eat.
	inline constexpr float GentleCeiling = Tolerance - 0.5f;
	constexpr bool Gentle(const FSource& S, bool bCooked) { return bCooked || S.bOpening; }

	inline float AfterDose(float InBody, float Dose, bool bGentle)
	{
		const float Sum = InBody + (Dose > 0.0f ? Dose : 0.0f);
		if (!bGentle || Sum <= GentleCeiling) return Sum;
		return InBody > GentleCeiling ? InBody : GentleCeiling;
	}

	inline float AfterHours(float InBody, float Hours)
	{
		if (Hours <= 0.0f) return InBody;
		const float Left = InBody * std::exp2(-Hours / HalfLifeHours);
		return Left < 0.05f ? 0.0f : Left;
	}

	// How many pieces at one sitting do nothing. 99: as many as you like.
	inline int SafePieces(float DosePerPiece)
	{
		if (DosePerPiece <= 0.05f) return 99;
		const int N = int(MildDose() / DosePerPiece);
		const int Safe = HarmOf(DosePerPiece * float(N)) == EHarm::None ? N : N > 0 ? N - 1 : 0;
		return Safe > 98 ? 98 : Safe;
	}

	// ── What it feels like ───────────────────────────────────────
	// Per game hour where a need is meant, per real second for health (the
	// way the survival component counts). Needs run 0..100; a day costs 67
	// water and 34 food. All ours.
	struct FSymptom
	{
		float Health;                // per second
		float Hours;                 // how long it lasts untreated
		float Water, Food, Rest;     // extra loss per game hour
		float Speed;                 // of walking
		bool  bNoRunning;
	};

	constexpr FSymptom SymptomOf(EPoison P, EHarm H)
	{
		// A save or an older client may hand in anything.
		const int I = int(H) > 3 ? 2 : int(H) - 1;
		if (P == EPoison::None || int(P) > Kinds || I < 0) return FSymptom{0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, false};
		constexpr FSymptom All[Kinds][3] = {
			// Gut: cramps and worse; it is the water that goes.
			{{0.04f, 6.0f,  2.0f, 1.0f, 0.0f, 1.00f, false}, {0.08f, 8.0f,  4.0f, 2.0f, 1.0f, 0.95f, false}, {0.16f, 10.0f, 6.0f, 3.0f, 2.0f, 0.80f, true}},
			// Nerve: numb hands and heavy legs.
			{{0.03f, 4.0f,  0.0f, 0.0f, 1.0f, 0.90f, false}, {0.08f, 6.0f,  0.0f, 0.0f, 2.0f, 0.75f, true},  {0.22f, 8.0f,  0.0f, 0.0f, 3.0f, 0.55f, true}},
			// Blood: bruises that keep spreading. The one that kills.
			{{0.07f, 8.0f,  1.0f, 0.0f, 1.0f, 1.00f, false}, {0.14f, 10.0f, 2.0f, 0.0f, 2.0f, 0.95f, false}, {0.24f, 12.0f, 3.0f, 0.0f, 3.0f, 0.85f, true}},
			// Spores: a cough that keeps you up.
			{{0.03f, 10.0f, 0.0f, 0.0f, 3.0f, 1.00f, false}, {0.06f, 14.0f, 1.0f, 0.0f, 5.0f, 0.95f, true},  {0.10f, 16.0f, 1.0f, 0.0f, 7.0f, 0.85f, true}},
			// Dream: seeing things. Little harm, and no trusting your own readings.
			{{0.00f, 3.0f,  0.0f, 0.0f, 2.0f, 1.00f, false}, {0.02f, 5.0f,  1.0f, 0.0f, 4.0f, 0.95f, false}, {0.08f, 7.0f,  2.0f, 0.0f, 6.0f, 0.80f, true}},
			// Burn: mouth and throat on fire; short, and thirsty.
			{{0.04f, 2.0f,  3.0f, 0.0f, 0.0f, 1.00f, false}, {0.07f, 4.0f,  5.0f, 0.0f, 0.0f, 1.00f, false}, {0.12f, 6.0f,  7.0f, 0.0f, 1.0f, 0.95f, false}},
		};
		return All[int(P) - 1][I];
	}

	// ── Finding out ──────────────────────────────────────────────
	inline constexpr float MealHours  = 0.5f;    // from the plate to the first cramp
	inline constexpr float TasteShare = 0.1f;    // a careful taste, of a serving
	inline constexpr float TasteHours = 1.0f;    // until it has told
	inline constexpr float TestHours  = 2.0f;    // a sample on the Research Bench
	inline constexpr int   TestsAtOnce = 3;

	// Health a taste of something poisonous costs, on top of its small dose.
	constexpr float TasteCost(float DosePerServing)
	{
		const float Cost = DosePerServing * 0.25f;
		return Cost > 5.0f ? 5.0f : Cost;
	}

	// Knowing never goes backwards.
	constexpr EKnown Learned(EKnown Had, EKnown Now) { return int(Now) > int(Had) ? Now : Had; }
}
