#include "QRRemnantSite.h"
#include "QRCharacter.h"
#include "QRCollisionCheck.h"
#include "QRCrashClearing.h"
#include "QRGameMode.h"
#include "QRItemCatalog.h"
#include "QRItemDefinition.h"
#include "QRMeshFit.h"
#include "QRRemnantLayout.h"
#include "QRResearchComponent.h"
#include "QRUISound.h"
#include "QRWorldGenSubsystem.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Volume.h"
#include "Materials/MaterialInterface.h"
#include "Particles/ParticleSystemComponent.h"
#include "TimerManager.h"

// How a Remnant site is put up, put away, and what it looks and sounds like.
// Every machine does this for itself from the same plan; only the heights of
// the ground come from the server. What it does is in QRRemnantSite.cpp.

namespace QRRemnantLook
{
	using namespace QRRemnant;

	constexpr float LookSeconds = 2.0f, BeatSeconds = 0.25f;
	constexpr int32 StonesAFrame = 16;
	constexpr int32 MeasureTries = 5;            // two seconds apart, then the middle's height is taken
	constexpr float LidSeconds = 1.8f;
	constexpr double ThingCm = 46.0;

	// Everything a design looks like that is no stone. Ours.
	struct FTone { FLinearColor Glow; const TCHAR* Mesh; float EyeAcross; };
	static const FTone& ToneOf(EDesign D)
	{
		static const FTone Tones[] =
		{
			{ FLinearColor(0.35f, 0.85f, 1.00f), TEXT("/Game/Meshes/Remnant/SM_REM_STR_SignalSpire"), 190.0f },
			{ FLinearColor(1.00f, 0.50f, 0.15f), TEXT("/Game/Meshes/Remnant/SM_REM_STR_PowerCore"), 140.0f },
			{ FLinearColor(0.65f, 0.85f, 1.00f), TEXT("/Game/Meshes/Remnant/SM_REM_STR_DataArchive"), 140.0f },
			{ FLinearColor(0.70f, 0.40f, 1.00f), TEXT("/Game/Meshes/Remnant/SM_REM_STR_ResonanceChamber"), 140.0f },
		};
		static_assert(UE_ARRAY_COUNT(Tones) == int32(EDesign::Count), "one look per design");
		return Tones[int32(D)];
	}

	// How it breathes: seconds between two pulses, the light at a pulse and how
	// loud and how high the tone is.
	struct FBreath { float Every, Light, Loud, Pitch; };
	constexpr FBreath BreathOf(EWake W)
	{
		return W == EWake::Dormant ? FBreath{8.0f, 900.0f, 0.18f, 0.42f} : W == EWake::Warm ? FBreath{5.0f, 5000.0f, 0.32f, 0.5f} :
			W == EWake::Active ? FBreath{3.0f, 14000.0f, 0.5f, 0.6f} : W == EWake::Overclock ? FBreath{0.9f, 30000.0f, 0.7f, 0.85f} :
			FBreath{0.0f, 0.0f, 0.0f, 1.0f};
	}

	static const FLinearColor StoneTones[] =
	{
		FLinearColor(0.21f, 0.20f, 0.19f), FLinearColor(0.045f, 0.045f, 0.055f), FLinearColor(0.35f, 0.85f, 1.00f),
	};
	static_assert(UE_ARRAY_COUNT(StoneTones) == int32(EMatter::Count), "one tone per matter");

	static UStaticMesh* MeshOfItem(FName ItemId)
	{
		const UQRItemDefinition* Def = UQRItemDefinition::FindById(ItemId);
		UStaticMesh* Shape = Def ? Def->WorldMesh.LoadSynchronous() : nullptr;
		const FString Path = Shape ? FString() : FQRItemCatalog::PreferredMeshPath(ItemId);
		return Path.IsEmpty() ? Shape : LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	template <typename T>
	static void Drop(TArray<TObjectPtr<T>>& Parts)
	{
		for (const TObjectPtr<T>& Part : Parts) if (Part) Part->DestroyComponent();
		Parts.Reset();
	}
}

AQRRemnantSite::AQRRemnantSite()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;   // LookAround switches it
	bReplicates = true;
	bAlwaysRelevant = true;                           // four a world, and they seldom change
	SetReplicatingMovement(false);
	SetNetUpdateFrequency(4.0f);

