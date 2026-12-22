#include "Prologue/QRSurfaceWake.h"
#include "Prologue/QRSurfaceWakeRules.h"
#include "Prologue/QRPrologueSubsystem.h"
#include "Prologue/QRPrologueTypes.h"
#include "QRCharacter.h"
#include "QRCodexSubsystem.h"
#include "QRCrashClearing.h"
#include "QRGameState.h"
#include "QRLoadingScreenSubsystem.h"
#include "QRSurvivalComponent.h"
#include "QRWorldClock.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

#define LOCTEXT_NAMESPACE "QRSurfaceWake"

namespace QRWakeScene
{
	static const FName CradleMesh(TEXT("SM_QR_Cradle614"));
	static const FName PodSpeaker(TEXT("POD"));
	static const FName RingCue(TEXT("WAKE_TINNITUS"));
	static constexpr float ProbeUpCm = 250.f;
	static constexpr float ProbeDownCm = 400.f;
	static constexpr float TitleCheckSeconds = 0.5f;

	static APlayerController* ControllerOf(const AQRCharacter* Character)
	{
		return Character ? Cast<APlayerController>(Character->GetController()) : nullptr;
	}
}

AQRSurfaceWake::AQRSurfaceWake()
{
	PrimaryActorTick.bCanEverTick = true;
	// The pause menu stops the wake with everything else.
	PrimaryActorTick.bTickEvenWhenPaused = false;
	bReplicates = false;
}

// ── Start ────────────────────────────────────────────────────────

AQRSurfaceWake* AQRSurfaceWake::Begin(AQRCharacter* Host, bool bCrashPodStart, bool bShipPlayed, bool bCreative, bool bResumedSave)
{
	UWorld* World = Host ? Host->GetWorld() : nullptr;
	if (!World || !Host->HasAuthority()) return nullptr;

	// The ship's records come down with the player whether or not the pod can be staged.
	if (QRSurfaceWake::CarriesShipCodex(bShipPlayed, bResumedSave)) CarryShipCodex(World);

	if (!QRSurfaceWake::ShouldWake(bCrashPodStart, bCreative, bResumedSave)) return nullptr;
	if (!Host->IsLocallyControlled() || (Host->Survival && Host->Survival->bIsDead)) return nullptr;
	for (TActorIterator<AQRSurfaceWake> It(World); It; ++It) return nullptr;   // one wake per world

	UQRPrologueSubsystem* Scene = UQRPrologueSubsystem::Get(Host);
	const UStaticMeshComponent* Cradle = FindCradle(World);
	FVector Spot = FVector::ZeroVector;
	if (!Scene || !Cradle || !FindStandSpot(Host, Cradle, Spot))
	{
		UE_LOG(LogTemp, Warning, TEXT("[SurfaceWake] %s: the normal surface start stands"),
			!Scene ? TEXT("no prologue subsystem") : (!Cradle ? TEXT("cradle 614 is not in this world (run qr_import_art_packs)") : TEXT("no clear ground beside the cradle")));
		return nullptr;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AQRSurfaceWake* Wake = World->SpawnActor<AQRSurfaceWake>(AQRSurfaceWake::StaticClass(), FTransform(Spot), Params);
	if (!Wake) return nullptr;

	// Along the cradle, looking up: the first thing seen is the sky it fell from.
	const float Yaw = Cradle->GetComponentRotation().Yaw;
	Host->TeleportTo(Spot, FRotator(0.f, Yaw, 0.f), false, true);
	if (APlayerController* Controller = QRWakeScene::ControllerOf(Host))
	{
		Controller->SetControlRotation(FRotator(QRSurfaceWake::WakePitchDegrees, Yaw, 0.f));
	}
	Wake->Start(Host, bShipPlayed);
	UE_LOG(LogTemp, Log, TEXT("[SurfaceWake] the player wakes beside cradle 614 at (%.0f, %.0f, %.0f)"), Spot.X, Spot.Y, Spot.Z);
	return Wake;
}

void AQRSurfaceWake::Start(AQRCharacter* Host, bool bShipPlayed)
{
	Sleeper = Host;
	bShipWasPlayed = bShipPlayed;
	Hub = UQRPrologueSubsystem::Get(Host);
	if (!Hub) return;

	bRunning = true;
	bLockHeld = true;
	Hub->SetInputLock(true, false);
	const APlayerController* Controller = QRWakeScene::ControllerOf(Host);
	if (Controller && Controller->PlayerCameraManager)
	{
		Controller->PlayerCameraManager->SetManualCameraFade(1.f, FLinearColor::Black, false);
		bFadeHeld = true;
	}
}

UStaticMeshComponent* AQRSurfaceWake::FindCradle(UWorld* World)
{
	for (TActorIterator<AQRCrashClearing> It(World); It; ++It)
	{
		TInlineComponentArray<UStaticMeshComponent*> Parts(*It);
		for (UStaticMeshComponent* Part : Parts)
		{
			const UStaticMesh* Shape = Part ? Part->GetStaticMesh() : nullptr;
			if (Shape && Shape->GetFName() == QRWakeScene::CradleMesh) return Part;
		}
	}
	return nullptr;
}

bool AQRSurfaceWake::FindStandSpot(AQRCharacter* Host, const UStaticMeshComponent* Cradle, FVector& OutSpot)
{
	UWorld* World = Host->GetWorld();
	const UCapsuleComponent* Body = Host->GetCapsuleComponent();
	if (!World || !Body) return false;
	const float Radius = Body->GetScaledCapsuleRadius();
	const float HalfHeight = Body->GetScaledCapsuleHalfHeight();
	// The cradle lies tilted; only its place and heading matter for standing beside it.
	const FTransform Frame(FRotator(0.f, Cradle->GetComponentRotation().Yaw, 0.f), Cradle->GetComponentLocation());

	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRSurfaceWake), false, Host);
	for (int32 Index = 0; Index < QRSurfaceWake::StandSpotCount; ++Index)
	{
		const FVector Over = Frame.TransformPosition(FVector(QRSurfaceWake::StandSpotX(Index), QRSurfaceWake::StandSpotY(Index), 0.));
		FHitResult Ground;
		// The clearing's ground is the static world; its props are not, so they do not answer here.
		if (!World->LineTraceSingleByObjectType(Ground, Over + FVector(0., 0., QRWakeScene::ProbeUpCm),
			Over - FVector(0., 0., QRWakeScene::ProbeDownCm), FCollisionObjectQueryParams(ECC_WorldStatic), Query)) continue;
		// Real ground, not the top of a prop, and flat enough to stand on.
		if (!Cast<AQRCrashClearing>(Ground.GetActor()) || Cast<UStaticMeshComponent>(Ground.GetComponent())) continue;
		if (Ground.ImpactNormal.Z < QRSurfaceWake::MinGroundNormalZ) continue;
		const FVector Feet = Ground.ImpactPoint + FVector(0., 0., HalfHeight + 4.);
		if (World->OverlapBlockingTestByChannel(Feet, FQuat::Identity, ECC_Pawn,
			FCollisionShape::MakeCapsule(Radius, HalfHeight), Query)) continue;
		OutSpot = Feet;
		return true;
	}
	return false;
}

