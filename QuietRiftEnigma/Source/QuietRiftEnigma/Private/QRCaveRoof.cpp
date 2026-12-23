#include "QRCave.h"
#include "QRCaveRules.h"
#include "QRCharacter.h"
#include "QRExposureComponent.h"
#include "QRGameMode.h"
#include "QRGameState.h"
#include "QRGameplayTags.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRLootedRegistry.h"
#include "QRMeshFit.h"
#include "QRMissionDirector.h"
#include "QRNPCActor.h"
#include "QRResearchComponent.h"
#include "QRSaveSnapshotLibrary.h"
#include "QRSaveTypes.h"
#include "QRSurvivalComponent.h"
#include "QRUISound.h"
#include "QRWildlifeBase.h"
#include "QRWorldItem.h"
#include "Wildlife/QRWildlife_ShellmawAmbusher.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Particles/ParticleSystemComponent.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "QRCave"

// What happens in a cave: ore loosens the roof, timber holds it, it comes
// down, it is dug away again; foul air, the crew's things, and what lives at
// the far end.
namespace QRCaveLife
{
	static constexpr double NearCm = 15000.0, FarCm = 26000.0;   // awake; and when the lurker is put away
	static constexpr double LurkerHours = 96.0;                  // until something else moves in
	static constexpr double LurkerShare = 0.6;                   // of the stretches of four days
	static constexpr double StonesLieSeconds = 45.0;
	static constexpr double PlugDeepCm = 90.0;                   // half as deep as rubble lies

	static const FName Logs[] = {TEXT("MAT_GLASSBARK_LOG"), TEXT("MAT_SMOKEBARK_LOG"), TEXT("MAT_SLAGROOT_LOG"),
		TEXT("MAT_VELVETSPINE_LOG"), TEXT("MAT_ASTERBARK_LOG")};
	static const FName Rope(TEXT("MAT_BINDING_ROPE"));

	static int32 LogsOf(const UQRInventoryComponent& Pack)
	{
		int32 Sum = 0;
		for (const FName& Kind : Logs) Sum += Pack.CountItem(Kind);
		return Sum;
	}

	static bool ForFree(const AActor* Who)
	{
		const AQRGameState* State = Who && Who->GetWorld() ? Who->GetWorld()->GetGameState<AQRGameState>() : nullptr;
		return State && State->bCreativeMode;
	}

	static UStaticMesh* Boulder(int32 N)
	{
		return QRMeshFit::Mesh(*FString::Printf(TEXT("/Game/ScifiJungle/Models/Nature/Rocks/SM_Rock_Boulder_%d"), 1 + FMath::Abs(N) % 10));
	}

	template <typename T>
	static void Drop(TArray<TObjectPtr<T>>& Parts)
	{
		for (const TObjectPtr<T>& Part : Parts) if (Part) Part->DestroyComponent();
		Parts.Reset();
	}
}

// ── A frame ─────────────────────────────────────────────────────────
AQRCaveFrame::AQRCaveFrame()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(false);
	SetNetUpdateFrequency(2.0f);
	SetNetCullDistanceSquared(FMath::Square(9000.0f));
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Ground")));

	Stubs = CreateDefaultSubobject<UBoxComponent>(TEXT("Stubs"));
	Stubs->SetupAttachment(GetRootComponent());
	Stubs->InitBoxExtent(FVector(22.0, 110.0, 24.0));
	Stubs->SetRelativeLocation(FVector(0.0, 0.0, 24.0));
	Stubs->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Stubs->SetCollisionResponseToAllChannels(ECR_Ignore);
	Stubs->SetCollisionResponseToChannel(AQRHarvestableBase::InteractTraceChannel, ECR_Block);
	Stubs->SetGenerateOverlapEvents(false);
	Stubs->SetCanEverAffectNavigation(false);
	for (int32 I = 0; I < 2; ++I)
	{
		UBoxComponent* Post = CreateDefaultSubobject<UBoxComponent>(*FString::Printf(TEXT("Post_%d"), I));
		Post->SetupAttachment(GetRootComponent());
		Post->SetCollisionProfileName(TEXT("BlockAll"));
		Post->SetCollisionObjectType(ECC_WorldStatic);
		Post->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Post->SetGenerateOverlapEvents(false);
		Posts.Add(Post);
	}
}

void AQRCaveFrame::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRCaveFrame, Cave);
	DOREPLIFETIME(AQRCaveFrame, Index);
	DOREPLIFETIME(AQRCaveFrame, bStands);
	DOREPLIFETIME(AQRCaveFrame, HighCm);
}

void AQRCaveFrame::Setup(AQRCave* InCave, int32 InIndex, double InHighCm, bool bUp)
{
	Cave = InCave;
	Index = uint8(InIndex);
	HighCm = float(InHighCm);
	bStands = bUp;
}

