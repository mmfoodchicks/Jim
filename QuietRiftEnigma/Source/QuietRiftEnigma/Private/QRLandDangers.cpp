#include "QRLandDangers.h"
#include "QRCharacter.h"
#include "QRExposureComponent.h"
#include "QRFramePiece.h"
#include "QRLandRules.h"
#include "QRSky.h"
#include "QRSurvivalComponent.h"
#include "QRUISound.h"
#include "QRWorldGenSubsystem.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "TimerManager.h"

namespace QRLandParts
{
	constexpr float EverySeconds = 0.25f;
	constexpr double SeenM = 70.0;
	constexpr int32 MostShown = 14;
	constexpr double ScaldGapS = 0.5;

	const UQRWorldGenSubsystem* Land(const UWorld* World)
	{
		const UQRWorldGenSubsystem* Gen = World ? World->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
		return Gen && Gen->bGenerated ? Gen : nullptr;
	}

	double Share(const FName& Micro)
	{
		return Micro == FName(TEXT("SteamVents")) ? 0.55 : Micro == FName(TEXT("VentRims")) ? 0.22 : 0.0;
	}
}

bool UQRLandDangers::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UQRLandDangers::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	InWorld.GetTimerManager().SetTimer(Beat, this, &UQRLandDangers::Look, QRLandParts::EverySeconds, /*bLoop*/ true);
}

void UQRLandDangers::Deinitialize()
{
	if (UWorld* World = GetWorld()) World->GetTimerManager().ClearTimer(Beat);
	Shown.Reset();
	Super::Deinitialize();
}

double UQRLandDangers::Clock(const UWorld* World)
{
	if (!World) return 0.0;
	const AGameStateBase* State = World->GetGameState();
	return State ? State->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
}

// ── What the ground does ─────────────────────────────────────────

FQRDangers UQRLandDangers::At(const UWorld* World, const FVector& Here)
{
	FQRDangers What;
	const UQRWorldGenSubsystem* Land = QRLandParts::Land(World);
	if (!Land) return What;
	for (const FQRPOIPlacement& Place : Land->POIPlacements)
	{
		const bool bIce = Place.ArchetypeId == FName(TEXT("IceTunnel"));
		if (!bIce && Place.ArchetypeId != FName(TEXT("FloodedSinkhole"))) continue;
		const double GapM = FVector::Dist2D(Place.WorldLocation, Here) / 100.0;
		if (bIce) What.Cold = FMath::Max(What.Cold, float(QRLand::IceCold * QRLand::Fade(GapM, QRLand::IceM)));
		else What.Air = FMath::Max(What.Air, float(QRLand::SinkAir * QRLand::Fade(GapM, QRLand::SinkM)));
	}
	if (Land->GetCellAt(Here).MicroBiome == FName(TEXT("IceCaves"))) What.Cold = FMath::Max(What.Cold, float(QRLand::IceCountryCold));
	return What;
}

QRLand::EPull UQRLandDangers::Pull(const UObject* Context, const FVector& Here)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;
	QRLand::EPull Most = QRSky::Jams(Context) ? QRLand::EPull::Some : QRLand::EPull::None;
	if (const UQRWorldGenSubsystem* Land = QRLandParts::Land(World))
	{
		const FQRWorldCell Cell = Land->GetCellAt(Here);
		if (Cell.MicroBiome == FName(TEXT("IronBasalt"))) return QRLand::EPull::Full;
		if (Cell.MacroBiome == FName(TEXT("MagneticRidges"))) Most = QRLand::EPull::Some;
	}
	return Most;
}

// ── Vents ────────────────────────────────────────────────────────

