// Camp fever, sickbeds and latrines. When it starts and how it travels is in
// QRFeverRules.h; what it does to a body in QRSicknessRules.h.
#include "QRCampLife.h"
#include "QRCampCount.h"
#include "QRColonyActorIndex.h"
#include "QRCraftingBench.h"
#include "QRFeverRules.h"
#include "QRFramePiece.h"
#include "QRGameMode.h"
#include "QRHomeRules.h"
#include "QRNPCBrainComponent.h"
#include "QRNPCColonist.h"
#include "QRPeople.h"
#include "QRSicknessRules.h"
#include "QRStormShelter.h"
#include "QRSurvivalComponent.h"
#include "QRWashStand.h"
#include "QRWildlifeAIController.h"
#include "QRWildlifeBase.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

namespace QRFeverWork
{
	constexpr float CoughCm = 900.0f;
	constexpr double LookSeconds = 5.0, SurveySeconds = 20.0;

	static bool Hot(const UQRSurvivalComponent* Body) { return Body && !Body->bIsDead && Body->HasInjury(EQRInjuryType::Fever); }
	static bool Lies(const AQRNPCColonist& Who) { return Who.Brain && Who.Brain->State == EQRNPCBrainState::Sleep; }
	static void Infect(UQRSurvivalComponent& Body)
	{
		FQRMeal Air;
		Air.Sickness = uint8(QRSick::EKind::Fever);
		Air.Dose = 1.0f;
		Air.HoursLeft = QRSick::FeltAfter(QRSick::EKind::Fever);
		Body.Swallow(Air);
	}
	// From the breath of it to the day they can catch it again.
	static double Safe()
	{
		return QRSick::FeltAfter(QRSick::EKind::Fever) + QRSick::SymptomOf(QRSick::EKind::Fever, 0).Hours + QRFever::SafeHours;
	}
	static bool Roof(const UWorld* World, const FVector& At, const AActor* Not)
	{
		FHitResult Hit;
		return World->LineTraceSingleByChannel(Hit, At, At + FVector(0, 0, 330), ECC_Visibility, FCollisionQueryParams(SCENE_QUERY_STAT(QRFeverRoof), false, Not))
			&& Cast<AQRFramePiece>(Hit.GetActor()) != nullptr;
	}
	static bool Apart(const UWorld* World, const AActor& A, const AActor& B)
	{
		FCollisionQueryParams Query(SCENE_QUERY_STAT(QRFeverWall), false, &A);
		Query.AddIgnoredActor(&B);
		FHitResult Hit;
		return World->LineTraceSingleByChannel(Hit, A.GetActorLocation() + FVector(0, 0, 40), B.GetActorLocation() + FVector(0, 0, 40), ECC_Visibility, Query)
			&& Cast<AQRFramePiece>(Hit.GetActor()) != nullptr;
	}
}

// ── The camp as a place ──────────────────────────────────────────────

void UQRCampLife::SurveyHealth()
{
	UWorld* World = GetWorld();
	const double Clock = World->GetTimeSeconds();
	if (Clock < NextHealthSurvey) return;
	NextHealthSurvey = Clock + QRFeverWork::SurveySeconds;
	const AQRGameMode* GM = Mode();
	FVector Middle = FVector::ZeroVector;
	if (!GM || !GM->GetColonyAnchor(Middle)) return;
	const auto InCamp = [&Middle](const AActor* One) { return FVector::DistSquared2D(One->GetActorLocation(), Middle) < FMath::Square(QRFever::CampCm); };

	// Where people sleep, eat and cook: nobody goes to a latrine beside that.
	TArray<FVector> Clean;
	for (TActorIterator<AQRFramePiece> It(World); It; ++It) if (AQRFramePiece::IsBed(It->PlanId())) Clean.Add(It->GetActorLocation());
	for (const AQRCampPiece* Piece : Things(EQRCampThing::Table)) Clean.Add(Piece->GetActorLocation());
	for (const AQRCampPiece* Piece : Things(EQRCampThing::Sickbed)) Clean.Add(Piece->GetActorLocation());
	for (const AActor* Table : UQRColonyActorIndex::Benches(this))
		if (const AQRCraftingBench* Bench = Cast<AQRCraftingBench>(Table); Bench && Bench->HasOpenFire()) Clean.Add(Bench->GetActorLocation());
	Dirt = {};
	const TArray<AQRNPCColonist*> People = Crew();
	Dirt.Heads = People.Num();
	for (AQRCampPiece* Piece : Things(EQRCampThing::Latrine))
	{
		const FVector At = Piece->GetActorLocation();
		const bool bClose = Clean.ContainsByPredicate([&At](const FVector& One) { return FVector::DistSquared2D(One, At) < FMath::Square(QRFever::TooCloseCm); });
		const bool bUsed = !bClose && InCamp(Piece);
		Dirt.Latrines += bUsed;
		Piece->SetSign(bUsed ? FString::Printf(TEXT("enough for %d people"), QRFever::PerLatrine) :
			bClose ? FString(TEXT("nobody uses it, too close to a bed, a table or a fire")) : FString(TEXT("nobody uses it, too far from the camp")));
	}
	for (TActorIterator<AQRWashStand> It(World); It; ++It) Dirt.WashStands += InCamp(*It);
	for (TActorIterator<AQRWildlifeBase> It(World); It; ++It) Dirt.Carcasses += It->IsDead() && !It->IsHidden() && InCamp(*It);
	Dirt.Rotten = QRCampCount::SpoiledFood(World);
	for (const AQRNPCColonist* Person : People)
	{
		Dirt.bMedic |= Person->ColonistRole == EQRNPCRole::Medic && Person->CanWorkJob();
		Dirt.Crammed += !Person->Career.Bunk.IsValid() || Person->Career.HomeGrade == uint8(QRHome::Grade::Rough);
	}
	for (AQRCampPiece* Table : Things(EQRCampThing::Table)) Table->SetSign(FString::Printf(TEXT("%d seats"), QRHome::SeatsPerTable));
	NameTheDead();
}

