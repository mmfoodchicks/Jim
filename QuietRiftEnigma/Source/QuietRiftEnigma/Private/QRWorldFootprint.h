#pragma once

// The generated footprint belongs to the save. Only a fresh dev session
// on the known 8 km plate opts in. Never infer a saved size from today's map.
namespace QRWorldFootprint
{
	constexpr float DevKm = 8.0f;
	constexpr int FirstFittedVersion = 3;

	inline float SizeKm(float Requested, int Version, bool bFreshDevPlate, bool bRestoring = true)
	{
		if (Version >= FirstFittedVersion && (bFreshDevPlate || (bRestoring && Requested == DevKm))) return DevKm;
		return Requested < 16.f ? 16.f : (Requested > 256.f ? 256.f : Requested);
	}

	inline float CellMeters(float Requested, float Km)
	{
		// A coarse 1 km cell can leave the entire surface annulus empty.
		const float MaxCell = Km == DevKm ? 128.f : 1024.f;
		return Requested < 32.f ? 32.f : (Requested > MaxCell ? MaxCell : Requested);
	}

	// v3 covers the 384 m half-width crash terrain's diagonal plus the wreck footprint and
	// its surrounding loot. Older versions must use the original draw order.
	inline float WreckKeepoutCm(int Version)
	{
		return Version >= FirstFittedVersion ? 58000.f : 30000.f;
	}

	// Leave the old stream untouched even when its sampling fails.
	template<typename Draw, typename Accept>
	bool PlaceWreck(int Version, int Count, Draw RandomIndex, Accept TryCell)
	{
		if (Count <= 0) return false;
		for (int Attempt = 0; Attempt < 400; ++Attempt)
			if (TryCell(RandomIndex())) return true;
		if (Version >= FirstFittedVersion)
			for (int Index = 0; Index < Count; ++Index)
				if (TryCell(Index)) return true;
		return false;
	}
}
