#include "QRWreckHatch.h"
#include "QRCharacter.h"
#include "QRExposureComponent.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRLootedRegistry.h"
#include "QRMeshFit.h"
#include "QRNoise.h"
#include "QRPowerPiece.h"
#include "QRSaveSnapshotLibrary.h"
#include "QRSurvivalComponent.h"
#include "QRUISound.h"
#include "QRWildlifeAIController.h"
#include "QRWorldGenSubsystem.h"
#include "QRWorldItem.h"
#include "QRWreckRooms.h"
#include "QRWreckRules.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"

namespace QRHatch
{
	constexpr float OpenDeg = 105.0f, SwingDegPerSecond = 120.0f;
	constexpr float BeatSeconds = 0.25f, NoiseEverySeconds = 2.0f;

	static FString Text(const char* Ansi) { return FString(ANSI_TO_TCHAR(Ansi)); }

	// The colour that stands for a danger, on the door's plates and in its lamp.
	static FLinearColor ToneOf(unsigned Danger)
	{
		if (Danger & QRWreck::TagRad)    return FLinearColor(1.0f, 0.28f, 0.03f);
		if (Danger & QRWreck::TagHazmat) return FLinearColor(0.75f, 0.70f, 0.05f);
		if (Danger & QRWreck::TagCold)   return FLinearColor(0.25f, 0.60f, 1.0f);
		return FLinearColor(0.62f, 0.62f, 0.58f);
	}

	static bool PoweredGridNear(const AActor* At)
	{
		const UQRPowerGridSubsystem* Grid = UQRPowerGridSubsystem::Get(At);
		if (!Grid) return false;
		for (const TWeakObjectPtr<AQRPowerPiece>& Entry : Grid->GetPieces())
		{
			const AQRPowerPiece* Piece = Entry.Get();
			if (Piece && Piece->bLive
				&& FVector::DistSquared(Piece->GetActorLocation(), At->GetActorLocation()) <= FMath::Square(double(QRWreck::GridReachCm)))
				return true;
		}
		return false;
	}

	static UParticleSystemComponent* Emit(USceneComponent* On, const TCHAR* Name, const FVector& Where, const FRotator& Facing, double Size)
	{
		UParticleSystem* Kind = LoadObject<UParticleSystem>(nullptr, *FString::Printf(TEXT("/Game/Polar/Particles/%s.%s"), Name, Name),
			nullptr, LOAD_NoWarn | LOAD_Quiet);
		return Kind && On ? UGameplayStatics::SpawnEmitterAttached(Kind, On, NAME_None, Where, Facing, FVector(Size),
			EAttachLocation::KeepRelativeOffset, /*bAutoDestroy*/ false) : nullptr;
	}
}

AQRWreckHatch::AQRWreckHatch()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = true;
	SetReplicatingMovement(false);
	SetNetUpdateFrequency(4.0f);
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Ground")));

	Body = CreateDefaultSubobject<UBoxComponent>(TEXT("Body"));
	Body->SetupAttachment(GetRootComponent());
	Body->InitBoxExtent(FVector(HalfDeep, HalfWide, High * 0.5));
	Body->SetRelativeLocation(FVector(0.0, 0.0, High * 0.5));
	Body->SetCollisionProfileName(TEXT("BlockAll"));
	Body->SetCollisionObjectType(ECC_WorldStatic);
	Body->SetGenerateOverlapEvents(false);
}

void AQRWreckHatch::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRWreckHatch, RoomPlusOne);
	DOREPLIFETIME(AQRWreckHatch, StepsDone);
	DOREPLIFETIME(AQRWreckHatch, Percent);
	DOREPLIFETIME(AQRWreckHatch, Worker);
	DOREPLIFETIME(AQRWreckHatch, bLingers);
}

void AQRWreckHatch::Setup(int32 InRoom, const FGuid& SiteId)
{
	RoomPlusOne = static_cast<uint8>(FMath::Clamp(InRoom, 0, QRWreck::RoomCount - 1) + 1);
	Site = SiteId;
}

void AQRWreckHatch::BeginPlay()
{
	Super::BeginPlay();
	BuildLook();
	if (HasAuthority()) ReadRecord();
	else ShowState();
}

void AQRWreckHatch::OnRep_Room()
{
	if (!HasActorBegunPlay()) return;
	BuildLook();
	ShowState();
}

