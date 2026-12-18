#pragma once

#include "CoreMinimal.h"

enum class EQRVeraTone : uint8;

// VERA's authored lines (QRVeraLines.cpp). Localization namespace "QRVera",
// key "<Line>.<Tone>". Lines never name a subject, count records or hint at
// anything the player hasn't found.
namespace QRVeraLines
{
	enum EEvent : int32
	{
		Preview = 0,         // speaks the StudyComplete line
		HealthCritical = 1,
		StudyComplete = 2,
		JournalOpen = 3,
	};

	FText LineText(int32 Event, EQRVeraTone Tone);
	FName EventId(int32 Event);
	FName LineId(int32 Event, EQRVeraTone Tone);
	FText ToneLabel(EQRVeraTone Tone);
}
