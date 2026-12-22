// UQRMountHusbandryComponent, the part that shows gear on the animal's body.
// Boxes and beams for now: gear cut for the three bodies is on the art list.
#include "QRMountHusbandryComponent.h"
#include "QRMeshFit.h"
#include "QRWildlifeBase.h"
#include "AnimationRuntime.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "ReferenceSkeleton.h"

namespace QRDress
{
	// Measured on the bodies in Content/Meshes/wildlife_rigged, in metres:
	// x forward from the root, z up from the ground.
	struct FBuild
	{
		double Height;                                    // the whole body, as BodyHeightMeters counts it
		double BackX, BackTop, Belly, Half;               // the trunk
		double NeckX, NeckTop, NeckLow, NeckHalf;         // where a collar lies
		double HeadX, Nose, HeadTop, HeadLow, HeadHalf;
		double PadLong, PadWide, PadAhead;                // a foot, and how far it reaches past its joint
	};
	static const FBuild Courser{1.97, -0.15, 1.66, 0.98, 0.35, 0.66, 1.76, 1.08, 0.27, 0.92, 1.41, 1.96, 1.49, 0.21, 0.17, 0.12, 0.04};
	static const FBuild Tetherback{2.22, -0.30, 1.87, 0.81, 0.55, 0.88, 2.02, 1.05, 0.40, 1.20, 1.91, 2.20, 1.66, 0.26, 0.23, 0.17, 0.04};
	static const FBuild Dray{3.48, -0.35, 2.95, 1.30, 0.88, 1.30, 3.20, 1.75, 0.62, 1.82, 2.94, 3.45, 2.60, 0.41, 0.34, 0.28, 0.07};

	static const FBuild* Of(int32 Beast)
	{
		return Beast == QRPen::Courser ? &Courser : Beast == QRPen::Tetherback ? &Tetherback :
			Beast == QRPen::Dray ? &Dray : nullptr;
	}

	static const FLinearColor Leather(0.090f, 0.042f, 0.020f), Felt(0.085f, 0.100f, 0.075f), Mint(0.150f, 0.260f, 0.190f),
		Iron(0.110f, 0.110f, 0.120f), Rubber(0.018f, 0.018f, 0.020f);

	struct FFitting
	{
		AQRWildlifeBase& Animal;
		TArray<TObjectPtr<UStaticMeshComponent>>& Parts;
		double Cm;       // of the body as it stands here, for one metre in the tables
		double Ground;   // the feet, from the capsule's middle

		// Set where it belongs on the standing body, it then goes along with that bone.
		void Put(UStaticMesh* Shape, const FName Bone, const FVector& At, const FVector& Along, const FVector& Face,
			const FVector& LongWideThin, const FLinearColor* Tone) const
		{
			UStaticMeshComponent* Part = QRMeshFit::Bar(&Animal, nullptr, Shape,
				At * Cm + FVector(0.0, 0.0, Ground), Along, Face, LongWideThin * Cm);
			if (!Part) return;
			if (Tone) QRMeshFit::Paint(Part, *Tone);
			Parts.Add(Part);
			USkeletalMeshComponent* Body = Animal.GetMesh();
			const USkeletalMesh* Skin = Body ? Body->GetSkeletalMeshAsset() : nullptr;
			const int32 Joint = Skin ? Skin->GetRefSkeleton().FindBoneIndex(Bone) : INDEX_NONE;
			if (Joint == INDEX_NONE) return;
			const FTransform OnBody = Part->GetRelativeTransform().GetRelativeTransform(Body->GetRelativeTransform());
			const FTransform Rest = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skin->GetRefSkeleton(), Joint);
			Part->AttachToComponent(Body, FAttachmentTransformRules::KeepRelativeTransform, Bone);
			Part->SetRelativeTransform(OnBody.GetRelativeTransform(Rest));
		}

