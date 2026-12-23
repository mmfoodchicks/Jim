#include "QRWreckage.h"
#include "QRMeshFit.h"
#include "QRSceneShapes.h"
#include "QRShipShapes.h"
#include "Animation/AnimSequence.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/DataTable.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "Particles/ParticleSystemComponent.h"
#include "ProceduralMeshComponent.h"

namespace QRWreck
{
	using namespace QRPrologueScene;

	static const FName StoneGroup(TEXT("POD_Impactor"));        // the cinematic's own: it comes at the player
	static const FName ForwardGroup(TEXT("F01_Forward"));

	static FVec Vec(const FVector& V) { return { V.X, V.Y, V.Z }; }
	static FVector Back(const FVec& V) { return FVector(V.X, V.Y, V.Z); }

	static FLinearColor Nits(double R, double G, double B, double Share)
	{
		const double N = QRSceneShapes::WhiteNits * Share;
		return FLinearColor(float(R * N), float(G * N), float(B * N), 1.f);
	}

	// The table's own mesh, once somebody has made it.
	static UStaticMesh* Named(const TSoftObjectPtr<UStaticMesh>& Path)
	{
		const FString Package = Path.ToSoftObjectPath().GetLongPackageName();
		return Package.IsEmpty() ? nullptr : QRMeshFit::Mesh(*Package);
	}

	static bool Exists(const FSoftObjectPath& Path)
	{
		return !Path.IsNull() && FPackageName::DoesPackageExist(Path.GetLongPackageName());
	}
}

USceneComponent* FQRWreckage::Pivot() const
{
	USceneComponent* Made = NewObject<USceneComponent>(Host);
	Made->SetupAttachment(Host->GetRootComponent());
	Made->SetMobility(EComponentMobility::Movable);
	Made->RegisterComponent();
	return Made;
}

USceneComponent* FQRWreckage::Streak(const FLinearColor& Nits, UMaterialInstanceDynamic*& OutDye) const
{
	// One long, one wide, running out behind it.
	QRSceneShapes::FShape Tail;
	const FVector A(0.0, -0.5, 0.0), B(0.0, 0.5, 0.0), C(-1.0, 0.05, 0.0), D(-1.0, -0.05, 0.0);
	Tail.Quad(A, B, C, D, FVector::UpVector);
	Tail.Quad(A, B, C, D, FVector::DownVector);
	OutDye = QRSceneShapes::Glow(Host, Nits);
	UProceduralMeshComponent* Made = QRSceneShapes::Component(Host, nullptr);
	QRSceneShapes::Add(Made, Tail, OutDye);
	return Made;
}

