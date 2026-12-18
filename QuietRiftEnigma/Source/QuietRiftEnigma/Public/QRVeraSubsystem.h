#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "Containers/Ticker.h"
#include "QRVeraLogic.h"
#include "QRVeraSubsystem.generated.h"

class AController;

// VERA voice styles. Every tone states the same gameplay fact.
UENUM(BlueprintType)
enum class EQRVeraTone : uint8
{
	Professional,
	Endearing,
	Sassy,
	Sarcastic,
	Motherly,
	Flirtatious     UMETA(ToolTip = "Opt-in: needs SetFlirtatiousAllowed(true) first"),
	Military,
	Enthusiastic,
	Unhinged,
	Minimalist,
};

// How much VERA speaks unprompted. Previews always play.
UENUM(BlueprintType)
enum class EQRVeraFrequency : uint8
{
	Silent          UMETA(ToolTip = "No unprompted lines. Visual HUD warnings still show"),
	Essential       UMETA(ToolTip = "Urgent warnings only"),
	Normal          UMETA(ToolTip = "Warnings, discoveries and an occasional journal greeting"),
	Frequent        UMETA(ToolTip = "As Normal, greeting more often"),
};

// Lowest first. A higher priority cuts off a lower one at once.
UENUM(BlueprintType)
enum class EQRVeraPriority : uint8
{
	Ambient,
	Discovery,
	Requested,
	Urgent,
};

// One spoken / subtitled line. Text is localized; LineId names the authored
// line (stable, for VO), EventId what caused it.
USTRUCT(BlueprintType)
struct QUIETRIFTENIGMA_API FQRVeraLine
{
	GENERATED_BODY()

	// VERA.Preview, VERA.HealthCritical, VERA.StudyComplete, VERA.JournalOpen
	UPROPERTY(BlueprintReadOnly, Category = "QR|VERA") FName EventId;
	// <Line>.<Tone>, e.g. StudyComplete.Sarcastic
	UPROPERTY(BlueprintReadOnly, Category = "QR|VERA") FName LineId;
	UPROPERTY(BlueprintReadOnly, Category = "QR|VERA") EQRVeraPriority Priority = EQRVeraPriority::Ambient;
	UPROPERTY(BlueprintReadOnly, Category = "QR|VERA") FText Text;
	UPROPERTY(BlueprintReadOnly, Category = "QR|VERA") EQRVeraTone Tone = EQRVeraTone::Professional;
	// How long to keep the subtitle up.
	UPROPERTY(BlueprintReadOnly, Category = "QR|VERA") float DisplaySeconds = 0.f;
	// The player's subtitle setting. False: don't draw it (a voice track may still play later).
	UPROPERTY(BlueprintReadOnly, Category = "QR|VERA") bool bShowSubtitle = true;
	UPROPERTY(BlueprintReadOnly, Category = "QR|VERA") bool bPreview = false;
	// This line cut off the one before it.
	UPROPERTY(BlueprintReadOnly, Category = "QR|VERA") bool bInterrupted = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQRVeraLineSignature, const FQRVeraLine&, Line);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FQRVeraLineEndedSignature, FName, LineId, bool, bInterrupted);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FQRVeraPreferencesSignature);