void AQRCaveFrame::BeginPlay()
{
	Super::BeginPlay();
	Show();
}

void AQRCaveFrame::SetUp(bool bUp)
{
	if (bStands == bUp) return;
	bStands = bUp;
	Show();
	ForceNetUpdate();
}

// +X looks into the room; the beam runs along Y.
void AQRCaveFrame::Show()
{
	if (HighCm <= 0.0f) return;
	QRCaveLife::Drop(Timber);
	const double Half = QRCave::FrameHalf * 100.0, Thick = 17.0;
	UStaticMesh* Log = QRMeshFit::Mesh(TEXT("/Game/WoodenProps/StaticMeshes/SingleParts/SingleLog1"));
	if (!Log) Log = QRMeshFit::Mesh(TEXT("/Engine/BasicShapes/Cylinder"));
	const auto Bar = [&](const FVector& Middle, const FVector& Along, double Long, double Wide)
	{
		const FVector Face = FMath::Abs(Along.X) > 0.8 ? FVector::UpVector : FVector::ForwardVector;
		if (UStaticMeshComponent* Part = QRMeshFit::Bar(this, nullptr, Log, Middle, Along, Face, FVector(Long, Wide, Wide))) Timber.Add(Part);
	};
	const double Post = bStands ? HighCm - Thick : 38.0;
	for (int32 I = 0; I < 2; ++I)
	{
		const double Y = I ? Half : -Half;
		// The stubs are not of one length: they were sawn, or broke.
		const double Tall = bStands ? Post + 12.0 : Post - I * 13.0;
		Bar(FVector(0.0, Y, Tall * 0.5 - 6.0), FVector::UpVector, Tall, Thick);
		Posts[I]->SetBoxExtent(FVector(Thick * 0.5, Thick * 0.5, FMath::Max(10.0, Post * 0.5)));
		Posts[I]->SetRelativeLocation(FVector(0.0, Y, Post * 0.5));
		Posts[I]->SetCollisionEnabled(bStands ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
	if (bStands)
	{
		Bar(FVector(0.0, 0.0, HighCm - Thick * 0.5), FVector::RightVector, Half * 2.0 + 44.0, Thick + 2.0);
		// Two short braces in the corners.
		for (const double Way : {-1.0, 1.0})
			Bar(FVector(0.0, Way * (Half - 24.0), HighCm - Thick - 24.0), FVector(0.0, Way, -1.0).GetSafeNormal(), 72.0, 9.0);
	}
	else Bar(FVector(30.0, 8.0, 7.0), FVector(0.24, 0.97, 0.03).GetSafeNormal(), Half * 1.7, Thick);
	Stubs->SetCollisionEnabled(bStands ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);
}

bool AQRCaveFrame::CanInteract_Implementation(AQRCharacter* By) const
{
	if (bStands || !By || !By->Inventory) return false;
	return QRCaveLife::ForFree(By) || (QRCaveLife::LogsOf(*By->Inventory) >= LogsNeeded && By->Inventory->CountItem(QRCaveLife::Rope) >= RopeNeeded);
}

FText AQRCaveFrame::GetInteractPrompt_Implementation(AQRCharacter* By) const
{
	if (bStands) return LOCTEXT("FrameUp", "Timber frame: it holds the roof");
	return CanInteract_Implementation(By) ? LOCTEXT("FrameSet", "Put up the timber frame (2 logs, 1 Binding Rope)")
		: LOCTEXT("FrameLack", "Timber frame: down. It needs 2 logs and 1 Binding Rope");
}

void AQRCaveFrame::Interact_Implementation(AQRCharacter* By)
{
	if (!HasAuthority() || !Cave || !CanInteract_Implementation(By)) return;
	if (!QRCaveLife::ForFree(By))
	{
		if (!By->Inventory->TryRemoveItem(QRCaveLife::Rope, RopeNeeded)) return;
		int32 Left = LogsNeeded;
		for (const FName& Kind : QRCaveLife::Logs)
		{
			const int32 Take = FMath::Min(Left, By->Inventory->CountItem(Kind));
			if (Take > 0 && By->Inventory->TryRemoveItem(Kind, Take)) Left -= Take;
			if (Left <= 0) break;
		}
	}
	Cave->FramePutUp(Index, By);
}

// ── Rubble ──────────────────────────────────────────────────────────
AQRCaveRubble::AQRCaveRubble()
{
	SetNetCullDistanceSquared(FMath::Square(9000.0f));
	bBlocksPawns = true;
	SceneRadiusCm = 120.0f;                      // no model of its own: Heap() puts one together
	SpeciesId = TEXT("NODE_CAVE_RUBBLE");
	DisplayName = LOCTEXT("Rubble", "Fallen Rock");
	RegrowthTimeHours = 0.0f;
	bClockedExternally = true;
	WorkPerYield = 2;
	const FGameplayTag Pick(QRGameplayTags::Tool_Pickaxe);
	const auto Gives = [this](const TCHAR* Id, int32 Low, int32 High, float Chance, const FGameplayTag& Tool)
	{
		FQRHarvestYield& One = HarvestYields.AddDefaulted_GetRef();
		One.ItemId = FName(Id);
		One.MinQuantity = Low;
		One.MaxQuantity = High;
		One.DropChance = Chance;
		One.RequiredToolTag = Tool;
	};
	Gives(TEXT("MAT_STONE_CHUNK"), 1, 1, 0.5f, FGameplayTag());
	Gives(TEXT("MAT_STONE_CHUNK"), 1, 2, 0.8f, Pick);
	Gives(TEXT("MAT_GRAVEL_SHARP"), 1, 1, 0.3f, Pick);

	Plug = CreateDefaultSubobject<UBoxComponent>(TEXT("Plug"));
	Plug->SetupAttachment(GetRootComponent());
	Plug->SetCollisionProfileName(TEXT("BlockAll"));
	Plug->SetCollisionObjectType(ECC_WorldStatic);
	Plug->SetGenerateOverlapEvents(false);
}

void AQRCaveRubble::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRCaveRubble, Room);
	DOREPLIFETIME(AQRCaveRubble, Gap);
}

