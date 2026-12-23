#include "QRFaunaStreamer.h"
#include "Wildlife/QRFaunaTraits.h"
#include "QRSaveTypes.h"
#include "QRWorldGenSpawner.h"
#include "QRWorldGenSubsystem.h"
#include "QRFaunaSpawnRule.h"
#include "QRFaunaPlacement.h"
#include "QRWildlifeBase.h"
#include "QRMountHusbandryComponent.h"
#include "QRRemnantSite.h"
#include "QRCave.h"
#include "QRResourceStreamer.h"
#include "QRWaterSource.h"
#include "QRCrashClearing.h"
#include "QRGameMode.h"
#include "QRWorldClock.h"
#include "Wildlife/QRWildlife_ColonyDog.h"
#include "Wildlife/QRWildlife_Elites.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/Brush.h"
#include "Engine/HitResult.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "CollisionQueryParams.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Volume.h"
#include "HAL/IConsoleManager.h"
#include "Sound/SoundBase.h"

namespace QRFaunaStream
{
	static TAutoConsoleVariable<int32> CVarOn(
		TEXT("qr.FaunaStream"), 1,
		TEXT("1 = wildlife streams in around every player across the whole map. 0 = the older one-shot worldgen fill (set before starting a game); turning it off in play removes the calm streamed animals."),
		ECVF_Default);

	static TAutoConsoleVariable<int32> CVarLog(
		TEXT("qr.FaunaStream.Log"), 0,
		TEXT("1 = log each herd the fauna streamer sets up or lets go."),
		ECVF_Default);

	constexpr uint8 AllSlots = uint8((1 << QRFaunaCells::Slots) - 1);

	static bool IsWet(FName Biome)
	{
		static const FName Wet[] = { TEXT("WetBasins"), TEXT("ShallowFens"), TEXT("MeltlineEdges"), TEXT("MossFields") };
		for (const FName& W : Wet) if (W == Biome) return true;
		return false;
	}

	static bool IsBusy(EQRWildlifeAIState S)
	{
		return S == EQRWildlifeAIState::Fleeing || S == EQRWildlifeAIState::Stalking
			|| S == EQRWildlifeAIState::Charging || S == EQRWildlifeAIState::Attacking
			|| S == EQRWildlifeAIState::Fleeing_Injured || S == EQRWildlifeAIState::Scavenging;
	}

	static bool IsFighting(EQRWildlifeAIState S)
	{
		return S == EQRWildlifeAIState::Stalking || S == EQRWildlifeAIState::Charging || S == EQRWildlifeAIState::Attacking;
	}

	// Tame or ridden animals belong to a player, not to a territory. So does
	// one that is being fed: it used to be let go with its herd when the player
	// walked home between two feeds, and its trust with it.
	static bool IsKept(const AQRWildlifeBase* A)
	{
		if (A->IsA<AQRWildlife_ColonyDog>()) return true;
		const UQRMountHusbandryComponent* Care = A->FindComponentByClass<UQRMountHusbandryComponent>();
		return Care && Care->IsKept();
	}

	static bool IsLured(const AQRWildlifeBase* A)
	{
		const UQRMountHusbandryComponent* Care = A->FindComponentByClass<UQRMountHusbandryComponent>();
		return Care && Care->IsLured();
	}
}

AQRFaunaStreamer::AQRFaunaStreamer()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

bool AQRFaunaStreamer::IsEnabled()
{
	return QRFaunaStream::CVarOn.GetValueOnGameThread() != 0;
}

AQRFaunaStreamer* AQRFaunaStreamer::Find(const UWorld* World)
{
	if (!World) return nullptr;
	for (TActorIterator<AQRFaunaStreamer> It(World); It; ++It) return *It;
	return nullptr;
}

AQRFaunaStreamer* AQRFaunaStreamer::Ensure(UWorld* World)
{
	if (!World || !World->IsGameWorld() || World->GetNetMode() == NM_Client) return nullptr;
	if (AQRFaunaStreamer* Have = Find(World)) return Have;
	FActorSpawnParameters Args;
	Args.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World->SpawnActor<AQRFaunaStreamer>(AQRFaunaStreamer::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Args);
}

void AQRFaunaStreamer::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority()) { SetActorTickEnabled(false); return; }
	if (UQRWorldGenSubsystem* Sub = GetWorld()->GetSubsystem<UQRWorldGenSubsystem>())
	{
		WorldGen = Sub;
		Sub->OnWorldGenComplete.AddDynamic(this, &AQRFaunaStreamer::HandleWorldGenComplete);
		if (Sub->bGenerated) { KnownSeed = Sub->WorldSeed; bSeedKnown = true; }
	}
}

void AQRFaunaStreamer::HandleWorldGenComplete()
{
	const UQRWorldGenSubsystem* Sub = WorldGen.Get();
	if (!Sub) return;
	// A new seed is a different map: old hunting records point at other
	// ground. The same seed again (a load) keeps them.
	const bool bNewWorld = bSeedKnown && Sub->WorldSeed != KnownSeed;
	KnownSeed = Sub->WorldSeed;
	bSeedKnown = true;
	ResetAll(bNewWorld);
}

float AQRFaunaStreamer::CellCm() const
{
	const UQRWorldGenSubsystem* Sub = WorldGen.Get();
	return FMath::Max(Sub ? Sub->CellSizeMeters : 128.0f, 32.0f) * 300.0f;   // three worldgen cells
}

double AQRFaunaStreamer::NowHours() const
{
	const UWorld* W = GetWorld();
	if (const AQRGameMode* GM = W ? W->GetAuthGameMode<AQRGameMode>() : nullptr) return GM->GetTotalGameHours();
	return W ? W->GetTimeSeconds() / 50.0 : 0.0;
}

FIntPoint AQRFaunaStreamer::CellAt(const FVector& P) const
{
	const double C = CellCm();
	return FIntPoint(FMath::FloorToInt32(P.X / C), FMath::FloorToInt32(P.Y / C));
}

void AQRFaunaStreamer::GatherViewers(TArray<FQRFaunaViewer>& Out) const
{
	const UWorld* W = GetWorld();
	if (!W) return;
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		const APawn* Body = PC ? PC->GetPawn() : nullptr;
		if (!Body) continue;
		FQRFaunaViewer V;
		V.At = Body->GetActorLocation();
		FRotator Look;
		PC->GetPlayerViewPoint(V.Eye, Look);
		V.Facing = Look.Vector();
		Out.Add(V);
	}
}

