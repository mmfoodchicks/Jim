#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/WeakObjectPtrTemplates.h"
class UBodySetupCore;
struct FBodyInstanceCore { UE_STUB_STRUCT(FBodyInstanceCore) FBodyInstanceCore(); TWeakObjectPtr<UBodySetupCore> BodySetup; UPROPERTY() uint8 bSimulatePhysics:1; UPROPERTY() uint8 bOverrideMass:1; UPROPERTY() uint8 bEnableGravity:1; UPROPERTY() uint8 bUpdateKinematicFromSimulation:1; UPROPERTY() uint8 bAutoWeld:1; UPROPERTY() uint8 bStartAwake:1; UPROPERTY() uint8 bGenerateWakeEvents:1; UPROPERTY() uint8 bUpdateMassWhenScaleChanges:1; UPROPERTY() uint8 bGyroscopicTorqueEnabled:1; uint8 bDirtyMassProps:1; bool ShouldInstanceSimulatingPhysics() const; };
