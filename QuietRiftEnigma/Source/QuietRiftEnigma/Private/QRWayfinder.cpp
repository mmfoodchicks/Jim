#include "QRWayfinder.h"
#include "QRDetourRules.h"
#include "QRFramePiece.h"
#include "QRNPCColonist.h"
#include "QRNPCStep.h"
#include "DrawDebugHelpers.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"

namespace QRWayfinder
{
	using QRDetour::FPoint;
	using QRDetour::FScale;

	constexpr double FrameMs     = 1.0;      // for everybody together
	constexpr double RestSeconds = 10.0;     // no way: not again for a while
	constexpr double GlanceCm    = 800.0;    // a wall of the camp is seen from this far
	constexpr float  DropCm      = 100.0f;   // further down than this is no way
	constexpr int32  MostStops   = 3;        // ways that led nowhere, in a row

	static int32 Draw = 0;
	static FAutoConsoleVariableRef DrawVar(TEXT("qr.Ways.Draw"), Draw, TEXT("Show the ways people have found round things (host)."));

	struct FPlace
	{
		FVector At;
		double ReachCm;
		bool bWide;       // the whole camp, two metres at a time
		bool bStage;      // not the goal itself, only some way towards it
	};
	struct FWalker
	{
		TArray<FVector> Way;                    // still to pass, the next one last
		FVector Goal = FVector::ZeroVector;     // what it was looked for
		TArray<FPlace> Places;                  // to try after this one, the next one last
		TUniquePtr<QRDetour::FLook> Look;
		TArray<TWeakObjectPtr<const AActor>> Doors;   // shut, and open for them
		QRDetour::FHeadway Headway;
		FVector Glanced = FVector::ZeroVector;
		double WorkMs = 0.0, RestUntil = 0.0, NextPeek = 0.0, NextLook = 0.0, NextGlance = 0.0, SeenAt = 0.0;
		int32 Stops = 0;
		bool bWide = false, bNow = false;
	};
	static TMap<TWeakObjectPtr<const AActor>, FWalker> Walkers;
	static double FrameAt = -1.0, SpentMs = 0.0, CleanAt = 0.0;

	static FPoint Of(const FVector& V) { return {V.X, V.Y, V.Z}; }
	static FVector Of(const FPoint& P) { return FVector(P.X, P.Y, P.Z); }

	// One search has had its share.
	static bool Enough(bool bWide, double Ms, int32 Steps) { return Ms > (bWide ? 120.0 : 30.0) || Steps > (bWide ? 1500 : 600); }

	static bool Step(const FQRNPCStep& Body, const FPoint& From, const FPoint& To, FPoint& Out)
	{
		// A third of a metre at a time: a slope is climbed as they climb it.
		FVector At = Of(From);
		for (int32 Left = FMath::Max(1, FMath::CeilToInt32(QRDetour::Gap(From, To) / 34.0)); Left > 0; --Left)
		{
			const FVector Way = FVector(To.X - At.X, To.Y - At.Y, 0.0) / Left;
			FVector Next;
			if (!Body.Take(At, Way, 45.0f, DropCm, Next)) return false;
			if (FVector::DistSquared2D(Next, At) < 0.04 * Way.SizeSquared2D()) return false;
			At = Next;
		}
		Out = Of(At);
		return true;
	}

	// From this square one can do what one came for: no wall in between.
	static bool Sees(const FQRNPCStep& Body, const FVector& From, const FVector& Goal)
	{
		FHitResult Hit;
		if (!Body.World->LineTraceSingleByChannel(Hit, From, FVector(Goal.X, Goal.Y, From.Z), ECC_Visibility, Body.Query)) return true;
		// The thing itself, not what it stands behind. A wall only counts when
		// it is what they came for.
		const AQRFramePiece* Wall = Cast<AQRFramePiece>(Hit.GetActor());
		return Wall ? FVector::DistSquared2D(Wall->GetActorLocation(), Goal) < FMath::Square(60.0)
			: FVector::DistSquared2D(Hit.ImpactPoint, Goal) < FMath::Square(160.0);
	}

