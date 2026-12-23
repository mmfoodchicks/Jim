#include "Prologue/QRAssessmentStation.h"
#include "Prologue/QRAssessmentTarget.h"
#include "Prologue/QRIssueLocker.h"
#include "Prologue/QRPrologueNPC.h"
#include "Prologue/QRPrologueSubsystem.h"
#include "QRCharacter.h"
#include "QRCodexSubsystem.h"
#include "QRCodexWidget.h"
#include "QRFPViewComponent.h"
#include "QRInventoryComponent.h"
#include "QRInventoryGridWidget.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRPauseMenuWidget.h"
#include "QRPrologueData.h"
#include "QRSurvivalComponent.h"
#include "QRUISound.h"
#include "QRVaultComponent.h"
#include "QRWeaponComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

#define LOCTEXT_NAMESPACE "QRAssessmentStation"

namespace QRStation
{
	static const FName Rounds(TEXT("AMO_PISTOL"));
	static const FName Pistol(TEXT("WPN_SERVICE_PISTOL"));
	static const FName Canteen(TEXT("EQP_CANTEEN"));
	static const FName Matos(TEXT("CRW_MATOS"));
	static const FName Restocked(TEXT("REY_S10_RESUP"));
	static const FLinearColor Waiting(0.9f, 0.32f, 0.04f), Passed(0.05f, 0.8f, 0.2f);

	static UBoxComponent* Place(AActor* Host, const TCHAR* Name)
	{
		UBoxComponent* Box = Host->CreateDefaultSubobject<UBoxComponent>(Name);
		Box->SetupAttachment(Host->GetRootComponent());
		Box->InitBoxExtent(FVector::ZeroVector);
		Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Box->SetCanEverAffectNavigation(false);
		return Box;
	}

	static UQRItemInstance* Carried(const UQRInventoryComponent& Pack, FName ItemId)
	{
		if (Pack.HandSlot && Pack.HandSlot->Definition && Pack.HandSlot->Definition->ItemId == ItemId) return Pack.HandSlot.Get();
		for (const TObjectPtr<UQRItemInstance>& Item : Pack.Items)
		{
			if (Item && Item->Definition && Item->Definition->ItemId == ItemId) return Item.Get();
		}
		return nullptr;
	}
}

AQRAssessmentStation::AQRAssessmentStation()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	ZoneBox   = QRStation::Place(this, TEXT("ZoneBox"));
	StartBox  = QRStation::Place(this, TEXT("StartBox"));
	FinishBox = QRStation::Place(this, TEXT("FinishBox"));
	FailBox   = QRStation::Place(this, TEXT("FailBox"));
	CoverBox  = QRStation::Place(this, TEXT("CoverBox"));
}

const FQRAssessmentStationRow* AQRAssessmentStation::Row() const
{
	return Table ? Table->FindRow<FQRAssessmentStationRow>(StationId, TEXT("PrologueStation"), false) : nullptr;
}

AQRCharacter* AQRAssessmentStation::Player() const
{
	return Cast<AQRCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
}

bool AQRAssessmentStation::Holds(const UBoxComponent* Box, const FVector& Point)
{
	if (!Box) return false;
	const FVector Reach = Box->GetScaledBoxExtent();
	if (Reach.X < 1.0 || Reach.Y < 1.0) return false;   // the map gave this station none
	const FVector Local = Box->GetComponentQuat().UnrotateVector(Point - Box->GetComponentLocation());
	return FMath::Abs(Local.X) <= Reach.X && FMath::Abs(Local.Y) <= Reach.Y && FMath::Abs(Local.Z) <= Reach.Z;
}