	// Nothing here ever moves the actor: what stands on static ground is no
	// moving base for a guest who walks on it.
	USceneComponent* Middle = CreateDefaultSubobject<USceneComponent>(TEXT("Middle"));
	SetRootComponent(Middle);
	Middle->SetMobility(EComponentMobility::Static);

	StructureMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StructureMesh"));
	StructureMesh->SetupAttachment(Middle);
	StructureMesh->SetCollisionProfileName(TEXT("BlockAll"));

	PulseLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("PulseLight"));
	PulseLight->SetupAttachment(Middle);
	PulseLight->SetRelativeLocation(FVector(0.0, 0.0, 420.0));
	PulseLight->SetIntensity(0.0f);
	PulseLight->SetAttenuationRadius(3200.0f);
	PulseLight->SetCastShadows(false);

	EyeBall = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Eye"));
	EyeBall->SetupAttachment(Middle);
	EyeBall->SetCanEverAffectNavigation(false);
	EyeBall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	EyeBall->SetVisibility(false);

	// What rises when a spot opens. Made here because guests can stand on them:
	// a part that moves needs the same name on every machine.
	for (int32 I = 0; I < int32(QRRemnant::ESpot::Count); ++I)
	{
		UStaticMeshComponent* Lid = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Lid_%d"), I));
		Lid->SetupAttachment(Middle);
		Lid->SetCanEverAffectNavigation(false);
		Lid->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Lids.Add(Lid);
	}
}

void AQRRemnantSite::BeginPlay()
{
	Super::BeginPlay();
	Register(true);
	if (HasAuthority())
	{
		const UQRWorldGenSubsystem* Land = GetWorld()->GetSubsystem<UQRWorldGenSubsystem>();
		// "Remnant_02" is site 2. One placed by hand counts by its design.
		const FString Name = SiteId.ToString();
		const int32 Number = Name.StartsWith(TEXT("Remnant_")) ? FCString::Atoi(*Name.RightChop(8)) : int32(Kind);
		Seed = FMath::Max(1u, QRRemnant::SeedOf(Land ? Land->WorldSeed : 0, Number));
		FirstHold(Land ? Land->WorldSeed : 0, Number);
	}
	Shown = WakeState;
	OnRep_Design();
	ShowState();
	GetWorldTimerManager().SetTimer(LookTimer, this, &AQRRemnantSite::LookAround, QRRemnantLook::LookSeconds,
		/*bLoop*/ true, FMath::FRandRange(0.2f, QRRemnantLook::LookSeconds));
}

void AQRRemnantSite::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Register(false);
	GetWorldTimerManager().ClearTimer(LookTimer);
	Super::EndPlay(EndPlayReason);
}

const QRRemnant::FPlan* AQRRemnantSite::GetPlan()
{
	if (!Plan.IsValid() && Seed != 0)
		Plan = MakeShared<QRRemnant::FPlan>(QRRemnant::Draw(GetDesign(), Seed));
	return Plan.Get();
}

float AQRRemnantSite::GroundAt(int32 Foot) const
{
	return Ground.IsValidIndex(Foot) ? float(Ground[Foot]) : 0.0f;
}

double AQRRemnantSite::SharedClock() const
{
	const AGameStateBase* State = GetWorld()->GetGameState();
	return State ? State->GetServerWorldTimeSeconds() : double(GetWorld()->GetTimeSeconds());
}

// ── Near or far ──────────────────────────────────────────────────

// The nearest player this machine has: a guest only itself, the host everybody.
double AQRRemnantSite::NearestCm() const
{
	double Best = 1.0e12;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		const APawn* Who = PC ? PC->GetPawn() : nullptr;
		if (Who) Best = FMath::Min(Best, FVector::Dist2D(Who->GetActorLocation(), GetActorLocation()));
	}
	return Best;
}