void AQRWreckHatch::OnRep_State()
{
	if (HasActorBegunPlay()) ShowState();
}

// ── What it is ───────────────────────────────────────────────────

const QRWreck::FRoom* AQRWreckHatch::Room() const
{
	const int32 I = GetRoom();
	return I >= 0 && I < QRWreck::RoomCount ? &QRWreck::Rooms[I] : nullptr;
}

const QRWreck::FStep& AQRWreckHatch::Step() const
{
	const QRWreck::FRoom* Mine = Room();
	return QRWreck::Of(Mine ? QRWreck::StepAt(Mine->Tags, StepsDone) : QRWreck::EStep::Empty);
}

bool AQRWreckHatch::IsCleared() const
{
	const QRWreck::FRoom* Mine = Room();
	return Mine && StepsDone >= QRWreck::StepCount(Mine->Tags);
}

bool AQRWreckHatch::IsDangerous() const
{
	const QRWreck::FRoom* Mine = Room();
	return Mine && (Mine->Tags & QRWreck::Dangers) && StepsDone == QRWreck::StepCount(Mine->Tags) - 1;
}

double AQRWreckHatch::BaseCm() const
{
	const QRWreck::FRoom* Mine = Room();
	return Mine && (Mine->Tags & QRWreck::TagClimb) ? RaisedCm : 0.0;
}

FVector AQRWreckHatch::Opening() const
{
	return GetActorTransform().TransformPosition(FVector(HalfDeep + 15.0, 0.0, BaseCm() + High * 0.5));
}

FString AQRWreckHatch::DangerWords() const
{
	const unsigned Tags_ = Room() ? Room()->Tags : 0u;
	TArray<FString> Words;
	if (Tags_ & QRWreck::TagAir)    Words.Add(TEXT("no air"));
	if (Tags_ & QRWreck::TagHazmat) Words.Add(TEXT("contaminated"));
	if (Tags_ & QRWreck::TagCold)   Words.Add(TEXT("freezing"));
	if (Tags_ & QRWreck::TagRad)    Words.Add(TEXT("radiation"));
	return FString::Join(Words, TEXT(", "));
}

FString AQRWreckHatch::Missing(const AQRCharacter* By) const
{
	const QRWreck::FStep& Next = Step();
	if (!By || !By->Inventory) return QRHatch::Text(Next.Need);
	const bool bTool = !*Next.Tool || By->Inventory->CountItem(FName(ANSI_TO_TCHAR(Next.Tool))) > 0;
	const bool bPower = Room() && QRWreck::StepAt(Room()->Tags, StepsDone) == QRWreck::EStep::Power;
	bool bCell = !bPower || QRHatch::PoweredGridNear(this);
	for (const char* Cell : QRWreck::Cells)
		bCell = bCell || By->Inventory->CountItem(FName(ANSI_TO_TCHAR(Cell))) > 0;
	if (bTool && bCell) return FString();
	if (bTool) return TEXT("a battery cell");
	return bCell ? QRHatch::Text(Next.Need) : QRHatch::Text(Next.Need) + TEXT(" and a battery cell");
}

FGuid AQRWreckHatch::StepId(int32 Index) const
{
	const uint32 Mine = Room() ? GetTypeHash(QRHatch::Text(Room()->Id)) : 0u;
	return FGuid(Site.A ^ Mine, Site.B + uint32(Index + 1) * 0x9E3779B9u, Site.C ^ (Mine * 31u), Site.D ^ 0x524F4F4Du);
}

void AQRWreckHatch::ReadRecord()
{
	if (!HasAuthority() || !Room()) return;
	const UQRLootedRegistry* List = GetWorld() ? GetWorld()->GetSubsystem<UQRLootedRegistry>() : nullptr;
	const int32 Count = QRWreck::StepCount(Room()->Tags);
	int32 Known = 0;
	while (List && Known < Count && List->HasBeenLooted(StepId(Known))) ++Known;
	Worker = nullptr;
	bLingers = false;
	Done = 0.0f;
	Percent = 0;
	StepsDone = static_cast<uint8>(Known);
	ShowState();
}

// ── F ────────────────────────────────────────────────────────────

bool AQRWreckHatch::CanInteract_Implementation(AQRCharacter* By) const
{
	if (!By || !Room() || IsCleared()) return false;
	return Worker ? Worker.Get() == By : Missing(By).IsEmpty();
}

