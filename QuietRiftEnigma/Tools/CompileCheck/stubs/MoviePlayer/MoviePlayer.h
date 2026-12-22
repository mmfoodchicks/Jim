#pragma once
#include "CoreMinimal.h"
#include "Widgets/SWidget.h"
class FSlateRenderer; class SWindow; class IMovieStreamer; // IMovieStreamer (MovieStreamer.h) isn't modelled
enum EMoviePlaybackType : int { MT_Normal, MT_Looped, MT_LoadingLoop, MT_MAX };
struct FLoadingScreenAttributes
{
	FLoadingScreenAttributes();
	bool bAllowEngineTick; bool bAllowInEarlyStartup; bool bAutoCompleteWhenLoadingCompletes; bool bMoviesAreSkippable; bool bWaitForManualStop; float MinimumLoadingScreenDisplayTime; TArray<FString> MoviePaths; TEnumAsByte<EMoviePlaybackType> PlaybackType; TSharedPtr<class SWidget> WidgetLoadingScreen;
	bool IsValid() const; static TSharedRef<class SWidget> NewTestLoadingScreenWidget();
};
// The docs hide "= 0"; which of these are pure is from memory.
class IGameMoviePlayer
{
public:
	IGameMoviePlayer() {} virtual ~IGameMoviePlayer() {}
	virtual void RegisterMovieStreamer(TSharedPtr<IMovieStreamer, ESPMode::ThreadSafe> InMovieStreamer) = 0; virtual void Initialize(FSlateRenderer& InSlateRenderer, TSharedPtr<SWindow> RenderTarget) = 0; virtual void Shutdown() = 0; virtual void PassLoadingScreenWindowBackToGame() const = 0; virtual void SetupLoadingScreen(const FLoadingScreenAttributes& InLoadingScreenAttributes) = 0; virtual bool HasEarlyStartupMovie() const = 0; virtual bool PlayEarlyStartupMovies() = 0; virtual bool PlayMovie() = 0; virtual void StopMovie() = 0; virtual void WaitForMovieToFinish(bool bAllowEngineTick = false) = 0;
	virtual bool IsLoadingFinished() const = 0; virtual bool IsMovieCurrentlyPlaying() const = 0; virtual bool LoadingScreenIsPrepared() const = 0; virtual void SetupLoadingScreenFromIni() = 0; virtual bool IsInitialized() const = 0; virtual void SetIsPlayOnBlockingEnabled(bool bIsEnabled); virtual bool IsStartupMoviePlaying(); virtual void ForceCompletion(); virtual void Suspend(); virtual void Resume(); virtual void SetViewportDPIScale(float InViewportDPIScale);
	DECLARE_EVENT(IGameMoviePlayer, FOnPrepareLoadingScreen) DECLARE_EVENT(IGameMoviePlayer, FOnMoviePlaybackStarted) DECLARE_EVENT(IGameMoviePlayer, FOnMoviePlaybackFinished) DECLARE_EVENT_OneParam(IGameMoviePlayer, FOnMovieClipFinished, const FString&) DECLARE_EVENT_OneParam(IGameMoviePlayer, FOnMoviePlaybackTick, float)
	virtual FOnPrepareLoadingScreen& OnPrepareLoadingScreen() = 0; virtual FOnMoviePlaybackStarted& OnMoviePlaybackStarted() = 0; virtual FOnMoviePlaybackFinished& OnMoviePlaybackFinished() = 0; virtual FOnMovieClipFinished& OnMovieClipFinished() = 0; virtual FOnMoviePlaybackTick& OnMoviePlaybackTick() = 0; void BroadcastMoviePlaybackFinished(); void BroadcastMovieClipFinished(const FString& MovieClipThatFinished);
	virtual void SetSlateOverlayWidget(TSharedPtr<SWidget> NewOverlayWidget) = 0; virtual bool WillAutoCompleteWhenLoadFinishes() = 0; virtual FString GetMovieName() = 0; virtual bool IsLastMovieInPlaylist() = 0;
};
void CreateMoviePlayer(); void DestroyMoviePlayer(); IGameMoviePlayer* GetMoviePlayer(); IGameMoviePlayer& GetMoviePlayerRef(); bool IsMoviePlayerEnabled();
