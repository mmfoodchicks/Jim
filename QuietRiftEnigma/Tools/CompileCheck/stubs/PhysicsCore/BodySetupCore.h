#pragma once
#include "BodySetupEnums.h"
#include "UObject/Object.h"
class UBodySetupCore : public UObject
{
	UE_STUB_CLASS(UBodySetupCore, UObject)
	UBodySetupCore(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() FName BoneName; UPROPERTY() TEnumAsByte<enum EBodyCollisionResponse::Type> CollisionReponse; UPROPERTY() TEnumAsByte<enum ECollisionTraceFlag> CollisionTraceFlag; UPROPERTY() TEnumAsByte<EPhysicsType> PhysicsType;
	TEnumAsByte<enum ECollisionTraceFlag> GetCollisionTraceFlag() const;
};