void AQRCaveRubble::Setup(AQRCave* InCave, int32 InRoom, double InHalfCm, double InHighCm)
{
	Cave = InCave;
	Room = uint8(InRoom);
	Gap = FVector2f(float(InHalfCm), float(InHighCm));
	MaxHarvestCharges = Charges;
	NodeId = FName(*FString::Printf(TEXT("%s_Rubble_%d"), *InCave->SiteId().ToString(), InRoom));
}

void AQRCaveRubble::BeginPlay()
{
	Super::BeginPlay();
	Heap();
}

// It fills the way from wall to wall. +X runs along the way.
void AQRCaveRubble::Heap()
{
	if (Gap.X <= 0.0f) return;
	QRCaveLife::Drop(Stones);
	const double Half = Gap.X, High = Gap.Y;
	Plug->SetBoxExtent(FVector(QRCaveLife::PlugDeepCm, Half + 40.0, High * 0.5 + 20.0));
	Plug->SetRelativeLocation(FVector(0.0, 0.0, High * 0.5));
	const uint32 Salt = GetTypeHash(FIntVector(GetActorLocation() / 10.0));
	const auto Roll = [Salt](uint32 A, uint32 B) { return QRCave::Rand(Salt, A, B); };
	uint32 N = 0;
	// Big ones below, smaller ones up to the roof.
	for (const double Up : {0.18, 0.5, 0.8})
	{
		const double Wide = Half * FMath::Sqrt(FMath::Max(0.1, 1.0 - FMath::Square(Up * 0.95)));
		const double Size = FMath::Lerp(1.15, 0.7, Up) * 100.0;
		for (double Y = -Wide; Y <= Wide + 1.0; Y += Size * 0.62)
		{
			++N;
			const FVector Middle((Roll(N, 1) - 0.5) * 110.0, Y + (Roll(N, 2) - 0.5) * 24.0, Up * High);
			const FVector Along(Roll(N, 3) - 0.5, Roll(N, 4) - 0.3, Roll(N, 5) - 0.5);
			UStaticMesh* Shape = QRCaveLife::Boulder(int32(Roll(N, 6) * 1000.0));
			if (!Shape) Shape = QRMeshFit::Cube();
			const double Long = Size * (1.0 + 0.5 * Roll(N, 7));
			if (UStaticMeshComponent* Part = QRMeshFit::Bar(this, nullptr, Shape, Middle, Along.GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector),
				FVector::UpVector, FVector(Long, Long * 0.8, Long * 0.72))) Stones.Add(Part);
		}
	}
}

FText AQRCaveRubble::GetInteractVerb() const { return LOCTEXT("Dig", "Dig away"); }

void AQRCaveRubble::OnDepleted_Implementation()
{
	Super::OnDepleted_Implementation();
	if (HasAuthority() && Cave) Cave->DugOut(Room);
}

// ── The host's side ─────────────────────────────────────────────────
int32 AQRCave::FramesWanted(int32 Room) const
{
	return Plan && Room >= 0 && Room < RoomCount() ? QRCave::Frames(Plan->Rooms[size_t(Room)].What) : 0;
}

