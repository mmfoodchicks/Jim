#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "QRTerrainPreviewLibrary.generated.h"

class AActor;

// Editor-only bridge for qr_generate_heightmap.py. Never loaded in the game.
UCLASS()
class UQRTerrainPreviewLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// Height geometry only. The caller supplies the minimum grid corner in
	// centimetres, not the center of the region or the player's start.
	UFUNCTION(BlueprintCallable, Category = "Quiet Rift|Terrain")
	static AActor* ImportPreview(const FString& FilePath, int32 Resolution,
		FVector CornerCm, double QuadCm, const FString& Label);
};
