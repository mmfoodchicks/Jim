#pragma once
#include <algorithm>
#include <cstdint>
#include <string_view>

// What a medic does about a wound or an illness: which medicine of the stores
// fits it, and how long the hands need without any. A medicine works at once,
// as it does when a player uses it. The items are the game's; the hours and the
// share of healing are ours. No engine types: Tools/Tests/medic_rules.cpp.
namespace QRMedic
{
	// The kinds that matter here, by the number of EQRInjuryType (QRWorkMedicine.cpp
	// checks that they still agree).
	enum class Ill : std::uint8_t { None=0, Bleeding=1, Fracture=2, Infection=3, Concussion=4, Burn=5, Toxin=6, Exhaustion=7,
		Hypothermia=8, Sedated=9, Frostbite=10, Shock=11, Suffocation=12, Marked=13, Illness=14, Parasites=15, FoodSickness=16, Fever=17, Count };

	struct FTreat
	{
		const char* Best;       // the medicine that fits; null = none does, only time and care
		const char* Second;     // good enough when there is none of the first
		float Heal;             // health it gives back, as from a player's hand
		float ByHand;           // game hours of care without any medicine
	};
	// Severe = the wound is severe or worse. What is not listed heals under care.
	constexpr FTreat For(Ill What,bool bSevere)
	{
		switch (What)
		{
		case Ill::Bleeding:     return bSevere ? FTreat{"MED_SUTURE_KIT","MED_BANDAGE",25.f,1.5f} : FTreat{"MED_BANDAGE","MED_SUTURE_KIT",10.f,.75f};
		case Ill::Fracture:     return {"MED_SPLINT",nullptr,5.f,8.f};
		case Ill::Burn:         return {"MED_BANDAGE",nullptr,10.f,3.f};
		case Ill::Frostbite:    return {"MED_BANDAGE",nullptr,10.f,3.f};
		case Ill::Concussion:   return {"MED_PAINKILLERS",nullptr,5.f,4.f};
		case Ill::Infection:    return {"MED_ANTIBIOTIC",nullptr,10.f,12.f};
		// Nullmint takes one step off a poisoning, which ends a mild one.
		case Ill::Toxin:        return bSevere ? FTreat{"MED_ANTITOXIN","MED_NULLMINT",10.f,10.f} : FTreat{"MED_NULLMINT","MED_ANTITOXIN",10.f,6.f};
		case Ill::Illness:      return {"MED_NULLMINT",nullptr,0.f,5.f};
		case Ill::FoodSickness: return {"MED_ANTIBIOTIC",nullptr,0.f,8.f};
		case Ill::Fever:        return {"MED_ANTIBIOTIC",nullptr,0.f,12.f};
		// Nobody can press a worm out of a patient: care only makes the wait shorter.
		case Ill::Parasites:    return {"MED_ANTIPARASITIC",nullptr,0.f,24.f};
		default:                return {nullptr,nullptr,0.f,1.5f};
		}
	}
	// Illnesses go through UQRSurvivalComponent::TakeMedicine, which knows the
	// poisons and the parasites; wounds through TreatInjury.
	constexpr bool IsIllness(Ill What)
	{
		return What==Ill::Infection || What==Ill::Toxin || What==Ill::Illness || What==Ill::Parasites || What==Ill::FoodSickness || What==Ill::Fever;
	}

	// Lost blood and pain, when no single wound is left to treat.
	constexpr const char* ForHealth(float Share) { return Share<.35f ? "MED_BLOOD_BAG" : Share<.7f ? "MED_PAINKILLERS" : nullptr; }
	constexpr float HealthFrom(std::string_view Dose) { return Dose=="MED_BLOOD_BAG" ? 60.f : Dose=="MED_PAINKILLERS" ? 15.f : 0.f; }

	// Mending health in one visit: half as much without a dressing or a dose.
	constexpr float Mends(float PerTick,bool bMedicine) { return PerTick*(bMedicine ? 1.f : .5f); }

	// Who is seen to first: what kills soonest, then the lowest health. Higher = sooner.
	constexpr float Urgency(float HealthShare,bool bBleeds,bool bIllOrHurt)
	{
		return (bBleeds ? 1.f : 0.f)+(1.f-std::clamp(HealthShare,0.f,1.f))+(bIllOrHurt ? .1f : 0.f);
	}

	// What scouts and hunters take along when the stores have it, one piece, best
	// first, and what it saves of a wound out there (ours).
	inline constexpr const char* Along[]={"MED_SUTURE_KIT","MED_BANDAGE"};
	constexpr bool IsDressing(std::string_view Id)
	{
		for (const char* Each : Along) if (Id==Each) return true;
		return false;
	}
	constexpr float WoundLeft(float Wound,bool bDressed) { return bDressed ? .5f*Wound : Wound; }
}
