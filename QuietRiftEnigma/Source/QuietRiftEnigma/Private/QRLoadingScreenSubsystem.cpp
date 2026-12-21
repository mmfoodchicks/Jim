#include "QRLoadingScreenSubsystem.h"
#include "QRGameState.h"
#include "QRJoinAddress.h"
#include "QRLoadingScreenWidget.h"
#include "SQRMoviePlayerLoadingScreen.h"
#include "QRBootLog.h"
#include "Containers/Ticker.h"
#include "CoreGlobals.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Blueprint/UserWidget.h"
#include "MoviePlayer.h"

DEFINE_LOG_CATEGORY_STATIC(LogQRLoading, Log, All);

namespace QRLoadingScreenPrivate
{
	// FTSTicker handles, keyed by subsystem. Kept here so the shared
	// (frozen) subsystem header needs no Containers/Ticker.h include.
	// Game thread only: Initialize / Deinitialize.
	static TMap<const UQRLoadingScreenSubsystem*, FTSTicker::FDelegateHandle>& TickerHandles()
	{
		static TMap<const UQRLoadingScreenSubsystem*, FTSTicker::FDelegateHandle> Handles;
		return Handles;
	}

	// OpenLevel issued but LoadMap never started (bad URL, pending net
	// connect that never lands): give the screen back after this.
	static constexpr double OpenLevelTimeoutSeconds = 30.0;

	// A reveal whose bar somehow never reads 100% still fades after this.
	static constexpr float MaxHoldSeconds = 2.5f;

	static const TCHAR* ReasonName(EQRLoadReason Reason)
	{
		switch (Reason)
		{
		case EQRLoadReason::NewSurvival:  return TEXT("NewSurvival");
		case EQRLoadReason::NewCreative:  return TEXT("NewCreative");
		case EQRLoadReason::Continue:     return TEXT("Continue");
		case EQRLoadReason::ReturnToMenu: return TEXT("ReturnToMenu");
		case EQRLoadReason::DirectPlay:   return TEXT("DirectPlay");
		case EQRLoadReason::Other:        return TEXT("Other");
		case EQRLoadReason::JoinGame:     return TEXT("JoinGame");
		default:                          return TEXT("None");
		}
	}
}

// ─────────────────────────────────────────────────────────────────────
// Lifetime
// ─────────────────────────────────────────────────────────────────────
UQRLoadingScreenSubsystem* UQRLoadingScreenSubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject) return nullptr;

	if (const UGameInstance* GI = Cast<UGameInstance>(WorldContextObject))
	{
		return GI->GetSubsystem<UQRLoadingScreenSubsystem>();
	}

	UWorld* World = GEngine
		? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull)
		: nullptr;
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UQRLoadingScreenSubsystem>() : nullptr;
}

void UQRLoadingScreenSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Core ticker, not a world tick: keeps running across map travel and
	// while the world is paused (Quit to Menu preloads from a paused world).
	QRLoadingScreenPrivate::TickerHandles().Add(this,
		FTSTicker::GetCoreTicker().AddTicker(
			FTickerDelegate::CreateUObject(this, &UQRLoadingScreenSubsystem::TickLoading)));

	PreLoadMapHandle = FCoreUObjectDelegates::PreLoadMapWithContext.AddWeakLambda(this,
		[this](const FWorldContext& WorldContext, const FString& MapName)
		{
			// Compare in place (works whether the member is a raw or a
			// TObjectPtr); OnPreLoadMap ignores a null owner.
			const bool bOurs = (WorldContext.OwningGameInstance == GetGameInstance());
			OnPreLoadMap(bOurs ? GetGameInstance() : nullptr, MapName);
		});
	PostLoadMapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(
		this, &UQRLoadingScreenSubsystem::OnPostLoadMap);

	if (GEngine)
	{
		TravelFailureHandle = GEngine->OnTravelFailure().AddWeakLambda(this,
			[this](UWorld* World, ETravelFailure::Type /*FailureType*/, const FString& Error)
			{
				OnTravelFailed(World, Error);
			});
		NetworkFailureHandle = GEngine->OnNetworkFailure().AddWeakLambda(this,
			[this](UWorld* World, UNetDriver* /*NetDriver*/, ENetworkFailure::Type FailureType, const FString& Error)
			{
				OnTravelFailed(World, Error);
				OnNetworkFailed(World, FailureType, Error);
			});
	}
}

void UQRLoadingScreenSubsystem::Deinitialize()
{
	if (FTSTicker::FDelegateHandle* Handle = QRLoadingScreenPrivate::TickerHandles().Find(this))
	{
		FTSTicker::GetCoreTicker().RemoveTicker(*Handle);
		QRLoadingScreenPrivate::TickerHandles().Remove(this);
	}

	FCoreUObjectDelegates::PreLoadMapWithContext.Remove(PreLoadMapHandle);
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadMapHandle);
	if (GEngine)
	{
		GEngine->OnTravelFailure().Remove(TravelFailureHandle);
		GEngine->OnNetworkFailure().Remove(NetworkFailureHandle);
	}

	// PIE stop / shutdown mid-load: no widget left behind, world rendering
	// back on, no world package held.
	TravelFailureCallback.Unbind();
	TravelState = ETravelState::None;
	if (bLoading)
	{
		InternalCancel(TEXT("game instance shutting down"));
	}
	else
	{
		DetachFromViewport();
		DestroyWidget();
		ResetLoadState();
	}
	PreloadedMapPackage = nullptr;

	Super::Deinitialize();
}