void AQRRemnantSite::LookAround()
{
	using namespace QRRemnant;
	const double Away = NearestCm();
	if (HasAuthority())
	{
		if (const AQRGameMode* Mode = Game())
		{
			const double Now = Mode->GetTotalGameHours();
			const auto Waits = [Now](double Since, double Hours)
				{ return static_cast<uint8>(FMath::Clamp(FMath::CeilToInt32(Since + Hours - Now), 0, 255)); };
			StudyWaits = LastStudyGameHour < 0.0f ? 0 : Waits(LastStudyGameHour, StudyCooldownGameHours);
			SpeakWaits = Waits(SpokenHours, SpeakEveryHours);
			bAsked = Mode->Research && Mode->Research->IsTechUnlocked(FName(ANSI_TO_TCHAR(HeartNode)));
			bGauged = Mode->Research && Mode->Research->IsTechUnlocked(FName(ANSI_TO_TCHAR(GaugeNode)));
		}
		bPowerNear = PowerWithin(PowerNearCm, GetActorLocation()) > 0;
		if (!IsActorTickEnabled()) { PassTime(0.0f); UpdateOpen(); }
		if (Away < BuildCm && Ground.IsEmpty()) MeasureGround();
		TendHold(Away, QRRemnantLook::LookSeconds);
	}
	const FPlan* P = GetPlan();
	if (bStanding && Away > DropCm) PutAway();
	else if (!bStanding && Away < BuildCm && P && Ground.Num() >= P->FootCount)
	{
		bStanding = true;
		Raised = 0;
	}
	const bool bNear = Away < LiveCm, bRising = bStanding && P && Raised < P->StoneCount;
	if (!bNear && HasAuthority()) Busy.Reset();
	if (IsActorTickEnabled() == (bNear || bRising)) return;
	SetActorTickEnabled(bNear || bRising);
	ShowState();
}

void AQRRemnantSite::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const QRRemnant::FPlan* P = Plan.Get();
	if (bStanding && P && Raised < P->StoneCount) RaiseSome();
	if (HasAuthority())
	{
		Beat += DeltaTime;
		if (Beat >= QRRemnantLook::BeatSeconds)
		{
			LiveBeat(Beat);
			Beat = 0.0f;
		}
		if (!Busy.IsEmpty()) WorkOn(DeltaTime);
	}
	if (bStanding) MoveLids(DeltaTime);
	if (GetNetMode() != NM_DedicatedServer) Dress(DeltaTime);
}

// ── Putting it up ────────────────────────────────────────────────

bool AQRRemnantSite::GroundUnder(double X, double Y, double& OutZ) const
{
	const double Here = GetActorLocation().Z;
	FCollisionObjectQueryParams Kinds;
	Kinds.AddObjectTypesToQuery(ECC_WorldStatic);
	Kinds.AddObjectTypesToQuery(ECC_WorldDynamic);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(QRRemnantGround), /*bTraceComplex*/ false, this);
	TArray<FHitResult> Hits;
	GetWorld()->LineTraceMultiByObjectType(Hits, FVector(X, Y, Here + 6000.0), FVector(X, Y, Here - 6000.0), Kinds, Query);
	// Real ground if there is any, else whatever carries somebody; of several
	// floors the one nearest to the height of the middle.
	bool bReal = false, bAny = false;
	double Real = 0.0, Any = 0.0;
	for (const FHitResult& Hit : Hits)
	{
		const AActor* What = Hit.GetActor();
		const UPrimitiveComponent* Floor = Hit.GetComponent();
		if (!What || !Floor || What->IsA<AVolume>() || What->IsA<APawn>() || Hit.ImpactNormal.Z < 0.3
			|| Floor->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block) continue;
		const double Z = Hit.ImpactPoint.Z;
		const AQRCrashClearing* Clearing = Cast<AQRCrashClearing>(What);
		const bool bGround = (Clearing && Clearing->IsTerrain(Floor)) || What->IsA<AStaticMeshActor>() || What->IsA<ABrush>()
			|| What->GetClass()->GetName().Contains(TEXT("Landscape"));
		if (bGround && (!bReal || FMath::Abs(Z - Here) < FMath::Abs(Real - Here))) { Real = Z; bReal = true; }
		if (!bAny || FMath::Abs(Z - Here) < FMath::Abs(Any - Here)) { Any = Z; bAny = true; }
	}
	OutZ = bReal ? Real : Any;
	return bReal || bAny;
}

