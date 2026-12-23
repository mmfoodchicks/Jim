#include "Prologue/QRPrologueNPC.h"
#include "Prologue/QRAssessmentRules.h"
#include "Prologue/QRAssessmentStation.h"
#include "Prologue/QRPrologueRules.h"
#include "Prologue/QRPrologueSubsystem.h"
#include "QRPrologueData.h"
#include "QRCharacter.h"
#include "QRCivilianReactionComponent.h"
#include "QRDialogueComponent.h"
#include "QRNPCBrainComponent.h"
#include "QRSurvivalComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Crc.h"

#define LOCTEXT_NAMESPACE "QRPrologueNPC"

namespace QRPrologueNpc
{
	static const FString SayPrefix(TEXT("PRO_Say_"));
	static const FName Umeh(TEXT("CRW_UMEH"));
	static const FName Matos(TEXT("CRW_MATOS"));
	static const FName Docherty(TEXT("CRW_DOCHERTY"));
	// Said by nobody within this time, the opening lines start by themselves.
	static constexpr float OpenAfterSeconds = 1.f;
	// From a cradle's middle to where someone can stand at its foot: every
	// cradle of the bay faces the Long Window, which is +Y.
	static constexpr double CradleFootCm = 145.0;
}

AQRPrologueNPC::AQRPrologueNPC()
{
	PrimaryActorTick.bCanEverTick = true;
	SetCanBeDamaged(false);
	// Guns and fists take health from this component and never ask the actor.
	Survival->MaxHealth = 1.0e6f;
	Survival->Health = 1.0e6f;
	Survival->HealthRegenPerSecond = 1.0e5f;
}

const FQRPassengerRow* AQRPrologueNPC::Row() const
{
	return Passengers ? Passengers->FindRow<FQRPassengerRow>(PassengerId, TEXT("PrologueNPC"), false) : nullptr;
}

void AQRPrologueNPC::BeginPlay()
{
	// The looks are chosen in the parent's BeginPlay and need the row.
	Passengers = QRPrologueData::LoadTable(QRPrologue::DT_Passengers);
	Lines = QRPrologueData::LoadTable(QRPrologue::DT_Dialogue);
	const FQRPassengerRow* Who = Row();
	if (Who)
	{
		DisplayName = Who->DisplayName;
		SpokenName = Who->DisplayName.ToString();
		const FQRDialogueNodeRow* First = Lines ? Lines->FindRow<FQRDialogueNodeRow>(Who->StartNodeId, TEXT("PrologueNPC"), false) : nullptr;
		if (First && First->Lines.Num() > 0) SpokenName = First->Lines[0].Speaker.ToString();
		if (Who->Scale > 0.1f && !FMath::IsNearlyEqual(Who->Scale, 1.f))
		{
			// Smaller about the feet, not about the middle.
			const double Full = CapsuleComp->GetScaledCapsuleHalfHeight();
			SetActorScale3D(FVector(Who->Scale));
			AddActorWorldOffset(FVector(0.0, 0.0, CapsuleComp->GetScaledCapsuleHalfHeight() - Full));
		}
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[Prologue] no passenger '%s' (run qr_seed_prologue)"), *PassengerId.ToString());
	}
	Super::BeginPlay();

	// They stand where they were put, and a shot on the range frightens nobody.
	Brain->SetComponentTickEnabled(false);
	Reaction->SetComponentTickEnabled(false);
	HomeYaw = GetActorRotation().Yaw;
	// Seen only while the photoreal kit is not there: overalls by trade.
	if (Who) ApplyHostileTint(Who->Tint);

	Hub = UQRPrologueSubsystem::Get(this);
	if (!Hub) return;
	Hub->OnStateChanged.AddDynamic(this, &AQRPrologueNPC::HandleState);
	Hub->OnBeat.AddDynamic(this, &AQRPrologueNPC::HandleBeat);
	if (Hub->GetState() != EQRPrologueState::None) HandleState(EQRPrologueState::None, Hub->GetState());
}

void AQRPrologueNPC::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Hub)
	{
		Hub->OnStateChanged.RemoveDynamic(this, &AQRPrologueNPC::HandleState);
		Hub->OnBeat.RemoveDynamic(this, &AQRPrologueNPC::HandleBeat);
	}
	Super::EndPlay(Reason);
}

