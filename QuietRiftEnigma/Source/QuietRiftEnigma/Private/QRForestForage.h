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
		if (has("Shroom") || has("Mushroom")) return Kind::Fungi;
		if (has("Fern") || has("BroadLeaf") || has("PolypeGrass") || has("BushGrass") ||
			has("PLT_") || has("Bush") || has("SAPLING")) return Kind::Fiber;
		if (has("Branches") || has("Jungle_Trunk") || has("SingleLog")) return Kind::Branch;
		if (has("Pebble") || has("Debris_Dry_Rocks") || has("Debris_Shore_Rocks")) return Kind::Gravel;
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
