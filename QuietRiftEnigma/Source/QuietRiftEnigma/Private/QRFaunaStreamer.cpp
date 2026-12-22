#include "QRFaunaStreamer.h"
#include "QRWorldGenSpawner.h"
#include "QRWorldGenSubsystem.h"
#include "QRFaunaSpawnRule.h"
#include "QRFaunaPlacement.h"
#include "QRWildlifeBase.h"
#include "QRMountHusbandryComponent.h"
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

	// Tame or ridden animals belong to a player, not to a territory. So does
	// one that is being fed: it used to be let go with its herd when the player
	// walked home between two feeds, and its trust with it.
	static bool IsKept(const AQRWildlifeBase* A)
	{
		if (A->IsA<AQRWildlife_ColonyDog>()) return true;
		const UQRMountHusbandryComponent* Care = A->FindComponentByClass<UQRMountHusbandryComponent>();
		return Care && (Care->bIsTamed || Care->DaysTamed > 0.0f || Care->IsRidden());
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
	const FQREliteKind Kind = FQREliteKind::Of(GetDefault<AQRWildlifeBase>(Out.Cls)->SpeciesId);
	if (Kind.Cls && QRElites::Rolls(Sub->WorldSeed, Cell.X, Cell.Y, Slot, Depth, Kind.Rules->MinDepth))
	{
		const int32 Size = QRElites::Size(Sub->WorldSeed, Cell.X, Cell.Y, Slot, *Kind.Rules);
		const QRFaunaCells::FCellMemory* Known = Memory.Find(FIntVector(Cell.X, Cell.Y, Slot));
		if (!Known || Known->Taken < Size)
		{
			Out.Cls = Kind.Cls;
			Out.Group.Size = Size;
			Out.bElite = true;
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

	if (R.bPredator || Lurk != ELurk::Anywhere)
	{
		// Hunters keep near the closest herd in this or a neighbouring territory.
		FVector Best = R.Anchor;
		double BestD = TNumericLimits<double>::Max();
		for (int32 DX = -1; DX <= 1; ++DX)
		{
			for (int32 DY = -1; DY <= 1; ++DY)
			{
				for (int32 S = 0; S < QRFaunaCells::Slots; ++S)
				{
					if (DX == 0 && DY == 0 && S == Slot) continue;
					FRolled Other;
					if (!RollSlot(FIntPoint(Cell.X + DX, Cell.Y + DY), S, bNight, Other) || Other.bPredator) continue;
					const AQRWildlifeBase* Herd = GetDefault<AQRWildlifeBase>(Other.Cls);
					if (Herd->Lurk != ELurk::Anywhere) continue;
					if (Lurk == ELurk::Herd && Herd->MassKg < QRFaunaCells::HerdMinKg) continue;
					const double D = FVector::DistSquared2D(Other.Anchor, R.Anchor);
					if (D < BestD) { BestD = D; Best = Other.Anchor; }
				}
			}
		}
		if (Lurk == ELurk::Herd)
		{
			// A trap or a mite patch lies where the herd feeds.
			const double Way = FMath::Sqrt(BestD);
			return FVector(QRFaunaCells::Beside(R.Anchor.X, Best.X, QRFaunaCells::BesideHerdCm, Way),
				QRFaunaCells::Beside(R.Anchor.Y, Best.Y, QRFaunaCells::BesideHerdCm, Way), 0.0);
		}
		return FVector(QRFaunaCells::Pull(R.Anchor.X, Best.X, 0.35), QRFaunaCells::Pull(R.Anchor.Y, Best.Y, 0.35), 0.0);
	}

	// Herds follow the clock where the territory has the place for it:
	// wet ground to drink at dawn and dusk, cave country to lie up at night.
	const QRFaunaCells::EPlace Want = QRFaunaCells::PlaceAt(HourOfDay);
	if (Want == QRFaunaCells::EPlace::Feed) return R.Anchor;
	const double Sub3 = C / 3.0;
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
		return At + FVector((R.Group.U - 0.5) * Sub3 * 0.6, (R.Group.V - 0.5) * Sub3 * 0.6, 0.0);
	}
	return R.Anchor;
}

bool AQRFaunaStreamer::TryGroup(const FIntPoint& Cell, int32 Slot, const TArray<FQRFaunaViewer>& Viewers, bool bPriming)
{
	const FIntVector Key(Cell.X, Cell.Y, Slot);
	if (Live.Contains(Key)) return true;   // still out there from the last visit

	FRolled R;
	if (!RollSlot(Cell, Slot, bWasNight, R)) return true;   // empty: settled

	const double Now = NowHours();
	int32 Lost = 0;
	if (QRFaunaCells::FCellMemory* M = Memory.Find(Key))
	{
		QRFaunaCells::Settle(*M, Now, RecoverHoursPerHead);
		Lost = R.bElite ? M->Taken : M->Lost;
		if (M->Empty()) Memory.Remove(Key);
	}
	const int32 Alive = QRFaunaCells::Alive(R.Group.Size, Lost);
	if (Alive <= 0) return true;   // hunted out for now

	bool bTooEarly = false;
	const FVector Anchor = PlaceGroup(Cell, Slot, R, bWasNight,
		FMath::Fmod(Now + QRWorldClock::DawnHour, 24.0), bTooEarly);   // the clock starts at dawn
	if (bTooEarly) return false;
	const double Nearest = NearestViewer(Viewers, Anchor);
	const bool bSeen = !bPriming && Nearest < SightRangeM * 100.0 && SeenByAnyone(Viewers, Anchor);
	if (!QRFaunaCells::CanAppear(Nearest, bSeen, bPriming, TooCloseM * 100.0, SightRangeM * 100.0)) return false;
	if (LiveAnimals + Queue.Num() + Alive > MaxLive) return false;   // try again when there is room

	FQRFaunaLiveGroup& G = Live.Add(Key);
	G.Cls = R.Cls;
	G.Anchor = Anchor;
	G.Size = R.Group.Size;
	G.bElite = R.bElite;
	G.HerdId = R.Group.Size > 1 ? R.Group.HerdId : 0;
	G.Queued = Alive;
	for (int32 I = 0; I < Alive; ++I) Queue.Add(FQRFaunaQueued{ Key, I });

	if (QRFaunaStream::CVarLog.GetValueOnGameThread() != 0)
	{
		UE_LOG(LogTemp, Log, TEXT("[QRFauna] cell (%d,%d) slot %d: %d of %d %s, %.0f m from the nearest player"),
			Cell.X, Cell.Y, Slot, Alive, R.Group.Size, *R.Cls->GetName(), Nearest / 100.0);
	}
	return true;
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
			if (A && !A->IsDead()) Mind(A);
			if (G.bElite) ++Memory.FindOrAdd(Pair.Key).Taken;
			else QRFaunaCells::Lose(Memory.FindOrAdd(Pair.Key), Now, RecoverHoursPerHead);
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
		Strays.RemoveAtSwap(I);
		A->Destroy();
	}
	int32 Budget = 8;   // departures per sweep
	for (auto It = Live.CreateIterator(); It; ++It)
	{
		FQRFaunaLiveGroup& G = It->Value;
		const bool bFar = NearestViewer(Viewers, G.Anchor) > Leave;
		G.bFarLastSweep = bFar;
		if (bFar)
		{
			for (int32 I = G.Members.Num() - 1; I >= 0 && Budget > 0; --I)
			{
				AQRWildlifeBase* A = G.Members[I].Get();
				if (!A) continue;
				const FVector At = A->GetActorLocation();
				const bool bGo = QRFaunaCells::CanLeave(false, A->GetHealthPercent() < 0.98f,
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
			|| A->GetClass()->GetName().Contains(TEXT("Landscape")));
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
	if (!Sub || !Animal || LiveAnimals >= MaxLive) return false;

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

	RefreshCooldown -= DeltaTime;
	if (RefreshCooldown <= 0.0f)
	{
		RefreshCooldown = 0.25f;
		RefreshCells(Viewers, bPriming);
	}

	SweepCooldown -= DeltaTime;
	if (SweepCooldown <= 0.0f)
	{
		SweepCooldown = 1.0f;
		Sweep(Viewers);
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
	LiveAnimals = 0;
	if (bForgetHunting) Memory.Reset();
}

void AQRFaunaStreamer::Capture(UWorld* World, TArray<FQRFaunaCellRecord>& Out)
{
	Out.Reset();
	AQRFaunaStreamer* Self = Find(World);
	if (!Self) return;
	Self->CountLosses();   // a kill in the last second counts
	const double Now = Self->NowHours();
	for (TPair<FIntVector, QRFaunaCells::FCellMemory>& Pair : Self->Memory)
	{
		QRFaunaCells::Settle(Pair.Value, Now, Self->RecoverHoursPerHead);
		if (Pair.Value.Empty()) continue;
		FQRFaunaCellRecord R;
		R.X = Pair.Key.X;
		R.Y = Pair.Key.Y;
		R.Slot = uint8(FMath::Clamp(Pair.Key.Z, 0, 255));
		R.Lost = uint8(FMath::Clamp(Pair.Value.Lost, 0, 255));
		R.AtHour = Pair.Value.AtHour;
		R.Taken = uint8(FMath::Clamp(Pair.Value.Taken, 0, 255));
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
