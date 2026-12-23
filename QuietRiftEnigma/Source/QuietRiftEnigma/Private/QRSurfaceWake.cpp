#include "Prologue/QRSurfaceWake.h"
#include "Prologue/QRPrologueSubsystem.h"
#include "Prologue/QRPrologueTypes.h"
#include "Prologue/QRSignalFlare.h"
#include "Prologue/QRSurfaceWakeRules.h"
#include "Prologue/QRWakeKitBag.h"
#include "QRCharacter.h"
#include "QRCodexSubsystem.h"
#include "QRColonyActorIndex.h"
#include "QRCrashClearing.h"
#include "QRFactionCamp.h"
#include "QRGameMode.h"
#include "QRGameState.h"
#include "QRHotbarComponent.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRLoadingScreenSubsystem.h"
#include "QRMapRules.h"
#include "QRMeshFit.h"
#include "QRNPCColonist.h"
#include "QRSurvivalComponent.h"
#include "QRUISound.h"
#include "QRWorldClock.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Particles/ParticleSystemComponent.h"

#define LOCTEXT_NAMESPACE "QRSurfaceWake"

namespace QRWakeScene
{
	static const FName CradleMesh(TEXT("SM_QR_Cradle614"));
	static const FName LidMesh(TEXT("SM_QR_Lid614"));
	static const FName PodSpeaker(TEXT("POD"));
	static const FName RingCue(TEXT("WAKE_TINNITUS"));
	static const FName PyroCue(TEXT("SFX_LidPyro"));
	static const FName Bandage(TEXT("MED_BANDAGE"));
	static const FName WakeMission(TEXT("MQ_000"));
	static constexpr float ProbeUpCm = 250.f;
	static constexpr float ProbeDownCm = 400.f;
	static constexpr float OutsideTickSeconds = 0.25f;
	static constexpr double SunRayCm = 25000.0;
	static constexpr double HearPodCm = 8000.0;

	// In the cradle's own frame (Art/Crash/Impact01: rim at 76 cm, head at -X),
	// centimetres. The lid's inside is built here from plain bars, because the
	// lid mesh is a closed block with opaque glass: from under it there would be
	// nothing to see. The window sits where the mesh has its own.
	static const FVector EyeAt(-86.0, 0.0, 70.0);
	static const FVector HandleRest(-30.0, 37.0, 82.0);   // beside the striped release on the right rim
	static const FVector HandlePull(-3.0, -9.0, -6.0);
	static const FVector LidMiddle(0.0, 0.0, 88.0);
	static constexpr double RoofCm = 102.0, WallCm = 51.5, EndCm = 123.0;
	static constexpr double GlassX0 = -113.0, GlassX1 = -26.0, GlassY = 39.5;
	static const FVector2D Struck(-60.0, -8.0);           // where the glass was hit
	static constexpr int32 Cracks = 11;

	static const FLinearColor Dark(0.035f, 0.038f, 0.042f), Trim(0.34f, 0.34f, 0.32f), Line(0.72f, 0.84f, 0.90f),
		Frost(0.80f, 0.88f, 0.93f), Yellow(0.90f, 0.52f, 0.01f), Black(0.01f, 0.01f, 0.012f);

	static APlayerController* ControllerOf(const AQRCharacter* Character)
	{
		return Character ? Cast<APlayerController>(Character->GetController()) : nullptr;
	}

	// How far a line from From along Dir runs before it meets the window's frame.
	static double ToFrame(const FVector2D& From, const FVector2D& Dir)
	{
		double Run = 1000.0;
		if (Dir.X > 0.001) Run = FMath::Min(Run, (GlassX1 - From.X) / Dir.X);
		else if (Dir.X < -0.001) Run = FMath::Min(Run, (GlassX0 - From.X) / Dir.X);
		if (Dir.Y > 0.001) Run = FMath::Min(Run, (GlassY - From.Y) / Dir.Y);
		else if (Dir.Y < -0.001) Run = FMath::Min(Run, (-GlassY - From.Y) / Dir.Y);
		return FMath::Max(0.0, Run);
	}

	static FVector2D Heading(double Degrees)
	{
		return FVector2D(FMath::Cos(FMath::DegreesToRadians(Degrees)), FMath::Sin(FMath::DegreesToRadians(Degrees)));
	}

	static FString CompassTo(const FVector& From, const FVector& To)
	{
		return FString(ANSI_TO_TCHAR(QRMap::Compass(QRMap::BearingDeg(QRMap::EastOf(To.X - From.X), QRMap::NorthOf(To.Y - From.Y)))));
	}
}

AQRSurfaceWake::AQRSurfaceWake()
{
	PrimaryActorTick.bCanEverTick = true;
	// The pause menu stops the wake with everything else.
	PrimaryActorTick.bTickEvenWhenPaused = false;
	bReplicates = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Eye = CreateDefaultSubobject<UCameraComponent>(TEXT("Eye"));
	Eye->SetupAttachment(RootComponent);
	Eye->SetRelativeLocation(QRWakeScene::EyeAt);

	Alarm = CreateDefaultSubobject<UPointLightComponent>(TEXT("Alarm"));
	Alarm->SetupAttachment(RootComponent);
	Alarm->SetRelativeLocation(FVector(34.0, -20.0, 92.0));
	Alarm->SetLightColor(FLinearColor(1.f, 0.05f, 0.02f));
	Alarm->SetAttenuationRadius(260.f);
	Alarm->SetIntensity(0.f);
	Alarm->SetCastShadows(false);

	HandleLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("HandleLight"));
	HandleLight->SetupAttachment(RootComponent);
	HandleLight->SetRelativeLocation(QRWakeScene::HandleRest + FVector(0.0, -14.0, 9.0));
	HandleLight->SetLightColor(FLinearColor(1.f, 0.72f, 0.18f));
	HandleLight->SetAttenuationRadius(75.f);
	HandleLight->SetIntensity(0.f);
	HandleLight->SetCastShadows(false);

	Handle = CreateDefaultSubobject<USceneComponent>(TEXT("Handle"));
	Handle->SetupAttachment(RootComponent);
	Handle->SetRelativeLocation(QRWakeScene::HandleRest);
}