double AQRFaunaStreamer::NearestViewer(const TArray<FQRFaunaViewer>& Viewers, const FVector& P) const
{
	double Best = TNumericLimits<double>::Max();
	for (const FQRFaunaViewer& V : Viewers) Best = FMath::Min(Best, FVector::DistSquared2D(V.At, P));
	return FMath::Sqrt(Best);
}

bool AQRFaunaStreamer::InFrontOfAnyone(const TArray<FQRFaunaViewer>& Viewers, const FVector& P, double Within) const
{
	for (const FQRFaunaViewer& V : Viewers)
	{
		const FVector To = P - V.Eye;
		if (To.SizeSquared() > Within * Within) continue;
		if (FVector::DotProduct(To.GetSafeNormal(), V.Facing) > 0.25) return true;
	}
	return false;
}

bool AQRFaunaStreamer::SeenByAnyone(const TArray<FQRFaunaViewer>& Viewers, const FVector& P) const
{
	const UWorld* W = GetWorld();
	const double Sight = SightRangeM * 100.0;
	const FVector Chest = P + FVector(0.0, 0.0, 120.0);
	for (const FQRFaunaViewer& V : Viewers)
	{
		const FVector To = Chest - V.Eye;
		if (To.SizeSquared() > Sight * Sight) continue;
		if (FVector::DotProduct(To.GetSafeNormal(), V.Facing) <= 0.25) continue;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(QRFaunaSight), false);
		if (!W->LineTraceTestByObjectType(V.Eye, Chest, FCollisionObjectQueryParams(ECC_WorldStatic), Query)) return true;
	}
	return false;
}

UClass* AQRFaunaStreamer::ResolveClass(const FQRFaunaEntry& Entry)
{
	if (Entry.ActorClass.IsNull()) return nullptr;
	const FSoftObjectPath Path = Entry.ActorClass.ToSoftObjectPath();
	if (UClass** Known = ClassCache.Find(Path)) return *Known;
	// Species classes are native: this is a lookup, not a disk load.
	UClass* Loaded = Entry.ActorClass.LoadSynchronous();
	if (Loaded && !Loaded->IsChildOf(AQRWildlifeBase::StaticClass())) Loaded = nullptr;
	ClassCache.Add(Path, Loaded);
	if (Loaded)
	{
		HeldClasses.AddUnique(Loaded);
		Warm(Loaded);
	}
	return Loaded;
}

void AQRFaunaStreamer::Warm(UClass* Cls)
{
	// Start loading the body and its clips when a territory is first set
	// up, 500 m out, so the first animal of a species does not load them
	// in the frame it spawns.
	const AQRWildlifeBase* Animal = Cast<AQRWildlifeBase>(Cls->GetDefaultObject());
	if (!Animal) return;
	TArray<FSoftObjectPath> Paths;
	auto Want = [&Paths](const FSoftObjectPath& P) { if (P.IsValid()) Paths.AddUnique(P); };
	Want(Animal->DefaultBodyMesh.ToSoftObjectPath());
	Want(Animal->IdleAnim.ToSoftObjectPath());
	Want(Animal->WalkAnim.ToSoftObjectPath());
	Want(Animal->RunAnim.ToSoftObjectPath());
	if (Paths.Num() == 0) return;
	WarmHandles.Add(UAssetManager::GetStreamableManager().RequestAsyncLoad(Paths, FStreamableDelegate()));
}

bool AQRFaunaStreamer::RollSlot(const FIntPoint& Cell, int32 Slot, bool bNight, FRolled& Out)
{
	UQRWorldGenSubsystem* Sub = WorldGen.Get();
	AQRWorldGenSpawner* Rules = RuleSource.Get();
	if (!Sub || !Rules) return false;

	const double C = CellCm();
	const FVector Middle((Cell.X + 0.5) * C, (Cell.Y + 0.5) * C, 0.0);
	int32 CX = 0, CY = 0;
	if (!Sub->WorldToCell(Middle, CX, CY)) return false;          // off the map
	const int32 Index = CY * Sub->GridW + CX;
	if (!Sub->Cells.IsValidIndex(Index)) return false;
	const FQRWorldCell& Ground = Sub->Cells[Index];
	const FName Biome = Ground.MacroBiome;
	if (Biome == TEXT("HazardBelt")) return false;

	const UQRFaunaSpawnRule* Rule = Rules->FindFaunaRule(Biome);
	if (!Rule || Rule->Entries.Num() == 0) return false;

	TArray<QRFaunaCells::FEntry, TInlineAllocator<12>> Entries;
	for (const FQRFaunaEntry& E : Rule->Entries)
	{
		Entries.Add(QRFaunaCells::FEntry{ double(E.Weight), E.MinGroupSize, E.MaxGroupSize, E.bIsPredator });
	}
	const double CellKm2 = (C / 100000.0) * (C / 100000.0);
	const double PerSlot = double(FaunaPerKm2) * CellKm2 * double(Rule->SpawnDensityMultiplier) / QRFaunaCells::Slots;
	Out.Group = QRFaunaCells::Roll(Sub->WorldSeed, Cell.X, Cell.Y, Slot, Entries.GetData(), Entries.Num(),
		PerSlot, double(Rule->MaxPredatorFraction), bNight);
	if (Out.Group.Entry < 0) return false;

	const FQRFaunaEntry& Picked = Rule->Entries[Out.Group.Entry];
	// Too near the rim for this one: the slot stays empty.
	const double Depth = QRFaunaCells::Depth(Ground.DistKm, Sub->WorldMapSizeKm);
	if (Depth < Picked.MinDepth) return false;
	Out.Cls = ResolveClass(Picked);
	Out.bPredator = Picked.bIsPredator;
	Out.bElite = false;
	Out.Anchor = FVector((Cell.X + Out.Group.U) * C, (Cell.Y + Out.Group.V) * C, 0.0);
	if (!Out.Cls) return false;

	// Deep in the map the slot may hold the elite of its species instead,
	// until somebody has killed or tamed it.
	const FName Species = GetDefault<AQRWildlifeBase>(Out.Cls)->SpeciesId;
	Out.Habit = QRHerd::Of(TCHAR_TO_ANSI(*Species.ToString()));
	const FQREliteKind Kind = FQREliteKind::Of(Species);
	if (Kind.Cls && QRElites::Rolls(Sub->WorldSeed, Cell.X, Cell.Y, Slot, Depth, Kind.Rules->MinDepth))
	{
		const int32 Size = QRElites::Size(Sub->WorldSeed, Cell.X, Cell.Y, Slot, *Kind.Rules);
		const QRFaunaCells::FCellMemory* Known = Memory.Find(FIntVector(Cell.X, Cell.Y, Slot));
		if (!Known || Known->Taken < Size)
		{
			Out.Cls = Kind.Cls;
			Out.Group.Size = Size;
			Out.bElite = true;
			Out.Habit = nullptr;   // the big ones hold their ground
		}
	}
	return true;
}

