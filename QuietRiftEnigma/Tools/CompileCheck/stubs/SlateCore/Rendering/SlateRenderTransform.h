#pragma once
#include "CoreMinimal.h"
#include "Math/TransformCalculus2D.h"
#include "Rendering/SlateLayoutTransform.h"
typedef FTransform2D FSlateRenderTransform;
FSlateRenderTransform Concatenate(const FSlateLayoutTransform& LHS, const FSlateRenderTransform& RHS); FSlateRenderTransform Concatenate(const FSlateRenderTransform& LHS, const FSlateLayoutTransform& RHS); FSlateRenderTransform Concatenate(const FSlateRenderTransform& LHS, const FSlateRenderTransform& RHS); FSlateLayoutTransform Concatenate(const FSlateLayoutTransform& LHS, const FSlateLayoutTransform& RHS);
