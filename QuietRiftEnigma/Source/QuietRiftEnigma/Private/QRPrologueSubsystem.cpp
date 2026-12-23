#include "Prologue/QRPrologueSubsystem.h"
#include "Prologue/QRPrologueCuePlayer.h"
#include "Prologue/QRPrologueGameMode.h"
#include "Prologue/QRPrologueRules.h"
#include "Prologue/QRSubtitleWidget.h"
#include "Prologue/QRObjectivePromptWidget.h"
#include "Prologue/QRSkipPromptWidget.h"
#include "Prologue/QRPrologueCardWidget.h"
#include "QRPrologueData.h"
#include "QRCharacter.h"
#include "QRPronounLibrary.h"
#include "QRKeys.h"
#include "Components/LightComponentBase.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "UObject/UnrealType.h"
#include <string>

#define LOCTEXT_NAMESPACE "QRPrologue"

namespace QRPrologueHub
{
	// Above the HUD (0..20), below the menus (the pause menu is 500).
	static constexpr int32 ZObjective = 40;
	static constexpr int32 ZSubtitle = 50;
	static constexpr int32 ZSkip = 55;
	static constexpr int32 ZCard = 60;
	static constexpr float AlarmBlinkSeconds = 0.5f;

	static const FName LightNormal(TEXT("PRO_Light_Normal"));
	static const FName LightNight(TEXT("PRO_Light_Night"));
	static const FName LightAlarm(TEXT("PRO_Light_Alarm"));
	static const FName LightEmergency(TEXT("PRO_Light_Emergency"));
	static const FName ClockTag(TEXT("PRO_Clock"));

	static void SetLit(AActor* Actor, bool bLit)
	{
		TInlineComponentArray<ULightComponentBase*> LightParts(Actor);
		for (ULightComponentBase* Part : LightParts) Part->SetVisibility(bLit);
		// Glowing lamp housings carry the tag too.
		if (LightParts.Num() == 0) Actor->SetActorHiddenInGame(!bLit);
	}
}

UQRPrologueSubsystem* UQRPrologueSubsystem::Get(const UObject* WorldContext)
{
	if (!WorldContext || !GEngine) return nullptr;
	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull);
	return World ? World->GetSubsystem<UQRPrologueSubsystem>() : nullptr;
}

bool UQRPrologueSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UQRPrologueSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld()) World->GetTimerManager().ClearTimer(AlarmBlinkTimer);
	if (CuePlayer) CuePlayer->Shutdown();
	CuePlayer = nullptr;
	// Widgets belong to the viewport, which goes with the world.
	SubtitleWidget = nullptr;
	ObjectiveWidget = nullptr;
	SkipWidget = nullptr;
	CardWidget = nullptr;
	Super::Deinitialize();
}

// ── State and reports ────────────────────────────────────────────

void UQRPrologueSubsystem::SetState(EQRPrologueState NewState)
{
	const QRPrologueRules::EState From = static_cast<QRPrologueRules::EState>(State);
	const QRPrologueRules::EState To = static_cast<QRPrologueRules::EState>(NewState);
	if (!QRPrologueRules::CanTransition(From, To))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Prologue] refused state change %d -> %d"), static_cast<int32>(State), static_cast<int32>(NewState));
		return;
	}
	const EQRPrologueState OldState = State;
	State = NewState;
	UE_LOG(LogTemp, Log, TEXT("[Prologue] state %d -> %d"), static_cast<int32>(OldState), static_cast<int32>(NewState));
	OnStateChanged.Broadcast(OldState, NewState);
}

bool UQRPrologueSubsystem::IsPrologueWorld() const
{
	const UWorld* World = GetWorld();
	return World && Cast<AQRPrologueGameMode>(World->GetAuthGameMode()) != nullptr;
}

