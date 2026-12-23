#include "Prologue/QRPrologueDirector.h"
#include "Prologue/QRPrologueCinematic.h"
#include "Prologue/QRPrologueGameMode.h"
#include "Prologue/QRPrologueSubsystem.h"
#include "QRPrologueData.h"
#include "QRCharacter.h"
#include "QRDialogueComponent.h"
#include "QRHotbarComponent.h"
#include "QRInventoryComponent.h"
#include "QRItemInstance.h"
#include "QRKeys.h"
#include "QRLoadingScreenSubsystem.h"
#include "QRSaveSnapshotLibrary.h"
#include "QRSurvivalComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

#define LOCTEXT_NAMESPACE "QRPrologueDirector"

namespace QRPrologueFlow
{
	static constexpr float WellStartX = 5600.f;            // the Well begins 56 m spinward (PROLOGUE_DESIGN.md 3.2)
	static constexpr float CradleReachCm = 260.f;
	static constexpr float HealthFloor = 20.f;
	static constexpr float BandageGiveUpSeconds = 150.f;   // then the doctor does it for you
	static constexpr float MedBayLimitSeconds = 420.f;
	static constexpr float TravelRetrySeconds = 20.f;
	static constexpr float StandInBriefSeconds = 4.f;
	static constexpr float FallRescueCm = 3000.f;          // lower than any deck: the player is outside the hull

	static const FName SayPrefix(TEXT("PRO_Say_"));
	static const FName BeatBleed(TEXT("OKA_MB_02_L1"));
	static const FName BeatBandageAsked(TEXT("OKA_MB_02_End"));
	static const FName BeatMoveFree(TEXT("OKA_MB_01_End"));
	static const FName BeatMedBayDone(TEXT("OKA_MB_03_End"));
	static const FName BeatSong(TEXT("LIN_02_L1"));

	template <class TEnum>
	static bool EnumFromName(const FString& Name, TEnum& Out)
	{
		const int64 Value = StaticEnum<TEnum>()->GetValueByNameString(Name);
		if (Value == INDEX_NONE) return false;
		Out = static_cast<TEnum>(Value);
		return true;
	}
}

AQRPrologueDirector::AQRPrologueDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	// The pause menu stops the ship's clock with everything else.
	PrimaryActorTick.bTickEvenWhenPaused = false;
}

// ── Helpers ──────────────────────────────────────────────────────

APlayerController* AQRPrologueDirector::LocalPC() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetFirstPlayerController() : nullptr;
}

AQRCharacter* AQRPrologueDirector::PlayerCharacter() const
{
	const APlayerController* Controller = LocalPC();
	return Controller ? Cast<AQRCharacter>(Controller->GetPawn()) : nullptr;
}

AActor* AQRPrologueDirector::FindTagged(FName ActorTag) const
{
	if (ActorTag.IsNone() || !GetWorld()) return nullptr;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(ActorTag)) return *It;
	}
	return nullptr;
}

bool AQRPrologueDirector::IsActionDown(FName ActionName, const FKey& FallbackKey, const FKey& FallbackPad) const
{
	const APlayerController* Controller = LocalPC();
	if (!Controller) return false;
	if (Hub)
	{
		const TArray<FKey> Keys = Hub->GetKeysForAction(ActionName);
		for (const FKey& Key : Keys)
		{
			if (Controller->IsInputKeyDown(Key)) return true;
		}
		if (Keys.Num() > 0) return false;
	}
	return Controller->IsInputKeyDown(FallbackKey) || Controller->IsInputKeyDown(FallbackPad);
}

void AQRPrologueDirector::FadeTo(float Alpha, float Seconds, FLinearColor Tint)
{
	if (APlayerController* Controller = LocalPC())
	{
		if (Controller->PlayerCameraManager)
		{
			Controller->PlayerCameraManager->StartCameraFade(FadeAlpha, Alpha, FMath::Max(Seconds, 0.01f), Tint, false, true);
		}
	}
	FadeAlpha = Alpha;
}

// ── Start ────────────────────────────────────────────────────────

