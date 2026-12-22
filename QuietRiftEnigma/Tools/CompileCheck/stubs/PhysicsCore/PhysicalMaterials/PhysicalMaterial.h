#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "Chaos/ChaosEngineInterface.h"
#include "PhysicsSettingsEnums.h"
struct FPhysicsMaterialHandle; struct FChaosUserData;
struct FPhysicalMaterialStrength
{
	UE_STUB_STRUCT(FPhysicalMaterialStrength)
	FPhysicalMaterialStrength();
	UPROPERTY() float CompressionStrength; UPROPERTY() float ShearStrength; UPROPERTY() float TensileStrength;
};
struct FPhysicalMaterialDamageModifier { UE_STUB_STRUCT(FPhysicalMaterialDamageModifier) FPhysicalMaterialDamageModifier(); UPROPERTY() float DamageThresholdMultiplier; };
class UPhysicalMaterial : public UObject
{
	UE_STUB_CLASS(UPhysicalMaterial, UObject)
	UPhysicalMaterial(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); virtual ~UPhysicalMaterial();
	UPROPERTY() float BaseFrictionImpulse; UPROPERTY() bool bOverrideFrictionCombineMode; UPROPERTY() bool bOverrideRestitutionCombineMode; UPROPERTY() bool bShowExperimentalProperties;
	UPROPERTY() FPhysicalMaterialDamageModifier DamageModifier; UPROPERTY() FLinearColor DebugColor; UPROPERTY() float Density; UPROPERTY() float Friction; UPROPERTY() TEnumAsByte<EFrictionCombineMode::Type> FrictionCombineMode;
	UPROPERTY() float RaiseMassToPower; UPROPERTY() float Restitution; UPROPERTY() TEnumAsByte<EFrictionCombineMode::Type> RestitutionCombineMode; UPROPERTY() float SleepAngularVelocityThreshold;
	UPROPERTY() int32 SleepCounterThreshold; UPROPERTY() float SleepLinearVelocityThreshold; UPROPERTY() float SoftCollisionThickness; UPROPERTY() float StaticFriction; UPROPERTY() FPhysicalMaterialStrength Strength;
	UPROPERTY() TEnumAsByte<EPhysicalSurface> SurfaceType; UPROPERTY() UE_DEPRECATED(5.0, "DestructibleDamageThresholdScale_DEPRECATED") float DestructibleDamageThresholdScale_DEPRECATED;
	static EPhysicalSurface DetermineSurfaceType(UPhysicalMaterial const* PhysicalMaterial); static void RebuildPhysicalMaterials(); static void SetEngineDefaultDestructiblePhysMaterial(UPhysicalMaterial* Material);
	static void SetEngineDefaultPhysMaterial(UPhysicalMaterial* Material);
	FPhysicsMaterialHandle& GetPhysicsMaterial();
};
