// AQRFaunaStreamer, the herds that move on (rules: QRHerdRules.h). Where one
// is on its round follows from the world seed and the herds' clock, so only
// that clock is saved, and a herd nobody has seen for a week is where it
// should be.
#include "QRFaunaStreamer.h"
#include "QRFaunaSpawnRule.h"
#include "QRGameMode.h"
#include "QRMapRules.h"
#include "QRMountHusbandryComponent.h"
#include "QRPredatorDirector.h"
#include "QRSaveTypes.h"
#include "QRSky.h"
#include "QRWildlifeAIController.h"
#include "QRWildlifeBase.h"
#include "QRWorldGenSpawner.h"
#include "QRWorldGenSubsystem.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

namespace QRFaunaHerds
{
	constexpr double SpotTryCm   = 15000.0;   // round a pasture where nothing grows for them
	constexpr double LeftBehind  = 15000.0;   // asleep this far from where the herd is by now
	constexpr double Slept       = 15000.0;   // the herd went this far at once: somebody slept
	constexpr double HunterPace  = 120.0;     // cm/s, on a herd's trail
	constexpr double HunterEvery = 5.0;

	static QRHerd::FSpot Flat(const FVector& P) { return {P.X, P.Y}; }

	static FString Toward(const FVector& Way)
	{
		return FString(ANSI_TO_TCHAR(QRMap::Compass(QRMap::BearingDeg(QRMap::EastOf(Way.X), QRMap::NorthOf(Way.Y)))));
	}

	static void HerdsCommand(const TArray<FString>& Args, UWorld* World)
	{
		AQRFaunaStreamer* Streamer = World && World->GetAuthGameMode() ? AQRFaunaStreamer::Find(World) : nullptr;
		const APlayerController* First = Streamer ? World->GetFirstPlayerController() : nullptr;
		if (!First || !First->GetPawn()) return;
		if (Args.Num() > 0) Streamer->PassHerdDays(FCString::Atod(*Args[0]));
		const FVector Here = First->GetPawn()->GetActorLocation();
		TArray<AQRFaunaStreamer::FHerdNote> Notes;
		Streamer->HerdsAlong({ Here }, 250000.0, Notes);
		UE_LOG(LogTemp, Log, TEXT("[QRFauna] %d herds on their round within 2.5 km; %d met again so far"), Notes.Num(), Streamer->GetHerdsTracked());
		for (const AQRFaunaStreamer::FHerdNote& N : Notes)
		{
			UE_LOG(LogTemp, Log, TEXT("[QRFauna]   %d %s, %.0f m %s, %s for %.1f days, next pasture %.0f m %s of there"), N.Heads,
				*N.Name.ToString(), FVector::Dist2D(N.At, Here) / 100.0, *Toward(N.At - Here), N.bWalking ? TEXT("walking") : TEXT("grazing"),
				N.DaysLeft, FVector::Dist2D(N.Next, N.At) / 100.0, *Toward(N.Next - N.At));
		}
	}
	static FAutoConsoleCommandWithWorldAndArgs HerdsConsoleCommand(
		TEXT("qr.Herds"),
		TEXT("qr.Herds: log the moving herds within 2.5 km (host only). qr.Herds 1.5: move the herds' clock on by that many days first."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&HerdsCommand));
}

// ── Their clock ────────────────────────────────────────────────

void AQRFaunaStreamer::TickHerdClock()
{
	const double Hours = NowHours();
	if (HerdDays < 0.0) HerdDays = Hours / 24.0;
	if (HerdHour >= 0.0 && Hours >= HerdHour && Hours - HerdHour < 0.02) return;   // once a second
	const double Passed = HerdHour < 0.0 ? 0.0 : FMath::Max(0.0, Hours - HerdHour) / 24.0;
	HerdHour = Hours;
	if (Passed > 0.0)
	{
		float Strength = 0.0f;
		const QRWeather::ESky Sky = QRSky::Now(this, Strength);
		const bool bSpoils = Sky == QRWeather::ESky::DustStorm || Sky == QRWeather::ESky::AcidRain ||
			Sky == QRWeather::ESky::HeatWave || Sky == QRWeather::ESky::VentEruption;
		Spoilt = bSpoils ? FMath::Max(Spoilt, double(FMath::Clamp(Strength, 0.0f, 1.0f)))
			: FMath::Max(0.0, Spoilt - Passed / QRHerd::SpoiltDays);
		const UQRPredatorDirector* Hunters = UQRPredatorDirector::Get(this);
		const double Threat = Hunters ? FMath::Clamp(Hunters->GetPressure() / 100.0, 0.0, 1.0) : 0.0;
		HerdDays += Passed * QRHerd::Pace(Spoilt, Threat);
	}

	const UWorld* W = GetWorld();
	if (W->GetTimeSeconds() < NextColonyLook) return;
	NextColonyLook = W->GetTimeSeconds() + 10.0;
	const AQRGameMode* GM = W->GetAuthGameMode<AQRGameMode>();
	FVector Anchor = FVector::ZeroVector;
	bool bSettled = false;
	bColony = GM && GM->GetColonyAnchor(Anchor, &bSettled) && bSettled;
	Colony = QRFaunaHerds::Flat(Anchor);
}

