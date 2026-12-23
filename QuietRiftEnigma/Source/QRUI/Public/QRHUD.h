#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "QRHUD.generated.h"

class UQRSurvivalWidget;
class UQRInventoryWidget;
class UQRResearchWidget;
class UQRColonyReportWidget;
class UQRRaidAlertWidget;
class UQRCodexWidget;
class UQRCrosshairWidget;
class UQRDebugOverlayWidget;

// One on-screen toast line (PushNotification). Plain struct: the HUD
// draws these itself, nothing reflects them.
struct FQRHUDToast
{
	FString Text;
	double  ExpireRealTime = 0.0;
	bool    bWarning = false;
};

// Central HUD actor — owns and controls all UMG widget layers
UCLASS(BlueprintType, Blueprintable)
class QRUI_API AQRHUD : public AHUD
{
	GENERATED_BODY()

public:
	AQRHUD();

	// ── Widget Classes (assign in BP subclass) ─
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Widgets")
	TSubclassOf<UUserWidget> SurvivalWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Widgets")
	TSubclassOf<UUserWidget> InventoryWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Widgets")
	TSubclassOf<UUserWidget> ResearchWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Widgets")
	TSubclassOf<UUserWidget> ColonyReportWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Widgets")
	TSubclassOf<UUserWidget> RaidAlertWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Widgets")
	TSubclassOf<UUserWidget> CodexWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Widgets")
	TSubclassOf<UUserWidget> CrosshairWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Widgets")
	TSubclassOf<UUserWidget> DebugOverlayWidgetClass;

	// ── Runtime Widget Refs ───────────────────
	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets")
	TObjectPtr<UUserWidget> SurvivalWidget;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets")
	TObjectPtr<UUserWidget> InventoryWidget;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets")
	TObjectPtr<UUserWidget> ResearchWidget;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets")
	TObjectPtr<UUserWidget> ColonyReportWidget;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets")
	TObjectPtr<UUserWidget> RaidAlertWidget;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets")
	TObjectPtr<UUserWidget> CodexWidget;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets")
	TObjectPtr<UUserWidget> CrosshairWidget;

	// ── State ─────────────────────────────────
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	bool bInventoryOpen = false;

	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	bool bResearchOpen = false;

	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	bool bCodexOpen = false;

	// ── Interface ────────────────────────────
	UFUNCTION(BlueprintCallable, Category = "HUD")
	void ToggleInventory();

	UFUNCTION(BlueprintCallable, Category = "HUD")
	void ToggleResearch();

	UFUNCTION(BlueprintCallable, Category = "HUD")
	void ToggleCodex();

	UFUNCTION(BlueprintCallable, Category = "HUD")
	void ShowRaidAlert(float ThreatScore);

	UFUNCTION(BlueprintCallable, Category = "HUD")
	void HideRaidAlert();

	UFUNCTION(BlueprintCallable, Category = "HUD")
	void ShowDebugOverlay(bool bShow);

	// "[F] Gather Smokebark Tree" under the crosshair while the player
	// looks at something usable. QRCharacter::ScanForInteractable calls
	// it on focus change. Drawn natively unless bDrawNativePrompt is off.
	// bShowKey=false drops the "[F]" when nothing can be done (a node
	// picked clean).
	UFUNCTION(BlueprintCallable, Category = "HUD")
	void ShowInteractionPrompt(FText ActionText, FText TargetName, bool bShowKey = true);

	UFUNCTION(BlueprintCallable, Category = "HUD")
	void HideInteractionPrompt();
	bool IsPrompting() const { return !InteractPrompt.IsEmpty(); }   // something under the crosshair answers F
	void SetGatherFocus(bool bFocused) { bGatherFocus=bFocused; }

	// The mark in the middle of the screen. SpreadDegrees is the cone of the
	// gun in hand (four lines that open and close with it); below zero is a
	// plain dot, red and glowing for a red dot sight. AQRCharacter pushes it
	// every frame. A CrosshairWidgetClass replaces it.
	void SetReticle(bool bShow, float SpreadDegrees, bool bRedDot=false)
	{
		bReticle=bShow; ReticleSpread=SpreadDegrees; bReticleRedDot=bRedDot;
	}

	// Something hit this player from there: a mark on that side of the middle
	// of the screen, which turns with the view and fades (QRHitSide.h).
	void NoteHit(const FVector& From, float Amount);

	// Notification system for transient on-screen messages. Drawn by the
	// HUD itself (top-centre, newest last) so toasts show without any WBP;
	// a designer HUD can turn bDrawNativeToasts off and render its own.
	UFUNCTION(BlueprintCallable, Category = "HUD")
	void PushNotification(FText Message, float Duration = 5.0f, bool bIsWarning = false);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Toasts")
	bool bDrawNativeToasts = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Prompt")
	bool bDrawNativePrompt = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Prompt")
	bool bDrawNativeReticle = true;

	// Most toasts kept on screen at once; the oldest drops first.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Toasts",
		meta = (ClampMin = "1", ClampMax = "12"))
	int32 MaxToasts = 5;

	virtual void BeginPlay() override;
	virtual void DrawHUD() override;
	void SetBuildReadout(const FString& Label, const FString& Status, const FString& Cost, bool bReady)
	{
		BuildLabel=Label;
		BuildStatus=Status;
		BuildCost=Cost;
		bBuildReady=bReady;
	}
	void SetStudyReadout(const FString& Label, float Progress)
	{
		StudyLabel = Label;
		StudyProgress = Progress;
	}

private:
	// UI-11: was a function-static TObjectPtr — invisible to GC and kept
	// across PIE sessions, so the next session called RemoveFromParent on
	// a dead widget.
	UPROPERTY()
	TObjectPtr<UUserWidget> DebugOverlayWidget = nullptr;

	TArray<FQRHUDToast> Toasts;
	bool bGatherFocus=false;
	bool bReticle=false;
	float ReticleSpread=-1.f;
	bool bReticleRedDot=false;
	void DrawReticle();
	struct FHitMark { FVector From=FVector::ZeroVector; double At=0.0; float Weight=0.f; };
	TArray<FHitMark> HitMarks;
	void DrawHitMarks();
	FString BuildLabel, BuildStatus, BuildCost;
	bool bBuildReady=false;
	FString StudyLabel;
	float StudyProgress = 0.f;
	FText InteractPrompt;   // empty = hidden

	UUserWidget* CreateAndAddWidget(TSubclassOf<UUserWidget> WidgetClass, int32 ZOrder = 0);
};
