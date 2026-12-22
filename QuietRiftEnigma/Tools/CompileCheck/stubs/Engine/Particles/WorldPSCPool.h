#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
class UParticleSystem; class UParticleSystemComponent;
enum class EPSCPoolMethod : uint8 { None, AutoRelease, ManualRelease, ManualRelease_OnComplete, FreeInPool };
