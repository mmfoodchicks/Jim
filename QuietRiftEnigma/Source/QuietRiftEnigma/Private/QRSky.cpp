#include "QRSky.h"
#include "QRFieldShelter.h"
#include "QRFramePiece.h"
#include "QRGameState.h"
#include "QRHarvestableBase.h"
#include "QRWeatherComponent.h"
#include "QRWorldGenSubsystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"

using QRWeather::ESky;

static_assert(uint8(ESky::DustStorm) == uint8(EQRWeatherEvent::DustStorm)
	&& uint8(ESky::AcidRain) == uint8(EQRWeatherEvent::AcidRain)
	&& uint8(ESky::VentEruption) == uint8(EQRWeatherEvent::VentEruption)
	&& uint8(ESky::HeatWave) == uint8(EQRWeatherEvent::HeatWave)
	&& uint8(ESky::IceFog) == uint8(EQRWeatherEvent::IceFog)
	&& uint8(ESky::MagneticStorm) == uint8(EQRWeatherEvent::MagneticStorm),
	"QRWeather::ESky must stay in EQRWeatherEvent's order");

namespace QRSkyLocal
{
	constexpr double RoofCm = 1500.0;       // the hall of a wreck is about this high
	constexpr double SmallestRoofCm = 150.0;

	// What the first thing overhead is worth. Below 0: not a cover, look past it.
	static float Worth(const FHitResult& Hit)
	{
		const AActor* Thing = Hit.GetActor();
		const UPrimitiveComponent* Part = Hit.GetComponent();
		if (!Part || Cast<APawn>(Thing)) return -1.0f;
		if (const AQRFramePiece* Piece = Cast<AQRFramePiece>(Thing)) return Piece->ProvidesCover() ? 1.0f : -1.0f;
		// Trees and overhanging rocks of the scatter come as instances.
		if (Cast<AQRHarvestableBase>(Thing) || Cast<UInstancedStaticMeshComponent>(Part)) return QRWeather::Trees;
		const FVector Size = Part->Bounds.BoxExtent * 2.0;
		return FMath::Min(Size.X, Size.Y) >= SmallestRoofCm ? 1.0f : -1.0f;
	}
}

const UQRWeatherComponent* QRSky::Over(const UObject* Context)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;
	const AQRGameState* State = World ? World->GetGameState<AQRGameState>() : nullptr;
	return State ? State->Weather.Get() : nullptr;
}

ESky QRSky::Now(const UObject* Context, float& OutStrength)
{
	const UQRWeatherComponent* Sky = Over(Context);
	OutStrength = Sky ? FMath::Clamp(Sky->EventIntensity, 0.0f, 1.0f) : 0.0f;
	return Sky ? ESky(uint8(Sky->ActiveWeatherEvent)) : ESky::Clear;
}

float QRSky::Cover(const UWorld* World, const FVector& Here, const AActor* Ignore)
{
	if (!World) return 0.0f;
	for (TActorIterator<AQRFieldShelter> It(World); It; ++It)
		if (!It->IsA<AQRBedroll>() && It->Covers(Here)) return 1.0f;

	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRSkyCover), /*bTraceComplex*/ false, Ignore);
	float Best = 0.0f;
	for (int32 Look = 0; Look < 5; ++Look)
	{
		FHitResult Hit;
		if (!World->LineTraceSingleByChannel(Hit, Here, Here + FVector(0.0, 0.0, QRSkyLocal::RoofCm), ECC_Visibility, Query)) break;
		const float Found = QRSkyLocal::Worth(Hit);
		if (Found >= 1.0f) return 1.0f;
		Best = FMath::Max(Best, Found);
		if (!Hit.GetComponent()) break;
		Query.AddIgnoredComponent(Hit.GetComponent());
	}
	return Best;
}

float QRSky::Vents(const UWorld* World, const FVector& Here)
{
	const UQRWorldGenSubsystem* Land = World ? World->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
	if (!Land || !Land->bGenerated) return 0.0f;
	double Nearest = TNumericLimits<double>::Max();
	for (const FQRPOIPlacement& Place : Land->POIPlacements)
	{
		if (Place.ArchetypeId != FName(TEXT("ThermalVentField"))) continue;
		Nearest = FMath::Min(Nearest, FVector::DistSquared2D(Place.WorldLocation, Here));
	}
	return QRWeather::VentShare(Land->GetBiomeAt(Here) == FName(TEXT("ThermalCracks")),
		float(FMath::Min(FMath::Sqrt(Nearest) / 100.0, 100000.0)));
}

float QRSky::Sight(const UObject* Context)
{
	float Strength = 0.0f;
	const ESky Kind = Now(Context, Strength);
	return QRWeather::Sight(Kind, Strength);
}

float QRSky::SeenCm(const UObject* Context, float Cm)
{
	return QRWeather::SeenAt(Cm, Sight(Context));
}

bool QRSky::Jams(const UObject* Context)
{
	float Strength = 0.0f;
	const ESky Kind = Now(Context, Strength);
	return QRWeather::Jams(Kind, Strength);
}

float QRSky::GridLoad(const UObject* Context)
{
	float Strength = 0.0f;
	const ESky Kind = Now(Context, Strength);
	return QRWeather::GridLoad(Kind, Strength);
}

float QRSky::WallWear(const UObject* Context)
{
	float Strength = 0.0f;
	const ESky Kind = Now(Context, Strength);
	return QRWeather::WallWear(Kind, Strength);
}

FString QRSky::Named(ESky Kind, float Strength)
{
	return FString(ANSI_TO_TCHAR(QRWeather::Article(Kind))) + ANSI_TO_TCHAR(QRWeather::Size(Strength))
		+ ANSI_TO_TCHAR(QRWeather::Name(Kind));
}

FString QRSky::Outlook(const UObject* Context)
{
	const UQRWeatherComponent* Sky = Over(Context);
	if (!Sky) return FString();
	auto Hours = [](float Left)
	{
		const int32 Whole = FMath::Max(1, FMath::RoundToInt32(Left));
		return FString::Printf(TEXT("%d hour%s"), Whole, Whole == 1 ? TEXT("") : TEXT("s"));
	};
	if (Sky->HasActiveEvent())
	{
		FString Copy = Named(ESky(uint8(Sky->ActiveWeatherEvent)), Sky->EventIntensity);
		Copy[0] = FChar::ToUpper(Copy[0]);
		return Copy + TEXT(", about ") + Hours(Sky->HoursLeft()) + TEXT(" more.");
	}
	if (Sky->SignStage != 0)
	{
		FString Copy = Named(ESky(uint8(Sky->NextEvent)), Sky->NextIntensity);
		Copy[0] = FChar::ToUpper(Copy[0]);
		return Copy + TEXT(" in about ") + Hours(Sky->HoursToNext()) + TEXT(".");
	}
	return Sky->bSpireTurns ? TEXT("Clear. The wind spire feels nothing for the next ten hours.")
		: TEXT("Clear. A wind spire on the grid would feel a storm ten hours ahead.");
}