// ── Start ────────────────────────────────────────────────────────

AQRSurfaceWake* AQRSurfaceWake::Begin(AQRCharacter* Host, bool bCrashPodStart, bool bShipPlayed, bool bCreative, bool bResumedSave)
{
	UWorld* World = Host ? Host->GetWorld() : nullptr;
	if (!World || !Host->HasAuthority()) return nullptr;

	// The ship's records come down with the player whether or not the pod can be staged.
	if (QRSurfaceWake::CarriesShipCodex(bShipPlayed, bResumedSave)) CarryShipCodex(World);

	const AQRGameMode* Mode = World->GetAuthGameMode<AQRGameMode>();
	const bool bFresh = QRSurfaceWake::ShouldWake(bCrashPodStart, bCreative, bResumedSave);
	const bool bAgain = QRSurfaceWake::ShouldResume(bCreative, bResumedSave, !Mode || Mode->IsMissionComplete(QRWakeScene::WakeMission));

	// A bag nobody has opened still lies there after a load, whatever became of the scene.
	AQRWakeKitBag* Bag = bFresh || (bResumedSave && !bCreative) ? AQRWakeKitBag::Place(World) : nullptr;

	if (!bFresh && !bAgain) return nullptr;
	if (!Host->IsLocallyControlled() || (Host->Survival && Host->Survival->bIsDead)) return nullptr;
	for (TActorIterator<AQRSurfaceWake> It(World); It; ++It) return nullptr;   // one wake per world

	UQRPrologueSubsystem* Scene = UQRPrologueSubsystem::Get(Host);
	const UStaticMeshComponent* Cradle = FindPiece(World, QRWakeScene::CradleMesh);
	FVector Spot = FVector::ZeroVector;
	if (!Scene || !Cradle || (bFresh && !FindStandSpot(Host, Cradle, Spot)))
	{
		UE_LOG(LogTemp, Warning, TEXT("[SurfaceWake] %s: the normal surface start stands"),
			!Scene ? TEXT("no prologue subsystem") : (!Cradle ? TEXT("cradle 614 is not in this world (run qr_import_art_packs)") : TEXT("no clear ground beside the cradle")));
		return nullptr;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AQRSurfaceWake* Wake = World->SpawnActor<AQRSurfaceWake>(AQRSurfaceWake::StaticClass(),
		FTransform(Cradle->GetComponentQuat(), Cradle->GetComponentLocation()), Params);
	if (!Wake) return nullptr;
	Wake->Hub = Scene;
	Wake->Sleeper = Host;
	Wake->Kit = Bag;
	Wake->bShipWasPlayed = bShipPlayed;
	Wake->bResumed = bAgain;

	if (bAgain)
	{
		UE_LOG(LogTemp, Log, TEXT("[SurfaceWake] a save from the first minutes: the pod is open, the rest is still to do"));
		Wake->StepOut(Host);
		return Wake;
	}
	// The body stands ready beside the pod, out of sight, while the view lies in it.
	Host->TeleportTo(Spot, FRotator(0.f, Cradle->GetComponentRotation().Yaw, 0.f), false, true);
	Wake->LieDown(Host);
	UE_LOG(LogTemp, Log, TEXT("[SurfaceWake] the player wakes in cradle 614; they will stand at (%.0f, %.0f, %.0f)"), Spot.X, Spot.Y, Spot.Z);
	return Wake;
}

bool AQRSurfaceWake::IsUnfinished(const UWorld* World)
{
	if (!World) return false;
	for (TActorIterator<AQRSurfaceWake> It(World); It; ++It)
	{
		if (!It->bThrough && It->Sleeper.IsValid()) return true;
	}
	return false;
}

UStaticMeshComponent* AQRSurfaceWake::FindPiece(UWorld* World, FName MeshName)
{
	for (TActorIterator<AQRCrashClearing> It(World); It; ++It)
	{
		TInlineComponentArray<UStaticMeshComponent*> Parts(*It);
		for (UStaticMeshComponent* Part : Parts)
		{
			const UStaticMesh* Shape = Part ? Part->GetStaticMesh() : nullptr;
			if (Shape && Shape->GetFName() == MeshName) return Part;
		}
	}
	return nullptr;
}

bool AQRSurfaceWake::FindFooting(const AQRCharacter* Host, const FVector& Over, FVector& OutFeet)
{
	const UWorld* World = Host->GetWorld();
	const UCapsuleComponent* Body = Host->GetCapsuleComponent();
	if (!World || !Body) return false;
	const float Radius = Body->GetScaledCapsuleRadius();
	const float HalfHeight = Body->GetScaledCapsuleHalfHeight();
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRSurfaceWake), false, Host);
	FHitResult Ground;
	// The clearing's ground is the static world; its props are not, so they do not answer here.
	if (!World->LineTraceSingleByObjectType(Ground, Over + FVector(0., 0., QRWakeScene::ProbeUpCm),
		Over - FVector(0., 0., QRWakeScene::ProbeDownCm), FCollisionObjectQueryParams(ECC_WorldStatic), Query)) return false;
	// Real ground, not the top of a prop, and flat enough to stand on.
	if (!Cast<AQRCrashClearing>(Ground.GetActor()) || Cast<UStaticMeshComponent>(Ground.GetComponent())) return false;
	if (Ground.ImpactNormal.Z < QRSurfaceWake::MinGroundNormalZ) return false;
	const FVector Feet = Ground.ImpactPoint + FVector(0., 0., HalfHeight + 4.);
	if (World->OverlapBlockingTestByChannel(Feet, FQuat::Identity, ECC_Pawn,
		FCollisionShape::MakeCapsule(Radius, HalfHeight), Query)) return false;
	OutFeet = Feet;
	return true;
}