// ─────────────────────────────────────────────────────────────────────
// Travel
// ─────────────────────────────────────────────────────────────────────
void UQRLoadingScreenSubsystem::TravelToMap(const FString& LongPackageName, const FString& Options, EQRLoadReason Reason,
	FSimpleDelegate OnFailure)
{
	if (TravelState != ETravelState::None)
	{
		UE_LOG(LogQRLoading, Warning, TEXT("[QRLoading] TravelToMap('%s') ignored: a map travel is already in progress."),
			*LongPackageName);
		return;
	}
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World || LongPackageName.IsEmpty())
	{
		UE_LOG(LogQRLoading, Warning, TEXT("[QRLoading] TravelToMap('%s') ignored: no world or no map name."),
			*LongPackageName);
		return;
	}

	// A screen still up from an earlier load (e.g. clicking New Game while
	// the menu's reveal fades): end it, then start this one fresh.
	if (bLoading)
	{
		if (RevealState != ERevealState::None)
		{
			FinishReveal();
		}
		else
		{
			InternalCancel(TEXT("superseded by a new map travel"));
		}
	}

	if (FApp::CanEverRender())
	{
		ShowScreen(Reason);
	}

	TravelFailureCallback = MoveTemp(OnFailure);
	TravelMapName      = LongPackageName;
	TravelMapFName     = FName(*LongPackageName);
	TravelOptions      = Options;
	TravelStartSeconds = FPlatformTime::Seconds();
	bClaimed = false;
	bLanded  = false;

	if (bLoading)
	{
		bTravelPhaseActive = true;
		TravelPhaseStart   = TargetProgress;
		TravelPhaseEnd     = FMath::Clamp(TravelProgressShare, TravelPhaseStart, 1.0f);
		TravelFraction     = 0.0f;
		bTextsDirty        = true;
	}

	// A short name ("L_DevTest") can't be preloaded by package path;
	// OpenLevel still resolves it (with a disk scan).
	const bool bPreload = FPackageName::IsValidLongPackageName(LongPackageName)
		&& (!GIsEditor || bAsyncPreloadInEditor);

	QRBoot::Mark(FString::Printf(TEXT("loading screen: travel to '%s' options '%s' reason %s (%s)"),
		*LongPackageName, *Options, QRLoadingScreenPrivate::ReasonName(Reason),
		bPreload ? TEXT("async preload first") : TEXT("no preload")));

	if (!bPreload)
	{
		TravelState = ETravelState::ReadyToOpen;   // OpenLevel on the next tick, after the screen paints
		return;
	}

	// State + serial BEFORE the request: the callback may land on any
	// later frame (or during a flush) and must find a matching serial.
	TravelState = ETravelState::Preloading;
	const int32 Serial = ++PreloadSerial;
	LoadPackageAsync(LongPackageName, FLoadPackageAsyncDelegate::CreateWeakLambda(this,
		[this, Serial](const FName& /*PackageName*/, UPackage* LoadedPackage, EAsyncLoadingResult::Type Result)
		{
			OnMapPreloaded(LoadedPackage, Result == EAsyncLoadingResult::Succeeded, Serial);
		}));
}

void UQRLoadingScreenSubsystem::OnMapPreloaded(UPackage* LoadedPackage, bool bSucceeded, int32 Serial)
{
	if (Serial != PreloadSerial || TravelState != ETravelState::Preloading)
	{
		return;   // stale request (cancelled, timed out, superseded)
	}
	if (bSucceeded && LoadedPackage)
	{
		PreloadedMapPackage = LoadedPackage;
	}
	else
	{
		UE_LOG(LogQRLoading, Warning, TEXT("[QRLoading] async preload of '%s' failed; travelling anyway."),
			*TravelMapName);
	}
	TravelState = ETravelState::ReadyToOpen;
	QRBoot::Mark(FString::Printf(TEXT("loading screen: '%s' preloaded in %.2f s"),
		*TravelMapName, FPlatformTime::Seconds() - TravelStartSeconds));
}

void UQRLoadingScreenSubsystem::IssueOpenLevel()
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (!World)
	{
		UE_LOG(LogQRLoading, Warning, TEXT("[QRLoading] OpenLevel('%s') skipped: the game instance has no world."),
			*TravelMapName);
		TravelState = ETravelState::None;
		InternalCancel(TEXT("no world to travel from"));
		return;
	}

	SetupMoviePlayerScreen();

	TravelState       = ETravelState::OpenPending;
	OpenIssuedSeconds = FPlatformTime::Seconds();
	QRBoot::Mark(FString::Printf(TEXT("loading screen: OpenLevel '%s' options '%s' (%.2f s after the click)"),
		*TravelMapName, *TravelOptions, OpenIssuedSeconds - TravelStartSeconds));

	// AQRGameMode::InitGame reads the options (Mode=Survival|Creative).
	UGameplayStatics::OpenLevel(World, TravelMapFName, /*bAbsolute*/ true, TravelOptions);
}

