#pragma once
#include "UObject/Object.h"
#include "UObject/UObjectGlobals.h"
class UPackage : public UObject { UE_STUB_CLASS(UPackage, UObject) UPackage(); void SetDirtyFlag(bool bIsDirty); bool IsDirty() const; void FullyLoad(); bool IsFullyLoaded() const; void SetPackageFlags(uint32 NewFlags); };
