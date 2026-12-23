#pragma once

// Engine-free combat numbers: jams and fouling, headshots, what a swung
// tool does to flesh. Tested by Tools/Tests/combat_rules.cpp.
namespace QRCombatRules
{
	// ── Fouling ──────────────────────────────────────────────────
	// A gun's fouling is read from its own condition (the item's durability),
	// so it stays with that gun through a swap, a drop and a save. Each shot
	// costs this fraction of full condition; a cleaning kit restores it.
	constexpr float ConditionLossPerShot = 0.001f;
	constexpr float SuppressorLossMult   = 1.5f;

	// AmmoWear: 1 for a good round, more for a dirty one (QRCartridgeRules.h).
	constexpr float ShotConditionLoss(float AmmoWear, bool bSuppressed)
	{
		return ConditionLossPerShot * AmmoWear * (bSuppressed ? SuppressorLossMult : 1.0f);
	}
	constexpr float ShotConditionLoss(bool, bool) = delete;   // was "dirty or not"

	// 0 clean .. 1 fouled solid. Items that don't track durability stay clean.
	constexpr float FoulingFromCondition(float Durability, float MaxDurability)
	{
		if (MaxDurability <= 0.0f || Durability < 0.0f) return 0.0f;
		const float C = Durability / MaxDurability;
		return C >= 1.0f ? 0.0f : (C <= 0.0f ? 1.0f : 1.0f - C);
	}

	// Chance that pulling the trigger jams instead of firing. A clean gun
	// almost never does (it was a flat 2%: one stoppage every other
	// magazine). Past 30% fouling it climbs to about one in seven.
	// Bows, slings and blades have nothing to jam.
	constexpr float CleanJamChance  = 0.003f;
	constexpr float FouledJamChance = 0.15f;
	constexpr float FoulingGrace    = 0.30f;
	constexpr float WorstJamChance  = 0.35f;   // dirty rounds in a worn-out gun: one pull in three (ours)

	// AmmoDirt is the ammunition's share in the formula (QRCartridgeRules.h).
	constexpr float JamChance(bool bFirearm, float Fouling, float AmmoDirt = 1.0f)
	{
		if (!bFirearm) return 0.0f;
		const float F = Fouling < 0.0f ? 0.0f : (Fouling > 1.0f ? 1.0f : Fouling);
		const float Gun = F <= FoulingGrace ? CleanJamChance
			: CleanJamChance + (FouledJamChance - CleanJamChance) * (F - FoulingGrace) / (1.0f - FoulingGrace);
		return Gun * AmmoDirt < WorstJamChance ? Gun * AmmoDirt : WorstJamChance;
	}

	// ── Headshots on people ──────────────────────────────────────
	// People are hit on their capsule. The top of it is the head: a round
	// that lands there does double. (Animals have their own crit zones.)
	constexpr float HeadHeightFraction = 0.86f;
	constexpr float HeadshotMultiplier = 2.0f;

	// HitHeight and FeetHeight are world Z; BodyHeight is the full capsule.
	constexpr bool IsHeadshot(float HitHeight, float FeetHeight, float BodyHeight)
	{
		return BodyHeight > 0.0f && (HitHeight - FeetHeight) / BodyHeight >= HeadHeightFraction;
	}

	// ── Swung tools ──────────────────────────────────────────────
	// A work tool is a poor weapon, but an axe is not a canteen.
	constexpr float ToolSwingDamage(bool bAxe, bool bPick, bool bKnife, float Fallback)
	{
		return bAxe ? 32.0f : bPick ? 26.0f : bKnife ? 18.0f : Fallback;
	}

	// Rest spent per swing of a tool or a melee weapon.
	constexpr float SwingFatigueCost = 0.25f;

	// A raider who is hurt by something out of sight goes after it for this
	// long before the usual "lost them" rule applies again.
	constexpr float RaiderAggroSeconds = 20.0f;

	// A client says where its shot started; the server only believes a
	// muzzle this close to the pawn it owns.
	constexpr float MaxMuzzleOffsetCm = 300.0f;
}
