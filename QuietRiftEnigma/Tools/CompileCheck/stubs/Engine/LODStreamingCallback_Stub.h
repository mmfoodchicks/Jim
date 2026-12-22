// Real name FLODStreamingCallback; the page does not say which header owns it.
#pragma once
#include "CoreMinimal.h"
class UPrimitiveComponent; class UStreamableRenderAsset; enum class ELODStreamingCallbackResult_Stub : uint8;
using FLODStreamingCallback = TFunction<void(UPrimitiveComponent*, UStreamableRenderAsset*, ELODStreamingCallbackResult_Stub)>;