void AQRFaunaStreamer::PassHerdDays(double Days)
{
	if (FMath::IsFinite(Days) && Days > 0.0 && HerdDays >= 0.0) HerdDays += Days;
}

// ── Their round ────────────────────────────────────────────────

bool AQRFaunaStreamer::Feeds(const FVector& At, const UClass* Cls)
{
	const UQRWorldGenSubsystem* Sub = WorldGen.Get();
	AQRWorldGenSpawner* Rules = RuleSource.Get();
	int32 CX = 0, CY = 0;
	if (!Sub || !Rules || !Sub->WorldToCell(At, CX, CY)) return false;
	const int32 Index = CY * Sub->GridW + CX;
	if (!Sub->Cells.IsValidIndex(Index)) return false;
	const FQRWorldCell& Land = Sub->Cells[Index];
	const UQRFaunaSpawnRule* Rule = Land.MacroBiome == TEXT("HazardBelt") ? nullptr : Rules->FindFaunaRule(Land.MacroBiome);
	if (!Rule) return false;
	for (const FQRFaunaEntry& E : Rule->Entries)
	{
		if (ResolveClass(E) == Cls) return QRFaunaCells::Depth(Land.DistKm, Sub->WorldMapSizeKm) >= E.MinDepth;
	}
	return false;
}

AQRFaunaStreamer::FHerd AQRFaunaStreamer::HerdOf(const FIntVector& Key, const FRolled& R)
{
	const int32 Seed = WorldGen.IsValid() ? WorldGen->WorldSeed : 0;
	const auto Dice = [&](int32 Salt) { return QRFaunaCells::Unit(QRFaunaCells::Key(Seed, Key.X, Key.Y, Key.Z, Salt)); };
	const QRHerd::FHabit& Habit = *R.Habit;
	const QRHerd::ERoute Route = Habit.Pool[FMath::Clamp(FMath::FloorToInt32(Dice(12) * Habit.Routes), 0, Habit.Routes - 1)];
	const double Turn = Dice(14);
	const bool bMirror = Dice(15) < 0.5;
	FHerd H;
	H.Rolled = R;
	H.Start = Dice(13);
	H.Pastures[0] = R.Anchor;
	for (int32 I = 1; I < QRHerd::Stops; ++I)
	{
		H.Pastures[I] = H.Pastures[I - 1];   // nothing grows for them there: they stay on
		const QRHerd::FSpot Off = QRHerd::Pasture(Route, I, Habit.LegCm, Turn, bMirror);
		for (int32 Try = 0; Try < 9; ++Try)
		{
			const double A = Try * UE_DOUBLE_PI / 4.0, Aside = Try ? QRFaunaHerds::SpotTryCm : 0.0;
			const FVector At = R.Anchor + FVector(Off.X + FMath::Cos(A) * Aside, Off.Y + FMath::Sin(A) * Aside, 0.0);
			if (!Feeds(At, R.Cls)) continue;
			H.Pastures[I] = At;
			break;
		}
	}
	return H;
}

FVector AQRFaunaStreamer::HerdAt(const FHerd& Herd, double Days, QRHerd::FWhere* OutWhere, FVector* OutNext) const
{
	const QRHerd::FWhere W = QRHerd::At(Herd.Start, Herd.Rolled.Habit->PerDay, Days);
	QRHerd::FSpot From = QRFaunaHerds::Flat(Herd.Pastures[W.Stop]);
	QRHerd::FSpot To = QRFaunaHerds::Flat(Herd.Pastures[(W.Stop + 1) % QRHerd::Stops]);
	if (bColony)
	{
		From = QRHerd::Clear(From, Colony);
		To = QRHerd::Clear(To, Colony);
	}
	const QRHerd::FSpot P = QRHerd::Walk(From, To, W.Along, bColony ? &Colony : nullptr);
	if (OutWhere) *OutWhere = W;
	if (OutNext) *OutNext = FVector(To.X, To.Y, 0.0);
	return FVector(P.X, P.Y, 0.0);
}

