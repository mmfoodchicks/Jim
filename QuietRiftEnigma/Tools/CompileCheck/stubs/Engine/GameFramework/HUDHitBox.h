#pragma once
#include "CoreMinimal.h"
class FCanvas;
class FHUDHitBox { public: FHUDHitBox(FVector2D InCoords, FVector2D InSize, const FName& InName, bool bInConsumesInput, int32 InPriority); bool Contains(FVector2D InCoords) const; void Draw(FCanvas* InCanvas, const FLinearColor& InColor) const; const FName& GetName() const; const bool ConsumesInput() const; const int32 GetPriority() const; private: FVector2D Coords; FVector2D Size; FName Name; bool bConsumesInput; int32 Priority; };
