#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Components/MeshComponent.h"
#include "Interfaces/Interface_CollisionDataProvider.h"
#include "PhysicsEngine/ConvexElem.h"
class FPrimitiveSceneProxy; class UBodySetup; class UProceduralMeshComponent;
struct FProcMeshTangent
{
	UE_STUB_STRUCT(FProcMeshTangent)
	FProcMeshTangent(); FProcMeshTangent(float X, float Y, float Z); FProcMeshTangent(FVector InTangentX, bool bInFlipTangentY);
	UPROPERTY() FVector TangentX; UPROPERTY() bool bFlipTangentY;
};
struct FProcMeshVertex
{
	UE_STUB_STRUCT(FProcMeshVertex)
	FProcMeshVertex();
	UPROPERTY() FVector Position; UPROPERTY() FVector Normal; UPROPERTY() FProcMeshTangent Tangent; UPROPERTY() FColor Color; UPROPERTY() FVector2D UV0; UPROPERTY() FVector2D UV1; UPROPERTY() FVector2D UV2; UPROPERTY() FVector2D UV3;
};
struct FProcMeshSection
{
	UE_STUB_STRUCT(FProcMeshSection)
	FProcMeshSection(); void Reset();
	UPROPERTY() TArray<FProcMeshVertex> ProcVertexBuffer; UPROPERTY() TArray<uint32> ProcIndexBuffer; UPROPERTY() FBox SectionLocalBox; UPROPERTY() bool bEnableCollision; UPROPERTY() bool bSectionVisible;
};
class UProceduralMeshComponent : public UMeshComponent, public IInterface_CollisionDataProvider
{
	UE_STUB_CLASS(UProceduralMeshComponent, UMeshComponent)
	UProceduralMeshComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() bool bUseAsyncCooking; UPROPERTY() bool bUseComplexAsSimpleCollision; UPROPERTY() TObjectPtr<class UBodySetup> ProcMeshBodySetup;
	UFUNCTION() void AddCollisionConvexMesh(TArray<FVector> ConvexVerts); UFUNCTION() void ClearAllMeshSections(); UFUNCTION() void ClearCollisionConvexMeshes(); UFUNCTION() void ClearMeshSection(int32 SectionIndex);
	virtual bool ContainsPhysicsTriMeshData(bool InUseAllTriData) const;
	void CreateMeshSection(int32 SectionIndex, const TArray<FVector>& Vertices, const TArray<int32>& Triangles, const TArray<FVector>& Normals, const TArray<FVector2D>& UV0, const TArray<FVector2D>& UV1, const TArray<FVector2D>& UV2, const TArray<FVector2D>& UV3, const TArray<FColor>& VertexColors, const TArray<FProcMeshTangent>& Tangents, bool bCreateCollision);
	UFUNCTION() void CreateMeshSection(int32 SectionIndex, const TArray<FVector>& Vertices, const TArray<int32>& Triangles, const TArray<FVector>& Normals, const TArray<FVector2D>& UV0, const TArray<FColor>& VertexColors, const TArray<FProcMeshTangent>& Tangents, bool bCreateCollision);
	void CreateMeshSection_LinearColor(int32 SectionIndex, const TArray<FVector>& Vertices, const TArray<int32>& Triangles, const TArray<FVector>& Normals, const TArray<FVector2D>& UV0, const TArray<FLinearColor>& VertexColors, const TArray<FProcMeshTangent>& Tangents, bool bCreateCollision, bool bSRGBConversion = false);
	UFUNCTION() int32 GetNumSections() const; virtual bool GetPhysicsTriMeshData(FTriMeshCollisionData* CollisionData, bool InUseAllTriData); FProcMeshSection* GetProcMeshSection(int32 SectionIndex);
	virtual bool GetTriMeshSizeEstimates(FTriMeshCollisionDataEstimates& OutTriMeshEstimates, bool bInUseAllTriData) const; UFUNCTION() bool IsMeshSectionVisible(int32 SectionIndex) const;
	void SetCollisionConvexMeshes(const TArray<TArray<FVector>>& ConvexMeshes); UFUNCTION() void SetMeshSectionVisible(int32 SectionIndex, bool bNewVisibility);
	void SetProcMeshSection(int32 SectionIndex, const FProcMeshSection& Section);
	UFUNCTION() void UpdateMeshSection(int32 SectionIndex, const TArray<FVector>& Vertices, const TArray<FVector>& Normals, const TArray<FVector2D>& UV0, const TArray<FColor>& VertexColors, const TArray<FProcMeshTangent>& Tangents);
	void UpdateMeshSection(int32 SectionIndex, const TArray<FVector>& Vertices, const TArray<FVector>& Normals, const TArray<FVector2D>& UV0, const TArray<FVector2D>& UV1, const TArray<FVector2D>& UV2, const TArray<FVector2D>& UV3, const TArray<FColor>& VertexColors, const TArray<FProcMeshTangent>& Tangents);
	void UpdateMeshSection_LinearColor(int32 SectionIndex, const TArray<FVector>& Vertices, const TArray<FVector>& Normals, const TArray<FVector2D>& UV0, const TArray<FLinearColor>& VertexColors, const TArray<FProcMeshTangent>& Tangents, bool bSRGBConversion = true);
	virtual bool WantsNegXTriMesh(); virtual FPrimitiveSceneProxy* CreateSceneProxy(); virtual UBodySetup* GetBodySetup(); virtual UMaterialInterface* GetMaterialFromCollisionFaceIndex(int32 FaceIndex, int32& SectionIndex) const;
	virtual int32 GetNumMaterials() const; virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const;
private:
	UPROPERTY() TArray<FProcMeshSection> ProcMeshSections; UPROPERTY() TArray<FKConvexElem> CollisionConvexElems; UPROPERTY() FBoxSphereBounds LocalBounds; UPROPERTY() TArray<TObjectPtr<UBodySetup>> AsyncBodySetupQueue;
};
