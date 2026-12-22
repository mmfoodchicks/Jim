#pragma once
#include "CoreMinimal.h"
struct FPrimitiveInstanceId { int32 Id = INDEX_NONE; bool IsValid() const; int32 GetAsIndex() const; bool operator==(const FPrimitiveInstanceId& Other) const; bool operator!=(const FPrimitiveInstanceId& Other) const; friend uint32 GetTypeHash(const FPrimitiveInstanceId& InstanceId); };
