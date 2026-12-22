#pragma once
#include "CoreMinimal.h"
template<class InEnumType>
class TEnumAsByte
{
	static_assert(TIsEnum<InEnumType>::Value && !TIsEnumClass<InEnumType>::Value, "TEnumAsByte is not intended for use with enum classes - please derive your enum class from uint8 instead.");
public:
	using EnumType = InEnumType;
	TEnumAsByte() = default; TEnumAsByte(const TEnumAsByte&) = default; TEnumAsByte(TEnumAsByte&&) = default; TEnumAsByte& operator=(TEnumAsByte&&) = default; TEnumAsByte& operator=(const TEnumAsByte&) = default;
	TEnumAsByte(EnumType InValue); explicit TEnumAsByte(int32 InValue); explicit TEnumAsByte(uint8 InValue);
	bool operator==(EnumType InValue) const; bool operator==(TEnumAsByte InValue) const; operator EnumType() const; EnumType GetValue() const; uint8 GetIntValue() const;
private:
	uint8 Value;
};
template<class T> uint32 GetTypeHash(const TEnumAsByte<T>& Enum); template<class T> FArchive& operator<<(FArchive& Ar, TEnumAsByte<T>& Value);
