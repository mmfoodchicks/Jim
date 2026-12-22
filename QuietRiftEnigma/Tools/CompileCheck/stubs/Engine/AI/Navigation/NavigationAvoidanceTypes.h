#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
// The engine keeps the group bits and Packed in one union.
struct FNavAvoidanceMask
{
	UE_STUB_STRUCT(FNavAvoidanceMask) FNavAvoidanceMask(); bool HasGroup(uint8 GroupID) const; void SetGroup(uint8 GroupID); void ClearGroup(uint8 GroupID); void ClearAll(); void SetFlagsDirectly(uint32 NewFlagset);
	UPROPERTY() uint32 bGroup0:1; UPROPERTY() uint32 bGroup1:1; UPROPERTY() uint32 bGroup2:1; UPROPERTY() uint32 bGroup3:1; UPROPERTY() uint32 bGroup4:1; UPROPERTY() uint32 bGroup5:1; UPROPERTY() uint32 bGroup6:1; UPROPERTY() uint32 bGroup7:1; UPROPERTY() uint32 bGroup8:1; UPROPERTY() uint32 bGroup9:1; UPROPERTY() uint32 bGroup10:1; UPROPERTY() uint32 bGroup11:1; UPROPERTY() uint32 bGroup12:1; UPROPERTY() uint32 bGroup13:1; UPROPERTY() uint32 bGroup14:1; UPROPERTY() uint32 bGroup15:1; UPROPERTY() uint32 bGroup16:1; UPROPERTY() uint32 bGroup17:1; UPROPERTY() uint32 bGroup18:1; UPROPERTY() uint32 bGroup19:1; UPROPERTY() uint32 bGroup20:1; UPROPERTY() uint32 bGroup21:1; UPROPERTY() uint32 bGroup22:1; UPROPERTY() uint32 bGroup23:1; UPROPERTY() uint32 bGroup24:1; UPROPERTY() uint32 bGroup25:1; UPROPERTY() uint32 bGroup26:1; UPROPERTY() uint32 bGroup27:1; UPROPERTY() uint32 bGroup28:1; UPROPERTY() uint32 bGroup29:1; UPROPERTY() uint32 bGroup30:1; UPROPERTY() uint32 bGroup31:1; int32 Packed;
};
