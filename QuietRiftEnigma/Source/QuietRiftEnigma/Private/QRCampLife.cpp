#include "QRCampLife.h"
#include "QRCharacter.h"
#include "QRColonyActorIndex.h"
#include "QRColonyStateComponent.h"
#include "QRCreedRules.h"
#include "QRFindRules.h"
#include "QRGameMode.h"
#include "QRHomeRules.h"
#include "QRNPCColonist.h"
#include "QRPeople.h"
#include "QRSaveTypes.h"
#include "QRStrainRules.h"
#include "Engine/World.h"

// The camp the crew lives in. This file holds the pieces, the clock and what
// the settlement screen reads; each worry has a file of its own.

UQRCampLife* UQRCampLife::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UQRCampLife>() : nullptr;
}

bool UQRCampLife::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

AQRGameMode* UQRCampLife::Mode() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
}

TArray<AQRNPCColonist*> UQRCampLife::Crew() const
{
	TArray<AQRNPCColonist*> Out;
	for (AQRNPCColonist* Person : UQRColonyActorIndex::Colonists(this))
		if (Person->bRecruited && !Person->IsColonistDead()) Out.Add(Person);
	return Out;
}

void UQRCampLife::Tell(const FString& Line) const
{
	if (const AQRGameMode* GM = Mode()) GM->BroadcastColonyAlert(FText::FromString(Line));
}

// ── The pieces ───────────────────────────────────────────────────────

void UQRCampLife::Enter(AQRCampPiece* Piece)
{
	if (Piece) Known.AddUnique(Piece);
}

void UQRCampLife::Leave(AQRCampPiece* Piece)
{
	Known.RemoveAll([Piece](const TWeakObjectPtr<AQRCampPiece>& One) { return !One.IsValid() || One.Get() == Piece; });
}

TArray<AQRCampPiece*> UQRCampLife::Things(EQRCampThing What) const
{
	TArray<AQRCampPiece*> Out;
	for (const TWeakObjectPtr<AQRCampPiece>& One : Known)
		if (AQRCampPiece* Piece = One.Get(); Piece && Piece->GetKind() == What) Out.Add(Piece);
	return Out;
}

// ── The clock ────────────────────────────────────────────────────────

void UQRCampLife::PassHours(double Hours)
{
	SinceLook += Hours;
	// About once a second while people play, at once after a sleep.
	if (SinceLook < 0.02 || !Mode()) return;
	const double Step = SinceLook;
	SinceLook = 0.0;
	Spirit = 0.0f;
	HeadsNow = 0;
	for (const AQRNPCColonist* Person : Crew()) { Spirit += QRPeople::Of(*Person).Camp; ++HeadsNow; }
	WaterHours(Step);
	LookAtHomes();
	HealthHours(Step);
	HeadHours(Step);
	CreedHours();
	FindHours();
	StudyHours();
}

float UQRCampLife::MoodOf(const AQRNPCColonist& Who) const
{
	const QRTrait::FRow Like = QRPeople::Of(Who);
	float Sum = Like.Mood + QRTrait::Around(Spirit, Like.Camp);
	if (Who.Career.Bunk.IsValid()) Sum += QRHome::Mood(QRHome::Grade(FMath::Min<uint8>(Who.Career.HomeGrade, 3)));
	Sum += QRCreed::Mood(FitOf(Who));
	if (const QRStrain::FRow* Weight = StrainOf(Who)) Sum += Weight->Mood;
	return Sum + QRHome::TableMood(Seats(), HeadsNow);
}

void UQRCampLife::DayPassed(int32 Days)
{
	if (Days <= 0 || !Mode()) return;
	WaterDay(Days);
	HealthDay(Days);
	CreedDay(Days);
	FindDay(Days);
	StudyDay();
}

void UQRCampLife::Publish(TArray<FQRCampLine>& Out)
{
	if (--LinesIn > 0) return;
	LinesIn = 3;
	const AQRGameMode* GM = Mode();
	const int32 Heads = Crew().Num();
	TArray<FQRCampLine> Now;
	if (GM && Heads > 0)
	{
		const float Food = GM->GetColonyFoodDays();
		FQRCampLine& Meals = Now.AddDefaulted_GetRef();
		Meals.Head = TEXT("FOOD");
		Meals.Text = Food < 1.0f ? FString(TEXT("Not enough for tomorrow")) : FString::Printf(TEXT("%d day%s for %d people"),
			FMath::FloorToInt32(Food), Food < 2.0f ? TEXT("") : TEXT("s"), Heads);
		Meals.bWorry = Food < GM->FoodBlockerDays;
		Now.Add(WaterLine());
		Now.Add(HomesLine());
		Now.Add(HealthLine());
		if (FQRCampLine Minds = StrainsLine(); !Minds.Head.IsEmpty()) Now.Add(MoveTemp(Minds));
		if (FQRCampLine Creed = CreedBoardLine(); !Creed.Head.IsEmpty() && !GM->bCreativeMode) Now.Add(MoveTemp(Creed));
		if (FQRCampLine Finds = FindsLine(); !Finds.Head.IsEmpty() && !GM->bCreativeMode) Now.Add(MoveTemp(Finds));
		if (UQRColonyStateComponent* State = GM->ColonyState)
		{
			State->FoodSupplyDays = Food;
			State->WaterSupplyDays = float(WaterDays());
		}
	}
	if (Out != Now) Out = MoveTemp(Now);
}

// ── Saving ───────────────────────────────────────────────────────────

void UQRCampLife::Capture(FQRCampLifeSaveData& Out) const
{
	Out.bTankKnown = bTankKnown;
	Out.Tank = float(Tank);
	Out.DryDays = float(DryDays);
	Out.Shores = Shores;
	Out.MostPlayers = MostPlayers;
	Out.FeverQuiet = FeverQuiet;
	Out.Served = Served;
	Out.FoundAt = FoundAt;
}

void UQRCampLife::Restore(const FQRCampLifeSaveData& In)
{
	bTankKnown = In.bTankKnown;
	Tank = FMath::Max(0.0, double(In.Tank));
	DryDays = FMath::Clamp(double(In.DryDays), 0.0, 5.0);
	Shores = In.Shores;
	MostPlayers = FMath::Max(1, In.MostPlayers);
	FeverQuiet = In.FeverQuiet;
	Served = In.Served;
	ServiceLeft = 0.0;
	CreedSeen.Reset();
	FoundAt = In.FoundAt;
	Sites.Reset();
	Greeted.Reset();
	NextSites = 0.0;
	FeverNow = -1;
	Trips.Reset();
	NextShoreLook = NoTripBefore = 0.0;
	LinesIn = 0;
}
