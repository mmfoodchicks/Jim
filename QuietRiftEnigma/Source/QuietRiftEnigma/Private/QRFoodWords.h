#pragma once

#include "QRFoodRules.h"
#include "QRSicknessRules.h"
#include <string>

// What people say about a food, in plain words: on the item card, in the
// journal and after a meal. The card tells what is known and what to do next,
// and nothing people have not found out. No engine types:
// Tools/Tests/food_rules.cpp goes through every case.
namespace QRFood
{
	enum class EWait : std::uint8_t { No, Tasted, Bench };
	enum class EWorms : std::uint8_t { Unknown, Clean, Carries };   // parasites in the raw food

	// One food as the people of this world know it.
	struct FFacts
	{
		EKnown  Known = EKnown::Unknown;
		bool    bCookedTried = false;
		EWait   Waiting = EWait::No;
		ESign   Sign = ESign::Nothing;
		EPoison Poison = EPoison::None;
		EHarm   Raw = EHarm::None, Cooked = EHarm::None;   // of one piece, of one dish
		int     RawSafe = 99, CookedSafe = 99;             // how many at one sitting
		EWorms  Worms = EWorms::Unknown;
	};

	constexpr bool KnowsRaw(const FFacts& F) { return F.Known >= EKnown::Tasted; }
	constexpr bool KnowsCooked(const FFacts& F)
	{
		return F.bCookedTried || F.Known == EKnown::Tested || (KnowsRaw(F) && F.Poison == EPoison::None);
	}

	constexpr const char* PoisonName(EPoison P)
	{
		constexpr const char* Names[Kinds + 1] = {"no poison", "stomach poison", "nerve poison", "blood poison",
			"spore poison", "dream poison", "burning poison"};
		return Names[int(P) > Kinds ? 0 : int(P)];
	}

	// "It ..." with a taste of it in the mouth.
	constexpr const char* TasteOf(EPoison P)
	{
		constexpr const char* Words[Kinds + 1] = {"tastes of nothing bad", "turns the stomach", "numbs the tongue",
			"makes the gums bleed", "catches in the chest", "makes the light swim", "burns the mouth"};
		return Words[int(P) > Kinds ? 0 : int(P)];
	}

	constexpr const char* HowMuch(EHarm Raw)
	{
		return Raw == EHarm::None ? " a little" : Raw == EHarm::Severe ? " badly" : "";
	}

	constexpr const char* OneDoes(EHarm H)
	{
		return H == EHarm::None ? "does nothing" : H == EHarm::Mild ? "makes you a little ill"
			: H == EHarm::Moderate ? "makes you ill" : "can kill";
	}

	// The status line of the vitals display: what it feels like ...
	constexpr const char* Complaint(EPoison P)
	{
		constexpr const char* Words[Kinds + 1] = {"Poisoned", "Stomach cramps", "Numb hands and legs", "Bleeding gums",
			"Poison cough", "Seeing things", "Burning throat"};
		return Words[int(P) > Kinds ? 0 : int(P)];
	}

	// ... and what ends it.
	constexpr const char* PoisonCure(int Severity)
	{
		return Severity <= 0 ? ": nullmint or antitoxin" : ": antitoxin, nullmint eases it";
	}
	constexpr const char* SickLine(QRSick::EKind K)
	{
		return K == QRSick::EKind::Queasy ? "Queasy: safe water, rest or nullmint"
			: K == QRSick::EKind::Worms ? "Cramps, always hungry: antiparasitic"
			: K == QRSick::EKind::BadFood ? "Bad food: water and rest, or antibiotic"
			: K == QRSick::EKind::Fever ? "Camp fever: water and rest, or antibiotic" : "";
	}

	// Parasites in a raw food without a poison of its own, or beside it. "" =
	// nothing to say, so it may be called safe raw.
	inline std::string WormCard(const FFacts& F, const FSource& S)
	{
		if (F.Worms == EWorms::Carries) return "Raw it carries parasites: cook or dry it.";
		if (F.Worms == EWorms::Clean || F.Known == EKnown::Tested || QRSick::WormRisk(S) <= 0.0f) return "";
		return QRSick::FromTheWet(S) ? "It lives in the wet: raw it often carries parasites."
			: "Raw it may carry parasites: cook it to be sure.";
	}

	// What to do with a food whose poison is known by its taste.
	inline std::string Advice(const FFacts& F, const FSource& S)
	{
		if (F.bCookedTried && S.bCooks)
			return F.Cooked == EHarm::None ? "Cooked, it is safe to eat." : "Even cooked, it makes you a little ill.";
		if (S.bCooks) return CookingHelps(F.Poison) ? "Cook it." : "Cooking hardly helps: leave it.";
		return F.Raw == EHarm::None ? "Eat very little of it." : "Do not eat it.";
	}

	inline std::string UpTo(int Pieces)
	{
		return Pieces == 1 ? "one at a sitting" : "up to " + std::to_string(Pieces) + " at a sitting";
	}

