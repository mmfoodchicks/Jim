#pragma once
#include "CoreMinimal.h"
#include "Types/SlateVector2.h"
namespace UE::Slate
{
struct FDeprecateBox2D { FDeprecateBox2D(); FDeprecateBox2D(const FBox2f& InValue); operator FBox2f() const; operator FBox2D() const; bool operator==(const FBox2f& Other) const; bool operator==(const FBox2D& Other) const; private: FBox2f Data; };
FBox2f CastToBox2f(const FBox2D& InValue); const FBox2f& CastToBox2f(const FBox2f& InValue);
}