void AQRPrologueDirector::BeginPlay()
{
	Super::BeginPlay();

	Hub = UQRPrologueSubsystem::Get(this);
	BeatTable = QRPrologueData::LoadTable(QRPrologue::DT_Beats);
	StationTable = QRPrologueData::LoadTable(QRPrologue::DT_Assessment);
	DialogueTable = QRPrologueData::LoadTable(QRPrologue::DT_Dialogue);

	// The rows below are read by their raw memory: a table made for another struct is no table.
	if (BeatTable && BeatTable->GetRowStruct() != FQRPrologueBeatRow::StaticStruct()) BeatTable = nullptr;
	if (StationTable && StationTable->GetRowStruct() != FQRAssessmentStationRow::StaticStruct()) StationTable = nullptr;
	if (DialogueTable && DialogueTable->GetRowStruct() != FQRDialogueNodeRow::StaticStruct()) DialogueTable = nullptr;

	if (!Hub)
	{
		UE_LOG(LogTemp, Error, TEXT("[Prologue] no prologue subsystem in this world: opening the surface"));
		OpenSurfaceDirectly();
		return;
	}
	Hub->OnStationEvent.AddDynamic(this, &AQRPrologueDirector::HandleStationEvent);
	Hub->OnBeat.AddDynamic(this, &AQRPrologueDirector::HandleBeat);
	Hub->OnSequenceFinished.AddDynamic(this, &AQRPrologueDirector::HandleSequenceFinished);
	Hub->OnSkipRequested.AddDynamic(this, &AQRPrologueDirector::HandleSkip);

	// Without its words the prologue is an empty corridor: land the player instead.
	if (!DialogueTable || !BeatTable || !Hub->HasCue(FName(TEXT("ORA_PA_01"))))
	{
		UE_LOG(LogTemp, Error, TEXT("[Prologue] the prologue tables are not seeded (qr_seed_prologue_tables.run()): skipping to the surface"));
		bNothingToShow = true;
		BeginHandoff(false);
		return;
	}

	if (StationTable)
	{
		struct FOrdered { FName Id; const FQRAssessmentStationRow* Row; };
		TArray<FOrdered> Ordered;
		for (const TPair<FName, uint8*>& Pair : StationTable->GetRowMap())
		{
			Ordered.Add({ Pair.Key, reinterpret_cast<const FQRAssessmentStationRow*>(Pair.Value) });
		}
		Ordered.Sort([](const FOrdered& A, const FOrdered& B) { return A.Row->Order < B.Row->Order; });
		for (const FOrdered& Entry : Ordered)
		{
			if (!Plan.Add(Entry.Row->bStrictOrder)) break;
			StationIds.Add(Entry.Id);
			StationNames.Add(Entry.Row->DisplayName);
		}
	}
	bStationsInMap = FindTagged(FName(QRPrologue::Tag_Station)) != nullptr;
	// Built now, while the title card is up: the first shot must not wait for it.
	Stage = AQRPrologueCinematic::FindOrSpawn(GetWorld());
	StandInCradle = Stage && Stage->HasPod() ? nullptr : FindTagged(FName(QRPrologue::Tag_PlayerCradle));

	if (AQRCharacter* Character = PlayerCharacter())
	{
		if (Character->Survival)
		{
			// Seven years asleep: hungry and dry enough for the galley station to matter.
			Character->Survival->Hunger = 35.f;
			Character->Survival->Thirst = 30.f;
		}
	}

	const AQRPrologueGameMode* Mode = GetWorld() ? Cast<AQRPrologueGameMode>(GetWorld()->GetAuthGameMode()) : nullptr;
	const EQRPrologueState Jump = Mode ? Mode->GetJumpState() : EQRPrologueState::None;
	EnterState(EQRPrologueState::TitleCard);
	// Not before the cradles and the player have begun too.
	if (Jump > EQRPrologueState::TitleCard)
	{
		GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Jump]() { JumpToState(Jump); }));
	}
}

void AQRPrologueDirector::JumpToState(EQRPrologueState Target)
{
	if (!Hub || Target <= Hub->GetState()) return;
	if (Target >= EQRPrologueState::Handoff)
	{
		BeginHandoff(false);
		return;
	}
	// Walk the states in between without their scenes, then enter the last one properly.
	while (static_cast<uint8>(Hub->GetState()) + 1 < static_cast<uint8>(Target))
	{
		const EQRPrologueState Before = Hub->GetState();
		Hub->SetState(static_cast<EQRPrologueState>(static_cast<uint8>(Before) + 1));
		if (Hub->GetState() == Before) return;
	}
	Hub->HideCard();
	Hub->SetInputLock(false, true);
	FadeTo(0.f, 0.5f);
	PendingSayNode = NAME_None;
	NarrateNode = NAME_None;
	bWaitingForBandage = false;
	if (Target >= EQRPrologueState::PostAssessment)
	{
		for (int32 Index = 0; Index < Plan.Count; ++Index) Plan.Pass(Index);
	}
	EnterState(Target);
}

// ── State machine ────────────────────────────────────────────────