FVector AQRFaunaStreamer::PlaceGroup(const FIntPoint& Cell, int32 Slot, const FRolled& R, bool bNight, double HourOfDay,
	bool& bTooEarly)
{
	bTooEarly = false;
	const UQRWorldGenSubsystem* Sub = WorldGen.Get();
	const double C = CellCm();
	if (!Sub || !R.Cls) return R.Anchor;

	using ELurk = AQRWildlifeBase::ELurk;
	const ELurk Lurk = GetDefault<AQRWildlifeBase>(R.Cls)->Lurk;
	if (Lurk == ELurk::Water)
	{
		// The pools near a player are there already. None within a territory's
		// width: it is placed like any other hunter.
		const AQRWaterSource* Pool = nullptr;
		double PoolD = C * C;
		for (TActorIterator<AQRWaterSource> It(GetWorld()); It; ++It)
		{
			if (It->IsA<AQRWaterSource_Runoff>()) continue;   // never at the crash site
			const double D = FVector::DistSquared2D(It->GetActorLocation(), R.Anchor);
			if (D < PoolD) { PoolD = D; Pool = *It; }
		}
		if (Pool)
		{
			const FVector At = Pool->GetActorLocation();
			const double Turn = R.Group.U * 2.0 * UE_DOUBLE_PI;
			return FVector(At.X + FMath::Cos(Turn) * QRFaunaCells::PoolRimCm,
				At.Y + FMath::Sin(Turn) * QRFaunaCells::PoolRimCm, 0.0);
		}
		// Pools stream in with the plants around them. No plants there yet: ask
		// again later instead of settling the pack on dry land for good.
		for (TActorIterator<AQRResourceStreamer> It(GetWorld()); It; ++It)
			if (!It->IsLiveAt(R.Anchor)) bTooEarly = true;
	}

	if (R.bPredator || Lurk != ELurk::Anywhere) return HuntingGround(Cell, Slot, R, bNight);
	return ByTheClock(R.Anchor, Slot, R.Group.U, R.Group.V, HourOfDay);
}

FVector AQRFaunaStreamer::HuntingGround(const FIntPoint& Cell, int32 Slot, const FRolled& R, bool bNight)
{
	// Hunters keep near the closest herd in this or a neighbouring territory.
	using ELurk = AQRWildlifeBase::ELurk;
	const ELurk Lurk = GetDefault<AQRWildlifeBase>(R.Cls)->Lurk;
	FVector Best = R.Anchor;
	double BestD = TNumericLimits<double>::Max();
	bool bOnItsTrail = false;
	const auto Consider = [&](const FRolled& Other, const FVector& At, double Within)
	{
		if (Other.bPredator) return;
		const AQRWildlifeBase* Herd = GetDefault<AQRWildlifeBase>(Other.Cls);
		if (Herd->Lurk != ELurk::Anywhere || (Lurk == ELurk::Herd && Herd->MassKg < QRFaunaCells::HerdMinKg)) return;
		const double D = FVector::DistSquared2D(At, R.Anchor);
		if (D < BestD && D < Within * Within) { BestD = D; Best = At; bOnItsTrail = Other.Habit != nullptr; }
	};
	for (int32 DX = -1; DX <= 1; ++DX)
	{
		for (int32 DY = -1; DY <= 1; ++DY)
		{
			for (int32 S = 0; S < QRFaunaCells::Slots; ++S)
			{
				if (DX == 0 && DY == 0 && S == Slot) continue;
				FRolled Other;
				if (RollSlot(FIntPoint(Cell.X + DX, Cell.Y + DY), S, bNight, Other) && !Other.Habit) Consider(Other, Other.Anchor, 1.0e9);
			}
		}
	}
	// Herds on their round come and go. A trap lies where one feeds now; a
	// pack is some hours behind it.
	for (const TPair<FIntVector, FHerd>& Pair : Herds)
	{
		Consider(Pair.Value.Rolled, HerdAt(Pair.Value, HerdDays - (Lurk == ELurk::Herd ? 0.0 : QRHerd::FollowLagDays)), 1.5 * CellCm());
	}
	if (Lurk == ELurk::Herd)
	{
		// A trap or a mite patch lies where the herd feeds.
		const double Way = FMath::Sqrt(BestD);
		return FVector(QRFaunaCells::Beside(R.Anchor.X, Best.X, QRFaunaCells::BesideHerdCm, Way),
			QRFaunaCells::Beside(R.Anchor.Y, Best.Y, QRFaunaCells::BesideHerdCm, Way), 0.0);
	}
	const double Share = bOnItsTrail ? QRFaunaCells::TrailShare : QRFaunaCells::HerdShare;
	return FVector(QRFaunaCells::Pull(R.Anchor.X, Best.X, Share), QRFaunaCells::Pull(R.Anchor.Y, Best.Y, Share), 0.0);
}

double AQRFaunaStreamer::HourOfDay() const
{
	return FMath::Fmod(NowHours() + QRWorldClock::DawnHour, 24.0);   // the clock starts at dawn
}