void AQRAssessmentStation::BeginPlay()
{
	Super::BeginPlay();
	Hub = UQRPrologueSubsystem::Get(this);
	Table = QRPrologueData::LoadTable(QRPrologue::DT_Assessment);
	const FQRAssessmentStationRow* Mine = Row();
	if (!Hub || !Mine)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Prologue] station '%s' has no row (run qr_seed_prologue)"), *StationId.ToString());
		SetActorTickEnabled(false);
		return;
	}

	TArray<FName> Ids = Table->GetRowNames();
	Ids.Sort([this](const FName& A, const FName& B)
	{
		const auto Order = [this](const FName& Id) { return Table->FindRow<FQRAssessmentStationRow>(Id, TEXT("PrologueStation"), false)->Order; };
		return Order(A) < Order(B);
	});
	for (const FName& Id : Ids)
	{
		if (!Plan.Add(Table->FindRow<FQRAssessmentStationRow>(Id, TEXT("PrologueStation"), false)->bStrictOrder)) break;
		PlanIds.Add(Id);
	}
	Hub->OnStationEvent.AddDynamic(this, &AQRAssessmentStation::HandleStation);
	// The pause menu stops the clock, and one station has to see it open.
	SetTickableWhenPaused(Mine->Check == EQRAssessmentCheck::OpenPause);

	const TCHAR* MarkName = Mine->Check == EQRAssessmentCheck::Baseline ? TEXT("Lamp")
		: Mine->Check == EQRAssessmentCheck::LeanRead ? TEXT("Placard") : nullptr;
	for (int32 Index = 1; MarkName && Index <= 3; ++Index)
	{
		TArray<AActor*> Found;
		UGameplayStatics::GetAllActorsWithTag(this, FName(*FString::Printf(TEXT("PRO_%s_%s_%d"), *StationId.ToString(), MarkName, Index)), Found);
		if (Found.Num() > 0) Marks.Add(Found[0]);
	}
	if (Mine->Check == EQRAssessmentCheck::FiringLane)
	{
		for (TActorIterator<AQRAssessmentTarget> It(GetWorld()); It; ++It) It->OnTargetHit.AddUObject(this, &AQRAssessmentStation::HandleTarget);
	}
	if (Mine->Check == EQRAssessmentCheck::StrikePad)
	{
		for (TActorIterator<AQRStrikePad> It(GetWorld()); It; ++It) It->OnStruck.AddUObject(this, &AQRAssessmentStation::HandlePad);
	}
}

void AQRAssessmentStation::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Hub) Hub->OnStationEvent.RemoveDynamic(this, &AQRAssessmentStation::HandleStation);
	if (AQRCharacter* Who = Heard.Get())
	{
		Who->OnInteract.RemoveDynamic(this, &AQRAssessmentStation::HandleInteract);
		if (Who->Vault) Who->Vault->OnVaultStarted.RemoveDynamic(this, &AQRAssessmentStation::HandleVault);
		if (Who->Weapon) Who->Weapon->OnWeaponReloaded.RemoveDynamic(this, &AQRAssessmentStation::HandleReload);
	}
	Super::EndPlay(Reason);
}

// ── Order ────────────────────────────────────────────────────────

bool AQRAssessmentStation::IsOpen() const
{
	return Hub && Hub->GetState() == EQRPrologueState::ShipOpen && Plan.IsUnlocked(PlanIds.IndexOfByKey(StationId));
}

bool AQRAssessmentStation::WaitsForSignOff(const UWorld* World)
{
	for (TActorIterator<AQRAssessmentStation> It(World); It; ++It)
	{
		const FQRAssessmentStationRow* Its = It->Row();
		if (Its && Its->Check == EQRAssessmentCheck::SignOff) return !It->bDone && It->IsOpen();
	}
	return false;
}

const AQRAssessmentStation* AQRAssessmentStation::ForLocker(const AActor* Locker)
{
	for (TActorIterator<AQRAssessmentStation> It(Locker->GetWorld()); It; ++It)
	{
		const FQRAssessmentStationRow* Its = It->Row();
		if (!Its) continue;
		const bool bAsks = Its->Check == EQRAssessmentCheck::LockerIssue || Its->Check == EQRAssessmentCheck::FiringLane
			|| Its->Check == EQRAssessmentCheck::StrikePad;
		if (bAsks && Holds(It->ZoneBox, Locker->GetActorLocation())) return *It;
	}
	return nullptr;
}

