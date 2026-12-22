#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Components/ComboBoxString.h"
#include "QRCraftingWidget.generated.h"

class UVerticalBox;
class UBorder;
class UEditableTextBox;
class UScrollBox;
class UProgressBar;
class UTextBlock;
class UQRCraftingComponent;
class AQRCraftingBench;

// Widgets of one recipe row, refreshed at 4 Hz (inputs have/need, lock
// reason, Queue enabled). Owned by the widget tree; weak here.
struct FQRCraftRowRefs
{
	FName                     RecipeId;
	TWeakObjectPtr<UBorder> Stripe;
	int32 VisualState = -1;
	TWeakObjectPtr<UTextBlock> Name;
	TWeakObjectPtr<UTextBlock> Detail;
	TWeakObjectPtr<UButton>    Queue;
	TWeakObjectPtr<UTextBlock> Label;
};

/**
 * Crafting overlay for a bench OR the player's hands (B). Pure C++ UMG.
 *
 * 2026-12-11 rework: only recipes this station knows (researched) are
 * listed, grouped by what they make (Tools, Weapons, Materials, ...),
 * each with have/need per input. Unknown recipes are not listed; a
 * "Next to learn" footer names up to four research nodes that are in
 * reach and what they need (handle an item, bring a reference part,
 * research at the Research Bench). Creative mode lists everything.
 *
 *  The recipe pane scrolls separately from the live task and research notes.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRCraftingWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UQRCraftingWidget(const FObjectInitializer& OI);

	UFUNCTION(BlueprintCallable, Category = "QR|UI")
	void Bind(AQRCraftingBench* InBench);
	void ToggleFavorite(FName RecipeId);

	// Any crafting component (the player's HandCrafting). Its own
	// Input/OutputInventory must already be set.
	UFUNCTION(BlueprintCallable, Category = "QR|UI")
	void BindComponent(UQRCraftingComponent* InCrafting, const FText& InTitle);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key) override;
	virtual void NativeTick(const FGeometry& InGeometry, float DeltaTime) override;
	virtual void NativeDestruct() override;

private:
	// The host's refusals for this station (UQRCraftingComponent::OnNotice).
	void ListenForNotices();
	void HandleNotice(FName RecipeId, const FText& Message, bool bFailed);
	TWeakObjectPtr<UQRCraftingComponent> NoticeSource;
	FDelegateHandle NoticeHandle;
	FString NoticeText;
	double NoticeUntil = 0.0;

	UPROPERTY()
	TObjectPtr<AQRCraftingBench> Bench = nullptr;

	UPROPERTY()
	TObjectPtr<UQRCraftingComponent> Crafting = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> TitleText = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> CurrentTaskText = nullptr;

	UPROPERTY()
	TObjectPtr<UProgressBar> CurrentTaskBar = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> QueueCountText = nullptr;

	UPROPERTY()
	TObjectPtr<UScrollBox> RecipeList = nullptr;

	UPROPERTY()
	TObjectPtr<UButton> CancelButton = nullptr;

	UPROPERTY()
	TObjectPtr<UButton> ClearButton = nullptr;

	UPROPERTY()
	TObjectPtr<UButton> CloseButton = nullptr;

	UPROPERTY()
	TObjectPtr<UButton> BuildButton = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> FooterText = nullptr;

	TArray<FQRCraftRowRefs> RowRefs;

	float RefreshAccum = 0.0f;
	float RelistAccum = 0.0f;

	// Known-recipe count at the last list build; a research unlock while
	// the window is open changes it and the list rebuilds.
	int32 LastKnownCount = -1;

	int32 CountKnownRecipes() const;
	FString RecipeDisplayName(FName RecipeId) const;
	FString BuildLearnHints(int32& OutUnknownCount) const;
	void AddSectionHeader(const FString& Text);
	void AddInfoLine(const FString& Text, const FLinearColor& Color);

	void RebuildRecipeList();
	void RefreshDynamic();

	UPROPERTY()
	TObjectPtr<UEditableTextBox> Search = nullptr;

	UPROPERTY()
	TObjectPtr<UComboBoxString> Categories;
	UPROPERTY()
	TObjectPtr<UButton> ReadyButton;
	UPROPERTY()
	TObjectPtr<UButton> FavoritesButton;

	// Taking things apart: at the four benches that do it, a button turns the
	// recipe list into a list of the player's own pack, each thing with what
	// would come out of it (QRDismantle.h).
	UPROPERTY() TObjectPtr<UButton> ApartButton = nullptr;
	bool bApart = false;
	uint32 PackSeen = 0;   // PackState() at the last list build
	UFUNCTION() void ToggleApart();
	void ShowApart(bool bOn);
	void RebuildApartList();
	const class UQRInventoryComponent* PlayerPack() const;
	uint32 PackState() const;

	TSet<FName> Favorites;
	TSet<FName> Ready;
	TArray<FString> CategoryNames;
	FString SelectedCategory;
	bool bUpdatingCategories = false;
	bool bOnlyReady = false;
	bool bOnlyFavorites = false;
	UFUNCTION() void ChooseCategory(FString Value, ESelectInfo::Type Method);
	UFUNCTION() void ToggleReady();
	UFUNCTION() void ToggleFavorites();
	void ApplyFilters();
	FString SearchTerm;
	UFUNCTION() void HandleSearch(const FText& Value);
	// Stations with a fire: how long it will burn, and a button that burns
	// one piece of the best fuel in the player's pack. Hidden elsewhere.
	UPROPERTY() TObjectPtr<UTextBlock> FuelText = nullptr;
	// Electric power: powered / brownout / no power, and what to do.
	UPROPERTY() TObjectPtr<UTextBlock> PowerText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FuelButtonText = nullptr;
	UPROPERTY() TObjectPtr<UButton> FuelButton = nullptr;
	UFUNCTION() void HandleAddFuel();
	void RefreshFuel();
	// Remnant Printer: is the stabilizer in it, and the button that bolts it
	// in or takes it out. Hidden elsewhere.
	UPROPERTY() TObjectPtr<UTextBlock> StabilizerText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> StabilizerButtonText = nullptr;
	UPROPERTY() TObjectPtr<UButton> StabilizerButton = nullptr;
	UFUNCTION() void HandleStabilizer();
	void RefreshStabilizer();

	UFUNCTION() void HandleCancel();
	UFUNCTION() void HandleClear();
	UFUNCTION() void HandleClose();
	UFUNCTION() void HandleBuild();

	UButton* MakeQueueRow(const FName& RecipeId, const FString& DisplayName);
	// One card of the list: icon, name, seconds, an optional pin and a button
	// that sends Request to the station.
	FQRCraftRowRefs MakeCard(const class UQRItemDefinition* Shown, const FString& DisplayName, float Seconds,
		FName Request, bool bPin);

	// "Plate Panel 1/2 · Fastener Set 0/1" plus the lock reason, if any.
	FString BuildRecipeDetail(FName RecipeId, bool& bOutAvailable) const;
	void RefreshRows();
};

/**
 * Internal helper button that remembers which recipe it represents,
 * so the OnClicked handler knows what to queue.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRRecipeQueueButton : public UButton
{
	GENERATED_BODY()

public:
	UQRRecipeQueueButton();

	UPROPERTY()
	FName RecipeId;

	UPROPERTY()
	TWeakObjectPtr<UQRCraftingComponent> TargetComp;

	UPROPERTY()
	TWeakObjectPtr<UQRCraftingWidget> FavoriteOwner;

	UFUNCTION()
	void HandleClicked();
};