int32 AQRCave::FramesUp(int32 Room) const
{
	if (!Plan) return 0;
	int32 Up = 0, N = 0;
	for (const QRCave::FFrame& F : QRCave::FramesOf(*Plan))
	{
		if (F.Spot.Room == Room && N < 8) Up += Standing >> N & 1;
		++N;
	}
	return Up;
}

void AQRCave::Live(float DeltaTime)
{
	UWorld* World = GetWorld();
	const AQRGameMode* Mode = World->GetAuthGameMode<AQRGameMode>();
	if (!Mode || Mode->IsWorldBuildActive()) return;
	if (FallRoom >= 0 && World->GetTimeSeconds() >= FallAt)
	{
		const int32 Room = FallRoom;
		FallRoom = -1;
		ComeDown(Room);
	}
	Beat -= DeltaTime;
	if (Beat > 0.0f) return;
	Beat = 0.4f;
	if (NearCm > QRCaveLife::FarCm && Lurker)
	{
		Lurker->Destroy();
		Lurker = nullptr;
	}
	if (NearCm > QRCaveLife::NearCm) return;
	if (!bFurnished) Furnish();

	// Nobody digs, and the rock settles.
	const double Hours = Mode->GetTotalGameHours();
	if (LastHours >= 0.0) for (double& S : Strain) S = QRCave::Settled(S, Hours - LastHours);
	LastHours = Hours;

	// The last pocket of a deep cave has no air that is any good.
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		const AQRCharacter* Who = PC ? Cast<AQRCharacter>(PC->GetPawn()) : nullptr;
		const int32 Room = Who && Who->Exposure ? RoomOf(Who->GetActorLocation()) : -1;
		if (Room < 0 || Plan->Rooms[size_t(Room)].What != QRCave::ERoom::Pocket) continue;
		FQRDangers What;
		What.Air = 1.0f;
		Who->Exposure->Feel(What, 1.0f);
	}
	MindLurker();
}

double AQRCave::StrainOf(int32 Room) const
{
	if (!Strain.IsValidIndex(Room)) return 0.0;
	const AQRGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	return Mode && LastHours >= 0.0 ? QRCave::Settled(Strain[Room], Mode->GetTotalGameHours() - LastHours) : Strain[Room];
}

void AQRCave::Furnish()
{
	bFurnished = true;
	UWorld* World = GetWorld();
	int32 N = 0;
	for (const QRCave::FFrame& F : QRCave::FramesOf(*Plan))
	{
		if (N >= 8) break;                       // one bit each
		const FTransform Where(FRotator(0.0, GetActorRotation().Yaw + F.Spot.Yaw, 0.0), ToWorld({F.Spot.At.X, F.Spot.At.Y, F.Spot.At.Z - 0.04}));
		if (AQRCaveFrame* Frame = World->SpawnActorDeferred<AQRCaveFrame>(AQRCaveFrame::StaticClass(), Where, this, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			Frame->Setup(this, N, F.High * 100.0, (Standing >> N & 1) != 0);
			Frame->FinishSpawning(Where);
			Frames.Add(Frame);
		}
		++N;
	}
	Rubble.SetNum(RoomCount());
	LeftToDig.SetNumZeroed(RoomCount());
	for (int32 Room = 0; Room < RoomCount(); ++Room) if (IsBlocked(Room)) PutRubble(Room, LeftToDig[Room]);
	LeaveCache();
}

void AQRCave::PutRubble(int32 Room, int32 ChargesLeft)
{
	if (!Rubble.IsValidIndex(Room) || Rubble[Room]) return;
	const QRCave::FSpot S = QRCave::Rubble(*Plan, Room);
	const QRCave::FWay& Way = Plan->Ways[size_t(Room)];
	const FTransform Where(FRotator(0.0, GetActorRotation().Yaw + S.Yaw, 0.0), ToWorld(S.At));
	AQRCaveRubble* Heap = GetWorld()->SpawnActorDeferred<AQRCaveRubble>(AQRCaveRubble::StaticClass(), Where, this, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Heap) return;
	Heap->Setup(this, Room, (Way.Half + 0.3) * 100.0, Way.High * 100.0);
	Heap->FinishSpawning(Where);
	if (ChargesLeft > 0 && ChargesLeft < AQRCaveRubble::Charges) Heap->RestoreCharges(ChargesLeft);
	Rubble[Room] = Heap;
}

void AQRCave::LeaveCache()
{
	UWorld* World = GetWorld();
	UQRLootedRegistry* List = World->GetSubsystem<UQRLootedRegistry>();
	const FGuid Id(0x0CA7E5EDu, uint32(Seed), uint32(Index), 1u);
	if (!List || List->HasBeenLooted(Id)) return;
	const std::vector<QRCave::FSpot> Spots = QRCave::Along(*Plan, RoomCount() - 1, 1, 0.55, 34.0, 40.0, 3);
	if (Spots.empty()) return;
	List->MarkLooted(Id);
	int32 Laid = 0;
	for (int32 I = 0; I < int32(UE_ARRAY_COUNT(QRCave::Crew)); ++I)
	{
		const QRCave::FLeft& Thing = QRCave::Crew[I];
		if (QRCave::Rand(uint32(Seed), 8600u, uint32(I)) >= Thing.Chance) continue;
		const UQRItemDefinition* Def = FQRSaveSnapshot::ResolveItemDefinition(FName(ANSI_TO_TCHAR(Thing.Item)));
		if (!Def)
		{
			UE_LOG(LogTemp, Warning, TEXT("[QRCave] no item '%s' for the crew's things"), ANSI_TO_TCHAR(Thing.Item));
			continue;
		}
		const int32 Many = Thing.Low + int32(QRCave::Rand(uint32(Seed), 8601u, uint32(I)) * (Thing.High - Thing.Low + 1));
		const QRCave::FPoint& At = Spots[0].At;
		const FVector Where = ToWorld({At.X + (Laid % 3 - 1) * 0.42, At.Y + (Laid / 3 - 0.5) * 0.42, At.Z + 0.4});
		FActorSpawnParameters How;
		How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AQRWorldItem* Item = World->SpawnActor<AQRWorldItem>(AQRWorldItem::StaticClass(), Where, FRotator(0.0, 47.0 * I, 0.0), How))
		{
			Item->InitializeFrom(Def, FMath::Min(Many, Thing.High));
			++Laid;
		}
	}
}