void AQRPrologueDirector::EnterState(EQRPrologueState NewState)
{
	if (!Hub) return;
	const EQRPrologueState OldState = Hub->GetState();
	Hub->SetState(NewState);
	if (Hub->GetState() != NewState) return;
	StateSeconds = 0.f;
	Furthest = FMath::Max(Furthest, NewState);
	Hub->SetClockText(FString(ANSI_TO_TCHAR(QRPrologueRules::StateClock(static_cast<QRPrologueRules::EState>(NewState)))));

	switch (NewState)
	{
	case EQRPrologueState::TitleCard:
		Hub->SetInputLock(true, false);
		FadeTo(1.f, 0.f);
		Hub->ShowCard(LOCTEXT("TitleCard",
			"UCAV MERIDIAN'S THRESHOLD\nMISSION DAY 2,637 \u00B7 SHIP TIME 17:52\nRANGE TO SEMELE: 71,400 KM\nMOON ORBIT INSERTION: 00:41"),
			QRPrologueRules::TitleCardSeconds, EQRCardStyle::ShipLog);
		break;

	case EQRPrologueState::MedBayWake:
		Hub->HideCard();
		Hub->SetShipLights(EQRShipLightState::Normal);
		Hub->SetInputLock(true, true);
		FadeTo(0.f, 2.5f);
		Hub->PlayCue(FName(TEXT("AMB_RingHum")));
		Hub->PlayCue(FName(TEXT("MUS_Prologue_Ship")));
		RequestSay(FName(TEXT("OKA_MB_01")));
		break;

	case EQRPrologueState::ShipOpen:
		Hub->SetInputLock(false, true);
		Hub->ClearPrompt();
		Hub->PlayCue(FName(TEXT("AMB_RingHum")));
		RefreshObjective();
		break;

	case EQRPrologueState::PostAssessment:
		Hub->SetInputLock(false, true);
		Hub->ClearPrompt();
		Hub->SetObjective(LOCTEXT("ObjectiveCradle", "Return to cradle 614 in Cryo Bay C"));
		break;

	case EQRPrologueState::PodSequence:
		Hub->SetObjective(FText::GetEmpty());
		Hub->ClearPrompt();
		Hub->SetInputLock(true, true);
		StartSequence(EQRPrologueSequence::Pod, 0.f, true);
		break;

	case EQRPrologueState::FallCinematic:
		Hub->SetInputLock(true, true);
		StartSequence(EQRPrologueSequence::Fall, bSkipToBridge ? QRPrologueRules::BridgeStartSeconds : 0.f, true);
		break;

	case EQRPrologueState::Handoff:
		Hub->SetObjective(FText::GetEmpty());
		Hub->ClearPrompt();
		Hub->HideSkipPrompt();
		Hub->HideCard();
		Hub->SetInputLock(true, false);
		PendingSayNode = NAME_None;
		NarrateNode = NAME_None;
		CueChain.Reset();
		if (bHandoffBridge)
		{
			// Asked for in the fall's last seconds: it runs on from where it is.
			const bool bInBridge = OldState == EQRPrologueState::FallCinematic && bSequenceRunning
				&& RunningSequence == EQRPrologueSequence::Fall && SequenceSeconds >= QRPrologueRules::BridgeStartSeconds;
			const float From = bInBridge ? SequenceSeconds : QRPrologueRules::BridgeStartSeconds;
			Hub->StopAllCues(0.2f);
			FadeTo(1.f, 0.2f);
			StartSequence(EQRPrologueSequence::Fall, From, true);   // told to the picture too: it goes black and clears the screen
		}
		else
		{
			bSequenceRunning = false;
			FadeTo(1.f, 0.4f);
			Travel();
		}
		break;

	default:
		break;
	}
}

void AQRPrologueDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Hub) return;
	StateSeconds += DeltaSeconds;

	// Nobody dies on the ship: the bleed lesson and the range cannot end the prologue.
	if (AQRCharacter* Character = PlayerCharacter())
	{
		if (!bSafeSpotSet)
		{
			bSafeSpotSet = true;
			SafeSpot = Character->GetActorLocation();
			SafeFacing = Character->GetActorRotation();
		}
		// The ship has no respawn of its own: one hard hit, or a gap in the deck, would end the game here.
		// Only while walking the decks: the pod and the fall may carry the body anywhere.
		const bool bFell = Hub->GetState() <= EQRPrologueState::PostAssessment
			&& Character->GetActorLocation().Z < SafeSpot.Z - QRPrologueFlow::FallRescueCm;
		if (Character->Survival && Character->Survival->bIsDead)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Prologue] the player died on the ship: back on their feet"));
			Character->Revive(bFell ? SafeSpot : Character->GetActorLocation(), bFell ? SafeFacing : Character->GetActorRotation());
		}
		else if (bFell)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Prologue] the player fell out of the ship: back to the start"));
			Character->TeleportTo(SafeSpot, SafeFacing, false, true);
			if (UCharacterMovementComponent* Legs = Character->GetCharacterMovement()) Legs->StopMovementImmediately();
		}
		if (Character->Survival && Character->Survival->Health < QRPrologueFlow::HealthFloor)
		{
			Character->Survival->Health = QRPrologueFlow::HealthFloor;
		}
	}
	else if (APlayerController* Controller = LocalPC())
	{
		// No body at all (it fell out of the world): the game mode makes another.
		AGameModeBase* Mode = GetWorld() ? GetWorld()->GetAuthGameMode() : nullptr;
		if (Mode && !Controller->GetPawn()) Mode->RestartPlayer(Controller);
	}

	Hub->RefreshInputLock();
	TickSpeech(DeltaSeconds);
	TickCueChain(DeltaSeconds);

	switch (Hub->GetState())
	{
	case EQRPrologueState::TitleCard:      TickTitleCard(); break;
	case EQRPrologueState::MedBayWake:     TickMedBay(DeltaSeconds); break;
	case EQRPrologueState::ShipOpen:       TickShipOpen(DeltaSeconds); break;
	case EQRPrologueState::PostAssessment: TickPostAssessment(); break;
	case EQRPrologueState::PodSequence:
	case EQRPrologueState::FallCinematic:  TickSequence(DeltaSeconds); break;
	case EQRPrologueState::Handoff:
	case EQRPrologueState::Done:           TickHandoff(DeltaSeconds); break;
	default: break;
	}
}

void AQRPrologueDirector::TickTitleCard()
{
	bool bSkip = StateSeconds >= QRPrologueRules::TitleCardSeconds;
	if (!bSkip && StateSeconds >= QRPrologueRules::TitleCardSkipAfter)
	{
		if (const APlayerController* Controller = LocalPC())
		{
			bSkip = Controller->WasInputKeyJustPressed(EKeys::SpaceBar) || Controller->WasInputKeyJustPressed(EKeys::Enter)
				|| Controller->WasInputKeyJustPressed(EKeys::LeftMouseButton) || Controller->WasInputKeyJustPressed(QRKeys::Of(EQRKey::Interact))
				|| Controller->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom);
		}
	}
	if (bSkip) EnterState(EQRPrologueState::MedBayWake);
}

// ── Speech ───────────────────────────────────────────────────────

