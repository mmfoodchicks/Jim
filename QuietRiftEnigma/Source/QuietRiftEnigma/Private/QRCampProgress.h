#pragma once

#include "QRFirstNight.h"
#include "QRGameMode.h"

namespace QRFirstNight
{
	inline Progress Read(const AQRGameMode& GM)
	{
		return {GM.IsMissionComplete(TEXT("FIELD_FIRE")), GM.IsMissionComplete(TEXT("FIELD_MEAL")),
			GM.IsMissionComplete(TEXT("FIELD_WATER")), GM.IsMissionComplete(TEXT("FIELD_SHELTER")), GM.DayNumber>1};
	}
}
