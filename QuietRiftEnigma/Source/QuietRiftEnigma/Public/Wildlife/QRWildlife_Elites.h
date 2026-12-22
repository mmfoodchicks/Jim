#pragma once
#include "Wildlife/QREliteRules.h"
#include "Wildlife/QRWildlife_PillarbackHauler.h"
#include "Wildlife/QRWildlife_RidgeCourser.h"
#include "Wildlife/QRWildlife_SutureWisp.h"
#include "Wildlife/QRWildlife_TrenchDiggers.h"
#include "Wildlife/QRWildlife_VaneRippers.h"
#include "Wildlife/QRWildlife_VaultbackDray.h"
#include "QRWildlife_Elites.generated.h"

class UPointLightComponent;

// The elite kinds of six animals (encyclopedia 7.4). They live deep in the
// map, one per territory and for good (QREliteRules.h, AQRFaunaStreamer).
// Until they have bodies of their own they wear their parent's, bigger and
// in other colours.
//
// Numbers: where this game's parent differs from the bible's, the elite
// keeps the bible's ratio to its parent, not the bible's figure.

// The elite kind of a species, if it has one.
struct FQREliteKind
{
	const QRElites::FKind* Rules = nullptr;
	UClass* Cls = nullptr;
	static FQREliteKind Of(FName Parent);
};

// ANI_PILLARBACK_TITAN. Biotic heat glows in the cavities of its back. It
// takes no notice of you from a distance, and it does not run: come close or
// hurt it and it turns on you.
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlife_PillarbackTitan : public AQRWildlife_PillarbackHauler
{
	GENERATED_BODY()
public:
	AQRWildlife_PillarbackTitan();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Titan")
	TObjectPtr<UPointLightComponent> Heat;

	virtual bool ToleratesPerson(const APawn* Person, bool bHurtByThem) const override;
	virtual void OnThreatDetected_Implementation(AActor* Threat) override;
	virtual void OnDied_Implementation(AActor* Killer) override;

private:
	float HealthSeen = -1.0f;
};

// PRD_SUTURE_WISP_PRIME. Taller, harder to hurt, throws its filaments
// farther and more often, and sees you from farther off at night.
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlife_SutureWispPrime : public AQRWildlife_SutureWisp
{
	GENERATED_BODY()
public:
	AQRWildlife_SutureWispPrime();
	virtual bool SpeciesThink(AQRWildlifeAIController& Brain, float Now) override;
};

// PRD_VANE_RIPPERS_GALEPACK. Six to twelve that come from both sides at once.
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlife_RipperGalepack : public AQRWildlife_VaneRippers
{
	GENERATED_BODY()
public:
	AQRWildlife_RipperGalepack();
};

// PRD_TRENCH_DIGGERS_SAPPER. Two or three with bigger tooth collars.
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlife_DiggerSapper : public AQRWildlife_TrenchDiggers
{
	GENERATED_BODY()
public:
	AQRWildlife_DiggerSapper();
};

// ANI_RIDGE_COURSER_STORMLINE ("Gale"). The fastest thing you can ride, and
// the quickest to throw you.
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlife_CourserStormline : public AQRWildlife_RidgeCourser
{
	GENERATED_BODY()
public:
	AQRWildlife_CourserStormline();
};

// ANI_VAULTBACK_DRAY_BASTION ("Stonevault"). Carries 420 kg.
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlife_DrayBastion : public AQRWildlife_VaultbackDray
{
	GENERATED_BODY()
public:
	AQRWildlife_DrayBastion();
};
