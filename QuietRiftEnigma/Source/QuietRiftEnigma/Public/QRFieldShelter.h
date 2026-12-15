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
	static void Dress(AActor* Host);
	bool Covers(const FVector& Viewer) const;
protected:
	virtual void BeginPlay() override;
};