bool AQRAssessmentStation::IsMyTurn()
{
	if (All.Num() == 0)
	{
		for (TActorIterator<AQRAssessmentStation> It(GetWorld()); It; ++It) if (It->Row()) All.Add(*It);
	}
	std::vector<QRAssessment::FTurn> Turns;
	int32 Mine = INDEX_NONE;
	for (int32 Index = 0; Index < All.Num(); ++Index)
	{
		const AQRAssessmentStation* Other = All[Index].Get();
		QRAssessment::FTurn Turn;
		if (const FQRAssessmentStationRow* Its = Other ? Other->Row() : nullptr)
		{
			Turn = { Its->Order, Other->bInside, Other->IsOpen(), Other->bDone };
		}
		Turns.push_back(Turn);
		if (Other == this) Mine = Index;
	}
	return QRAssessment::WhoseTurn(Turns) == Mine;
}

void AQRAssessmentStation::HandleStation(FName Which, EQRStationEvent Event)
{
	if (Event != EQRStationEvent::Passed && Event != EQRStationEvent::Skipped) return;
	Plan.Pass(PlanIds.IndexOfByKey(Which));
	if (Which != StationId || Event != EQRStationEvent::Skipped || bDone) return;
	if (bActive) StandDown();
	bDone = true;
}

// ── The station's own round ──────────────────────────────────────

void AQRAssessmentStation::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AQRCharacter* Who = Player();
	if (!Hub || !Who) return;
	if (Heard.Get() != Who)
	{
		Heard = Who;
		Who->OnInteract.AddUniqueDynamic(this, &AQRAssessmentStation::HandleInteract);
		if (Who->Vault) Who->Vault->OnVaultStarted.AddUniqueDynamic(this, &AQRAssessmentStation::HandleVault);
		if (Who->Weapon) Who->Weapon->OnWeaponReloaded.AddUniqueDynamic(this, &AQRAssessmentStation::HandleReload);
	}

	const bool bIn = Hub->GetState() == EQRPrologueState::ShipOpen && Holds(ZoneBox, Who->GetActorLocation());
	if (bIn != bInside)
	{
		bInside = bIn;
		if (!bIn && bActive) StandDown();
		Hub->ReportStation(StationId, bIn ? EQRStationEvent::Entered : EQRStationEvent::Exited);
	}
	if (bDone) return;
	Listen(*Who);
	if (!bIn || !IsOpen() || !IsMyTurn())
	{
		if (bActive) StandDown();
		return;
	}
	if (!bActive) Begin(*Who);
	if (Check(*Who, DeltaSeconds)) { Pass(); return; }
	if (!GetWorld()->IsPaused()) Help(DeltaSeconds);
}

void AQRAssessmentStation::Begin(AQRCharacter& Who)
{
	bActive = true;
	QuietFor = 0.f;
	const FQRAssessmentStationRow* Mine = Row();
	Prompt();
	if (Mine->Check == EQRAssessmentCheck::Baseline) ShineLamp(MarksDone, QRStation::Waiting, 8.f);
	if (Mine->Check == EQRAssessmentCheck::OpenCodex)
	{
		// Something to read, or the log is an empty page.
		if (UQRCodexSubsystem* Codex = GetWorld()->GetSubsystem<UQRCodexSubsystem>())
		{
			static const FName Lore(TEXT("Lore"));
			static const FName People(TEXT("People"));
			Codex->Record(FName(TEXT("CDX_LORE_MERIDIAN")), Lore, LOCTEXT("CodexMeridian", "UCAV Meridian's Threshold"), EQRCodexDiscoveryState::Known);
			Codex->Record(FName(TEXT("CDX_LORE_SRA")), Lore, LOCTEXT("CodexSra", "Standard Readiness Assessment"), EQRCodexDiscoveryState::Known);
			Codex->Record(FName(TEXT("CDX_LORE_SEMELE")), Lore, LOCTEXT("CodexSemele", "Semele"), EQRCodexDiscoveryState::Known);
			Codex->Record(FName(TEXT("CDX_PERSON_UMEH")), People, LOCTEXT("CodexUmeh", "Dr. Ngozi Umeh"), EQRCodexDiscoveryState::Known);
			Codex->Record(FName(TEXT("CDX_PERSON_MATOS")), People, LOCTEXT("CodexMatos", "SFC Ivelisse Matos"), EQRCodexDiscoveryState::Known);
		}
	}
}