void UQRLoadingScreenSubsystem::SetupMoviePlayerScreen()
{
	// The MoviePlayer is unsupported in PIE / editor: standalone and
	// packaged builds only. It shows during the synchronous LoadMap, then
	// hands back to the UMG screen, which is still on the viewport.
	if (GIsEditor || !bUseMoviePlayerInStandalone || IsRunningDedicatedServer() || !FApp::CanEverRender())
	{
		return;
	}
	if (!IsMoviePlayerEnabled())
	{
		return;
	}
	IGameMoviePlayer* MoviePlayer = GetMoviePlayer();
	if (!MoviePlayer)
	{
		return;
	}

	FLoadingScreenAttributes Attributes;
	Attributes.bAutoCompleteWhenLoadingCompletes = true;
	Attributes.bMoviesAreSkippable = false;
	Attributes.bWaitForManualStop = false;
	Attributes.MinimumLoadingScreenDisplayTime = 0.0f;
	Attributes.WidgetLoadingScreen = SNew(SQRMoviePlayerLoadingScreen)
		.MapTravel(true)
		.Progress(DisplayedProgress)
		.StageText(ResolveStageLabel())
		.ReasonText(QRLoadingLook::ReasonLine(LoadReason))
		.TipText(QRLoadingLook::GetTip(TipIndex));
	MoviePlayer->SetupLoadingScreen(Attributes);
	QRBoot::Mark(TEXT("loading screen: MoviePlayer screen armed for the map load"));
}

void UQRLoadingScreenSubsystem::OnPreLoadMap(const UGameInstance* OwningGameInstance, const FString& MapName)
{
	if (OwningGameInstance != GetGameInstance())
	{
		return;
	}
	if (TravelState == ETravelState::None && !bLoading)
	{
		if (!bJoinPending)
		{
			return;   // not our travel and no screen up: nothing to carry over
		}
		// The host answered a JoinSession and its map is about to load.
		ShowScreen(EQRLoadReason::JoinGame);
		TravelStartSeconds = FPlatformTime::Seconds();
	}
	bJoinPending = false;

	if (TravelState == ETravelState::Preloading || TravelState == ETravelState::ReadyToOpen)
	{
		// Someone else's LoadMap overtook our preload; the late callback
		// must not reopen anything.
		++PreloadSerial;
	}

	// From here on, BeginLoading / RequestReveal come from the world being
	// loaded: the screen waits for that world to claim it.
	TravelState = ETravelState::LoadingMap;
	bClaimed = false;
	bLanded  = false;
	if (bTravelPhaseActive)
	{
		TravelFraction = FMath::Max(TravelFraction, 0.96f);
	}
	QRBoot::Mark(FString::Printf(TEXT("loading screen: LoadMap '%s' started (screen stays up)"), *MapName));
}

void UQRLoadingScreenSubsystem::OnPostLoadMap(UWorld* LoadedWorld)
{
	// A failed synchronous LoadMap can post a null world. There is no
	// instance to compare in that case. Only the instance whose matching
	// PreLoadMap entered LoadingMap owns this failed synchronous call.
	if (!LoadedWorld && TravelState == ETravelState::LoadingMap)
	{
		OnTravelFailed(nullptr, TEXT("LoadMap returned no world"));
		return;
	}
	if (!LoadedWorld || LoadedWorld->GetGameInstance() != GetGameInstance())
	{
		return;
	}

	TravelFailureCallback.Unbind();

	// Never hold a world package past travel (World Memory Leaks fatal on
	// the next travel).
	PreloadedMapPackage = nullptr;

	if (TravelState != ETravelState::None)
	{
		QRBoot::Mark(FString::Printf(TEXT("loading screen: map '%s' loaded, %.2f s after the click"),
			*LoadedWorld->GetMapName(), FPlatformTime::Seconds() - TravelStartSeconds));
		TravelState = ETravelState::None;
		if (bLoading)
		{
			bLanded = true;
			SinceLandedSeconds = 0.0f;
			FinishTravelPhase();
		}
	}

	if (bLoading)
	{
		// Defensive: survives any viewport reset during LoadMap.
		AttachToViewport(/*bForceReattach*/ true);
	}
}

void UQRLoadingScreenSubsystem::OnTravelFailed(UWorld* World, const FString& Error)
{
	if (World && World->GetGameInstance() != GetGameInstance())
	{
		return;
	}
	if (TravelState == ETravelState::None)
	{
		return;   // not during our travel (e.g. a co-op connection drop mid-game)
	}
	UE_LOG(LogQRLoading, Warning, TEXT("[QRLoading] map travel to '%s' failed: %s"), *TravelMapName, *Error);
	TravelState = ETravelState::None;
	++PreloadSerial;
	InternalCancel(TEXT("travel failed"));
}

// ── Co-op join ──────────────────────────────────────────────
bool UQRLoadingScreenSubsystem::JoinSession(const FString& TypedAddress, const FString& PlayerName, FString& OutError)
{
	std::string Address, Why;
	if (!QRJoinAddress::Normalize(std::string(TCHAR_TO_UTF8(*TypedAddress)), Address, Why))
	{
		OutError = FString(UTF8_TO_TCHAR(Why.c_str()));
		return false;
	}
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	APlayerController* PC = World ? GI->GetFirstLocalPlayerController(World) : nullptr;
	if (!PC || bJoinPending || bLoading)
	{
		OutError = TEXT("Cannot connect right now.");
		return false;
	}

	FString TravelURL(UTF8_TO_TCHAR(Address.c_str()));
	const std::string GuestName = QRJoinAddress::CleanName(std::string(TCHAR_TO_UTF8(*PlayerName)));
	if (!GuestName.empty())
	{
		TravelURL += TEXT("?Name=");
		TravelURL += FString(UTF8_TO_TCHAR(GuestName.c_str()));
	}
	SessionNotice = FText::GetEmpty();
	bJoinPending = true;
	QRBoot::Mark(FString::Printf(TEXT("join: connecting to '%s'"), *FString(UTF8_TO_TCHAR(Address.c_str()))));
	PC->ClientTravel(TravelURL, TRAVEL_Absolute);
	return true;
}