FVector AQRFaunaStreamer::ByTheClock(const FVector& Graze, int32 Slot, double U, double V, double Hour) const
{
	// Herds follow the clock where the territory has the place for it:
	// wet ground to drink at dawn and dusk, cave country to lie up at night.
	const QRFaunaCells::EPlace Want = QRFaunaCells::PlaceAt(Hour);
	const UQRWorldGenSubsystem* Sub = WorldGen.Get();
	if (Want == QRFaunaCells::EPlace::Feed || !Sub) return Graze;
	const FIntPoint Cell = CellAt(Graze);
	const double C = CellCm(), Sub3 = C / 3.0;
	const int32 Start = int32(QRFaunaCells::Key(Sub->WorldSeed, Cell.X, Cell.Y, Slot, 7) % 9ull);
	for (int32 I = 0; I < 9; ++I)
	{
		const int32 N = (Start + I) % 9;
		const FVector At((Cell.X * C) + (N % 3 + 0.5) * Sub3, (Cell.Y * C) + (N / 3 + 0.5) * Sub3, 0.0);
		int32 CX = 0, CY = 0;
		if (!Sub->WorldToCell(At, CX, CY)) continue;
		const int32 Index = CY * Sub->GridW + CX;
		if (!Sub->Cells.IsValidIndex(Index)) continue;
		const FQRWorldCell& Ground = Sub->Cells[Index];
		const bool bFits = Want == QRFaunaCells::EPlace::Water
			? QRFaunaStream::IsWet(Ground.MacroBiome)
			: (Ground.HabitatFlags & static_cast<uint8>(EQRHabitatFlag::Caves)) != 0;
		if (!bFits) continue;
		return At + FVector((U - 0.5) * Sub3 * 0.6, (V - 0.5) * Sub3 * 0.6, 0.0);
	}
	return Graze;
}

int32 AQRFaunaStreamer::HeadsLeft(const FIntVector& Key, const FRolled& R)
{
	int32 Lost = 0;
	if (QRFaunaCells::FCellMemory* M = Memory.Find(Key))
	{
		QRFaunaCells::Settle(*M, NowHours(), RecoverHoursPerHead);
		Lost = R.bElite ? M->Taken : M->Lost;
		if (M->Empty()) Memory.Remove(Key);
	}
	return QRFaunaCells::Alive(R.Group.Size, Lost);
}

bool AQRFaunaStreamer::TryGroup(const FIntPoint& Cell, int32 Slot, const TArray<FQRFaunaViewer>& Viewers, bool bPriming)
{
	const FIntVector Key(Cell.X, Cell.Y, Slot);
	if (Live.Contains(Key)) return true;   // still out there from the last visit

	FRolled R;
	if (!RollSlot(Cell, Slot, bWasNight, R)) return true;   // empty: settled
	if (R.Habit) return true;                               // on its round: RefreshHerds
	if (HeadsLeft(Key, R) <= 0) return true;                // hunted out for now

	bool bTooEarly = false;
	const FVector Anchor = PlaceGroup(Cell, Slot, R, bWasNight, HourOfDay(), bTooEarly);
	return !bTooEarly && Appear(Key, R, Anchor, Viewers, bPriming) != nullptr;
}

FQRFaunaLiveGroup* AQRFaunaStreamer::Appear(const FIntVector& Key, const FRolled& R, const FVector& Anchor,
	const TArray<FQRFaunaViewer>& Viewers, bool bPriming)
{
	// Herds keep off a Remnant site that is awake or lived in.
	if (!R.bPredator && AQRRemnantSite::HerdsKeepOff(GetWorld(), Anchor)) return nullptr;
	const int32 Alive = HeadsLeft(Key, R);
	const double Nearest = NearestViewer(Viewers, Anchor);
	const bool bSeen = !bPriming && Nearest < SightRangeM * 100.0 && SeenByAnyone(Viewers, Anchor);
	if (!QRFaunaCells::CanAppear(Nearest, bSeen, bPriming, TooCloseM * 100.0, SightRangeM * 100.0)) return nullptr;
	if (LiveAnimals + Queue.Num() + Alive > MaxLive) return nullptr;   // try again when there is room

	FQRFaunaLiveGroup& G = Live.Add(Key);
	G.Cls = R.Cls;
	G.Anchor = Anchor;
	G.Ground = R.Anchor;
	G.U = R.Group.U;
	G.V = R.Group.V;
	G.bHunters = R.bPredator && GetDefault<AQRWildlifeBase>(R.Cls)->Lurk == AQRWildlifeBase::ELurk::Anywhere;
	G.Size = R.Group.Size;
	G.bElite = R.bElite;
	G.HerdId = R.Group.Size > 1 ? R.Group.HerdId : 0;
	G.Queued = Alive;
	for (int32 I = 0; I < Alive; ++I) Queue.Add(FQRFaunaQueued{ Key, I });

	if (QRFaunaStream::CVarLog.GetValueOnGameThread() != 0)
	{
		UE_LOG(LogTemp, Log, TEXT("[QRFauna] cell (%d,%d) slot %d: %d of %d %s, %.0f m from the nearest player"),
			Key.X, Key.Y, Key.Z, Alive, R.Group.Size, *R.Cls->GetName(), Nearest / 100.0);
	}
	return &G;
}

void AQRFaunaStreamer::RefreshCells(const TArray<FQRFaunaViewer>& Viewers, bool bPriming)
{
	const double C = CellCm();
	const double Appear = AppearRangeM * 100.0;
	const int32 Reach = FMath::CeilToInt32(Appear / C);
	for (const FQRFaunaViewer& V : Viewers)
	{
		const FIntPoint Home = CellAt(V.At);
		for (int32 DX = -Reach; DX <= Reach; ++DX)
		{
			for (int32 DY = -Reach; DY <= Reach; ++DY)
			{
				const FIntPoint Cell(Home.X + DX, Home.Y + DY);
				const FVector Middle((Cell.X + 0.5) * C, (Cell.Y + 0.5) * C, 0.0);
				if (FVector::DistSquared2D(Middle, V.At) > Appear * Appear) continue;
				uint8& Done = Cells.FindOrAdd(Cell);
				if (Done == QRFaunaStream::AllSlots) continue;
				for (int32 S = 0; S < QRFaunaCells::Slots; ++S)
				{
					if (Done & (1 << S)) continue;
					if (TryGroup(Cell, S, Viewers, bPriming)) Done |= uint8(1 << S);
				}
			}
		}
	}
}

