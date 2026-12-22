#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
enum class ENCPoolMethod : uint8 { None, AutoRelease, ManualRelease, ManualRelease_OnComplete, FreeInPool };
