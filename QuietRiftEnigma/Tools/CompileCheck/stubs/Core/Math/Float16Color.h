#pragma once
#include "CoreTypes.h"
#include "Math/Float16.h"
#include "Math/Color.h"
class FFloat16Color
{
public:
	FFloat16 R; FFloat16 G; FFloat16 B; FFloat16 A;
	FFloat16Color(); FFloat16Color(const FFloat16Color& Src); FFloat16Color(const FLinearColor& Src);
	FFloat16Color& operator=(const FFloat16Color& Src); bool operator==(const FFloat16Color& Src) const; FLinearColor GetFloats() const;
};