void AQRPrologueDirector::RequestSay(FName NodeId)
{
	PendingSayNode = NodeId;
	PendingSaySeconds = 0.f;
	// An NPC that owns this node starts talking and reports "<Node>_L1".
	Hub->ReportBeat(FName(*(QRPrologueFlow::SayPrefix.ToString() + NodeId.ToString())));
}

void AQRPrologueDirector::StartNarration(FName NodeId)
{
	NarrateNode = NodeId;
	NarrateLine = 0;
	NarrateLeft = 0.f;
}

void AQRPrologueDirector::TickSpeech(float DeltaSeconds)
{
	if (!PendingSayNode.IsNone())
	{
		PendingSaySeconds += DeltaSeconds;
		if (PendingSaySeconds >= QRPrologueRules::NarrateAfterSeconds)
		{
			const FName Node = PendingSayNode;
			PendingSayNode = NAME_None;
			StartNarration(Node);
		}
	}
	if (NarrateNode.IsNone()) return;

	NarrateLeft -= DeltaSeconds;
	if (NarrateLeft > 0.f) return;

	const FQRDialogueNodeRow* Node = DialogueTable ? DialogueTable->FindRow<FQRDialogueNodeRow>(NarrateNode, TEXT("PrologueNarration"), false) : nullptr;
	const FName Finished = NarrateNode;
	if (Node && Node->Lines.IsValidIndex(NarrateLine))
	{
		const FQRDialogueLine& Line = Node->Lines[NarrateLine];
		const FName LineId(*FString::Printf(TEXT("%s_L%d"), *NarrateNode.ToString(), NarrateLine + 1));
		++NarrateLine;
		// A recorded take, when there is one, sets the pace; otherwise reading speed does.
		float Seconds = Hub->HasCue(LineId) ? Hub->PlayCue(LineId) : 0.f;
		if (Seconds <= 0.f)
		{
			Seconds = QRPrologueRules::CueSeconds(0.f, 0.f, Line.Text.ToString().Len());
			Hub->ShowSubtitle(FName(*Line.Speaker.ToString()), Line.Text, QRPrologueRules::SubtitleSeconds(Seconds));
		}
		NarrateLeft = Seconds + 0.35f;
		Hub->ReportBeat(LineId);
		return;
	}

	// Past the last line. Move on before reporting: the report may start the next scene.
	NarrateNode = Node ? Node->NextNodeId : NAME_None;
	NarrateLine = 0;
	NarrateLeft = 0.f;
	Hub->ReportBeat(FName(*(Finished.ToString() + TEXT("_End"))));
}

void AQRPrologueDirector::TickCueChain(float DeltaSeconds)
{
	// Keeps counting below zero: TickShipOpen reads it as "seconds since the chain ended".
	CueChainLeft = FMath::Max(CueChainLeft - DeltaSeconds, -1000.f);
	if (CueChain.Num() == 0 || CueChainLeft > 0.f) return;
	// Never over another voice (a station's own pass line, an announcement).
	if (Hub->IsVoicePlaying()) return;
	const FName Next = CueChain[0];
	CueChain.RemoveAt(0);
	CueChainLeft = Hub->PlayCue(Next) + 0.3f;
}

void AQRPrologueDirector::HandleBeat(FName BeatId)
{
	if (!Hub) return;

	// An NPC picked the line up: no narration needed.
	if (!PendingSayNode.IsNone() && BeatId.ToString().StartsWith(PendingSayNode.ToString() + TEXT("_")))
	{
		PendingSayNode = NAME_None;
	}

	const EQRPrologueState Current = Hub->GetState();
	if (BeatId == QRPrologueFlow::BeatMoveFree && Current == EQRPrologueState::MedBayWake)
	{
		Hub->SetInputLock(false, true);
	}
	else if (BeatId == QRPrologueFlow::BeatBleed && Current == EQRPrologueState::MedBayWake)
	{
		GiveBleedLesson();
	}
	else if (BeatId == QRPrologueFlow::BeatBandageAsked && Current == EQRPrologueState::MedBayWake)
	{
		GiveBleedLesson();   // in case the line beat was missed
		bWaitingForBandage = true;
		BandageSeconds = 0.f;
		Hub->SetInputLock(false, true);
		Hub->ShowPrompt(LOCTEXT("PromptBandage", "{key:Hotbar1} takes the bandage. {key:UseHeld} applies it."));
	}
	else if (BeatId == QRPrologueFlow::BeatMedBayDone && Current == EQRPrologueState::MedBayWake)
	{
		EnterState(EQRPrologueState::ShipOpen);
	}
	else if (BeatId == QRPrologueFlow::BeatSong)
	{
		Hub->PlayCue(FName(TEXT("SFX_TheSong")));
	}
	else if (BeatId == FName(QRPrologue::Beat_PodEntered) && Current == EQRPrologueState::PostAssessment)
	{
		EnterState(EQRPrologueState::PodSequence);
	}
}

// ── Med bay ──────────────────────────────────────────────────────