void FQRWreckage::Make(FPiece& Piece, const FQRCineDebrisRow& Row) const
{
	using namespace QRWreck;
	if (Row.Kind == EQRDebrisKind::Trail)
	{
		switch (TrailKind(Piece.Speed, Row.Count, Row.LifeSeconds))
		{
		case ETrail::ShootingStar:
			Piece.Flight = EFlight::Star;
			Piece.Part = Streak(Nits(1.0, 0.94, 0.82, 1.0), Piece.Dye);
			return;
		case ETrail::Fireball:
		{
			Piece.Flight = EFlight::Fireball;
			Piece.Part = Streak(Nits(1.0, 0.86, 0.62, 5.0), Piece.Dye);
			UMaterialInstanceDynamic* Grey = nullptr;
			Piece.Smoke = Streak(Nits(0.62, 0.56, 0.52, 0.45), Grey);
			return;
		}
		default:
			Piece.Flight = EFlight::Leak;
			break;
		}
		// Ice out of a torn tank: a cone of glints, and the pack's steam round it.
		QRSceneShapes::FShape Ice;
		for (uint32 I = 0; I < 220u; ++I)
		{
			const double Along = 6500.0 * FMath::Sqrt(Noise01(I * 5u + 3u)), Round = 2.0 * Pi * Noise01(I * 5u + 4u);
			const double Out = Along * 0.33 * FMath::Sqrt(Noise01(I * 5u + 5u)), Half = Mix(5.0, 17.0, Noise01(I * 5u + 6u));
			const FVector At(Along, Out * FMath::Cos(Round), Out * FMath::Sin(Round));
			const FQuat Facing = FRotator(180.0 * Noise01(I + 900u), 360.0 * Noise01(I + 1300u), 0.0).Quaternion();
			const FVector U = Facing.RotateVector(FVector(Half, 0.0, 0.0)), V = Facing.RotateVector(FVector(0.0, Half, 0.0)), N = Facing.GetUpVector();
			Ice.Quad(At - U, At + V, At + U, At - V, N);
			Ice.Quad(At - U, At + V, At + U, At - V, -N);
		}
		Piece.Part = Pivot();
		QRSceneShapes::Add(QRSceneShapes::Component(Host, Piece.Part), Ice, QRSceneShapes::Glow(Host, Nits(0.86, 0.94, 1.0, 0.9)));
		QRMeshFit::Emit(Piece.Part, TEXT("P_Steam"), FVector::ZeroVector, FRotator(-90.f, 0.f, 0.f), 30.0);
		return;
	}

	if (Row.Kind == EQRDebrisKind::ShipHalf)
	{
		Piece.Part = Pivot();
		if (Row.Group == ForwardGroup)
		{
			// It is the ring that hung ahead a moment ago, and it starts where that one was:
			// the table's place is the middle of the wreck, 142 m under the hub.
			Piece.Flight = EFlight::Forward;
			for (UProceduralMeshComponent* Half : { QRShipShapes::RingAhead(Host, Piece.Part, false), QRShipShapes::ForeSpine(Host, Piece.Part, false) })
			{
				if (Half) Half->SetRelativeLocation(FVector(0.0, 0.0, QRShipShapes::RingRadius - Row.Location.Z));
			}
		}
		else QRShipShapes::AftHalf(Host, Piece.Part);
		return;
	}
	if (Row.Kind == EQRDebrisKind::Body)
	{
		if (!Exists(Row.SkelMesh.ToSoftObjectPath())) return;
		USkeletalMesh* Shape = Row.SkelMesh.LoadSynchronous();
		if (!Shape) return;
		USkeletalMeshComponent* Body = NewObject<USkeletalMeshComponent>(Host);
		Body->SetupAttachment(Host->GetRootComponent());
		Body->SetMobility(EComponentMobility::Movable);
		Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Body->SetCastShadow(false);
		Body->SetSkeletalMeshAsset(Shape);
		Body->RegisterComponent();
		Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		if (UAnimSequence* Pose = Exists(Row.Pose.ToSoftObjectPath()) ? Row.Pose.LoadSynchronous() : nullptr)
		{
			Body->PlayAnimation(Pose, false);
			Body->SetPlayRate(0.f);
		}
		Piece.Part = Body;
		return;
	}

	Piece.Part = Pivot();
	const FVector X = FVector::ForwardVector, Z = FVector::UpVector;
	UStaticMesh* Shape = Named(Row.Mesh);
	if (Shape)
	{
		UStaticMeshComponent* Solid = NewObject<UStaticMeshComponent>(Host);
		Solid->SetupAttachment(Piece.Part);
		Solid->SetMobility(EComponentMobility::Movable);
		Solid->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Solid->SetCastShadow(false);
		Solid->SetStaticMesh(Shape);
		Solid->SetRelativeScale3D(FVector(Row.Scale));
		Solid->RegisterComponent();
		if (Row.Count > 1 && Row.Kind == EQRDebrisKind::Cluster)
		{
			// Sheets, boots, a tablet: loose things of every colour.
			static const FLinearColor Tones[] = { FLinearColor(0.70f, 0.72f, 0.74f), FLinearColor(0.05f, 0.33f, 0.34f), FLinearColor(0.10f, 0.11f, 0.13f), FLinearColor(0.75f, 0.42f, 0.08f) };
			QRMeshFit::Paint(Solid, Tones[Piece.Index % UE_ARRAY_COUNT(Tones)]);
			Solid->SetRelativeScale3D(FVector(Row.Scale * Mix(0.5, 1.9, Noise01(Piece.Seed + 1u)), Row.Scale * Mix(0.3, 1.2, Noise01(Piece.Seed + 2u)), Row.Scale * Mix(0.08, 0.8, Noise01(Piece.Seed + 3u))));
		}
		return;
	}

	// Stand-ins until the table's meshes are made.
	const TCHAR* Instead = nullptr;
	FVector Size(100.0, 60.0, 40.0);
	switch (Row.Kind)
	{
	case EQRDebrisKind::HullPanel:
	{
		static const TCHAR* Panels[] = { TEXT("/Game/ModularSciFiStation/Environment/Walls/A/SM_wall_400_a_01"),
			TEXT("/Game/ModularSciFiStation/Environment/Walls/A/SM_wall_400_a_02"), TEXT("/Game/ModularSciFiStation/Environment/Walls/A/SM_wall_400_a_03") };
		Instead = Panels[Piece.Seed % UE_ARRAY_COUNT(Panels)];
		Size = FVector(430.0, 320.0, 30.0);
		break;
	}
	case EQRDebrisKind::Truss: QRShipShapes::TrussPiece(Host, Piece.Part, 1900.0); return;
	case EQRDebrisKind::Cradle:
	case EQRDebrisKind::Pod: QRShipShapes::PodHull(Host, Piece.Part); return;
	case EQRDebrisKind::CargoLander: Instead = TEXT("/Game/DeepWaterStation/Meshes/SM_Container_A01"); Size = FVector(1300.0, 520.0, 520.0); break;
	case EQRDebrisKind::Tote: Instead = TEXT("/Game/IndustryPropsPack6/Meshes/SM_Box01"); Size = FVector(75.0, 50.0, 45.0); break;
	case EQRDebrisKind::Cluster: Instead = TEXT("/Game/Meshes/Food/SM_FOD_LATTICE_TUBER"); Size = FVector(10.0, 7.0, 6.5); break;
	default: break;
	}
	Shape = Instead ? QRMeshFit::Mesh(Instead) : nullptr;
	if (UStaticMeshComponent* Solid = QRMeshFit::Bar(Host, Piece.Part, Shape ? Shape : QRMeshFit::Cube(), FVector::ZeroVector, X, Z, Size * Row.Scale))
	{
		Solid->SetCastShadow(false);
		if (!Shape) QRMeshFit::Paint(Solid, FLinearColor(0.42f, 0.44f, 0.46f));
	}
	if (Row.Kind == EQRDebrisKind::Tote)
	{
		for (const double Side : { -1.0, 1.0 })
		{
			UTextRenderComponent* Stencil = NewObject<UTextRenderComponent>(Host);
			Stencil->SetupAttachment(Piece.Part);
			Stencil->SetMobility(EComponentMobility::Movable);
			Stencil->SetRelativeLocationAndRotation(FVector(0.0, Side * (0.5 * Size.Y + 0.6), 0.0), FRotator(0.0, Side * 90.0, 0.0));
			Stencil->SetHorizontalAlignment(EHTA_Center);
			Stencil->SetVerticalAlignment(EVRTA_TextCenter);
			Stencil->SetWorldSize(8.f);
			Stencil->SetTextRenderColor(FColor(250, 236, 200));
			Stencil->SetText(FText::FromString(TEXT("ABREU\nSEED STOCK\nCERRADO")));
			Stencil->SetCastShadow(false);
			Stencil->RegisterComponent();
		}
	}
}