void UQRLandDangers::Gather(const FVector& Round, double ReachM, TArray<QRLand::FVent>& Out)
{
	const UQRWorldGenSubsystem* Land = QRLandParts::Land(GetWorld());
	if (!Land) return;
	if (FieldsFrom != Land->POIPlacements.Num())
	{
		FieldsFrom = Land->POIPlacements.Num();
		Fields.Reset();
		for (const FQRPOIPlacement& Place : Land->POIPlacements)
			if (Place.ArchetypeId == FName(TEXT("ThermalVentField")))
				Fields.Add(FVector2D(Place.WorldLocation.X, Place.WorldLocation.Y) / 100.0);
	}
	const FVector2D Me = FVector2D(Round.X, Round.Y) / 100.0;
	auto Take = [&Out, &Me, ReachM](const QRLand::FVent& V)
	{
		if (FVector2D::DistSquared(Me, FVector2D(V.X, V.Y)) < ReachM * ReachM) Out.Add(V);
	};
	for (const FVector2D& Field : Fields)
	{
		if (FVector2D::Distance(Field, Me) > ReachM + QRLand::FieldOutM) continue;
		for (int32 Row = 0; Row < QRLand::FieldVents; ++Row) Take(QRLand::InField(Field.X, Field.Y, Row));
	}
	const int32 FromX = FMath::FloorToInt32((Me.X - ReachM) / QRLand::CellM), ToX = FMath::FloorToInt32((Me.X + ReachM) / QRLand::CellM);
	const int32 FromY = FMath::FloorToInt32((Me.Y - ReachM) / QRLand::CellM), ToY = FMath::FloorToInt32((Me.Y + ReachM) / QRLand::CellM);
	for (int32 CX = FromX; CX <= ToX; ++CX)
	for (int32 CY = FromY; CY <= ToY; ++CY)
	{
		// The country is asked at the vent itself, so its rim is the same for all.
		QRLand::FVent V;
		if (!QRLand::InCell(CX, CY, 0.55, V)) continue;
		const double Share = QRLandParts::Share(Land->GetCellAt(FVector(V.X * 100.0, V.Y * 100.0, 0.0)).MicroBiome);
		if (Share > 0.0 && QRLand::InCell(CX, CY, Share, V)) Take(V);
	}
}

bool UQRLandDangers::FindGround(const QRLand::FVent& Vent, double NearZ, FVector& Out, bool& bCapped) const
{
	const FVector Over(Vent.X * 100.0, Vent.Y * 100.0, NearZ + 1500.0);
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByObjectType(Hit, Over, Over - FVector(0.0, 0.0, 4500.0), FCollisionObjectQueryParams(ECC_WorldStatic),
		FCollisionQueryParams(SCENE_QUERY_STAT(QRVentGround), false))) return false;
	Out = Hit.ImpactPoint;
	bCapped = Hit.GetActor() && Hit.GetActor()->IsA<AQRFramePiece>();
	return true;
}

void UQRLandDangers::Scald(AQRCharacter& Person, double Now)
{
	if (!Person.Survival || Person.Survival->bIsDead) return;
	TArray<QRLand::FVent> Round;
	const FVector Here = Person.GetActorLocation();
	Gather(Here, QRLand::WarnM, Round);
	for (const QRLand::FVent& V : Round)
	{
		const QRLand::EPhase Phase = QRLand::PhaseAt(V, Now);
		if (Phase == QRLand::EPhase::Quiet) continue;
		FVector Ground;
		bool bCapped = false;
		if (!FindGround(V, Here.Z, Ground, bCapped) || bCapped || FMath::Abs(Ground.Z - Here.Z) > 350.0) continue;
		const double GapM = FVector::Dist2D(Ground, Here) / 100.0;
		if (Phase == QRLand::EPhase::Hiss)
		{
			double& Last = Told.FindOrAdd(&Person, -1000.0);
			if (Now - Last < 90.0) continue;
			Last = Now;
			Person.NotifyHUD(NSLOCTEXT("QR", "VentHiss", "The ground hisses. Steam will blast out here in a moment: step away, and cross between two blasts."),
				EQRNote::Refused);
		}
		else if (const double Harm = QRLand::HarmAt(GapM); Harm > 0.0)
		{
			Person.Survival->ApplyDamage(float(Harm * QRLandParts::ScaldGapS), EQRInjuryType::Burn, nullptr);
			return;   // one blast at a time
		}
	}
}

