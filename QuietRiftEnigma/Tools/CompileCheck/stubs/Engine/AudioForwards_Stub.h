// Names from the Audio namespace that the sound headers mention.
#pragma once
#include "CoreMinimal.h"
namespace Audio { struct FProxyDataInitParams; struct FQuartzQueueCommandData; class IProxyData; using FDeviceId = uint32; struct FParameterInterface; using FParameterInterfacePtr = TSharedPtr<FParameterInterface, ESPMode::ThreadSafe>; class IWaveTransformation; using FTransformationPtr = TUniquePtr<IWaveTransformation>; namespace EAudioMixerStreamDataFormat { enum Type : int; } }
