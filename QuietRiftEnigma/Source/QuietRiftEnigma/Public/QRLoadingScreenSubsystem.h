#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "QRLoadingScreenTypes.h"
#include "QRLoadingScreenSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FQROnLoadingScreenEvent);

/**
 * Full-screen loading screen that survives map travel (LOADING_SCREEN_DESIGN.md).
 *
 * Owned by the game instance, so world teardown never destroys it. The
 * programmatic UMG widget sits on the game viewport through
 * UGameViewportClient::AddViewportWidgetContent(Widget->TakeWidget(), ZOrder)
 * and is removed explicitly (the CommonLoadingScreen pattern).
 *
 *  - Menus call TravelToMap(): screen up, async package preload with a real
 *    progress bar, then OpenLevel (plus a MoviePlayer screen in standalone /
 *    packaged builds only, never in PIE / editor).
 *  - AQRGameMode's world-build pipeline calls BeginLoading(), declares its
 *    weighted stages, reports progress per stage and finally RequestReveal().
 *  - Progress only moves forward; every exit path restores world rendering.
 *
 * FROZEN CONTRACT: the PUBLIC section below is shared by the UI track and the
 * world-build track. Change it only through the design doc. The private
 * section belongs to the UI track.
 */
UCLASS(Config = Game)
class QUIETRIFTENIGMA_API UQRLoadingScreenSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	// World context -> world -> game instance -> this subsystem. Null-safe.
	static UQRLoadingScreenSubsystem* Get(const UObject* WorldContextObject);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ── Travel (menus) ───────────────────────────────────────────
	// BeginLoading(Reason), stage Travel, LoadPackageAsync(LongPackageName)
	// with GetAsyncLoadPercentage driving [0, TravelProgressShare], then
	// OpenLevel(LongPackageName, absolute, Options) on the next ticker tick.
	// The initiating menu supplies a weak callback to restore its input
	// if travel aborts. Re-entrant requests do not replace that callback.
	void TravelToMap(const FString& LongPackageName, const FString& Options, EQRLoadReason Reason,
		FSimpleDelegate OnFailure = FSimpleDelegate());

	// ── Loading screen (world build) ─────────────────────────────
	// Show the screen (now, or on the next tick if no viewport yet),
	// suppress world rendering and CLAIM it for this world. Already
	// loading (travel): only claims; the original reason is kept.
	void BeginLoading(EQRLoadReason Reason);

	// Start a new phase: the weighted stages map into [end of the previous
	// phase (0 if none), 100%]. The first stage becomes current.
	void SetStagePlan(const TArray<FQRLoadStageDesc>& Stages);

	// Make StageId current (earlier planned stages count as done; going
	// backwards is ignored and logged). An id not in the plan is appended
	// with Weight (< 0 means 1) and made current. A non-empty Label
	// replaces the stage line.
	void SetStage(FName StageId, const FText& Label = FText::GetEmpty(), float Weight = -1.0f);

	// Fraction of the current stage, clamped to 0..1, forward-only.
	void SetStageProgress(float Fraction01);

	// Small sub-line under the stage line ("Wildlife 120 / 384"); empty hides it.
	void SetStageDetail(const FText& Detail);

	// Current stage done; the next planned stage (if any) becomes current.
	void AdvanceStage();

	// GameViewportClient->bDisableWorldRendering while loading. Restored to
	// false at reveal START, CancelLoading, Deinitialize and the watchdog.
	void SetWorldRenderingSuppressed(bool bSuppressed);

	// Bar to 100%, world rendering on, OnRevealStarted, hold, fade out,
	// remove from the viewport, OnRevealed. No-op when not loading.
	UFUNCTION(BlueprintCallable, Category = "QR|Loading")
	void RequestReveal();

	// Remove immediately: no fade, no OnRevealed (travel failure, teardown).
	void CancelLoading();

	// ── Co-op join ───────────────────────────────────────────────
	// Direct address only (QRJoinAddress.h); no online service. Starts
	// connecting and returns true, or returns false with a line for the
	// player. The loading screen appears once the host answers and the
	// map load begins; until then the menu stays up so Cancel works.
	bool JoinSession(const FString& TypedAddress, const FString& PlayerName, FString& OutError);
	void CancelJoin();
	bool IsJoining() const { return bJoinPending; }

	// Why the last join failed or the session ended ("Lost the connection
	// to the host..."). Empty when there is nothing to say; reading it
	// clears it. The main menu shows it.
	FText ConsumeSessionNotice();

	// Fired when a notice arrives while a menu is already on screen.
	FSimpleMulticastDelegate OnSessionNotice;

	// ── Queries ──────────────────────────────────────────────────
	// True from BeginLoading / TravelToMap until the widget is removed.
	UFUNCTION(BlueprintPure, Category = "QR|Loading")
	bool IsLoading() const;

	bool IsRevealing() const;
	bool IsTravelInProgress() const;
	EQRLoadReason GetLoadReason() const;

	// Bar value shown on screen, 0..1, never decreases during one load.
	float GetDisplayedProgress() const;

	FName GetCurrentStageId() const;

	// Bar reached 100% and the fade began (world rendering is back on).
	UPROPERTY(BlueprintAssignable, Category = "QR|Loading")
	FQROnLoadingScreenEvent OnRevealStarted;

	// Fade finished; the widget is off the viewport.
	UPROPERTY(BlueprintAssignable, Category = "QR|Loading")
	FQROnLoadingScreenEvent OnRevealed;

	// ── Tunables ([/Script/QuietRiftEnigma.QRLoadingScreenSubsystem] in DefaultGame.ini)
	// Share of the bar the travel phase (map preload) fills.
	UPROPERTY(Config)
	float TravelProgressShare = 0.15f;

	UPROPERTY(Config)
	float RevealHoldSeconds = 0.35f;

	UPROPERTY(Config)
	float FadeOutSeconds = 0.75f;

	UPROPERTY(Config)
	float TipIntervalSeconds = 7.0f;

	// Async map preload gives up and travels anyway after this.
	UPROPERTY(Config)
	float MapPreloadTimeoutSeconds = 60.0f;

	// After a travel, a screen nobody claimed (no BeginLoading / RequestReveal
	// from the new world) reveals itself after this, with a Warning.
	UPROPERTY(Config)
	float UnclaimedRevealSeconds = 3.0f;

	// Net client with the screen up: reveal once the local pawn exists, or after this.
	UPROPERTY(Config)
	float ClientRevealTimeoutSeconds = 20.0f;

	// Watchdog: screen up this long without RequestReveal -> forced reveal + Warning.
	UPROPERTY(Config)
	float MaxLoadingSeconds = 300.0f;

	// PIE / editor: preload the map package asynchronously before OpenLevel.
	UPROPERTY(Config)
	bool bAsyncPreloadInEditor = true;

	// Standalone / packaged: threaded MoviePlayer screen during the synchronous LoadMap.
	UPROPERTY(Config)
	bool bUseMoviePlayerInStandalone = true;

	UPROPERTY(Config)
	int32 ViewportZOrder = 10000;

