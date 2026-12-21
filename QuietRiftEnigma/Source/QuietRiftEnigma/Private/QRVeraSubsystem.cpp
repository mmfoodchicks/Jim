#include "QRVeraSubsystem.h"
#include "QRVeraLines.h"
#include "QRCharacter.h"
#include "QRSurvivalComponent.h"
#include "QRHUD.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/ConfigCacheIni.h"

namespace QRVeraSettings
{
	// Same file as the other user settings (QRSettingsWidget); one section,
	// keys suffixed with the local player index: Tone.0, Tone.1, ...
	const TCHAR* const Section = TEXT("/Script/QuietRiftEnigma.VeraSettings");

	FString Key(const TCHAR* Field, int32 Slot)
	{
		return FString::Printf(TEXT("%s.%d"), Field, Slot);
	}
}

UQRVeraSubsystem* UQRVeraSubsystem::ForController(const AController* Controller)
{
	const APlayerController* PC = Cast<APlayerController>(Controller);
	ULocalPlayer* LP = PC ? PC->GetLocalPlayer() : nullptr;
	return LP ? LP->GetSubsystem<UQRVeraSubsystem>() : nullptr;
}

void UQRVeraSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LoadPreferences();
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateUObject(this, &UQRVeraSubsystem::TickVera), 0.1f);
}

void UQRVeraSubsystem::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	TickHandle.Reset();
	Arbiter.Clear();
	Waiting.Reset();
	Super::Deinitialize();
}

int32 UQRVeraSubsystem::SettingsSlot() const
{
	const ULocalPlayer* LP = GetLocalPlayer();
	const int32 Index = LP ? LP->GetLocalPlayerIndex() : INDEX_NONE;
	return Index==INDEX_NONE ? 0 : Index;
}

// ─── Preferences ─────────────────────────────────────────────────────────

void UQRVeraSubsystem::LoadPreferences()
{
	using namespace QRVeraSettings;
	LoadedSlot = SettingsSlot();
	QRVeraLogic::Prefs Read;
	if (GConfig)
	{
		FString Name;
		if (GConfig->GetString(Section, *Key(TEXT("Tone"), LoadedSlot), Name, GGameUserSettingsIni))
			Read.Tone = QRVeraLogic::ToneFromName(*Name);
		if (GConfig->GetString(Section, *Key(TEXT("Frequency"), LoadedSlot), Name, GGameUserSettingsIni))
			Read.Frequency = QRVeraLogic::FrequencyFromName(*Name);
		GConfig->GetBool(Section, *Key(TEXT("Subtitles"), LoadedSlot), Read.bSubtitles, GGameUserSettingsIni);
		GConfig->GetBool(Section, *Key(TEXT("AllowFlirtatious"), LoadedSlot), Read.bAllowFlirtatious, GGameUserSettingsIni);
	}
	Read = QRVeraLogic::Sanitize(Read);
	ToneSetting = EQRVeraTone(Read.Tone);
	FrequencySetting = EQRVeraFrequency(Read.Frequency);
	bSubtitles = Read.bSubtitles;
	bAllowFlirtatious = Read.bAllowFlirtatious;
}

