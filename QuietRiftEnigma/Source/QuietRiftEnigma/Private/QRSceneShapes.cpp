#include "QRSceneShapes.h"
#include "Components/SceneComponent.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Math/Float16Color.h"
#include "ProceduralMeshComponent.h"

namespace QRSceneShapes
{
	static TAutoConsoleVariable<float> CVarGlow(TEXT("qr.Prologue.Glow"), 1.f,
		TEXT("Brightness of the stars, the moon and the sky outside the ship's windows (1 = as meant)."));

	// The engine's own material for screens in the world: unlit, one picture, one
	// colour that may be far above 1. It is in every build, and nothing in the
	// project's own folders is certain to be there before the editor scripts ran.
	static UMaterialInterface* GlowParent(bool bSeeThrough)
	{
		return LoadObject<UMaterialInterface>(nullptr, bSeeThrough
			? TEXT("/Engine/EngineMaterials/Widget3DPassThrough_Translucent_OneSided.Widget3DPassThrough_Translucent_OneSided")
			: TEXT("/Engine/EngineMaterials/Widget3DPassThrough_Opaque_OneSided.Widget3DPassThrough_Opaque_OneSided"),
			nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	static UTexture2D* White()
	{
		return LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	void FShape::Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Out)
	{
		const int32 First = Points.Num();
		Points.Append({ A, B, C, D });
		const FVector N = Out.GetSafeNormal();
		Normals.Append({ N, N, N, N });
		UV.Append({ FVector2D(0.0, 0.0), FVector2D(1.0, 0.0), FVector2D(1.0, 1.0), FVector2D(0.0, 1.0) });
		// The engine shows the side the corners run round clockwise on.
		const bool bTurn = FVector::DotProduct(FVector::CrossProduct(B - A, C - A), N) > 0.0;
		if (bTurn) Corners.Append({ First, First + 2, First + 1, First, First + 3, First + 2 });
		else       Corners.Append({ First, First + 1, First + 2, First, First + 2, First + 3 });
	}

	void FShape::Box(const FVector& Middle, const FVector& Size, const FQuat& Turn)
	{
		const FVector H = Size * 0.5;
		const FVector Axis[3] = { Turn.RotateVector(FVector::ForwardVector), Turn.RotateVector(FVector::RightVector), Turn.RotateVector(FVector::UpVector) };
		for (int32 I = 0; I < 3; ++I)
		{
			const int32 J = (I + 1) % 3, K = (I + 2) % 3;
			for (const double Side : { -1.0, 1.0 })
			{
				const FVector Out = Axis[I] * Side, At = Middle + Out * H[I], U = Axis[J] * H[J], V = Axis[K] * H[K];
				Quad(At - U - V, At + U - V, At + U + V, At - U + V, Out);
			}
		}
	}

	void FShape::Beam(const FVector& A, const FVector& B, double Wide)
	{
		const FVector Along = B - A;
		if (Along.IsNearlyZero()) return;
		Box((A + B) * 0.5, FVector(Along.Size(), Wide, Wide), FRotationMatrix::MakeFromX(Along).ToQuat());
	}

	void FShape::Pipe(const FVector& A, const FVector& B, double RadiusA, double RadiusB, int32 Sides, bool bSeenFromInside)
	{
		const FQuat Turn = FRotationMatrix::MakeFromX(B - A).ToQuat();
		const auto Rim = [&](int32 I) { const double At = 2.0 * UE_DOUBLE_PI * I / Sides; return Turn.RotateVector(FVector(0.0, FMath::Cos(At), FMath::Sin(At))); };
		for (int32 I = 0; I < Sides; ++I)
		{
			const FVector P = Rim(I), Q = Rim(I + 1);
			const int32 First = Points.Num();
			Quad(A + P * RadiusA, A + Q * RadiusA, B + Q * RadiusB, B + P * RadiusB, (P + Q) * (bSeenFromInside ? -1.0 : 1.0));
			UV[First]     = FVector2D(double(I) / Sides, 0.0);
			UV[First + 1] = FVector2D(double(I + 1) / Sides, 0.0);
			UV[First + 2] = FVector2D(double(I + 1) / Sides, 1.0);
			UV[First + 3] = FVector2D(double(I) / Sides, 1.0);
		}
	}

	void FShape::Ball(const FVector& Middle, double Radius, int32 Rings, int32 Sides, bool bSeenFromInside)
	{
		const int32 First = Points.Num();
		for (int32 R = 0; R <= Rings; ++R)
		{
			const double Down = UE_DOUBLE_PI * R / Rings;
			for (int32 S = 0; S <= Sides; ++S)
			{
				const double Round = 2.0 * UE_DOUBLE_PI * S / Sides;
				const FVector N(FMath::Sin(Down) * FMath::Cos(Round), FMath::Sin(Down) * FMath::Sin(Round), FMath::Cos(Down));
				Points.Add(Middle + N * Radius);
				Normals.Add(bSeenFromInside ? -N : N);
				UV.Add(FVector2D(double(S) / Sides, double(R) / Rings));
			}
		}
		for (int32 R = 0; R < Rings; ++R)
		{
			for (int32 S = 0; S < Sides; ++S)
			{
				// A is above C; longitude grows from A to B.
				const int32 A = First + R * (Sides + 1) + S, B = A + 1, C = A + Sides + 1, D = C + 1;
				if (bSeenFromInside) Corners.Append({ A, C, B, B, C, D });
				else                 Corners.Append({ A, B, C, B, D, C });
			}
		}
	}

	UProceduralMeshComponent* Component(AActor* Host, USceneComponent* On, bool bShadow)
	{
		if (!Host) return nullptr;
		UProceduralMeshComponent* Made = NewObject<UProceduralMeshComponent>(Host);
		Made->SetupAttachment(On ? On : Host->GetRootComponent());
		Made->SetMobility(EComponentMobility::Movable);
		Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Made->SetCanEverAffectNavigation(false);
		Made->SetCastShadow(bShadow);
		Made->RegisterComponent();
		return Made;
	}

	int32 Add(UProceduralMeshComponent* To, const FShape& What, UMaterialInstanceDynamic* Dye)
	{
		if (!To || What.IsEmpty()) return INDEX_NONE;
		const int32 Piece = To->GetNumSections();
		To->CreateMeshSection_LinearColor(Piece, What.Points, What.Corners, What.Normals, What.UV,
			TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false, false);
		if (Dye) To->SetMaterial(Piece, Dye);
		return Piece;
	}

	UMaterialInstanceDynamic* Paint(UObject* Outer, const FLinearColor& Tone)
	{
		UMaterialInterface* Plain = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"),
			nullptr, LOAD_NoWarn | LOAD_Quiet);
		UMaterialInstanceDynamic* Dye = Plain && Outer ? UMaterialInstanceDynamic::Create(Plain, Outer) : nullptr;
		if (Dye) Dye->SetVectorParameterValue(TEXT("Color"), Tone);
		return Dye;
	}

	void SetGlow(UMaterialInstanceDynamic* Of, const FLinearColor& Tone)
	{
		if (!Of) return;
		const float Share = FMath::Max(0.f, CVarGlow.GetValueOnGameThread());
		Of->SetVectorParameterValue(TEXT("TintColorAndOpacity"), FLinearColor(Tone.R * Share, Tone.G * Share, Tone.B * Share, Tone.A));
	}

	UMaterialInstanceDynamic* Glow(UObject* Outer, const FLinearColor& Tone, UTexture2D* Picture, bool bSeeThrough)
	{
		UMaterialInterface* Parent = Outer ? GlowParent(bSeeThrough) : nullptr;
		UMaterialInstanceDynamic* Lit = Parent ? UMaterialInstanceDynamic::Create(Parent, Outer) : nullptr;
		if (!Lit) return nullptr;
		if (UTexture2D* Shown = Picture ? Picture : White()) Lit->SetTextureParameterValue(TEXT("SlateUI"), Shown);
		Lit->SetVectorParameterValue(TEXT("BackColor"), FLinearColor::Black);
		Lit->SetScalarParameterValue(TEXT("OpacityFromTexture"), 1.f);
		SetGlow(Lit, Tone);
		return Lit;
	}

	UTexture2D* Picture(UTexture2D* Into, int32 W, int32 H, const TArray<FLinearColor>& Pixels, bool bRepeat)
	{
		if (W < 1 || H < 1 || Pixels.Num() != W * H) return Into;
		if (!Into || Into->GetSizeX() != W || Into->GetSizeY() != H)
		{
			Into = UTexture2D::CreateTransient(W, H, PF_FloatRGBA);
			if (!Into) return nullptr;
			Into->SRGB = false;
			Into->Filter = TF_Bilinear;
			Into->AddressX = bRepeat ? TA_Wrap : TA_Clamp;
			Into->AddressY = TA_Clamp;
		}
		FTexturePlatformData* Platform = Into->GetPlatformData();
		if (!Platform || Platform->Mips.Num() == 0) return Into;
		auto& Data = Platform->Mips[0].BulkData;
		const int64 Bytes = int64(Pixels.Num()) * int64(sizeof(FFloat16Color));
		Data.Lock(LOCK_READ_WRITE);
		FFloat16Color* Row = reinterpret_cast<FFloat16Color*>(Data.Realloc(Bytes));
		for (int32 I = 0; I < Pixels.Num(); ++I) Row[I] = FFloat16Color(Pixels[I]);
		Data.Unlock();
		Into->UpdateResource();
		return Into;
	}
}