FText AQRWreckHatch::GetInteractPrompt_Implementation(AQRCharacter* By) const
{
	if (!Room()) return FText::GetEmpty();
	const FString Name = QRHatch::Text(Room()->Name);
	if (IsCleared()) return FText::FromString(Name + TEXT(": cleared out"));
	const QRWreck::FStep& Next = Step();
	const FString Gap = TEXT("   /   ");
	const FString Risk = DangerWords();
	const FString Behind = Risk.IsEmpty() ? FString() : Gap + (IsDangerous() ? Risk : TEXT("behind it: ") + Risk);
	if (Worker)
	{
		const FString Going = FString::Printf(TEXT("%s %d %%"), ANSI_TO_TCHAR(Next.Doing), int32(Percent));
		return FText::FromString(Worker.Get() == By ? TEXT("Stop") + Gap + Going : Name + Gap + Going);
	}
	const FString State = QRHatch::Text(Next.State);
	const FString Lack = Missing(By);
	if (!Lack.IsEmpty()) return FText::FromString(Name + TEXT(": ") + State + TEXT(", needs ") + Lack + Behind);
	const FString Offer = Percent > 0 ? FString::Printf(TEXT("%s (%d %%)"), ANSI_TO_TCHAR(Next.Offer), int32(Percent)) : QRHatch::Text(Next.Offer);
	return FText::FromString(Offer + Gap + Name + TEXT(": ") + State + Behind);
}

void AQRWreckHatch::Interact_Implementation(AQRCharacter* By)
{
	if (!HasAuthority() || !By) return;
	if (Worker && Worker.Get() == By) Stop();
	else if (!Worker && CanInteract_Implementation(By)) Begin(By);
}

// ── The work, on the server ──────────────────────────────────────

void AQRWreckHatch::Begin(AQRCharacter* By)
{
	// Two hands, one door.
	for (TActorIterator<AQRWreckHatch> It(GetWorld()); It; ++It)
		if (It->Worker.Get() == By) It->Stop();
	Worker = By;
	StoodAt = By->GetActorLocation();
	HealthThen = By->Survival ? By->Survival->Health : 0.0f;
	NoiseBeat = SoundBeat = 0.0f;
	ShowState();
	ForceNetUpdate();
}

void AQRWreckHatch::Stop()
{
	if (!Worker) return;
	Worker = nullptr;
	ShowState();
	ForceNetUpdate();
}

void AQRWreckHatch::Work(float DeltaTime)
{
	const UQRSurvivalComponent* Health = IsValid(Worker) ? Worker->Survival.Get() : nullptr;
	if (!Health || Health->bIsDead
		|| FVector::DistSquared(Worker->GetActorLocation(), StoodAt) > FMath::Square(double(QRWreck::LeashCm)))
	{
		Stop();
		return;
	}
	const bool bStruck = HealthThen - Health->Health > QRWreck::HitStops;
	HealthThen = Health->Health;
	if (bStruck)
	{
		Stop();
		return;
	}
	const float Whole = QRWreck::SecondsFor(QRWreck::StepAt(Room()->Tags, StepsDone), Room()->Tags);
	Done += DeltaTime;
	Percent = static_cast<uint8>(FMath::Clamp(FMath::FloorToInt(Done / Whole * 100.0f), 0, 99));
	NoiseBeat -= DeltaTime;
	if (NoiseBeat <= 0.0f)
	{
		NoiseBeat = QRHatch::NoiseEverySeconds;
		AQRWildlifeAIController::ReportDisturbance(GetWorld(), Worker, GetActorLocation(), Step().NoiseCm, false);
	}
	if (Done >= Whole) Finish();
}

