#pragma once
#include <algorithm>

namespace QRMenuState
{
	enum class Stage { Open, Locked, Learned };
	enum class Action { Start, Pay, Resume, Active, Locked, Learned, Find, Study, Missing };

	// A supply-only project still needs a payment even when effort is zero.
	// Pure discovery and study nodes need no active bench assignment.
	inline constexpr Action Project(Stage State, bool Active, bool Unpaid, bool Stocked,
		float Points, float Goal, bool Paid, bool Discover, bool Reference)
	{
		if (State==Stage::Learned) return Action::Learned;
		if (State==Stage::Locked) return Action::Locked;
		if (Active) return Action::Active;
		if (Unpaid) return Stocked ? Action::Pay : Action::Missing;
		if (Points>=Goal)
		{
			if (Discover) return Action::Find;
			if (Reference) return Action::Study;
		}
		return Paid || Points>0 ? Action::Resume : Action::Start;
	}
	inline constexpr bool CanStart(Action A)
	{
		return A==Action::Start || A==Action::Pay || A==Action::Resume;
	}
	inline constexpr bool ResearchTab(int Tab, Stage State)
	{
		return Tab==3 || (Tab==0 && State==Stage::Open) || (Tab==1 && State==Stage::Locked)
			|| (Tab==2 && State==Stage::Learned);
	}
	inline constexpr bool BuildTab(int Tab, bool Unlocked, bool Supplied, bool Station, bool Cabin=false)
	{
		return Tab==0 || (Tab==1 && Unlocked && Supplied) || (Tab==2 && Station) || (Tab==3 && !Unlocked) || (Tab==4 && Cabin);
	}
	inline constexpr int BuildRank(bool Unlocked, bool Supplied)
	{
		return !Unlocked ? 2 : Supplied ? 0 : 1;
	}
	inline constexpr float Trust(float Value, float Target)
	{
		return Target>0 ? std::clamp(Value/Target,0.f,1.f) : 1.f;
	}
}
