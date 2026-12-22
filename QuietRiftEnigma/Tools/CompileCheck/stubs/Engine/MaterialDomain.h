#pragma once
#include "CoreMinimal.h"
enum EMaterialDomain : int { MD_Surface, MD_DeferredDecal, MD_LightFunction, MD_Volume, MD_PostProcess, MD_UI, MD_RuntimeVirtualTexture, MD_MAX };
FString MaterialDomainString(EMaterialDomain MaterialDomain);