void UQRPrologueSubsystem::ReportStation(FName StationId, EQRStationEvent Event)
{
	if (Event == EQRStationEvent::SkipOffered)
	{
		SkipOfferStation = StationId;
	}
	else if (StationId == SkipOfferStation
		&& (Event == EQRStationEvent::Passed || Event == EQRStationEvent::Skipped || Event == EQRStationEvent::Exited))
	{
		SkipOfferStation = NAME_None;
	}
	OnStationEvent.Broadcast(StationId, Event);
}

void UQRPrologueSubsystem::ReportBeat(FName BeatId)
{
	OnBeat.Broadcast(BeatId);
}

void UQRPrologueSubsystem::ReportSequenceFinished(EQRPrologueSequence Sequence)
{
	OnSequenceFinished.Broadcast(Sequence);
}

void UQRPrologueSubsystem::RequestSkip(EQRPrologueSkip What)
{
	OnSkipRequested.Broadcast(What);
}

// ── Sound ────────────────────────────────────────────────────────

UQRPrologueCuePlayer* UQRPrologueSubsystem::EnsureCuePlayer()
{
	if (!CuePlayer)
	{
		CuePlayer = NewObject<UQRPrologueCuePlayer>(this);
		CuePlayer->Start(GetWorld());
	}
	return CuePlayer;
}

float UQRPrologueSubsystem::PlayCue(FName CueId, AActor* Source)
{
	return CueId.IsNone() ? 0.f : EnsureCuePlayer()->Play(CueId, Source);
}

void UQRPrologueSubsystem::StopBus(EQRCueBus Bus, float FadeSeconds)
{
	if (CuePlayer) CuePlayer->StopBus(Bus, FadeSeconds);
}

void UQRPrologueSubsystem::StopCue(FName CueId, float FadeSeconds)
{
	if (CuePlayer) CuePlayer->StopCue(CueId, FadeSeconds);
}

void UQRPrologueSubsystem::StopAllCues(float FadeSeconds)
{
	if (CuePlayer) CuePlayer->StopAll(FadeSeconds);
}

void UQRPrologueSubsystem::SetBusLowPass(EQRCueBus Bus, float CutoffHz)
{
	EnsureCuePlayer()->SetBusLowPass(Bus, CutoffHz);
}

bool UQRPrologueSubsystem::IsVoicePlaying() const
{
	return CuePlayer && CuePlayer->IsVoicePlaying();
}

bool UQRPrologueSubsystem::HasCue(FName CueId) const
{
	return CuePlayer ? CuePlayer->HasCue(CueId) : (!CueId.IsNone() && const_cast<UQRPrologueSubsystem*>(this)->EnsureCuePlayer()->HasCue(CueId));
}

// ── Lights and signs ─────────────────────────────────────────────

void UQRPrologueSubsystem::SetShipLights(EQRShipLightState NewLights)
{
	Lights = NewLights;
	bAlarmPhase = true;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AlarmBlinkTimer);
		if (Lights == EQRShipLightState::Alarm && !FQRPrologueSettings::GetBool(TEXT("ReduceFlashing"), false))
		{
			World->GetTimerManager().SetTimer(AlarmBlinkTimer, this, &UQRPrologueSubsystem::BlinkAlarm, QRPrologueHub::AlarmBlinkSeconds, true);
		}
	}
	ApplyShipLights();
	OnShipLightsChanged.Broadcast(Lights);
}

void UQRPrologueSubsystem::BlinkAlarm()
{
	bAlarmPhase = !bAlarmPhase;
	ApplyShipLights();
}

void UQRPrologueSubsystem::ApplyShipLights()
{
	UWorld* World = GetWorld();
	if (!World) return;
	const bool bNormal = Lights == EQRShipLightState::Normal;
	const bool bNight = Lights == EQRShipLightState::Night;
	const bool bAlarm = Lights == EQRShipLightState::Alarm && bAlarmPhase;
	// Floor strips: on whenever the main lights are not.
	const bool bEmergency = Lights == EQRShipLightState::Alarm || Lights == EQRShipLightState::Dark;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (Actor->Tags.Num() == 0) continue;
		if (Actor->ActorHasTag(QRPrologueHub::LightNormal)) QRPrologueHub::SetLit(Actor, bNormal);
		else if (Actor->ActorHasTag(QRPrologueHub::LightNight)) QRPrologueHub::SetLit(Actor, bNight);
		else if (Actor->ActorHasTag(QRPrologueHub::LightAlarm)) QRPrologueHub::SetLit(Actor, bAlarm);
		else if (Actor->ActorHasTag(QRPrologueHub::LightEmergency)) QRPrologueHub::SetLit(Actor, bEmergency);
	}
}

