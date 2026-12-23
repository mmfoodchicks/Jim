// Homes: what a bed and the room round it are worth, and the table the crew
// eats at. The points are in QRHomeRules.h.
#include "QRCampLife.h"
#include "QRColonyActorIndex.h"
#include "QRCraftingBench.h"
#include "QRFieldShelter.h"
#include "QRFramePiece.h"
#include "QRHomeRules.h"
#include "QRNPCBrainComponent.h"
#include "QRNPCColonist.h"
#include "QRPeople.h"
#include "QRPowerPiece.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace QRHomeWork
{
	constexpr double LampCm = 700.0, FireCm = 500.0, RoomCm = 420.0, TableCm = 8000.0;

	// The beds and lamps of the camp, collected once for a whole look.
	struct FSurvey
	{
		TArray<const AQRFramePiece*> Beds, Lamps;
		explicit FSurvey(UWorld* World)
		{
			for (TActorIterator<AQRFramePiece> It(World); It; ++It)
				if (AQRFramePiece::IsBed(It->PlanId())) Beds.Add(*It);
				else if (It->PlanId() == AQRFramePiece::LampId() && !It->LampOff()) Lamps.Add(*It);
		}
	};

	static bool Walled(UWorld* World, const FVector& From, const FVector& To)
	{
		FHitResult Hit;
		return World->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, FCollisionQueryParams(SCENE_QUERY_STAT(QRHomeWall), false))
			&& Hit.GetActor() && Hit.GetActor()->IsA<AQRFramePiece>() && !AQRFramePiece::IsBed(CastChecked<AQRFramePiece>(Hit.GetActor())->PlanId());
	}

	static QRHome::FPlace Look(const AQRFramePiece& Bed, const FSurvey& Camp)
	{
		UWorld* World = Bed.GetWorld();
		const FVector At = Bed.GetActorLocation() + FVector(0, 0, 110);
		QRHome::FPlace Out;
		Out.Kind = Bed.PlanId() == AQRFramePiece::ProperBedId() ? QRHome::Bed::Proper : QRHome::Bed::Bunk;
		FHitResult Above;
		if (World->LineTraceSingleByChannel(Above, At, At + FVector(0, 0, 330), ECC_Visibility,
			FCollisionQueryParams(SCENE_QUERY_STAT(QRHomeRoof), false, &Bed)))
		{
			const AQRFramePiece* Piece = Cast<AQRFramePiece>(Above.GetActor());
			Out.bRoof = Piece && Piece->ProvidesCover();
		}
		if (!Out.bRoof)
			for (TActorIterator<AQRFieldShelter> It(World); It; ++It)
				if (!It->IsA<AQRBedroll>() && It->Covers(At)) { Out.bRoof = true; break; }
		for (const AActor* Table : UQRColonyActorIndex::Benches(&Bed))
			if (const AQRCraftingBench* Bench = Cast<AQRCraftingBench>(Table); Bench && Bench->HasOpenFire()
				&& FVector::DistSquared(At, Bench->GetActorLocation()) < FMath::Square(FireCm)) Out.bWarm = Out.bLit = true;      // a fire is a light as well
		if (!Out.bWarm) Out.bWarm = AQRPowerPiece::HeaterNear(&Bed, At);
		for (const AQRFramePiece* Lamp : Camp.Lamps)
			Out.bLit |= FVector::DistSquared(At, Lamp->GetActorLocation()) < FMath::Square(LampCm);
		for (const AQRFramePiece* Other : Camp.Beds)
			if (Other != &Bed && FVector::DistSquared(Other->GetActorLocation(), Bed.GetActorLocation()) < FMath::Square(RoomCm)
				&& !Walled(World, At, Other->GetActorLocation() + FVector(0, 0, 110))) ++Out.Others;
		return Out;
	}
}

