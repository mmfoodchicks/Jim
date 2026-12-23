#pragma once

#include "QRCampFood.h"
#include "QRFoodRules.h"

// Three more ways to fall ill from what people eat and drink. The fourth is
// poison, which has a file of its own (QRFoodRules.h).
//
//   Queasy    mild illness, from raw water
//   Worms     parasites, from raw meat and plants, most of all of the wet lowland
//   BadFood   from food that has gone off
//   Fever     camp fever, from dirt, crowding and somebody who has it; not from
//             food at all, but a body deals with it the same way. When it starts
//             and how it travels is in QRFeverRules.h.
//
// From the threat table of the master GDD: what causes each, that it slows the
// work and costs water, and what helps. From the disease table of the
// encyclopedia:
//   food poisoning   felt after 0.2 days, a quarter less work for one day
//   parasite A       felt after 2 days, 15 % less work for 4 days, base risk 0.12
// As with poison, nothing is rolled per bite: the world decides once which
// animals and plants carry parasites and how many, so people can find out and
// remember it. Only raw water stays a matter of luck. Every number the design
// does not give is ours.
//
// No engine types: Tools/Tests/sickness_rules.cpp runs this file as it is.
namespace QRSick
{
	// Order of FQRMeal::Sickness, which is saved.
	enum class EKind : std::uint8_t { None, Queasy, Worms, BadFood, Fever };
	inline constexpr int Kinds = 4;

	// ── What it does ─────────────────────────────────────────────
	// Severity 0 = minor, 1 and more = moderate; there is nothing worse. The
	// units are those of a poisoning: health per second, needs per game hour.
	constexpr QRFood::FSymptom SymptomOf(EKind K, int Severity)
	{
		if (K == EKind::None || int(K) > Kinds || Severity < 0) return QRFood::FSymptom{0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, false};
		constexpr QRFood::FSymptom All[Kinds][2] = {
			// Queasy: costs water and a day's work, not health.
			{{0.000f, 18.0f,  1.5f, 0.0f, 1.0f, 1.00f, false}, {0.010f, 24.0f,  3.0f, 1.0f, 2.0f, 0.95f, false}},
			// Worms: long, and they eat along. Nobody dies of them, nobody heals either.
			{{0.000f, 96.0f,  0.0f, 1.0f, 0.5f, 1.00f, false}, {0.004f, 144.0f, 0.0f, 1.5f, 1.0f, 0.95f, false}},
			// Bad food: one very long day. Spoiled costs 12 health, rotten 36.
			{{0.010f, 24.0f,  2.0f, 1.0f, 1.0f, 0.95f, false}, {0.030f, 24.0f,  4.0f, 2.0f, 2.0f, 0.85f, true}},
			// Camp fever: two and a half days, thirsty and weak. Nobody dies of it.
			{{0.000f, 60.0f,  1.5f, 0.0f, 1.5f, 0.95f, false}, {0.004f, 72.0f,  2.5f, 0.5f, 2.5f, 0.90f, true}},
		};
		return All[int(K) - 1][Severity > 0 ? 1 : 0];
	}

	// What is left of a colonist's work.
	constexpr float WorkOf(EKind K, int Severity)
	{
		constexpr float All[Kinds][2] = {{0.85f, 0.75f}, {0.85f, 0.75f}, {0.75f, 0.60f}, {0.75f, 0.55f}};
		return K == EKind::None || int(K) > Kinds || Severity < 0 ? 1.0f : All[int(K) - 1][Severity > 0 ? 1 : 0];
	}
	// The same with a poisoning; somebody badly poisoned can hardly stand.
	constexpr float WorkPoisoned(int Severity) { return Severity < 0 ? 1.0f : Severity == 0 ? 0.85f : Severity == 1 ? 0.60f : 0.35f; }

	// Game hours from the mouthful to the first sign.
	constexpr float FeltAfter(EKind K) { return K == EKind::Worms ? 48.0f : K == EKind::BadFood ? 4.8f : K == EKind::Queasy ? 3.0f : K == EKind::Fever ? 10.0f : 0.0f; }

	// ── What helps ───────────────────────────────────────────────
	// "Hydration and rest": an hour asleep does as much as three awake, and
	// every 125 mL of clean water that a thirsty body takes in is worth an hour.
	// A night in bed ends a mild illness. Worms wait for neither.
	constexpr float RestCounts(EKind K) { return K == EKind::Queasy || K == EKind::BadFood ? 3.0f : K == EKind::Fever ? 2.0f : 1.0f; }
	constexpr float WaterCounts(EKind K, float CleanML) { return (K == EKind::Queasy || K == EKind::BadFood || K == EKind::Fever) && CleanML > 0.0f ? CleanML / 125.0f : 0.0f; }

	enum class EMedicine : std::uint8_t { Other, Nullmint, Antitoxin, Antibiotic, Antiparasitic };
	constexpr EMedicine MedicineOf(std::string_view Item)
	{
		return QRFood::Same(Item, "MED_NULLMINT") ? EMedicine::Nullmint : QRFood::Same(Item, "MED_ANTITOXIN") ? EMedicine::Antitoxin
			: QRFood::Same(Item, "MED_ANTIBIOTIC") ? EMedicine::Antibiotic : QRFood::Same(Item, "MED_ANTIPARASITIC") ? EMedicine::Antiparasitic
			: EMedicine::Other;
	}