void AQRWreckHatch::Finish()
{
	AQRCharacter* By = Worker;
	const unsigned Locks = Room()->Tags;
	if (QRWreck::StepAt(Locks, StepsDone) == QRWreck::EStep::Power && !QRHatch::PoweredGridNear(this))
	{
		bool bPaid = false;
		for (const char* Cell : QRWreck::Cells)
			bPaid = bPaid || (By->Inventory && By->Inventory->TryRemoveItem(FName(ANSI_TO_TCHAR(Cell)), 1));
		if (!bPaid)
		{
			Stop();
			return;
		}
	}
	if (UQRLootedRegistry* List = GetWorld()->GetSubsystem<UQRLootedRegistry>()) List->MarkLooted(StepId(StepsDone));
	++StepsDone;
	Done = 0.0f;
	Percent = 0;

	const FString Name = QRHatch::Text(Room()->Name);
	FString Say;
	if (IsCleared())
	{
		SpillLoot();
		bLingers = (Locks & QRWreck::Dangers) != 0;
		LingersUntil = GetWorld()->GetTimeSeconds() + QRWreck::LingerSeconds;
		Say = Name + TEXT(" is cleared out. It lies in front of you.");
	}
	else if (IsDangerous())
		Say = Name + TEXT(" is open: ") + DangerWords() + TEXT(". Clearing it out takes a while, and you can do it in two goes.");
	else if (!Missing(By).IsEmpty())
		Say = Name + TEXT(": ") + QRHatch::Text(Step().State) + TEXT(", needs ") + Missing(By) + TEXT(".");
	if (Say.IsEmpty())
	{
		// Straight on with the next lock.
		NoiseBeat = SoundBeat = 0.0f;
		ShowState();
		ForceNetUpdate();
		return;
	}
	Stop();
	By->NotifyHUD(FText::FromString(Say), IsCleared() ? EQRNote::Good : EQRNote::Plain);
}

void AQRWreckHatch::SpillLoot()
{
	UWorld* World = GetWorld();
	const UQRWorldGenSubsystem* Land = World->GetSubsystem<UQRWorldGenSubsystem>();
	static constexpr float Depths[] = {0.1f, 0.4f, 0.7f, 0.95f};   // the design's d for each depth band
	const float Depth = Land && Land->bGenerated
		? Depths[FMath::Clamp(static_cast<int32>(Land->GetDepthBandAt(GetActorLocation())), 0, 3)] : Depths[0];
	QRWreck::FDrop Drops[QRWreck::MaxDrops] = {};
	const int32 Count = QRWreck::Fill(*Room(), QRWreckRooms::SeedOf(this, Site, *Room()), Depth, Drops);
	int32 Laid = 0;
	for (int32 I = 0; I < Count; ++I)
	{
		const FName Id(ANSI_TO_TCHAR(Drops[I].Item));
		const UQRItemDefinition* Def = FQRSaveSnapshot::ResolveItemDefinition(Id);
		if (!Def)
		{
			UE_LOG(LogTemp, Warning, TEXT("[QRWreck] no item '%s' for %s"), *Id.ToString(), ANSI_TO_TCHAR(Room()->Id));
			continue;
		}
		// Rows of four in front of the door; each finds the ground by itself.
		const FVector At = GetActorTransform().TransformPosition(
			FVector(HalfDeep + 46.0 + 40.0 * (Laid / 4), (Laid % 4 - 1.5) * 38.0, 35.0));
		FActorSpawnParameters How;
		How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AQRWorldItem* Drop = World->SpawnActor<AQRWorldItem>(AQRWorldItem::StaticClass(), At,
			FRotator(0.0, GetActorRotation().Yaw + 47.0 * I, 0.0), How))
		{
			Drop->InitializeFrom(Def, Drops[I].Count);
			++Laid;
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[QRWreck] %s cleared out: %d things"), ANSI_TO_TCHAR(Room()->Id), Laid);
}

void AQRWreckHatch::SpreadDanger()
{
	const unsigned Behind = Room()->Tags;
	FQRDangers What;
	What.Air = Behind & QRWreck::TagAir ? 1.0f : 0.0f;
	What.Taint = Behind & QRWreck::TagHazmat ? 1.0f : 0.0f;
	What.Cold = Behind & QRWreck::TagCold ? 1.0f : 0.0f;
	What.Rad = Behind & QRWreck::TagRad ? 1.0f : 0.0f;
	const FVector From = Opening();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		const AQRCharacter* Near = PC ? Cast<AQRCharacter>(PC->GetPawn()) : nullptr;
		if (Near && Near->Exposure
			&& FVector::DistSquared(Near->GetActorLocation(), From) <= FMath::Square(double(QRWreck::DangerReachCm)))
			Near->Exposure->Feel(What);
	}
}