// Something that looks like part of the floor, in the great room at the far
// end. Killed, the room is empty for four days.
void AQRCave::MindLurker()
{
	const double Hours = LastHours;
	if (Lurker)
	{
		if (!IsValid(Lurker) || Lurker->IsDead())
		{
			QuietUntil = Hours + QRCaveLife::LurkerHours;
			Lurker = nullptr;                    // the body stays
		}
		return;
	}
	if (Hours < QuietUntil) return;
	int32 Deep = -1;
	for (int32 I = 0; I < RoomCount(); ++I) if (Plan->Rooms[size_t(I)].What == QRCave::ERoom::Deep) Deep = I;
	if (Deep < 0 || QRCave::Rand(uint32(Seed), 8700u, uint32(Hours / QRCaveLife::LurkerHours)) >= QRCaveLife::LurkerShare) return;
	const FVector At = ToWorld(Plan->Rooms[size_t(Deep)].At);
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		// It does not turn up before somebody's eyes.
		const APawn* Who = It->Get() ? It->Get()->GetPawn() : nullptr;
		if (Who && (RoomOf(Who->GetActorLocation()) >= 0 || FVector::DistSquared(Who->GetActorLocation(), At) < FMath::Square(2500.0))) return;
	}
	const FTransform Pose(FRotator(0.0, 360.0 * QRCave::Rand(uint32(Seed), 8701u), 0.0), At + FVector(0.0, 0.0, 130.0));
	AQRWildlifeBase* Beast = GetWorld()->SpawnActorDeferred<AQRWildlifeBase>(AQRWildlife_ShellmawAmbusher::StaticClass(), Pose, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Beast) return;
	Beast->FinishSpawning(Pose);
	Lurker = Beast;
}

// ── The roof ────────────────────────────────────────────────────────
void AQRCave::Mind(AQRHarvestableBase* Node)
{
	if (Node && HasAuthority()) Node->OnHarvested.AddUniqueDynamic(this, &AQRCave::OnDug);
}

void AQRCave::OnDug(AQRHarvestableBase* Node, TArray<FQRHarvestYield> Yields)
{
	if (!Node || !Plan) return;
	UQRMissionDirector::Note(this, "FacesDug");
	if (FallRoom >= 0) return;
	const int32 Room = RoomOf(Node->GetActorLocation() + FVector(0.0, 0.0, 70.0));
	if (!Strain.IsValidIndex(Room)) return;
	const int32 Before = QRCave::Says(Strain[Room]);
	Strain[Room] = QRCave::Blow(Strain[Room], FramesUp(Room), FramesWanted(Room), UQRResearchComponent::ColonyBonus(this, TEXT("CaveInReduction")));
	const int32 After = QRCave::Says(Strain[Room]);
	if (After >= 3) BringDown(Room);
	else if (After > Before || After == 2) Multicast_Roof(uint8(Room), uint8(After));
}