void UQRPrologueSubsystem::SetTaggedText(FName ActorTag, const FString& Copy)
{
	UWorld* World = GetWorld();
	if (!World || ActorTag.IsNone()) return;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (!It->ActorHasTag(ActorTag)) continue;
		TInlineComponentArray<UTextRenderComponent*> Signs(*It);
		for (UTextRenderComponent* Sign : Signs) Sign->SetText(FText::FromString(Copy));
	}
}

void UQRPrologueSubsystem::SetClockText(const FString& Time)
{
	if (Time.IsEmpty()) return;
	SetTaggedText(QRPrologueHub::ClockTag, FString::Printf(TEXT("MISSION DAY 2,637 \u00B7 %s"), *Time));
}

// ── Input ────────────────────────────────────────────────────────

APlayerController* UQRPrologueSubsystem::LocalController() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetFirstPlayerController() : nullptr;
}

void UQRPrologueSubsystem::SetInputLock(bool bLocked, bool bAllowLook)
{
	bInputLocked = bLocked;
	bLockAllowsLook = bAllowLook;
	ApplyInputLockToController();
	OnInputLockChanged.Broadcast(bLocked, bAllowLook);
}

void UQRPrologueSubsystem::ApplyInputLockToController()
{
	APlayerController* Controller = LocalController();
	if (!Controller) return;
	// The controller counts these calls, so each is made once per change. A new
	// body or the end of the world-build hold wipes the controller's counts
	// (ResetIgnoreInputFlags): a lock that should still stand is put back.
	const bool bWantMove = bInputLocked;
	const bool bWantLook = bInputLocked && !bLockAllowsLook;
	const bool bMoveIgnored = Controller->IsMoveInputIgnored();
	const bool bLookIgnored = Controller->IsLookInputIgnored();
	if (bWantMove && (!bMoveIgnoreApplied || !bMoveIgnored)) Controller->SetIgnoreMoveInput(true);
	else if (!bWantMove && bMoveIgnoreApplied && bMoveIgnored) Controller->SetIgnoreMoveInput(false);
	bMoveIgnoreApplied = bWantMove;
	if (bWantLook && (!bLookIgnoreApplied || !bLookIgnored)) Controller->SetIgnoreLookInput(true);
	else if (!bWantLook && bLookIgnoreApplied && bLookIgnored) Controller->SetIgnoreLookInput(false);
	bLookIgnoreApplied = bWantLook;
}