	inline std::string WaysToLearn(const FFacts& F, const FSource& S)
	{
		if (F.Waiting == EWait::Bench)  return "A sample is on the Research Bench.";
		if (F.Waiting == EWait::Tasted) return "Somebody has tasted it: the answer takes an hour.";
		if (F.Known != EKnown::Unknown || S.Species.empty()) return "Taste a little, or test it at a Research Bench.";
		const char* What = S.Body == EBody::Animal ? "animal" : S.Body == EBody::Mushroom ? "mushroom" : "plant";
		return std::string("Study the ") + What + " (V), taste a little, or test it at a Research Bench.";
	}

	// A raw food: what is known, then what to do.
	inline std::string RawCard(const FFacts& F, const FSource& S)
	{
		const std::string Worms = WormCard(F, S);
		const char* Also = F.Worms == EWorms::Carries ? " Raw it also carries parasites." : "";
		std::string Out;
		switch (F.Known)
		{
		case EKnown::Tested:
			if (F.Poison == EPoison::None)
				return "Tested: no poison in it. " + (Worms.empty() ? std::string("Safe to eat raw or cooked.") : Worms);
			Out = std::string("Tested: ") + PoisonName(F.Poison) + ". Raw: ";
			Out += F.RawSafe >= 99 ? "safe" : F.RawSafe > 0 ? UpTo(F.RawSafe) : std::string("one ") + OneDoes(F.Raw);
			if (S.bCooks)
			{
				Out += ". Cooked: ";
				Out += F.CookedSafe >= 99 ? "safe" : F.CookedSafe > 0 ? UpTo(F.CookedSafe) : std::string("one still ") + OneDoes(F.Cooked);
			}
			return Out + "." + Also;
		case EKnown::Tasted:
			if (F.Poison == EPoison::None)
				return Worms.empty() ? std::string("Tasted: nothing wrong with it. Safe to eat raw or cooked.") : "Tasted: no poison in it. " + Worms;
			Out = std::string("Tasted: ") + TasteOf(F.Poison) + HowMuch(F.Raw) + ". " + Advice(F, S);
			Out += Also;
			return F.Waiting == EWait::Bench ? Out + " A sample is on the Research Bench." : Out;
		case EKnown::Observed:
			if (S.Body == EBody::Animal)
				Out = F.Sign == ESign::Eaten ? "Observed: scavengers feed on its dead." : F.Sign == ESign::Avoided
					? "Observed: scavengers leave its dead alone." : "Observed: nothing shows whether it is fit to eat.";
			else
				Out = F.Sign == ESign::Eaten ? "Observed: animals feed on it." : F.Sign == ESign::Avoided
					? "Observed: animals leave it alone." : "Observed: nothing shows whether it is fit to eat.";
			if (QRSick::FromTheWet(S) && !Worms.empty()) Out += " " + Worms;
			break;
		default:
			Out = S.bOpening ? "Unknown, but mild: at worst it makes you a little ill."
				: F.bCookedTried ? "Nobody here has eaten it raw." : "Unknown: nobody here has eaten it.";
			break;
		}
		if (F.bCookedTried && S.bCooks) Out += " " + Advice(F, S);
		return Out + " " + WaysToLearn(F, S);
	}

	// One raw food inside a dish, "" when there is nothing to say against it.
	inline std::string DishCard(const FFacts& F, const std::string& Name)
	{
		if (!KnowsCooked(F))
			return KnowsRaw(F) && !CookingHelps(F.Poison)
				? "Cooking hardly helps " + Name + ": it can still make you a little ill."
				: "Nobody here has eaten " + Name + " cooked. Fire takes most poisons out: at worst it makes you a little ill.";
		if (F.Cooked != EHarm::None) return Name + " makes you a little ill even cooked.";
		if (F.Known == EKnown::Tested && F.CookedSafe < 99) return "Eat " + UpTo(F.CookedSafe) + ".";
		return "";
	}

	// One raw food in something dried: that kills parasites and leaves poison in.
	inline std::string DriedCard(const FFacts& F, const std::string& Name)
	{
		if (!KnowsRaw(F)) return "Nobody here has eaten " + Name + " raw, and drying leaves poison in.";
		if (F.Poison == EPoison::None) return "";
		return F.Raw == EHarm::None ? "A little poison stays in the " + Name + ": do not live on it."
			: "The poison is still in it: " + Name + " " + TasteOf(F.Poison) + HowMuch(F.Raw) + ".";
	}

	// What a body feels when a meal starts to work.
	constexpr const char* Feeling(EPoison P, EHarm H)
	{
		constexpr const char* Words[Kinds][3] = {
			{"Your stomach cramps.",      "Cramps, and you cannot keep food down.",      "You cannot even keep water down."},
			{"Your fingers go numb.",     "Your legs go numb.",                          "You can hardly move."},
			{"Your gums bleed.",          "Bruises spread under your skin.",             "You bleed from the nose and gums."},
			{"You start to cough.",       "You cannot stop coughing.",                   "You can hardly breathe for coughing."},
			{"The light swims.",          "You see things that are not there.",          "You no longer know what is real."},
			{"Your mouth burns.",         "Your throat burns.",                          "Your throat swells shut."}};
		if (P == EPoison::None || int(P) > Kinds || H == EHarm::None) return "";
		return Words[int(P) - 1][int(H) > 3 ? 2 : int(H) - 1];
	}

