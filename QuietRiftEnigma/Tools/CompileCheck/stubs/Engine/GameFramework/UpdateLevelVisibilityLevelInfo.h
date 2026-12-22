#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
class ULevel; class UPackageMap;
struct FNetLevelVisibilityTransactionId { UE_STUB_STRUCT(FNetLevelVisibilityTransactionId) FNetLevelVisibilityTransactionId(); FNetLevelVisibilityTransactionId(uint32 LevelVisibilityTransactionIndex, bool bIsClientInstigator); uint32 GetTransactionIndex() const; bool IsValid() const; bool IsClientTransaction() const; void SetTransactionIndex(uint32 TransactionIndex); void SetIsClientInstigator(bool bValue); uint32 IncrementTransactionIndex(); bool operator==(const FNetLevelVisibilityTransactionId& Other) const; private: uint32 Data; };
struct FUpdateLevelVisibilityLevelInfo { UE_STUB_STRUCT(FUpdateLevelVisibilityLevelInfo) FUpdateLevelVisibilityLevelInfo(); FUpdateLevelVisibilityLevelInfo(const ULevel* const Level, const bool bInIsVisible, const bool bInTryMakeVisible = false); UPROPERTY() FName PackageName; UPROPERTY() FName FileName; UPROPERTY() FNetLevelVisibilityTransactionId VisibilityRequestId; UPROPERTY() uint32 bIsVisible:1; UPROPERTY() uint32 bTryMakeVisible:1; UPROPERTY() uint32 bSkipCloseOnError:1; };