void UQRLoadingScreenSubsystem::CancelJoin()
{
	if (!bJoinPending) return;
	bJoinPending = false;
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (GEngine && World)
	{
		GEngine->CancelPending(World);
	}
	QRBoot::Mark(TEXT("join: cancelled by the player"));
}

FText UQRLoadingScreenSubsystem::ConsumeSessionNotice()
{
	const FText Out = SessionNotice;
	SessionNotice = FText::GetEmpty();
	return Out;
}

void UQRLoadingScreenSubsystem::OnNetworkFailed(UWorld* World, ENetworkFailure::Type FailureType, const FString& Error)
{
	if (World && World->GetGameInstance() != GetGameInstance())
	{
		return;
	}
	const bool bWasJoining = bJoinPending;
	bJoinPending = false;
	// A host that loses a guest keeps playing: only the guest's side is told.
	if (!bWasJoining && World && World->GetNetMode() != NM_Client)
	{
		return;
	}

	QRJoinAddress::EFailure Kind = QRJoinAddress::EFailure::Lost;
	if (FailureType == ENetworkFailure::FailureReceived || FailureType == ENetworkFailure::OutdatedClient
		|| FailureType == ENetworkFailure::OutdatedServer)
	{
		Kind = QRJoinAddress::EFailure::Refused;
	}
	else if (bWasJoining)
	{
		Kind = QRJoinAddress::EFailure::CouldNotConnect;
	}
	const std::string Line = QRJoinAddress::FailureLine(Kind, std::string(TCHAR_TO_UTF8(*Error)));
	SessionNotice = FText::FromString(FString(UTF8_TO_TCHAR(Line.c_str())));
	UE_LOG(LogQRLoading, Warning, TEXT("[QRLoading] co-op session ended: %s"), *SessionNotice.ToString());

	// A guest still behind the loading screen has nothing left to wait for.
	// The engine now returns this client to the default map (the main
	// menu), which shows the notice.
	if (bLoading && TravelState == ETravelState::None)
	{
		InternalCancel(TEXT("network failure"));
	}
	OnSessionNotice.Broadcast();
}

// ─────────────────────────────────────────────────────────────────────
// Screen
// ─────────────────────────────────────────────────────────────────────
void UQRLoadingScreenSubsystem::BeginLoading(EQRLoadReason Reason)
{
	if (!FApp::CanEverRender())
	{
		return;   // dedicated server: no screen, calls are no-ops
	}
	if (IsLeavingWorld())
	{
		UE_LOG(LogQRLoading, Log, TEXT("[QRLoading] BeginLoading from the world being left ignored."));
		return;
	}

	NoteActivity();
	if (bLoading)
	{
		if (!bClaimed)
		{
			QRBoot::Mark(FString::Printf(TEXT("loading screen: claimed by the new world (reason %s kept)"),
				QRLoadingScreenPrivate::ReasonName(LoadReason)));
		}
		bClaimed = true;
		FinishTravelPhase();
		return;
	}

	ShowScreen(Reason);
	bClaimed = true;
	QRBoot::Mark(FString::Printf(TEXT("loading screen: up (reason %s)"), QRLoadingScreenPrivate::ReasonName(Reason)));
}

void UQRLoadingScreenSubsystem::ShowScreen(EQRLoadReason Reason)
{
	ResetLoadState();
	bLoading         = true;
	LoadReason       = Reason;
	LoadStartSeconds = FPlatformTime::Seconds();

	const int32 Tips = QRLoadingLook::NumTips();
	TipIndex = Tips > 0 ? FMath::RandRange(0, Tips - 1) : 0;
	TipElapsedSeconds = 0.0f;

	EnsureWidget();
	if (Widget)
	{
		Widget->SetFading(false);
		Widget->SetScreenOpacity(1.0f);
		Widget->SetProgress(0.0f);
		Widget->SetReasonText(QRLoadingLook::ReasonLine(Reason));
		Widget->ShowTip(QRLoadingLook::GetTip(TipIndex), /*bInstant*/ true);
	}
	AttachToViewport(/*bForceReattach*/ false);   // or on a later tick, once a viewport exists

	bWantWorldRenderingSuppressed = true;
	ApplyWorldRendering();
	bTextsDirty = true;
	RefreshTexts();
}

void UQRLoadingScreenSubsystem::EnsureWidget()
{
	if (Widget) return;
	UGameInstance* GI = GetGameInstance();
	if (!GI) return;

	UClass* Class = UQRLoadingScreenWidget::StaticClass();
	if (LoadingWidgetClass.IsValid())
	{
		if (UClass* Custom = LoadingWidgetClass.TryLoadClass<UQRLoadingScreenWidget>())
		{
			Class = Custom;
		}
		else
		{
			UE_LOG(LogQRLoading, Warning, TEXT("[QRLoading] LoadingWidgetClass '%s' did not load; using the C++ screen."),
				*LoadingWidgetClass.ToString());
		}
	}

	// Outer = game instance (not a player / world): survives map travel.
	Widget = CreateWidget<UQRLoadingScreenWidget>(GI, Class);
	if (!Widget)
	{
		UE_LOG(LogQRLoading, Warning, TEXT("[QRLoading] could not create the loading screen widget."));
		return;
	}
	WidgetSlate = Widget->TakeWidget();
}

UGameViewportClient* UQRLoadingScreenSubsystem::GetViewportClient() const
{
	const UGameInstance* GI = GetGameInstance();
	return GI ? GI->GetGameViewportClient() : nullptr;
}

