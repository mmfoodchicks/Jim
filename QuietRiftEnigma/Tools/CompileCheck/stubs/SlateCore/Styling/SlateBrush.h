#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "Layout/Margin.h"
#include "Rendering/SlateResourceHandle.h"
#include "Styling/SlateColor.h"
#include "Types/SlateBox2.h"
#include "Types/SlateVector2.h"
class FReferenceCollector;
namespace ESlateBrushDrawType { enum Type : int { NoDrawType, Box, Border, Image, RoundedBox }; }
namespace ESlateBrushTileType { enum Type : int { NoTile, Horizontal, Vertical, Both }; }
namespace ESlateBrushMirrorType { enum Type : int { NoMirror, Horizontal, Vertical, Both }; }
namespace ESlateBrushImageType { enum Type : int { NoImage, FullColor, Linear, Vector }; }
namespace ESlateBrushRoundingType { enum Type : int { FixedRadius, HalfHeightRadius }; }
struct FSlateBrushOutlineSettings
{
	UE_STUB_STRUCT(FSlateBrushOutlineSettings)
	FSlateBrushOutlineSettings(); FSlateBrushOutlineSettings(float InUniformRadius); FSlateBrushOutlineSettings(FVector4 InRadius); FSlateBrushOutlineSettings(const FSlateColor& InColor, float InWidth); FSlateBrushOutlineSettings(float InUniformRadius, const FSlateColor& InColor, float InWidth); FSlateBrushOutlineSettings(FVector4 InRadius, const FSlateColor& InColor, float InWidth);
	UPROPERTY() bool bUseBrushTransparency; UPROPERTY() FSlateColor Color; UPROPERTY() FVector4 CornerRadii; UPROPERTY() TEnumAsByte<enum ESlateBrushRoundingType::Type> RoundingType; UPROPERTY() float Width;
	bool operator==(const FSlateBrushOutlineSettings& Other) const;
};
struct alignas(8) FSlateBrushFixLayout {};
struct FSlateBrush : public FSlateBrushFixLayout
{
	UE_STUB_STRUCT(FSlateBrush)
	FSlateBrush(); virtual ~FSlateBrush() {}
	UPROPERTY() TEnumAsByte<enum ESlateBrushDrawType::Type> DrawAs; UPROPERTY() FDeprecateSlateVector2D ImageSize; UPROPERTY() TEnumAsByte<enum ESlateBrushImageType::Type> ImageType; UPROPERTY() FMargin Margin; UPROPERTY() TEnumAsByte<enum ESlateBrushMirrorType::Type> Mirroring; UPROPERTY() FSlateBrushOutlineSettings OutlineSettings; UPROPERTY() TEnumAsByte<enum ESlateBrushTileType::Type> Tiling;
	UPROPERTY() FSlateColor TintColor; uint8 bHasUObject_DEPRECATED:1; UPROPERTY() FLinearColor Tint_DEPRECATED;
	void AddReferencedObjects(FReferenceCollector& Collector, UObject* ReferencingObject); ESlateBrushDrawType::Type GetDrawType() const; UE::Slate::FDeprecateVector2DResult GetImageSize() const; ESlateBrushImageType::Type GetImageType() const; const FMargin& GetMargin() const; ESlateBrushMirrorType::Type GetMirroring() const;
	const FSlateResourceHandle& GetRenderingResource(UE::Slate::FDeprecateVector2DParameter LocalSize, float DrawScale) const; const FSlateResourceHandle& GetRenderingResource() const; const FName GetResourceName() const; UObject* GetResourceObject() const; ESlateBrushTileType::Type GetTiling() const; FLinearColor GetTint(const FWidgetStyle& InWidgetStyle) const; UE::Slate::FDeprecateBox2D GetUVRegion() const;
	bool HasUObject() const; void InvalidateResourceHandle(); bool IsDynamicallyLoaded() const; bool IsSet() const; void SetImageSize(UE::Slate::FDeprecateVector2DParameter InImageSize); void SetResourceObject(UObject* InResourceObject); void SetUVRegion(const FBox2D& InUVRegion); void SetUVRegion(const FBox2f& InUVRegion); void UnlinkColors(); static const FString UTextureIdentifier();
	bool operator!=(const FSlateBrush& Other) const; bool operator==(const FSlateBrush& Other) const;
protected:
	UPROPERTY() TObjectPtr<UObject> ResourceObject; UPROPERTY() FName ResourceName; UPROPERTY() FBox2f UVRegion; UPROPERTY() bool bIsDynamicallyLoaded;
	FSlateBrush(ESlateBrushDrawType::Type InDrawType, const FName InResourceName, const FMargin& InMargin, ESlateBrushTileType::Type InTiling, ESlateBrushImageType::Type InImageType, const UE::Slate::FDeprecateVector2DParameter& InImageSize, const FLinearColor& InTint = FLinearColor::White, UObject* InObjectResource = nullptr, bool bInDynamicallyLoaded = false);
	FSlateBrush(ESlateBrushDrawType::Type InDrawType, const FName InResourceName, const FMargin& InMargin, ESlateBrushTileType::Type InTiling, ESlateBrushImageType::Type InImageType, const UE::Slate::FDeprecateVector2DParameter& InImageSize, const TSharedRef<FLinearColor>& InTint, UObject* InObjectResource = nullptr, bool bInDynamicallyLoaded = false);
	FSlateBrush(ESlateBrushDrawType::Type InDrawType, const FName InResourceName, const FMargin& InMargin, ESlateBrushTileType::Type InTiling, ESlateBrushImageType::Type InImageType, const UE::Slate::FDeprecateVector2DParameter& InImageSize, const FSlateColor& InTint, UObject* InObjectResource = nullptr, bool bInDynamicallyLoaded = false);
private:
	FSlateResourceHandle ResourceHandle;
};
