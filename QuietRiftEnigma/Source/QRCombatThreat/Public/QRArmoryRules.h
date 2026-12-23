#pragma once

// Pure armory rules: what an attachment does and where it fits, what each
// arrow or bolt type does, and what a dead raider leaves behind. No engine
// types, so Tools/Tests/armory_rules.cpp compiles this file alone.
//
// Attachment numbers mirror Content/QuietRift/Data/DT_ArmoryAttachments.csv
// and the AttachSlots / MaxZoom columns of DT_ArmoryWeapons.csv. The game
// reads this table (weapons are still configured by id); the test checks a
// few rows so the two do not drift unnoticed.

#include <string_view>

namespace QRArmoryRules
{
	constexpr bool Has(std::string_view Text, std::string_view Token)
	{
		return Text.find(Token) != std::string_view::npos;
	}

	// ── Attachments ──────────────────────────────────────────────────

	enum class ESlot : unsigned char { None, Muzzle, Underbarrel, Stock, Magazine, Optic };

	constexpr unsigned Bit(ESlot Slot) { return 1u << static_cast<unsigned>(Slot); }

	struct FPart
	{
		ESlot Slot       = ESlot::None;
		float Noise      = 1.0f;   // gunshot radius
		float KickV      = 1.0f;
		float KickH      = 1.0f;
		float Spread     = 1.0f;
		float Mag        = 1.0f;
		float Reload     = 1.0f;
		float Zoom       = 1.0f;   // 1 = no magnification
		bool  bAimSpread = false;  // spread change counts only while aiming (optics)
		float AimAdd     = 0.0f;   // seconds more to bring the gun to the eye
	};

	// Id in upper case. Slot None = not an attachment.
	constexpr FPart PartFor(std::string_view Id)
	{
		if (!Has(Id, "ATT_")) return {};
		//                                      slot               noise  kickV  kickH  spread mag    reload zoom  aim   +raise
		if (Has(Id, "SUPPRESSOR"))    return { ESlot::Muzzle,      0.62f, 1.05f, 1.00f, 1.00f, 1.00f, 1.00f, 1.0f, false };
		if (Has(Id, "COMPENSATOR"))   return { ESlot::Muzzle,      1.06f, 0.82f, 1.05f, 1.00f, 1.00f, 1.00f, 1.0f, false };
		if (Has(Id, "VERTICAL_GRIP")) return { ESlot::Underbarrel, 1.00f, 0.90f, 0.80f, 0.92f, 1.00f, 1.00f, 1.0f, false };
		if (Has(Id, "STOCK_PAD"))     return { ESlot::Stock,       1.00f, 0.88f, 0.92f, 1.00f, 1.00f, 1.00f, 1.0f, false };
		if (Has(Id, "EXT_MAG"))       return { ESlot::Magazine,    1.00f, 1.00f, 1.00f, 1.00f, 1.35f, 1.08f, 1.0f, false };
		if (Has(Id, "RED_DOT"))       return { ESlot::Optic,       1.00f, 1.00f, 1.00f, 0.85f, 1.00f, 1.00f, 1.0f, true, 0.02f };
		if (Has(Id, "16X"))           return { ESlot::Optic,       1.00f, 1.00f, 1.00f, 0.62f, 1.00f, 1.00f, 16.0f, true, 0.22f };
		if (Has(Id, "8X"))            return { ESlot::Optic,       1.00f, 1.00f, 1.00f, 0.68f, 1.00f, 1.00f, 8.0f, true, 0.14f };
		if (Has(Id, "4X"))            return { ESlot::Optic,       1.00f, 1.00f, 1.00f, 0.75f, 1.00f, 1.00f, 4.0f, true, 0.08f };
		return {};
	}

	struct FGun
	{
		unsigned Slots     = 0;      // Bit(ESlot) mask
		float    MaxZoom   = 1.0f;   // strongest optic the gun takes
		float    BuiltInZoom = 1.0f; // scope the gun ships with
	};