private:
	// UI track: implementation state goes here (widget UPROPERTY, slate
	// pointer, preloaded UPackage UPROPERTY, ticker handle, phase/stage
	// bookkeeping, map-load delegate handles). See design doc §6.
	// The FTSTicker handle lives in the .cpp (keyed by this subsystem) so
	// the shared header needs no Containers/Ticker.h include.

	// Map travel started by TravelToMap().
	enum class ETravelState : uint8
	{
		None,        // no travel of ours in flight
		Preloading,  // LoadPackageAsync in flight
		ReadyToOpen, // preload done / skipped / timed out: OpenLevel on the next tick
		OpenPending, // OpenLevel issued, waiting for LoadMap to start
		LoadingMap   // PreLoadMap seen, waiting for PostLoadMapWithWorld
	};

	enum class ERevealState : uint8
	{
		None,
		Holding,     // bar running to 100%, then RevealHoldSeconds
		Fading       // FadeOutSeconds of opacity 1 -> 0
	};

	// Core-ticker callback: travel, progress, tips, reveal, watchdogs.
	bool TickLoading(float DeltaTime);

	// Engine hooks (bound in Initialize), filtered to this game instance.
	void OnPreLoadMap(const class UGameInstance* OwningGameInstance, const FString& MapName);
	void OnPostLoadMap(class UWorld* LoadedWorld);
	void OnTravelFailed(class UWorld* World, const FString& Error);
	void OnMapPreloaded(class UPackage* LoadedPackage, bool bSucceeded, int32 Serial);

	void ShowScreen(EQRLoadReason Reason);
	void EnsureWidget();
	void AttachToViewport(bool bForceReattach);
	void DetachFromViewport();
	void DestroyWidget();
	void ApplyWorldRendering();
	void ResetLoadState();
	void InternalCancel(const TCHAR* Why);
	void StartReveal(const TCHAR* Why);
	void FinishReveal();
	void FinishTravelPhase();
	void IssueOpenLevel();
	void SetupMoviePlayerScreen();
	void RecomputeTarget();
	void RefreshTexts();
	void NoteActivity();
	bool AcceptsWorldReports() const;
	bool IsLeavingWorld() const;
	FText ResolveStageLabel() const;
	class UGameViewportClient* GetViewportClient() const;

	// ── Widget ───────────────────────────────────────────────────
	// Strong ref; outer is the game instance, so travel never destroys it.
	UPROPERTY(Transient)
	TObjectPtr<class UQRLoadingScreenWidget> Widget = nullptr;

	// Widget->TakeWidget(): what sits on the viewport overlay.
	TSharedPtr<class SWidget> WidgetSlate;

	// Viewport the slate content was added to (removed from it explicitly).
	TWeakObjectPtr<class UGameViewportClient> AttachedViewport;

	// Optional designer subclass of UQRLoadingScreenWidget (DefaultGame.ini).
	UPROPERTY(Config)
	FSoftClassPath LoadingWidgetClass;

	// Claimed screen with no progress report for this long (responsive
	// frames only, a single long hitch counts 0.1 s) -> forced reveal.
	UPROPERTY(Config)
	float StallRevealSeconds = 120.0f;

	// ── Map preload ──────────────────────────────────────────────
	// Held from the async load until PostLoadMapWithWorld; holding a world
	// package past travel is a "World Memory Leaks" fatal on the next travel.
	UPROPERTY(Transient)
	TObjectPtr<class UPackage> PreloadedMapPackage = nullptr;

	ETravelState TravelState = ETravelState::None;
	FString TravelMapName;
	FName   TravelMapFName;
	FString TravelOptions;
	FSimpleDelegate TravelFailureCallback;
	double  TravelStartSeconds = 0.0;
	double  OpenIssuedSeconds = 0.0;
	int32   PreloadSerial = 0;

	// Travel phase of the bar: [TravelPhaseStart, TravelPhaseEnd].
	bool  bTravelPhaseActive = false;
	float TravelPhaseStart = 0.0f;
	float TravelPhaseEnd = 0.0f;
	float TravelFraction = 0.0f;

	// ── Load state ───────────────────────────────────────────────
	bool  bLoading = false;
	bool  bClaimed = false;   // BeginLoading / RequestReveal from the world being loaded
	bool  bLanded = false;    // PostLoadMap of our travel seen; unclaimed / client timers run
	bool  bWantWorldRenderingSuppressed = false;
	bool  bTextsDirty = true;
	EQRLoadReason LoadReason = EQRLoadReason::None;
	double LoadStartSeconds = 0.0;
	float SinceActivitySeconds = 0.0f;
	float SinceLandedSeconds = 0.0f;

	// ── Progress (current phase) ─────────────────────────────────
	TArray<FQRLoadStageDesc> Plan;
	int32 CurrentStage = INDEX_NONE;
	float StageFraction = 0.0f;
	float PhaseStart = 0.0f;
	float PhaseEnd = 1.0f;
	float TargetProgress = 0.0f;     // forward-only floor
	float DisplayedProgress = 0.0f;  // eased toward TargetProgress, forward-only
	FText StageLabelOverride;
	FText StageDetail;

	// ── Reveal ───────────────────────────────────────────────────
	ERevealState RevealState = ERevealState::None;
	float HoldElapsedSeconds = 0.0f;
	float HoldAtFullSeconds = 0.0f;
	float FadeElapsedSeconds = 0.0f;

	// ── Tips ─────────────────────────────────────────────────────
	int32 TipIndex = 0;
	float TipElapsedSeconds = 0.0f;

	FDelegateHandle PreLoadMapHandle;
	FDelegateHandle PostLoadMapHandle;
	FDelegateHandle TravelFailureHandle;
	FDelegateHandle NetworkFailureHandle;

	bool  bJoinPending = false;
	FText SessionNotice;
	void OnNetworkFailed(class UWorld* World, ENetworkFailure::Type FailureType, const FString& Error);
};