void AQRFaunaStreamer::HerdsAlong(const TArray<FVector>& Way, double WithinCm, TArray<FHerdNote>& Out)
{
	Out.Reset();
	if (!WorldGen.IsValid() || !RuleSource.IsValid() || Way.Num() == 0) return;
	FBox2D Area(ForceInit);
	for (const FVector& P : Way) Area += FVector2D(P.X, P.Y);
	const double Wide = WithinCm + QRHerd::ReachCm;
	const FIntPoint Low = CellAt(FVector(Area.Min.X - Wide, Area.Min.Y - Wide, 0.0));
	const FIntPoint High = CellAt(FVector(Area.Max.X + Wide, Area.Max.Y + Wide, 0.0));
	const double Days = HerdDays < 0.0 ? NowHours() / 24.0 : HerdDays;
	for (int32 X = Low.X; X <= High.X; ++X)
	{
		for (int32 Y = Low.Y; Y <= High.Y; ++Y)
		{
			for (int32 S = 0; S < QRFaunaCells::Slots; ++S)
			{
				FRolled R;
				if (!RollSlot(FIntPoint(X, Y), S, false, R) || !R.Habit) continue;
				const FIntVector Key(X, Y, S);
				const int32 Heads = HeadsLeft(Key, R);
				if (Heads <= 0) continue;
				FHerdNote N;
				QRHerd::FWhere Where;
				N.At = HerdAt(HerdOf(Key, R), Days, &Where, &N.Next);
				if (!Way.ContainsByPredicate([&](const FVector& P) { return FVector::DistSquared2D(P, N.At) < WithinCm * WithinCm; })) continue;
				N.Name = GetDefault<AQRWildlifeBase>(R.Cls)->SpeciesDisplayName;
				N.Heads = Heads;
				N.DaysLeft = Where.DaysLeft;
				N.bWalking = Where.Along > 0.0;
				Out.Add(N);
			}
		}
	}
}

// ── Around the players ─────────────────────────────────────────

void AQRFaunaStreamer::RefreshHerds(const TArray<FQRFaunaViewer>& Viewers, bool bPriming)
{
	const double C = CellCm(), Appears = AppearRangeM * 100.0, Range = Appears + QRHerd::ReachCm;
	const int32 Reach = FMath::CeilToInt32(Range / C);
	const auto Middle = [C](const FIntPoint& Cell) { return FVector((Cell.X + 0.5) * C, (Cell.Y + 0.5) * C, 0.0); };

	int32 Budget = bPriming ? 4096 : 24;   // territories looked through at once
	for (const FQRFaunaViewer& V : Viewers)
	{
		const FIntPoint Home = CellAt(V.At);
		for (int32 DX = -Reach; DX <= Reach && Budget > 0; ++DX)
		{
			for (int32 DY = -Reach; DY <= Reach && Budget > 0; ++DY)
			{
				const FIntPoint Cell(Home.X + DX, Home.Y + DY);
				if (FVector::DistSquared2D(Middle(Cell), V.At) > Range * Range || Combed.Contains(Cell)) continue;
				Combed.Add(Cell);
				--Budget;
				for (int32 S = 0; S < QRFaunaCells::Slots; ++S)
				{
					FRolled R;
					const FIntVector Key(Cell.X, Cell.Y, S);
					if (RollSlot(Cell, S, false, R) && R.Habit) Herds.Add(Key, HerdOf(Key, R));
				}
			}
		}
	}
	// Those left far behind are looked up again on the next visit.
	for (auto It = Combed.CreateIterator(); It; ++It)
	{
		if (NearestViewer(Viewers, Middle(*It)) <= Range + 2.0 * C) continue;
		for (int32 S = 0; S < QRFaunaCells::Slots; ++S)
		{
			const FIntVector Key(It->X, It->Y, S);
			if (!Live.Contains(Key)) Herds.Remove(Key);
		}
		It.RemoveCurrent();
	}

	const double Now = GetWorld()->GetTimeSeconds();
	for (TPair<FIntVector, FHerd>& Pair : Herds)
	{
		FHerd& Herd = Pair.Value;
		if (Now < Herd.LookAgain || Live.Contains(Pair.Key)) continue;
		QRHerd::FWhere Where;
		const FVector At = HerdAt(Herd, HerdDays, &Where);
		if (NearestViewer(Viewers, At) > Appears || HeadsLeft(Pair.Key, Herd.Rolled) <= 0) continue;
		const bool bWalking = Where.Along > 0.0;
		const FVector Anchor = bWalking ? At : ByTheClock(At, Pair.Key.Z, Herd.Rolled.Group.U, Herd.Rolled.Group.V, HourOfDay());
		FQRFaunaLiveGroup* G = Appear(Pair.Key, Herd.Rolled, Anchor, Viewers, bPriming);
		if (!G) continue;
		G->bHerd = true;
		G->bWalking = bWalking;
		G->Ground = At;
		Herd.LookAgain = Now + 20.0;   // no ground for them there: not again at once
	}
}

