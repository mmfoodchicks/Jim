#pragma once

#include "CoreMinimal.h"
#include <string>

// Between the map's plain C++ rules and the engine's strings.
namespace QRMapText
{
	inline FString Words(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); }
	inline std::string Narrow(const FString& S)
	{
		const FTCHARToUTF8 Text(*S);
		return std::string(Text.Get(),Text.Length());
	}
}