bool AQRSurfaceWake::FindStandSpot(const AQRCharacter* Host, const UStaticMeshComponent* Cradle, FVector& OutSpot)
{
	// The cradle lies tilted; only its place and heading matter for standing beside it.
	const FTransform Frame(FRotator(0.f, Cradle->GetComponentRotation().Yaw, 0.f), Cradle->GetComponentLocation());
	for (int32 Index = 0; Index < QRSurfaceWake::StandSpotCount; ++Index)
	{
		if (FindFooting(Host, Frame.TransformPosition(FVector(QRSurfaceWake::StandSpotX(Index), QRSurfaceWake::StandSpotY(Index), 0.)), OutSpot)) return true;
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

// ── In the pod ───────────────────────────────────────────────────

void AQRSurfaceWake::LieDown(AQRCharacter* Host)
{
	Stage = EStage::Lying;
	bLockHeld = true;
	Hub->SetInputLock(true, false);

	// Nobody sees the body, and nothing bites it, until it climbs out.
	bInPod = true;
	bWasDamageable = Host->CanBeDamaged();
	Host->SetCanBeDamaged(false);
	Host->SetActorHiddenInGame(true);

	GroundLid = FindPiece(GetWorld(), QRWakeScene::LidMesh);
	if (GroundLid)
	{
		GroundLid->SetVisibility(false);
		GroundLid->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	BuildShell();

	if (const UCameraComponent* Own = Host->FirstPersonCamera)
	{
		// The same eyes: field of view and exposure.
		Eye->SetFieldOfView(Own->FieldOfView);
		Eye->PostProcessSettings = Own->PostProcessSettings;
		Eye->PostProcessBlendWeight = Own->PostProcessBlendWeight;
	}
	if (APlayerController* Controller = QRWakeScene::ControllerOf(Host))
	{
		Controller->SetControlRotation(FRotator(QRSurfaceWake::WakePitchDegrees, GetActorRotation().Yaw, 0.f));
		Controller->SetViewTargetWithBlend(this, 0.f);
		if (Controller->PlayerCameraManager)
		{
			Controller->PlayerCameraManager->SetManualCameraFade(1.f, FLinearColor::Black, false);
			bFadeHeld = true;
		}
	}
	TickHead(Host, 0.f);
}

void AQRSurfaceWake::BuildShell()
{
	using namespace QRWakeScene;
	UStaticMesh* Block = QRMeshFit::Cube();
	if (!Block) return;
	const FVector X = FVector::ForwardVector, Y = FVector::RightVector, Z = FVector::UpVector;
	const auto Bar = [&](USceneComponent* On, const FVector& Middle, const FVector& Along, const FVector& Face,
		const FVector& Size, const FLinearColor& Tone) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Part = QRMeshFit::Bar(this, On, Block, Middle, Along, Face, Size);
		if (!Part) return nullptr;
		QRMeshFit::Paint(Part, Tone);
		Shell.Add(Part);
		return Part;
	};
	// Between two points in the plane of the glass.
	const auto Scratch = [&](const FVector2D& From, const FVector2D& To, double Wide, double High, const FLinearColor& Tone)
	{
		const FVector2D Span = To - From;
		if (Span.Size() < 0.5) return;
		if (UStaticMeshComponent* Part = Bar(nullptr, FVector((From + To) * 0.5, High), FVector(Span, 0.0), Z,
			FVector(Span.Size(), Wide, 0.18), Tone)) Part->SetCastShadow(false);
	};

	// The lid from below: four walls and a roof round the window.
	const double WallMid = (76.0 + RoofCm) * 0.5, WallHigh = RoofCm - 76.0;
	for (const double Edge : {-1.0, 1.0})
	{
		Bar(nullptr, FVector(0.0, Edge * WallCm, WallMid), X, Y, FVector(2.0 * EndCm, WallHigh, 3.0), Dark);
		Bar(nullptr, FVector(Edge * EndCm, 0.0, WallMid), Y, X, FVector(2.0 * WallCm, WallHigh, 3.0), Dark);
		Bar(nullptr, FVector((GlassX0 + GlassX1) * 0.5, Edge * (GlassY + WallCm) * 0.5, RoofCm), X, Z,
			FVector(GlassX1 - GlassX0, WallCm - GlassY, 3.0), Dark);
		Bar(nullptr, FVector((GlassX0 + GlassX1) * 0.5, Edge * GlassY, RoofCm - 2.0), X, Z,
			FVector(GlassX1 - GlassX0 + 4.0, 2.6, 2.0), Trim);
	}
	Bar(nullptr, FVector((GlassX1 + EndCm) * 0.5, 0.0, RoofCm), X, Z, FVector(EndCm - GlassX1, 2.0 * WallCm, 3.0), Dark);
	Bar(nullptr, FVector((GlassX0 - EndCm) * 0.5, 0.0, RoofCm), Y, Z, FVector(2.0 * WallCm, EndCm + GlassX0, 3.0), Dark);
	for (const double Edge : {GlassX0, GlassX1})
	{
		Bar(nullptr, FVector(Edge, 0.0, RoofCm - 2.0), Y, Z, FVector(2.0 * GlassY, 2.6, 2.0), Trim);
	}

	// The glass is only its damage: clear panes have nothing to draw. Cracks run
	// from where it was struck to the frame, with a bend on the way; two broken
	// rings join them.
	FVector2D Bends[Cracks];
	for (int32 Ray = 0; Ray < Cracks; ++Ray)
	{
		const double Turn = 360.0 * Ray / Cracks + 11.0 * FMath::Sin(2.3 * Ray);
		const double First = 10.0 + 3.0 * ((Ray * 7) % 5);
		Bends[Ray] = Struck + Heading(Turn) * First;
		const FVector2D On = Heading(Turn + (Ray % 2 ? 17.0 : -14.0));
		const FVector2D End = Bends[Ray] + On * ToFrame(Bends[Ray], On) * (Ray % 3 ? 1.0 : 0.62);
		Scratch(Struck, Bends[Ray], 0.55, RoofCm, Line);
		Scratch(Bends[Ray], End, 0.32, RoofCm, Line);
	}
	for (int32 Ray = 0; Ray < Cracks; ++Ray)
	{
		const FVector2D A = Bends[Ray], B = Bends[(Ray + 1) % Cracks];
		if (Ray % 4 != 3) Scratch(A, B, 0.3, RoofCm, Line);
		if (Ray % 3 != 1) Scratch(Struck + (A - Struck) * 0.45, Struck + (B - Struck) * 0.45, 0.3, RoofCm, Line);
	}
	// Frost grows in from the frame in needles.
	constexpr int32 Needles = 72;
	for (int32 I = 0; I < Needles; ++I)
	{
		const double Share = (I + 0.5) / Needles, Long = 3.0 + 1.5 * ((I * 5) % 8);
		const bool bSide = I % 2 == 0;
		const double Out = I % 4 < 2 ? 1.0 : -1.0;
		const FVector2D From = bSide ? FVector2D(FMath::Lerp(GlassX0, GlassX1, Share), Out * GlassY)
			: FVector2D(Out > 0.0 ? GlassX1 : GlassX0, FMath::Lerp(-GlassY, GlassY, Share));
		const double Lean = 0.8 * FMath::Sin(4.0 * I);
		const FVector2D In = bSide ? FVector2D(Lean, -Out) : FVector2D(-Out, Lean);
		Scratch(From, From + In * Long, 0.35 + 0.08 * (I % 4), RoofCm + 0.6, Frost);
	}

	// The release: a yellow loop with black bands, at the player's right hand.
	Bar(Handle, FVector::ZeroVector, X, Z, FVector(15.0, 2.6, 2.6), Yellow);
	for (const double Edge : {-1.0, 1.0})
	{
		Bar(Handle, FVector(Edge * 6.6, 3.4, 0.0), Y, Z, FVector(6.0, 2.0, 2.0), Yellow);
		Bar(Handle, FVector(Edge * 3.2, 0.0, 0.0), X, Z, FVector(1.9, 2.9, 2.9), Black);
	}
}

bool AQRSurfaceWake::IsAsked(const TCHAR* ActionName, const FKey& Fallback) const
{
	const APlayerController* Controller = QRWakeScene::ControllerOf(Sleeper.Get());
	if (!Controller) return false;
	const TArray<FKey> Keys = Hub->GetKeysForAction(FName(ActionName));
	for (const FKey& Key : Keys)
	{
		if (Controller->WasInputKeyJustPressed(Key)) return true;
	}
	return Keys.IsEmpty() && Controller->WasInputKeyJustPressed(Fallback);
}

void AQRSurfaceWake::Say(const TCHAR* CueName, const FText& Fallback)
{
	// The cue brings its own caption. With the cue table not seeded the line is still read.
	const FName Cue(CueName);
	if (Hub->HasCue(Cue)) Hub->PlayCue(Cue, this);
	else Hub->ShowSubtitle(QRWakeScene::PodSpeaker, Fallback, 2.5f);
}

void AQRSurfaceWake::TickHead(const AQRCharacter* Host, float DeltaSeconds)
{
	APlayerController* Controller = QRWakeScene::ControllerOf(Host);
	if (!Controller) return;
	const bool bOpen = Stage == EStage::Open;
	const float Ahead = GetActorRotation().Yaw;
	const FRotator Asked = Controller->GetControlRotation();
	const float Turn = FMath::Clamp(FMath::FindDeltaAngleDegrees(Ahead, float(Asked.Yaw)), -QRSurfaceWake::HeadYawDegrees, QRSurfaceWake::HeadYawDegrees);
	const float Up = FMath::Clamp(float(FRotator::NormalizeAxis(Asked.Pitch)),
		bOpen ? QRSurfaceWake::OpenPitchLow : QRSurfaceWake::HeadPitchLow, QRSurfaceWake::HeadPitchHigh);
	const FRotator Held(Up, Ahead + Turn, 0.f);
	if (!Held.Equals(Asked, 0.01f)) Controller->SetControlRotation(Held);

	// The charges shake the frame; it is over within a second.
	const float Jolt = LidSeconds >= 0.f ? FMath::Exp(-4.5f * LidSeconds) : 0.f;
	Eye->SetWorldRotation(FRotator(Held.Pitch + 1.6f * Jolt * FMath::Sin(71.f * LidSeconds), Held.Yaw,
		GetActorRotation().Roll + 2.8f * Jolt * FMath::Sin(53.f * LidSeconds)));

	// Tunnel vision and doubled edges, gone by the time the pod speaks.
	const float Dazed = 1.f - FMath::Clamp((WakeSeconds - QRSurfaceWake::FadeInAt) / QRSurfaceWake::FadeInSeconds, 0.f, 1.f);
	FPostProcessSettings& Sight = Eye->PostProcessSettings;
	Sight.bOverride_VignetteIntensity = true;
	Sight.VignetteIntensity = 0.45f + 1.1f * Dazed;
	Sight.bOverride_SceneFringeIntensity = true;
	Sight.SceneFringeIntensity = 4.5f * Dazed;
}

void AQRSurfaceWake::TickPod(AQRCharacter* Host, float DeltaSeconds)
{
	const float Before = WakeSeconds;
	WakeSeconds += DeltaSeconds;
	StageSeconds += DeltaSeconds;
	const float Now = WakeSeconds;
	if (Before <= 0.f)
	{
		Hub->PlayCue(QRWakeScene::RingCue);
		bRinging = true;
	}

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
		if (Host->Survival) Host->Survival->Health = FMath::Min(Host->Survival->Health, QRSurfaceWake::WakeHealth);
	}
	if (QRSurfaceWake::Crossed(Before, Now, QRSurfaceWake::GroundLineAt)) Say(TEXT("POD_W_01"), LOCTEXT("PodGround", "Ground contact."));
	if (QRSurfaceWake::Crossed(Before, Now, QRSurfaceWake::AliveLineAt)) Say(TEXT("POD_W_02"), LOCTEXT("PodAlive", "Occupant: alive."));
	if (QRSurfaceWake::Crossed(Before, Now, QRSurfaceWake::LidLineAt)) Say(TEXT("POD_W_03"), LOCTEXT("PodLid", "Lid actuators failed. Use manual release."));
	if (QRSurfaceWake::Crossed(Before, Now, QRSurfaceWake::HandleAt))
	{
		Hub->StopCue(QRWakeScene::RingCue, QRSurfaceWake::RingFadeSeconds);
		bRinging = false;
		ListTask(TEXT("Pull the emergency release"));
		Hub->ShowPrompt(LOCTEXT("PullRelease", "{key:Interact} Pull the release"));
		bPromptUp = true;
	}

	const float Beat = 0.5f + 0.5f * FMath::Cos(2.65f * Now);   // with the beacon light by the wreck
	const float Shut = LidSeconds < 0.f ? 1.f : FMath::Max(0.25f, 1.f - LidSeconds);
	Alarm->SetIntensity((18.f + 190.f * Beat * Beat * Beat) * Shut);

	switch (Stage)
	{
	case EStage::Lying:
		if (!QRSurfaceWake::CanPull(Now)) break;
		HandleLight->SetIntensity(14.f + 26.f * (0.5f + 0.5f * FMath::Sin(5.2f * Now)));
		if (IsAsked(TEXT("Interact"), EKeys::F))
		{
			Stage = EStage::Pulling;
			StageSeconds = 0.f;
			Hub->ClearPrompt();
			bPromptUp = false;
			QRUISound::PlayCue(this, HandleLight->GetComponentLocation(), TEXT("Draw_Weapon_Metal_1-1"), 0.7f, 0.8f);
		}
		break;

	case EStage::Pulling:
	{
		const float Down = QRSurfaceWake::Clamp01(StageSeconds / QRSurfaceWake::PullSeconds);
		Handle->SetRelativeLocation(QRWakeScene::HandleRest + QRWakeScene::HandlePull * double(Down * Down));
		if (Down >= 1.f) BlowLid();
		break;
	}

	case EStage::Open:
		if (StageSeconds < QRSurfaceWake::ClimbPromptAfter) break;
		if (!bPromptUp)
		{
			ListTask(TEXT("Get out of the pod"));
			Hub->ShowPrompt(LOCTEXT("ClimbOut", "{key:Move} Climb out"));
			bPromptUp = true;
		}
		if (IsAsked(TEXT("Move"), EKeys::W) || IsAsked(TEXT("Jump"), EKeys::SpaceBar) || IsAsked(TEXT("Interact"), EKeys::F)) ClimbOut(Host);
		break;

	case EStage::Climbing:
		if (StageSeconds >= QRSurfaceWake::ClimbSeconds) StepOut(Host);
		break;

	default:
		break;
	}
	if (Stage == EStage::Lying || Stage == EStage::Pulling || Stage == EStage::Open) TickHead(Host, DeltaSeconds);
}

void AQRSurfaceWake::BlowLid()
{
	Stage = EStage::Open;
	StageSeconds = 0.f;
	LidSeconds = 0.f;
	for (const TObjectPtr<UStaticMeshComponent>& Part : Shell)
	{
		if (Part) Part->DestroyComponent();
	}
	Shell.Reset();
	HandleLight->SetIntensity(0.f);
	if (Hub->HasCue(QRWakeScene::PyroCue)) Hub->PlayCue(QRWakeScene::PyroCue, this);
	else QRUISound::PlayCue(this, GetActorLocation(), TEXT("Explosion_Medium_2-1"), 0.8f, 1.25f);
	QRUISound::PlayCue(this, GetActorLocation(), TEXT("Whoosh_4-1"), 0.8f, 0.8f);

	// The charges along the frame, and the cold air of the pod meeting the morning.
	for (const FVector& Corner : {FVector(-118.0, -46.0, 78.0), FVector(118.0, 46.0, 78.0)})
	{
		if (UParticleSystemComponent* Burst = QRMeshFit::Emit(GetRootComponent(), TEXT("P_Sparks"), Corner, FRotator::ZeroRotator, 0.5)) Smoke.Add(Burst);
	}
	if (UParticleSystemComponent* Cold = QRMeshFit::Emit(GetRootComponent(), TEXT("P_Steam"), FVector(60.0, 0.0, 70.0), FRotator::ZeroRotator, 0.7)) Smoke.Add(Cold);

	UStaticMesh* Shape = GroundLid ? GroundLid->GetStaticMesh().Get() : nullptr;
	if (!Shape) return;   // no lid to throw: it is simply gone
	FlyingLid = NewObject<UStaticMeshComponent>(this);
	FlyingLid->SetupAttachment(GetRootComponent());
	FlyingLid->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FlyingLid->SetMobility(EComponentMobility::Movable);
	FlyingLid->SetStaticMesh(Shape);
	FlyingLid->RegisterComponent();
}

void AQRSurfaceWake::TickLid(float DeltaSeconds)
{
	if (LidSeconds < 0.f) return;
	LidSeconds += DeltaSeconds;
	if (!FlyingLid || !GroundLid) return;
	if (LidSeconds >= QRSurfaceWake::LidFlightSeconds)
	{
		QRUISound::PlayCue(this, GroundLid->GetComponentLocation(), TEXT("Shield_Metal_Impact_1-3"), 1.0f, 0.6f);
		SettleLid();
		return;
	}
	// It turns about its own middle, not about the frame it was bolted to.
	const FTransform From = GetActorTransform();
	const FTransform To(GroundLid->GetComponentQuat(), GroundLid->GetComponentLocation());
	const double Along = QRSurfaceWake::LidAlong(LidSeconds);
	const FQuat Roll(FVector::ForwardVector, FMath::DegreesToRadians(double(QRSurfaceWake::LidRollDegrees(LidSeconds))));
	const FQuat Now = FQuat::Slerp(From.GetRotation(), To.GetRotation(), Along) * Roll;
	const FVector Middle = FMath::Lerp(From.TransformPosition(QRWakeScene::LidMiddle), To.TransformPosition(QRWakeScene::LidMiddle), Along)
		+ FVector(0.0, 0.0, double(QRSurfaceWake::LidLift(LidSeconds)));
	FlyingLid->SetWorldLocationAndRotation(Middle - Now.RotateVector(QRWakeScene::LidMiddle), Now);
}

void AQRSurfaceWake::SettleLid()
{
	if (FlyingLid) FlyingLid->DestroyComponent();
	FlyingLid = nullptr;
	if (GroundLid && bInPod)
	{
		GroundLid->SetVisibility(true);
		GroundLid->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
	GroundLid = nullptr;
}

void AQRSurfaceWake::ClimbOut(AQRCharacter* Host)
{
	Stage = EStage::Climbing;
	StageSeconds = 0.f;
	Hub->ClearPrompt();
	bPromptUp = false;
	Host->SetActorHiddenInGame(false);
	if (APlayerController* Controller = QRWakeScene::ControllerOf(Host))
	{
		// On their feet they look at the bag, or along the pod when there is none.
		const FVector At = Kit.IsValid() ? Kit->GetActorLocation() : GetActorLocation() + GetActorForwardVector() * 400.0;
		FRotator Toward = (At - Host->GetPawnViewLocation()).Rotation();
		Toward.Roll = 0.0;
		Controller->SetControlRotation(Toward);
		Controller->SetViewTargetWithBlend(Host, QRSurfaceWake::ClimbSeconds, VTBlend_EaseInOut, 2.f);
	}
	QRUISound::PlayCue(this, GetActorLocation(), TEXT("Wood_and_Door_Creak_01"), 0.25f, 0.7f);
}

void AQRSurfaceWake::Release()
{
	if (bLockHeld && Hub) Hub->SetInputLock(false, true);
	bLockHeld = false;
	AQRCharacter* Host = Sleeper.Get();
	APlayerController* Controller = QRWakeScene::ControllerOf(Host);
	if (!Controller && GetWorld()) Controller = GetWorld()->GetFirstPlayerController();
	if (bFadeHeld && Controller && Controller->PlayerCameraManager) Controller->PlayerCameraManager->StopCameraFade();
	bFadeHeld = false;
	if (bRinging && Hub) Hub->StopCue(QRWakeScene::RingCue, 0.5f);
	bRinging = false;
	if (bPromptUp && Hub) Hub->ClearPrompt();
	bPromptUp = false;

	if (bInPod)
	{
		SettleLid();
		if (Host)
		{
			Host->SetActorHiddenInGame(false);
			Host->SetCanBeDamaged(bWasDamageable);
			if (Controller && Controller->GetViewTarget() == this) Controller->SetViewTargetWithBlend(Host, 0.f);
		}
	}
	bInPod = false;
	for (const TObjectPtr<UStaticMeshComponent>& Part : Shell)
	{
		if (Part) Part->DestroyComponent();
	}
	Shell.Reset();
	for (const TObjectPtr<UParticleSystemComponent>& Puff : Smoke)
	{
		if (Puff) Puff->Deactivate();
	}
	HandleLight->SetIntensity(0.f);
	Alarm->SetIntensity(0.f);
}

void AQRSurfaceWake::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Release();
	if (!Listed.IsEmpty() && Hub) Hub->SetObjective(FText::GetEmpty());
	Super::EndPlay(EndPlayReason);
}

void AQRSurfaceWake::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AQRCharacter* Host = Sleeper.Get();
	if (!Hub || !Host)
	{
		Destroy();   // nobody left to wake; EndPlay hands everything back
		return;
	}
	const bool bDead = Host->Survival && Host->Survival->bIsDead;
	TickLid(DeltaSeconds);
	if (Stage == EStage::Out || Stage == EStage::Calling)
	{
		if (bDead) return;   // it goes on when they are back
		TickOutside(Host, DeltaSeconds);
		return;
	}
	if (bDead)
	{
		StepOut(Host);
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
	TickPod(Host, DeltaSeconds);
}

// ── Outside ──────────────────────────────────────────────────────

float AQRSurfaceWake::DayProgress() const
{
	const AQRGameState* Clock = GetWorld() ? GetWorld()->GetGameState<AQRGameState>() : nullptr;
	return Clock ? Clock->GetDayProgress() : 0.f;
}

void AQRSurfaceWake::StepOut(AQRCharacter* Host)
{
	Release();
	Stage = EStage::Out;
	StageSeconds = 0.f;
	OutSeconds = 0.f;
	SunSpot = FindSunSpot(Host);
	SetActorTickInterval(QRWakeScene::OutsideTickSeconds);
	if (bResumed || (Host->Survival && Host->Survival->bIsDead)) return;

	// The cut is found on the way out. Only with something to dress it.
	if (Host->Survival && Kit.IsValid() && UQRItemDefinition::FindById(QRWakeScene::Bandage))
	{
		Host->Survival->AddInjury(EQRInjuryType::Bleeding, EQRInjurySeverity::Minor);
	}
	// The ship taught the controls. A player who skipped it gets the ones that matter first.
	if (!bShipWasPlayed)
	{
		Hub->ShowPrompt(LOCTEXT("WakeHint", "{key:Move} Move    {key:Look} Look    {key:Interact} Interact"), QRSurfaceWake::HintSeconds);
	}
}

int32 AQRSurfaceWake::FreeRays(const FVector& Feet, const AQRCharacter* Host) const
{
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRSurfaceWakeSun), false, Host);
	Query.AddIgnoredActor(this);
	const FVector From = Feet + FVector(0.0, 0.0, 65.0);
	const float Bearing = QRSurfaceWake::SunBearingDegrees(DayProgress());
	int32 Free = 0;
	for (const float Up : QRSurfaceWake::SunRayDegrees)
	{
		FHitResult Block;
		if (!GetWorld()->LineTraceSingleByChannel(Block, From,
			From + FRotator(Up, Bearing, 0.f).Vector() * QRWakeScene::SunRayCm, ECC_Visibility, Query)) ++Free;
	}
	return Free;
}