TArray<FKey> UQRPrologueSubsystem::GetKeysForAction(FName ActionName) const
{
	TArray<FKey> Keys;
	const APlayerController* Controller = LocalController();
	const AQRCharacter* Character = Controller ? Cast<AQRCharacter>(Controller->GetPawn()) : nullptr;
	if (!Character) return Keys;

	const UInputAction* Action = nullptr;
	const std::basic_string<TCHAR> Wanted(*ActionName.ToString());
	const int32 HotbarNumber = QRPrologueRules::HotbarSlotNumber(Wanted);
	if (HotbarNumber > 0)
	{
		if (Character->HotbarSlotActions.IsValidIndex(HotbarNumber - 1)) Action = Character->HotbarSlotActions[HotbarNumber - 1].Get();
	}
	else
	{
		// "Sprint" -> the character's SprintAction property.
		const FString PropertyName = ActionName.ToString() + TEXT("Action");
		if (const FObjectPropertyBase* Property = FindFProperty<FObjectPropertyBase>(AQRCharacter::StaticClass(), *PropertyName))
		{
			Action = Cast<UInputAction>(Property->GetObjectPropertyValue_InContainer(Character));
		}
	}
	if (!Action) return Keys;
	if (const ULocalPlayer* Player = Controller->GetLocalPlayer())
	{
		if (const UEnhancedInputLocalPlayerSubsystem* Input = Player->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			Keys = Input->QueryKeysMappedToAction(Action);
		}
	}
	// A pad is no mapping: UQRPadSubsystem sends the action itself.
	if (Keys.IsEmpty()) return Keys;
	const FString Row = ActionName == TEXT("UseHeld") ? FString(TEXT("Aim")) : ActionName.ToString();
	for (int32 I = 0; I < QRKeyRules::Rows; ++I)
	{
		const FKey Button = Row == ANSI_TO_TCHAR(QRKeyRules::Table[I].Id) ? QRKeys::PadOf(static_cast<EQRKey>(I)) : FKey();
		if (Button.IsValid()) Keys.Add(Button);
	}
	if (ActionName == TEXT("Move")) Keys.Append({ EKeys::Gamepad_LeftStick_Up, EKeys::Gamepad_LeftStick_Down, EKeys::Gamepad_LeftStick_Left, EKeys::Gamepad_LeftStick_Right });
	return Keys;
}

FText UQRPrologueSubsystem::ResolveKeyTokens(const FText& In) const
{
	using FStdString = std::basic_string<TCHAR>;
	FStdString Work(*In.ToString());
	std::size_t Begin = 0, End = 0, From = 0;
	FStdString Name;
	bool bChanged = false;
	while (QRPrologueRules::FindKeyToken(Work, From, Begin, End, Name))
	{
		// An unbound action still reads: "[Sprint]".
		FString Shown = FString(Name.c_str());
		const TArray<FKey> Keys = GetKeysForAction(FName(Name.c_str()));
		const bool bPad = QRKeys::UsesPad();
		if (bPad && Name == TEXT("Move")) Shown = TEXT("Left stick");
		else if (bPad && Name == TEXT("Look")) Shown = TEXT("Right stick");
		else for (const FKey& Key : Keys)
		{
			if (bPad && Key.IsGamepadKey()) { Shown = QRKeys::NameOfKey(Key); break; }
			if (!bPad && !Key.IsGamepadKey()) { Shown = Key.GetDisplayName().ToString(); break; }
		}
		if (!bPad && Keys.Num() > 0 && Shown == FString(Name.c_str())) Shown = Keys[0].GetDisplayName().ToString();
		const FStdString Replacement = FStdString(TEXT("[")) + FStdString(*Shown) + FStdString(TEXT("]"));
		Work.replace(Begin, End - Begin, Replacement);
		From = Begin + Replacement.size();
		bChanged = true;
	}
	return bChanged ? FText::FromString(FString(Work.c_str())) : In;
}

// ── Screen ───────────────────────────────────────────────────────

template <class TWidget>
TWidget* UQRPrologueSubsystem::EnsureWidget(TObjectPtr<TWidget>& Held, int32 ZOrder)
{
	if (!Held)
	{
		if (APlayerController* Controller = LocalController())
		{
			Held = CreateWidget<TWidget>(Controller, TWidget::StaticClass());
			if (Held) Held->AddToViewport(ZOrder);
		}
	}
	return Held;
}

UQRObjectivePromptWidget* UQRPrologueSubsystem::EnsureObjectiveWidget()
{
	return EnsureWidget(ObjectiveWidget, QRPrologueHub::ZObjective);
}

void UQRPrologueSubsystem::SetObjective(const FText& Text)
{
	if (Text.IsEmpty() && !ObjectiveWidget) return;
	if (UQRObjectivePromptWidget* Widget = EnsureObjectiveWidget()) Widget->SetObjective(ResolveKeyTokens(Text));
}