void UQRLoadingScreenSubsystem::AttachToViewport(bool bForceReattach)
{
	if (!WidgetSlate.IsValid()) return;
	UGameViewportClient* GVC = GetViewportClient();
	if (!GVC || !GVC->Viewport)
	{
		return;   // no viewport yet (very early boot): the ticker retries
	}
	if (AttachedViewport.Get() == GVC && !bForceReattach)
	{
		return;
	}
	if (UGameViewportClient* Old = AttachedViewport.Get())
	{
		Old->RemoveViewportWidgetContent(WidgetSlate.ToSharedRef());
	}
	GVC->AddViewportWidgetContent(WidgetSlate.ToSharedRef(), ViewportZOrder);
	AttachedViewport = GVC;
}

void UQRLoadingScreenSubsystem::DetachFromViewport()
{
	if (WidgetSlate.IsValid())
	{
		if (UGameViewportClient* GVC = AttachedViewport.Get())
		{
			GVC->RemoveViewportWidgetContent(WidgetSlate.ToSharedRef());
		}
	}
	AttachedViewport.Reset();
}

void UQRLoadingScreenSubsystem::DestroyWidget()
{
	WidgetSlate.Reset();
	Widget = nullptr;
}

void UQRLoadingScreenSubsystem::SetWorldRenderingSuppressed(bool bSuppressed)
{
	// Only while a screen covers the world: never leave the world black.
	bWantWorldRenderingSuppressed = bSuppressed && bLoading && RevealState == ERevealState::None;
	ApplyWorldRendering();
}

void UQRLoadingScreenSubsystem::ApplyWorldRendering()
{
	if (UGameViewportClient* GVC = GetViewportClient())
	{
		if (static_cast<bool>(GVC->bDisableWorldRendering) != bWantWorldRenderingSuppressed)
		{
			GVC->bDisableWorldRendering = bWantWorldRenderingSuppressed;
		}
	}
}

void UQRLoadingScreenSubsystem::ResetLoadState()
{
	bLoading = false;
	bClaimed = false;
	bLanded  = false;
	bWantWorldRenderingSuppressed = false;
	bTextsDirty = true;
	LoadReason = EQRLoadReason::None;
	LoadStartSeconds = 0.0;
	SinceActivitySeconds = 0.0f;
	SinceLandedSeconds = 0.0f;

	bTravelPhaseActive = false;
	TravelPhaseStart = 0.0f;
	TravelPhaseEnd = 0.0f;
	TravelFraction = 0.0f;

	Plan.Reset();
	CurrentStage = INDEX_NONE;
	StageFraction = 0.0f;
	PhaseStart = 0.0f;
	PhaseEnd = 1.0f;
	TargetProgress = 0.0f;
	DisplayedProgress = 0.0f;
	StageLabelOverride = FText::GetEmpty();
	StageDetail = FText::GetEmpty();

	RevealState = ERevealState::None;
	HoldElapsedSeconds = 0.0f;
	HoldAtFullSeconds = 0.0f;
	FadeElapsedSeconds = 0.0f;
}

void UQRLoadingScreenSubsystem::InternalCancel(const TCHAR* Why)
{
	const bool bWasLoading = bLoading;
	if (TravelState == ETravelState::Preloading || TravelState == ETravelState::ReadyToOpen)
	{
		// Not opened yet: abandon the travel too (the late callback is ignored).
		++PreloadSerial;
		TravelState = ETravelState::None;
	}
	PreloadedMapPackage = nullptr;

	DetachFromViewport();
	DestroyWidget();
	ResetLoadState();
	ApplyWorldRendering();   // bWant is false after the reset

	if (bWasLoading)
	{
		QRBoot::Mark(FString::Printf(TEXT("loading screen: cancelled (%s)"), Why));
	}

	// This also runs on the paused-world core ticker (OpenLevel timeout).
	// Clear first in case the callback queues another travel.
	FSimpleDelegate RestoreMenu = MoveTemp(TravelFailureCallback);
	TravelFailureCallback.Unbind();
	RestoreMenu.ExecuteIfBound();
}

void UQRLoadingScreenSubsystem::CancelLoading()
{
	if ((TravelState == ETravelState::OpenPending || TravelState == ETravelState::LoadingMap) && !bClaimed)
	{
		// The world being torn down for our travel (its EndPlay) must not
		// take the travel's screen with it.
		UE_LOG(LogQRLoading, Log, TEXT("[QRLoading] CancelLoading ignored: the screen belongs to the map travel in progress."));
		return;
	}
	if (!bLoading && TravelState == ETravelState::None)
	{
		return;
	}
	InternalCancel(TEXT("CancelLoading"));
}

void UQRLoadingScreenSubsystem::RequestReveal()
{
	if (!bLoading) return;   // PIE straight into L_MainMenu, respawns, etc.
	if (IsLeavingWorld())
	{
		UE_LOG(LogQRLoading, Log, TEXT("[QRLoading] RequestReveal from the world being left ignored."));
		return;
	}
	StartReveal(TEXT("requested"));
}

void UQRLoadingScreenSubsystem::StartReveal(const TCHAR* Why)
{
	if (!bLoading || RevealState != ERevealState::None) return;

	bClaimed = true;
	FinishTravelPhase();
	TargetProgress = 1.0f;
	RevealState = ERevealState::Holding;
	HoldElapsedSeconds = 0.0f;
	HoldAtFullSeconds = 0.0f;
	FadeElapsedSeconds = 0.0f;

	// World rendering back on at reveal START (the screen still covers it
	// for the hold, so the first visible frame is already lit).
	bWantWorldRenderingSuppressed = false;
	ApplyWorldRendering();

	QRBoot::Mark(FString::Printf(TEXT("loading screen: reveal (%s) after %.1f s"),
		Why, FPlatformTime::Seconds() - LoadStartSeconds));
	OnRevealStarted.Broadcast();
}