FVector AQRSurfaceWake::FindSunSpot(const AQRCharacter* Host) const
{
	const FVector Pod = GetActorLocation();
	const float Bearing = QRSurfaceWake::SunBearingDegrees(DayProgress());
	FVector Best = Pod + FRotator(0.f, Bearing, 0.f).Vector() * QRSurfaceWake::SunRingCm[0];
	double BestScore = -1.0;
	for (const double Away : QRSurfaceWake::SunRingCm)
	{
		for (int32 Step = 0; Step < QRSurfaceWake::SunBearings; ++Step)
		{
			const float Off = 360.f * Step / QRSurfaceWake::SunBearings;
			FVector Feet;
			if (!FindFooting(Host, Pod + FRotator(0.f, Bearing + Off, 0.f).Vector() * Away, Feet)) continue;
			const double Higher = Feet.Z - Host->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Pod.Z;
			if (Higher < -60.0) continue;   // down in the creek
			const double Score = QRSurfaceWake::SunSpotScore(FreeRays(Feet, Host), FMath::Cos(FMath::DegreesToRadians(double(Off))), Higher, Away);
			if (Score <= BestScore) continue;
			BestScore = Score;
			Best = Feet;
		}
	}
	return Best;
}

void AQRSurfaceWake::ListTask(const FString& Line)
{
	if (Line == Listed) return;
	Listed = Line;
	Hub->SetObjective(FText::FromString(Line));
}