void AQRCave::BringDown(int32 Room)
{
	if (!HasAuthority() || !bBuilt || !Strain.IsValidIndex(Room) || FallRoom >= 0) return;
	Strain[Room] = QRCave::FallsAt;
	FallRoom = Room;
	FallAt = GetWorld()->GetTimeSeconds() + QRCave::WarnSeconds;
	Multicast_Roof(uint8(Room), 3);
}

void AQRCave::ComeDown(int32 Room)
{
	if (!Plan || !Strain.IsValidIndex(Room)) return;
	if (!bFurnished) Furnish();
	UWorld* World = GetWorld();
	const QRCave::FRoom& R = Plan->Rooms[size_t(Room)];
	const FVector Middle = ToWorld(R.At);

	// Who stands by a frame that holds is spared.
	TArray<FVector> Held;
	const std::vector<QRCave::FFrame> Places = QRCave::FramesOf(*Plan);
	for (int32 N = 0; N < Frames.Num(); ++N)
		if (Frames[N] && Places[size_t(N)].Spot.Room == Room && Frames[N]->IsUp()) Held.Add(Frames[N]->GetActorLocation());
	const auto Under = [&](const FVector& Where)
	{
		if (RoomOf(Where) != Room || FVector::Dist2D(Where, Middle) > R.Round * 100.0 + 40.0) return false;
		return !Held.ContainsByPredicate([&Where](const FVector& H) { return FVector::Dist2D(H, Where) < QRCave::FrameSavesCm; });
	};

	// Whoever is where the rock comes to lie gets out of it, to their side.
	const QRCave::FSpot Lies = QRCave::Rubble(*Plan, Room);
	const FTransform Way(FRotator(0.0, GetActorRotation().Yaw + Lies.Yaw, 0.0), ToWorld(Lies.At));
	const double HalfWay = (Plan->Ways[size_t(Room)].Half + 0.6) * 100.0;
	const auto Shove = [&](AActor* Who)
	{
		FVector At = Way.InverseTransformPositionNoScale(Who->GetActorLocation());
		const double Free = QRCaveLife::PlugDeepCm + 60.0;
		if (FMath::Abs(At.X) >= Free || FMath::Abs(At.Y) > HalfWay || FMath::Abs(At.Z) > 350.0) return;
		At.X = At.X >= 0.0 ? Free : -Free;
		Who->SetActorLocation(Way.TransformPositionNoScale(At), false, nullptr, ETeleportType::TeleportPhysics);
	};

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		AQRCharacter* Who = It->Get() ? Cast<AQRCharacter>(It->Get()->GetPawn()) : nullptr;
		if (!Who || !Who->Survival) continue;
		if (Under(Who->GetActorLocation()))
		{
			Who->Survival->ApplyDamage(float(QRCave::FallHurts), EQRInjuryType::Concussion, this);
			if (FMath::FRand() < 0.35f) Who->Survival->ApplyDamage(4.0f, EQRInjuryType::Fracture, this);
			Who->NotifyHUD(LOCTEXT("Hit", "The roof came down on you."), EQRNote::Refused);
		}
		Shove(Who);
	}
	for (TActorIterator<AQRNPCActor> It(World); It; ++It)
	{
		if (Under(It->GetActorLocation() + FVector(0.0, 0.0, 60.0))) UGameplayStatics::ApplyDamage(*It, float(QRCave::FallHurts), nullptr, this, nullptr);
		if (IsValid(*It)) Shove(*It);
	}
	for (TActorIterator<AQRWildlifeBase> It(World); It; ++It)
	{
		if (It->IsDead()) continue;
		if (Under(It->GetActorLocation())) It->TakeDamage_Wildlife(float(QRCave::FallHurts) * 3.0f, this);
		if (IsValid(*It)) Shove(*It);
	}

	// Frames that were not enough break.
	for (int32 N = 0; N < Frames.Num(); ++N)
	{
		if (!Frames[N] || Places[size_t(N)].Spot.Room != Room) continue;
		Frames[N]->SetUp(false);
		Standing &= uint8(~(1u << N));
	}
	Strain[Room] = QRCave::AfterFall;
	Blocked |= uint8(1u << Room);
	PutRubble(Room, 0);
	Multicast_Roof(uint8(Room), 4);
}