void AQRSurfaceWake::CarryShipCodex(UWorld* World)
{
	UQRCodexSubsystem* Codex = World->GetSubsystem<UQRCodexSubsystem>();
	if (!Codex) return;
	static const FName Lore(TEXT("Lore"));
	static const FName People(TEXT("People"));
	Codex->Record(FName(TEXT("CDX_LORE_MERIDIAN")), Lore, LOCTEXT("CodexMeridian", "UCAV Meridian's Threshold"), EQRCodexDiscoveryState::Known);
	Codex->Record(FName(TEXT("CDX_LORE_SRA")), Lore, LOCTEXT("CodexSra", "Standard Readiness Assessment"), EQRCodexDiscoveryState::Known);
	Codex->Record(FName(TEXT("CDX_LORE_THARSIS")), Lore, LOCTEXT("CodexTharsis", "Tharsis IV"), EQRCodexDiscoveryState::Known);
	Codex->Record(FName(TEXT("CDX_PERSON_OKAFOR")), People, LOCTEXT("CodexOkafor", "Dr. Adaeze Okafor"), EQRCodexDiscoveryState::Known);
	Codex->Record(FName(TEXT("CDX_PERSON_REYES")), People, LOCTEXT("CodexReyes", "SFC Marisol Reyes"), EQRCodexDiscoveryState::Known);
	Codex->Record(FName(TEXT("CDX_PERSON_LINA")), People, LOCTEXT("CodexLina", "Lina Abreu"), EQRCodexDiscoveryState::Known);
}

// ── The wake ─────────────────────────────────────────────────────

void AQRSurfaceWake::Say(const TCHAR* CueName, const FText& Fallback)
{
	// The cue brings its own caption. With the cue table not seeded the line is still read.
	const FName Cue(CueName);
	if (Hub->HasCue(Cue)) Hub->PlayCue(Cue);
	else Hub->ShowSubtitle(QRWakeScene::PodSpeaker, Fallback, 2.5f);
}

void AQRSurfaceWake::Release()
{
	if (bLockHeld && Hub) Hub->SetInputLock(false, true);
	bLockHeld = false;
	if (bFadeHeld)
	{
		const APlayerController* Controller = QRWakeScene::ControllerOf(Sleeper.Get());
		if (!Controller && GetWorld()) Controller = GetWorld()->GetFirstPlayerController();
		if (Controller && Controller->PlayerCameraManager) Controller->PlayerCameraManager->StopCameraFade();
	}
	bFadeHeld = false;
	if (bRunning && Hub) Hub->StopCue(QRWakeScene::RingCue, 0.5f);
	bRunning = false;
}

