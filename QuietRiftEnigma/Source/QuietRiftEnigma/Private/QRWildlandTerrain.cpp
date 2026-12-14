#include "QRCrashClearing.h"
#include "QRWildlands.h"
#include "QRWorldGenSubsystem.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"

namespace QRWildlands
{
	constexpr int Field = 40;
	constexpr double SampleStep = 2.0 * HalfMap / Field;
	const FName TerrainTag(TEXT("QR_OuterGround"));

	// Canopy density at a biome sample, blended between samples below.
	static uint8 Cover(FName Biome)
	{
		if (Biome == TEXT("HazardBelt") || Biome.IsNone()) return 0;
		if (Biome == TEXT("GlassDunes") || Biome == TEXT("ColdBasins")) return 4;
		if (Biome == TEXT("ThermalCracks") || Biome == TEXT("HighRims")) return 16;
		if (Biome == TEXT("WetBasins") || Biome == TEXT("ShallowFens")) return 32;
		if (Biome == TEXT("WindPlains") || Biome == TEXT("CraterFloors")) return 45;
		if (Biome == TEXT("MossFields") || Biome == TEXT("RidgeShadows")) return 95;
		if (Biome == TEXT("MeltlineEdges") || Biome == TEXT("BasaltShelf")) return 77;
		return 59;
	}
}

void AQRCrashClearing::ConfigureWildlands(const UQRWorldGenSubsystem* WorldGen)
{
	using namespace QRWildlands;
	if (!WorldGen || !HasAuthority() || HasWildlands()) return;
	for (const FQRPOIPlacement& P : WorldGen->POIPlacements)
	{
		// Include the 34 m deck and a full 20 m grid diagonal so every
		// supporting triangle remains on the flat plate.
		const double Radius = P.ArchetypeId.ToString().StartsWith(TEXT("MajorCrash_"))
			? 72.0 : FMath::Max(48.0, P.RadiusCm * .01 + 28.0);
		Pads.Emplace(P.WorldLocation.X*.01,P.WorldLocation.Y*.01,Radius);
	}
	// Replicate 1600 bytes instead of all the engine cells. Clients do
	// not need a generated world subsystem to get the same tree line.
	GroveMap.Reserve(Field * Field);
	for (int32 J=0; J<Field; ++J)
	for (int32 I=0; I<Field; ++I)
	{
		const FVector At(((I+.5)*SampleStep-HalfMap)*100, ((J+.5)*SampleStep-HalfMap)*100, 0);
		GroveMap.Add(Cover(WorldGen->GetBiomeAt(At)));
	}
}

double AQRCrashClearing::GroveDensity(double X, double Y) const
{
	using namespace QRWildlands;
	if (GroveMap.Num() != Field*Field) return 0;
	const double U = FMath::Clamp((X+HalfMap)/SampleStep-.5,0.0,double(Field-1));
	const double V = FMath::Clamp((Y+HalfMap)/SampleStep-.5,0.0,double(Field-1));
	const int32 I = FMath::Min(Field-2,int32(U)), J = FMath::Min(Field-2,int32(V));
	const int32 K = J*Field+I;
	const double A = Fade(U-I), B = Fade(V-J);
	return ((GroveMap[K]*(1-A) + GroveMap[K+1]*A)*(1-B) +
		(GroveMap[K+Field]*(1-A) + GroveMap[K+Field+1]*A)*B)*.01;
}

double AQRCrashClearing::PadDistance(double X, double Y) const
{
	double Nearest = 200;
	for (const FVector& P : Pads)
	{
		const double DX = P.X-X, DY = P.Y-Y;
		if (FMath::Abs(DX) >= P.Z+Nearest || FMath::Abs(DY) >= P.Z+Nearest) continue;
		Nearest = FMath::Min(Nearest, FMath::Sqrt(DX*DX+DY*DY)-P.Z);
		if (Nearest <= 0) return 0;
	}
	return Nearest;
}