void AQRCave::FramePutUp(int32 Frame, AQRCharacter* By)
{
	if (!HasAuthority() || !Plan || !Frames.IsValidIndex(Frame) || !Frames[Frame] || Frames[Frame]->IsUp()) return;
	Standing |= uint8(1u << Frame);
	Frames[Frame]->SetUp(true);
	const std::vector<QRCave::FFrame> Places = QRCave::FramesOf(*Plan);
	const int32 Room = Places[size_t(Frame)].Spot.Room;
	Strain[Room] = FMath::Max(0.0, Strain[Room] - QRCave::FrameTakes);
	Multicast_Roof(uint8(Room), 5);
	UQRMissionDirector::Note(this, "Shored");
	if (!By) return;
	const int32 Missing = FramesWanted(Room) - FramesUp(Room);
	By->NotifyHUD(Missing <= 0 ? LOCTEXT("Holds", "The roof holds. Dig as long as you like in here.")
		: Missing == 1 ? LOCTEXT("OneMore", "That helps. One more frame and this roof holds.")
		: FText::Format(LOCTEXT("More", "That helps. {0} more frames and this roof holds."), Missing), EQRNote::Good);
}

void AQRCave::DugOut(int32 Room)
{
	if (!HasAuthority() || !Rubble.IsValidIndex(Room)) return;
	Blocked &= uint8(~(1u << Room));
	// It is in the middle of being dug: gone a moment later.
	if (Rubble[Room]) Rubble[Room]->SetLifeSpan(0.05f);
	Rubble[Room] = nullptr;
	LeftToDig[Room] = 0;
	UQRMissionDirector::Note(this, "Cleared");
}

void AQRCave::Multicast_Roof_Implementation(uint8 Room, uint8 What)
{
	if (!bBuilt || int32(Room) >= RoomCount()) return;
	const QRCave::FRoom& R = Plan->Rooms[size_t(Room)];
	const FVector Under = ToWorld({R.At.X, R.At.Y, R.At.Z + R.High * 0.7});
	AQRCharacter* Me = nullptr;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		if (const APlayerController* PC = It->Get(); PC && PC->IsLocalController()) Me = Cast<AQRCharacter>(PC->GetPawn());
	if (!Me || FVector::DistSquared(Me->GetActorLocation(), Under) > FMath::Square(12000.0)) return;
	const bool bInside = RoomOf(Me->GetActorLocation()) >= 0;
	const auto Dust = [&](double Size)
	{
		if (UParticleSystemComponent* Cloud = QRMeshFit::Emit(GetRootComponent(), TEXT("P_Myst_Strong"),
			GetActorTransform().InverseTransformPositionNoScale(ToWorld({R.At.X, R.At.Y, R.At.Z + 0.6})), FRotator::ZeroRotator, Size))
		{
			FTimerHandle Later;
			TWeakObjectPtr<UParticleSystemComponent> Weak(Cloud);
			GetWorld()->GetTimerManager().SetTimer(Later, FTimerDelegate::CreateWeakLambda(this, [Weak]
			{
				if (UParticleSystemComponent* Old = Weak.Get()) { Old->Deactivate(); Old->bAutoDestroy = true; }
			}), 4.0f, false);
		}
	};
	switch (What)
	{
	case 1:
		QRUISound::PlayCue(this, Under, TEXT("Wood_and_Door_Creak_01"), 0.7f, 0.55f);
		if (bInside) Me->NotifyHUD(LOCTEXT("Creaks", "The roof creaks. Timber frames would hold it."), EQRNote::Plain);
		break;
	case 2:
		QRUISound::PlayCue(this, Under, TEXT("Rock_Impact_11"), 0.8f, 0.8f);
		DropStones(Room, 4, 0.8);
		if (bInside) Me->NotifyHUD(LOCTEXT("Cracks", "Stones come loose above you. Put up frames, or stop digging here."), EQRNote::Refused);
		break;
	case 3:
		QRUISound::PlayCue(this, Under, TEXT("Rock_Large_Debris_1-3"), 1.0f, 0.7f);
		DropStones(Room, 9, QRCave::WarnSeconds);
		if (bInside) Me->NotifyHUD(LOCTEXT("Falls", "The roof is coming down! Get out, or under a frame."), EQRNote::Refused);
		break;
	case 4:
		QRUISound::PlayCue(this, Under, TEXT("Explosion_Medium_2-1"), 1.0f, 0.5f);
		QRUISound::PlayCue(this, Under, TEXT("Rock_Large_Debris_1-3"), 1.0f, 0.9f);
		DropStones(Room, 22, 0.35);
		Dust(1.4);
		if (ShutsIn(RoomOf(Me->GetActorLocation()), Room))
			Me->NotifyHUD(LOCTEXT("Shut", "Fallen rock lies in the way out. Dig it away, with a pick if you have one."), EQRNote::Plain);
		break;
	case 5:
		QRUISound::PlayCue(this, Under, TEXT("Nail_Wood_1-1"), 0.8f, 0.9f);
		break;
	default:
		break;
	}
}

// Whether the rock before one room lies between another and daylight.
bool AQRCave::ShutsIn(int32 Where, int32 Fallen) const
{
	while (Where >= 0 && Where != Fallen) Where = Plan->Rooms[size_t(Where)].From;
	return Where >= 0;
}

