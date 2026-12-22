#pragma once
#include "CoreMinimal.h"
#include "Misc/Paths.h"
#include "Brushes/SlateDynamicImageBrush.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/ISlateStyle.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateColor.h"
#include "Styling/SlateWidgetStyle.h"
class FSlateStyleSet : public ISlateStyle
{
public:
	FSlateStyleSet(const FName& InStyleSetName); virtual ~FSlateStyleSet();
	virtual FString RootToContentDir(const FString& RelativePath, const TCHAR* Extension); virtual FString RootToContentDir(const WIDECHAR* RelativePath, const TCHAR* Extension); virtual FString RootToContentDir(const ANSICHAR* RelativePath, const TCHAR* Extension); virtual FString RootToContentDir(const FString& RelativePath); virtual FString RootToContentDir(const ANSICHAR* RelativePath);
	virtual FString RootToContentDir(const WIDECHAR* RelativePath); virtual FString RootToCoreContentDir(const ANSICHAR* RelativePath); virtual FString RootToCoreContentDir(const WIDECHAR* RelativePath); virtual FString RootToCoreContentDir(const FString& RelativePath); virtual FString RootToCoreContentDir(const ANSICHAR* RelativePath, const TCHAR* Extension);
	virtual FString RootToCoreContentDir(const WIDECHAR* RelativePath, const TCHAR* Extension); virtual FString RootToCoreContentDir(const FString& RelativePath, const TCHAR* Extension); virtual void SetContentRoot(const FString& InContentRootDir); virtual void SetCoreContentRoot(const FString& InCoreContentRootDir); void SetParentStyleName(const FName& InParentStyleName);
	virtual const FSlateBrush* GetBrush(const FName PropertyName, const ANSICHAR* Specifier, const ISlateStyle* RequestingStyle) const override; virtual const FLinearColor& GetColor(const FName PropertyName, const ANSICHAR* Specifier, const FLinearColor& DefaultValue, const ISlateStyle* RequestingStyle) const override; virtual FString GetContentRootDir() const override;
	virtual FSlateBrush* GetDefaultBrush() const override; virtual const TSharedPtr<FSlateDynamicImageBrush> GetDynamicImageBrush(const FName BrushTemplate, const ANSICHAR* Specifier, UTexture2D* TextureResource, const FName TextureName, const ISlateStyle* RequestingStyle) const override;
	virtual const TSharedPtr<FSlateDynamicImageBrush> GetDynamicImageBrush(const FName BrushTemplate, UTexture2D* TextureResource, const FName TextureName, const ISlateStyle* RequestingStyle) const override; virtual const TSharedPtr<FSlateDynamicImageBrush> GetDynamicImageBrush(const FName BrushTemplate, const FName TextureName, const ANSICHAR* Specifier, const ISlateStyle* RequestingStyle) const override;
	virtual TArray<FName> GetEntriesUsingBrush(const FName BrushName) const override; virtual float GetFloat(const FName PropertyName, const ANSICHAR* Specifier, float DefaultValue, const ISlateStyle* RequestingStyle) const override; virtual FSlateFontInfo GetFontStyle(const FName PropertyName, const ANSICHAR* Specifier) const override;
	virtual const FMargin& GetMargin(const FName PropertyName, const ANSICHAR* Specifier, const FMargin& DefaultValue, const ISlateStyle* RequestingStyle) const override; virtual const FSlateBrush* GetOptionalBrush(const FName PropertyName, const ANSICHAR* Specifier, const FSlateBrush* const DefaultBrush) const override; virtual void GetResources(TArray<const FSlateBrush*>& OutResources) const override;
	virtual const FSlateColor GetSlateColor(const FName PropertyName, const ANSICHAR* Specifier, const FSlateColor& DefaultValue, const ISlateStyle* RequestingStyle) const override; virtual const FSlateSound& GetSound(const FName PropertyName, const ANSICHAR* Specifier, const ISlateStyle* RequestingStyle) const override; virtual const FName& GetStyleSetName() const override;
	virtual UE::Slate::FDeprecateVector2DResult GetVector(const FName PropertyName, const ANSICHAR* Specifier, UE::Slate::FDeprecateVector2DParameter DefaultValue, const ISlateStyle* RequestingStyle) const override;
	template<typename BrushType> void Set(const FName PropertyName, BrushType* InBrush); template<typename DefinitionType, std::enable_if_t<std::is_base_of_v<FSlateWidgetStyle, DefinitionType>, int> = 0> void Set(const FName PropertyName, const DefinitionType& InStyleDefintion); void Set(const FName PropertyName, const float InFloat); void Set(const FName PropertyName, const FVector2D& InVector); void Set(const FName PropertyName, const FVector2f& InVector); void Set(const FName PropertyName, const UE::Slate::FDeprecateVector2DResult& InVector);
	void Set(const FName PropertyName, const FLinearColor& InColor); void Set(const FName PropertyName, const FColor& InColor); void Set(const FName PropertyName, const FSlateColor& InColor); void Set(const FName PropertyName, const FMargin& InMargin); void Set(FName PropertyName, const FSlateSound& InSound); void Set(FName PropertyName, const FSlateFontInfo& InFontInfo);
protected:
	const ISlateStyle* GetParentStyle() const; bool IsBrushFromFile(const FString& FilePath, const FSlateBrush* Brush); virtual void LogUnusedBrushResources(); virtual TSet<FName> GetStyleKeys() const override; virtual const FSlateWidgetStyle* GetWidgetStyleInternal(const FName DesiredTypeName, const FName StyleName, const FSlateWidgetStyle* DefaultStyle, bool bWarnIfNotFound) const override;
	virtual const TSet<FName>& GetWidgetStyleNames() const override; virtual void Log(ISlateStyle::EStyleMessageSeverity Severity, const FText& Message) const override; virtual void LogMissingResource(EStyleMessageSeverity Severity, const FText& Message, const FName& MissingResource) const override;
	virtual const TSharedPtr<FSlateDynamicImageBrush> MakeDynamicImageBrush(const FName BrushTemplate, UTexture2D* TextureResource, const FName TextureName) const override;
};