void AQRFaunaStreamer::CountLosses()
{
	const double Now = NowHours();
	for (TPair<FIntVector, FQRFaunaLiveGroup>& Pair : Live)
	{
		FQRFaunaLiveGroup& G = Pair.Value;
		for (int32 I = G.Members.Num() - 1; I >= 0; --I)
		{
			AQRWildlifeBase* A = G.Members[I].Get();
			// Killed (by anyone), or tamed and led away: the territory is one short.
			if (A && !A->IsDead() && !QRFaunaStream::IsKept(A)) continue;
			if (A && !A->IsDead())
			{
				Mind(A);
				UQRMountHusbandryComponent* Care = G.bElite ? A->FindComponentByClass<UQRMountHusbandryComponent>() : nullptr;
				if (Care) Care->EliteGround = Pair.Key;
			}
			if (G.bElite) ++Memory.FindOrAdd(Pair.Key).Taken;
			else if (Pair.Key.Z < QRFaunaCells::Slots) QRFaunaCells::Lose(Memory.FindOrAdd(Pair.Key), Now, RecoverHoursPerHead);
			G.Members.RemoveAtSwap(I);
			--LiveAnimals;
		}
	}
}

void AQRFaunaStreamer::Mind(AQRWildlifeBase* Animal)
{
	if (Animal) Strays.AddUnique(Animal);
}

void AQRFaunaStreamer::Sweep(const TArray<FQRFaunaViewer>& Viewers)
{
	CountLosses();

	const double Leave = LeaveRangeM * 100.0;
	const double Far = FarRangeM * 100.0;
	for (int32 I = Strays.Num() - 1; I >= 0; --I)
	{
		AQRWildlifeBase* A = Strays[I].Get();
		const UQRMountHusbandryComponent* Care = A ? A->FindComponentByClass<UQRMountHusbandryComponent>() : nullptr;
		if (!Care || A->IsDead() || Care->bIsTamed)
		{
			Strays.RemoveAtSwap(I);   // gone, or somebody's for good
			continue;
		}
		if (QRFaunaStream::IsKept(A) || NearestViewer(Viewers, A->GetActorLocation()) <= Leave) continue;
		// Nobody kept it: an elite is back on its own ground.
		if (Care->EliteGround.Z >= 0)
		{
			if (QRFaunaCells::FCellMemory* M = Memory.Find(Care->EliteGround)) M->Taken = FMath::Max(0, M->Taken - 1);
			if (uint8* Done = Cells.Find(FIntPoint(Care->EliteGround.X, Care->EliteGround.Y))) *Done &= uint8(~(1 << Care->EliteGround.Z));
		}
		Strays.RemoveAtSwap(I);
		A->Destroy();
	}
	int32 Budget = 8;   // departures per sweep
	for (auto It = Live.CreateIterator(); It; ++It)
	{
		FQRFaunaLiveGroup& G = It->Value;
		const bool bFar = G.bGoing || NearestViewer(Viewers, G.Anchor) > Leave;
		G.bFarLastSweep = bFar;
		if (bFar)
		{
			for (int32 I = G.Members.Num() - 1; I >= 0 && Budget > 0; --I)
			{
				AQRWildlifeBase* A = G.Members[I].Get();
				if (!A || QRFaunaStream::IsLured(A)) continue;   // somebody waits at that gate
				const FVector At = A->GetActorLocation();
				// Home from a visit, hurt or running: gone behind the next rise.
				const bool bGo = G.bGoing
					? !QRFaunaStream::IsFighting(A->AIState) && NearestViewer(Viewers, At) > 0.75 * TooCloseM * 100.0 &&
						!SeenByAnyone(Viewers, At)
					: QRFaunaCells::CanLeave(false, A->GetHealthPercent() < 0.98f,
						QRFaunaStream::IsBusy(A->AIState), NearestViewer(Viewers, At),
						InFrontOfAnyone(Viewers, At, Far), Leave, Far);
				if (!bGo) continue;
				G.Members.RemoveAtSwap(I);
				--LiveAnimals;
				--Budget;
				A->Destroy();
			}
		}
		if (G.Members.Num() == 0 && G.Queued <= 0)
		{
			if (bFar)
			{
				// Let go, not wiped out: the slot rolls again when someone returns.
				if (uint8* Done = Cells.Find(FIntPoint(It->Key.X, It->Key.Y))) *Done &= uint8(~(1 << It->Key.Z));
				if (QRFaunaStream::CVarLog.GetValueOnGameThread() != 0)
				{
					UE_LOG(LogTemp, Log, TEXT("[QRFauna] cell (%d,%d) slot %d let go"), It->Key.X, It->Key.Y, It->Key.Z);
				}
			}
			It.RemoveCurrent();
		}
	}

	// Forget territories nobody is near, so the next visit rolls them again.
	const double C = CellCm();
	for (auto It = Cells.CreateIterator(); It; ++It)
	{
		const FIntPoint Cell = It->Key;
		const FVector Middle((Cell.X + 0.5) * C, (Cell.Y + 0.5) * C, 0.0);
		if (NearestViewer(Viewers, Middle) <= Leave + C) continue;
		It.RemoveCurrent();
	}

	// Recovered slots need no record.
	const double Now = NowHours();
	for (auto It = Memory.CreateIterator(); It; ++It)
	{
		QRFaunaCells::Settle(It->Value, Now, RecoverHoursPerHead);
		if (It->Value.Empty()) It.RemoveCurrent();
	}
}

// ── Night visits ───────────────────────────────────────────────

