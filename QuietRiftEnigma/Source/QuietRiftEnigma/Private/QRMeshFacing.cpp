// Copyright Quiet Rift: Enigma

#include "QRMeshFacing.h"
#include "QRLocomotion.h"
#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "UObject/ObjectKey.h"

// Named, not anonymous: unity builds merge this file with others.
namespace QRMeshFacingDetail
{
	TAutoConsoleVariable<int32> CVarQRDebugLocomotion(
		TEXT("qr.DebugLocomotion"), 0,
		TEXT("Draw velocity (green), actor forward (blue), mesh forward (yellow) and the playing clip over animals, villagers and raiders."),
		ECVF_Cheat);

	struct FFacing
	{
		bool bFound = false;
		float Yaw = 0.f;
		FVector LocalForward = FVector::ForwardVector; // mesh space
	};

	TMap<FObjectKey, FFacing>& Cache()
	{
		static TMap<FObjectKey, FFacing> Map;
		return Map;
	}

	bool NameHas(const FString& Lower, std::initializer_list<const TCHAR*> Words)
	{
		for (const TCHAR* W : Words)
			if (Lower.Contains(W)) return true;
		return false;
	}

	FFacing Measure(const USkeletalMesh* Mesh)
	{
		FFacing Out;
		const FReferenceSkeleton& Ref = Mesh->GetRefSkeleton();
		const int32 Num = Ref.GetNum();
		auto Pos = [&Ref](int32 I)
		{
			return FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, I).GetLocation();
		};
		auto Lower = [&Ref](int32 I) { return Ref.GetBoneName(I).ToString().ToLower(); };

		// 1. Toes ahead of the feet (bipeds, most quadrupeds). Both sides
		// summed so splayed feet cancel.
		FVector Toes = FVector::ZeroVector;
		int32 Pairs = 0;
		for (int32 I = 0; I < Num; ++I)
		{
			const FString Name = Lower(I);
			if (!NameHas(Name, {TEXT("ball"), TEXT("toe")}) || NameHas(Name, {TEXT("end"), TEXT("nub"), TEXT("tip")}))
				continue;
			const int32 Parent = Ref.GetParentIndex(I);
			if (Parent == INDEX_NONE || !NameHas(Lower(Parent), {TEXT("foot"), TEXT("ankle")})) continue;
			Toes += Pos(I) - Pos(Parent);
			++Pairs;
		}
		double Yaw = 0;
		if (Pairs > 0 && QRLocomotion::YawFromForward(Toes.X, Toes.Y, 1.0, Yaw))
		{
			Out.bFound = true;
			Out.Yaw = float(Yaw);
			Out.LocalForward = FVector(Toes.X, Toes.Y, 0).GetSafeNormal();
			UE_LOG(LogTemp, Log, TEXT("[QRFacing] %s: toes point (%.1f, %.1f) -> mesh yaw %.0f"),
				*Mesh->GetName(), Toes.X, Toes.Y, Out.Yaw);
			return Out;
		}

