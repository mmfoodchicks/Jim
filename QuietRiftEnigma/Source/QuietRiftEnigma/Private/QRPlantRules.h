#pragma once
#include <cmath>
#include <cstdint>
#include <string_view>

// Plants that do something, without the engine: when a meltpod parts, when a
// resin chimney blows, who gets cut, and where the rarer plants stand. Harvest
// numbers are in the plants' own files. Tools/Tests/plant_rules.cpp.
namespace QRPlant
{
	// ── Hands ─────────────────────────────────────────────────────
	// Health a bare hand pays; a pair of work gloves pays one use instead.
	constexpr float CinderBites = 15.f, VelvetspineBites = 10.f, KnifeleafBites = 12.f, LaceStings = 4.f, MeltpodBurns = 8.f;

	// ── Knifeleaf Fan ─────────────────────────────────────────────
	// Its blades cut somebody who runs through. Walking pushes them aside.
	constexpr float CutsCm = 120.f, CutsAtSpeed = 430.f, CutHealth = 6.f, CutAgainSeconds = 2.5f;
	constexpr bool Cuts(float GapCm, float Speed, bool bLegsCovered)
	{
		return GapCm < CutsCm && Speed > CutsAtSpeed && !bLegsCovered;
	}

	// ── Meltpod Rind ──────────────────────────────────────────────
	// Of the day that begins at sunrise: from 16:48 to 20:24.
	constexpr bool SeamsOpen(double Day) { return Day >= .45 && Day < .60; }
	constexpr int Gel(int Shut, bool bOpen) { return bOpen ? int(Shut * 1.8f + .5f) : Shut; }

	// ── Resin Chimney ─────────────────────────────────────────────
	// It blows for six seconds and rests for eighteen, each in its own time.
	constexpr double VentSeconds = 6., RestSeconds = 18.;
	constexpr float MistCm = 220.f, MistAir = .8f;
	inline bool Vents(double Now, std::uint32_t Plant)
	{
		return std::fmod(Now + (Plant % 1009u) * .37, VentSeconds + RestSeconds) < VentSeconds;
	}

	// ── Where they stand ──────────────────────────────────────────
	// One in so many of a biome's plants is the rare one instead of whatever
	// stood there, so every other plant keeps its place.
	struct FStand { std::string_view Biome, Plant; float Share; };
	inline constexpr FStand Stands[] = {
		{"GlassDunes",   "Knifeleaf",     .40f},
		{"WindPlains",   "Knifeleaf",     .15f},
		{"CanyonWebs",   "SilkCyst",      .30f},
		{"RidgeShadows", "EmberLace",     .18f},
		{"CraterFloors", "EmberLace",     .12f},
		{"HighRims",     "CrystalLichen", .25f},
		{"ColdBasins",   "CrystalLichen", .35f}};
	constexpr const FStand* StandIn(std::string_view Biome)
	{
		for (const FStand& One : Stands) if (One.Biome == Biome) return &One;
		return nullptr;
	}
}
