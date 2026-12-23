#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "QRDeathScreenWidget.generated.h"

class UProgressBar;
class UBorder;
class UTextBlock;

/**
 * Full-screen death overlay: fading status, progress and a
 * countdown to respawn. Constructed programmatically so no UMG asset
 * is required.
 *
 * Lifetime: AQRGameMode::HandlePlayerDied creates one, calls
 * StartCountdown(RespawnSeconds) to start the countdown, then removes it
 * when the timer fires, before reviving the same pawn.
 *
 * Designer can subclass to swap in a polished WBP layout.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRDeathScreenWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UQRDeathScreenWidget(const FObjectInitializer& OI);

	// Begin the countdown. RespawnSeconds drives the ticking number;
	// the widget self-updates and stops at 0 (game mode handles the
	// actual respawn, this is purely cosmetic).
	UFUNCTION(BlueprintCallable, Category = "QR|UI")
	void StartCountdown(float RespawnSeconds, bool bFallen = false);

	// Down, and a friend is there: how long it takes them. An empty name = nobody now, Left seconds to go.
	void ShowHelp(const FString& Name, float Seconds, float Left);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& InGeometry, float DeltaTime) override;

private:
	UPROPERTY()
	TObjectPtr<UBorder> FadeBorder = nullptr;

	UPROPERTY()
	TObjectPtr<UProgressBar> RecoveryBar = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> CountdownText = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> Heading = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> Title = nullptr;

	void TickDown(float DeltaTime, int32 Seconds);
	bool bDown = false;       // a friend may still come (co-op)
	FString HelperName;
	float GiveUpHeld = 0.f;
	bool bKeyCameUp = false;     // since this screen is up
	double StartTime = 0.;
	float Duration = 0.f;
	int32 LastSeconds = -1;
};