	// Same tokens and order as UQRWeaponComponent::ConfigureForWeaponId.
	constexpr FGun GunFor(std::string_view Id)
	{
		const unsigned M = Bit(ESlot::Muzzle), U = Bit(ESlot::Underbarrel), S = Bit(ESlot::Stock),
			G = Bit(ESlot::Magazine), O = Bit(ESlot::Optic);
		if (Has(Id, "SMG"))       return { M | U | S | G | O, 4.0f, 1.0f };
		if (Has(Id, "CARBINE"))   return { M | U | S | G | O, 4.0f, 1.0f };
		if (Has(Id, "LONGRANGE")) return { M | S | O, 16.0f, 16.0f };
		if (Has(Id, "PUMP") || Has(Id, "SHOTGUN")) return { S | O, 1.0f, 1.0f };
		if (Has(Id, "DMR"))       return { M | U | S | G | O, 8.0f, 4.0f };
		if (Has(Id, "SNIPER"))    return { M | S | O, 16.0f, 4.0f };
		if (Has(Id, "PISTOL"))    return { M | G | O, 1.0f, 1.0f };
		if (Has(Id, "CROSSBOW"))  return { O, 4.0f, 1.0f };
		return {};
	}

	// Seconds from the hip to the eye with nothing fitted. A shield or a blade
	// comes up fastest, a two-metre rifle slowest.
	constexpr float AimSeconds(std::string_view Id)
	{
		if (Has(Id, "SMG"))       return 0.20f;
		if (Has(Id, "CARBINE"))   return 0.24f;
		if (Has(Id, "LONGRANGE")) return 0.40f;
		if (Has(Id, "PUMP") || Has(Id, "SHOTGUN")) return 0.26f;
		if (Has(Id, "DMR"))       return 0.30f;
		if (Has(Id, "SNIPER"))    return 0.34f;
		if (Has(Id, "PISTOL"))    return 0.17f;
		if (Has(Id, "CROSSBOW"))  return 0.30f;
		if (Has(Id, "BOW"))       return 0.38f;   // the draw
		return 0.18f;
	}

	enum class EFit : unsigned char { Ok, NotAPart, NoSlotOnGun, SlotTaken, ZoomTooStrong };

	// Fitted = ids already on the gun. Works on any range of string-likes.
	template <typename TRange>
	constexpr EFit CanFit(std::string_view GunId, std::string_view PartId, const TRange& Fitted)
	{
		const FPart Part = PartFor(PartId);
		if (Part.Slot == ESlot::None) return EFit::NotAPart;
		const FGun Gun = GunFor(GunId);
		if (!(Gun.Slots & Bit(Part.Slot))) return EFit::NoSlotOnGun;
		if (Part.Zoom > Gun.MaxZoom) return EFit::ZoomTooStrong;
		for (const auto& Other : Fitted)
		{
			if (PartFor(std::string_view(Other)).Slot == Part.Slot) return EFit::SlotTaken;
		}
		return EFit::Ok;
	}

	struct FMods
	{
		float Noise = 1.0f, KickV = 1.0f, KickH = 1.0f;
		float Spread = 1.0f;      // always
		float AimSpread = 1.0f;   // while aiming only
		float Mag = 1.0f, Reload = 1.0f;
		float Zoom = 1.0f;        // strongest fitted optic
		float AimAdd = 0.0f;      // seconds more to raise the gun
		bool  bSuppressed = false;
		bool  bOptic = false;
	};

	constexpr void Add(FMods& Mods, std::string_view PartId)
	{
		const FPart Part = PartFor(PartId);
		if (Part.Slot == ESlot::None) return;
		Mods.Noise  *= Part.Noise;
		Mods.KickV  *= Part.KickV;
		Mods.KickH  *= Part.KickH;
		Mods.Mag    *= Part.Mag;
		Mods.Reload *= Part.Reload;
		Mods.AimAdd += Part.AimAdd;
		if (Part.bAimSpread) Mods.AimSpread *= Part.Spread; else Mods.Spread *= Part.Spread;
		if (Part.Zoom > Mods.Zoom) Mods.Zoom = Part.Zoom;
		if (Part.Slot == ESlot::Optic) Mods.bOptic = true;
		if (Part.Noise < 0.9f) Mods.bSuppressed = true;
	}

	// 30 rounds x 1.35 = 40 (rounded down), never fewer than the bare gun.
	constexpr int MagSize(int Base, float Mult)
	{
		const int Scaled = static_cast<int>(static_cast<float>(Base) * Mult + 0.001f);
		return Scaled > Base ? Scaled : Base;
	}

	// The first-person view's scope multiplier: its baseline scope is 4x,
	// so an 8x optic is 2 and a 16x is 4. Below 4x there is no scope view.
	constexpr float ScopeViewMultiplier(float Zoom) { return Zoom >= 4.0f ? Zoom / 4.0f : 1.0f; }