void AQRFaunaStreamer::MoveGroups()
{
	const double Now = GetWorld()->GetTimeSeconds(), Hour = HourOfDay();
	const QRFaunaCells::EPlace Place = QRFaunaCells::PlaceAt(Hour);
	const bool bNewPlace = Place != LastPlace, bHunters = Now >= NextHunterLook;
	LastPlace = Place;
	if (bHunters) NextHunterLook = Now + QRFaunaHerds::HunterEvery;

	for (TPair<FIntVector, FQRFaunaLiveGroup>& Pair : Live)
	{
		FQRFaunaLiveGroup& G = Pair.Value;
		if (G.bAway || G.bGoing || !G.Cls || GetDefault<AQRWildlifeBase>(G.Cls)->Lurk != AQRWildlifeBase::ELurk::Anywhere) continue;
		const FIntPoint Cell(Pair.Key.X, Pair.Key.Y);
		FVector Goal = G.Anchor;
		if (G.bHunters)
		{
			FRolled R;
			if (!bHunters || !RollSlot(Cell, Pair.Key.Z, bWasNight, R) || R.Cls != G.Cls) continue;
			Goal += (HuntingGround(Cell, Pair.Key.Z, R, bWasNight) - G.Anchor).GetClampedToMaxSize2D(QRFaunaHerds::HunterPace * QRFaunaHerds::HunterEvery);
		}
		else
		{
			bool bArrived = false;
			if (const FHerd* Herd = G.bHerd ? Herds.Find(Pair.Key) : nullptr)
			{
				QRHerd::FWhere Where;
				const FVector At = HerdAt(*Herd, HerdDays, &Where);
				// Hours at once: they are not marched there in a straight line,
				// it could lead through the camp. The next look sets them up.
				if (FVector::DistSquared2D(At, G.Ground) > FMath::Square(QRFaunaHerds::Slept))
				{
					G.bGoing = true;
					continue;
				}
				Goal += At - G.Ground;
				G.Ground = At;
				const bool bWalking = Where.Along > 0.0;
				if (bWalking != G.bWalking) G.Told.Reset();
				bArrived = G.bWalking && !bWalking;
				G.bWalking = bWalking;
			}
			// Down to the water at dawn and dusk, under cover for the night.
			if (!G.bWalking && (bNewPlace || bArrived)) Goal = ByTheClock(G.Ground, Pair.Key.Z, G.U, G.V, Hour);
		}

		const FVector Step = Goal - G.Anchor;
		G.Anchor = Goal;
		bool bLeftBehind = G.Queued <= 0 && G.Members.Num() > 0;
		for (const TWeakObjectPtr<AQRWildlifeBase>& Member : G.Members)
		{
			const AQRWildlifeBase* A = Member.Get();
			AQRWildlifeAIController* Brain = A ? Cast<AQRWildlifeAIController>(A->GetController()) : nullptr;
			if (!Brain) continue;
			if (UQRMountHusbandryComponent* Care = Member->FindComponentByClass<UQRMountHusbandryComponent>(); Care && Care->IsLured())
			{
				Care->HerdMoved(FVector(Step.X, Step.Y, 0.0));   // it stands at somebody's trough
				continue;
			}
			const FVector At = A->GetActorLocation();
			// Each keeps its own place among the others, wherever it last fled to.
			Brain->MoveHome(FVector(Brain->Home().X + Step.X, Brain->Home().Y + Step.Y, At.Z));
			Brain->SetTrekking(G.bWalking);
			if (!A->IsDormant() || FVector::DistSquared2D(At, Brain->Home()) < FMath::Square(QRFaunaHerds::LeftBehind)) bLeftBehind = false;
		}
		// Asleep far from everybody while their place moved on: the next look
		// sets them up where they are by now.
		if (bLeftBehind) G.bGoing = true;
	}
}

// ── What people see of it ──────────────────────────────────────