void AQRSurfaceWake::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Release();
	Super::EndPlay(EndPlayReason);
}

void AQRSurfaceWake::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AQRCharacter* Host = Sleeper.Get();
	if (!Hub || !Host || (Host->Survival && Host->Survival->bIsDead))
	{
		// Nobody to wake, or they died in the first seconds: hand everything back.
		Release();
		Destroy();
		return;
	}
	if (bFree)
	{
		TickTitle(DeltaSeconds);
		return;
	}

	// The end of the world-build hold wipes the controller's input flags: the lock goes back on.
	Hub->RefreshInputLock();

	// The clock starts when the player can see: the loading screen is still up at first.
	if (WakeSeconds <= 0.f && WaitSeconds < QRSurfaceWake::RevealWaitLimit)
	{
		const UQRLoadingScreenSubsystem* Loading = UQRLoadingScreenSubsystem::Get(this);
		if (Loading && Loading->IsLoading())
		{
			WaitSeconds += DeltaSeconds;
			return;
		}
	}

	const float Before = WakeSeconds;
	WakeSeconds += DeltaSeconds;
	const float Now = WakeSeconds;
	if (Before <= 0.f) Hub->PlayCue(QRWakeScene::RingCue);

	if (QRSurfaceWake::Crossed(Before, Now, QRSurfaceWake::FadeInAt))
	{
		const APlayerController* Controller = QRWakeScene::ControllerOf(Host);
		if (Controller && Controller->PlayerCameraManager)
		{
			Controller->PlayerCameraManager->StartCameraFade(1.f, 0.f, QRSurfaceWake::FadeInSeconds, FLinearColor::Black, false, false);
		}
		bFadeHeld = false;
	}
	if (QRSurfaceWake::Crossed(Before, Now, QRSurfaceWake::GaspAt))
	{
		Hub->PlayCue(FName(TEXT("PLY_GASP")));
		Hub->SetInputLock(true, true);
	}
	if (QRSurfaceWake::Crossed(Before, Now, QRSurfaceWake::GroundLineAt)) Say(TEXT("POD_W_01"), LOCTEXT("PodGround", "Ground contact."));
	if (QRSurfaceWake::Crossed(Before, Now, QRSurfaceWake::AliveLineAt)) Say(TEXT("POD_W_02"), LOCTEXT("PodAlive", "Occupant: alive."));
	if (QRSurfaceWake::Crossed(Before, Now, QRSurfaceWake::BeaconLineAt)) Say(TEXT("POD_W_04"), LOCTEXT("PodBeacon", "Beacon active."));

	if (!QRSurfaceWake::MoveLocked(Now))
	{
		Hub->StopCue(QRWakeScene::RingCue, QRSurfaceWake::RingFadeSeconds);
		bRunning = false;
		Release();
		bFree = true;
		// The ship taught the controls. A player who skipped it gets the two that matter first.
		if (!bShipWasPlayed)
		{
			Hub->ShowPrompt(LOCTEXT("WakeHint", "{key:Move} Move    {key:Look} Look    {key:Interact} Interact"), QRSurfaceWake::HintSeconds);
		}
		// The title only needs a look at the clock now and then.
		SetActorTickInterval(QRWakeScene::TitleCheckSeconds);
	}
}

// ── Title ────────────────────────────────────────────────────────

void AQRSurfaceWake::TickTitle(float DeltaSeconds)
{
	if (FQRPrologueSettings::GetBool(TEXT("TitleDropShown"), false))
	{
		Destroy();
		return;
	}
	FreeSeconds += DeltaSeconds;
	const AQRGameState* Clock = GetWorld() ? GetWorld()->GetGameState<AQRGameState>() : nullptr;
	if (!Clock || !QRSurfaceWake::TitleDue(false, FreeSeconds, QRWorldClock::HourOfDay(Clock->GetDayProgress()))) return;
	// Not over a menu or a second loading screen: wait for a clear view.
	const UQRLoadingScreenSubsystem* Loading = UQRLoadingScreenSubsystem::Get(this);
	if (Hub->IsInputLocked() || Hub->IsCardShowing() || (Loading && Loading->IsLoading())) return;

	Hub->ShowCard(LOCTEXT("GameTitle", "QUIET RIFT: ENIGMA"), QRSurfaceWake::TitleSeconds, EQRCardStyle::GameTitle);
	if (!Hub->IsCardShowing()) return;   // no screen to show it on yet
	Hub->PlayCue(FName(TEXT("MUS_FirstLight")));
	FQRPrologueSettings::SetBool(TEXT("TitleDropShown"), true);
	Destroy();
}

#undef LOCTEXT_NAMESPACE