FVector AQRRemnantSite::WayIn() const
{
	const FVector Flat = GetActorTransform().TransformPositionNoScale(FVector(3300.0, 0.0, 0.0));
	double Z = Flat.Z;
	GroundUnder(Flat.X, Flat.Y, Z);
	return FVector(Flat.X, Flat.Y, Z);
}

bool AQRRemnantSite::MeasureGround()
{
	using namespace QRRemnant;
	const FPlan* P = GetPlan();
	if (!P) return false;
	static const FVector2D Around[] = { {0.0, 0.0}, {1.0, 0.0}, {-1.0, 0.0}, {0.0, 1.0}, {0.0, -1.0} };
	const FTransform Here = GetActorTransform();
	TArray<int16> Heights;
	Heights.Reserve(P->FootCount + 1);
	for (int32 I = 0; I < P->FootCount; ++I)
	{
		const FFoot& F = P->Feet[I];
		double Best = 0.0;
		const int32 Points = F.Seat == ESeat::Middle ? 1 : int32(UE_ARRAY_COUNT(Around));
		for (int32 K = 0; K < Points; ++K)
		{
			const FVector At = Here.TransformPositionNoScale(FVector(F.X + Around[K].X * F.Reach, F.Y + Around[K].Y * F.Reach, 0.0));
			double Z = Here.GetLocation().Z;
			if (!GroundUnder(At.X, At.Y, Z))
			{
				// The land may still be loading.
				if (MeasuredTimes < QRRemnantLook::MeasureTries) { ++MeasuredTimes; return false; }
				Z = Here.GetLocation().Z;
			}
			const double Up = Z - Here.GetLocation().Z;
			if (K == 0 || (F.Seat == ESeat::Lowest ? Up < Best : Up > Best)) Best = Up;
		}
		Heights.Add(static_cast<int16>(FMath::Clamp(FMath::RoundToInt32(Best), -30000, 30000)));
	}
	// One more: under the relay, or what a garrison keeps in its place.
	const double Out = P->BodyReach + RelayOut;
	const FVector Relay = Here.TransformPositionNoScale(FVector(Out * Cos(RelayTurn), Out * Sin(RelayTurn), 0.0));
	double RelayZ = Here.GetLocation().Z;
	GroundUnder(Relay.X, Relay.Y, RelayZ);
	Heights.Add(static_cast<int16>(FMath::Clamp(FMath::RoundToInt32(RelayZ - Here.GetLocation().Z), -30000, 30000)));
	Ground = MoveTemp(Heights);
	ForceNetUpdate();
	return true;
}

UMaterialInterface* AQRRemnantSite::StuffOf(int32 Matter) const
{
	return Stuff.IsValidIndex(Matter) ? Stuff[Matter].Get() : nullptr;
}

void AQRRemnantSite::Wear(UStaticMeshComponent* Part, int32 Matter) const
{
	if (UMaterialInterface* Skin = StuffOf(Matter)) Part->SetMaterial(0, Skin);
	else QRMeshFit::Paint(Part, Matter == int32(QRRemnant::EMatter::Glow) ? QRRemnantLook::ToneOf(GetDesign()).Glow
		: QRRemnantLook::StoneTones[Matter]);
}