// ── Looks ────────────────────────────────────────────────────────

FQRNPCAppearance AQRPrologueNPC::MakeDefaultAppearance() const
{
	FQRNPCAppearance Look = Super::MakeDefaultAppearance();
	Look.Seed = FMath::Max(1, static_cast<int32>(FCrc::StrCrc32(*PassengerId.ToString()) & 0x7fffffff));
	const FQRPassengerRow* Who = Row();
	if (Who && Who->Mesh.ToString().Contains(TEXT("Quinn"))) Look.BodyType = EQRBodyType::Feminine;
	return Look;
}

EQRNPCUniform AQRPrologueNPC::ComputeUniform() const
{
	if (PassengerId == QRPrologueNpc::Umeh)     return EQRNPCUniform::Medic;
	if (PassengerId == QRPrologueNpc::Matos)    return EQRNPCUniform::Guard;
	if (PassengerId == QRPrologueNpc::Docherty) return EQRNPCUniform::Worker;
	return EQRNPCUniform::Civilian;
}

// ── Talk ─────────────────────────────────────────────────────────

void AQRPrologueNPC::Say(FName NodeId, int32 FromLine, bool bForTheScene)
{
	if (NodeId.IsNone() || !Lines || !Lines->FindRow<FQRDialogueNodeRow>(NodeId, TEXT("PrologueNPC"), false)) return;
	// One voice at a time.
	for (TActorIterator<AQRPrologueNPC> It(GetWorld()); It; ++It) if (*It != this) It->Hush();
	Node = FirstNodeOfTalk = NodeId;
	LineIndex = FMath::Max(0, FromLine);
	LineLeft = 0.f;
	bScene = bForTheScene;
	OpensIn = -1.f;
	BrokenOffAt = NAME_None;
	NextLine();
}

void AQRPrologueNPC::NextLine()
{
	const FQRDialogueNodeRow* Said = Lines ? Lines->FindRow<FQRDialogueNodeRow>(Node, TEXT("PrologueNPC"), false) : nullptr;
	const FName Finished = Node;
	if (Said && Said->Lines.IsValidIndex(LineIndex))
	{
		const FQRDialogueLine& Line = Said->Lines[LineIndex];
		const FName LineId(*FString::Printf(TEXT("%s_L%d"), *Node.ToString(), LineIndex + 1));
		++LineIndex;
		// A recorded take, when there is one, sets the pace; otherwise reading speed does.
		float Seconds = Hub->HasCue(LineId) ? Hub->PlayCue(LineId, this) : 0.f;
		if (Seconds <= 0.f)
		{
			Seconds = QRPrologueRules::CueSeconds(0.f, 0.f, Line.Text.ToString().Len());
			Hub->ShowSubtitle(FName(*Line.Speaker.ToString()), Line.Text, QRPrologueRules::SubtitleSeconds(Seconds));
		}
		LineLeft = Seconds + QRAssessment::PauseAfterLine;
		Hub->ReportBeat(LineId);
		return;
	}
	// Past the last line. Move on before reporting: the report may start the next scene.
	const FQRPassengerRow* Who = Row();
	if (Who && Finished == Who->StartNodeId) bSaidFirst = true;
	Node = Said ? Said->NextNodeId : NAME_None;
	LineIndex = 0;
	LineLeft = 0.f;
	Hub->ReportBeat(FName(*(Finished.ToString() + TEXT("_End"))));
}

void AQRPrologueNPC::Hush()
{
	// Lines the director is waiting for are said to the end.
	if (Node.IsNone() || bScene) return;
	const FQRPassengerRow* Who = Row();
	if (Who && FirstNodeOfTalk == Who->StartNodeId)
	{
		BrokenOffAt = Node;
		BrokenOffLine = QRAssessment::ResumeLine(LineIndex, LineLeft);
		bSaidFirst = false;
	}
	Node = NAME_None;
}

void AQRPrologueNPC::HoldStill(bool bHold)
{
	bHeld = bHold;
	if (!bHold) return;
	bScene = false;
	Hush();
	bToCradle = bToHide = false;
}

bool AQRPrologueNPC::CanInteract_Implementation(AQRCharacter* By) const
{
	return By && Hub && Lines && Row() && !bHeld && !bScene && !IsHidden() && Hub->GetState() != EQRPrologueState::MedBayWake;
}

