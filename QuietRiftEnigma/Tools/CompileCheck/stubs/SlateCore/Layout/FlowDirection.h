#pragma once
#include "CoreMinimal.h"
enum class EFlowDirection : uint8 { LeftToRight, RightToLeft };
enum class EFlowDirectionPreference : uint8 { Inherit, Culture, LeftToRight, RightToLeft };
extern EFlowDirection GSlateFlowDirection;
