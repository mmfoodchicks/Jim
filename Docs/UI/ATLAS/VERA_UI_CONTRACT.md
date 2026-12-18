# VERA | UI contract for Codex

Claude, 2026-12-18. The offline service is in code (uncompiled). Bind the UI to it once; no other gameplay calls are needed.

## Where

- Header: `QuietRiftEnigma/Source/QuietRiftEnigma/Public/QRVeraSubsystem.h`
- Class: `UQRVeraSubsystem`, a `ULocalPlayerSubsystem`, so there is one per local player. Split-screen players keep separate settings.
- Get it in C++ from a widget's owning player:

```cpp
#include "QRVeraSubsystem.h"

UQRVeraSubsystem* Vera = GetOwningLocalPlayer() ? GetOwningLocalPlayer()->GetSubsystem<UQRVeraSubsystem>() : nullptr;
// or from a controller:  UQRVeraSubsystem::ForController(PC)
```

In Blueprint, use *Get Local Player Subsystem* with class `QRVeraSubsystem`.

## Subtitles: bind once

```cpp
UPROPERTY(BlueprintAssignable) FQRVeraLineSignature OnLine;              // (const FQRVeraLine& Line)
UPROPERTY(BlueprintAssignable) FQRVeraLineEndedSignature OnLineEnded;    // (FName LineId, bool bInterrupted)
UPROPERTY(BlueprintAssignable) FQRVeraPreferencesSignature OnPreferencesChanged;  // ()
bool GetCurrentLine(FQRVeraLine& OutLine) const;   // for a widget created mid-line
```

On `OnLine`, show `Line.Text` while `Line.bShowSubtitle` is true. Hide it after `Line.DisplaySeconds` (2–7 s, from text length), on the next `OnLine`, or on `OnLineEnded`.

- Only one line shows at a time.
- A new line with `bInterrupted` set replaced the old one at once. Cut it with no fade-out.
- Use `Priority == Urgent` for the urgent treatment (the Bible's amber).
- The timer runs in real time, so subtitles also clear while the game is paused.

**Fallback.** While nothing is bound to `OnLine`, the service uses `AQRHUD::PushNotification`. Once your widget binds, the toast stops by itself. The toast draws on the HUD canvas, so a full-screen menu (the journal) covers it. That is one reason the journal greeting needs your subtitle widget.

```cpp
struct FQRVeraLine
{
    FName EventId;           // VERA.Preview | VERA.HealthCritical | VERA.StudyComplete | VERA.JournalOpen
    FName LineId;            // <Line>.<Tone>, e.g. StudyComplete.Sarcastic (stable, for VO)
    EQRVeraPriority Priority;// Ambient < Discovery < Requested < Urgent
    FText Text;              // localized, namespace "QRVera", key = LineId
    EQRVeraTone Tone;
    float DisplaySeconds;
    bool bShowSubtitle;      // the player's subtitle setting
    bool bPreview;
    bool bInterrupted;       // this line cut off the previous one
};
```

## Settings page

```cpp
EQRVeraTone GetTone() const;            bool SetTone(EQRVeraTone NewTone);          // false for Flirtatious without the opt-in
EQRVeraFrequency GetFrequency() const;  void SetFrequency(EQRVeraFrequency NewFrequency);
bool AreSubtitlesEnabled() const;       void SetSubtitlesEnabled(bool bEnabled);
bool IsFlirtatiousAllowed() const;      void SetFlirtatiousAllowed(bool bAllow);    // off → tone returns to Professional
void ResetPreferences();                // Professional, Normal, subtitles on, opt-in off
TArray<EQRVeraTone> GetSelectableTones() const;   // 9 tones, or 10 once the opt-in is on
static FText GetToneDisplayName(EQRVeraTone InTone);
static FText GetFrequencyDisplayName(EQRVeraFrequency InFrequency);   // Silent / Urgent only / Normal / Frequent
```

- Every setter saves at once to `GameUserSettings.ini`, section `[/Script/QuietRiftEnigma.VeraSettings]`. Keys are suffixed with the local player index: `Tone.0`, `Frequency.0`, `Subtitles.0`, `AllowFlirtatious.0`.
- There is no Apply or Undo step. If the page offers Undo, store the opening values and set them back.
- `OnPreferencesChanged` fires after every change, including a split-screen player joining and their own settings loading.
- Keep Flirtatious behind a separate opt-in toggle. Never select it by default.

Frequency:

| Value | Unprompted lines |
|---|---|
| Silent | None. Previews still play. Vitals HUD warnings are independent and still show. |
| Essential ("Urgent only") | Critical-health warning only. |
| Normal (default) | Warnings, first study of a species, journal greeting (first open, then at most every 10 min). |
| Frequent | As Normal; greeting at most every 90 s. |

## Preview

```cpp
bool PreviewTone(EQRVeraTone PreviewedTone, FQRVeraLine& OutLine);   // plays the completed-study line
static FText GetPreviewText(EQRVeraTone PreviewedTone);              // text only, plays nothing
```

- `PreviewTone` plays through the same `OnLine` path at priority `Requested`, whatever the frequency.
- A newer preview replaces the last one at once.
- A critical-health warning takes precedence over a preview.
- It touches no world state, codex, greeting clock or warning memory.
- It returns false for Flirtatious until the opt-in is on.

## What fires today

| Event | When | Priority |
|---|---|---|
| `VERA.HealthCritical` | Health falls to 20% (same line as the vitals HUD). Once per crossing; re-arms at 35%; never while dead. | Urgent |
| `VERA.StudyComplete` | A held-V study makes a species Known for the first time. Repeat studies stay quiet. | Discovery |
| `VERA.JournalOpen` | K opens the journal: the first open of an expedition, then per the frequency table. | Ambient |

- K and hold V are unchanged.
- No line names a subject, counts records or mentions anything the player hasn't found.
- Nothing grants rewards or research.
- FinalClan is not wired: no canonical reveal exists in the code, the GDD documents or PROLOGUE_DESIGN.md.

## Testing without the UI

The `qr.Vera` console command:

```
qr.Vera status
qr.Vera preview Sarcastic
qr.Vera tone Military
qr.Vera frequency Silent
qr.Vera subtitles 0
qr.Vera flirt 1
qr.Vera reset
qr.Vera tone Unhinged 1       # second local player
```

Every line also logs as `[VERA] <EventId> <LineId>: <text>`.