	// ── Arrows and bolts ─────────────────────────────────────────────

	constexpr bool IsArrow(std::string_view Id) { return Has(Id, "AMO_ARROW"); }
	constexpr bool IsBolt(std::string_view Id)  { return Has(Id, "AMO_BOLT"); }

	// A round suits a weapon whose own round is the same family: any arrow for
	// a bow, any bolt for a crossbow, and the pistol takes the quiet round too.
	constexpr bool IsPistolRound(std::string_view Id) { return Id == "AMO_PISTOL" || Id == "AMO_SUBSONIC_PISTOL"; }
	constexpr bool SameFamily(std::string_view WeaponAmmoId, std::string_view AmmoId)
	{
		return (IsArrow(WeaponAmmoId) && IsArrow(AmmoId)) || (IsBolt(WeaponAmmoId) && IsBolt(AmmoId))
			|| (IsPistolRound(WeaponAmmoId) && IsPistolRound(AmmoId))
			|| (!WeaponAmmoId.empty() && WeaponAmmoId == AmmoId);
	}

	// What a special cartridge changes on its gun (encyclopedia, "Subsonic
	// Pistol Rounds"). How well it is loaded is QRCartridgeRules.h.
	struct FRound { float Damage = 1.0f, Noise = 1.0f, Kick = 1.0f; };
	constexpr FRound RoundFor(std::string_view AmmoId)
	{
		return AmmoId == "AMO_SUBSONIC_PISTOL" ? FRound{ 0.92f, 0.78f, 0.98f } : FRound{};
	}

	enum class EArrow : unsigned char
	{
		Standard, Broadhead, ArmorPiercing, Poison, Tranq, Fire, Explosive, Tracker, Cryo, Emp, Smoke
	};

	struct FArrow
	{
		EArrow Kind         = EArrow::Standard;
		float  DamageMult   = 1.0f;
		float  ArmorIgnore  = 0.0f;   // share of the target's armour skipped
		float  DotPerSecond = 0.0f;   // damage over time, every target type
		float  DotSeconds   = 0.0f;
		float  RadiusCm     = 0.0f;   // blast
		float  SleepSeconds = 0.0f;   // animals only
		float  MarkSeconds  = 0.0f;
		float  RecoverMiss  = 0.0f;   // chance the shaft can be picked up again
		float  RecoverFlesh = 0.0f;
	};

	constexpr FArrow ArrowFor(std::string_view Id)
	{
		//                                         kind                   dmg    armor  dot/s  dot s  radius sleep  mark    miss   flesh
		if (Has(Id, "BROADHEAD"))       return { EArrow::Broadhead, 1.20f, 0.00f, 1.5f, 12.0f, 0.0f, 0.0f, 0.0f, 0.60f, 0.35f };
		if (Has(Id, "ARMOR") || Has(Id, "PIERC"))
		                                return { EArrow::ArmorPiercing, 1.00f, 0.60f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.60f, 0.35f };
		if (Has(Id, "POISON"))          return { EArrow::Poison, 0.60f, 0.00f, 3.0f, 20.0f, 0.0f, 0.0f, 0.0f, 0.50f, 0.00f };
		if (Has(Id, "TRANQ"))           return { EArrow::Tranq, 0.25f, 0.00f, 0.0f, 0.0f, 0.0f, 45.0f, 0.0f, 0.50f, 0.00f };
		if (Has(Id, "FIRE"))            return { EArrow::Fire, 0.85f, 0.00f, 4.0f, 8.0f, 0.0f, 0.0f, 0.0f, 0.00f, 0.00f };
		if (Has(Id, "EXPLOS"))          return { EArrow::Explosive, 1.00f, 0.00f, 0.0f, 0.0f, 350.0f, 0.0f, 0.0f, 0.00f, 0.00f };
		if (Has(Id, "TRACKER"))         return { EArrow::Tracker, 0.10f, 0.00f, 0.0f, 0.0f, 0.0f, 0.0f, 180.0f, 0.50f, 0.00f };
		// Weak as arrows. What the cold, the pulse and the smoke do is in
		// QRArrowFieldRules.h and QRArrowEffects.cpp.
		if (Has(Id, "CRYO"))            return { EArrow::Cryo, 0.70f, 0.00f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.00f, 0.00f };
		if (Has(Id, "EMP"))             return { EArrow::Emp, 0.50f, 0.00f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.00f, 0.00f };
		if (Has(Id, "SMOKE"))           return { EArrow::Smoke, 0.10f, 0.00f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.00f, 0.00f };
		return { EArrow::Standard, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.60f, 0.35f };
	}

