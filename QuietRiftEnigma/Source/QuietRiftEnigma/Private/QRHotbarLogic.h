#pragma once

// Hotbar selection and swap timing rules, free of engine types so
// Tools/Tests/hotbar.cpp can run them with g++. UQRHotbarComponent calls
// these; keep the two in step.
namespace QRHotbarLogic
{
	constexpr unsigned char PhaseNone  = 0;
	constexpr unsigned char PhaseLower = 1;
	constexpr unsigned char PhaseRaise = 2;

	// ResolveSelect result: ignore the press.
	constexpr int NoChange = -2;

	// True when swapping to Target (-1 = hands away) would leave the hand
	// as it is. InHand is the slot bound to the item in hand (-1 when the
	// hand is empty or holds an item that is not on the bar).
	inline bool KeepsHand(int Target, int InHand, bool bHandEmpty)
	{
		return Target >= 0 ? Target == InHand : bHandEmpty;
	}

	// What pressing Slot asks for: a slot index, -1 = put the hands away,
	// or NoChange.
	//  - Idle: the slot in hand (or an empty slot) puts the hands away;
	//    asking for what is already in hand changes nothing.
	//  - Lowering: a repeat of the target is ignored, the slot in hand
	//    cancels (the caller turns the item back up), anything else
	//    retargets. The hand changes once, at the midpoint.
	//  - Raising: a repeat of the slot coming up is ignored (a double tap
	//    does not put it straight away); anything else starts a new swap.
	inline int ResolveSelect(int Slot, bool bSlotHasItem, int InHand, bool bHandEmpty,
		unsigned char Phase, int SwapTarget)
	{
		if (Phase != PhaseNone && Slot == SwapTarget) return NoChange;
		int Target = bSlotHasItem ? Slot : -1;
		if (Phase == PhaseLower)
		{
			if (Slot == InHand && InHand >= 0) Target = InHand;
			return Target;
		}
		if (Slot == InHand && InHand >= 0) Target = -1;
		return KeepsHand(Target, InHand, bHandEmpty) ? NoChange : Target;
	}

	// Mouse wheel: the next / previous filled slot from From (-1 = from
	// the start / end), skipping empty ones. -1 when no other slot holds
	// anything.
	inline int StepFrom(int From, int Direction, const bool* Filled, int NumSlots)
	{
		const int Dir = Direction > 0 ? 1 : -1;
		for (int Step = 1; Step <= NumSlots; ++Step)
		{
			const int Idx = (From < 0)
				? (Dir > 0 ? Step - 1 : NumSlots - Step)
				: ((From + Dir * Step) % NumSlots + NumSlots) % NumSlots;
			if (Idx == From) break;
			if (Filled[Idx]) return Idx;
		}
		return -1;
	}

	// 0 = held up, 1 = lowered out of view. Alpha0 is where the phase
	// started, T the seconds since, so a turnaround is continuous.
	inline float LowerAlpha(unsigned char VisPhase, float Alpha0, float T, float LowerSeconds, float RaiseSeconds)
	{
		auto Clamp01 = [](float X) { return X < 0.f ? 0.f : (X > 1.f ? 1.f : X); };
		const float Lo = LowerSeconds > 0.05f ? LowerSeconds : 0.05f;
		const float Ra = RaiseSeconds > 0.05f ? RaiseSeconds : 0.05f;
		if (VisPhase == PhaseLower) return Clamp01(Alpha0 + T / Lo);
		if (VisPhase == PhaseRaise) return Clamp01(Alpha0 - T / Ra);
		return 0.f;
	}

	// The whole swap as 0..1 for a draw indicator: lowering is the first
	// half, raising the second. -1 when no swap is showing (at rest, or
	// once the raise has finished).
	inline float SwapProgress(unsigned char VisPhase, float Alpha)
	{
		const float A = Alpha < 0.f ? 0.f : (Alpha > 1.f ? 1.f : Alpha);
		if (VisPhase == PhaseLower) return 0.5f * A;
		if (VisPhase == PhaseRaise && A > 0.f) return 1.f - 0.5f * A;
		return -1.f;
	}

	// Seconds of lowering left when a swap starts at Alpha (0 from rest,
	// part-way when it turns around mid-raise).
	inline float LowerTimeFrom(float Alpha, float LowerSeconds)
	{
		const float A = Alpha < 0.f ? 0.f : (Alpha > 1.f ? 1.f : Alpha);
		const float T = (1.f - A) * LowerSeconds;
		return T > 0.02f ? T : 0.02f;
	}

	// Seconds of raising left from Alpha (the full raise from the
	// midpoint, less when a cancel turns it around part-way down).
	inline float RaiseTimeFrom(float Alpha, float RaiseSeconds)
	{
		const float A = Alpha < 0.f ? 0.f : (Alpha > 1.f ? 1.f : Alpha);
		const float T = A * RaiseSeconds;
		return T > 0.02f ? T : 0.02f;
	}
}
