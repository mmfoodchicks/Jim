#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "Templates/SubclassOf.h"
class AActor; struct FNavAgentProperties;
class UNavAreaBase : public UObject
{
	UE_STUB_CLASS(UNavAreaBase, UObject)
	UNavAreaBase(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	virtual bool IsLowArea() const; virtual bool IsMetaArea() const; static TSubclassOf<UNavAreaBase> PickAreaClassForAgent(TSubclassOf<UNavAreaBase> AreaClass, const AActor& Actor, const FNavAgentProperties& NavAgent);
protected:
	virtual TSubclassOf<UNavAreaBase> PickAreaClassForAgent(const AActor& Actor, const FNavAgentProperties& NavAgent) const;
};