	// Out in the open: not on somebody's roof, nor in a house.
	static bool Outside(const FQRNPCStep& Body, const FVector& There)
	{
		FHitResult Hit;
		return !Body.World->LineTraceSingleByChannel(Hit, There, There - FVector(0.0, 0.0, 150.0), ECC_Visibility, Body.Query)
			|| !Cast<AQRFramePiece>(Hit.GetActor());
	}

	// Straight there: nothing in between, and ground all along.
	static bool Open(const FQRNPCStep& Body, const FVector& From, const FVector& To)
	{
		if (!Body.Clear(From, To)) return false;
		const int32 Parts = FMath::CeilToInt32(FVector::Dist2D(From, To) / 120.0);
		for (int32 I = 1; I < Parts; ++I)
		{
			FVector There;
			if (!Body.Stand(FMath::Lerp(From, To, double(I) / Parts), 50.0f, 110.0f, There)) return false;
		}
		return true;
	}

	static bool IsOurs(const AActor& Who) { return Who.IsA<AQRNPCColonist>(); }

	// One of the camp's own walls across their path: no need to run into it
	// first.
	static bool WallAhead(const AActor& Who, const FVector& Here, const FVector& Goal, double ReachCm)
	{
		const double Away = FMath::Min(FVector::Dist2D(Goal, Here) - ReachCm, GlanceCm);
		if (Away < 60.0) return false;
		const FVector Ahead = (Goal - Here).GetSafeNormal2D();
		const FPoint From = Of(Here + Ahead * 50.0), To = Of(Here + Ahead * Away);
		const AQRFramePiece::FGroundPlan Plan = AQRFramePiece::GroundPlan(Who.GetWorld(), Here, GlanceCm + 250.0, IsOurs(Who));
		for (int32 I = 0; I + 1 < Plan.Walls.Num(); I += 2)
			if (QRDetour::Apart(From, To, Of(Plan.Walls[I]), Of(Plan.Walls[I + 1])) < QRDetour::BodyCm) return true;
		return false;
	}

	static FQRNPCStep BodyOf(const FWalker& W, const AActor& Who, const AActor* Ignore)
	{
		FQRNPCStep Body(Who, Ignore);
		for (const TWeakObjectPtr<const AActor>& Door : W.Doors) if (Door.IsValid()) Body.Query.AddIgnoredActor(Door.Get());
		return Body;
	}

	// Sets out to look for a way to the next place on the list.
	static bool Next(FWalker& W, const AActor& Who, const AActor* Ignore)
	{
		const FVector Here = Who.GetActorLocation();
		while (!W.Places.IsEmpty())
		{
			const FPlace Place = W.Places.Pop();
			const FScale& Scale = Place.bWide ? QRDetour::Wide : QRDetour::Close;
			const AQRFramePiece::FGroundPlan Plan = AQRFramePiece::GroundPlan(Who.GetWorld(), Here, Scale.HalfCm() * 1.42 + 200.0, IsOurs(Who));
			// Doors and gates open for colonists.
			W.Doors.Reset();
			for (const AQRFramePiece* Door : Plan.Shut) W.Doors.Add(Door);
			// The squares lie on the lattice of the nearest house, so that
			// doorways fall into the middle of one.
			const AQRFramePiece* Mark = Plan.Nearest;
			const QRDetour::FGrid Grid = QRDetour::FGrid::On(Of(Here), Mark ? Of(Mark->GetActorLocation()) : Of(Here), Mark ? Mark->GetActorRotation().Yaw : 0.0, Scale);
			const FQRNPCStep Body = BodyOf(W, Who, Ignore);
			int32 Square = INDEX_NONE;
			double Lowest = TNumericLimits<double>::Max();
			for (const int One : QRDetour::Around(Grid, Of(Place.At), Place.bWide ? 300.0 : FMath::Clamp(Place.ReachCm, 150.0, 300.0)))
			{
				FVector At = Of(Grid.At(One));
				At.Z = Place.At.Z;
				FVector There;
				if (Place.bStage)
				{
					// The ground out there, not the top of some rock.
					const float Up = Place.bWide ? 3000.0f : 800.0f;
					if (Body.Stand(At, Up, Up * 1.5f, There) && There.Z < Lowest && Outside(Body, There))
					{
						Lowest = There.Z;
						Square = One;
					}
				}
				else if ((Body.Stand(At, 120.0f, 260.0f, There) || Body.Stand(At, 40.0f, 180.0f, There)) && Sees(Body, There, Place.At))
				{
					Square = One;
					break;
				}
			}
			if (Square == INDEX_NONE) continue;
			W.Look = MakeUnique<QRDetour::FLook>(Grid, Of(Here), Square);
			for (int32 I = 0; I + 1 < Plan.Walls.Num(); I += 2) W.Look->Wall(Of(Plan.Walls[I]), Of(Plan.Walls[I + 1]));
			for (int32 I = 0; I + 1 < Plan.Doorways.Num(); I += 2) W.Look->Doorway(Of(Plan.Doorways[I]), Of(Plan.Doorways[I + 1]));
			W.bWide = Place.bWide;
			W.WorkMs = 0.0;
			return true;
		}
		return false;
	}

