#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
namespace EMeshFeatureImportance { enum Type : int { Off, Lowest, Low, Normal, High, Highest }; }
enum class EStaticMeshReductionTerimationCriterion : uint8 { Triangles, Vertices, Any };
struct FMeshReductionSettings
{
	UE_STUB_STRUCT(FMeshReductionSettings)
	FMeshReductionSettings(); bool operator==(const FMeshReductionSettings& Other) const; bool operator!=(const FMeshReductionSettings& Other) const;
	UPROPERTY() int32 BaseLODModel; UPROPERTY() uint8 bCullOccluded:1; UPROPERTY() uint8 bGenerateUniqueLightmapUVs:1; UPROPERTY() uint8 bKeepSymmetry:1; UPROPERTY() uint8 bRecalculateNormals:1; UPROPERTY() uint8 bVisibilityAided:1;
	UPROPERTY() float HardAngleThreshold; UPROPERTY() float MaxDeviation; UPROPERTY() uint32 MaxNumOfTriangles; UPROPERTY() uint32 MaxNumOfVerts; UPROPERTY() float PercentTriangles; UPROPERTY() float PercentVertices;
	UPROPERTY() float PixelError; UPROPERTY() TEnumAsByte<EMeshFeatureImportance::Type> ShadingImportance; UPROPERTY() TEnumAsByte<EMeshFeatureImportance::Type> SilhouetteImportance;
	UPROPERTY() EStaticMeshReductionTerimationCriterion TerminationCriterion; UPROPERTY() TEnumAsByte<EMeshFeatureImportance::Type> TextureImportance; UPROPERTY() TEnumAsByte<EMeshFeatureImportance::Type> VertexColorImportance;
	UPROPERTY() TEnumAsByte<EMeshFeatureImportance::Type> VisibilityAggressiveness; UPROPERTY() float WeldingThreshold;
};
