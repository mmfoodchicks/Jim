#include "QRNoise.h"
#include "QRFieldEffects.h"
#include "QRNoiseRules.h"
#include "QRCarriedLightComponent.h"
#include "QRCharacter.h"
#include "QRCrashSiteActor.h"
#include "QRDragSled.h"
#include "QRFramePiece.h"
#include "QRGameState.h"
#include "QRInventoryComponent.h"
#include "QRMath.h"
#include "QRMountHusbandryComponent.h"
#include "QRUISound.h"
#include "QRSky.h"
#include "QRWeatherComponent.h"
#include "QRWorldGenSubsystem.h"
#include "CollisionQueryParams.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInterface.h"
#include "PhysicalMaterials/PhysicalMaterial.h"

namespace QRNoiseLocal
{
	static_assert(uint8(QRFootRules::ESurface::Concrete) == uint8(EQRFootSurface::Concrete)
		&& uint8(QRFootRules::ESurface::Leaves) == uint8(EQRFootSurface::Leaves)
		&& uint8(QRFootRules::ESurface::Metal) == uint8(EQRFootSurface::Metal)
		&& uint8(QRFootRules::ESurface::Wood) == uint8(EQRFootSurface::Wood),
		"QRFootRules::ESurface must stay in EQRFootSurface's order");
	static_assert(uint8(QRNoiseRules::EWeather::DustStorm) == uint8(EQRWeatherEvent::DustStorm)
		&& uint8(QRNoiseRules::EWeather::AcidRain) == uint8(EQRWeatherEvent::AcidRain)
		&& uint8(QRNoiseRules::EWeather::VentEruption) == uint8(EQRWeatherEvent::VentEruption)
		&& uint8(QRNoiseRules::EWeather::MagneticStorm) == uint8(EQRWeatherEvent::MagneticStorm),
		"QRNoiseRules::EWeather must stay in EQRWeatherEvent's order");

	// The case is kept on purpose: the rule reads CamelCase words.
	static bool Named(FName Name, EQRFootSurface& Out)
	{
		const QRFootRules::ESurface Found = QRFootRules::FromName(TCHAR_TO_UTF8(*Name.ToString()));
		if (Found == QRFootRules::ESurface::None) return false;
		Out = EQRFootSurface(uint8(Found));
		return true;
	}

	// Ground, pack, sled and weather for one person. Every animal in earshot
	// asks four times a second and the HUD asks every frame, so the answer
	// (one trace) is kept for a quarter of a second.
	struct FAround
	{
		TWeakObjectPtr<const AActor> Who;
		double At = 0.0;
		float Mult = 1.0f;
	};
	static TArray<FAround> Known;

	static float Around(const AQRCharacter& Person, const ACharacter* Steps, bool bRiding)
	{
		const UWorld* World = Person.GetWorld();
		if (!World) return 1.0f;
		const double Now = World->GetTimeSeconds();
		FAround* Mine = Known.FindByPredicate([&Person](const FAround& Entry) { return Entry.Who.Get() == &Person; });
		if (Mine && Now >= Mine->At && Now - Mine->At < 0.25) return Mine->Mult;
		if (!Mine)
		{
			Known.RemoveAll([](const FAround& Entry) { return !Entry.Who.IsValid(); });
			Mine = &Known.AddDefaulted_GetRef();
			Mine->Who = &Person;
		}
		Mine->At = Now;
		Mine->Mult = Steps ? QRNoiseRules::Surface(QRFootRules::ESurface(uint8(QRNoise::SurfaceUnder(*Steps)))) : 1.0f;
		if (!bRiding)
		{
			if (const UQRInventoryComponent* Pack = Person.Inventory)
				Mine->Mult *= QRNoiseRules::Load(UQRMath::EncumbranceRatio(Pack->GetCurrentWeightKg(), Pack->MaxCarryWeightKg));
			const AQRDragSled* Sled = AQRDragSled::DraggedBy(&Person);
			Mine->Mult *= QRNoiseRules::Sled(Sled ? Sled->Share() : -1.0f);
		}
		const AQRGameState* State = World->GetGameState<AQRGameState>();
		if (const UQRWeatherComponent* Sky = State ? State->Weather.Get() : nullptr)
			Mine->Mult *= QRNoiseRules::Weather(QRNoiseRules::EWeather(uint8(Sky->ActiveWeatherEvent)), Sky->EventIntensity);
		return Mine->Mult;
	}

	struct FBlow
	{
		TWeakObjectPtr<const AActor> By;
		double At = 0.0;
		float Cm = 0.0f;
	};
	static TArray<FBlow> Blows;

	static float BlowNow(const AActor* By)
	{
		const FBlow* Last = Blows.FindByPredicate([By](const FBlow& Entry) { return Entry.By.Get() == By; });
		const UWorld* World = Last && By ? By->GetWorld() : nullptr;
		if (!World || World->GetTimeSeconds() < Last->At) return 0.0f;
		return QRNoiseRules::AfterBlow(Last->Cm, float(World->GetTimeSeconds() - Last->At));
	}
}