void AQRFaunaStreamer::NoticeHerds()
{
	UWorld* W = GetWorld();
	const double Now = W->GetTimeSeconds();
	if (Now < NextHerdWord) return;
	for (TPair<FIntVector, FQRFaunaLiveGroup>& Pair : Live)
	{
		FQRFaunaLiveGroup& G = Pair.Value;
		const FHerd* Herd = G.bHerd && !G.bGoing ? Herds.Find(Pair.Key) : nullptr;
		if (!Herd) continue;
		for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* PC = It->Get();
			APawn* Person = PC ? PC->GetPawn() : nullptr;
			if (!Person || G.Told.Contains(Person)) continue;
			const FVector Here = Person->GetActorLocation();
			AQRWildlifeBase* Nearest = nullptr;
			double Best = FMath::Square(G.bWalking ? QRHerd::NoticeCm : QRHerd::KnownCm);
			for (const TWeakObjectPtr<AQRWildlifeBase>& Member : G.Members)
			{
				AQRWildlifeBase* A = Member.Get();
				const double D = A && !A->IsDead() ? FVector::DistSquared2D(A->GetActorLocation(), Here) : Best;
				if (D < Best) { Best = D; Nearest = A; }
			}
			if (!Nearest || !PC->LineOfSightTo(Nearest)) continue;

			QRHerd::FWhere Where;
			FVector Next;
			HerdAt(*Herd, HerdDays, &Where, &Next);
			const bool bOne = G.Members.Num() + G.Queued <= 1;
			const FString Name = Nearest->SpeciesDisplayName.ToString() + (bOne ? TEXT("") : TEXT("s"));
			const int32* Before = Met.Find(Pair.Key);
			FString Line;
			if (Before && *Before != Where.Stop && FVector::DistSquared2D(Herd->Pastures[*Before], G.Ground) > FMath::Square(QRHerd::NoticeCm))
			{
				const FVector Off = Herd->Pastures[*Before] - Here;
				Line = FString::Printf(TEXT("%s: the %s from %d m %s."), bOne ? TEXT("You know this one") : TEXT("You know this herd"), *Name,
					QRMap::SpokenMetres(Off.Size2D() / 100.0), *QRFaunaHerds::Toward(Off));
				++Tracked;
			}
			else if (G.bWalking)
			{
				Line = FString::Printf(TEXT("The %s %s moving on, heading %s."), *Name, bOne ? TEXT("is") : TEXT("are"),
					*QRFaunaHerds::Toward(Next - G.Ground));
			}
			else
			{
				Line = FString::Printf(TEXT("%s %s. By the look of the ground %s will move on in %s."), bOne ? TEXT("A lone") : TEXT("A herd of"),
					*Name, bOne ? TEXT("it") : TEXT("they"), ANSI_TO_TCHAR(QRHerd::Until(Where.DaysLeft)));
			}
			Met.Add(Pair.Key, Where.Stop);
			G.Told.Add(Person);
			Nearest->Tell(Person, FText::FromString(Line));
			NextHerdWord = Now + 4.0;
			return;
		}
	}
}

// ── Saving ─────────────────────────────────────────────────────

void AQRFaunaStreamer::CaptureHerds(UWorld* World, FQRHerdSaveData& Out)
{
	Out = FQRHerdSaveData();
	const AQRFaunaStreamer* Self = Find(World);
	if (!Self) return;
	Out.Days = Self->HerdDays;
	Out.Tracked = Self->Tracked;
	for (const TPair<FIntVector, int32>& Pair : Self->Met)
	{
		FQRHerdMetSave& M = Out.Met.AddDefaulted_GetRef();
		M.X = Pair.Key.X;
		M.Y = Pair.Key.Y;
		M.Slot = Pair.Key.Z;
		M.Pasture = Pair.Value;
	}
}

void AQRFaunaStreamer::RestoreHerds(UWorld* World, const FQRHerdSaveData& In)
{
	AQRFaunaStreamer* Self = Ensure(World);
	if (!Self) return;
	Self->HerdDays = FMath::IsFinite(In.Days) ? In.Days : -1.0;
	Self->HerdHour = -1.0;   // the hours up to the save are in Days already
	Self->Tracked = FMath::Max(0, In.Tracked);
	Self->Met.Reset();
	for (const FQRHerdMetSave& M : In.Met)
	{
		if (M.Pasture >= 0 && M.Pasture < QRHerd::Stops) Self->Met.Add(FIntVector(M.X, M.Y, M.Slot), M.Pasture);
	}
}