		// Round the body at X, from one angle to the other: 0 is the top, 180 the belly.
		void Hoop(const FName Bone, double X, double Top, double Low, double Half, double From, double To,
			double Wide, double Thick, const FLinearColor& Tone) const
		{
			const double Tall = (Top - Low) * 0.5;
			const FVector Heart(X, 0.0, Low + Tall);
			const int32 Steps = FMath::Max(2, FMath::CeilToInt32((To - From) / 26.0));
			const double Turn = FMath::DegreesToRadians((To - From) / Steps);
			const auto On = [&](double A) { return FVector(0.0, Half * FMath::Sin(A), Tall * FMath::Cos(A)); };
			for (int32 I = 0; I < Steps; ++I)
			{
				const double A = FMath::DegreesToRadians(From) + Turn * (I + 0.5);
				const FVector Out = FVector(0.0, FMath::Sin(A) / Half, FMath::Cos(A) / Tall).GetSafeNormal();
				const double Long = (On(A + Turn * 0.5) - On(A - Turn * 0.5)).Size() + Thick;
				Put(QRMeshFit::Cube(), Bone, Heart + On(A) + Out * Thick * 0.5, FVector(0.0, Out.Z, -Out.Y), Out,
					FVector(Long, Wide, Thick), &Tone);
			}
		}

