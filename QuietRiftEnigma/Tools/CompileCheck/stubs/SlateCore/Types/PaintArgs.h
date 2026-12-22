#pragma once
#include "CoreMinimal.h"
#include "Types/SlateVector2.h"
class FHittestGrid; class ICustomHitTestPath; class SWidget;
class FPaintArgs
{
public:
	FPaintArgs(const SWidget* PaintParent, FHittestGrid& InRootHittestGrid, UE::Slate::FDeprecateVector2DParameter InWindowOffset, double InCurrentTime, float InDeltaTime); FPaintArgs(const SWidget* PaintParent, FHittestGrid& InRootHittestGrid, FHittestGrid& InCurrentHitTestGrid, UE::Slate::FDeprecateVector2DParameter InWindowOffset, double InCurrentTime, float InDeltaTime);
	double GetCurrentTime() const; bool GetDeferredPaint() const; float GetDeltaTime() const; FHittestGrid& GetHittestGrid() const; bool GetInheritedHittestability() const; const SWidget* GetPaintParent() const; UE::Slate::FDeprecateVector2DResult GetWindowToDesktopTransform() const; FPaintArgs InsertCustomHitTestPath(const SWidget* Widget, TSharedRef<ICustomHitTestPath> CustomHitTestPath) const;
	void SetDeferredPaint(bool InDeferredPaint); void SetInheritedHittestability(bool InInheritedHittestability); FPaintArgs WithNewHitTestGrid(FHittestGrid& NewHitTestGrid) const; FPaintArgs WithNewParent(const SWidget* PaintParent) const;
private:
	uint8 bDeferredPainting:1; uint8 bInheritedHittestability:1; FHittestGrid& CurrentGrid; double CurrentTime; float DeltaTime; const SWidget* PaintParentPtr; FHittestGrid& RootGrid; FVector2f WindowOffset;
};