FText AQRPrologueNPC::GetInteractPrompt_Implementation(AQRCharacter* By) const
{
	if (!CanInteract_Implementation(By)) return FText::GetEmpty();
	if (IsTalking()) return LOCTEXT("Next", "Hear the next line");
	if (PassengerId == QRPrologueNpc::Matos && AQRAssessmentStation::WaitsForSignOff(GetWorld()))
	{
		return LOCTEXT("SignOff", "Sign off with Matos");
	}
	return FText::Format(LOCTEXT("Talk", "Talk to {0}"), FText::FromString(SpokenName));
}

void AQRPrologueNPC::Interact_Implementation(AQRCharacter* By)
{
	const FQRPassengerRow* Who = Row();
	if (!Who || !CanInteract_Implementation(By)) return;
	if (IsTalking())
	{
		LineLeft = 0.f;
		return;
	}
	// The signature is the station's business, and her answer comes over the speakers.
	if (PassengerId == QRPrologueNpc::Matos && AQRAssessmentStation::WaitsForSignOff(GetWorld())) return;
	if (!BrokenOffAt.IsNone())
	{
		const FName First = Who->StartNodeId;
		Say(BrokenOffAt, BrokenOffLine, false);
		FirstNodeOfTalk = First;
		return;
	}
	const bool bOver = static_cast<uint8>(Hub->GetState()) >= static_cast<uint8>(EQRPrologueState::PostAssessment);
	switch (QRAssessment::WhichTalk(bOver, !Who->PostNodeId.IsNone(), bSaidFirst))
	{
	case QRAssessment::ETalk::First: Say(Who->StartNodeId, 0, false); break;
	case QRAssessment::ETalk::Again: Say(Who->RepeatNodeId, 0, false); break;
	case QRAssessment::ETalk::After: Say(Who->PostNodeId, 0, false); break;
	}
}

// ── What the ship asks of them ───────────────────────────────────

void AQRPrologueNPC::HandleBeat(FName BeatId)
{
	const FString Beat = BeatId.ToString();
	if (!Beat.StartsWith(QRPrologueNpc::SayPrefix) || !Lines || bHeld) return;
	const FName Wanted(*Beat.RightChop(QRPrologueNpc::SayPrefix.Len()));
	const FQRDialogueNodeRow* Asked = Lines->FindRow<FQRDialogueNodeRow>(Wanted, TEXT("PrologueNPC"), false);
	if (!Asked || Asked->Lines.Num() == 0 || Asked->Lines[0].Speaker.ToString() != SpokenName) return;
	Say(Wanted, 0, true);
}

void AQRPrologueNPC::HandleState(EQRPrologueState OldState, EQRPrologueState NewState)
{
	const FQRPassengerRow* Who = Row();
	if (!Who) return;
	const auto Reached = [NewState](EQRPrologueState Which) { return static_cast<uint8>(NewState) >= static_cast<uint8>(Which); };

	// Lines of a scene that is over are not finished in the next one.
	if (bScene || Reached(EQRPrologueState::PostAssessment))
	{
		bScene = false;
		Node = NAME_None;
		BrokenOffAt = NAME_None;
	}
	if (Who->AutoTalkOnState != EQRPrologueState::None)
	{
		if (NewState == Who->AutoTalkOnState) OpensIn = QRPrologueNpc::OpenAfterSeconds;
		else if (Reached(Who->AutoTalkOnState)) { OpensIn = -1.f; bSaidFirst = true; }
	}
	if (NewState == EQRPrologueState::PostAssessment)
	{
		bToHide = Who->bHideOnPost;
		bToCradle = PassengerId == QRPrologueNpc::Umeh;
	}
	else if (NewState == EQRPrologueState::PodSequence)
	{
		// Lights out: everybody with a cradle lies in it, lid shut. Umeh is the
		// last one up and belongs to the scene.
		if (Who->bHideOnPost || (!Who->CradleId.IsNone() && PassengerId != QRPrologueNpc::Umeh))
		{
			SetActorHiddenInGame(true);
			SetActorEnableCollision(false);
			bToHide = false;
		}
		FVector Feet;
		if (bToCradle && FindCradleSpot(Feet)) StandAt(Feet, 90.f);
		bToCradle = false;
	}
}