	static bool Begin(FWalker& W, const AActor& Who, const FVector& Goal, double ReachCm, const AActor* Ignore, double Now)
	{
		const FVector Here = Who.GetActorLocation();
		const FVector Ahead = (Goal - Here).GetSafeNormal2D();
		const double Away = FVector::Dist2D(Goal, Here);
		W.bNow = false;
		W.NextLook = Now + 1.5;
		W.Goal = Goal;
		W.Look.Reset();
		W.Places.Reset();
		const auto Stage = [&](bool bWide, double Turn)
		{
			const double Cm = (bWide ? QRDetour::Wide : QRDetour::Close).StageCm;
			W.Places.Add({Here + FRotator(0.0, Turn, 0.0).RotateVector(Ahead) * Cm, 0.0, bWide, true});
		};
		// Last in, first tried: close by, and if that is no good all of the camp.
		if (Away < QRDetour::Wide.HalfCm() - 600.0) W.Places.Add({Goal, ReachCm, true, false});
		else for (const double Turn : {-40.0, 40.0, 0.0}) Stage(true, Turn);
		if (Away < QRDetour::Close.HalfCm() - 300.0) W.Places.Add({Goal, ReachCm, false, false});
		else Stage(false, 0.0);
		if (Next(W, Who, Ignore)) return true;
		W.RestUntil = Now + RestSeconds;
		return false;
	}

	// A slice of the search. False: over, one way or the other.
	static bool Run(FWalker& W, const AActor& Who, const AActor* Ignore, double Now)
	{
		if (FrameAt != Now) { FrameAt = Now; SpentMs = 0.0; }
		if (SpentMs >= FrameMs) return true;
		const double Begun = FPlatformTime::Seconds();
		const auto Ms = [Begun] { return (FPlatformTime::Seconds() - Begun) * 1000.0; };
		const double Slice = FrameMs - SpentMs;
		const FQRNPCStep Body = BodyOf(W, Who, Ignore);
		std::vector<FPoint> Found;
		const QRWays::EFound Says = W.Look->Find([&Body](const FPoint& From, const FPoint& To, FPoint& Out) { return Step(Body, From, To, Out); },
			[&] { return Ms() > Slice || Enough(W.bWide, W.WorkMs + Ms(), W.Look->Asked()); }, Found);
		const double Took = Ms();
		SpentMs += Took;
		W.WorkMs += Took;
		if (Says == QRWays::EFound::OutOfTime && !Enough(W.bWide, W.WorkMs, W.Look->Asked())) return true;

		W.Look.Reset();
		if (Says != QRWays::EFound::Yes && Next(W, Who, Ignore)) return true;
		W.Places.Reset();
		W.Way.Reset(int32(Found.size()));
		// A way of one square: they stand as near to it as one gets.
		if (Says != QRWays::EFound::Yes || Found.size() < 2)
		{
			W.RestUntil = Now + RestSeconds;
			W.Stops = 0;
			return false;
		}
		for (size_t I = Found.size(); I-- > 0;) W.Way.Add(Of(Found[I]));
		W.Headway = QRDetour::FHeadway();
		W.NextPeek = 0.0;
		return false;
	}

	FVector Aim(const AActor& Who, const FVector& Goal)
	{
		FWalker* W = Walkers.Find(&Who);
		if (!W || W->Way.IsEmpty()) return Goal;
		const FVector Here = Who.GetActorLocation();
		while (!W->Way.IsEmpty() && FVector::DistSquared2D(Here, W->Way.Last()) < FMath::Square(QRDetour::PassedCm)) W->Way.Pop();
		if (!W->Way.IsEmpty()) return W->Way.Last();
		W->Stops = 0;
		return Goal;
	}