void AQRWreckHatch::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const float Passed = FMath::Min(DeltaTime, 0.5f);
	if (HasAuthority() && Room())
	{
		if (Worker) Work(Passed);
		if (bLingers && GetWorld()->GetTimeSeconds() >= LingersUntil)
		{
			bLingers = false;
			ShowState();
		}
		DangerBeat += Passed;
		if (DangerBeat >= QRHatch::BeatSeconds && (IsDangerous() || bLingers))
		{
			DangerBeat = 0.0f;
			SpreadDanger();
		}
	}
	if (Worker) PlayWork(Passed);

	const float Want = Room() && StepsDone >= QRWreck::StepCount(Room()->Tags) - 1 ? QRHatch::OpenDeg : 0.0f;
	if (SwungDeg != Want)
	{
		SwungDeg = FMath::FInterpConstantTo(SwungDeg, Want, Passed, QRHatch::SwingDegPerSecond);
		if (Hinge) Hinge->SetRelativeRotation(FRotator(0.0f, -SwungDeg, 0.0f));
	}
	if (Worker || SwungDeg != Want) return;
	// Nothing moves any more: a danger needs four looks a second, the rest none.
	if (HasAuthority() && (IsDangerous() || bLingers)) SetActorTickInterval(QRHatch::BeatSeconds);
	else SetActorTickEnabled(false);
}

// ── What it looks and sounds like ────────────────────────────────

void AQRWreckHatch::BuildLook()
{
	if (bLookBuilt || !Room()) return;
	bLookBuilt = true;
	const double Base = BaseCm();
	Body->SetRelativeLocation(FVector(0.0, 0.0, Base + High * 0.5));
	if (GetNetMode() == NM_DedicatedServer) return;

	// A stand-in: a steel box out of plain cubes with a real door in front
	// (ART_NEEDED.md).
	const FVector Up = FVector::UpVector, Out = FVector::ForwardVector, Across = FVector::RightVector;
	UStaticMesh* Cube = QRMeshFit::Cube();
	const auto Block = [&](const FVector& Middle, const FVector& Along, const FVector& Size, const FLinearColor& Tone, USceneComponent* On = nullptr)
	{
		QRMeshFit::Paint(QRMeshFit::Bar(this, On, Cube, Middle, Along, Out, Size), Tone);
	};
	const FLinearColor Steel(0.085f, 0.09f, 0.095f), Rim(0.16f, 0.165f, 0.16f), Dark(0.004f, 0.004f, 0.005f);
	const double Mid = Base + High * 0.5;
	Block(FVector(-1.0, 0.0, Mid), Up, FVector(High, HalfWide * 2.0, HalfDeep * 2.0 - 2.0), Steel);
	Block(FVector(HalfDeep - 1.5, 0.0, Mid), Up, FVector(High - 14.0, HalfWide * 2.0 - 14.0, 1.0), Dark);
	for (const double S : {-1.0, 1.0})
	{
		Block(FVector(HalfDeep + 1.0, S * (HalfWide - 4.0), Mid), Up, FVector(High, 8.0, 7.0), Rim);
		Block(FVector(HalfDeep + 1.0, 0.0, Mid + S * (High * 0.5 - 4.0)), Across, FVector(HalfWide * 2.0 - 16.0, 8.0, 7.0), Rim);
	}
	if (Base > 0.0)
	{
		for (const double S : {-1.0, 1.0}) Block(FVector(4.0, S * 24.0, Base * 0.5), Up, FVector(Base, 6.0, 6.0), Rim);
		for (double Z = 30.0; Z < Base; Z += 34.0) Block(FVector(7.0, 0.0, Z), Across, FVector(48.0, 3.5, 3.5), Rim);
	}

	Hinge = NewObject<USceneComponent>(this);
	Hinge->SetupAttachment(GetRootComponent());
	Hinge->SetMobility(EComponentMobility::Movable);
	Hinge->SetRelativeLocation(FVector(HalfDeep + 2.0, -(HalfWide - 8.0), Mid));
	Hinge->RegisterComponent();
	const double DoorWide = HalfWide * 2.0 - 17.0;
	const FVector Leaf(0.0, DoorWide * 0.5, 0.0);
	if (!QRMeshFit::Bar(this, Hinge, QRMeshFit::Mesh(TEXT("/Game/DeepWaterStation/Meshes/SM_MetalDoor01")), Leaf, Up, Out,
		FVector(High - 17.0, DoorWide, 6.0)))
		Block(Leaf, Up, FVector(High - 17.0, DoorWide, 5.0), FLinearColor(0.12f, 0.13f, 0.13f), Hinge);
	// One plate for each danger behind it, at eye height.
	double Z = High * 0.5 - 38.0;
	for (const unsigned Danger : {unsigned(QRWreck::TagAir), unsigned(QRWreck::TagHazmat), unsigned(QRWreck::TagCold), unsigned(QRWreck::TagRad)})
	{
		if (!(Room()->Tags & Danger)) continue;
		Block(Leaf + FVector(4.5, 0.0, Z), Across, FVector(30.0, 9.0, 1.5), QRHatch::ToneOf(Danger), Hinge);
		Z -= 13.0;
	}

	Lamp = NewObject<UPointLightComponent>(this);
	Lamp->SetupAttachment(GetRootComponent());
	Lamp->SetRelativeLocation(FVector(HalfDeep + 16.0, 0.0, Base + High - 14.0));
	Lamp->SetIntensity(320.0f);
	Lamp->SetAttenuationRadius(190.0f);
	Lamp->SetCastShadows(false);
	Lamp->RegisterComponent();
}