void AQRSurfaceWake::ShowBandagePrompt(const AQRCharacter* Host)
{
	int32 Holding = INDEX_NONE;
	if (const UQRHotbarComponent* Bar = Host->Hotbar)
	{
		for (int32 I = 0; I < Bar->Slots.Num() && Holding == INDEX_NONE; ++I)
		{
			const UQRItemInstance* Item = Bar->Slots[I];
			if (Item && Item->Definition && Item->Definition->ItemId == QRWakeScene::Bandage) Holding = I;
		}
	}
	const FText Line = Holding == INDEX_NONE
		? LOCTEXT("BandageFromBag", "{key:Inventory} Your things: use a bandage")
		: FText::FromString(FString::Printf(TEXT("%s{key:Hotbar%d} Bandage    {key:UseHeld} Apply"),
			bShipWasPlayed ? TEXT("You know how.  ") : TEXT(""), Holding + 1));
	Hub->ShowPrompt(Line);
	bPromptUp = true;
}

void AQRSurfaceWake::TickOutside(AQRCharacter* Host, float DeltaSeconds)
{
	TickTitle();
	if (LightSeconds >= 0.f) LightSeconds += DeltaSeconds;
	OutSeconds += DeltaSeconds;
	if (Stage == EStage::Calling)
	{
		TickCall(DeltaSeconds);
		return;
	}

	const bool bKit = !Kit.IsValid();
	if (bKit) KitSeconds = KitSeconds < 0.f ? 0.f : KitSeconds + DeltaSeconds;
	const bool bBleeding = Host->Survival && Host->Survival->HasInjury(EQRInjuryType::Bleeding);
	const bool bHasBandage = Host->Inventory && Host->Inventory->CountItem(QRWakeScene::Bandage) > 0;

	const FVector Here = Host->GetActorLocation();
	const double FromPod = FVector::Dist2D(Here, GetActorLocation());
	const bool bSunUp = QRSurfaceWake::SunIsUp(DayProgress());
	if (LightSeconds < 0.f && bSunUp)
	{
		const double FromSpot = FVector::Dist2D(Here, SunSpot);
		const int32 Free = FromPod >= QRSurfaceWake::AwayFromPodCm ? FreeRays(Here, Host) : 0;
		if (QRSurfaceWake::InDaylight(bSunUp, FromPod, FromSpot, Free)) LightSeconds = 0.f;
	}

	const QRSurfaceWake::ETask Next = QRSurfaceWake::NextTask(bKit, bBleeding, bHasBandage, LightSeconds >= 0.f);
	if (Next == QRSurfaceWake::ETask::Bandage) ShowBandagePrompt(Host);
	else if (bPromptUp)
	{
		Hub->ClearPrompt();
		bPromptUp = false;
	}
	if (bKit && QRSurfaceWake::EchoDue(bShipWasPlayed, bEchoSaid, bBleeding && bHasBandage, KitSeconds))
	{
		bEchoSaid = true;
		Hub->PlayCue(FName(TEXT("OKA_ECHO_01")));
	}

	if (QRSurfaceWake::Through(Next, FromPod, OutSeconds))
	{
		bThrough = true;
		ListTask(FString());
		if (bPromptUp) Hub->ClearPrompt();
		bPromptUp = false;
		if (UQRCodexSubsystem* Codex = GetWorld()->GetSubsystem<UQRCodexSubsystem>())
		{
			Codex->Record(FName(TEXT("CDX_EVENT_IMPACT_HOUR")), FName(TEXT("Lore")), LOCTEXT("CodexImpact", "Impact Hour"), EQRCodexDiscoveryState::Known);
		}
		Stage = EStage::Calling;
		return;
	}
	switch (Next)
	{
	case QRSurfaceWake::ETask::Kit:     ListTask(TEXT("Open the emergency kit beside the pod")); break;
	case QRSurfaceWake::ETask::Bandage: ListTask(TEXT("Stop the bleeding")); break;
	default:
		if (!bSunUp) ListTask(TEXT("Wait for the sun"));
		else ListTask(FString::Printf(TEXT("Reach daylight: open ground %s, %d m"), *QRWakeScene::CompassTo(Here, SunSpot),
			FMath::Max(5, FMath::RoundToInt32(FVector::Dist2D(Here, SunSpot) / 500.0) * 5)));
		break;
	}
}