// Walked off, or somebody else's turn. What was done stays done; a run or a jump begins again.
void AQRAssessmentStation::StandDown()
{
	bActive = false;
	bWasOpen = bVaulted = bEntered = false;
	Sprint = QRAssessment::FSprint();
	Gap = QRAssessment::FGap();
	Look = QRAssessment::FHold();
	Clock.WalkedOff();
	PromptBackIn = -1.f;
	Hub->ClearPrompt();
}

void AQRAssessmentStation::Prompt(const FString& Progress)
{
	const FQRAssessmentStationRow* Mine = Row();
	if (!Mine) return;
	const FString Keys = Mine->Prompt.ToString();
	Hub->ShowPrompt(Progress.IsEmpty() ? Mine->Prompt : FText::FromString(Keys + TEXT("\n") + Progress));
}

void AQRAssessmentStation::Pass()
{
	const FQRAssessmentStationRow* Mine = Row();
	bDone = true;
	bActive = false;
	Hub->ClearPrompt();
	// Faster than the briefing: she breaks off and says what she thinks of it.
	if (GetWorld()->GetTimeSeconds() < IntroEnds) Hub->StopBus(EQRCueBus::PA, 0.15f);
	if (!Mine->PassCue.IsNone()) Hub->PlayCue(Mine->PassCue);
	QRUISound::PlayConfirm(this);
	Hub->ReportStation(StationId, EQRStationEvent::Passed);
}

void AQRAssessmentStation::Help(float DeltaSeconds)
{
	const FQRAssessmentStationRow* Mine = Row();
	const double Now = GetWorld()->GetTimeSeconds();
	if (!bIntroSaid)
	{
		QuietFor = Hub->IsVoicePlaying() ? 0.f : QuietFor + DeltaSeconds;
		if (QuietFor >= QRAssessment::QuietBeforeIntro)
		{
			bIntroSaid = true;
			float Seconds = Mine->IntroCue.IsNone() ? 0.f : Hub->PlayCue(Mine->IntroCue);
			if (!Mine->IntroCue2.IsNone()) Seconds += Hub->PlayCue(Mine->IntroCue2);
			IntroEnds = float(Now) + Seconds;
		}
	}
	if (PromptBackIn >= 0.f && (PromptBackIn -= DeltaSeconds) < 0.f) Prompt();

	switch (Clock.Step(DeltaSeconds, Mine->HintAfterSeconds, Mine->SkipAfterSeconds))
	{
	case QRAssessment::EHelp::Hint:
		if (!Mine->HintCue.IsNone()) Hub->PlayCue(Mine->HintCue);
		Prompt();
		Hub->ReportStation(StationId, EQRStationEvent::Hinted);
		break;
	case QRAssessment::EHelp::Skip:
		// The director shows how to skip for eight seconds; the keys come back after that.
		PromptBackIn = 8.2f;
		Hub->ReportStation(StationId, EQRStationEvent::SkipOffered);
		break;
	default:
		break;
	}
}

// ── What counts ──────────────────────────────────────────────────

// Food and water count wherever they go down: some eat the ration on the way to the bench.
void AQRAssessmentStation::Listen(AQRCharacter& Who)
{
	const FQRAssessmentStationRow* Mine = Row();
	if (Mine->Check != EQRAssessmentCheck::EatDrink || !Who.Survival || !Who.Inventory) return;
	const float Hunger = Who.Survival->Hunger;
	int32 Food = 0;
	for (const auto& Item : Who.Inventory->Items)
		if (Item && Item->IsValid() && Item->Definition->Category == EQRItemCategory::Food) Food += Item->Quantity;
	// Somebody who is full already gains nothing from the ration, but it is gone.
	if (LastHunger >= 0.f && (Hunger > LastHunger + 1.f || (Hunger >= 95.f && Food < LastFood))) bAte = true;
	LastHunger = Hunger;
	LastFood = Food;
	const UQRItemInstance* Bottle = QRStation::Carried(*Who.Inventory, QRStation::Canteen);
	const int32 Water = Bottle ? Bottle->LiquidML : -1;
	if (Water >= 0 && LastWater > Water) bDrank = true;
	LastWater = Water;
}

