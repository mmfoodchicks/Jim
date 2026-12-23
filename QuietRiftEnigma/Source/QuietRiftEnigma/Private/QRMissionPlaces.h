#pragma once
#include "CoreMinimal.h"
#include "QRCampRules.h"
#include "QRCampSimComponent.h"
#include "QRCapitalOutpost.h"
#include "QRCaveEntrance.h"
#include "QRColonyActorIndex.h"
#include "QRColonyStateComponent.h"
#include "QRCrashSiteActor.h"
#include "QRFactionCamp.h"
#include "QRMapRules.h"
#include "QRMinorPOIActor.h"
#include "QRMissionErrand.h"
#include "QRNPCColonist.h"
#include "QROutpostRules.h"
#include "Engine/World.h"
#include "EngineUtils.h"

// Looking round the world for somebody, some place or some camp a quest or a
// task can be about.
namespace QRMissionPlaces
{
	struct FPlace
	{
		AActor* Actor = nullptr;
		FVector At = FVector::ZeroVector;
		FString Name;
		QRMap::EMark Kind = QRMap::EMark::Landmark;
		double Cm = 0.0;             // from where one asked
	};
	enum EWhich { Wrecks = 1, Caves = 2, Vents = 4, Landmarks = 8, Posts = 16 };

	// Nearest first.
	inline TArray<FPlace> Places(const UWorld* World, const FVector& From, double MinM, double MaxM, int32 Which)
	{
		TArray<FPlace> Out;
		const auto Add = [&](AActor* Actor, const FString& Name, QRMap::EMark Kind)
		{
			const double Cm = FVector::Dist2D(Actor->GetActorLocation(), From);
			if (Cm < MinM * 100.0 || Cm > MaxM * 100.0) return;
			FPlace& New = Out.AddDefaulted_GetRef();
			New.Actor = Actor;
			New.At = Actor->GetActorLocation();
			New.Name = Name;
			New.Kind = Kind;
			New.Cm = Cm;
		};
		if (Which & Wrecks)
			for (TActorIterator<AQRCrashSiteActor> It(World); It; ++It) Add(*It, It->GetSiteName().ToString(), QRMap::EMark::Wreck);
		if (Which & Caves)
			for (TActorIterator<AQRCaveEntrance> It(World); It; ++It) Add(*It, It->DisplayName.ToString(), QRMap::EMark::Cave);
		if (Which & (Vents | Landmarks))
			for (TActorIterator<AQRMinorPOIActor> It(World); It; ++It)
				if (Which & (It->ArchetypeId == TEXT("ThermalVentField") ? Vents : Landmarks))
					Add(*It, (It->DisplayName.IsEmpty() ? AQRMinorPOIActor::ArchetypeDisplayName(It->ArchetypeId) : It->DisplayName).ToString(), QRMap::EMark::Landmark);
		if (Which & Posts)
			for (TActorIterator<AQRCapitalOutpost> It(World); It; ++It) Add(*It, ANSI_TO_TCHAR(QROutpost::Of(It->Tier()).Name), QRMap::EMark::PinDanger);
		Out.Sort([](const FPlace& A, const FPlace& B) { return A.Cm < B.Cm; });
		return Out;
	}

	inline bool Working(const AQRNPCColonist* Person)
	{
		return Person && Person->bRecruited && !Person->IsColonistDead() && !Person->IsLeaving() && !Person->IsOnTrip() && !Person->bAway;
	}

	// The best of the camp for it, with some luck in it so that it is not
	// always the same person. Weight 0 = not them.
	template <typename WeightFn>
	inline AQRNPCColonist* Pick(const UWorld* World, WeightFn&& Weight)
	{
		AQRNPCColonist* Best = nullptr;
		float Most = 0.0f;
		for (AQRNPCColonist* Person : UQRColonyActorIndex::Colonists(World))
		{
			if (!Working(Person)) continue;
			const float Mine = float(Weight(*Person)) * FMath::FRandRange(0.6f, 1.0f);
			if (Mine > Most) { Most = Mine; Best = Person; }
		}
		return Best;
	}

	// "an engineer", for a sentence.
	inline FString Trade(EQRNPCRole Job)
	{
		const FString Name = AQRNPCColonist::RoleName(Job).ToLower();
		const bool bVowel = !Name.IsEmpty() && FString(TEXT("aeiou")).Contains(Name.Left(1));
		return (bVowel ? TEXT("an ") : TEXT("a ")) + Name;
	}

	inline FString Joined(const TArray<FString>& Words)
	{
		if (Words.Num() < 2) return Words.IsEmpty() ? FString() : Words[0];
		TArray<FString> Head = Words;
		const FString Last = Head.Pop();
		return FString::Join(Head, TEXT(", ")) + TEXT(" and ") + Last;
	}

	// A first name nobody here has.
	inline FString FreeName(const UWorld* World, const UQRColonyStateComponent* Colony)
	{
		TSet<FString> Used;
		for (const AQRNPCColonist* Person : UQRColonyActorIndex::Colonists(World)) Used.Add(Person->DisplayName.ToString());
		if (Colony) for (const FQRSurvivorRecord& Person : Colony->SurvivorRecords) Used.Add(Person.DisplayName.ToString());
		const int32 First = FMath::RandRange(0, QRCamp::NameCount - 1);
		for (int32 I = 0; I < QRCamp::NameCount; ++I)
		{
			const FString Try = ANSI_TO_TCHAR(QRCamp::FirstNames[(First + I) % QRCamp::NameCount]);
			if (!Used.Contains(Try)) return Try;
		}
		return ANSI_TO_TCHAR(QRCamp::FirstNames[First]);
	}

	// Level ground nobody is standing on.
	inline bool OpenGround(const UWorld* World, const FVector& From, double MinM, double MaxM, FVector& Out)
	{
		for (int32 Try = 0; Try < 24; ++Try)
		{
			const double Angle = FMath::FRandRange(0.0, 2.0 * UE_DOUBLE_PI), Far = 100.0 * FMath::FRandRange(MinM, MaxM);
			FVector At, Beside;
			if (!QRMissionErrand::Ground(World, From + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * Far, At)) continue;
			bool bLevel = FMath::Abs(At.Z - From.Z) < 6000.0;
			for (int32 Side = 0; Side < 4 && bLevel; ++Side)
				bLevel = QRMissionErrand::Ground(World, At + FRotator(0.0f, 90.0f * Side, 0.0f).Vector() * 900.0, Beside) && FMath::Abs(Beside.Z - At.Z) < 350.0;
			double Away = 0.0;
			QRMissionErrand::NearestPlayer(World, At, Away);
			if (!bLevel || Away < 5000.0) continue;
			Out = At;
			return true;
		}
		return false;
	}

	// The nearest camp that would open its gate to somebody we bring.
	inline AQRFactionCamp* TalkingCamp(const UWorld* World, const FVector& From, double MaxM)
	{
		AQRFactionCamp* Best = nullptr;
		double Nearest = MaxM * 100.0;
		for (TActorIterator<AQRFactionCamp> It(World); It; ++It)
		{
			const double Cm = FVector::Dist2D(It->GetActorLocation(), From);
			if (Cm > Nearest || !It->Sim || It->HasFallen() || !It->HasMet() || !QRCamp::Talks(It->Kind()) || It->MayRaidColony()) continue;
			Nearest = Cm;
			Best = *It;
		}
		return Best;
	}
}