void UQRVeraSubsystem::SavePreferences() const
{
	using namespace QRVeraSettings;
	if (!GConfig || LoadedSlot==INDEX_NONE) return;
	GConfig->SetString(Section, *Key(TEXT("Tone"), LoadedSlot),
		ANSI_TO_TCHAR(QRVeraLogic::ToneName(int32(ToneSetting))), GGameUserSettingsIni);
	GConfig->SetString(Section, *Key(TEXT("Frequency"), LoadedSlot),
		ANSI_TO_TCHAR(QRVeraLogic::FrequencyName(int32(FrequencySetting))), GGameUserSettingsIni);
	GConfig->SetBool(Section, *Key(TEXT("Subtitles"), LoadedSlot), bSubtitles, GGameUserSettingsIni);
	GConfig->SetBool(Section, *Key(TEXT("AllowFlirtatious"), LoadedSlot), bAllowFlirtatious, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void UQRVeraSubsystem::PreferencesChanged()
{
	SavePreferences();
	OnPreferencesChanged.Broadcast();
}

bool UQRVeraSubsystem::SetTone(EQRVeraTone NewTone)
{
	if (uint8(NewTone)>=QRVeraLogic::ToneCount) return false;
	if (NewTone==EQRVeraTone::Flirtatious && !bAllowFlirtatious) return false;
	if (ToneSetting!=NewTone)
	{
		ToneSetting = NewTone;
		PreferencesChanged();
	}
	return true;
}

void UQRVeraSubsystem::SetFrequency(EQRVeraFrequency NewFrequency)
{
	if (uint8(NewFrequency)>=QRVeraLogic::FrequencyCount || FrequencySetting==NewFrequency) return;
	FrequencySetting = NewFrequency;
	// Going quieter takes effect at once: unprompted lines stop mid-sentence.
	Silence(uint8(FrequencySetting));
	PreferencesChanged();
}

void UQRVeraSubsystem::SetSubtitlesEnabled(bool bEnabled)
{
	if (bSubtitles==bEnabled) return;
	bSubtitles = bEnabled;
	PreferencesChanged();
}

void UQRVeraSubsystem::SetFlirtatiousAllowed(bool bAllow)
{
	if (bAllowFlirtatious==bAllow) return;
	bAllowFlirtatious = bAllow;
	if (!bAllow && ToneSetting==EQRVeraTone::Flirtatious) ToneSetting = EQRVeraTone::Professional;
	PreferencesChanged();
}

void UQRVeraSubsystem::ResetPreferences()
{
	const QRVeraLogic::Prefs Defaults;
	ToneSetting = EQRVeraTone(Defaults.Tone);
	bAllowFlirtatious = Defaults.bAllowFlirtatious;
	bSubtitles = Defaults.bSubtitles;
	if (FrequencySetting!=EQRVeraFrequency(Defaults.Frequency))
		SetFrequency(EQRVeraFrequency(Defaults.Frequency));   // saves and broadcasts
	else
		PreferencesChanged();
}

TArray<EQRVeraTone> UQRVeraSubsystem::GetSelectableTones() const
{
	TArray<EQRVeraTone> Out;
	for (int32 Index = 0; Index<QRVeraLogic::ToneCount; ++Index)
		if (Index!=QRVeraLogic::Flirtatious || bAllowFlirtatious) Out.Add(EQRVeraTone(Index));
	return Out;
}

FText UQRVeraSubsystem::GetToneDisplayName(EQRVeraTone InTone)
{
	return QRVeraLines::ToneLabel(InTone);
}

FText UQRVeraSubsystem::GetFrequencyDisplayName(EQRVeraFrequency InFrequency)
{
	switch (InFrequency)
	{
	case EQRVeraFrequency::Silent:    return NSLOCTEXT("QRVera", "Frequency.Silent", "Silent");
	case EQRVeraFrequency::Essential: return NSLOCTEXT("QRVera", "Frequency.Essential", "Urgent only");
	case EQRVeraFrequency::Frequent:  return NSLOCTEXT("QRVera", "Frequency.Frequent", "Frequent");
	default:                          return NSLOCTEXT("QRVera", "Frequency.Normal", "Normal");
	}
}

// ─── Preview ─────────────────────────────────────────────────────────────

FText UQRVeraSubsystem::GetPreviewText(EQRVeraTone PreviewedTone)
{
	return QRVeraLines::LineText(QRVeraLines::Preview, PreviewedTone);
}

bool UQRVeraSubsystem::PreviewTone(EQRVeraTone PreviewedTone, FQRVeraLine& OutLine)
{
	OutLine = FQRVeraLine();
	if (uint8(PreviewedTone)>=QRVeraLogic::ToneCount) return false;
	if (PreviewedTone==EQRVeraTone::Flirtatious && !bAllowFlirtatious) return false;
	// No gate, greeting clock, codex or world call: a preview only shows a line.
	Deliver(QRVeraLines::Preview, EQRVeraPriority::Requested, PreviewedTone, true);
	if (const FQRVeraLine* Queued = Waiting.Find(QRVeraLines::Preview)) OutLine = *Queued;
	else if (Arbiter.bShowing && ShowingLine.bPreview) OutLine = ShowingLine;
	return true;
}

bool UQRVeraSubsystem::GetCurrentLine(FQRVeraLine& OutLine) const
{
	if (!Arbiter.bShowing) return false;
	OutLine = ShowingLine;
	return true;
}

// ─── Gameplay hooks ──────────────────────────────────────────────────────

void UQRVeraSubsystem::NotifyStudyCompleted(FName SubjectId, bool bFirstStudy)
{
	// The codex is the memory: a species already Known (this session or an
	// older save) doesn't get a second "recorded" line.
	if (!bFirstStudy || SubjectId.IsNone()) return;
	Deliver(QRVeraLines::StudyComplete, EQRVeraPriority::Discovery, ToneSetting, false);
}

void UQRVeraSubsystem::NotifyJournalOpened()
{
	const double Now = FPlatformTime::Seconds();
	const uint8 Frequency = uint8(FrequencySetting);
	if (!QRVeraLogic::Permits(Frequency, QRVeraLogic::Ambient)) return;
	if (!QRVeraLogic::GreetingDue(Now, LastGreeting, Frequency)) return;
	LastGreeting = Now;
	Deliver(QRVeraLines::JournalOpen, EQRVeraPriority::Ambient, ToneSetting, false);
}

// ─── Delivery ────────────────────────────────────────────────────────────

void UQRVeraSubsystem::Deliver(int32 Event, EQRVeraPriority LinePriority, EQRVeraTone LineTone, bool bPreview)
{
	if (!QRVeraLogic::Permits(uint8(FrequencySetting), uint8(LinePriority))) return;
	FQRVeraLine Line;
	Line.EventId = QRVeraLines::EventId(Event);
	Line.LineId = QRVeraLines::LineId(Event, LineTone);
	Line.Priority = LinePriority;
	Line.Text = QRVeraLines::LineText(Event, LineTone);
	Line.Tone = LineTone;
	Line.DisplaySeconds = float(QRVeraLogic::ReadSeconds(Line.Text.ToString().Len()));
	Line.bShowSubtitle = bSubtitles;
	Line.bPreview = bPreview;

	const double Now = FPlatformTime::Seconds();
	Pump(Now);
	QRVeraLogic::Item Entry;
	Entry.Key = Event;
	Entry.Priority = uint8(LinePriority);
	Entry.Duration = Line.DisplaySeconds;
	switch (Arbiter.Offer(Entry, Now))
	{
	case QRVeraLogic::Started:
		Present(Line);
		break;
	case QRVeraLogic::Interrupted:
		EndShowing(true);
		// A listener may have started a line of its own just now.
		if (!Arbiter.bShowing || Arbiter.Current.Key!=Event) return;
		Line.bInterrupted = true;
		Present(Line);
		break;
	case QRVeraLogic::Queued:
		Waiting.Add(Event, Line);
		break;
	default:
		break;
	}
}

void UQRVeraSubsystem::Present(FQRVeraLine Line)
{
	// By value: Line can come from Waiting, which this empties.
	ShowingLine = Line;
	Waiting.Remove(int32(Arbiter.Current.Key));
	UE_LOG(LogTemp, Log, TEXT("[VERA] %s %s: %s"), *Line.EventId.ToString(), *Line.LineId.ToString(), *Line.Text.ToString());
	if (OnLine.IsBound())
	{
		OnLine.Broadcast(Line);
		return;
	}
	// No subtitle widget bound yet: use the HUD toast so the line is seen.
	if (!Line.bShowSubtitle) return;
	const ULocalPlayer* LP = GetLocalPlayer();
	const APlayerController* PC = LP ? LP->GetPlayerController(LP->GetWorld()) : nullptr;
	if (AQRHUD* HUD = PC ? Cast<AQRHUD>(PC->GetHUD()) : nullptr)
		HUD->PushNotification(Line.Text, Line.DisplaySeconds, Line.Priority==EQRVeraPriority::Urgent);
}

void UQRVeraSubsystem::EndShowing(bool bInterrupted)
{
	// The arbiter has already moved on; tell the UI the old line is gone.
	if (ShowingLine.LineId.IsNone()) return;
	const FName Ended = ShowingLine.LineId;
	ShowingLine = FQRVeraLine();
	OnLineEnded.Broadcast(Ended, bInterrupted);
}

void UQRVeraSubsystem::Silence(uint8 Frequency)
{
	if (Arbiter.Purge(Frequency)) EndShowing(true);
	for (auto It = Waiting.CreateIterator(); It; ++It)
		if (!Arbiter.Holds(It.Key())) It.RemoveCurrent();
}

void UQRVeraSubsystem::Pump(double Now)
{
	const QRVeraLogic::StepResult Step = Arbiter.Advance(Now);
	if (Step.bEnded) EndShowing(false);
	for (auto It = Waiting.CreateIterator(); It; ++It)
		if (It.Key()!=Step.Next.Key && !Arbiter.Holds(It.Key())) It.RemoveCurrent();   // went stale while waiting
	// EndShowing told the listeners. If one of them started a preview, that
	// has the floor now, not the line the arbiter had lined up.
	if (Step.bStarted && Arbiter.bShowing && Arbiter.Current.Key==Step.Next.Key)
	{
		if (const FQRVeraLine* Next = Waiting.Find(Step.Next.Key)) Present(*Next);
	}
}

// ─── Tick: expedition boundary, health, subtitle timing ─────────────────

void UQRVeraSubsystem::ResetExpedition()
{
	if (Arbiter.bShowing) EndShowing(true);
	Arbiter.Clear();
	Waiting.Reset();
	HealthGate = QRVeraLogic::CriticalGate();
	LastGreeting = -1.;
}

void UQRVeraSubsystem::PollHealth()
{
	const ULocalPlayer* LP = GetLocalPlayer();
	const APlayerController* PC = LP ? LP->GetPlayerController(LP->GetWorld()) : nullptr;
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn) return;
	if (const AQRCharacter* Character = Cast<AQRCharacter>(Pawn); Character && Character->IsHeldForWorldBuild()) return;
	const UQRSurvivalComponent* Survival = Pawn->FindComponentByClass<UQRSurvivalComponent>();
	if (!Survival || Survival->MaxHealth<=0.f) return;
	if (Survival->bIsDead)
	{
		HealthGate.Step(0.f, false);
		// Nothing unprompted for a dead survivor; a preview may still finish.
		Silence(QRVeraLogic::Silent);
		return;
	}
	if (HealthGate.Step(Survival->Health/Survival->MaxHealth, true))
		Deliver(QRVeraLines::HealthCritical, EQRVeraPriority::Urgent, ToneSetting, false);
}

bool UQRVeraSubsystem::TickVera(float DeltaSeconds)
{
	// A split-screen player can join after this subsystem first loaded.
	if (SettingsSlot()!=LoadedSlot)
	{
		LoadPreferences();
		OnPreferencesChanged.Broadcast();
	}
	const ULocalPlayer* LP = GetLocalPlayer();
	UWorld* World = LP ? LP->GetWorld() : nullptr;
	if (World!=ObservedWorld.Get())
	{
		// New map or expedition: greeting and warning memory start fresh.
		ResetExpedition();
		ObservedWorld = World;
	}
	const double Now = FPlatformTime::Seconds();
	if (World && World->IsGameWorld()) PollHealth();
	Pump(Now);
	return true;
}

// ─── qr.Vera: try tones and settings in Play before the settings UI exists ──

namespace QRVeraConsole
{
	void Run(const TArray<FString>& Args, UWorld* World)
	{
		const FString Verb = Args.Num()>0 ? Args[0].ToLower() : FString(TEXT("status"));
		const FString Value = Args.Num()>1 ? Args[1] : FString();
		const int32 PlayerIndex = Args.Num()>2 ? FCString::Atoi(*Args[2]) : 0;
		const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
		const ULocalPlayer* LP = GI ? GI->GetLocalPlayerByIndex(PlayerIndex) : nullptr;
		UQRVeraSubsystem* Vera = LP ? LP->GetSubsystem<UQRVeraSubsystem>() : nullptr;
		if (!Vera)
		{
			UE_LOG(LogTemp, Warning, TEXT("[VERA] No local player %d. Run this in Play."), PlayerIndex);
			return;
		}
		const int32 Tone = QRVeraLogic::ToneFromName(*Value);
		bool bOk = true;
		if (Verb==TEXT("preview"))
		{
			FQRVeraLine Line;
			bOk = Tone>=0 && Vera->PreviewTone(EQRVeraTone(Tone), Line);
		}
		else if (Verb==TEXT("tone")) bOk = Tone>=0 && Vera->SetTone(EQRVeraTone(Tone));
		else if (Verb==TEXT("frequency"))
		{
			const int32 Frequency = QRVeraLogic::FrequencyFromName(*Value);
			bOk = Frequency>=0;
			if (bOk) Vera->SetFrequency(EQRVeraFrequency(Frequency));
		}
		else if (Verb==TEXT("subtitles")) Vera->SetSubtitlesEnabled(Value.ToBool());
		else if (Verb==TEXT("flirt")) Vera->SetFlirtatiousAllowed(Value.ToBool());
		else if (Verb==TEXT("reset")) Vera->ResetPreferences();
		else bOk = Verb==TEXT("status");
		if (!bOk)
			UE_LOG(LogTemp, Warning, TEXT("[VERA] Refused: qr.Vera %s %s (unknown name, or Flirtatious without 'qr.Vera flirt 1')"), *Verb, *Value);
		UE_LOG(LogTemp, Log, TEXT("[VERA] Player %d: tone %s, frequency %s, subtitles %s, flirtatious %s"),
			PlayerIndex, ANSI_TO_TCHAR(QRVeraLogic::ToneName(int32(Vera->GetTone()))),
			ANSI_TO_TCHAR(QRVeraLogic::FrequencyName(int32(Vera->GetFrequency()))),
			Vera->AreSubtitlesEnabled() ? TEXT("on") : TEXT("off"),
			Vera->IsFlirtatiousAllowed() ? TEXT("allowed") : TEXT("off"));
	}

	FAutoConsoleCommandWithWorldAndArgs Command(
		TEXT("qr.Vera"),
		TEXT("qr.Vera [status | preview <Tone> | tone <Tone> | frequency <Silent|Essential|Normal|Frequent> | subtitles 0/1 | flirt 0/1 | reset] [local player = 0]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Run));
}