bool AQRAssessmentStation::CheckScreen(bool bOpenNow)
{
	const bool bClosed = bWasOpen && !bOpenNow;
	bWasOpen = bOpenNow;
	return bClosed;
}

bool AQRAssessmentStation::Check(AQRCharacter& Who, float DeltaSeconds)
{
	const FQRAssessmentStationRow* Mine = Row();
	const FVector At = Who.GetActorLocation();
	const UCharacterMovementComponent* Legs = Who.GetCharacterMovement();
	const bool bOnGround = Legs && Legs->IsMovingOnGround();

	switch (Mine->Check)
	{
	case EQRAssessmentCheck::Baseline:
		return CheckLamps(Who, DeltaSeconds);

	case EQRAssessmentCheck::SprintTime:
		switch (Sprint.Step(Holds(StartBox, At), Holds(FinishBox, At), DeltaSeconds, Mine->ParamB))
		{
		case QRAssessment::ERun::Passed:
			return true;
		case QRAssessment::ERun::TooSlow:
			if (!Mine->FailCue.IsNone()) Hub->PlayCue(Mine->FailCue);
			Hub->ReportStation(StationId, EQRStationEvent::Failed);
			break;
		default:
			break;
		}
		return false;

	case EQRAssessmentCheck::JumpGap:
		switch (Gap.Step(Holds(StartBox, At), Holds(FinishBox, At),
			Holds(FailBox, At - FVector(0.0, 0.0, Who.GetSimpleCollisionHalfHeight() - 5.0)), bOnGround))
		{
		case QRAssessment::EJump::Passed:
			return true;
		case QRAssessment::EJump::FellIn:
			if (!Mine->FailCue.IsNone()) Hub->PlayCue(Mine->FailCue);
			Hub->ReportStation(StationId, EQRStationEvent::Failed);
			break;
		default:
			break;
		}
		return false;

	case EQRAssessmentCheck::Vault:
		return bVaulted && bOnGround && Holds(FinishBox, At);

	case EQRAssessmentCheck::CrouchDuct:
		if (Holds(StartBox, At)) bEntered = true;
		return bEntered && Holds(FinishBox, At);

	case EQRAssessmentCheck::LeanRead:
		return CheckPlacards(Who, DeltaSeconds);

	case EQRAssessmentCheck::LockerIssue:
		for (TActorIterator<AQRIssueLocker> It(GetWorld()); It; ++It)
		{
			if (It->WasServed() && ForLocker(*It) == this) return true;
		}
		return false;

	case EQRAssessmentCheck::OpenInventory:
		return CheckScreen(Who.InventoryGrid && Who.InventoryGrid->IsInViewport());

	case EQRAssessmentCheck::EatDrink:
		return bAte && bDrank;

	case EQRAssessmentCheck::FiringLane:
		return CheckRange(Who, DeltaSeconds);

	case EQRAssessmentCheck::StrikePad:
		return Blows >= FMath::Max(1, FMath::RoundToInt32(Mine->ParamA));

	case EQRAssessmentCheck::OpenCodex:
		return CheckScreen(Who.CodexWidget && Who.CodexWidget->IsInViewport());

	case EQRAssessmentCheck::OpenPause:
		return CheckScreen(Who.PauseMenu && Who.PauseMenu->IsInViewport());

	case EQRAssessmentCheck::SignOff:
		return bSigned;

	default:
		return false;
	}
}

// ── S01, the lights ──────────────────────────────────────────────