/**
 * VERA, the expedition terminal's local assistant: authored lines only, no
 * network, microphone, TTS or model. One per local player, so split-screen
 * players keep their own tone and settings (GameUserSettings.ini,
 * [/Script/QuietRiftEnigma.VeraSettings], keys suffixed with the local
 * player index).
 *
 * UI contract: bind OnLine once; show Line.Text while bShowSubtitle, for
 * DisplaySeconds or until the next OnLine / OnLineEnded. With nothing bound,
 * lines fall back to the HUD toast. Live events: critical health (polled),
 * first study of a species (AQRCharacter::LogFieldStudy), journal open
 * (AQRCharacter::OnCodexPressed). Preview touches no world state or history.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRVeraSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	static UQRVeraSubsystem* ForController(const AController* Controller);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ── Preferences (saved per local player as they change) ──
	UFUNCTION(BlueprintPure, Category = "QR|VERA")
	EQRVeraTone GetTone() const { return ToneSetting; }
	// False (and no change) for Flirtatious until the opt-in is on.
	UFUNCTION(BlueprintCallable, Category = "QR|VERA")
	bool SetTone(EQRVeraTone NewTone);

	UFUNCTION(BlueprintPure, Category = "QR|VERA")
	EQRVeraFrequency GetFrequency() const { return FrequencySetting; }
	UFUNCTION(BlueprintCallable, Category = "QR|VERA")
	void SetFrequency(EQRVeraFrequency NewFrequency);

	UFUNCTION(BlueprintPure, Category = "QR|VERA")
	bool AreSubtitlesEnabled() const { return bSubtitles; }
	UFUNCTION(BlueprintCallable, Category = "QR|VERA")
	void SetSubtitlesEnabled(bool bEnabled);

	UFUNCTION(BlueprintPure, Category = "QR|VERA")
	bool IsFlirtatiousAllowed() const { return bAllowFlirtatious; }
	// Turning it off while Flirtatious is chosen returns the tone to Professional.
	UFUNCTION(BlueprintCallable, Category = "QR|VERA")
	void SetFlirtatiousAllowed(bool bAllow);

	// Professional, Normal, subtitles on, no opt-in.
	UFUNCTION(BlueprintCallable, Category = "QR|VERA")
	void ResetPreferences();

	// Tones the picker should list: all ten once the opt-in is on, else nine.
	UFUNCTION(BlueprintPure, Category = "QR|VERA")
	TArray<EQRVeraTone> GetSelectableTones() const;

	// ── Preview ──
	// Plays one line in PreviewedTone (the completed-study line) through the
	// normal subtitle path, priority Requested, whatever the frequency.
	// False for Flirtatious without the opt-in.
	UFUNCTION(BlueprintCallable, Category = "QR|VERA")
	bool PreviewTone(EQRVeraTone PreviewedTone, FQRVeraLine& OutLine);

	// The preview text without playing it (for a picker list).
	UFUNCTION(BlueprintPure, Category = "QR|VERA")
	static FText GetPreviewText(EQRVeraTone PreviewedTone);

	UFUNCTION(BlueprintPure, Category = "QR|VERA")
	static FText GetToneDisplayName(EQRVeraTone InTone);
	UFUNCTION(BlueprintPure, Category = "QR|VERA")
	static FText GetFrequencyDisplayName(EQRVeraFrequency InFrequency);

	// The line on screen now, for a widget created mid-line.
	UFUNCTION(BlueprintPure, Category = "QR|VERA")
	bool GetCurrentLine(FQRVeraLine& OutLine) const;

	// ── Notifications (local only) ──
	UPROPERTY(BlueprintAssignable, Category = "QR|VERA")
	FQRVeraLineSignature OnLine;
	UPROPERTY(BlueprintAssignable, Category = "QR|VERA")
	FQRVeraLineEndedSignature OnLineEnded;
	UPROPERTY(BlueprintAssignable, Category = "QR|VERA")
	FQRVeraPreferencesSignature OnPreferencesChanged;

	// ── Gameplay hooks ──
	// bFirstStudy: the species wasn't Known before this study. Repeats stay quiet.
	void NotifyStudyCompleted(FName SubjectId, bool bFirstStudy);
	void NotifyJournalOpened();

private:
	bool TickVera(float DeltaSeconds);
	void LoadPreferences();
	void SavePreferences() const;
	void PreferencesChanged();
	void ResetExpedition();
	void PollHealth();
	void Pump(double Now);
	void Deliver(int32 Event, EQRVeraPriority LinePriority, EQRVeraTone LineTone, bool bPreview);
	void Present(FQRVeraLine Line);
	void Silence(uint8 Frequency);
	void EndShowing(bool bInterrupted);
	int32 SettingsSlot() const;

	EQRVeraTone ToneSetting = EQRVeraTone::Professional;
	EQRVeraFrequency FrequencySetting = EQRVeraFrequency::Normal;
	bool bSubtitles = true;
	bool bAllowFlirtatious = false;
	int32 LoadedSlot = INDEX_NONE;

	QRVeraLogic::Arbiter Arbiter;
	QRVeraLogic::CriticalGate HealthGate;
	double LastGreeting = -1.;
	FQRVeraLine ShowingLine;
	TMap<int32, FQRVeraLine> Waiting;
	TWeakObjectPtr<UWorld> ObservedWorld;
	FTSTicker::FDelegateHandle TickHandle;
};