void AQRCave::DropStones(int32 Room, int32 Count, double Seconds)
{
	const QRCave::FRoom& R = Plan->Rooms[size_t(Room)];
	for (int32 I = 0; I < Count && FallShapes.Num() < 60; ++I)
	{
		const double Turned = FMath::FRandRange(0.0, UE_DOUBLE_TWO_PI), Far = FMath::Sqrt(FMath::FRand()) * R.Round * 0.8;
		QRCave::FPoint P{R.At.X + Far * FMath::Cos(Turned), R.At.Y + Far * FMath::Sin(Turned), R.At.Z + 0.8};
		while (P.Z < R.At.Z + 8.0 && QRCave::Air(*Plan, P) < 0.0) P.Z += 0.1;
		const double Size = Count > 12 ? FMath::FRandRange(30.0, 95.0) : FMath::FRandRange(10.0, 32.0);
		UStaticMesh* Shape = QRCaveLife::Boulder(FMath::RandRange(0, 999));
		if (!Shape) return;
		FStone S;
		S.Wait = FMath::FRandRange(0.0, Seconds);
		S.From = P.Z * 100.0;
		S.To = R.At.Z * 100.0 + Size * 0.22;
		const FVector Middle = FVector(P.X * 100.0, P.Y * 100.0, S.From) + Shift;
		UStaticMeshComponent* Part = QRMeshFit::Bar(this, nullptr, Shape, Middle, FMath::VRand(), FVector::UpVector, FVector(Size, Size * 0.8, Size * 0.7));
		if (!Part) return;
		Part->SetVisibility(false);
		Fall.Add(S);
		FallShapes.Add(Part);
	}
}

void AQRCave::MoveStones(float DeltaTime)
{
	for (int32 I = Fall.Num() - 1; I >= 0; --I)
	{
		FStone& S = Fall[I];
		UStaticMeshComponent* Part = FallShapes[I];
		if (S.Wait > 0.0)
		{
			S.Wait -= DeltaTime;
			if (S.Wait <= 0.0 && Part) Part->SetVisibility(true);
			continue;
		}
		const double Way = S.From - S.To;
		if (S.Lies <= 0.0)
		{
			const double Before = FMath::Min(Way, 490.0 * S.Fall * S.Fall);
			S.Fall += DeltaTime;
			const double Now = FMath::Min(Way, 490.0 * S.Fall * S.Fall);
			if (Part) Part->AddRelativeLocation(FVector(0.0, 0.0, Before - Now));
			if (Now >= Way) S.Lies = 0.001;
			continue;
		}
		S.Lies += DeltaTime;
		if (S.Lies < QRCaveLife::StonesLieSeconds) continue;
		if (Part) Part->DestroyComponent();
		Fall.RemoveAtSwap(I);
		FallShapes.RemoveAtSwap(I);
	}
}

// ── Kept ────────────────────────────────────────────────────────────
void AQRCave::Capture(FQRCaveSaveData& Out) const
{
	Out.Id = SiteId();
	Out.Strain.Reset();
	for (const double S : Strain) Out.Strain.Add(float(S));
	Out.Frames = Standing;
	Out.Blocked = Blocked;
	Out.LeftToDig = LeftToDig;
	for (int32 I = 0; I < Rubble.Num() && I < Out.LeftToDig.Num(); ++I)
		if (Rubble[I]) Out.LeftToDig[I] = uint8(FMath::Clamp(Rubble[I]->RemainingCharges, 0, 255));
	Out.QuietUntil = QuietUntil;
	Out.LastHours = LastHours;
}

void AQRCave::Restore(const FQRCaveSaveData& In)
{
	if (!MakePlan()) return;
	for (int32 I = 0; I < Strain.Num(); ++I) Strain[I] = In.Strain.IsValidIndex(I) ? FMath::Clamp(double(In.Strain[I]), 0.0, QRCave::FallsAt) : 0.0;
	Standing = In.Frames;
	Blocked = uint8(In.Blocked & ((1u << RoomCount()) - 1u));
	LeftToDig = In.LeftToDig;
	QuietUntil = In.QuietUntil;
	LastHours = In.LastHours;
	FallRoom = -1;
	for (const TObjectPtr<AQRCaveFrame>& Frame : Frames) if (Frame) Frame->Destroy();
	for (const TObjectPtr<AQRCaveRubble>& Heap : Rubble) if (Heap) Heap->Destroy();
	Frames.Reset();
	Rubble.Reset();
	if (Lurker) Lurker->Destroy();
	Lurker = nullptr;
	bFurnished = false;
}

#undef LOCTEXT_NAMESPACE
