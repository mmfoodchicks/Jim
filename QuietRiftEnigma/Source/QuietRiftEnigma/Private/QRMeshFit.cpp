#include "QRMeshFit.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Paths.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"

namespace QRMeshFit
{
	UStaticMeshComponent* Bar(AActor* Host, USceneComponent* Parent, UStaticMesh* Shape, const FVector& Middle,
		const FVector& Along, const FVector& Face, const FVector& LongWideThin)
	{
		if (!Host || !Shape) return nullptr;
		const FBox Box = Shape->GetBoundingBox();
		const FVector Dim = Box.GetSize();
		int32 Long = 0, Thin = 0;
		for (int32 I = 1; I < 3; ++I)
		{
			if (Dim[I] > Dim[Long]) Long = I;
			if (Dim[I] <= Dim[Thin]) Thin = I;
		}
		if (Thin == Long) Thin = (Long + 2) % 3;   // a cube: any order will do
		const int32 Wide = 3 - Long - Thin;
		FVector Image[3];
		Image[Long] = Along.GetSafeNormal();
		Image[Thin] = Face.GetSafeNormal();
		// The third axis follows from the other two, or the part would be mirrored.
		Image[Wide] = FVector::CrossProduct(Image[(Wide + 1) % 3], Image[(Wide + 2) % 3]);
		const FQuat Turn = FMatrix(Image[0], Image[1], Image[2], FVector::ZeroVector).ToQuat();
		FVector Scale;
		Scale[Long] = LongWideThin.X / FMath::Max(1.0, Dim[Long]);
		Scale[Wide] = LongWideThin.Y / FMath::Max(1.0, Dim[Wide]);
		Scale[Thin] = LongWideThin.Z / FMath::Max(1.0, Dim[Thin]);
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Host);
		Part->SetupAttachment(Parent ? Parent : Host->GetRootComponent());
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetStaticMesh(Shape);
		Part->SetRelativeTransform(FTransform(Turn, Middle - Turn.RotateVector(Box.GetCenter() * Scale), Scale));
		Part->RegisterComponent();
		return Part;
	}

	UStaticMesh* Mesh(const TCHAR* PackagePath)
	{
		const FString Package(PackagePath);
		return LoadObject<UStaticMesh>(nullptr, *(Package + TEXT(".") + FPaths::GetCleanFilename(Package)),
			nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	UStaticMesh* Cube() { return Mesh(TEXT("/Engine/BasicShapes/Cube")); }

	void Paint(UStaticMeshComponent* Part, const FLinearColor& Tone)
	{
		if (!Part) return;
		UMaterialInterface* Plain = LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		if (!Plain) return;
		UMaterialInstanceDynamic* Dye = UMaterialInstanceDynamic::Create(Plain, Part);
		if (!Dye) return;
		Dye->SetVectorParameterValue(TEXT("Color"), Tone);
		for (int32 I = 0; I < FMath::Max(1, Part->GetNumMaterials()); ++I) Part->SetMaterial(I, Dye);
	}

	UParticleSystemComponent* Emit(USceneComponent* On, const TCHAR* Name, const FVector& Where, const FRotator& Facing, double Size)
	{
		UParticleSystem* Kind = LoadObject<UParticleSystem>(nullptr, *FString::Printf(TEXT("/Game/Polar/Particles/%s.%s"), Name, Name),
			nullptr, LOAD_NoWarn | LOAD_Quiet);
		return Kind && On ? UGameplayStatics::SpawnEmitterAttached(Kind, On, NAME_None, Where, Facing, FVector(Size),
			EAttachLocation::KeepRelativeOffset, /*bAutoDestroy*/ false) : nullptr;
	}
}
