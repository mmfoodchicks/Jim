#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "QRWildlifeMotionSet.generated.h"

class USkeletalMesh;
class UAnimSequence;

// One persisted, cookable set per species, built by qr_wildlife_setup.py.
// Keep the native class defaults free of machine-specific import names.
UCLASS(BlueprintType)
class QUIETRIFTENIGMA_API UQRWildlifeMotionSet : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, Category="Motion")
	TObjectPtr<USkeletalMesh> Body;
	UPROPERTY(EditAnywhere, Category="Motion")
	TObjectPtr<UAnimSequence> Idle;
	UPROPERTY(EditAnywhere, Category="Motion")
	TObjectPtr<UAnimSequence> Walk;
	UPROPERTY(EditAnywhere, Category="Motion")
	TObjectPtr<UAnimSequence> Run;
	UPROPERTY(EditAnywhere, Category="Motion")
	TObjectPtr<UAnimSequence> Death;
	UPROPERTY(EditAnywhere, Category="Motion")
	TObjectPtr<UAnimSequence> Graze;
	UPROPERTY(EditAnywhere, Category="Motion")
	TObjectPtr<UAnimSequence> Drink;
	UPROPERTY(EditAnywhere, Category="Motion")
	TObjectPtr<UAnimSequence> Pounce;
	UPROPERTY(EditAnywhere, Category="Motion")
	TObjectPtr<UAnimSequence> Rest;
	UPROPERTY(EditAnywhere, Category="Motion")
	TObjectPtr<UAnimSequence> Sleep;
	UPROPERTY(EditAnywhere, Category="Motion")
	TObjectPtr<UAnimSequence> Feed;
};