	// Damage to hand an armoured target so that only (1 - Ignore) of its
	// armour applies. Armour is a 0..0.95 reduction.
	constexpr float PierceDamage(float Damage, float Armour, float Ignore)
	{
		const float A = Armour < 0.0f ? 0.0f : (Armour > 0.95f ? 0.95f : Armour);
		const float I = Ignore < 0.0f ? 0.0f : (Ignore > 1.0f ? 1.0f : Ignore);
		return Damage * (1.0f - A * (1.0f - I)) / (1.0f - A);
	}

	// Blast damage at a distance from the centre: full inside a third of
	// the radius, falling to a quarter at the edge, nothing beyond.
	constexpr float BlastDamage(float Damage, float DistanceCm, float RadiusCm)
	{
		if (RadiusCm <= 0.0f || DistanceCm > RadiusCm) return 0.0f;
		const float Inner = RadiusCm / 3.0f;
		if (DistanceCm <= Inner) return Damage;
		const float T = (DistanceCm - Inner) / (RadiusCm - Inner);
		return Damage * (1.0f - 0.75f * T);
	}

	// ── What a dead raider leaves (No-Pocket-OP: at most 3 stacks) ───

	constexpr int MaxBodyStacks = 3;

	struct FLoot
	{
		const char* WeaponId      = nullptr;   // stack 1
		float       WeaponCondition = 1.0f;    // share of full durability
		int         LoadedRounds  = -1;        // guns only
		const char* AmmoId        = nullptr;   // stack 2, guns only
		int         AmmoCount     = 0;
		const char* AmmoLoad      = nullptr;   // how those are loaded, in the gun too (QRCartridgeRules.h)
		const char* ExtraId       = nullptr;   // stack 3
		int         ExtraCount    = 0;

		constexpr int Stacks() const
		{
			return (WeaponId ? 1 : 0) + ((AmmoId && AmmoCount > 0) ? 1 : 0) + ((ExtraId && ExtraCount > 0) ? 1 : 0);
		}
	};

	// Tier 0 Inexperienced .. 3 Fanatic.
	constexpr float GunChance(int Tier)   { return Tier <= 0 ? 0.0f : Tier == 1 ? 0.10f : Tier == 2 ? 0.20f : 0.30f; }
	constexpr float BladeChance           = 0.50f;   // the rest broke or were lost in the fight
	constexpr float ExtraChance(int Tier) { return 0.25f + 0.05f * static_cast<float>(Tier < 0 ? 0 : Tier > 3 ? 3 : Tier); }

	// R0..R5 are uniform rolls in [0, 1).
	constexpr FLoot RaiderLoot(int Tier, float R0, float R1, float R2, float R3, float R4, float R5)
	{
		const int T = Tier < 0 ? 0 : (Tier > 3 ? 3 : Tier);
		FLoot Loot;
		if (R0 < GunChance(T))
		{
			// A sidearm, never better: worn 20 to 45% (+5% a tier), a few
			// rounds left in it and a few loose ones.
			Loot.WeaponId        = "WPN_SERVICE_PISTOL";
			Loot.WeaponCondition = 0.20f + 0.05f * static_cast<float>(T) + 0.25f * R1;
			Loot.LoadedRounds    = static_cast<int>(R2 * static_cast<float>(4 + T));       // 0 .. 3+T
			Loot.AmmoId          = "AMO_PISTOL";
			Loot.AmmoCount       = 2 + static_cast<int>(R3 * static_cast<float>(4 + 2 * T)); // 2 .. 5+2T
			// Bands load their own; only the hardest ones have been given better (ours).
			Loot.AmmoLoad        = T < 3 ? "LOAD_ROUGH" : nullptr;
		}
		else if (R1 < BladeChance)
		{
			Loot.WeaponId = T == 0 ? "WPN_WOOD_CLUB" : T == 1 ? "WPN_STONE_SPEAR" : T == 2 ? "WPN_HATCHET" : "WPN_MACHETE";
			Loot.WeaponCondition = 0.25f + 0.35f * R2;
		}
		if (R4 < ExtraChance(T))
		{
			Loot.ExtraId    = R5 < 0.5f ? "FOD_JERKY_STRIP" : "MED_BANDAGE";
			Loot.ExtraCount = 1;
		}
		return Loot;
	}
}