UStaticMeshComponent* AQRRemnantSite::Raise(const QRRemnant::FStone& Stone)
{
	const bool bLid = Stone.Lid >= 0;
	UStaticMeshComponent* Part = bLid ? Lids[Stone.Lid].Get() : NewObject<UStaticMeshComponent>(this);
	if (!Part) return nullptr;
	if (!bLid)
	{
		Part->SetMobility(EComponentMobility::Static);
		Part->SetupAttachment(GetRootComponent());
	}
	Part->SetStaticMesh(Box);
	Part->SetRelativeTransform(FTransform(FRotator(Stone.Pitch, Stone.Yaw, 0.0),
		FVector(Stone.X, Stone.Y, Stone.Z + GroundAt(Stone.Foot)), FVector(Stone.DX, Stone.DY, Stone.DZ) / 100.0));
	Part->SetGenerateOverlapEvents(false);
	if (Stone.bSolid) Part->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	else Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (!bLid) Part->SetCanEverAffectNavigation(Stone.bSolid);
	Part->SetCastShadow(Stone.bSolid);
	Wear(Part, int32(Stone.Matter));
	if (!bLid) Part->RegisterComponent();
	return Part;
}

void AQRRemnantSite::RaiseSome()
{
	const QRRemnant::FPlan* P = Plan.Get();
	if (!Box) Box = QRMeshFit::Cube();
	if (!P || !Box) return;
	const int32 End = FMath::Min(Raised + QRRemnantLook::StonesAFrame, P->StoneCount);
	for (; Raised < End; ++Raised) Stones.Add(Raise(P->Stones[Raised]));
	if (Raised >= P->StoneCount)
	{
		Furnish();
		for (int32 I = 0; I < int32(QRRemnant::ESpot::Count); ++I) LidUp[I] = IsOpen(QRRemnant::ESpot(I)) ? 1.0f : 0.0f;
		MoveLids(0.0f);
		ShowState();
		OnRep_Look();
	}
}

// Everything in it that is no stone.
void AQRRemnantSite::Furnish()
{
	using namespace QRRemnant;
	const FPlan* P = Plan.Get();
	const FDesign& D = Of(GetDesign());
	const QRRemnantLook::FTone& Tone = QRRemnantLook::ToneOf(GetDesign());
	if (UStaticMesh* Ball = QRMeshFit::Mesh(TEXT("/Engine/BasicShapes/Sphere")))
	{
		EyeBall->SetStaticMesh(Ball);
		EyeBall->SetRelativeLocation(FVector(0.0, 0.0, P->EyeUp + GroundAt(0)));
		EyeBall->SetRelativeScale3D(FVector(Tone.EyeAcross / 100.0));
	}
	UStaticMesh* Drum = QRCollisionCheck::BlocksPawns(StructureMesh->GetStaticMesh()) ? nullptr : QRMeshFit::Mesh(TEXT("/Engine/BasicShapes/Cylinder"));
	if (Drum)
	{
		// The mesh came without its hulls: a drum nobody sees is its body.
		Core = NewObject<UStaticMeshComponent>(this);
		Core->SetMobility(EComponentMobility::Static);
		Core->SetupAttachment(GetRootComponent());
		Core->SetStaticMesh(Drum);
		Core->SetRelativeTransform(FTransform(FRotator::ZeroRotator, FVector(0.0, 0.0, P->BodyHigh * 0.5),
			FVector(P->BodyReach * 1.6, P->BodyReach * 1.6, P->BodyHigh) / 100.0));
		Core->SetCollisionProfileName(TEXT("BlockAll"));
		Core->SetVisibility(false);
		Core->RegisterComponent();
	}
	if (GetNetMode() == NM_DedicatedServer) return;

	for (int32 I = 0; I < int32(ESpot::Count); ++I)
	{
		UStaticMeshComponent* Thing = nullptr;
		UPointLightComponent* Light = nullptr;
		const FSpotAt& S = P->Spots[I];
		if (S.bThere)
		{
			const FVector At(S.X, S.Y, S.Z + GroundAt(S.Foot));
			if (UStaticMesh* Shape = QRRemnantLook::MeshOfItem(FName(ANSI_TO_TCHAR(LootOf(GetDesign(), ESpot(I)).Things[0].Item))))
			{
				const FBox Size = Shape->GetBoundingBox();
				const double Scale = FMath::Clamp(QRRemnantLook::ThingCm / FMath::Max(1.0, Size.GetSize().GetMax()), 0.1, 4.0);
				const FRotator Facing(0.0, S.Yaw, 0.0);
				Thing = NewObject<UStaticMeshComponent>(this);
				Thing->SetupAttachment(GetRootComponent());
				Thing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Thing->SetCanEverAffectNavigation(false);
				Thing->SetStaticMesh(Shape);
				Thing->SetRelativeTransform(FTransform(Facing, At - Facing.RotateVector(Size.GetCenter() * Scale), FVector(Scale)));
				Thing->RegisterComponent();
			}
			Light = NewObject<UPointLightComponent>(this);
			Light->SetupAttachment(GetRootComponent());
			Light->SetRelativeLocation(At + FVector(0.0, 0.0, 55.0));
			Light->SetIntensity(700.0f);
			Light->SetAttenuationRadius(420.0f);
			Light->SetLightColor(Tone.Glow);
			Light->SetCastShadows(false);
			Light->RegisterComponent();
		}
		Things.Add(Thing);
		SpotLights.Add(Light);
	}

	// The danger can be seen: mist in the cell, vapour or a haze over the pit.
	const auto Mist = [&](ESpot Spot, const FPull& Danger, double Size)
	{
		const FSpotAt& S = P->Spots[int32(Spot)];
		if (!S.bThere || !Any(Danger)) return;
		const TCHAR* Which = Danger.Heat > 0.0f ? TEXT("P_Steam") : Danger.Taint > 0.0f || Danger.Rad > 0.0f
			? TEXT("P_Indoor_Myst_Yellow") : TEXT("P_Indoor_Myst_Blue");
		if (UParticleSystemComponent* Cloud = QRMeshFit::Emit(GetRootComponent(), Which,
			FVector(S.X, S.Y, 30.0 + GroundAt(S.Foot)), FRotator::ZeroRotator, Size)) Mists.Add(Cloud);
	};
	Mist(ESpot::Cell, D.Cell, 0.6);
	Mist(ESpot::Pit, D.Pit, 1.0);
	for (int32 I = 0; I < P->VentCount; ++I)
	{
		UParticleSystemComponent* Jet = QRMeshFit::Emit(GetRootComponent(), TEXT("P_Steam"),
			FVector(P->Vents[I].X, P->Vents[I].Y, 12.0 + GroundAt(P->Vents[I].Foot)), FRotator::ZeroRotator, 1.3);
		if (Jet) Jet->SetActive(false);
		VentJets.Add(Jet);
	}
	VentsOn = 0;
}