void AQRAssessmentStation::ShineLamp(int32 Index, const FLinearColor& Tone, float Strength)
{
	const AActor* Lamp = Marks.IsValidIndex(Index) ? Marks[Index].Get() : nullptr;
	UStaticMeshComponent* Glass = Lamp ? Lamp->FindComponentByClass<UStaticMeshComponent>() : nullptr;
	UMaterialInterface* Now = Glass ? Glass->GetMaterial(0) : nullptr;
	if (!Now) return;
	UMaterialInstanceDynamic* Dye = Cast<UMaterialInstanceDynamic>(Now);
	if (!Dye) Dye = Glass->CreateDynamicMaterialInstance(0);
	if (!Dye) return;
	// The project's master and the engine's plain material name their colour differently.
	Dye->SetVectorParameterValue(TEXT("BaseColor"), Tone);
	Dye->SetVectorParameterValue(TEXT("Color"), Tone);
	Dye->SetVectorParameterValue(TEXT("EmissiveColor"), Tone);
	Dye->SetScalarParameterValue(TEXT("EmissiveStrength"), Strength);
}

bool AQRAssessmentStation::CheckLamps(const AQRCharacter& Who, float DeltaSeconds)
{
	// Standing on the pad is all that is left when the map has no lamps.
	if (MarksDone >= Marks.Num()) return true;
	const FQRAssessmentStationRow* Mine = Row();
	const AActor* Lamp = Marks[MarksDone].Get();
	const APlayerController* Eyes = Cast<APlayerController>(Who.GetController());
	if (!Lamp || !Eyes) return false;
	FVector Eye;
	FRotator Facing;
	Eyes->GetPlayerViewPoint(Eye, Facing);
	const float Cosine = float(FVector::DotProduct(Facing.Vector(), (Lamp->GetComponentsBoundingBox(true).GetCenter() - Eye).GetSafeNormal()));
	if (!Look.Step(QRAssessment::LooksAt(Cosine, Mine->ParamA), DeltaSeconds, Mine->ParamB)) return false;
	Look = QRAssessment::FHold();
	ShineLamp(MarksDone, QRStation::Passed, 8.f);
	QRUISound::PlayClick(this);
	++MarksDone;
	if (MarksDone >= Marks.Num()) return true;
	ShineLamp(MarksDone, QRStation::Waiting, 8.f);
	return false;
}

// ── S06, the numbers round the corner ────────────────────────────

bool AQRAssessmentStation::CheckPlacards(const AQRCharacter& Who, float DeltaSeconds)
{
	const int32 Every = (1 << Marks.Num()) - 1;
	if (Marks.Num() == 0) UE_LOG(LogTemp, Warning, TEXT("[QRPrologue] station %s has no placards in this map and passes by itself. Build the ship map again."), *StationId.ToString());
	if (MarksDone == Every) return true;
	const FQRAssessmentStationRow* Mine = Row();
	const APlayerController* Eyes = Cast<APlayerController>(Who.GetController());
	const bool bLeaning = Who.FPView && FMath::Abs(Who.FPView->GetCurrentLean()) >= Mine->ParamA;
	int32 Reading = INDEX_NONE;
	if (Eyes && bLeaning && Holds(CoverBox, Who.GetActorLocation()))
	{
		FVector Eye;
		FRotator Facing;
		Eyes->GetPlayerViewPoint(Eye, Facing);
		float Best = -1.f;
		for (int32 Index = 0; Index < Marks.Num(); ++Index)
		{
			const AActor* Card = Marks[Index].Get();
			if (!Card || (MarksDone & (1 << Index))) continue;
			// The middle of the figure: the actor itself sits at its foot.
			const FVector Figure = Card->GetComponentsBoundingBox(true).GetCenter();
			const FVector Towards = (Figure - Eye).GetSafeNormal();
			const float Cosine = float(FVector::DotProduct(Facing.Vector(), Towards));
			if (Cosine <= Best || !QRAssessment::LooksAt(Cosine, QRAssessment::PlacardConeDegrees)) continue;
			FHitResult Wall;
			FCollisionQueryParams Query(SCENE_QUERY_STAT(QRPlacard), false, &Who);
			Query.AddIgnoredActor(Card);
			// A hand's breadth short of it: the board it hangs on is not in the way.
			if (GetWorld()->LineTraceSingleByChannel(Wall, Eye, Figure - Towards * 10.0, ECC_Visibility, Query)) continue;
			Best = Cosine;
			Reading = Index;
		}
	}
	if (!Look.Step(Reading != INDEX_NONE, DeltaSeconds, QRAssessment::PlacardSeconds)) return false;
	Look = QRAssessment::FHold();
	MarksDone |= 1 << Reading;
	if (UTextRenderComponent* Number = Marks[Reading]->FindComponentByClass<UTextRenderComponent>())
	{
		Number->SetTextRenderColor(QRStation::Passed.ToFColor(true));
	}
	QRUISound::PlayClick(this);
	return MarksDone == Every;
}