void AQRPrologueDirector::GiveBleedLesson()
{
	if (bBleedGiven) return;
	bBleedGiven = true;
	AQRCharacter* Character = PlayerCharacter();
	if (!Character) return;
	if (!Character->Inventory || !Character->Survival) return;
	const UQRItemDefinition* Bandage = FQRSaveSnapshot::ResolveItemDefinition(FName(TEXT("MED_BANDAGE")));
	UQRItemInstance* Given = Bandage ? Character->Inventory->ForceAddByDefinition(Bandage, 2) : nullptr;
	if (!Given)
	{
		// No bandage to hand over, so no wound to dress: the scene carries on without the lesson.
		UE_LOG(LogTemp, Warning, TEXT("[Prologue] MED_BANDAGE could not be given (run qr_seed_items): skipping the bleed lesson"));
		return;
	}
	if (Character->Hotbar) Character->Hotbar->AssignSlot(0, Given);
	Character->Survival->AddInjury(EQRInjuryType::Bleeding, EQRInjurySeverity::Minor);
}

void AQRPrologueDirector::TickMedBay(float DeltaSeconds)
{
	AQRCharacter* Character = PlayerCharacter();
	UQRSurvivalComponent* Vitals = nullptr;
	if (Character) Vitals = Character->Survival;

	if (bWaitingForBandage)
	{
		BandageSeconds += DeltaSeconds;
		const bool bStillBleeding = Vitals && Vitals->HasInjury(EQRInjuryType::Bleeding);
		if (bStillBleeding && BandageSeconds >= QRPrologueFlow::BandageGiveUpSeconds)
		{
			Vitals->TreatInjury(EQRInjuryType::Bleeding);
		}
		if (!bStillBleeding || BandageSeconds >= QRPrologueFlow::BandageGiveUpSeconds)
		{
			bWaitingForBandage = false;
			Hub->ClearPrompt();
			RequestSay(FName(TEXT("OKA_MB_03")));
		}
	}

	// A scene that never finishes (an NPC that went quiet) must not hold the player in the room.
	if (StateSeconds >= QRPrologueFlow::MedBayLimitSeconds)
	{
		if (Vitals && Vitals->HasInjury(EQRInjuryType::Bleeding)) Vitals->TreatInjury(EQRInjuryType::Bleeding);
		PendingSayNode = NAME_None;
		NarrateNode = NAME_None;
		bWaitingForBandage = false;
		EnterState(EQRPrologueState::ShipOpen);
	}
}

// ── Assessment ───────────────────────────────────────────────────

void AQRPrologueDirector::RefreshObjective()
{
	if (!Hub || Hub->GetState() != EQRPrologueState::ShipOpen) return;
	if (!bWellBriefed)
	{
		Hub->SetObjective(LOCTEXT("ObjectiveWell", "Report to Sergeant Matos in the Well, aft along Main Street"));
		return;
	}
	const int32 Open = Plan.FirstOpen();
	if (Open < 0 || !StationNames.IsValidIndex(Open)) return;
	Hub->SetObjective(FText::Format(LOCTEXT("ObjectiveStation", "Readiness Assessment {0}/{1}: {2}"),
		FText::AsNumber(Plan.PassedCount()), FText::AsNumber(Plan.Count), StationNames[Open]));
}

void AQRPrologueDirector::HandleStationEvent(FName StationId, EQRStationEvent Event)
{
	if (!Hub || Hub->GetState() != EQRPrologueState::ShipOpen) return;
	const int32 Index = StationIds.IndexOfByKey(StationId);
	if (Index == INDEX_NONE) return;

	if (Event == EQRStationEvent::SkipOffered)
	{
		Hub->ShowPrompt(LOCTEXT("PromptSkipStation", "Stuck? Pause and choose Skip this station."), 8.f);
		return;
	}
	if (Event != EQRStationEvent::Passed && Event != EQRStationEvent::Skipped) return;
	if (!Plan.Pass(Index)) return;

	if (Plan.AllPassed())
	{
		// Matos's last word, then the ship calls the player to bed.
		if (Event == EQRStationEvent::Passed) CueChain.Add(FName(TEXT("REY_S14_02")));
		EnterState(EQRPrologueState::PostAssessment);
		return;
	}
	RefreshObjective();
}

void AQRPrologueDirector::PassAllStations()
{
	if (!Hub || Hub->GetState() != EQRPrologueState::ShipOpen) return;
	bWellBriefed = true;
	// Stations hear "Skipped" and stand down; the last one moves the state on.
	for (int32 Index = 0; Index < StationIds.Num(); ++Index)
	{
		if (!Plan.bPassed[Index]) Hub->ReportStation(StationIds[Index], EQRStationEvent::Skipped);
		if (Hub->GetState() != EQRPrologueState::ShipOpen) return;
	}
	// No station table at all: there is nothing to pass.
	EnterState(EQRPrologueState::PostAssessment);
}

void AQRPrologueDirector::TickShipOpen(float DeltaSeconds)
{
	const AQRCharacter* Character = PlayerCharacter();
	if (!bWellBriefed && Character && Character->GetActorLocation().X >= QRPrologueFlow::WellStartX)
	{
		bWellBriefed = true;
		CueChain.Append({ FName(TEXT("REY_S00_01")), FName(TEXT("REY_S00_02")), FName(TEXT("REY_S00_03")) });
		RefreshObjective();
		// With no stations built there is nothing to do here but listen.
		bSelfPassQueued = !bStationsInMap || Plan.Count == 0;
	}
	if (bSelfPassQueued && CueChain.Num() == 0 && CueChainLeft <= -QRPrologueFlow::StandInBriefSeconds)
	{
		bSelfPassQueued = false;
		UE_LOG(LogTemp, Warning, TEXT("[Prologue] no assessment stations in the map: passing the assessment"));
		PassAllStations();
		return;
	}

	const int32 Line = Announcer.Tick(DeltaSeconds, Hub->IsVoicePlaying() || CueChain.Num() > 0 || !NarrateNode.IsNone());
	if (Line >= 0) Hub->PlayCue(FName(*FString::Printf(TEXT("ORA_PA_%02d"), Line + 1)));
}