bool AQRPrologueNPC::IsSeen(const FVector& Point) const
{
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Player) return false;
	FVector Eye;
	FRotator Look;
	Player->GetPlayerViewPoint(Eye, Look);
	const FVector To = Point - Eye;
	if (To.SizeSquared() < FMath::Square(300.0)) return true;
	if (FVector::DotProduct(To.GetSafeNormal(), Look.Vector()) < 0.45) return false;   // a little past the edge of the picture
	FHitResult Wall;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRPrologueNpcSeen), false, this);
	Query.AddIgnoredActor(Player->GetPawn());
	return !GetWorld()->LineTraceSingleByChannel(Wall, Eye, Point, ECC_Visibility, Query);
}

bool AQRPrologueNPC::FindCradleSpot(FVector& OutFeet) const
{
	const FQRPassengerRow* Who = Row();
	if (!Who || Who->CradleId.IsNone()) return false;
	TArray<AActor*> Found;
	UGameplayStatics::GetAllActorsWithTag(this, FName(*(TEXT("PRO_Cradle_") + Who->CradleId.ToString())), Found);
	if (Found.Num() == 0) return false;
	const FVector At = Found[0]->GetActorLocation() + FVector(0.0, QRPrologueNpc::CradleFootCm, 0.0);
	FHitResult Floor;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRPrologueNpcFloor), false, this);
	Query.AddIgnoredActor(Found[0]);
	if (!GetWorld()->LineTraceSingleByChannel(Floor, At + FVector(0.0, 0.0, 120.0), At - FVector(0.0, 0.0, 200.0), ECC_Visibility, Query)) return false;
	OutFeet = Floor.ImpactPoint;
	return true;
}

void AQRPrologueNPC::StandAt(const FVector& Feet, float Yaw)
{
	SetActorLocationAndRotation(Feet + FVector(0.0, 0.0, CapsuleComp->GetScaledCapsuleHalfHeight()), FRotator(0.f, Yaw, 0.f),
		false, nullptr, ETeleportType::TeleportPhysics);
	HomeYaw = Yaw;
}

void AQRPrologueNPC::TickPlace(float DeltaSeconds)
{
	if (bToHide && !IsSeen(GetActorLocation()))
	{
		bToHide = false;
		Hush();
		SetActorHiddenInGame(true);
		SetActorEnableCollision(false);
	}
	if (bToCradle && !IsTalking() && !IsSeen(GetActorLocation()))
	{
		FVector Feet;
		if (!FindCradleSpot(Feet)) bToCradle = false;   // no cradle in this map: she stays where she is
		else if (!IsSeen(Feet + FVector(0.0, 0.0, 120.0)))
		{
			bToCradle = false;
			StandAt(Feet, 90.f);
		}
	}

	// They turn to whoever they talk to, or who comes up to them, and back to their work after.
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const APawn* Near = Player ? Player->GetPawn() : nullptr;
	float WantYaw = HomeYaw;
	if (Near)
	{
		const FVector To = Near->GetActorLocation() - GetActorLocation();
		if (IsTalking() || To.SizeSquared2D() < FMath::Square(QRAssessment::NoticeRangeCm)) WantYaw = To.Rotation().Yaw;
	}
	const FRotator Now = GetActorRotation();
	const FRotator Want(0.f, WantYaw, 0.f);
	if (!Now.Equals(Want, 0.5f)) SetActorRotation(FMath::RInterpTo(Now, Want, DeltaSeconds, 6.f));
}

void AQRPrologueNPC::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Hub || bHeld || IsHidden()) return;

	if (OpensIn >= 0.f)
	{
		OpensIn -= DeltaSeconds;
		const FQRPassengerRow* Who = Row();
		if (OpensIn < 0.f && Who && !IsTalking()) Say(Who->StartNodeId, 0, true);
	}
	if (IsTalking())
	{
		const APlayerController* Player = GetWorld()->GetFirstPlayerController();
		const APawn* Listener = Player ? Player->GetPawn() : nullptr;
		if (!bScene && Listener && FVector::Dist(Listener->GetActorLocation(), GetActorLocation()) > QRAssessment::TalkRangeCm)
		{
			Hush();
		}
		else
		{
			LineLeft -= DeltaSeconds;
			if (LineLeft <= 0.f) NextLine();
			if (Node.IsNone()) bScene = false;
		}
	}
	TickPlace(DeltaSeconds);
}

#undef LOCTEXT_NAMESPACE