// ── Hour by hour ─────────────────────────────────────────────────────

void UQRCampLife::HealthHours(double Hours)
{
	UWorld* World = GetWorld();
	const AQRGameMode* GM = Mode();
	SurveyHealth();
	SickHours += Hours;
	const double Clock = World->GetTimeSeconds();
	if (Clock < NextSickLook && SickHours < 0.5) return;
	NextSickLook = Clock + QRFeverWork::LookSeconds;
	const double Step = FMath::Min(SickHours, 12.0);
	SickHours = 0.0;
	const double Now = GM->GetTotalGameHours();
	const TArray<AQRNPCColonist*> People = Crew();

	TendSickbeds(People, Step);

	int32 Ill = 0;
	FString Name;
	for (AQRNPCColonist* Sick : People)
	{
		if (!QRFeverWork::Hot(Sick->Survival)) continue;
		++Ill;
		if (Name.IsEmpty() || Sick->Career.FeverSafeHour <= 0.0) Name = Sick->DisplayName.ToString();
		// Also those who had it when the save was made.
		Sick->Career.FeverSafeHour = FMath::Max(Sick->Career.FeverSafeHour, Now + QRFever::SafeHours);
		if (GM->bCreativeMode || Sick->IsOnTrip() || Sick->IsHidden()) continue;
		// A cough carries: animals hear it, and a raider finds them by it.
		if (FMath::FRand() < 0.1f) AQRWildlifeAIController::ReportDisturbance(World, Sick, Sick->GetActorLocation(), QRFeverWork::CoughCm, false);
		if (InSickbed(*Sick)) continue;
		const FVector At = Sick->GetActorLocation();
		const double Chance = QRFever::PerHour(QRFeverWork::Roof(World, At, Sick), Dirt.WashStands > 0) * Step;
		for (AQRNPCColonist* Other : People)
		{
			if (Other == Sick || !Other->Survival || Now < Other->Career.FeverSafeHour || Other->IsHidden()
				|| FVector::DistSquared(At, Other->GetActorLocation()) > FMath::Square(QRFever::NearCm)) continue;
			if (FMath::FRand() >= Chance * QRPeople::Of(*Other).Ill || QRFeverWork::Apart(World, *Sick, *Other)) continue;
			QRFeverWork::Infect(*Other->Survival);
			Other->Career.FeverSafeHour = Now + QRFeverWork::Safe();
		}
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			const APlayerController* PC = It->Get();
			AActor* Player = PC ? PC->GetPawn() : nullptr;
			UQRSurvivalComponent* Body = Player ? Player->FindComponentByClass<UQRSurvivalComponent>() : nullptr;
			if (!Body || Body->bIsDead || Now < PlayerSafe.FindRef(Player) || FVector::DistSquared(At, Player->GetActorLocation()) > FMath::Square(QRFever::NearCm)
				|| FMath::FRand() >= Chance || QRFeverWork::Apart(World, *Sick, *Player)) continue;
			QRFeverWork::Infect(*Body);
			PlayerSafe.Add(Player, Now + QRFeverWork::Safe());
		}
	}
	if (FeverNow < 0) FeverNow = Ill;      // straight after loading: they know
	if (Ill > 0 && FeverNow == 0)
		Tell(FString::Printf(TEXT("%s has camp fever. A Sickbed stops it spreading, a Latrine and a Wash Stand keep it away."), *Name));
	else if (Ill > FeverNow && Ill >= 3 && Now > FeverTold + 24.0)
	{
		FeverTold = Now;
		Tell(FString::Printf(TEXT("Camp fever is going round: %d of %d people are down with it."), Ill, People.Num()));
	}
	FeverNow = Ill;
}

