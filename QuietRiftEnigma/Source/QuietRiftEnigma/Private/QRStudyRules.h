#pragma once
#include "QRMicroResearchRules.h"
#include <algorithm>
#include <array>

// Which three small studies the Research Bench proposes: one for what the camp
// lacks, one for what it has built and who works there, one from all the rest.
// They stay until one is paid for or somebody asks for three others. The design
// gives the three kinds and the daily budget; which reading speaks for which
// study is ours. No engine types: Tools/Tests/study_rules.cpp.
namespace QRStudy
{
	enum class EWhy : unsigned char { Rest, Lack, Built, Asked };
	inline constexpr const char* Words[]={"SOMETHING ELSE","THE CAMP LACKS THIS","FITS YOUR CAMP","SOMEBODY ASKED FOR IT"};

	// Clauses of QRDirectiveRules.h, one of them is enough. Empty = never.
	struct FFit { const char* Id; const char* Lack; const char* Built; };
	inline constexpr FFit Fits[]={
		{"MR_HARVEST_YIELD_WOOD","WallsOpen >= 1 or Waiting:MAT_*_LOG,MAT_*_PLANK >= 1","Roster:Gatherer >= 1"},
		{"MR_HARVEST_YIELD_STONE","Stock:MAT_STONE_CHUNK,MAT_SCRAP_METAL < 12","Roster:Miner >= 1"},
		{"MR_FOOD_PRESERVATION","SpoiledFood >= 1","Pieces:Larder >= 1"},
		{"MR_WATER_FILTER_EFFICIENCY","Sick >= 1","Beds:RawWater >= 1"},
		{"MR_CRAFT_SPEED","Waiting >= 2","Pieces:Bench >= 3"},
		{"MR_MEDICINE_POTENCY","Wounded >= 1 or Sick >= 1","Roster:Medic >= 1"},
		{"MR_RESEARCH_RATE","","Roster:Researcher >= 1"},
		{"MR_NPC_WORK_RATE","Tired >= 2","Roster >= 6"},
		{"MR_CROP_YIELD","FoodDays < 4","Beds:Planted >= 2"},
		{"MR_PEST_WATCHING","Storms >= 1","Beds:Planted >= 2"},
		{"MR_PATROL_DETECTION","Raids:Any >= 1","Roster:Guard >= 1"},
		{"MR_RAID_EARLY_WARNING","Raids:Any >= 1","Pieces:Rack >= 1"},
		{"MR_SHORING_HABIT","Caves:Loose >= 30","Caves:Near >= 1"},
		{"MR_LEATHER_YIELD","","Stock:*_HIDE >= 1"},
		{"MR_FUEL_EFFICIENCY","PowerShort >= 1","Claims:Power >= 1 or Tech:TN_POWER_T2 >= 1"},
		{"MR_REMNANT_INTERFERENCE","Remnants:Awake >= 1","Remnants:Understood >= 1"},
		{"MR_LOAD_BALANCING","Loose >= 20","Pieces:Depot >= 2"},
		{"MR_RUNNER_ORDERS","Unserved >= 1","Pieces:Depot >= 2"},
		{"MR_FIELD_DRESSING","FoodDays < 4","Roster:Hunter >= 1"},
		{"MR_HIDE_SAFE_CUTS","","Roster:Hunter >= 1"},
		{"MR_BETTER_SHORTLISTS","","Pieces:Lab >= 1"},
	};
	constexpr const FFit* FitOf(std::string_view Id)
	{
		for (const FFit& One : Fits) if (Id==One.Id) return &One;
		return nullptr;
	}

	inline constexpr int Three=3, Count=int(QRMicro::Table.size());
	// Changes of the list a day, before Better Shortlists doubles them.
	inline constexpr int OthersADay=1;

	struct FState
	{
		bool bOpen=false;       // a level is left, it does something, and it is not paid already
		bool bLack=false, bBuilt=false;
		bool bBefore=false;     // it was on the list that is being replaced
	};
	struct FPick { int Study=-1; EWhy Why=EWhy::Rest; };
	using FList=std::array<FPick,Three>;

	// Rolls are 0..1. What was on the old list comes back only when nothing else is left.
	constexpr FList Draw(const std::array<FState,Count>& All,const std::array<float,Three>& Rolls)
	{
		FList Out;
		std::array<bool,Count> Taken{};
		constexpr EWhy Kinds[Three]={EWhy::Lack,EWhy::Built,EWhy::Rest};
		for (int Place=0; Place<Three; ++Place)
		{
			// First what this place is for, then anything new, then the old list.
			for (int Round=0; Round<3 && Out[Place].Study<0; ++Round)
			{
				std::array<float,Count> Weight{};
				float Sum=0;
				for (int I=0; I<Count; ++I)
				{
					const FState& One=All[I];
					if (!One.bOpen || Taken[I] || (One.bBefore && Round<2)) continue;
					const bool bFits=Kinds[Place]==EWhy::Lack ? One.bLack : Kinds[Place]==EWhy::Built ? One.bBuilt : true;
					if (Round==0 && !bFits) continue;
					// A generator study in a camp without a generator may come up, but seldom.
					Weight[I]=One.bBuilt || One.bLack ? 1.f : .3f;
					Sum+=Weight[I];
				}
				float At=std::clamp(Rolls[Place],0.f,.9999f)*Sum;
				for (int I=0; I<Count; ++I)
				{
					if (Weight[I]<=0) continue;
					Out[Place]={I,Round==0 ? Kinds[Place] : EWhy::Rest};
					if ((At-=Weight[I])<0) break;
				}
			}
			if (Out[Place].Study>=0) Taken[Out[Place].Study]=true;
		}
		return Out;
	}
}
