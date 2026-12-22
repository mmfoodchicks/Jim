#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
namespace ERootMotionRootLock { enum Type : int { RefPose, AnimFirstFrame, Zero }; }
namespace ERootMotionMode { enum Type : int { NoRootMotionExtraction, IgnoreRootMotion, RootMotionFromEverything, RootMotionFromMontagesOnly }; }
enum class ETransitionRequestQueueMode : uint8 { Shared, Unique }; enum class ETransitionRequestOverwriteMode : uint8 { Append, Ignore, Overwrite };
enum EAdditiveBasePoseType : int { ABPT_None, ABPT_RefPose, ABPT_AnimScaled, ABPT_AnimFrame, ABPT_LocalAnimFrame, ABPT_MAX };
