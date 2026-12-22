#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "GameFramework/Actor.h"
class UBillboardComponent; class UTexture2D;
class AInfo : public AActor
{
	UE_STUB_CLASS(AInfo, AActor)
	AInfo(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	virtual bool IsLevelBoundsRelevant() const override;
#if WITH_EDITORONLY_DATA
	UBillboardComponent* GetSpriteComponent() const;
private:
	UPROPERTY() TObjectPtr<class UBillboardComponent> SpriteComponent;
#endif
};
