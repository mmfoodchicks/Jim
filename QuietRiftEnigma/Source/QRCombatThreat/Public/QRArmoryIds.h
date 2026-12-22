#pragma once

#include "CoreMinimal.h"
#include <string>

// An item id as the engine-free rules read it (QRArmoryRules.h): upper
// case, plain chars. Converts to std::string_view on its own.
inline std::string QRRuleId(FName Id)
{
	return std::string(TCHAR_TO_ANSI(*Id.ToString().ToUpper()));
}
