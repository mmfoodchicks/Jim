#include "QRStormShelter.h"
#include "QRColonyActorIndex.h"
#include "QRColonyStateComponent.h"
#include "QRFieldShelter.h"
#include "QRFramePiece.h"
#include "QRGameMode.h"
#include "QRNPCBrainComponent.h"
#include "QRNPCColonist.h"
#include "QRNPCStep.h"
#include "QRSky.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"

namespace QRStormShelter
{
	constexpr double ReachCm = 8000.0;     // further than this nobody runs for a roof
	constexpr double HomeRunCm = 40000.0;  // except to the camp's own
	constexpr double ElbowCm = 85.0;     // room for one

	bool IsOn(const UObject* Context)
	{
		float Strength = 0.0f;
		const QRWeather::ESky Sky = QRSky::Now(Context, Strength);
		return QRWeather::DrivesIn(Sky, Strength);
	}

	bool Roofed(const UWorld* World, const FVector& At, const AActor* Ignore)
	{
		return QRSky::Cover(World, At + FVector(0.0, 0.0, 60.0), Ignore) >= 1.0f;
	}

	bool MayStay(const AQRNPCColonist& Who, bool bToBed)
	{
		if (Who.IsOnTrip() && Who.RoutePace <= 0.0f) return true;
		const UQRNPCBrainComponent* Brain = Who.Brain;
		if (bToBed) return !Brain || Roofed(Who.GetWorld(), Brain->AssignedBed, &Who);
		if (Who.ColonistRole == EQRNPCRole::Guard || (Who.ColonistRole == EQRNPCRole::Medic && Who.IsBusy())) return true;
		const bool bAtDesk = Who.Leads() && Who.Career.Duty != EQRLeaderDuty::FieldWork;
		const bool bAtBench = Who.ColonistRole == EQRNPCRole::Cook || Who.ColonistRole == EQRNPCRole::Researcher;
		return (bAtDesk || bAtBench) && Brain && Roofed(Who.GetWorld(), Brain->AssignedWorkPost, &Who);
	}

	bool Find(const AQRNPCColonist& Who, TConstArrayView<FVector> Not, FVector& Out)
	{
		UWorld* World = Who.GetWorld();
		if (!World) return false;
		const FVector Here = Who.GetActorLocation();
		TArray<FVector> Taken;
		for (const AQRNPCColonist* Other : UQRColonyActorIndex::Colonists(&Who))
			if (Other && Other != &Who && Other->Brain && !Other->Brain->StormPlace().IsZero()) Taken.Add(Other->Brain->StormPlace());

		const FQRNPCStep Body(Who, nullptr);
		// Near where they stand, or near where they live: whoever works in the
		// woods runs home. The nearest of either.
		const FVector Home = Who.Brain && !Who.Brain->HomePosition.IsZero() ? Who.Brain->HomePosition : Here;
		const auto InReach = [&](const FVector& At, double Slack)
		{
			return FVector::DistSquared2D(At, Here) < FMath::Square(ReachCm + Slack)
				|| (FVector::DistSquared2D(At, Home) < FMath::Square(ReachCm + Slack) && FVector::DistSquared2D(At, Here) < FMath::Square(HomeRunCm + Slack));
		};
		double Best = TNumericLimits<double>::Max();
		const auto Look = [&](const FVector& At, float UpCm, float DownCm)
		{
			const double Away = FVector::DistSquared2D(At, Here);
			if (Away >= Best || !InReach(At, 0.0)) return;
			for (const FVector& One : Taken) if (FVector::DistSquared2D(One, At) < FMath::Square(ElbowCm) && FMath::Abs(One.Z - At.Z) < 250.0) return;
			for (const FVector& One : Not) if (FVector::DistSquared2D(One, At) < FMath::Square(250.0)) return;
			FVector There;
			if (!Body.Stand(At, UpCm, DownCm, There)) return;
			Best = Away;
			Out = There;
		};
		// Four to a tile, under anything that keeps the rain off.
		for (TActorIterator<AQRFramePiece> It(World); It; ++It)
		{
			if (!It->ProvidesCover() || It->Unfinished() || !InReach(It->GetActorLocation(), 300.0)) continue;
			for (const double X : {-95.0, 95.0})
				for (const double Y : {-95.0, 95.0})
					Look(It->GetActorTransform().TransformPosition(FVector(X, Y, -115.0)), 5.0f, 330.0f);
		}
		for (TActorIterator<AQRFieldShelter> It(World); It; ++It)
			if (!It->IsA<AQRBedroll>())
				for (const double X : {-45.0, 45.0}) Look(It->GetActorTransform().TransformPosition(FVector(X, 0.0, 95.0)), 5.0f, 60.0f);
		return Best < TNumericLimits<double>::Max();
	}

	void NoRoof(AQRNPCColonist& Who)
	{
		static double ToldAt = -1.0e6;
		const UWorld* World = Who.GetWorld();
		const AQRGameMode* Mode = World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
		if (!Mode || !Who.bRecruited) return;
		if (AGameStateBase* State = World->GetGameState())
			if (UQRColonyStateComponent* Colony = State->FindComponentByClass<UQRColonyStateComponent>())
				if (const FQRSurvivorRecord* Record = Colony->SurvivorRecords.FindByPredicate(
					[&Who](const FQRSurvivorRecord& One) { return One.SurvivorId == Who.GetFName() && One.bIsAlive; }))
					Colony->UpdateSurvivorRecord(Record->SurvivorId, Record->Health,
						FMath::Clamp(Record->Morale + QRWeather::NoRoofMorale, 0.0f, 100.0f), Record->Mood);
		// Once for a storm, not once for a head.
		const double Now = Mode->GetTotalGameHours();
		if (Now > ToldAt && Now - ToldAt < 12.0) return;
		ToldAt = Now;
		Mode->BroadcastColonyAlert(FText::FromString(TEXT("There isn't a roof for everybody in this storm. Those outside work on in it, and won't forget it.")));
	}

	FString Words(const UObject* Context, bool bThere)
	{
		float Strength = 0.0f;
		const FString Kind = ANSI_TO_TCHAR(QRWeather::Name(QRSky::Now(Context, Strength)));
		return bThere ? FString::Printf(TEXT("Waiting out the %s under a roof"), *Kind) : FString::Printf(TEXT("Running for a roof, out of the %s"), *Kind);
	}
}