// ── S10, the range ───────────────────────────────────────────────

bool AQRAssessmentStation::CheckRange(AQRCharacter& Who, float DeltaSeconds)
{
	const FQRAssessmentStationRow* Mine = Row();
	const int32 Need = FMath::Max(1, FMath::RoundToInt32(Mine->ParamA));
	if (Range.Done(Need)) return true;
	const UQRItemInstance* Gun = Who.Inventory ? QRStation::Carried(*Who.Inventory, QRStation::Pistol) : nullptr;
	if (!Gun) { ShortFor = 0.f; return false; }
	const bool bInHand = Who.Inventory->HandSlot.Get() == Gun && Who.Weapon;
	const int32 Loaded = bInHand ? Who.Weapon->CurrentAmmo : FMath::Max(0, Gun->LoadedRounds);
	const int32 Spare = Who.Inventory->CountItem(QRStation::Rounds);
	ShortFor = Range.NeedsMore(Need, Loaded, Spare) ? ShortFor + DeltaSeconds : 0.f;
	if (ShortFor < QRAssessment::ShortForSeconds) return false;
	ShortFor = 0.f;
	if (const UQRItemDefinition* Def = UQRItemDefinition::FindById(QRStation::Rounds))
	{
		Who.Inventory->ForceAddByDefinition(Def, FMath::Max(1, FMath::RoundToInt32(Mine->ParamB)));
		Hub->PlayCue(QRStation::Restocked);
	}
	return false;
}

void AQRAssessmentStation::HandleTarget(AQRAssessmentTarget* Target)
{
	const AQRCharacter* Who = Player();
	if (bDone || !bActive || !Who) return;
	Range.Hit(Who->FPView && Who->FPView->IsADS());
	const FText Said = FText::Format(LOCTEXT("RangeSoFar", "Hits {0} of {1}   Aimed {2}   Reloads {3}"),
		FText::AsNumber(Range.Hits), FText::AsNumber(FMath::RoundToInt32(Row()->ParamA)), FText::AsNumber(Range.Aimed), FText::AsNumber(Range.Reloads));
	Prompt(Said.ToString());
}

void AQRAssessmentStation::HandleReload()
{
	if (bActive && Row()->Check == EQRAssessmentCheck::FiringLane) ++Range.Reloads;
}

// ── S04, S11, S14 ───────────────────────────────────────────

void AQRAssessmentStation::HandleVault()
{
	if (bActive) bVaulted = true;
}

void AQRAssessmentStation::HandlePad(AQRStrikePad* Pad)
{
	if (bDone || !bActive) return;
	++Blows;
	const FText Said = FText::Format(LOCTEXT("Blows", "Strikes {0} of {1}"),
		FText::AsNumber(Blows), FText::AsNumber(FMath::RoundToInt32(Row()->ParamA)));
	Prompt(Said.ToString());
}

void AQRAssessmentStation::HandleInteract(AActor* Target)
{
	const FQRAssessmentStationRow* Mine = Row();
	if (bDone || !Mine || Mine->Check != EQRAssessmentCheck::SignOff || !IsOpen()) return;
	const AQRPrologueNPC* Person = Cast<AQRPrologueNPC>(Target);
	if (Person && Person->PassengerId == QRStation::Matos) bSigned = true;
}

#undef LOCTEXT_NAMESPACE