		// Along the trunk at that angle.
		void Rail(const FName Bone, const FBuild& B, double Angle, double From, double To, double Wide, double Thick,
			UStaticMesh* Shape, const FLinearColor* Tone) const
		{
			const double Tall = (B.BackTop - B.Belly) * 0.5, A = FMath::DegreesToRadians(Angle);
			const FVector Out = FVector(0.0, FMath::Sin(A) / B.Half, FMath::Cos(A) / Tall).GetSafeNormal();
			Put(Shape, Bone, FVector((From + To) * 0.5, B.Half * FMath::Sin(A), B.Belly + Tall + Tall * FMath::Cos(A)) + Out * Thick * 1.4,
				FVector::ForwardVector, Out, FVector(FMath::Abs(To - From), Wide, Thick), Tone);
		}
	};

	static void Wear(const FFitting& Fit, const FBuild& B, QRPen::EGear What)
	{
		using QRPen::EGear;
		static const FName Trunk(TEXT("spine_01")), Neck(TEXT("neck")), Head(TEXT("head"));
		const double Size = B.Half / Courser.Half;      // a Dray's straps are wider too
		const double Muzzle = B.Nose - (B.Nose - B.HeadX) * 0.30;
		const double Jowl = B.HeadHalf * 0.86;
		switch (What)
		{
		case EGear::Saddle:
			Fit.Hoop(Trunk, B.BackX, B.BackTop, B.Belly, B.Half, -72.0, 72.0, 0.62 * Size, 0.025, Felt);
			Fit.Hoop(Trunk, B.BackX, B.BackTop + 0.025, B.Belly, B.Half + 0.025, -46.0, 46.0, 0.46 * Size, 0.035, Leather);
			Fit.Hoop(Trunk, B.BackX + 0.20 * Size, B.BackTop + 0.05, B.Belly, B.Half + 0.03, -26.0, 26.0, 0.07 * Size, 0.09, Leather);
			Fit.Hoop(Trunk, B.BackX - 0.20 * Size, B.BackTop + 0.05, B.Belly, B.Half + 0.03, -34.0, 34.0, 0.07 * Size, 0.11, Leather);
			Fit.Hoop(Trunk, B.BackX, B.BackTop, B.Belly, B.Half, 72.0, 288.0, 0.07 * Size, 0.02, Leather);
			break;
		case EGear::PackFrame:
		{
			UStaticMesh* Wood = QRMeshFit::Mesh(TEXT("/Game/WoodenProps/StaticMeshes/SingleParts/Beam1"));
			const FLinearColor* Bare = Wood ? nullptr : &Leather;
			if (!Wood) Wood = QRMeshFit::Cube();
			const double Reach = 0.48 * Size;
			for (const double Angle : { -72.0, -28.0, 28.0, 72.0 })
				Fit.Rail(Trunk, B, Angle, B.BackX - Reach, B.BackX + Reach, 0.07 * Size, 0.05 * Size, Wood, Bare);
			for (const double X : { B.BackX - Reach * 0.75, B.BackX + Reach * 0.75 })
				Fit.Hoop(Trunk, X, B.BackTop, B.Belly, B.Half, -180.0, 180.0, 0.06 * Size, 0.02, Leather);
			break;
		}
		case EGear::Harness:
			Fit.Hoop(Neck, B.NeckX, B.NeckTop, B.NeckLow, B.NeckHalf, -180.0, 180.0, 0.10 * Size, 0.05 * Size, Leather);
			Fit.Hoop(Trunk, B.BackX, B.BackTop, B.Belly, B.Half, -180.0, 180.0, 0.08 * Size, 0.02, Leather);
			for (const double Angle : { -88.0, 88.0 })
				Fit.Rail(Trunk, B, Angle, B.BackX - 0.55 * Size, B.NeckX - 0.10, 0.07 * Size, 0.02, QRMeshFit::Cube(), &Leather);
			break;
		case EGear::Reins:
			Fit.Hoop(Head, Muzzle, B.HeadTop - 0.02, B.HeadLow, Jowl, -180.0, 180.0, 0.035 * Size, 0.015, Leather);
			Fit.Hoop(Head, B.HeadX + 0.06 * Size, B.HeadTop, B.HeadLow, B.HeadHalf, -180.0, 180.0, 0.035 * Size, 0.015, Leather);
			for (const double Flank : { -1.0, 1.0 })
				Fit.Put(QRMeshFit::Cube(), Head, FVector((Muzzle + B.HeadX + 0.06 * Size) * 0.5, Flank * (B.HeadHalf + 0.01), (B.HeadTop + B.HeadLow) * 0.5),
					FVector::ForwardVector, FVector(0.0, Flank, 0.0), FVector(Muzzle - B.HeadX, 0.035 * Size, 0.015), &Leather);
			break;
		case EGear::CalmBand:
			Fit.Hoop(Head, Muzzle, B.HeadTop - 0.02, B.HeadLow, Jowl, -180.0, 180.0, 0.13 * Size, 0.02, Mint);
			break;
		case EGear::Respirator:
			Fit.Hoop(Head, B.Nose - 0.11 * Size, B.HeadTop - 0.03, B.HeadLow - 0.01, Jowl, -180.0, 180.0, 0.24 * Size, 0.03, Rubber);
			for (const double Flank : { -1.0, 1.0 })
				Fit.Put(QRMeshFit::Mesh(TEXT("/Engine/BasicShapes/Cylinder")), Head,
					FVector(B.Nose - 0.12 * Size, Flank * (Jowl + 0.07 * Size), B.HeadLow + 0.10 * Size), FVector::ForwardVector,
					FVector(0.0, Flank, 0.0), FVector(0.13, 0.13, 0.12) * Size, &Iron);
			break;
		case EGear::Barding:
			for (const double Step : { -1.0, 0.0, 1.0 })
				Fit.Hoop(Trunk, B.BackX + Step * 0.36 * Size, B.BackTop, B.Belly, B.Half, -96.0, 96.0, 0.34 * Size, 0.035,
					Step == 0.0 ? Iron : Leather);
			break;
		case EGear::HoofPads:
		{
			const USkeletalMeshComponent* Body = Fit.Animal.GetMesh();
			const USkeletalMesh* Skin = Body ? Body->GetSkeletalMeshAsset() : nullptr;
			if (!Skin) break;
			for (int32 Leg = 0; Leg < 8; ++Leg)
			{
				const FName Foot(*FString::Printf(TEXT("leg_%02d_c"), Leg));
				const int32 Joint = Skin->GetRefSkeleton().FindBoneIndex(Foot);
				if (Joint == INDEX_NONE) break;
				// The joint in the animal's space, back in metres.
				const FVector At = (FAnimationRuntime::GetComponentSpaceTransformRefPose(Skin->GetRefSkeleton(), Joint)
					* Body->GetRelativeTransform()).GetLocation() / Fit.Cm;
				Fit.Put(QRMeshFit::Cube(), Foot, FVector(At.X + B.PadAhead, At.Y, 0.035 * Size), FVector::ForwardVector,
					FVector::UpVector, FVector(B.PadLong, B.PadWide, 0.07 * Size), &Rubber);
			}
			break;
		}
		default: break;
		}
	}
}

void UQRMountHusbandryComponent::ShowGear()
{
	for (UStaticMeshComponent* Part : GearParts)
		if (Part) Part->DestroyComponent();
	GearParts.Reset();
	AQRWildlifeBase* Animal = Self();
	const QRDress::FBuild* Build = QRDress::Of(Beast());
	if (!Animal || !Build || GetNetMode() == NM_DedicatedServer) return;
	const QRDress::FFitting Fit{*Animal, GearParts, Animal->BodyHeightMeters * 100.0 / Build->Height,
		-double(Animal->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight())};
	for (int32 Where = 0; Where < QRPen::PlaceCount; ++Where) QRDress::Wear(Fit, *Build, Wears(QRPen::EPlace(Where)));
}
