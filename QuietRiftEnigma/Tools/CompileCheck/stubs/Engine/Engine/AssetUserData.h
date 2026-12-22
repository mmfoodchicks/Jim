#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
class UAssetUserData : public UObject { UE_STUB_CLASS(UAssetUserData, UObject) UAssetUserData(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); virtual void Draw(class FPrimitiveDrawInterface* PDI, const class FSceneView* View) const; virtual void PostEditChangeOwner(); };