void UQRPrologueSubsystem::ShowPrompt(const FText& Text, float Seconds)
{
	if (UQRObjectivePromptWidget* Widget = EnsureObjectiveWidget()) Widget->ShowPrompt(ResolveKeyTokens(Text), Seconds);
}

void UQRPrologueSubsystem::ClearPrompt()
{
	if (ObjectiveWidget) ObjectiveWidget->ClearPrompt();
}

void UQRPrologueSubsystem::ShowCard(const FText& Text, float Seconds, EQRCardStyle Style)
{
	if (UQRPrologueCardWidget* Widget = EnsureWidget(CardWidget, QRPrologueHub::ZCard)) Widget->ShowCard(Text, Seconds, Style);
}

void UQRPrologueSubsystem::HideCard()
{
	if (CardWidget) CardWidget->HideCard();
}

bool UQRPrologueSubsystem::IsCardShowing() const
{
	return CardWidget && CardWidget->IsShowing();
}

void UQRPrologueSubsystem::ShowSkipPrompt(const FText& Text, float Fraction01)
{
	if (UQRSkipPromptWidget* Widget = EnsureWidget(SkipWidget, QRPrologueHub::ZSkip)) Widget->ShowHold(ResolveKeyTokens(Text), Fraction01);
}

void UQRPrologueSubsystem::HideSkipPrompt()
{
	if (SkipWidget) SkipWidget->HideHold();
}

void UQRPrologueSubsystem::ShowSubtitle(FName Speaker, const FText& Line, float Seconds)
{
	if (Line.IsEmpty() || !FQRPrologueSettings::GetBool(TEXT("Subtitles"), true)) return;
	UQRSubtitleWidget* Widget = EnsureWidget(SubtitleWidget, QRPrologueHub::ZSubtitle);
	if (!Widget) return;

	FString Copy = ResolveKeyTokens(Line).ToString();
	const APlayerController* Controller = LocalController();
	if (const AQRCharacter* Character = Controller ? Cast<AQRCharacter>(Controller->GetPawn()) : nullptr)
	{
		Copy = UQRPronounLibrary::Substitute(Copy, Character->PlayerIdentity);
	}
	Widget->SetTextScale(FQRPrologueSettings::GetFloat(TEXT("SubtitleScale"), 1.f));
	Widget->SetShowSpeakerNames(FQRPrologueSettings::GetBool(TEXT("SpeakerNames"), true));
	Widget->ShowLine(GetSpeakerDisplayName(Speaker), FText::FromString(Copy), Seconds);
}

UDataTable* UQRPrologueSubsystem::PassengerTable()
{
	if (!bPassengersTried)
	{
		bPassengersTried = true;
		Passengers = QRPrologueData::LoadTable(QRPrologue::DT_Passengers);
	}
	return Passengers;
}

FText UQRPrologueSubsystem::GetSpeakerDisplayName(FName Speaker) const
{
	if (Speaker.IsNone()) return FText::GetEmpty();
	static const FName Ship(TEXT("ORA"));
	static const FName Pod(TEXT("POD"));
	static const FName Player(TEXT("PLAYER"));
	if (Speaker == Ship) return LOCTEXT("SpeakerShip", "ORA");
	if (Speaker == Pod) return LOCTEXT("SpeakerPod", "Pod");
	if (Speaker == Player) return LOCTEXT("SpeakerPlayer", "You");
	if (const UDataTable* Table = const_cast<UQRPrologueSubsystem*>(this)->PassengerTable())
	{
		if (const FQRPassengerRow* Row = Table->FindRow<FQRPassengerRow>(Speaker, TEXT("PrologueSpeaker"), false))
		{
			// "Dr. Ngozi Umeh" is called Umeh on screen.
			const FString Full = Row->DisplayName.ToString();
			int32 LastSpace = INDEX_NONE;
			return FText::FromString(Full.FindLastChar(TEXT(' '), LastSpace) ? Full.Mid(LastSpace + 1) : Full);
		}
	}
	// Dialogue rows already carry a plain name.
	return FText::FromName(Speaker);
}

#undef LOCTEXT_NAMESPACE
