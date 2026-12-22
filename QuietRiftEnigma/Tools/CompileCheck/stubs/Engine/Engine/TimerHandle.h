#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
struct FTimerHandle
{
	UE_STUB_STRUCT(FTimerHandle)
	friend class FTimerManager; friend struct FTimerHeapOrder;
	FTimerHandle(); bool IsValid() const; void Invalidate(); bool operator==(const FTimerHandle& Other) const; bool operator!=(const FTimerHandle& Other) const; FString ToString() const; friend uint32 GetTypeHash(const FTimerHandle& InHandle);
private:
	static constexpr uint32 IndexBits = 24; static constexpr uint32 SerialNumberBits = 40; UPROPERTY() uint64 Handle; void SetIndexAndSerialNumber(int32 Index, uint64 SerialNumber); int32 GetIndex() const; uint64 GetSerialNumber() const;
};