void UQRCampLife::HealthDay(int32 Days)
{
	const AQRGameMode* GM = Mode();
	const double Now = GM->GetTotalGameHours();
	if (FeverQuiet <= 0.0) FeverQuiet = Now + QRFever::QuietHours;      // the first days in a camp, and in an older save
	if (GM->bCreativeMode || FeverNow > 0 || Now < FeverQuiet) return;
	NextHealthSurvey = 0.0;
	SurveyHealth();
	if (FMath::FRand() >= QRFever::PerDay(Dirt) * FMath::Min(Days, 2)) return;
	TArray<AQRNPCColonist*> Open;
	for (AQRNPCColonist* Person : Crew())
		if (Person->Survival && Now >= Person->Career.FeverSafeHour && !Person->IsOnTrip()) Open.Add(Person);
	if (Open.IsEmpty()) return;
	// Two are looked at, and the one who catches things more easily has it.
	const auto Any = [&Open]() { return Open[FMath::RandRange(0, Open.Num() - 1)]; };
	AQRNPCColonist* One = Any();
	AQRNPCColonist* Two = Any();
	AQRNPCColonist* First = QRPeople::Of(*Two).Ill > QRPeople::Of(*One).Ill ? Two : One;
	QRFeverWork::Infect(*First->Survival);
	First->Career.FeverSafeHour = Now + QRFeverWork::Safe();
	FeverQuiet = Now + QRFever::QuietHours;
	UE_LOG(LogTemp, Log, TEXT("[QR Health] camp fever starts with %s: %d heads, %d latrines, %d spoiled, %d carcasses, %d crammed"),
		*First->DisplayName.ToString(), Dirt.Heads, Dirt.Latrines, Dirt.Rotten, Dirt.Carcasses, Dirt.Crammed);
}

// ── Sickbeds ─────────────────────────────────────────────────────────

void UQRCampLife::TendSickbeds(const TArray<AQRNPCColonist*>& People, double Hours)
{
	const auto Needs = [](const AQRNPCColonist& Who, float Below)
	{
		return Who.Survival && !Who.IsColonistDead() && (Who.Survival->IsIll() || Who.Survival->GetHealthPercent() < Below);
	};
	const auto Beds = Things(EQRCampThing::Sickbed);
	TSet<const AQRNPCColonist*> Lying;
	for (AQRCampPiece* Bed : Beds)
	{
		AQRNPCColonist* Who = Bed->Patient.Get();
		// They stay until they are well, not only until they can stand.
		if (Who && (!People.Contains(Who) || !Needs(*Who, 0.7f)))
		{
			Who->WorkReport.Reset();
			Bed->Patient = Who = nullptr;
		}
		if (!Who) continue;
		Lying.Add(Who);
		const bool bThere = InSickbed(*Who);
		Who->WorkReport = bThere ? TEXT("In the sickbed") : TEXT("On the way to the sickbed");
		if (!bThere) continue;
		for (FQRInjury& Wound : Who->Survival->ActiveInjuries)
			if (Wound.RemainingHours > 0.0f && (Wound.Type == EQRInjuryType::Fever || Wound.Type == EQRInjuryType::Illness ||
				Wound.Type == EQRInjuryType::FoodSickness || Wound.Type == EQRInjuryType::Parasites))
				Wound.RemainingHours = FMath::Max(0.01f, Wound.RemainingHours - float(Hours * QRFever::BedHastens));
	}
	for (AQRCampPiece* Bed : Beds)
	{
		if (!Bed->Patient.IsValid())
		{
			AQRNPCColonist* Worst = nullptr;
			float Most = 0.0f;
			for (AQRNPCColonist* Person : People)
			{
				if (Lying.Contains(Person) || !Needs(*Person, QRFever::BedBelow) || Person->IsOnTrip() || Person->IsHunting() || !Person->Brain
					|| Person->Brain->IsFollowing() || Person->Brain->IsHolding()
					|| FVector::DistSquared2D(Person->Brain->HomePosition, Bed->GetActorLocation()) > FMath::Square(QRFever::CampCm * 2.0)) continue;
				const float Need = (QRFeverWork::Hot(Person->Survival) ? 2.0f : 0.0f) + 1.0f - Person->Survival->GetHealthPercent() + 0.01f;
				if (Need > Most) { Most = Need; Worst = Person; }
			}
			Bed->Patient = Worst;
			if (Worst) Lying.Add(Worst);
		}
		const AQRNPCColonist* Who = Bed->Patient.Get();
		Bed->SetSign(!Who ? FString(TEXT("free")) : Who->DisplayName.ToString() + (QRFeverWork::Hot(Who->Survival) ? TEXT(", camp fever") : TEXT("")));
	}
}

