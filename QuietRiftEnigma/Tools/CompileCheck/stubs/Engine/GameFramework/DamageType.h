#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
class UDamageType : public UObject
{
	UE_STUB_CLASS(UDamageType, UObject) UDamageType(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() uint32 bCausedByWorld:1; UPROPERTY() uint32 bScaleMomentumByMass:1; UPROPERTY() uint32 bRadialDamageVelChange:1; UPROPERTY() float DamageImpulse; UPROPERTY() float DestructibleImpulse; UPROPERTY() float DestructibleDamageSpreadScale; UPROPERTY() float DamageFalloff;
};
