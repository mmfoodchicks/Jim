#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
enum class EAttenuationDistanceModel : uint8 { Linear, Logarithmic, Inverse, LogReverse, NaturalSound, Custom };
enum class ENaturalSoundFalloffMode : uint8 { Continues, Silent, Hold };
namespace EAttenuationShape { enum Type : int { Sphere, Capsule, Box, Cone }; }
struct FBaseAttenuationSettings
{
	UE_STUB_STRUCT(FBaseAttenuationSettings)
	FBaseAttenuationSettings(); virtual ~FBaseAttenuationSettings();
	UPROPERTY() TEnumAsByte<enum EAttenuationShape::Type> AttenuationShape; UPROPERTY() FVector AttenuationShapeExtents; UPROPERTY() float ConeOffset; UPROPERTY() float ConeSphereFalloffDistance; UPROPERTY() float ConeSphereRadius;
	UPROPERTY() float dBAttenuationAtMax; UPROPERTY() EAttenuationDistanceModel DistanceAlgorithm; UPROPERTY() float FalloffDistance; UPROPERTY() ENaturalSoundFalloffMode FalloffMode;
	float AttenuationEval(float Distance, float Falloff, float DistanceScale) const; float AttenuationEvalBox(const FTransform& Origin, FVector Location, float DistanceScale) const;
	float AttenuationEvalCapsule(const FTransform& Origin, FVector Location, float DistanceScale) const; float AttenuationEvalCone(const FTransform& Origin, FVector Location, float DistanceScale) const;
	float Evaluate(const FTransform& Origin, FVector Location, float DistanceScale) const; float GetMaxDimension() const; float GetMaxFalloffDistance() const;
};