void UQRLoadingScreenSubsystem::FinishReveal()
{
	const double OnScreen = FPlatformTime::Seconds() - LoadStartSeconds;
	DetachFromViewport();
	DestroyWidget();
	ResetLoadState();
	ApplyWorldRendering();
	QRBoot::Mark(FString::Printf(TEXT("loading screen: revealed (%.1f s on screen)"), OnScreen));
	// After the reset, so listeners already see IsLoading() == false.
	OnRevealed.Broadcast();
}

void UQRLoadingScreenSubsystem::FinishTravelPhase()
{
	if (!bTravelPhaseActive) return;
	bTravelPhaseActive = false;
	TravelFraction = 1.0f;
	TargetProgress = FMath::Max(TargetProgress, TravelPhaseEnd);

	// Fresh implicit phase for whatever the new world reports next.
	Plan.Reset();
	CurrentStage = INDEX_NONE;
	StageFraction = 0.0f;
	PhaseStart = TargetProgress;
	PhaseEnd = 1.0f;
	StageLabelOverride = FText::GetEmpty();
	StageDetail = FText::GetEmpty();
	bTextsDirty = true;
}

// ─────────────────────────────────────────────────────────────────────
// Progress reports (world-build pipeline)
// ─────────────────────────────────────────────────────────────────────
bool UQRLoadingScreenSubsystem::IsLeavingWorld() const
{
	// Between TravelToMap and LoadMap the calls can only come from the
	// world we are leaving.
	return TravelState == ETravelState::Preloading
		|| TravelState == ETravelState::ReadyToOpen
		|| TravelState == ETravelState::OpenPending;
}

bool UQRLoadingScreenSubsystem::AcceptsWorldReports() const
{
	return bLoading && RevealState == ERevealState::None && !IsLeavingWorld();
}

void UQRLoadingScreenSubsystem::NoteActivity()
{
	SinceActivitySeconds = 0.0f;
}

void UQRLoadingScreenSubsystem::SetStagePlan(const TArray<FQRLoadStageDesc>& Stages)
{
	if (!AcceptsWorldReports()) return;
	NoteActivity();
	FinishTravelPhase();

	PhaseStart = TargetProgress;
	PhaseEnd = 1.0f;
	Plan = Stages;
	for (FQRLoadStageDesc& Stage : Plan)
	{
		Stage.Weight = FMath::Max(0.0f, Stage.Weight);
	}
	CurrentStage = Plan.Num() > 0 ? 0 : INDEX_NONE;
	StageFraction = 0.0f;
	StageLabelOverride = FText::GetEmpty();
	StageDetail = FText::GetEmpty();
	bTextsDirty = true;
	RecomputeTarget();
	QRBoot::Mark(FString::Printf(TEXT("loading screen: stage plan of %d stages from %.0f%%"),
		Plan.Num(), PhaseStart * 100.0f));
}

void UQRLoadingScreenSubsystem::SetStage(FName StageId, const FText& Label, float Weight)
{
	if (!AcceptsWorldReports()) return;
	NoteActivity();

	int32 Index = Plan.IndexOfByPredicate([StageId](const FQRLoadStageDesc& D) { return D.Id == StageId; });
	if (Index == INDEX_NONE)
	{
		Index = Plan.Add(FQRLoadStageDesc(StageId, Label, Weight < 0.0f ? 1.0f : Weight));
	}
	else if (CurrentStage != INDEX_NONE && Index < CurrentStage)
	{
		UE_LOG(LogQRLoading, Log, TEXT("[QRLoading] SetStage(%s) ignored: stage %s is already further on."),
			*StageId.ToString(), *Plan[CurrentStage].Id.ToString());
		return;
	}

	if (Index != CurrentStage)
	{
		CurrentStage = Index;
		StageFraction = 0.0f;
		StageLabelOverride = FText::GetEmpty();
		StageDetail = FText::GetEmpty();
	}
	if (!Label.IsEmpty())
	{
		StageLabelOverride = Label;
	}
	bTextsDirty = true;
	RecomputeTarget();
}

void UQRLoadingScreenSubsystem::SetStageProgress(float Fraction01)
{
	if (!AcceptsWorldReports()) return;
	NoteActivity();
	StageFraction = FMath::Max(StageFraction, FMath::Clamp(Fraction01, 0.0f, 1.0f));
	RecomputeTarget();
}

void UQRLoadingScreenSubsystem::SetStageDetail(const FText& Detail)
{
	if (!AcceptsWorldReports()) return;
	NoteActivity();
	if (!StageDetail.EqualTo(Detail))
	{
		StageDetail = Detail;
		bTextsDirty = true;
	}
}

void UQRLoadingScreenSubsystem::AdvanceStage()
{
	if (!AcceptsWorldReports()) return;
	NoteActivity();
	if (CurrentStage == INDEX_NONE) return;

	if (CurrentStage + 1 < Plan.Num())
	{
		++CurrentStage;
		StageFraction = 0.0f;
	}
	else
	{
		StageFraction = 1.0f;   // last stage done; the bar sits at the phase end
	}
	StageLabelOverride = FText::GetEmpty();
	StageDetail = FText::GetEmpty();
	bTextsDirty = true;
	RecomputeTarget();
}