	// The note a person gets when a meal, or a taste, is felt. "" = say nothing.
	inline std::string FeltNote(const std::string& Name, EPoison P, EHarm H, const FFacts& F, const FSource& S,
		bool bCooked, bool bTaste, bool bNews)
	{
		if (H != EHarm::None && !bTaste)
			return std::string(Feeling(P, H)) + " It was the " + Name + (bCooked ? ", even cooked." : ".")
				+ (H == EHarm::Mild ? " It passes in a few hours, or with nullmint." : " Antitoxin ends it, nullmint eases it.");
		if (!bNews) return "";
		if (P == EPoison::None && !bCooked)
		{
			const std::string Worms = WormCard(F, S);
			if (!Worms.empty()) return "There is no poison in the " + Name + ". " + Worms;
		}
		if (P == EPoison::None) return "The " + Name + (bTaste ? " is clean: safe to eat." : " sits well: safe to eat.");
		if (bCooked) return F.Cooked == EHarm::None ? "The cooked " + Name + (bTaste ? " is safe to eat." : " sits well: safe to eat.")
			: "The cooked " + Name + " still " + TasteOf(P) + ": a serving makes you a little ill.";
		return "The " + Name + " " + TasteOf(P) + HowMuch(F.Raw) + ". " + Advice(F, S);
	}

	// Before somebody eats what people know to be bad. bTooMuch: one alone
	// would be fine, but not on top of what is in the body.
	inline std::string WarnNote(const std::string& Name, const FFacts& F, EHarm H, bool bCooked, bool bTooMuch)
	{
		return (bTooMuch ? "You have had enough " + Name + ": one more " + OneDoes(H) + "."
			: Name + " " + TasteOf(F.Poison) + HowMuch(F.Raw) + ". " + (bCooked ? "Even cooked, one " : "Raw, one ") + OneDoes(H) + ".")
			+ " Use it again to eat it anyway.";
	}
	inline std::string WormWarnNote(const std::string& Name)
	{
		return "Raw " + Name + " carries parasites: cook or dry it. Use it again to eat it anyway.";
	}
	inline std::string SpoiledWarnNote(const std::string& Name, bool bRotten)
	{
		return Name + (bRotten ? " is rotten: it means a very bad day." : " has spoiled: it makes you ill for a day.")
			+ " Use it again to eat it anyway.";
	}

	// ── The other sicknesses ─────────────────────────────────────
	// When one breaks out. Worse: the second degree of it.
	inline std::string SickNote(QRSick::EKind K, bool bWorse, const std::string& Name)
	{
		switch (K)
		{
		case QRSick::EKind::Queasy:
			return std::string(bWorse ? "Raw water again, on a sick stomach: now it is worse." : "Your stomach turns: that water was not clean.")
				+ " Safe water and rest shorten it, nullmint ends it.";
		case QRSick::EKind::Worms:
			return std::string(bWorse ? "Bad cramps, and you" : "Cramps, and you") + " are hungry again at once: parasites, from the raw " + Name
				+ " of two days ago. It lasts for days. An antiparasitic drives them out.";
		case QRSick::EKind::BadFood:
			return (bWorse ? "The rotten " + Name + " comes back up, and it does not stop." : "The spoiled " + Name + " comes back up.")
				+ " Drink safe water and rest, or take an antibiotic.";
		case QRSick::EKind::Fever:
			return std::string(bWorse ? "The fever climbs again." : "Shivers and a cough: camp fever, from somebody close to you.")
				+ " Drink safe water and rest, or take an antibiotic.";
		default: return "";
		}
	}

	// After a dose. bLeft: some of the poisoning is still there.
	inline std::string DoseNote(const std::string& Medicine, bool bLeft)
	{
		return "Used " + Medicine + (bLeft ? ". The poison is weaker, but not gone." : ". That was the right thing: it is over.");
	}

	// What the camp hears when somebody falls ill from the stores.
	inline std::string CampNote(const std::string& Who, const std::string& Name, EPoison P, bool bCooked)
	{
		std::string Sign = Complaint(P);
		Sign[0] = char(Sign[0] >= 'A' && Sign[0] <= 'Z' ? Sign[0] - 'A' + 'a' : Sign[0]);
		return Who + " is ill from the " + (bCooked ? "cooked " : "raw ") + Name + " in the stores: " + Sign + ".";
	}
	inline std::string CampWormNote(const std::string& Who, const std::string& Name)
	{
		return Who + " has parasites, from the raw " + Name + " in the stores. Cook or dry it.";
	}
}
