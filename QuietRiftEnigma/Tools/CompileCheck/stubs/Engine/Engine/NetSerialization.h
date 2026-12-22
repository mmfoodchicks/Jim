#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Class.h"
#include "UObject/CoreNet.h"
#include "Net/Serialization/FastArraySerializer.h"
class UPackageMap;
struct FVector_NetQuantize : public FVector { UE_STUB_STRUCT(FVector_NetQuantize) FVector_NetQuantize(); explicit FVector_NetQuantize(EForceInit E); FVector_NetQuantize(double InX, double InY, double InZ); FVector_NetQuantize(const FVector& InVec); bool NetSerialize(FArchive& Ar, class UPackageMap* Map, bool& bOutSuccess); };
struct FVector_NetQuantize10 : public FVector { UE_STUB_STRUCT(FVector_NetQuantize10) FVector_NetQuantize10(); explicit FVector_NetQuantize10(EForceInit E); FVector_NetQuantize10(double InX, double InY, double InZ); FVector_NetQuantize10(const FVector& InVec); bool NetSerialize(FArchive& Ar, class UPackageMap* Map, bool& bOutSuccess); };
struct FVector_NetQuantize100 : public FVector { UE_STUB_STRUCT(FVector_NetQuantize100) FVector_NetQuantize100(); explicit FVector_NetQuantize100(EForceInit E); FVector_NetQuantize100(double InX, double InY, double InZ); FVector_NetQuantize100(const FVector& InVec); bool NetSerialize(FArchive& Ar, class UPackageMap* Map, bool& bOutSuccess); };
struct FVector_NetQuantizeNormal : public FVector { UE_STUB_STRUCT(FVector_NetQuantizeNormal) FVector_NetQuantizeNormal(); explicit FVector_NetQuantizeNormal(EForceInit E); FVector_NetQuantizeNormal(double InX, double InY, double InZ); FVector_NetQuantizeNormal(const FVector& InVec); bool NetSerialize(FArchive& Ar, class UPackageMap* Map, bool& bOutSuccess); };
template<int32 ScaleFactor, int32 MaxBitsPerComponent> bool WritePackedVector(FVector Value, FArchive& Ar); template<int32 ScaleFactor, int32 MaxBitsPerComponent> bool ReadPackedVector(FVector& Value, FArchive& Ar);