// ── After the assessment ─────────────────────────────────────────

void AQRPrologueDirector::TickPostAssessment()
{
	// The first call waits for Matos to finish, within reason.
	const bool bHoldFirstCall = Reminders.Sent == 0 && StateSeconds < 30.f && (Hub->IsVoicePlaying() || CueChain.Num() > 0);
	const int32 Call = bHoldFirstCall ? -1 : Reminders.Tick(StateSeconds);
	if (Call >= 0)
	{
		Hub->PlayCue(FName(*FString::Printf(TEXT("ORA_POST_%02d"), Call + 1)));
		Hub->SetClockText(FString(ANSI_TO_TCHAR(QRPrologueRules::FPostReminders::Clock(Call))));
	}
	// The cradle reports PRO_PodEntered itself; the clock still moves a player on if it never does.
	const AQRCharacter* Character = PlayerCharacter();
	const AActor* Cradle = StandInCradle.Get();
	const float LastCall = QRPrologueRules::FPostReminders::At(QRPrologueRules::FPostReminders::Count - 1);
	bool bEnter = StateSeconds >= LastCall + QRPrologueRules::PostAutoAdvanceSeconds;
	if (Cradle && Character)
	{
		const bool bNear = FVector::Dist2D(Cradle->GetActorLocation(), Character->GetActorLocation()) <= QRPrologueFlow::CradleReachCm;
		if (bNear != bCradlePromptUp)
		{
			bCradlePromptUp = bNear;
			if (bNear) Hub->ShowPrompt(LOCTEXT("PromptCradle", "{key:Interact} Climb into cradle 614"));
			else Hub->ClearPrompt();
		}
		bEnter = bEnter || (bNear && IsActionDown(FName(TEXT("Interact")), EKeys::F, EKeys::Gamepad_FaceButton_Left));
	}
	if (bEnter)
	{
		Hub->ClearPrompt();
		Hub->ReportBeat(FName(QRPrologue::Beat_PodEntered));
	}
}

// ── Pod and fall ─────────────────────────────────────────────────

void AQRPrologueDirector::StartSequence(EQRPrologueSequence Sequence, float FromSeconds, bool bWithPicture)
{
	RunningSequence = Sequence;
	SequenceLength = Sequence == EQRPrologueSequence::Pod ? QRPrologueRules::PodSeconds : QRPrologueRules::FallSeconds;
	SequenceSeconds = FromSeconds;
	bSequenceRunning = true;
	HoldSkip.Reset();
	const bool bToTheEnd = Sequence == EQRPrologueSequence::Fall && FromSeconds >= QRPrologueRules::BridgeStartSeconds;
	bPicture = bWithPicture && Stage && Stage->Begin(Sequence, FromSeconds, PlayerCharacter());
	if (bWithPicture && !bPicture)
	{
		if (Stage) Stage->End();
		UE_LOG(LogTemp, Warning, TEXT("[Prologue] nothing to show for sequence %d: it plays as sound and subtitles"), static_cast<int32>(Sequence));
	}

	SequenceBeats.Reset();
	if (BeatTable)
	{
		for (const TPair<FName, uint8*>& Pair : BeatTable->GetRowMap())
		{
			const FQRPrologueBeatRow* Row = reinterpret_cast<const FQRPrologueBeatRow*>(Pair.Value);
			if (Row->Sequence == Sequence) SequenceBeats.Add({ Pair.Key, *Row });
		}
		SequenceBeats.StableSort([](const FBeat& A, const FBeat& B) { return A.Row.Time < B.Row.Time; });
	}
	const TArray<FBeat>& Rows = SequenceBeats;
	BeatCursor = QRPrologueRules::FTimelineCursor();
	BeatCursor.JumpTo([&Rows](std::size_t Index) { return Rows[static_cast<int32>(Index)].Row.Time; },
		static_cast<std::size_t>(Rows.Num()), FromSeconds);

	if (bPicture && Sequence == EQRPrologueSequence::Pod)
	{
		// The eyes close on the bay and open in the cradle.
		FadeTo(1.f, 0.f);
		FadeTo(0.f, 0.7f);
	}
	else if (Sequence == EQRPrologueSequence::Fall && (!bPicture || bToTheEnd))
	{
		// Nothing to look at: the fall plays as sound and words over black.
		FadeTo(1.f, bToTheEnd ? 0.2f : 0.6f);
	}
}