void AQRRemnantSite::PutAway()
{
	bStanding = false;
	Raised = 0;
	// The lids belong to the actor and stay; the rest goes.
	for (const TObjectPtr<UStaticMeshComponent>& Lid : Lids)
	{
		Stones.Remove(Lid);
		Lid->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Lid->SetStaticMesh(nullptr);
	}
	QRRemnantLook::Drop(Stones);
	QRRemnantLook::Drop(Things);
	QRRemnantLook::Drop(SpotLights);
	QRRemnantLook::Drop(Mists);
	QRRemnantLook::Drop(VentJets);
	QRRemnantLook::Drop(HoldParts);
	if (HoldLight) HoldLight->DestroyComponent();
	HoldLight = nullptr;
	HoldShown = -1;
	if (Core) Core->DestroyComponent();
	Core = nullptr;
	EyeBall->SetVisibility(false);
	EyeBall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

// ── What it shows ────────────────────────────────────────────────

void AQRRemnantSite::ApplyDesignVisual()
{
	const QRRemnantLook::FTone& Tone = QRRemnantLook::ToneOf(GetDesign());
	UStaticMesh* Shape = QRMeshFit::Mesh(Tone.Mesh);
	if (!Shape) return;
	if (StructureMesh->GetStaticMesh() != Shape) StructureMesh->SetStaticMesh(Shape);
	// The stones wear what the thing in the middle is made of.
	Stuff.Reset();
	Stuff.SetNum(int32(QRRemnant::EMatter::Count));
	for (const FStaticMaterial& Slot : Shape->GetStaticMaterials())
	{
		const FString Called = Slot.MaterialSlotName.ToString();
		const int32 Matter = Called.Contains(TEXT("Glow")) ? int32(QRRemnant::EMatter::Glow) :
			Called.Contains(TEXT("Dark")) ? int32(QRRemnant::EMatter::Dark) :
			Called.Contains(TEXT("Stone")) ? int32(QRRemnant::EMatter::Stone) : INDEX_NONE;
		if (Matter != INDEX_NONE && !Stuff[Matter]) Stuff[Matter] = Slot.MaterialInterface;
	}
}

void AQRRemnantSite::OnRep_Design()
{
	// Kind and seed come together; a guest may get them one after the other.
	Plan.Reset();
	if (bStanding) PutAway();
	ApplyDesignVisual();
}

void AQRRemnantSite::OnRep_State()
{
	if (Shown != WakeState)
	{
		const bool bUp = QRRemnant::Of(GetWake()).Danger > QRRemnant::Of(QRRemnant::WakeOf(int32(Shown))).Danger;
		Shown = WakeState;
		Sound(TEXT("Magical_Interface_8-1"), 0.9f, bUp ? 0.55f : 0.35f);
		if (GetWake() == QRRemnant::EWake::Dead) Sound(TEXT("Explosion_Medium_2-1"), 1.0f, 0.4f);
		if (GetWake() == QRRemnant::EWake::Overclock) Sound(TEXT("Explosion_Medium_2-1"), 0.6f, 0.5f);
		OnWakeStateChanged.Broadcast(WakeState);
	}
	ShowState();
}

void AQRRemnantSite::ShowState()
{
	using namespace QRRemnant;
	const FPlan* P = Plan.Get();
	const EWake W = GetWake();
	const FLinearColor Glow = QRRemnantLook::ToneOf(GetDesign()).Glow;
	PulseLight->SetLightColor(W == EWake::Overclock ? FMath::Lerp(Glow, FLinearColor(1.0f, 0.22f, 0.12f), 0.7f) : Glow);
	// From afar it does not breathe, but its light can be seen.
	if (!IsActorTickEnabled()) PulseLight->SetIntensity(QRRemnantLook::BreathOf(W).Light * 0.5f);
	if (!P || !bStanding || Raised < P->StoneCount) return;
	for (int32 I = 0; I < P->StoneCount && Stones.IsValidIndex(I); ++I)
		if (P->Stones[I].Matter == EMatter::Glow && Stones[I])
			Stones[I]->SetVisibility(W != EWake::Dead && (W != EWake::Dormant || P->Stones[I].bAlways));
	for (const TObjectPtr<UParticleSystemComponent>& Cloud : Mists)
		if (Cloud) Cloud->SetActive(Of(W).Danger > 0.0f);
	const bool bEye = Awake(W) && EyeBall->GetStaticMesh();
	EyeBall->SetVisibility(bEye);
	if (bEye) EyeBall->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	else EyeBall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OnRep_Look();
}

void AQRRemnantSite::OnRep_Look()
{
	using namespace QRRemnant;
	if (!bStanding) return;
	for (int32 I = 0; I < int32(ESpot::Count); ++I)
	{
		const bool bHere = !IsTaken(ESpot(I));
		if (Things.IsValidIndex(I) && Things[I]) Things[I]->SetVisibility(bHere);
		if (SpotLights.IsValidIndex(I) && SpotLights[I]) SpotLights[I]->SetVisibility(bHere && GetWake() != EWake::Dead);
	}
	ShowHold();
	// Nobody near enough to see it move.
	if (!IsActorTickEnabled()) MoveLids(100.0f);
	if (!EyeBall->GetStaticMesh()) return;
	const int32 Skin = bEyeOpen && !bEyeBlind ? 1 : 0;
	if (Skin == EyeSkin) return;
	if (Skin == 1) Sound(TEXT("Magical_Interface_5-1"), 0.8f, 1.5f);
	EyeSkin = Skin;
	Wear(EyeBall, int32(Skin == 1 ? EMatter::Glow : EMatter::Dark));
}

void AQRRemnantSite::OnRep_Strikes()
{
	if (!HasActorBegunPlay()) return;
	Flash = 1.0f;
	Sound(TEXT("Sci-Fi_Gun_1-1"), 1.0f, 0.5f);
}

// The lids: up when the spot is open, down when it is shut. On every machine,
// also one nobody looks at, because people walk under them.
void AQRRemnantSite::MoveLids(float DeltaTime)
{
	using namespace QRRemnant;
	const FPlan* P = Plan.Get();
	if (!P || Raised < P->StoneCount) return;
	for (int32 I = 0; I < P->StoneCount; ++I)
	{
		const FStone& Stone = P->Stones[I];
		if (Stone.Lid < 0) continue;
		const int32 Spot = Stone.Lid;
		const float Want = IsOpen(ESpot(Spot)) ? 1.0f : 0.0f;
		if (DeltaTime > 0.0f && LidUp[Spot] == Want) continue;
		if (DeltaTime > 0.0f && (LidUp[Spot] == 0.0f || LidUp[Spot] == 1.0f)) Sound(TEXT("Rock_Large_Debris_1-3"), 0.7f, 0.8f);
		LidUp[Spot] = FMath::FInterpConstantTo(LidUp[Spot], Want, DeltaTime, 1.0f / QRRemnantLook::LidSeconds);
		const float Smooth = LidUp[Spot] * LidUp[Spot] * (3.0f - 2.0f * LidUp[Spot]);
		const float Lift = ESpot(Spot) == ESpot::Vault ? SlabLift : LidLift;
		if (Lids.IsValidIndex(Spot) && Lids[Spot])
			Lids[Spot]->SetRelativeLocation(FVector(Stone.X, Stone.Y, Stone.Z + GroundAt(Stone.Foot) + Smooth * Lift));
	}
}

void AQRRemnantSite::Dress(float DeltaTime)
{
	using namespace QRRemnant;
	const EWake W = GetWake();
	const QRRemnantLook::FBreath B = QRRemnantLook::BreathOf(W);
	Flash = FMath::Max(0.0f, Flash - DeltaTime * 3.0f);
	float Light = Flash * 60000.0f;
	if (B.Every > 0.0f)
	{
		// One clock for everybody, so all see it breathe together.
		const double Breath = SharedClock() / B.Every;
		const float Into = float(Breath - FMath::FloorToDouble(Breath));
		if (Into < Pulse) Sound(TEXT("Magical_Interface_5-1"), B.Loud, B.Pitch);
		Pulse = Into;
		Light += B.Light * (0.35f + 0.65f * FMath::Exp(-4.0f * Into));
	}
	PulseLight->SetIntensity(Light);

	const FPlan* P = Plan.Get();
	if (!P || !bStanding || VentJets.IsEmpty()) return;
	uint8 Want = 0;
	if (Awake(W))
		for (int32 I = 0; I < P->VentCount; ++I)
			if (VentBlowing(float(SharedClock()), I)) Want |= static_cast<uint8>(1u << uint32(I));
	if (Want == VentsOn) return;
	if (Want & ~VentsOn) Sound(TEXT("Fire_Whoosh_2-15"), 0.7f, 0.7f);
	for (int32 I = 0; I < VentJets.Num(); ++I)
		if (VentJets[I]) VentJets[I]->SetActive(((Want >> I) & 1) != 0);
	VentsOn = Want;
}

// The sounds of the pack carry over any distance, so they are thinned out here
// by how far this machine's own player is.
void AQRRemnantSite::Sound(const TCHAR* Cue, float Volume, float Pitch)
{
	if (GetNetMode() == NM_DedicatedServer || !HasActorBegunPlay()) return;
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Me = PC ? PC->GetPawn() : nullptr;
	if (!Me) return;
	const double Share = 1.0 - FVector::Dist(Me->GetActorLocation(), GetActorLocation()) / double(QRRemnant::TellCm);
	if (Share > 0.02) QRUISound::PlayCue(this, GetActorLocation() + FVector(0.0, 0.0, 200.0), Cue, Volume * float(Share * Share), Pitch);
}