void FQRWreckage::Load(AActor* InHost, const UDataTable* Table)
{
	using namespace QRWreck;
	if (Host || !InHost || !Table || Table->GetRowStruct() != FQRCineDebrisRow::StaticStruct()) return;
	Host = InHost;
	uint32 Seed = 1u;
	for (const TPair<FName, uint8*>& Pair : Table->GetRowMap())
	{
		const FQRCineDebrisRow& Row = *reinterpret_cast<const FQRCineDebrisRow*>(Pair.Value);
		if (Row.Group == StoneGroup) continue;
		int32 Group = Groups.IndexOfByPredicate([&Row](const FFlock& G) { return G.Name == Row.Group; });
		if (Group == INDEX_NONE)
		{
			Group = Groups.AddDefaulted();
			Groups[Group].Name = Row.Group;
		}
		// A leak and a half of a ship are one thing, however the table counts.
		const int32 Many = FMath::Clamp(Row.Count, 1, 64);
		++Seed;
		for (int32 I = 0; I < Many; ++I)
		{
			FPiece Piece;
			Piece.Group = Group;
			Piece.From = Vec(Row.Location);
			Piece.Velocity = Vec(Row.Velocity);
			Piece.Speed = Row.Velocity.Size();
			Piece.InCluster = Scatter(I, Many, Row.Spread, Seed);
			Piece.Turn = Row.Rotation.Quaternion();
			if (Many > 1) Piece.Turn = FRotator(360.0 * Noise01(Seed * 31u + I), 360.0 * Noise01(Seed * 37u + I), 0.0).Quaternion() * Piece.Turn;
			Piece.Axis = Row.AngularVelocityDeg.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
			Piece.Spin = FMath::DegreesToRadians(Row.AngularVelocityDeg.Size()) * (Many > 1 ? Mix(0.6, 1.4, Noise01(Seed * 41u + I)) : 1.0);
			Piece.SpawnAt = Row.SpawnTime;
			Piece.Life = Row.LifeSeconds;
			Piece.Index = I;
			Piece.Count = Many;
			Piece.Seed = Seed * 64u + uint32(I);
			Piece.bGraphic = Row.bGraphic;
			Make(Piece, Row);
			Piece.bShown = true;
			Show(Piece, false);
			Pieces.Add(Piece);
		}
	}
}

void FQRWreckage::Show(FPiece& Piece, bool bShown)
{
	if (Piece.bShown == bShown) return;
	Piece.bShown = bShown;
	if (Piece.Part) Piece.Part->SetVisibility(bShown, true);
	if (Piece.Smoke) Piece.Smoke->SetVisibility(bShown, true);
}