void AQRFaunaStreamer::PacksAround(const FVector& At, double Range, TArray<FPack>& Out)
{
	Out.Reset();
	if (!WorldGen.IsValid() || !RuleSource.IsValid()) return;
	CountLosses();
	const double C = CellCm();
	const double Now = NowHours();
	const FIntPoint Home = CellAt(At);
	const int32 Reach = FMath::CeilToInt32(Range / C);
	for (int32 DX = -Reach; DX <= Reach; ++DX)
	{
		for (int32 DY = -Reach; DY <= Reach; ++DY)
		{
			const FIntPoint Cell(Home.X + DX, Home.Y + DY);
			const FVector Middle((Cell.X + 0.5) * C, (Cell.Y + 0.5) * C, 0.0);
			const double Away = FVector::Dist2D(Middle, At);
			if (Away > Range) continue;
			for (int32 S = 0; S < QRFaunaCells::Slots; ++S)
			{
				FRolled R;
				if (!RollSlot(Cell, S, true, R) || R.bElite) continue;
				// Asked of the animal: the rosters list a few hunters among the
				// herds, for how often they turn up.
				if (GetDefault<AQRWildlifeBase>(R.Cls)->BehaviorRole != EQRWildlifeBehaviorRole::Predator) continue;
				const FIntVector Key(Cell.X, Cell.Y, S);
				// The herd of the day may still stand there, or the pack is out.
				const FQRFaunaLiveGroup* There = Live.Find(Key);
				if (There && (There->Cls != R.Cls || There->bAway)) continue;
				int32 Lost = 0;
				if (const QRFaunaCells::FCellMemory* Known = Memory.Find(Key))
				{
					QRFaunaCells::FCellMemory M = *Known;
					QRFaunaCells::Settle(M, Now, RecoverHoursPerHead);
					Lost = M.Lost;
				}
				FPack P;
				P.Key = Key;
				P.Cls = R.Cls;
				P.Heads = QRFaunaCells::Alive(R.Group.Size, Lost);
				P.HerdId = R.Group.Size > 1 ? R.Group.HerdId : 0;
				P.AwayCm = Away;
				if (P.Heads > 0) Out.Add(P);
			}
		}
	}
}

FVector AQRFaunaStreamer::GroundOf(const FIntVector& Key) const
{
	const double C = CellCm();
	return FVector((Key.X + 0.5) * C, (Key.Y + 0.5) * C, 0.0);
}

AQRFaunaStreamer::FPack AQRFaunaStreamer::PassingThrough(const FVector& At, UClass* Cls, int32 Heads) const
{
	const FIntPoint Cell = CellAt(At);
	FPack P;
	P.Key = FIntVector(Cell.X, Cell.Y, QRFaunaCells::Slots);   // behind the last slot: nobody's ground
	P.Cls = Cls;
	P.Heads = Heads;
	P.HerdId = Heads > 1 ? int32(QRFaunaCells::Key(KnownSeed, Cell.X, Cell.Y, QRFaunaCells::Slots, 11) & 0x3fffffff) | 1 : 0;
	return P;
}

bool AQRFaunaStreamer::FindStage(const FVector& Around, const FVector& Toward, double MinCm, double MaxCm, FVector& Out) const
{
	TArray<FQRFaunaViewer> Viewers;
	GatherViewers(Viewers);
	const double From = FMath::RadiansToDegrees(FMath::Atan2(Toward.Y - Around.Y, Toward.X - Around.X));
	const double Far[] = { MinCm, MaxCm, 0.5 * (MinCm + MaxCm) };
	for (int32 I = 0; I < 24; ++I)
	{
		// Straight from home first, then further and further round.
		const double Turn = (I / 2 + (I & 1)) * 15.0 * ((I & 1) ? 1.0 : -1.0);
		const FVector Dir = FRotator(0.0, From + Turn, 0.0).Vector();
		for (const double Cm : Far)
		{
			FHitResult Ground;
			if (!FindGround(Around + Dir * Cm, Ground) || Ground.ImpactNormal.Z < 0.75) continue;
			// Up on a cliff or down a hole: no way to the camp from there.
			if (FMath::Abs(Ground.ImpactPoint.Z - Around.Z) > 0.35 * Cm) continue;
			if (NearestViewer(Viewers, Ground.ImpactPoint) < 0.75 * TooCloseM * 100.0) continue;
			if (SeenByAnyone(Viewers, Ground.ImpactPoint)) continue;
			Out = Ground.ImpactPoint;
			return true;
		}
	}
	return false;
}

bool AQRFaunaStreamer::Lead(const FPack& Pack, const FVector& Stage)
{
	if (!Pack.Cls || Pack.Heads <= 0) return false;
	CountLosses();
	if (FQRFaunaLiveGroup* Home = Live.Find(Pack.Key))
	{
		if (Home->bAway || Home->Queued > 0) return false;
		TArray<FQRFaunaViewer> Viewers;
		GatherViewers(Viewers);
		for (const TWeakObjectPtr<AQRWildlifeBase>& Member : Home->Members)
		{
			const AQRWildlifeBase* A = Member.Get();
			if (!A) continue;
			const FVector At = A->GetActorLocation();
			if (A->GetHealthPercent() < 0.98f || QRFaunaStream::IsBusy(A->AIState) ||
				NearestViewer(Viewers, At) < 0.75 * TooCloseM * 100.0 || SeenByAnyone(Viewers, At)) return false;
		}
		for (const TWeakObjectPtr<AQRWildlifeBase>& Member : Home->Members)
		{
			--LiveAnimals;
			if (AQRWildlifeBase* A = Member.Get()) A->Destroy();
		}
		Live.Remove(Pack.Key);
	}
	FQRFaunaLiveGroup& G = Live.Add(Pack.Key);
	G.Cls = Pack.Cls;
	G.Anchor = Stage;
	G.Size = Pack.Heads;
	G.HerdId = Pack.HerdId;
	G.Queued = Pack.Heads;
	G.bAway = true;
	Warm(Pack.Cls);
	for (int32 I = 0; I < Pack.Heads; ++I) Queue.Add(FQRFaunaQueued{ Pack.Key, I });
	return true;
}

bool AQRFaunaStreamer::MembersOf(const FIntVector& Key, TArray<AQRWildlifeBase*>& Out, int32& OutStillToCome) const
{
	Out.Reset();
	OutStillToCome = 0;
	const FQRFaunaLiveGroup* G = Live.Find(Key);
	if (!G || !G->bAway) return false;
	OutStillToCome = G->Queued;
	for (const TWeakObjectPtr<AQRWildlifeBase>& Member : G->Members)
		if (AQRWildlifeBase* A = Member.Get()) Out.Add(A);
	return true;
}

void AQRFaunaStreamer::SendOff(const FIntVector& Key)
{
	if (FQRFaunaLiveGroup* G = Live.Find(Key)) G->bGoing = true;
}