// ── The title, the beacon, the flares ────────────────────────────

void AQRSurfaceWake::TickTitle()
{
	if (FQRPrologueSettings::GetBool(TEXT("TitleDropShown"), false)) return;
	if (!QRSurfaceWake::TitleDue(false, LightSeconds, OutSeconds, QRWorldClock::HourOfDay(DayProgress()))) return;
	// Not over a menu or a second loading screen: wait for a clear view.
	const UQRLoadingScreenSubsystem* Loading = UQRLoadingScreenSubsystem::Get(this);
	if (Hub->IsInputLocked() || Hub->IsCardShowing() || (Loading && Loading->IsLoading())) return;

	Hub->ShowCard(LOCTEXT("GameTitle", "QUIET RIFT: ENIGMA"), QRSurfaceWake::TitleSeconds, EQRCardStyle::GameTitle);
	if (!Hub->IsCardShowing()) return;   // no screen to show it on yet
	Hub->PlayCue(FName(TEXT("MUS_FirstLight")));
	FQRPrologueSettings::SetBool(TEXT("TitleDropShown"), true);
}

void AQRSurfaceWake::Answer(const FVector& From, const FText& Caption)
{
	const FVector Pod = GetActorLocation();
	const FVector Off = (From - Pod) * FVector(1.0, 1.0, 0.0);
	const FVector Where = Pod + Off.GetSafeNormal() * QRSurfaceWake::AnswerAwayCm(Off.Size());
	AQRSignalFlare::Launch(GetWorld(), Where);
	const AQRCharacter* Host = Sleeper.Get();
	Hub->ShowSubtitle(NAME_None, FText::Format(Caption,
		FText::FromString(QRWakeScene::CompassTo(Host ? Host->GetActorLocation() : Pod, Where))), 4.f);
}

