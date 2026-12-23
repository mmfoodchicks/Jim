#pragma once
#include "CoreTypes.h"
class FFloat16
{
public:
	uint16 Encoded;
	FFloat16(); FFloat16(const FFloat16& FP16Value); FFloat16(float FP32Value);
	FFloat16& operator=(float FP32Value); FFloat16& operator=(const FFloat16& FP16Value); operator float() const;
	void Set(float FP32Value); float GetFloat() const; bool IsNegative() const;
};