void AQRFaunaStreamer::NoteLost(const FPack& Pack, int32 Heads)
{
	if (Pack.Key.Z >= QRFaunaCells::Slots) return;
	const double Now = NowHours();
	for (int32 I = 0; I < Heads; ++I) QRFaunaCells::Lose(Memory.FindOrAdd(Pack.Key), Now, RecoverHoursPerHead);
}

bool AQRFaunaStreamer::FindGround(const FVector& XY, FHitResult& Hit) const
{
	UWorld* W = GetWorld();
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRFaunaGround), false, this);
	if (!W->LineTraceSingleByObjectType(Hit, FVector(XY.X, XY.Y, 100000.0), FVector(XY.X, XY.Y, -100000.0), Objects, Query))
	{
		return false;
	}
	// The first thing under the sky must be real ground: not a canopy, a
	// wreck, a build piece or a volume's top face.
	const AActor* A = Hit.GetActor();
	const AQRCrashClearing* Site = Cast<AQRCrashClearing>(A);
	const bool bGround = A && !A->IsA<AVolume>()
		&& ((Site && Site->IsTerrain(Hit.GetComponent())) || A->IsA<AStaticMeshActor>() || A->IsA<ABrush>()
			|| A->GetClass()->GetName().Contains(TEXT("Landscape")))
		&& !AQRCave::Covers(W, Hit.ImpactPoint);
	const UPrimitiveComponent* Floor = Hit.GetComponent();
	return bGround && Floor && Floor->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block && Hit.ImpactNormal.Z > 0.0;
}

bool AQRFaunaStreamer::SpawnQueued(const FQRFaunaQueued& Q, const TArray<FQRFaunaViewer>& Viewers, bool bPriming)
{
	FQRFaunaLiveGroup* G = Live.Find(Q.Key);
	if (!G) return false;
	--G->Queued;
	const UQRWorldGenSubsystem* Sub = WorldGen.Get();
	const AQRWildlifeBase* Animal = G->Cls ? Cast<AQRWildlifeBase>(G->Cls->GetDefaultObject()) : nullptr;
	// The few that come to the camp always have room.
	if (!Sub || !Animal || (!G->bAway && LiveAnimals >= MaxLive)) return false;

	FQRFaunaCapsule Body = FQRFaunaCapsule::FromBody(Animal->BodyLengthMeters, Animal->BodyHeightMeters);
	if (const UCapsuleComponent* Initial = Animal->GetCapsuleComponent())
	{
		Body.IncludeInitial(Initial->GetScaledCapsuleRadius(), Initial->GetScaledCapsuleHalfHeight());
	}
	const UCharacterMovementComponent* Move = Animal->GetCharacterMovement();
	const double Spread = FMath::Min(900.0, 250.0 + 70.0 * G->Size + 2.0 * Body.Radius);

	for (int32 Try = 0; Try < 4; ++Try)
	{
		double OX = 0.0, OY = 0.0;
		QRFaunaCells::Offset(Sub->WorldSeed, Q.Key.X, Q.Key.Y, Q.Key.Z, Q.Member, Try, Spread, OX, OY);
		const FVector XY = G->Anchor + FVector(OX, OY, 0.0);

		bool bCrowded = false;
		for (const TWeakObjectPtr<AQRWildlifeBase>& Other : G->Members)
		{
			if (Other.IsValid() && Body.Overlaps(FVector::DistSquared2D(Other->GetActorLocation(), XY))) { bCrowded = true; break; }
		}
		if (bCrowded) continue;

		FHitResult Hit;
		if (!FindGround(XY, Hit) || (Move && !Move->IsWalkable(Hit))) continue;
		// The player may have run at the herd while it was queued.
		if (!bPriming && NearestViewer(Viewers, Hit.ImpactPoint) < TooCloseM * 50.0) return false;

		FVector At = Hit.ImpactPoint;
		At.Z += Body.LiftCm(Hit.ImpactNormal.Z);
		const float Yaw = float(QRFaunaCells::Unit(QRFaunaCells::Key(Sub->WorldSeed, Q.Key.X, Q.Key.Y, Q.Key.Z, 900 + Q.Member)) * 360.0);
		FActorSpawnParameters Args;
		Args.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		AQRWildlifeBase* Born = GetWorld()->SpawnActor<AQRWildlifeBase>(G->Cls, At, FRotator(0.0f, Yaw, 0.0f), Args);
		if (!Born) return false;
		// Spawning can run other code; look the group up again.
		G = Live.Find(Q.Key);
		if (!G) { Born->Destroy(); return false; }
		Born->JoinHerd(G->HerdId, Q.Member);
		G->Members.Add(Born);
		++LiveAnimals;
		return true;
	}
	return false;
}

void AQRFaunaStreamer::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UWorld* W = GetWorld();
	if (!W || !HasAuthority()) return;

	if (!IsEnabled())
	{
		if (Live.Num() > 0 || Cells.Num() > 0) ResetAll(false);
		return;
	}
	UQRWorldGenSubsystem* Sub = WorldGen.Get();
	if (!Sub || !Sub->bGenerated || Sub->GridW <= 0) return;
	if (!bSeedKnown) { KnownSeed = Sub->WorldSeed; bSeedKnown = true; }

	if (!RuleSource.IsValid())
	{
		// The GameMode spawns the worldgen spawner during its own boot.
		RuleSearchCooldown -= DeltaTime;
		if (RuleSearchCooldown > 0.0f) return;
		RuleSearchCooldown = 1.0f;
		for (TActorIterator<AQRWorldGenSpawner> It(W); It; ++It) { RuleSource = *It; break; }
		if (!RuleSource.IsValid()) return;
	}

	TArray<FQRFaunaViewer> Viewers;
	GatherViewers(Viewers);
	if (Viewers.Num() == 0) return;

	const AQRGameMode* GM = W->GetAuthGameMode<AQRGameMode>();
	const bool bPriming = GM && GM->IsWorldBuildActive();
	const bool bNight = GM && GM->IsCurrentlyNight();
	if (bNight != bWasNight)
	{
		// Hunters come out at dusk: look at every territory again.
		bWasNight = bNight;
		Cells.Reset();
	}

	TickHerdClock();
	RefreshCooldown -= DeltaTime;
	if (RefreshCooldown <= 0.0f)
	{
		RefreshCooldown = 0.25f;
		RefreshHerds(Viewers, bPriming);   // hunters are set up by where these are
		RefreshCells(Viewers, bPriming);
	}

	SweepCooldown -= DeltaTime;
	if (SweepCooldown <= 0.0f)
	{
		SweepCooldown = 1.0f;
		Sweep(Viewers);
		if (!bPriming)
		{
			MoveGroups();
			NoticeHerds();
		}
	}

	// A few animals a frame; more behind the loading screen.
	int32 Budget = bPriming ? FMath::Max(SpawnsPerFrame, 8) : FMath::Max(SpawnsPerFrame, 1);
	int32 Taken = 0;
	while (Taken < Queue.Num() && Budget > 0)
	{
		const FQRFaunaQueued Q = Queue[Taken++];
		--Budget;
		SpawnQueued(Q, Viewers, bPriming);
	}
	if (Taken > 0) Queue.RemoveAt(0, FMath::Min(Taken, Queue.Num()));
}

