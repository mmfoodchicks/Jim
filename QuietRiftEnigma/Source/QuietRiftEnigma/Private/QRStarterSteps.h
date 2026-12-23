#pragma once
#include "QRGameMode.h"
#include "QRCampProgress.h"

// The first steps of a new camp as one byte. The game mode, which knows them,
// is on the host only; the byte goes out with the colony board so that a
// guest's tracker shows the same step.
namespace QRStarterSteps
{
	enum : uint8 { Open = 1, Pick = 2, Log = 4, Fire = 8, Meal = 16, Water = 32, Shelter = 64, Dawn = 128 };

	inline uint8 Of(const AQRGameMode& GM)
	{
		if (!GM.HasStarterObjectives()) return 0;
		const QRFirstNight::Progress Night = QRFirstNight::Read(GM);
		return uint8(Open | (GM.IsMissionComplete(TEXT("FIELD_STONE_PICK")) ? Pick : 0)
			| (GM.IsMissionComplete(TEXT("FIELD_FIRST_LOG")) ? Log : 0) | (Night.Fire ? Fire : 0) | (Night.Meal ? Meal : 0)
			| (Night.Water ? Water : 0) | (Night.Shelter ? Shelter : 0) | (Night.Dawn ? Dawn : 0));
	}
	inline QRFirstNight::Progress Night(uint8 Steps)
	{
		return {(Steps & Fire) != 0, (Steps & Meal) != 0, (Steps & Water) != 0, (Steps & Shelter) != 0, (Steps & Dawn) != 0};
	}
}