void AQRSurfaceWake::TickCall(float DeltaSeconds)
{
	const bool bTitleOver = FQRPrologueSettings::GetBool(TEXT("TitleDropShown"), false);
	if (CallSeconds >= QRSurfaceWake::CallOverAt)
	{
		if (bTitleOver) Destroy();   // by night it still waits for its moment
		return;
	}
	if (Hub->IsCardShowing()) return;   // one thing at a time

	const float Before = CallSeconds;
	CallSeconds += DeltaSeconds;
	const auto Due = [&](float At) { return QRSurfaceWake::Crossed(Before, CallSeconds, At); };
	const FVector Pod = GetActorLocation();
	const AQRCharacter* Host = Sleeper.Get();
	const bool bNear = Host && FVector::Dist2D(Host->GetActorLocation(), Pod) <= QRWakeScene::HearPodCm;
	if (Due(QRSurfaceWake::BeaconLineAt) && bNear) Say(TEXT("POD_W_04"), LOCTEXT("PodBeacon", "Beacon active."));
	if (Due(QRSurfaceWake::LocatorLineAt) && bNear) Say(TEXT("POD_W_05"), LOCTEXT("PodLocator", "Survivor locator transmitting."));
	if (Due(QRSurfaceWake::PodFlareAt)) AQRSignalFlare::Launch(GetWorld(), Pod + FVector(0.0, 0.0, 90.0));
	if (Due(QRSurfaceWake::FirstAnswerAt))
	{
		// Survivors who are not of the camp yet: the people of the story's third chapter.
		const AQRNPCColonist* Nearest = nullptr;
		for (const AQRNPCColonist* One : UQRColonyActorIndex::Colonists(this))
		{
			if (!One || One->bRecruited) continue;
			if (!Nearest || FVector::DistSquared2D(One->GetActorLocation(), Pod) < FVector::DistSquared2D(Nearest->GetActorLocation(), Pod)) Nearest = One;
		}
		if (Nearest) Answer(Nearest->GetActorLocation(), LOCTEXT("AnswerNear", "[a flare answers, close by to the {0}]"));
	}
	if (Due(QRSurfaceWake::SecondAnswerAt))
	{
		const AQRFactionCamp* Nearest = nullptr;
		for (TActorIterator<AQRFactionCamp> It(GetWorld()); It; ++It)
		{
			if (!Nearest || FVector::DistSquared2D(It->GetActorLocation(), Pod) < FVector::DistSquared2D(Nearest->GetActorLocation(), Pod)) Nearest = *It;
		}
		if (Nearest) Answer(Nearest->GetActorLocation(), LOCTEXT("AnswerFar", "[and another, a long way off to the {0}]"));
	}
}

#undef LOCTEXT_NAMESPACE
