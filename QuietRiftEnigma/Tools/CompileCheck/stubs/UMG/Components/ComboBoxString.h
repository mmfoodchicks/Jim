#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Fonts/SlateFontInfo.h"
#include "Layout/Margin.h"
#include "Styling/SlateColor.h"
#include "Styling/SlateTypes.h"
#include "Types/SlateEnums.h"
#include "Widgets/SWidget.h"
#include "Components/Widget.h"
class SBox; class STextBlock; template<typename OptionType> class SComboBox;
class UComboBoxString : public UWidget
{
	public:
		DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnSelectionChangedEvent, FString, SelectedItem, ESelectInfo::Type, SelectionType); DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnOpeningEvent);
	UE_STUB_CLASS(UComboBoxString, UWidget)
	UComboBoxString(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") bool bIsFocusable; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FMargin ContentPadding; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") bool EnableGamepadNavigationMode; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FSlateFontInfo Font;
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FSlateColor ForegroundColor; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") bool HasDownArrow; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FTableRowStyle ItemStyle; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") float MaxListHeight; UPROPERTY() FGenerateWidgetForString OnGenerateWidgetEvent;
	UPROPERTY() FOnOpeningEvent OnOpening; UPROPERTY() FOnSelectionChangedEvent OnSelectionChanged; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FScrollBarStyle ScrollBarStyle; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FComboBoxStyle WidgetStyle;
	UFUNCTION() void AddOption(const FString& Option); UFUNCTION() void ClearOptions(); UFUNCTION() void ClearSelection(); UFUNCTION() int32 FindOptionIndex(const FString& Option) const; FMargin GetContentPadding() const; const FSlateFontInfo& GetFont() const; FSlateColor GetForegroundColor() const; const FTableRowStyle& GetItemStyle() const; float GetMaxListHeight() const;
	UFUNCTION() FString GetOptionAtIndex(int32 Index) const; UFUNCTION() int32 GetOptionCount() const; const FScrollBarStyle& GetScrollBarStyle() const; UFUNCTION() int32 GetSelectedIndex() const; UFUNCTION() FString GetSelectedOption() const; const FComboBoxStyle& GetWidgetStyle() const; bool IsEnableGamepadNavigationMode() const; bool IsFocusable() const; bool IsHasDownArrow() const; UFUNCTION() bool IsOpen() const;
	UFUNCTION() void RefreshOptions(); UFUNCTION() bool RemoveOption(const FString& Option); void SetContentPadding(FMargin InPadding); void SetEnableGamepadNavigationMode(bool InEnableGamepadNavigationMode); void SetHasDownArrow(bool InHasDownArrow); void SetItemStyle(const FTableRowStyle& InItemStyle); void SetMaxListHeight(float InMaxHeight); UFUNCTION() void SetSelectedIndex(const int32 Index);
	UFUNCTION() void SetSelectedOption(FString Option); void SetWidgetStyle(const FComboBoxStyle& InWidgetStyle); virtual void ReleaseSlateResources(bool bReleaseChildren) override; virtual void PostInitProperties() override; virtual void PostLoad() override; virtual void Serialize(FArchive& Ar) override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif
protected:
	virtual TSharedRef<SWidget> HandleGenerateWidget(TSharedPtr<FString> Item) const; virtual void HandleOpening(); virtual void HandleSelectionChanged(TSharedPtr<FString> Item, ESelectInfo::Type SelectionType); void InitFont(FSlateFontInfo InFont); void InitForegroundColor(FSlateColor InForegroundColor); void InitIsFocusable(bool InIsFocusable); void InitScrollBarStyle(const FScrollBarStyle& InScrollBarStyle);
	void UpdateOrGenerateWidget(TSharedPtr<FString> Item); virtual TSharedRef<SWidget> RebuildWidget() override; TArray<TSharedPtr<FString>> Options; TSharedPtr<SComboBox<TSharedPtr<FString>>> MyComboBox; TSharedPtr<SBox> ComboBoxContent; TWeakPtr<STextBlock> DefaultComboBoxContent; TSharedPtr<FString> CurrentOptionPtr;
private:
	UPROPERTY() TArray<FString> DefaultOptions; UPROPERTY() FString SelectedOption;
};