void AQRFaunaStreamer::ResetAll(bool bForgetHunting)
{
	if (!HasAuthority()) return;
	for (TPair<FIntVector, FQRFaunaLiveGroup>& Pair : Live)
	{
		for (const TWeakObjectPtr<AQRWildlifeBase>& Member : Pair.Value.Members)
		{
			AQRWildlifeBase* A = Member.Get();
			// Bodies belong to their carcass site; kept animals to their keeper.
			if (A && !A->IsDead() && !QRFaunaStream::IsKept(A)) A->Destroy();
		}
	}
	Live.Reset();
	Queue.Reset();
	Cells.Reset();
	Herds.Reset();
	Combed.Reset();
	LiveAnimals = 0;
	if (bForgetHunting)
	{
		Memory.Reset();
		Milked.Reset();
		Met.Reset();
		Tracked = 0;
		HerdDays = HerdHour = -1.0;
	}
}

void AQRFaunaStreamer::NoteMilked(const AQRWildlifeBase& Animal, double Hour)
{
	for (auto It = Milked.CreateIterator(); It; ++It)
		if (QRFaunaTraits::MilkReady(Hour, It->Value)) It.RemoveCurrent();
	if (Animal.HerdGroupId != 0) Milked.Add(FIntPoint(Animal.HerdGroupId, Animal.HerdMember), Hour);
}

double AQRFaunaStreamer::MilkedAt(const AQRWildlifeBase& Animal) const
{
	const double* Hour = Animal.HerdGroupId != 0 ? Milked.Find(FIntPoint(Animal.HerdGroupId, Animal.HerdMember)) : nullptr;
	return Hour ? *Hour : QRFaunaTraits::NeverMilked;
}

void AQRFaunaStreamer::CaptureMilked(UWorld* World, TArray<FQRMilkedSave>& Out)
{
	Out.Reset();
	const AQRFaunaStreamer* Self = Find(World);
	if (!Self) return;
	const double Now = Self->NowHours();
	for (const TPair<FIntPoint, double>& Pair : Self->Milked)
	{
		if (QRFaunaTraits::MilkReady(Now, Pair.Value)) continue;
		FQRMilkedSave& R = Out.AddDefaulted_GetRef();
		R.Herd = Pair.Key.X;
		R.Member = Pair.Key.Y;
		R.Hour = Pair.Value;
	}
}

void AQRFaunaStreamer::RestoreMilked(UWorld* World, const TArray<FQRMilkedSave>& In)
{
	AQRFaunaStreamer* Self = Ensure(World);
	if (!Self) return;
	Self->Milked.Reset();
	for (const FQRMilkedSave& R : In) Self->Milked.Add(FIntPoint(R.Herd, R.Member), R.Hour);
}

void AQRFaunaStreamer::Capture(UWorld* World, TArray<FQRFaunaCellRecord>& Out)
{
	Out.Reset();
	AQRFaunaStreamer* Self = Find(World);
	if (!Self) return;
	Self->CountLosses();   // a kill in the last second counts
	const double Now = Self->NowHours();
	// An elite that nobody feeds any more is not saved as somebody's: its
	// ground has it back in the save, as it would once everybody is gone.
	TMap<FIntVector, int32> Back;
	for (const TWeakObjectPtr<AQRWildlifeBase>& Entry : Self->Strays)
	{
		const AQRWildlifeBase* A = Entry.Get();
		const UQRMountHusbandryComponent* Care = A && !A->IsDead() && !QRFaunaStream::IsKept(A)
			? A->FindComponentByClass<UQRMountHusbandryComponent>() : nullptr;
		if (Care && Care->EliteGround.Z >= 0) ++Back.FindOrAdd(Care->EliteGround);
	}
	for (TPair<FIntVector, QRFaunaCells::FCellMemory>& Pair : Self->Memory)
	{
		QRFaunaCells::Settle(Pair.Value, Now, Self->RecoverHoursPerHead);
		const int32 Taken = FMath::Max(0, Pair.Value.Taken - Back.FindRef(Pair.Key));
		if (Pair.Value.Lost <= 0 && Taken <= 0) continue;
		FQRFaunaCellRecord R;
		R.X = Pair.Key.X;
		R.Y = Pair.Key.Y;
		R.Slot = uint8(FMath::Clamp(Pair.Key.Z, 0, 255));
		R.Lost = uint8(FMath::Clamp(Pair.Value.Lost, 0, 255));
		R.AtHour = Pair.Value.AtHour;
		R.Taken = uint8(FMath::Clamp(Taken, 0, 255));
		Out.Add(R);
	}
}

void AQRFaunaStreamer::Restore(UWorld* World, const TArray<FQRFaunaCellRecord>& In)
{
	AQRFaunaStreamer* Self = Ensure(World);
	if (!Self) return;
	// Herds already standing were rolled without the save's losses.
	Self->ResetAll(true);
	for (const FQRFaunaCellRecord& R : In)
	{
		if ((R.Lost == 0 && R.Taken == 0) || R.Slot >= QRFaunaCells::Slots) continue;
		QRFaunaCells::FCellMemory M;
		M.Lost = R.Lost;
		M.AtHour = R.AtHour;
		M.Taken = R.Taken;
		Self->Memory.Add(FIntVector(R.X, R.Y, R.Slot), M);
	}
}
