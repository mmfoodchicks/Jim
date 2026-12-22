#pragma once
#include "CoreMinimal.h"
class UBlackboardData;
namespace FBlackboard
{
	struct FKey { constexpr FKey() = default; constexpr FKey(uint8 InKey) : Key(InKey) {} constexpr FKey(int32 InKey) : Key(static_cast<uint16>(InKey)) {} constexpr operator int32() const { return Key; } constexpr operator bool() const = delete; private: friend UBlackboardData; uint16 Key = static_cast<uint16>(-1); };
	inline constexpr FKey InvalidKey;
}
