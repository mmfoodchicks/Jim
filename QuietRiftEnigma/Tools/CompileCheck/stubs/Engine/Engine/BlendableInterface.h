#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Interface.h"
class FSceneView;
enum EBlendableLocation : int { BL_SceneColorAfterTonemapping, BL_SceneColorAfterDOF, BL_SceneColorBeforeDOF, BL_ReplacingTonemapper, BL_SSRInput, BL_SceneColorBeforeBloom, BL_TranslucencyAfterDOF, BL_MAX };
class UBlendableInterface : public UInterface { UE_STUB_CLASS(UBlendableInterface, UInterface) UBlendableInterface(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); };
class IBlendableInterface { UE_STUB_INTERFACE(BlendableInterface) virtual void OverrideBlendableSettings(class FSceneView& View, float Weight) const; };