	// One dose against one sickness: gone, or no use.
	constexpr bool Ends(EMedicine M, EKind K)
	{
		return (M == EMedicine::Nullmint && K == EKind::Queasy) || (M == EMedicine::Antibiotic && (K == EKind::BadFood || K == EKind::Fever))
			|| (M == EMedicine::Antiparasitic && K == EKind::Worms);
	}
	// One dose against a poisoning: the severity that is left, -1 = cured.
	// Antitoxin ends any, nullmint takes one step off: enough for a mild one.
	constexpr int PoisonAfter(EMedicine M, int Severity)
	{
		return M == EMedicine::Antitoxin ? -1 : M == EMedicine::Nullmint ? Severity - 1 : Severity;
	}
	// The most of a poison (mg) that goes with a severity: what a step off leaves
	// in the body, or the next bite would bring the old state back.
	inline float MostFor(int Severity)
	{
		if (Severity < 0) return 0.0f;
		if (Severity >= 2) return 1000.0f;
		const float Next = Severity == 0 ? QRFood::ModerateFrom : QRFood::SevereFrom;
		return QRFood::Tolerance + QRFood::Scale * std::log(Next / (1.0f - Next)) - 0.25f;
	}

	// ── Parasites ────────────────────────────────────────────────
	// Chance that a species carries them in a given world. The design names the
	// wet lowland and marks courser and dray meat "parasite risk"; every other
	// animal has the table's base risk. A dry plant has none, and neither has
	// what the first night tells people to eat.
	inline constexpr float WormBaseRisk = 0.12f;
	struct FHost { std::string_view Food; float Risk; bool bWet; };
	inline constexpr FHost Hosts[] = {
		{"FOD_STRIDER_MEAT",    0.70f, true},
		{"FOD_SHELLMAW_MEAT",   0.70f, true},
		{"FOD_BOAR_MEAT",       0.45f, true},
		{"FOD_COURSER_MEAT",    0.45f, false},
		{"FOD_DRAY_MEAT",       0.45f, false},
		{"FOD_DRAY_MEAT_LARGE", 0.45f, false},
		{"FOD_MAWCAP_CAP",      0.35f, true},
		{"FOD_REED_PORRIDGE",   0.35f, true},
		{"FOD_HERDLING_MILK",   0.00f, false},
	};

	constexpr float WormRisk(const QRFood::FSource& S)
	{
		if (S.bOpening || S.Species.empty()) return 0.0f;
		for (const FHost& H : Hosts)
			if (QRFood::Same(H.Food, S.Food)) return H.Risk;
		return S.Body == QRFood::EBody::Animal ? WormBaseRisk : 0.0f;
	}

	// Lives in the wet: a look at it is reason enough to cook it.
	constexpr bool FromTheWet(const QRFood::FSource& S)
	{
		for (const FHost& H : Hosts)
			if (H.bWet && QRFood::Same(H.Food, S.Food)) return true;
		return false;
	}

	// What one raw serving carries in this world, as a share of what makes a
	// person ill; 0 = clean. One serving of the worst host is enough, three of
	// the mildest are needed.
	constexpr float WormsIn(int WorldSeed, const QRFood::FSource& S)
	{
		const std::string_view Name = S.Species.empty() ? S.Food : S.Species;
		if (QRFood::Hash01(WorldSeed, Name, "PAR") >= double(WormRisk(S))) return 0.0f;
		return 0.35f + 0.85f * float(QRFood::Hash01(WorldSeed, Name, "PARLOAD"));
	}

	// Fire and drying kill them all; what people know of clean hands and cutting
	// takes the design's 6 % a level off the raw piece (QRFood::Handling).
	constexpr float WormDose(float PerServing, float Servings, bool bRaw, int Level)
	{
		return bRaw && PerServing > 0.0f ? PerServing * Servings * QRFood::Handling(Level) : 0.0f;
	}

	inline constexpr float WormsFallIll = 1.0f, WormsMany = 2.5f, WormHalfLifeHours = 24.0f;
	inline float WormsAfter(float Load, float Hours)
	{
		if (Hours <= 0.0f) return Load;
		const float Left = Load * std::exp2(-Hours / WormHalfLifeHours);
		return Left < 0.01f ? 0.0f : Left;
	}
	// -1 = the body copes.
	constexpr int WormSeverity(float Load) { return Load < WormsFallIll ? -1 : Load < WormsMany ? 0 : 1; }
	// "Possible spread": whoever stands close when it breaks out.
	inline constexpr float WormSpreadChance = 0.10f, WormSpreadCm = 300.0f;

	// ── Food gone off ────────────────────────────────────────────
	// Spoiled from 0.75, rotten from 1 (the item's label). -1 = still good.
	constexpr int SpoiledSeverity(float Spoil) { return QRCampFood::Usable(Spoil) ? -1 : Spoil < 1.0f ? 0 : 1; }

	// ── The colony at table ──────────────────────────────────────
	// Known to be safe; nobody knows; known to make people ill, or gone off.
	enum class EServe : std::uint8_t { Safe, Unknown, Never };
	// Nobody dies of a meal the player never saw: a colonist who is ill from
	// food ends up in bed with this much health, until a medic comes or it passes.
	inline constexpr float BedriddenHealth = 10.0f;
}