void UQRLoadingScreenSubsystem::RecomputeTarget()
{
	if (!Plan.IsValidIndex(CurrentStage)) return;

	float Total = 0.0f;
	for (const FQRLoadStageDesc& Stage : Plan)
	{
		Total += FMath::Max(0.0f, Stage.Weight);
	}

	float Done01 = 0.0f;
	if (Total <= KINDA_SMALL_NUMBER)
	{
		// All weights zero: every stage counts the same.
		Done01 = (static_cast<float>(CurrentStage) + StageFraction) / static_cast<float>(Plan.Num());
	}
	else
	{
		float Done = 0.0f;
		for (int32 i = 0; i < CurrentStage; ++i)
		{
			Done += FMath::Max(0.0f, Plan[i].Weight);
		}
		Done += FMath::Max(0.0f, Plan[CurrentStage].Weight) * StageFraction;
		Done01 = Done / Total;
	}

	const float Phase = FMath::Lerp(PhaseStart, PhaseEnd, FMath::Clamp(Done01, 0.0f, 1.0f));
	TargetProgress = FMath::Clamp(FMath::Max(TargetProgress, Phase), 0.0f, 1.0f);   // forward-only
}

FText UQRLoadingScreenSubsystem::ResolveStageLabel() const
{
	if (!StageLabelOverride.IsEmpty())
	{
		return StageLabelOverride;
	}
	if (Plan.IsValidIndex(CurrentStage))
	{
		const FQRLoadStageDesc& Stage = Plan[CurrentStage];
		return Stage.Label.IsEmpty() ? QRLoadingLook::DefaultStageLabel(Stage.Id) : Stage.Label;
	}
	return QRLoadingLook::TravelLabel(LoadReason);
}

void UQRLoadingScreenSubsystem::RefreshTexts()
{
	if (!Widget || !bTextsDirty) return;
	Widget->SetStageText(ResolveStageLabel());
	Widget->SetDetailText(StageDetail);
	bTextsDirty = false;
}

// ─────────────────────────────────────────────────────────────────────
// Queries
// ─────────────────────────────────────────────────────────────────────
bool UQRLoadingScreenSubsystem::IsLoading() const
{
	return bLoading;
}

bool UQRLoadingScreenSubsystem::IsRevealing() const
{
	return bLoading && RevealState != ERevealState::None;
}

bool UQRLoadingScreenSubsystem::IsTravelInProgress() const
{
	return TravelState != ETravelState::None;
}

EQRLoadReason UQRLoadingScreenSubsystem::GetLoadReason() const
{
	return LoadReason;
}

float UQRLoadingScreenSubsystem::GetDisplayedProgress() const
{
	return DisplayedProgress;
}

FName UQRLoadingScreenSubsystem::GetCurrentStageId() const
{
	if (bTravelPhaseActive)
	{
		return FName(QRLoadStage::Travel);
	}
	return Plan.IsValidIndex(CurrentStage) ? Plan[CurrentStage].Id : NAME_None;
}

