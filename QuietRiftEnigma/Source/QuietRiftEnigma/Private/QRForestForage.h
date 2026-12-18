#pragma once
#include <string_view>
#include <cstdint>
#include <initializer_list>

namespace QRForestForage
{
	enum class Kind { Ignore, Fiber, Gravel, Boulder, Branch, Bloom, Fungi };
	inline Kind Classify(std::string_view mesh,double height)
	{
		auto has=[mesh](std::string_view part){ return mesh.find(part)!=std::string_view::npos; };
		if (has("Waterlily") || has("Pine")) return Kind::Ignore;
		if (has("FERRIC_BLOOM")) return Kind::Bloom;
		// Codex art (SM_QR_*) keeps the role of the mesh it replaced in the
		// clearing: AmberShelf = plate fungi, CanalRosette = broadleaf,
		// GlassbarkWhip = sapling, NurseLog = log, Deadfall = branches,
		// ShoreGravel = gravel. Case matters: SM_NAT_DEADFALL_* stays decor.
		if (has("Shroom") || has("Mushroom") || has("AmberShelf")) return Kind::Fungi;
		if (has("Fern") || has("BroadLeaf") || has("PolypeGrass") || has("BushGrass") ||
			has("PLT_") || has("Bush") || has("SAPLING") || has("CanalRosette") ||
			has("GlassbarkWhip")) return Kind::Fiber;
		if (has("Branches") || has("Jungle_Trunk") || has("SingleLog") || has("NurseLog") ||
			has("Deadfall")) return Kind::Branch;
		if (has("Pebble") || has("Debris_Dry_Rocks") || has("Debris_Shore_Rocks") ||
			has("ShoreGravel")) return Kind::Gravel;
		if (has("BOULDER") || has("Boulder") || has("Medium_Rock") || has("Small_Rock") ||
			has("Rock_0")) return height<=52. ? Kind::Gravel : Kind::Boulder;
		return Kind::Ignore;
	}

	// Reserve negative save slots. A world position survives changes in the
	// order HISM batches load, while a component pointer or instance index does not.
	inline constexpr int Slot(int x,int y,Kind kind)
	{
		std::uint32_t h=2166136261u;
		for (auto n : {x,y,static_cast<int>(kind)})
		{
			h=(h^static_cast<std::uint32_t>(n))*16777619u;
			h^=h>>16;
		}
		return -1-static_cast<int>(h&0x7fffffffu);
	}
}