void FQRWreckage::Start(FName Group, double Clock, const FVector& From, bool bNoGraphic)
{
	for (FFlock& Flock : Groups)
	{
		if (Flock.Name != Group) continue;
		Flock.Began = Clock;
		Flock.Base = From;
		Flock.bNoGraphic = bNoGraphic;
	}
}

void FQRWreckage::StopAll()
{
	for (FFlock& Flock : Groups) Flock.Began = -1.0;
	for (FPiece& Piece : Pieces) Show(Piece, false);
}

void FQRWreckage::Tick(double Clock, const FTransform& Outside, const FVector& Eye)
{
	using namespace QRWreck;
	const auto Lay = [&](USceneComponent* Part, const FVector& Head, const FVector& Heading, double Long, double Wide)
	{
		if (!Part) return;
		Part->SetWorldTransform(FTransform(FRotationMatrix::MakeFromXZ(Heading, Eye - Head).ToQuat(), Head,
			FVector(FMath::Max(1.0, Long), FMath::Max(0.1, Wide), 1.0)));
	};
	for (FPiece& Piece : Pieces)
	{
		const FFlock& Flock = Groups[Piece.Group];
		const double Age = Flock.Began < 0.0 ? -1.0 : Clock - Flock.Began - Piece.SpawnAt;
		if (!IsFlying(Age, Piece.Life) || (Piece.bGraphic && Flock.bNoGraphic)) { Show(Piece, false); continue; }

		if (Piece.Flight == EFlight::Star)
		{
			double Own = 0.0;
			const double Phase = StarPhase(Piece.Index, Piece.Count, Piece.Life, Age, Piece.Seed, Own);
			Show(Piece, Phase >= 0.0);
			if (Phase < 0.0) continue;
			const FVector Head = Outside.TransformPosition(Flock.Base + Back(Piece.From + Piece.InCluster + Piece.Velocity * Own));
			Lay(Piece.Part, Head, Outside.TransformVectorNoScale(Back(Piece.Velocity)), Piece.Speed * FMath::Min(Own, 0.16), FVector::Dist(Eye, Head) * Rad(0.055));
			QRSceneShapes::SetGlow(Piece.Dye, Nits(1.0, 0.94, 0.82, 1.6 * StarGlow(Phase)));
			continue;
		}

		Show(Piece, true);
		if (!Piece.Part) continue;
		const FVector At = Outside.TransformPosition(Flock.Base + Back(PieceAt(Piece.From, Piece.Velocity, Piece.InCluster, Age)));
		if (Piece.Flight == EFlight::Fireball)
		{
			// The big one leads; the two that broke off it fade sooner.
			const FVector Heading = Outside.TransformVectorNoScale(Back(Piece.Velocity));
			const double Far = FVector::Dist(Eye, At), Big = Piece.Index == 0 ? 1.0 : 0.55;
			const double Left = 1.0 - Step(Age, Piece.Life * (Piece.Index == 0 ? 0.75 : 0.5), Piece.Life);
			Lay(Piece.Part, At, Heading, Piece.Speed * FMath::Min(Age, 0.7) * Big, Far * Rad(0.30) * Big);
			Lay(Piece.Smoke, At - Heading * 0.05, Heading, Piece.Speed * FMath::Min(Age, 7.0) * 0.95, Far * Rad(0.42) * Big);
			QRSceneShapes::SetGlow(Piece.Dye, Nits(1.0, 0.86, 0.62, (4.0 + 1.5 * FMath::Sin(47.0 * Age + Piece.Index)) * Big * Left));
			continue;
		}
		if (Piece.Flight == EFlight::Leak)
		{
			// Outward from the wreck, over its shoulder towards the moon's edge.
			const FQuat Along = FRotationMatrix::MakeFromX(FVector(0.35, 0.8, 0.45)).ToQuat();
			Piece.Part->SetWorldTransform(FTransform(Outside.GetRotation() * Along * FQuat(FVector::ForwardVector, 0.05 * Age), At, FVector(Mix(0.15, 1.6, Unit(Age / 20.0)))));
			continue;
		}
		FQuat Turn = Piece.Turn;
		// The forward half goes over from where the ring stood.
		if (Piece.Flight == EFlight::Forward) Turn = FQuat::Slerp(FQuat::Identity, FRotator(Turn.Rotator().Pitch, 0.0, Turn.Rotator().Roll).Quaternion(), Step(Age, 0.0, 9.0));
		Piece.Part->SetWorldLocationAndRotation(At, Outside.GetRotation() * FQuat(Piece.Axis, Piece.Spin * Age) * Turn);
	}
}
