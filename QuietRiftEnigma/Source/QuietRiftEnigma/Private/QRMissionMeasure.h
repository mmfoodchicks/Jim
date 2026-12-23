#pragma once
#include "CoreMinimal.h"
#include "QRDirectiveRules.h"

class AQRGameMode;
class AQRNPCColonist;

// One reading of the colony for a clause (QRDirectiveRules.h). The leaders'
// requests, the side quests and the tasks on the board all measure with it,
// so "enough wood" means the same thing to everybody who asks for it.
namespace QRMissionMeasure
{
	struct FColony
	{
		UWorld* World=nullptr;
		AQRGameMode* Game=nullptr;
		// Stores within 80 m of this count: the desk of the head who asks, or
		// the middle of the camp.
		FVector Office=FVector::ZeroVector;
		const AQRNPCColonist* Head=nullptr;   // null when nobody's desk asks
	};

	// -1 = this build cannot measure it, and what asked for it is then
	// neither offered nor kept up. Every name in QRDirective::Measures has
	// its branch here.
	int32 Read(const FColony& Colony,const QRDirective::Clause& Clause);

	// The part of Read that looks around the camp (QRMissionCamp.cpp).
	int32 ReadCamp(const FColony& Colony,const QRDirective::Clause& Clause);

	// The colony as the board sees it: measured from the middle of the camp.
	// False while there is no camp or no game to measure.
	bool FromCamp(const UObject* WorldContext,FColony& Out);

	// "A; B" and so on, parsed (Joiner " and " or " or ").
	QRDirective::List Parsed(const FString& Text,std::string_view Joiner,bool bWithMode);

	// Do all (or, with bAny, does one) of these clauses hold now? False when
	// one of them cannot be read.
	bool Holds(const FColony& Colony,const char* Clauses,bool bAny=false);
}
