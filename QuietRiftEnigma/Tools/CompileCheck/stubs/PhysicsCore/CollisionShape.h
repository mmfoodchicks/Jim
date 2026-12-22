#pragma once
#include "CoreMinimal.h"
namespace ECollisionShape { enum Type { Line, Box, Sphere, Capsule }; }
struct FCollisionShape
{
	ECollisionShape::Type ShapeType;
	static float MinBoxExtent(); static float MinSphereRadius(); static float MinCapsuleRadius(); static float MinCapsuleAxisHalfHeight();
	union { struct { float HalfExtentX; float HalfExtentY; float HalfExtentZ; } Box; struct { float Radius; } Sphere; struct { float Radius; float HalfHeight; } Capsule; };
	FCollisionShape(); bool IsLine() const; bool IsBox() const; bool IsSphere() const; bool IsCapsule() const; void SetBox(const FVector3f& HalfExtent); void SetSphere(const float Radius); void SetCapsule(const float Radius, const float HalfHeight); void SetCapsule(const FVector3f& Extent); bool IsNearlyZero() const; FVector GetExtent() const; float GetCapsuleAxisHalfLength() const; FVector GetBox() const; const float GetSphereRadius() const; const float GetCapsuleRadius() const; const float GetCapsuleHalfHeight() const; FCollisionShape Inflate(const float Inflation) const; void SetShape(const ECollisionShape::Type InShapeType, const FVector& Extent); FString ToString() const;
	static struct FCollisionShape LineShape; static FCollisionShape MakeBox(const FVector& BoxHalfExtent); static FCollisionShape MakeBox(const FVector3f& BoxHalfExtent); static FCollisionShape MakeSphere(const float SphereRadius); static FCollisionShape MakeCapsule(const float CapsuleRadius, const float CapsuleHalfHeight); static FCollisionShape MakeCapsule(const FVector& Extent);
};