void AQRWreckHatch::ShowState()
{
	const QRWreck::FRoom* Mine = Room();
	if (!Mine) return;
	SetActorTickInterval(0.0f);
	SetActorTickEnabled(true);   // it goes back to sleep by itself
	if (GetNetMode() == NM_DedicatedServer) return;

	const bool bHangs = IsDangerous() || bLingers;
	if (Lamp)
	{
		Lamp->SetLightColor(bHangs ? QRHatch::ToneOf(Mine->Tags) : Worker ? FLinearColor(1.0f, 0.55f, 0.12f) : FLinearColor(1.0f, 0.06f, 0.03f));
		Lamp->SetVisibility(bHangs || !IsCleared());
	}
	if (bHangs && !Mist)
	{
		const TCHAR* Kind = Mine->Tags & QRWreck::TagHazmat ? TEXT("P_Indoor_Myst_Yellow")
			: Mine->Tags & QRWreck::TagCold ? TEXT("P_Indoor_Myst_Blue") : TEXT("P_Steam");
		Mist = QRHatch::Emit(GetRootComponent(), Kind, FVector(HalfDeep + 10.0, 0.0, BaseCm() + 60.0), FRotator::ZeroRotator, 0.6);
	}
	else if (Mist && bHangs) Mist->Activate(false);
	else if (Mist) Mist->Deactivate();

	const bool bCutting = Worker && QRWreck::StepAt(Mine->Tags, StepsDone) == QRWreck::EStep::Cut;
	if (bCutting && !Sparks)
		Sparks = QRHatch::Emit(GetRootComponent(), TEXT("P_Sparks"), FVector(HalfDeep + 8.0, HalfWide - 14.0, BaseCm() + High * 0.55), FRotator::ZeroRotator, 0.35);
	else if (Sparks && bCutting) Sparks->Activate(false);
	else if (Sparks) Sparks->Deactivate();
}

void AQRWreckHatch::PlayWork(float DeltaTime)
{
	SoundBeat -= DeltaTime;
	if (SoundBeat > 0.0f || GetNetMode() == NM_DedicatedServer || !Room()) return;
	const TCHAR* Cue = TEXT("Door_Open_4-1");
	float Every = 1.5f, Volume = 0.5f;
	switch (QRWreck::StepAt(Room()->Tags, StepsDone))
	{
	case QRWreck::EStep::Pry:   Cue = TEXT("Shield_Metal_Impact_1-3");  Every = 1.6f; Volume = 0.55f; break;
	case QRWreck::EStep::Cut:   Cue = TEXT("Fire_Whoosh_2-15");         Every = 0.9f; Volume = 0.45f; break;
	case QRWreck::EStep::Power: Cue = TEXT("Sci-Fi_Interface_8-1");     Every = 1.7f; Volume = 0.45f; break;
	case QRWreck::EStep::Climb: Cue = TEXT("Wood_and_Door_Creak_01");   Every = 2.2f; Volume = 0.40f; break;
	case QRWreck::EStep::Empty: Cue = TEXT("Draw_Weapon_Metal_1-1");    Every = 1.5f; Volume = 0.35f; break;
	default: break;
	}
	SoundBeat = Every * FMath::FRandRange(0.85f, 1.15f);
	QRUISound::PlayCue(this, Opening(), Cue, Volume, FMath::FRandRange(0.82f, 0.98f));
	// The noise meter belongs to whoever is working, on their own machine.
	if (Worker->IsLocallyControlled()) QRNoise::Struck(Worker, Step().NoiseCm);
}
