#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRFieldShelter.generated.h"

UCLASS()
class QUIETRIFTENIGMA_API AQRFieldShelter : public AActor
{
	GENERATED_BODY()
public:
	AQRFieldShelter();
	static FName PieceId() { return TEXT("BLD_FIELD_SHELTER"); }
	static void Dress(AActor* Host, bool bBedroll=false);
	bool Covers(const FVector& Viewer) const;
protected:
	virtual void BeginPlay() override;
};

UCLASS()
class QUIETRIFTENIGMA_API AQRBedroll : public AQRFieldShelter
{
	GENERATED_BODY()
public:
	static FName BedrollId() { return TEXT("BLD_FIBRE_BEDROLL"); }
};
