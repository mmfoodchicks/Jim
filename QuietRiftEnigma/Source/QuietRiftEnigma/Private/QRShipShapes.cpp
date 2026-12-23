#include "QRShipShapes.h"
#include "QRSceneShapes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace QRShipShapes
{
	using QRSceneShapes::FShape;

	static const FLinearColor Plate(0.46f, 0.48f, 0.50f), Shade(0.13f, 0.14f, 0.16f), Teal(0.05f, 0.33f, 0.34f);
	static const FLinearColor Window(1.f, 0.86f, 0.62f), Beacon(0.12f, 1.f, 0.30f), Burn(1.f, 0.55f, 0.20f);

	static FLinearColor Nits(const FLinearColor& Tone, float Share) { return Tone * (QRSceneShapes::WhiteNits * Share); }

	static void Wheel(FShape& Hull, FShape& Dark, FShape& Lamps, double Radius)
	{
		constexpr int32 Ribs = 36;
		const double Side = 2.0 * (Radius + 400.0) * FMath::Tan(UE_DOUBLE_PI / Ribs);
		for (int32 I = 0; I < Ribs; ++I)
		{
			const FQuat Turn(FVector::ForwardVector, 2.0 * UE_DOUBLE_PI * I / Ribs);
			const FVector Out = Turn.RotateVector(FVector::UpVector);
			Hull.Box(Out * Radius, FVector(3000.0, Side, 760.0), Turn);
			if (I % 3 == 0) Dark.Box(Out * Radius, FVector(3160.0, 120.0, 900.0), Turn);
			// Windows on both faces of the rim.
			if (I % 5 != 2)
			{
				for (const double Face : { -1.0, 1.0 }) Lamps.Box(Out * Radius + FVector(Face * 1502.0, 0.0, 0.0), FVector(6.0, Side * 0.62, 90.0), Turn);
			}
			if (I % 6 == 0) Hull.Beam(Out * 700.0, Out * (Radius - 300.0), 420.0);
		}
		Hull.Pipe(FVector(-1900.0, 0.0, 0.0), FVector(1900.0, 0.0, 0.0), 1000.0, 1000.0, 20);
		Dark.Pipe(FVector(1900.0, 0.0, 0.0), FVector(1901.0, 0.0, 0.0), 1000.0, 0.0, 20);
		Dark.Pipe(FVector(-1901.0, 0.0, 0.0), FVector(-1900.0, 0.0, 0.0), 0.0, 1000.0, 20);
	}

	// Four rails and their crossings.
	static void Truss(FShape& Into, double From, double To, double Half, double Wide)
	{
		const FVector Corner[4] = { FVector(0.0, Half, Half), FVector(0.0, -Half, Half), FVector(0.0, -Half, -Half), FVector(0.0, Half, -Half) };
		const FVector A(From, 0.0, 0.0), B(To, 0.0, 0.0);
		const int32 Bays = FMath::Max(1, int32(FMath::Abs(To - From) / (2.0 * Half)));
		for (int32 C = 0; C < 4; ++C)
		{
			Into.Beam(A + Corner[C], B + Corner[C], Wide);
			for (int32 I = 0; I < Bays; ++I)
			{
				const FVector P = FMath::Lerp(A, B, double(I) / Bays), Q = FMath::Lerp(A, B, double(I + 1) / Bays);
				Into.Beam(P + Corner[C], Q + Corner[(C + 1) % 4], Wide * 0.6);
				Into.Beam(P + Corner[C], P + Corner[(C + 1) % 4], Wide * 0.6);
			}
		}
	}

	static UProceduralMeshComponent* Assemble(AActor* Host, USceneComponent* On, const FShape& Hull, const FShape& Dark, const FShape& Lamps,
		const FLinearColor& LampNits)
	{
		UProceduralMeshComponent* Made = QRSceneShapes::Component(Host, On);
		QRSceneShapes::Add(Made, Hull, QRSceneShapes::Paint(Host, Plate));
		QRSceneShapes::Add(Made, Dark, QRSceneShapes::Paint(Host, Shade));
		QRSceneShapes::Add(Made, Lamps, QRSceneShapes::Glow(Host, LampNits));
		return Made;
	}

	UProceduralMeshComponent* RingAhead(AActor* Host, USceneComponent* On, bool bPower)
	{
		FShape Hull, Dark, Lamps;
		Wheel(Hull, Dark, Lamps, RingRadius);
		return Assemble(Host, On, Hull, Dark, Lamps, bPower ? Nits(Window, 0.5f) : FLinearColor(0.02f, 0.02f, 0.02f));
	}

	UProceduralMeshComponent* ForeSpine(AActor* Host, USceneComponent* On, bool bPower)
	{
		FShape Hull, Dark, Lamps;
		Truss(Hull, -9000.0, -1900.0, 460.0, 90.0);
		Hull.Pipe(FVector(1900.0, 0.0, 0.0), FVector(6200.0, 0.0, 0.0), 820.0, 520.0, 16);
		Truss(Dark, 6200.0, 14500.0, 210.0, 45.0);
		Hull.Pipe(FVector(14500.0, 0.0, 0.0), FVector(14900.0, 0.0, 0.0), 60.0, 900.0, 18);
		Hull.Pipe(FVector(14900.0, 0.0, 0.0), FVector(14500.0, 0.0, 0.0), 900.0, 60.0, 18, true);
		Lamps.Box(FVector(14900.0, 0.0, 0.0), FVector(70.0, 70.0, 70.0));
		return Assemble(Host, On, Hull, Dark, Lamps, bPower ? Nits(FLinearColor(1.f, 0.12f, 0.08f), 1.2f) : FLinearColor(0.02f, 0.02f, 0.02f));
	}

	UProceduralMeshComponent* AftHalf(AActor* Host, USceneComponent* On)
	{
		FShape Hull, Dark, Lamps, Fire;
		Wheel(Hull, Dark, Lamps, RingRadius);
		Truss(Hull, -1900.0, -15500.0, 520.0, 100.0);
		Truss(Dark, 1900.0, 4300.0, 460.0, 90.0);
		for (int32 I = 0; I < 4; ++I)
		{
			const FQuat Turn(FVector::ForwardVector, UE_DOUBLE_PI * (0.25 + 0.5 * I));
			const FVector Out = Turn.RotateVector(FVector::UpVector);
			Hull.Ball(FVector(-9400.0, 0.0, 0.0) + Out * 1900.0, 1350.0, 14, 22);
			Hull.Pipe(FVector(-15500.0, 0.0, 0.0) + Out * 760.0, FVector(-16900.0, 0.0, 0.0) + Out * 820.0, 260.0, 640.0, 18);
			Fire.Pipe(FVector(-16900.0, 0.0, 0.0) + Out * 820.0, FVector(-23500.0, 0.0, 0.0) + Out * 960.0, 600.0, 60.0, 18);
		}
		UProceduralMeshComponent* Made = Assemble(Host, On, Hull, Dark, Lamps, Nits(Window, 0.18f));
		QRSceneShapes::Add(Made, Fire, QRSceneShapes::Glow(Host, Nits(Burn, 3.f)));
		return Made;
	}

	UProceduralMeshComponent* TrussPiece(AActor* Host, USceneComponent* On, double Long)
	{
		FShape Bones;
		Truss(Bones, -0.5 * Long, 0.5 * Long, 130.0, 22.0);
		UProceduralMeshComponent* Made = QRSceneShapes::Component(Host, On);
		QRSceneShapes::Add(Made, Bones, QRSceneShapes::Paint(Host, Plate));
		return Made;
	}

	UProceduralMeshComponent* PodHull(AActor* Host, USceneComponent* On)
	{
		FShape Hull, Dark, Lamp;
		Hull.Box(FVector::ZeroVector, FVector(246.0, 103.0, 62.0));
		Dark.Box(FVector(0.0, 0.0, 44.0), FVector(236.0, 92.0, 28.0));
		Dark.Box(FVector(-126.0, 0.0, 0.0), FVector(8.0, 70.0, 40.0));
		Lamp.Box(FVector(118.0, 0.0, 62.0), FVector(9.0, 9.0, 9.0));
		UProceduralMeshComponent* Made = QRSceneShapes::Component(Host, On);
		QRSceneShapes::Add(Made, Hull, QRSceneShapes::Paint(Host, Teal));
		QRSceneShapes::Add(Made, Dark, QRSceneShapes::Paint(Host, Shade));
		QRSceneShapes::Add(Made, Lamp, QRSceneShapes::Glow(Host, Nits(Beacon, 2.f)));
		return Made;
	}

	UProceduralMeshComponent* Drogue(AActor* Host, USceneComponent* On)
	{
		FShape Cloth, Lines;
		constexpr int32 Sides = 14;
		// A shallow cap, both sides, 9 m up and 3.4 m across.
		const FVector Rim(0.0, 0.0, 900.0), Mid(0.0, 0.0, 985.0), Crown(0.0, 0.0, 1015.0);
		for (const bool bInside : { false, true })
		{
			Cloth.Pipe(Rim, Mid, 170.0, 120.0, Sides, bInside);
			Cloth.Pipe(Mid, Crown, 120.0, 22.0, Sides, bInside);
		}
		for (int32 I = 0; I < 6; ++I)
		{
			const double At = 2.0 * UE_DOUBLE_PI * I / 6;
			Lines.Beam(FVector(0.0, 0.0, 60.0), Rim + FVector(170.0 * FMath::Cos(At), 170.0 * FMath::Sin(At), 0.0), 1.6);
		}
		UProceduralMeshComponent* Made = QRSceneShapes::Component(Host, On);
		QRSceneShapes::Add(Made, Cloth, QRSceneShapes::Paint(Host, FLinearColor(0.90f, 0.30f, 0.06f)));
		QRSceneShapes::Add(Made, Lines, QRSceneShapes::Paint(Host, FLinearColor(0.75f, 0.75f, 0.72f)));
		return Made;
	}
}