void UQRLandDangers::Look()
{
	UWorld* World = GetWorld();
	if (!World || !QRLandParts::Land(World)) return;
	const double Now = Clock(World);
	// Every other beat, so a blast does not flicker over the screen.
	if (World->GetNetMode() != NM_Client && FMath::FloorToInt64(Now / QRLandParts::ScaldGapS) !=
		FMath::FloorToInt64((Now - QRLandParts::EverySeconds) / QRLandParts::ScaldGapS))
	{
		for (auto It = World->GetPlayerControllerIterator(); It; ++It)
			if (AQRCharacter* Person = It->Get() ? Cast<AQRCharacter>(It->Get()->GetPawn()) : nullptr) Scald(*Person, Now);
	}
	if (World->GetNetMode() != NM_DedicatedServer) Show(Now);
}

void UQRLandDangers::Show(double Now)
{
	const APlayerController* Mine = GetWorld()->GetFirstPlayerController();
	const APawn* Me = Mine ? Mine->GetPawn() : nullptr;
	TArray<QRLand::FVent> Round;
	if (Me) Gather(Me->GetActorLocation(), QRLandParts::SeenM, Round);
	const FVector2D Here = Me ? FVector2D(Me->GetActorLocation().X, Me->GetActorLocation().Y) / 100.0 : FVector2D::ZeroVector;
	Round.Sort([&Here](const QRLand::FVent& A, const QRLand::FVent& B)
	{
		return FVector2D::DistSquared(Here, FVector2D(A.X, A.Y)) < FVector2D::DistSquared(Here, FVector2D(B.X, B.Y));
	});
	if (Round.Num() > QRLandParts::MostShown) Round.SetNum(QRLandParts::MostShown);

	const double Local = GetWorld()->GetTimeSeconds();
	for (const QRLand::FVent& V : Round)
	{
		FShown* One = Shown.Find(V.Id);
		if (!One)
		{
			FShown Fresh;
			if (!FindGround(V, Me->GetActorLocation().Z, Fresh.Ground, Fresh.bCapped)) continue;
			if (UParticleSystem* Steam = Fresh.bCapped ? nullptr : LoadObject<UParticleSystem>(nullptr,
				TEXT("/Game/Polar/Particles/P_Steam.P_Steam"), nullptr, LOAD_NoWarn | LOAD_Quiet))
				Fresh.Plume = UGameplayStatics::SpawnEmitterAtLocation(this, Steam, Fresh.Ground, FRotator::ZeroRotator, FVector(0.5), /*bAutoDestroy*/ false);
			One = &Shown.Add(V.Id, Fresh);
		}
		One->LastNear = Local;
		const QRLand::EPhase Phase = QRLand::PhaseAt(V, Now);
		if (One->bCapped || One->Phase == static_cast<unsigned char>(Phase)) continue;
		One->Phase = static_cast<unsigned char>(Phase);
		if (UParticleSystemComponent* Plume = One->Plume.Get())
			Plume->SetWorldScale3D(Phase == QRLand::EPhase::Burst ? FVector(2.2, 2.2, 3.4) : FVector(Phase == QRLand::EPhase::Hiss ? 0.9 : 0.5));
		if (Phase == QRLand::EPhase::Hiss) QRUISound::PlayCue(this, One->Ground, TEXT("Whoosh_4-1"), 0.35f, 1.7f);
		else if (Phase == QRLand::EPhase::Burst) QRUISound::PlayCue(this, One->Ground, TEXT("Fire_Whoosh_2-15"), 0.8f, 0.75f);
	}
	// Left behind. A little later, so the rim of sight does not flicker; a
	// capped one too, in case the floor over it is taken away.
	for (auto It = Shown.CreateIterator(); It; ++It)
	{
		if (Local - It.Value().LastNear < 3.0) continue;
		if (UParticleSystemComponent* Plume = It.Value().Plume.Get()) Plume->DestroyComponent();
		It.RemoveCurrent();
	}
	for (auto It = Told.CreateIterator(); It; ++It) if (!It.Key().IsValid()) It.RemoveCurrent();
}