bool AQRCrashClearing::IsTerrain(const UPrimitiveComponent* Component) const
{
	return Component && (Component == Ground.Get() || Component->ComponentHasTag(QRWildlands::TerrainTag));
}

float AQRCrashClearing::SectorProgress() const
{
	return float(SectorCursor) / (QRWildlands::Across * QRWildlands::Across);
}

bool AQRCrashClearing::BuildNextSector()
{
	using namespace QRWildlands;
	if (!HasWildlands() || SectorCursor >= Across * Across) return true;
	const int32 X0 = (SectorCursor % Across)*Sector-HalfMap;
	const int32 Y0 = (SectorCursor / Across)*Sector-HalfMap;
	++SectorCursor;
	const FVector Pod = GetActorLocation() * .01;
	constexpr int32 Side = Steps + 1, Border = Side + 2;
	// The one-vertex halo gives adjacent sectors identical edge normals.
	TArray<float> Samples;
	Samples.Reserve(Border*Border);
	for (int32 J=-1; J<=Side; ++J)
	for (int32 I=-1; I<=Side; ++I)
	{
		const double X = X0+I*Pitch, Y = Y0+J*Pitch;
		const double R = std::hypot(X-Pod.X,Y-Pod.Y);
		Samples.Add(float(Relief(LayoutSeed,X,Y,R,PadDistance(X,Y))*100));
	}

	TArray<FVector> V, N;
	TArray<FVector2D> UV;
	TArray<FProcMeshTangent> Tangents;
	TArray<int32> Indices;
	V.Reserve(Side*Side);
	N.Reserve(Side*Side);
	UV.Reserve(Side*Side);
	Tangents.Reserve(Side*Side);
	Indices.Reserve(Steps*Steps*6);
	for (int32 J=0; J<Side; ++J)
	for (int32 I=0; I<Side; ++I)
	{
		const int32 K = (J+1)*Border+I+1;
		V.Emplace(I*Pitch*100.0,J*Pitch*100.0,Samples[K]);
		UV.Emplace((X0+I*Pitch)*.25,(Y0+J*Pitch)*.25);
		const FVector DX(200*Pitch,0,Samples[K+1]-Samples[K-1]);
		const FVector DY(0,200*Pitch,Samples[K+Border]-Samples[K-Border]);
		N.Add(FVector::CrossProduct(DX,DY).GetSafeNormal());
		Tangents.Emplace(DX.GetSafeNormal(),false);
		if (I == Steps || J == Steps) continue;
		// Omit quads entirely underneath the original flat floor.
		if (Samples[K] < 0 && Samples[K+1] < 0 && Samples[K+Border] < 0 && Samples[K+Border+1] < 0) continue;
		const int32 A = J * Side + I;
		Indices.Append({A,A+Side,A+1,A+1,A+Side,A+Side+1});
	}
	if (!Indices.IsEmpty())
	{
		UProceduralMeshComponent* Patch = NewObject<UProceduralMeshComponent>(this);
		Patch->SetupAttachment(Ground);
		Patch->SetRelativeLocation(FVector((X0-Pod.X)*100,(Y0-Pod.Y)*100,0));
		Patch->ComponentTags.Add(TerrainTag);
		Patch->SetCollisionProfileName(TEXT("BlockAll"));
		Patch->SetCollisionObjectType(ECC_WorldStatic);
		Patch->bUseComplexAsSimpleCollision = true;
		Patch->bUseAsyncCooking = false;
		Patch->SetCanEverAffectNavigation(true);
		Patch->SetMaterial(0,Ground->GetMaterial(0));
		Patch->CreateMeshSection_LinearColor(0,V,Indices,N,UV,TArray<FLinearColor>(),Tangents,true,false);
		Patch->RegisterComponent();
	}
	if (SectorCursor == Across * Across)
	{
		UE_LOG(LogTemp, Log, TEXT("[QRWild] %d terrain sectors ready, %d landmark reservations"), SectorCursor, Pads.Num());
		return true;
	}
	return false;
}
