#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Interface.h"
class URVOAvoidanceInterface : public UInterface { UE_STUB_CLASS(URVOAvoidanceInterface, UInterface) URVOAvoidanceInterface(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); };
class IRVOAvoidanceInterface
{
	UE_STUB_INTERFACE(RVOAvoidanceInterface)
	virtual void SetRVOAvoidanceUID(int32 UID); virtual int32 GetRVOAvoidanceUID(); virtual void SetRVOAvoidanceWeight(float Weight); virtual float GetRVOAvoidanceWeight(); virtual FVector GetRVOAvoidanceOrigin(); virtual float GetRVOAvoidanceRadius(); virtual float GetRVOAvoidanceHeight(); virtual float GetRVOAvoidanceConsiderationRadius(); virtual FVector GetVelocityForRVOConsideration(); virtual void SetAvoidanceGroupMask(int32 GroupFlags); virtual int32 GetAvoidanceGroupMask(); virtual void SetGroupsToAvoidMask(int32 GroupFlags); virtual int32 GetGroupsToAvoidMask(); virtual void SetGroupsToIgnoreMask(int32 GroupFlags); virtual int32 GetGroupsToIgnoreMask();
};