void AQRPrologueDirector::RunBeat(FName BeatId, const FQRPrologueBeatRow& Row)
{
	switch (Row.Action)
	{
	case EQRBeatAction::PlayCue:
		Hub->PlayCue(FName(*Row.Param), FindTagged(Row.Target));
		break;
	case EQRBeatAction::StopBus:
	{
		FString CueName;
		EQRCueBus Bus = EQRCueBus::SFX;
		if (Row.Param.Split(TEXT("Cue:"), nullptr, &CueName)) Hub->StopCue(FName(*CueName), Row.A);
		else if (QRPrologueFlow::EnumFromName(Row.Param, Bus)) Hub->StopBus(Bus, Row.A);
		break;
	}
	case EQRBeatAction::LowPass:
	{
		EQRCueBus Bus = EQRCueBus::SFX;
		if (QRPrologueFlow::EnumFromName(Row.Param, Bus)) Hub->SetBusLowPass(Bus, Row.A);
		break;
	}
	case EQRBeatAction::SetLights:
	{
		EQRShipLightState NewLights = EQRShipLightState::Normal;
		if (QRPrologueFlow::EnumFromName(Row.Param, NewLights)) Hub->SetShipLights(NewLights);
		break;
	}
	case EQRBeatAction::Fade:
		// A fall with nothing to show is already black and stays black.
		if (bPicture || RunningSequence != EQRPrologueSequence::Fall) FadeTo(Row.A, Row.B);
		break;
	case EQRBeatAction::ClockText:
		if (Row.Target.IsNone()) Hub->SetClockText(Row.Param);
		else Hub->SetTaggedText(Row.Target, Row.Param);
		break;
	case EQRBeatAction::Mark:
		Hub->ReportBeat(BeatId);
		break;
	default:
		break;
	}
	// Lens, window, wreckage, sky, and the marks the cradle moves on.
	if (bPicture && bSequenceRunning && Stage) Stage->Beat(BeatId, Row);
}

void AQRPrologueDirector::TickSequence(float DeltaSeconds)
{
	if (!bSequenceRunning) return;
	SequenceSeconds += DeltaSeconds;

	const TArray<FBeat>& Rows = SequenceBeats;
	std::size_t First = 0, End = 0;
	BeatCursor.Advance([&Rows](std::size_t Index) { return Rows[static_cast<int32>(Index)].Row.Time; },
		static_cast<std::size_t>(Rows.Num()), SequenceSeconds, First, End);
	for (std::size_t Index = First; Index < End; ++Index)
	{
		// A copy: a beat can end the sequence, which empties the list.
		const FBeat Beat = SequenceBeats[static_cast<int32>(Index)];
		RunBeat(Beat.Id, Beat.Row);
		if (!bSequenceRunning) return;
	}
	if (bPicture && Stage) Stage->Advance(SequenceSeconds, DeltaSeconds);

	if (SequenceSeconds >= SequenceLength)
	{
		FinishSequence();
		return;
	}

	// Hold Jump to skip. Not offered in the last seven seconds: that is where a skip leads.
	if (Hub->GetState() == EQRPrologueState::Handoff || (RunningSequence == EQRPrologueSequence::Fall && SequenceSeconds >= QRPrologueRules::BridgeStartSeconds))
	{
		Hub->HideSkipPrompt();
		return;
	}
	const bool bHeld = IsActionDown(FName(TEXT("Jump")), EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom);
	const bool bFired = HoldSkip.Tick(DeltaSeconds, bHeld, false, SequenceSeconds);
	if (HoldSkip.bHintShown && !HoldSkip.bFired)
	{
		Hub->ShowSkipPrompt(LOCTEXT("HoldSkip", "Hold {key:Jump} to skip"), HoldSkip.Fraction());
	}
	if (bFired)
	{
		Hub->HideSkipPrompt();
		Hub->RequestSkip(EQRPrologueSkip::Cinematic);
	}
}

void AQRPrologueDirector::FinishSequence()
{
	if (!bSequenceRunning) return;
	bSequenceRunning = false;
	Hub->HideSkipPrompt();
	Hub->ReportSequenceFinished(RunningSequence);
}

void AQRPrologueDirector::HandleSequenceFinished(EQRPrologueSequence Sequence)
{
	if (!Hub) return;
	bSequenceRunning = false;
	Hub->HideSkipPrompt();
	const EQRPrologueState Current = Hub->GetState();
	if (Sequence == EQRPrologueSequence::Pod && Current == EQRPrologueState::PodSequence)
	{
		EnterState(EQRPrologueState::FallCinematic);
	}
	else if (Sequence == EQRPrologueSequence::Fall && Current == EQRPrologueState::FallCinematic)
	{
		bHandoffBridge = false;   // the fall has just played its own ending
		EnterState(EQRPrologueState::Handoff);
	}
	else if (Sequence == EQRPrologueSequence::Fall && Current == EQRPrologueState::Handoff)
	{
		Travel();
	}
}

// ── Skips ────────────────────────────────────────────────────────

void AQRPrologueDirector::HandleSkip(EQRPrologueSkip What)
{
	if (!Hub) return;
	const QRPrologueRules::ESkipResult Result = QRPrologueRules::ResolveSkip(
		static_cast<QRPrologueRules::EState>(Hub->GetState()), static_cast<QRPrologueRules::ESkip>(What),
		!Hub->GetSkipOfferStation().IsNone());

	switch (Result)
	{
	case QRPrologueRules::ESkipResult::PassStation:
	{
		const FName Station = Hub->GetSkipOfferStation();
		Hub->PlayCue(FName(TEXT("REY_SKIP")));
		Hub->ReportStation(Station, EQRStationEvent::Skipped);
		break;
	}
	case QRPrologueRules::ESkipResult::PassAllStations:
		PassAllStations();
		break;
	case QRPrologueRules::ESkipResult::JumpToBridge:
		// From the cradle: straight to the fall's last shot.
		if (Hub->GetState() == EQRPrologueState::FallCinematic && SequenceSeconds >= QRPrologueRules::BridgeStartSeconds) break;
		Hub->StopAllCues(0.2f);
		bSkipToBridge = true;
		if (Hub->GetState() == EQRPrologueState::PodSequence)
		{
			bSequenceRunning = false;
			EnterState(EQRPrologueState::FallCinematic);
		}
		else
		{
			StartSequence(EQRPrologueSequence::Fall, QRPrologueRules::BridgeStartSeconds, true);
		}
		break;
	case QRPrologueRules::ESkipResult::BridgeThenHandoff:
		BeginHandoff(true);
		break;
	default:
		break;
	}
}