EQRFootSurface QRNoise::SurfaceUnder(const ACharacter& Walker)
{
	const UWorld* W = Walker.GetWorld();
	if (!W) return EQRFootSurface::Dirt;
	EQRFootSurface Found = EQRFootSurface::Dirt;

	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRFootstepTrace), /*bTraceComplex*/ true, &Walker);
	Query.bReturnPhysicalMaterial = true;
	const FVector Here = Walker.GetActorLocation();
	const double Reach = Walker.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 40.0;
	// The pawn channel: what holds the walker up, not what the crosshair finds
	// (a dropped item's pickup sphere blocks Visibility).
	if (W->LineTraceSingleByChannel(Hit, Here, Here - FVector(0.0, 0.0, Reach), ECC_Pawn, Query))
	{
		const UPhysicalMaterial* Physical = Hit.PhysMaterial.Get();
		if (Physical && Physical->SurfaceType != SurfaceType_Default)
			return QRUISound::SurfaceFromPhysMat(uint8(Physical->SurfaceType));

		const UPrimitiveComponent* Part = Hit.GetComponent();
		const UStaticMeshComponent* Solid = Cast<UStaticMeshComponent>(Part);
		const UStaticMesh* Shape = Solid ? Solid->GetStaticMesh() : nullptr;
		if (Shape && QRNoiseLocal::Named(Shape->GetFName(), Found)) return Found;
		const UMaterialInterface* Skin = Part ? Part->GetMaterial(0) : nullptr;
		if (Skin && QRNoiseLocal::Named(Skin->GetFName(), Found)) return Found;

		const AActor* Thing = Hit.GetActor();
		if (Cast<AQRFramePiece>(Thing)) return EQRFootSurface::Wood;
		if (Cast<AQRCrashSiteActor>(Thing)) return EQRFootSurface::Metal;
	}

	const UQRWorldGenSubsystem* Land = W->GetSubsystem<UQRWorldGenSubsystem>();
	if (Land && Land->bGenerated)
	{
		const QRFootRules::ESurface Ground =
			QRFootRules::FromBiome(TCHAR_TO_UTF8(*Land->GetBiomeAt(Here).ToString()));
		if (Ground != QRFootRules::ESurface::None) return EQRFootSurface(uint8(Ground));
	}
	return Found;
}

QRNoiseRules::EStance QRNoise::StanceOf(const APawn* Who)
{
	if (UQRMountHusbandryComponent::RiddenBy(Who)) return QRNoiseRules::EStance::Riding;
	const ACharacter* Walker = Cast<ACharacter>(Who);
	const AQRCharacter* Person = Cast<AQRCharacter>(Who);
	if (Person && Person->IsProne()) return QRNoiseRules::EStance::Prone;
	return Walker && Walker->bIsCrouched ? QRNoiseRules::EStance::Crouched : QRNoiseRules::EStance::Standing;
}

float QRNoise::HeardAtCm(const APawn* Who)
{
	if (!Who) return 0.0f;
	// Seated, a rider's own speed is nothing: the animal under them walks.
	const QRNoiseRules::EStance How = StanceOf(Who);
	const bool bRiding = How == QRNoiseRules::EStance::Riding;
	const AActor* Steps = bRiding ? Who->GetAttachParentActor() : Who;
	const AQRCharacter* Person = Cast<AQRCharacter>(Who);
	const QRNoiseRules::EPace Pace = QRNoiseRules::PaceOf(float(Steps->GetVelocity().Size2D()),
		Person && !bRiding && Person->bIsSprinting);
	return QRNoiseRules::HeardAt(Pace, How,
		Person ? QRNoiseLocal::Around(*Person, Cast<ACharacter>(Steps), bRiding) : 1.0f);
}

float QRNoise::NoticedAtCm(const APawn* Who, float LookCm)
{
	return QRNoiseRules::Noticed(LookCm * UQRCarriedLightComponent::SeenTimes(Who), HeardAtCm(Who), StanceOf(Who),
		QRSky::Sight(Who) * UQRFieldEffects::ShownShare(Who));
}

void QRNoise::Struck(const AActor* By, float RadiusCm)
{
	const APawn* Who = Cast<APawn>(By);
	const UWorld* World = Who ? Who->GetWorld() : nullptr;
	// Only their own HUD shows it.
	if (!World || RadiusCm <= QRNoiseLocal::BlowNow(Who) || !Who->IsPlayerControlled() || !Who->IsLocallyControlled()) return;
	QRNoiseLocal::Blows.RemoveAll([Who](const QRNoiseLocal::FBlow& Entry)
		{ return !Entry.By.IsValid() || Entry.By.Get() == Who; });
	QRNoiseLocal::FBlow& Now = QRNoiseLocal::Blows.AddDefaulted_GetRef();
	Now.By = Who;
	Now.At = World->GetTimeSeconds();
	Now.Cm = RadiusCm;
}

float QRNoise::MeterCm(const APawn* Who)
{
	return FMath::Max(HeardAtCm(Who), QRNoiseLocal::BlowNow(Who));
}