// ─────────────────────────────────────────────────────────────────────
// Ticker
// ─────────────────────────────────────────────────────────────────────
bool UQRLoadingScreenSubsystem::TickLoading(float DeltaTime)
{
	if (!bLoading && TravelState == ETravelState::None)
	{
		return true;   // idle: keep the ticker, do nothing
	}

	// Animation / watchdog time: a single long hitch (LoadMap, a heavy
	// synchronous step) counts as 0.1 s, so it neither skips the fade nor
	// trips a stall watchdog. Hard caps use the wall clock instead.
	const float Dt = FMath::Clamp(DeltaTime, 0.0f, 0.1f);
	const double Now = FPlatformTime::Seconds();

	// ── 1. Travel ───────────────────────────────────────────────────
	switch (TravelState)
	{
	case ETravelState::Preloading:
		if (Now - TravelStartSeconds > MapPreloadTimeoutSeconds)
		{
			UE_LOG(LogQRLoading, Warning, TEXT("[QRLoading] async preload of '%s' still running after %.0f s; opening the map anyway."),
				*TravelMapName, MapPreloadTimeoutSeconds);
			QRBoot::Mark(TEXT("loading screen: map preload timed out"));
			++PreloadSerial;
			TravelState = ETravelState::ReadyToOpen;
		}
		break;
	case ETravelState::ReadyToOpen:
		IssueOpenLevel();
		break;
	case ETravelState::OpenPending:
		if (Now - OpenIssuedSeconds > QRLoadingScreenPrivate::OpenLevelTimeoutSeconds)
		{
			UE_LOG(LogQRLoading, Warning, TEXT("[QRLoading] OpenLevel('%s') never started a map load; removing the screen."),
				*TravelMapName);
			TravelState = ETravelState::None;
			InternalCancel(TEXT("map load never started"));
		}
		break;
	default:
		break;
	}

	if (!bLoading)
	{
		return true;
	}

	// ── 2. Viewport + world rendering ──────────────────────────────
	if (!AttachedViewport.IsValid())
	{
		AttachToViewport(/*bForceReattach*/ false);
	}
	ApplyWorldRendering();

	// ── 3. Travel share of the bar ─────────────────────────────────
	if (bTravelPhaseActive)
	{
		float F = TravelFraction;
		switch (TravelState)
		{
		case ETravelState::Preloading:
		{
			// Real package progress when the loader reports it (-1 when it
			// doesn't, e.g. the zen loader), else an easing curve so the
			// bar never sits still.
			const float Pct = GetAsyncLoadPercentage(TravelMapFName);
			const float Real = Pct >= 0.0f ? Pct / 100.0f : 0.0f;
			const float Ease = 1.0f - FMath::Exp(-static_cast<float>(Now - TravelStartSeconds) / 2.5f);
			F = FMath::Max(F, 0.9f * FMath::Max(Real, Ease));
			break;
		}
		case ETravelState::ReadyToOpen:
			F = FMath::Max(F, 0.92f);
			break;
		case ETravelState::OpenPending:
		case ETravelState::LoadingMap:
			F = FMath::Max(F, 0.95f);
			break;
		default:
			break;
		}
		TravelFraction = FMath::Clamp(F, 0.0f, 1.0f);
		TargetProgress = FMath::Max(TargetProgress, FMath::Lerp(TravelPhaseStart, TravelPhaseEnd, TravelFraction));
	}

	// ── 4. Watchdogs: the screen always comes down ─────────────────
	if (RevealState == ERevealState::None)
	{
		if (Now - LoadStartSeconds > MaxLoadingSeconds)
		{
			UE_LOG(LogQRLoading, Warning, TEXT("[QRLoading] loading screen up for %.0f s without a reveal; forcing it (watchdog)."),
				MaxLoadingSeconds);
			StartReveal(TEXT("watchdog"));
		}
		else if (TravelState == ETravelState::None && bLanded && !bClaimed)
		{
			SinceLandedSeconds += Dt;
			UGameInstance* GI = GetGameInstance();
			UWorld* World = GI ? GI->GetWorld() : nullptr;
			if (World && World->GetNetMode() == NM_Client)
			{
				// Net client: the server builds the world, nothing here claims
				// the screen. Reveal once our pawn exists, or after a timeout.
				// A host still behind its own loading screen has no ground
				// for us yet: wait for its build (MaxLoadingSeconds bounds it).
				APlayerController* PC = GI->GetFirstLocalPlayerController(World);
				const AQRGameState* QRState = World->GetGameState<AQRGameState>();
				if (QRState && !QRState->bWorldReady)
				{
					SinceLandedSeconds = 0.0f;
				}
				else if (PC && PC->GetPawn())
				{
					StartReveal(TEXT("client pawn possessed"));
				}
				else if (SinceLandedSeconds > ClientRevealTimeoutSeconds)
				{
					UE_LOG(LogQRLoading, Warning, TEXT("[QRLoading] client has no pawn %.0f s after the map load; revealing anyway."),
						ClientRevealTimeoutSeconds);
					StartReveal(TEXT("client timeout"));
				}
			}
			else if (SinceLandedSeconds > UnclaimedRevealSeconds)
			{
				UE_LOG(LogQRLoading, Warning, TEXT("[QRLoading] nothing in '%s' claimed the loading screen within %.1f s; revealing."),
					World ? *World->GetMapName() : TEXT("?"), UnclaimedRevealSeconds);
				StartReveal(TEXT("unclaimed"));
			}
		}
		else if (TravelState == ETravelState::None && bClaimed)
		{
			SinceActivitySeconds += Dt;
			if (SinceActivitySeconds > StallRevealSeconds)
			{
				UE_LOG(LogQRLoading, Warning, TEXT("[QRLoading] no loading progress reported for %.0f s; revealing (stall watchdog)."),
					StallRevealSeconds);
				StartReveal(TEXT("stall watchdog"));
			}
		}
	}

	// ── 5. Displayed bar: eases toward the target, never backwards ──
	if (DisplayedProgress < TargetProgress)
	{
		const float MinRate = RevealState != ERevealState::None ? 2.5f : 0.35f;
		const float Step = FMath::Max(MinRate * Dt, (TargetProgress - DisplayedProgress) * FMath::Min(1.0f, 5.0f * Dt));
		DisplayedProgress = FMath::Min(TargetProgress, DisplayedProgress + Step);
	}

	// ── 6. Reveal: bar to 100%, hold, fade, remove ─────────────────
	if (RevealState == ERevealState::Holding)
	{
		HoldElapsedSeconds += Dt;
		if (DisplayedProgress >= 0.999f)
		{
			HoldAtFullSeconds += Dt;
		}
		if (HoldAtFullSeconds >= RevealHoldSeconds || HoldElapsedSeconds >= RevealHoldSeconds + QRLoadingScreenPrivate::MaxHoldSeconds)
		{
			DisplayedProgress = 1.0f;
			RevealState = ERevealState::Fading;
			FadeElapsedSeconds = 0.0f;
			if (Widget)
			{
				Widget->SetFading(true);
			}
		}
	}
	else if (RevealState == ERevealState::Fading)
	{
		FadeElapsedSeconds += Dt;
		const float Alpha = FadeOutSeconds > KINDA_SMALL_NUMBER
			? 1.0f - FadeElapsedSeconds / FadeOutSeconds
			: 0.0f;
		if (Alpha <= 0.0f)
		{
			FinishReveal();
			return true;
		}
		if (Widget)
		{
			Widget->SetScreenOpacity(Alpha);
		}
	}

	// ── 7. Tips + widget values ────────────────────────────────────
	if (Widget)
	{
		const int32 Tips = QRLoadingLook::NumTips();
		TipElapsedSeconds += Dt;
		if (RevealState == ERevealState::None && Tips > 1
			&& TipElapsedSeconds >= FMath::Max(2.0f, TipIntervalSeconds))
		{
			TipElapsedSeconds = 0.0f;
			TipIndex = (TipIndex + 1) % Tips;
			Widget->ShowTip(QRLoadingLook::GetTip(TipIndex), /*bInstant*/ false);
		}
		Widget->AdvanceVisuals(Dt);
		Widget->SetProgress(DisplayedProgress);
		RefreshTexts();
	}

	return true;
}