	bool Note(const AActor& Who, const FVector& Goal, float Speed, float ReachCm, const AActor* Ignore)
	{
		const UWorld* World = Who.GetWorld();
		if (!World) return false;
		const double Now = World->GetTimeSeconds();
		if (Now > CleanAt || Now < CleanAt - 60.0)
		{
			CleanAt = Now + 20.0;
			for (auto It = Walkers.CreateIterator(); It; ++It)
				if (!It.Key().IsValid() || Now - It.Value().SeenAt > 30.0 || Now < It.Value().SeenAt) It.RemoveCurrent();
		}
		FWalker& W = Walkers.FindOrAdd(&Who);
		W.SeenAt = Now;
		const FVector Here = Who.GetActorLocation();
		const double Moved = FVector::DistSquared2D(Goal, W.Goal);

		if (W.Look)
		{
			if (Moved < FMath::Square(1500.0)) return Run(W, Who, Ignore, Now);
			// They want something else by now.
			W.Look.Reset();
			W.Places.Reset();
			W.Way.Reset();
		}

		const bool bStuck = W.Headway.Stuck(Now, Of(Here), Speed);
		if (W.Way.IsEmpty())
		{
			if (Now >= W.NextGlance || FVector::DistSquared2D(Goal, W.Glanced) > FMath::Square(300.0))
			{
				W.NextGlance = Now + 1.5;
				W.Glanced = Goal;
				W.bNow |= WallAhead(Who, Here, Goal, ReachCm);
			}
			if ((!bStuck && !W.bNow) || Now < W.NextLook) return false;
			if (Now < W.RestUntil && Moved < FMath::Square(200.0)) return false;
			if (FVector::Dist2D(Goal, Here) < ReachCm + 60.0 || W.Stops >= MostStops)
			{
				W.Stops = 0;
				W.bNow = false;
				W.RestUntil = Now + RestSeconds;
				W.Goal = Goal;
				return false;
			}
			return Begin(W, Who, Goal, ReachCm, Ignore, Now);
		}

		if (Draw)
			for (int32 I = 1; I < W.Way.Num(); ++I) DrawDebugLine(World, W.Way[I - 1], W.Way[I], FColor::Cyan, false, 0.1f, 0, 3.0f);
		if (bStuck)
		{
			// Something new in the way, or a door that nobody opens just now.
			W.Way.Reset();
			W.bNow = true;
			++W.Stops;
			return false;
		}
		if (Now < W.NextPeek) return false;
		W.NextPeek = Now + 0.35;
		const FQRNPCStep Body(Who, Ignore);
		// What they walk to has moved: straight there, or a new way while they
		// walk the old one.
		if (Moved > FMath::Square(300.0))
		{
			if (Moved > FMath::Square(1500.0) ||
				(FVector::DistSquared2D(Goal, Here) < FMath::Square(1200.0) && Open(Body, Here, FVector(Goal.X, Goal.Y, Here.Z))))
			{
				W.Way.Reset();
				return false;
			}
			return Now >= W.NextLook && Begin(W, Who, Goal, ReachCm, Ignore, Now);
		}
		// Cut the corners they can see past, up to six metres.
		for (int32 Skip = FMath::Min(W.bWide ? 3 : 5, W.Way.Num() - 1); Skip > 0; --Skip)
		{
			if (!Open(Body, Here, W.Way[W.Way.Num() - 1 - Skip])) continue;
			W.Way.SetNum(W.Way.Num() - Skip);
			break;
		}
		return false;
	}

	void Forget(const AActor& Who)
	{
		if (const FWalker* W = Walkers.Find(&Who); W && (W->Look || !W->Way.IsEmpty() || W->Stops > 0)) Walkers.Remove(&Who);
	}

	void LookNow(const AActor& Who)
	{
		Walkers.Remove(&Who);
		FWalker& W = Walkers.Add(&Who);
		W.bNow = true;
		W.SeenAt = Who.GetWorld() ? Who.GetWorld()->GetTimeSeconds() : 0.0;
	}
}
