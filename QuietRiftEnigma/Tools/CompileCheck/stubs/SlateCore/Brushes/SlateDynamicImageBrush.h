#pragma once
#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
class UTexture2D; class UTexture2DDynamic;
struct FSlateDynamicImageBrush : public FSlateBrush, public TSharedFromThis<FSlateDynamicImageBrush>
{
	FSlateDynamicImageBrush(UTexture2D* InTexture, const UE::Slate::FDeprecateVector2DParameter& InImageSize, const FName InTextureName, const FLinearColor& InTint = FLinearColor(1, 1, 1, 1), ESlateBrushTileType::Type InTiling = ESlateBrushTileType::NoTile, ESlateBrushImageType::Type InImageType = ESlateBrushImageType::FullColor);
	FSlateDynamicImageBrush(UTexture2DDynamic* InTexture, const UE::Slate::FDeprecateVector2DParameter& InImageSize, const FName InTextureName, const FLinearColor& InTint = FLinearColor(1, 1, 1, 1), ESlateBrushTileType::Type InTiling = ESlateBrushTileType::NoTile, ESlateBrushImageType::Type InImageType = ESlateBrushImageType::FullColor);
	FSlateDynamicImageBrush(const FName InTextureName, const UE::Slate::FDeprecateVector2DParameter& InImageSize, const FLinearColor& InTint = FLinearColor(1, 1, 1, 1), ESlateBrushTileType::Type InTiling = ESlateBrushTileType::NoTile, ESlateBrushImageType::Type InImageType = ESlateBrushImageType::FullColor);
	static TSharedPtr<FSlateDynamicImageBrush> CreateWithImageData(const FName InTextureName, const UE::Slate::FDeprecateVector2DParameter& InImageSize, const TArray<uint8>& InImageData, const FLinearColor& InTint = FLinearColor(1, 1, 1, 1), ESlateBrushTileType::Type InTiling = ESlateBrushTileType::NoTile, ESlateBrushImageType::Type InImageType = ESlateBrushImageType::FullColor);
	void ReleaseResource(); virtual ~FSlateDynamicImageBrush();
private:
	bool bIsInitalized; bool bRemoveResourceFromRootSet; void ReleaseResourceInternal();
};