// ── Handoff ──────────────────────────────────────────────────────

void AQRPrologueDirector::BeginHandoff(bool bWithBridge)
{
	if (bTravelStarted) return;
	if (!Hub)
	{
		OpenSurfaceDirectly();
		return;
	}
	if (Hub->GetState() >= EQRPrologueState::Handoff) return;
	bHandoffBridge = bWithBridge;
	EnterState(EQRPrologueState::Handoff);
	// A refused state change must not leave the player on the ship.
	if (Hub->GetState() != EQRPrologueState::Handoff) Travel();
}

void AQRPrologueDirector::TickHandoff(float DeltaSeconds)
{
	if (bSequenceRunning)
	{
		TickSequence(DeltaSeconds);
		return;
	}
	if (!bTravelStarted)
	{
		Travel();
		// Still waiting for the loading screen to finish the trip here: not for ever.
		if (!bTravelStarted)
		{
			TravelSeconds += DeltaSeconds;
			if (TravelSeconds >= QRPrologueFlow::TravelRetrySeconds) OpenSurfaceDirectly();
		}
		return;
	}
	// Still here long after asking to leave: ask the engine directly, once.
	TravelSeconds += DeltaSeconds;
	if (TravelSeconds >= QRPrologueFlow::TravelRetrySeconds)
	{
		TravelSeconds = -1.0e9f;
		UQRLoadingScreenSubsystem* Loading = UQRLoadingScreenSubsystem::Get(this);
		if (!Loading || !Loading->IsTravelInProgress()) OpenSurfaceDirectly();
	}
}

void AQRPrologueDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Eyes, body and HUD go back to the player on every way out; until then the picture stays under the fade.
	if (IsValid(Stage)) Stage->End();
	Super::EndPlay(EndPlayReason);
}

void AQRPrologueDirector::Travel()
{
	if (bTravelStarted) return;
	// Asked for while this map is still arriving (missing tables, a Jump option): the
	// loading screen refuses a second trip until the first has landed. TickHandoff asks again.
	UQRLoadingScreenSubsystem* Arriving = UQRLoadingScreenSubsystem::Get(this);
	if (Arriving && Arriving->IsTravelInProgress()) return;
	bTravelStarted = true;
	bSequenceRunning = false;
	TravelSeconds = 0.f;

	const AQRPrologueGameMode* Mode = GetWorld() ? Cast<AQRPrologueGameMode>(GetWorld()->GetAuthGameMode()) : nullptr;
	const FString Map = Mode && !Mode->GetSurfaceMap().IsEmpty() ? Mode->GetSurfaceMap() : FString(QRPrologue::DefaultSurfaceMap);
	const bool bShipPlayed = QRPrologueRules::CarriesPrologueFlag(static_cast<QRPrologueRules::EState>(Furthest));
	const bool bCreative = Mode && Mode->WantsCreative();
	const FString Options(UTF8_TO_TCHAR(QRPrologueRules::HandoffOptions(bCreative, bShipPlayed, Mode && Mode->WantsListenServer()).c_str())
		+ (Mode ? Mode->DifficultyOption() : FString()));

	if (!bNothingToShow) FQRPrologueSettings::SetBool(TEXT("PrologueSeen"), true);
	if (Hub)
	{
		Hub->StopAllCues(0.3f);
		Hub->SetState(EQRPrologueState::Done);
	}
	UE_LOG(LogTemp, Log, TEXT("[Prologue] hand-off to %s?%s"), *Map, *Options);

	if (UQRLoadingScreenSubsystem* Loading = UQRLoadingScreenSubsystem::Get(this))
	{
		TWeakObjectPtr<AQRPrologueDirector> WeakThis(this);
		Loading->TravelToMap(Map, Options, bCreative ? EQRLoadReason::NewCreative : EQRLoadReason::NewSurvival,
			FSimpleDelegate::CreateLambda([WeakThis]() { if (WeakThis.IsValid()) WeakThis->OpenSurfaceDirectly(); }));
		return;
	}
	UGameplayStatics::OpenLevel(this, FName(*Map), true, Options);
}

void AQRPrologueDirector::OpenSurfaceDirectly()
{
	bTravelStarted = true;
	const AQRPrologueGameMode* Mode = GetWorld() ? Cast<AQRPrologueGameMode>(GetWorld()->GetAuthGameMode()) : nullptr;
	const FString Map = Mode && !Mode->GetSurfaceMap().IsEmpty() ? Mode->GetSurfaceMap() : FString(QRPrologue::DefaultSurfaceMap);
	const bool bShipPlayed = QRPrologueRules::CarriesPrologueFlag(static_cast<QRPrologueRules::EState>(Furthest));
	const FString Options(UTF8_TO_TCHAR(QRPrologueRules::HandoffOptions(Mode && Mode->WantsCreative(), bShipPlayed, Mode && Mode->WantsListenServer()).c_str())
		+ (Mode ? Mode->DifficultyOption() : FString()));
	UGameplayStatics::OpenLevel(this, FName(*Map), true, Options);
}

#undef LOCTEXT_NAMESPACE
