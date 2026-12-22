#pragma once

#include <string_view>

// What a step sounds like, read from names. Almost nothing in this game has
// a physical material (procedural ground, imported wrecks, build pieces), so
// every step used to sound like concrete. Tested by Tools/Tests/foot_rules.cpp.
namespace QRFootRules
{
	// Same order as EQRFootSurface; None = the name says nothing.
	enum class ESurface : unsigned char
	{
		Concrete, Dirt, Glass, Gravel, Leaves, Metal, Sand, Slush, Snow, Wood, None
	};

	constexpr bool Upper(char C)  { return C >= 'A' && C <= 'Z'; }
	constexpr bool Letter(char C) { return Upper(C) || (C >= 'a' && C <= 'z'); }
	constexpr char Lower(char C)  { return Upper(C) ? char(C + 32) : C; }

	// Word (lower case) begins a word of Name: after a separator, or a capital
	// after a small letter. "ice" is in SM_IceSheet and not in LATTICE.
	constexpr bool Says(std::string_view Name, std::string_view Word)
	{
		for (size_t At = 0; At + Word.size() <= Name.size(); ++At)
		{
			if (At > 0 && Letter(Name[At - 1]) && !(Upper(Name[At]) && !Upper(Name[At - 1]))) continue;
			size_t I = 0;
			while (I < Word.size() && Lower(Name[At + I]) == Word[I]) ++I;
			if (I == Word.size()) return true;
		}
		return false;
	}

	template <typename... Words>
	constexpr bool SaysAny(std::string_view Name, Words... W) { return (Says(Name, W) || ...); }

	// From a mesh or material name. Wood first: the local timber is called
	// glassbark. Rock before sand for sandstone, stuff before "ground".
	constexpr ESurface FromName(std::string_view Name)
	{
		if (SaysAny(Name, "wood", "plank", "log", "timber", "bark", "glassbark", "smokebark", "asterbark",
			"slagroot", "velvetspine", "bridge", "pallet", "crate")) return ESurface::Wood;
		if (SaysAny(Name, "concrete", "asphalt", "tile", "remnant")) return ESurface::Concrete;
		if (SaysAny(Name, "rock", "stone", "sandstone", "razorstone", "boulder", "cobble", "gravel", "pebble",
			"basalt", "cliff", "shingle", "scree", "shore", "bank")) return ESurface::Gravel;
		if (SaysAny(Name, "snow", "frost", "ice")) return ESurface::Snow;
		if (SaysAny(Name, "metal", "steel", "hull", "deck", "grate", "iron", "ferric", "plate", "girder",
			"catwalk", "panel", "floor", "container")) return ESurface::Metal;
		if (SaysAny(Name, "glass", "blackglass", "crystal")) return ESurface::Glass;
		if (SaysAny(Name, "mud", "silt", "slush", "marsh", "bog", "wet")) return ESurface::Slush;
		if (SaysAny(Name, "sand", "dune")) return ESurface::Sand;
		if (SaysAny(Name, "moss", "grass", "leaf", "leaves", "litter", "fern", "forest")) return ESurface::Leaves;
		if (SaysAny(Name, "dirt", "soil", "earth", "clay", "farm")) return ESurface::Dirt;
		return ESurface::None;
	}

	// Open ground: the worldgen biome under the feet.
	constexpr ESurface FromBiome(std::string_view Biome)
	{
		for (std::string_view B : {"ThermalCracks", "VentRims", "ThermalVentField", "SteamVents", "BasaltShelf",
			"IronBasalt", "HighRims", "CanyonWebs", "RazorstoneRidge", "RidgeShadows", "MagneticRidges",
			"CraterFloors", "MeteorImpactField"})
			if (Biome == B) return ESurface::Gravel;
		for (std::string_view B : {"WetBasins", "ShallowFens", "ShadowFens", "FloodedSinkhole"})
			if (Biome == B) return ESurface::Slush;
		for (std::string_view B : {"ColdBasins", "MeltlineEdges", "IceTunnel", "IceCaves"})
			if (Biome == B) return ESurface::Snow;
		for (std::string_view B : {"RemnantSite", "FactionSatellite", "ConcordatCapital"})
			if (Biome == B) return ESurface::Concrete;
		if (Biome == "MossFields") return ESurface::Leaves;
		if (Biome == "GlassDunes") return ESurface::Sand;
		return ESurface::Dirt;
	}

	// Seconds between steps. Strides are the lengths at walking and running
	// speed; slower than a walk they shorten, so a crouch is not a shuffle.
	constexpr float StepSeconds(float Speed, float WalkSpeed, float RunSpeed, float WalkStride, float RunStride)
	{
		if (Speed <= 1.0f || WalkSpeed <= 1.0f) return 1.0f;
		float Stride = WalkStride;
		if (Speed < WalkSpeed) Stride = WalkStride * (0.4f + 0.6f * Speed / WalkSpeed);
		else if (RunSpeed > WalkSpeed)
		{
			const float A = (Speed - WalkSpeed) / (RunSpeed - WalkSpeed);
			Stride = WalkStride + (RunStride - WalkStride) * (A > 1.0f ? 1.0f : A);
		}
		return Stride / Speed;
	}

	// How loud somebody else's step is, 0 beyond HearCm.
	constexpr float HearCm = 2500.0f;
	constexpr float Heard(float DistanceCm)
	{
		if (DistanceCm >= HearCm) return 0.0f;
		const float A = 1.0f - (DistanceCm > 0.0f ? DistanceCm : 0.0f) / HearCm;
		return A * A;
	}
}