		// 2. Head ahead of the hips (quadrupeds, the Blender creatures).
		int32 Head = INDEX_NONE, Hips = INDEX_NONE;
		for (int32 I = 0; I < Num; ++I)
		{
			const FString Name = Lower(I);
			if (Head == INDEX_NONE && Name.Contains(TEXT("head")) && !NameHas(Name, {TEXT("end"), TEXT("nub"), TEXT("top")}))
				Head = I;
			if (Hips == INDEX_NONE && NameHas(Name, {TEXT("pelvis"), TEXT("hips"), TEXT("hip")}) &&
				!NameHas(Name, {TEXT("_l"), TEXT("_r"), TEXT("left"), TEXT("right")}))
				Hips = I;
		}
		if (Hips == INDEX_NONE && Num > 1) Hips = 0; // the root sits under the body
		if (Head != INDEX_NONE && Hips != INDEX_NONE && Head != Hips)
		{
			const FVector D = Pos(Head) - Pos(Hips);
			if (QRLocomotion::YawFromForward(D.X, D.Y, 5.0, Yaw))
			{
				Out.bFound = true;
				Out.Yaw = float(Yaw);
				Out.LocalForward = FVector(D.X, D.Y, 0).GetSafeNormal();
				UE_LOG(LogTemp, Log, TEXT("[QRFacing] %s: head ahead of hips (%.1f, %.1f) -> mesh yaw %.0f"),
					*Mesh->GetName(), D.X, D.Y, Out.Yaw);
				return Out;
			}
		}
		UE_LOG(LogTemp, Log, TEXT("[QRFacing] %s: no clear forward in the skeleton; keeping the default yaw"),
			*Mesh->GetName());
		return Out;
	}

	const FFacing& Lookup(const USkeletalMesh* Mesh)
	{
		const FObjectKey Key(Mesh);
		if (const FFacing* Hit = Cache().Find(Key)) return *Hit;
		return Cache().Add(Key, Measure(Mesh));
	}
}

namespace QRMeshFacing
{
	using namespace QRMeshFacingDetail;

	bool ForwardYaw(const USkeletalMesh* Mesh, float& OutYaw)
	{
		if (!Mesh) return false;
		const FFacing& F = Lookup(Mesh);
		if (F.bFound) OutYaw = F.Yaw;
		return F.bFound;
	}

	float Apply(USkeletalMeshComponent* Mesh, float Fallback)
	{
		if (!Mesh) return Fallback;
		float Yaw = Fallback;
		ForwardYaw(Mesh->GetSkeletalMeshAsset(), Yaw);
		FRotator Rot = Mesh->GetRelativeRotation();
		Rot.Yaw = Yaw;
		Rot.Pitch = 0.f;
		Rot.Roll = 0.f;
		Mesh->SetRelativeRotation(Rot);
		return Yaw;
	}

	bool DebugEnabled()
	{
		return CVarQRDebugLocomotion.GetValueOnGameThread() != 0;
	}

	void DrawDebug(const AActor* Actor, const USkeletalMeshComponent* Mesh,
		const FString& Clip, float Rate, const FString& State)
	{
#if ENABLE_DRAW_DEBUG
		if (!Actor || !DebugEnabled()) return;
		UWorld* World = Actor->GetWorld();
		if (!World) return;
		const FVector At = Actor->GetActorLocation() + FVector(0, 0, 60);
		const FVector Vel = Actor->GetVelocity() * FVector(1, 1, 0);
		const float Life = 0.2f;
		if (Vel.SizeSquared() > 1.f)
			DrawDebugDirectionalArrow(World, At, At + Vel.GetClampedToMaxSize(300.f), 30.f, FColor::Green, false, Life, 0, 3.f);
		DrawDebugDirectionalArrow(World, At + FVector(0, 0, 8), At + FVector(0, 0, 8) + Actor->GetActorForwardVector() * 150.f,
			25.f, FColor::Blue, false, Life, 0, 3.f);
		if (Mesh && Mesh->GetSkeletalMeshAsset())
		{
			const FFacing& F = Lookup(Mesh->GetSkeletalMeshAsset());
			const FVector MeshFwd = Mesh->GetComponentTransform().TransformVectorNoScale(F.LocalForward) * FVector(1, 1, 0);
			DrawDebugDirectionalArrow(World, At + FVector(0, 0, 16), At + FVector(0, 0, 16) + MeshFwd.GetSafeNormal() * 120.f,
				20.f, F.bFound ? FColor::Yellow : FColor::Red, false, Life, 0, 2.f);
		}
		DrawDebugString(World, At + FVector(0, 0, 60),
			FString::Printf(TEXT("%s  %s x%.2f  %.0f cm/s"), *State, *Clip, Rate, Vel.Size()),
			nullptr, FColor::White, Life, false, 1.f);
#endif
	}
}