FString UQRCampLife::HomeLine(const AQRFramePiece& Bed)
{
	const QRHome::FPlace At = QRHomeWork::Look(Bed, QRHomeWork::FSurvey(Bed.GetWorld()));
	const QRHome::Grade Now = QRHome::Of(At);
	FString Line = QRPeople::Wide(QRHome::Name(Now)).ToUpper() + FString::Printf(TEXT("    /    rest %d%%, healing in bed %d%%, mood %+d"),
		FMath::RoundToInt32(QRHome::Rest(Now) * 100.0f), FMath::RoundToInt32(QRHome::Heal(Now) * 100.0f), FMath::RoundToInt32(QRHome::Mood(Now)));
	TArray<FString> Better;
	if (!At.bRoof) Better.Add(TEXT("a roof"));
	if (!At.bWarm) Better.Add(TEXT("a fire or heater close by"));
	if (!At.bLit) Better.Add(TEXT("a lamp"));
	if (At.Kind != QRHome::Bed::Proper) Better.Add(TEXT("a proper bed"));
	if (At.Others > 0) Better.Add(TEXT("fewer beds in the room"));
	if (Now != QRHome::Grade::Fine) Line += TEXT("\nWould make it better: ") + FString::Join(Better, TEXT(", "));
	return Line;
}

void UQRCampLife::LookAtHomes()
{
	const double Clock = GetWorld()->GetTimeSeconds();
	if (Clock < NextHomeLook) return;
	NextHomeLook = Clock + 15.0;
	const TArray<AQRNPCColonist*> People = Crew();
	if (!People.ContainsByPredicate([](const AQRNPCColonist* One) { return One->Career.Bunk.IsValid(); })) return;
	const QRHomeWork::FSurvey Camp(GetWorld());
	for (AQRNPCColonist* Person : People)
		for (const AQRFramePiece* Bed : Camp.Beds)
			if (Person->Career.Bunk.IsValid() && Bed->Guid() == Person->Career.Bunk)
				Person->Career.HomeGrade = uint8(QRHome::Of(QRHomeWork::Look(*Bed, Camp)));
}

int32 UQRCampLife::Seats() const { return Things(EQRCampThing::Table).Num() * QRHome::SeatsPerTable; }

bool UQRCampLife::SeatFor(const AQRNPCColonist& Who, FVector& Out) const
{
	const TArray<AQRCampPiece*> Tables = Things(EQRCampThing::Table);
	if (Tables.IsEmpty() || !Who.Brain) return false;
	// Everybody has their own place: the first eight at the first table, and so on.
	const int32 Place = Crew().IndexOfByKey(&Who);
	if (Place == INDEX_NONE || !Tables.IsValidIndex(Place / QRHome::SeatsPerTable)) return false;
	const AQRCampPiece* Table = Tables[Place / QRHome::SeatsPerTable];
	if (FVector::DistSquared2D(Table->GetActorLocation(), Who.Brain->HomePosition) > FMath::Square(QRHomeWork::TableCm)) return false;
	const QRHome::FSpot Chair = QRHome::Seat(Place);
	Out = Table->GetActorTransform().TransformPosition(FVector(Chair.X, Chair.Y, 0.0));
	return true;
}

FQRCampLine UQRCampLife::HomesLine() const
{
	int32 Without = 0, Of[4] = { 0, 0, 0, 0 };
	const TArray<AQRNPCColonist*> People = Crew();
	for (const AQRNPCColonist* Person : People)
		if (Person->Career.Bunk.IsValid()) ++Of[FMath::Min<uint8>(Person->Career.HomeGrade, 3)];
		else ++Without;
	FQRCampLine Out;
	Out.Head = TEXT("HOMES");
	TArray<FString> Parts;
	if (Without > 0) Parts.Add(FString::Printf(TEXT("%d without a bed"), Without));
	static const TCHAR* const Words[] = { TEXT("rough"), TEXT("plain"), TEXT("good"), TEXT("fine") };
	for (int32 I = 3; I >= 0; --I)
		if (Of[I] > 0) Parts.Add(FString::Printf(TEXT("%d %s"), Of[I], Words[I]));
	const int32 Chairs = Seats();
	if (Chairs <= 0) Parts.Add(TEXT("no mess table"));
	else if (Chairs < People.Num()) Parts.Add(FString::Printf(TEXT("%d seats at the table for %d"), Chairs, People.Num()));
	else Parts.Add(TEXT("everybody eats at the table"));
	Out.Text = FString::Join(Parts, TEXT("    /    "));
	Out.bWorry = Without > 0;
	return Out;
}