const AQRCampPiece* UQRCampLife::SickbedOf(const AQRNPCColonist& Who) const
{
	for (const TWeakObjectPtr<AQRCampPiece>& One : Known)
		if (const AQRCampPiece* Piece = One.Get(); Piece && Piece->GetKind() == EQRCampThing::Sickbed && Piece->Patient.Get() == &Who) return Piece;
	return nullptr;
}

bool UQRCampLife::InSickbed(const AQRNPCColonist& Who) const
{
	const AQRCampPiece* Bed = SickbedOf(Who);
	return Bed && QRFeverWork::Lies(Who) && FVector::DistSquared2D(Who.GetActorLocation(), Bed->GetActorLocation()) < FMath::Square(260.0);
}

bool UQRCampLife::LiesDown(const AQRNPCColonist& Who, FVector& Out) const
{
	const AQRCampPiece* Bed = SickbedOf(Who);
	if (!Bed) return false;
	Out = Bed->StandAt(Who.GetActorLocation());
	// Not out in a storm.
	return !QRStormShelter::IsOn(&Who) || QRStormShelter::Roofed(GetWorld(), Bed->GetActorLocation() + FVector(0, 0, 110), Bed);
}

// ── What the screen says ─────────────────────────────────────────────

FQRCampLine UQRCampLife::HealthLine() const
{
	FQRCampLine Out;
	Out.Head = TEXT("HEALTH");
	int32 Hot = 0, Other = 0, Lying = 0;
	for (const AQRNPCColonist* Person : Crew())
	{
		const bool bHot = QRFeverWork::Hot(Person->Survival);
		Hot += bHot;
		Other += !bHot && Person->Survival && Person->Survival->IsIll();
		Lying += SickbedOf(*Person) != nullptr;
	}
	TArray<FString> Parts;
	if (Hot > 0) Parts.Add(FString::Printf(TEXT("%d with camp fever"), Hot));
	if (Other > 0) Parts.Add(FString::Printf(TEXT("%d ill"), Other));
	if (Hot + Other == 0) Parts.Add(TEXT("Nobody is ill"));
	if (Lying > 0) Parts.Add(FString::Printf(TEXT("%d in a sickbed"), Lying));
	else if (Hot + Other > 0 && Things(EQRCampThing::Sickbed).IsEmpty()) Parts.Add(TEXT("no sickbed"));
	const int32 Risk = QRFever::Risk(QRFever::PerDay(Dirt));
	FString Line = TEXT("Risk of camp fever: ") + QRPeople::Wide(QRFever::RiskWord(Risk));
	if (Risk > 0)
	{
		TArray<FString> Why;
		if (QRFever::Unserved(Dirt) > 0.0) Why.Add(Dirt.Latrines > 0 ? FString::Printf(TEXT("%d latrine(s) for %d people"), Dirt.Latrines, Dirt.Heads) : FString(TEXT("no latrine")));
		if (Dirt.Rotten > 0) Why.Add(TEXT("spoiled food in the stores"));
		if (Dirt.Carcasses > 0) Why.Add(TEXT("carcasses in the camp"));
		if (Dirt.Crammed > 0) Why.Add(TEXT("rough homes"));
		if (Dirt.WashStands == 0) Why.Add(TEXT("no wash stand"));
		if (!Why.IsEmpty()) Line += TEXT(" (") + FString::Join(Why, TEXT(", ")) + TEXT(")");
	}
	Parts.Add(Line);
	Out.Text = FString::Join(Parts, TEXT("    /    "));
	Out.bWorry = Hot > 0 || Risk >= 3;
	return Out;
}
