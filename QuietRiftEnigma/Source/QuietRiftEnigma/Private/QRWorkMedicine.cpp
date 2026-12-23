// The medic's work: who is seen to first, the medicine fetched from the stores,
// and care by hand when there is none. Which medicine fits what, and the hours,
// are in QRMedicRules.h. Also the dressing scouts and hunters take along.
#include "QRNPCColonist.h"
#include "QRPeople.h"
#include "QRCampLife.h"
#include "QRMissionDirector.h"
#include "QRCharacter.h"
#include "QRColonyActorIndex.h"
#include "QRDepotActor.h"
#include "QRInventoryComponent.h"
#include "QRItemCatalog.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMedicRules.h"
#include "QRNPCBrainComponent.h"
#include "QRRaidPartyAI.h"
#include "QRResearchComponent.h"
#include "QRSurvivalComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

static_assert(int32(EQRInjuryType::Bleeding)==int32(QRMedic::Ill::Bleeding) && int32(EQRInjuryType::Infection)==int32(QRMedic::Ill::Infection) &&
	int32(EQRInjuryType::Toxin)==int32(QRMedic::Ill::Toxin) && int32(EQRInjuryType::Frostbite)==int32(QRMedic::Ill::Frostbite) &&
	int32(EQRInjuryType::Marked)==int32(QRMedic::Ill::Marked) && int32(EQRInjuryType::FoodSickness)==int32(QRMedic::Ill::FoodSickness) &&
	int32(EQRInjuryType::Fever)==int32(QRMedic::Ill::Fever),
	"QRMedicRules.h numbers the injuries as EQRInjuryType does");

namespace QRMedicWork
{
	constexpr double ReachCm=250., StoreReachCm=300.;
	constexpr double StoreRangeCm=8000.;    // as UQRHaulerComponent::SearchRadiusCm
	constexpr float SecondsPerHour=50.f;

	// The nearest store of the camp that holds one.
	static AQRDepotActor* StoreWith(const AQRNPCColonist& Person,FName Id)
	{
		AQRDepotActor* Best=nullptr;
		if (Person.Brain && !Id.IsNone())
			for (AQRDepotActor* Depot : UQRColonyActorIndex::Depots(&Person))
				if (Depot && Depot->Storage && Depot->Storage->CountItem(Id)>0 &&
					FVector::DistSquared(Depot->GetActorLocation(),Person.Brain->HomePosition)<StoreRangeCm*StoreRangeCm &&
					(!Best || Person.GetDistanceTo(Depot)<Person.GetDistanceTo(Best))) Best=Depot;
		return Best;
	}

	// What to see to now: a bleeding wound first, then what a medicine in the
	// stores fits, then whatever is left. -1 = no wound and no illness.
	static int32 NextWound(const AQRNPCColonist& Person,const UQRSurvivalComponent& Body,FName& OutDose)
	{
		int32 Chosen=INDEX_NONE;
		OutDose=NAME_None;
		for (int32 I=0; I<Body.ActiveInjuries.Num(); ++I)
		{
			const FQRInjury& Wound=Body.ActiveInjuries[I];
			const QRMedic::FTreat Fits=QRMedic::For(QRMedic::Ill(Wound.Type),Wound.Severity>=EQRInjurySeverity::Severe);
			FName Dose;
			for (const char* Each : {Fits.Best,Fits.Second})
				if (Dose.IsNone() && Each && StoreWith(Person,FName(ANSI_TO_TCHAR(Each)))) Dose=FName(ANSI_TO_TCHAR(Each));
			const bool bBleeds=Wound.Type==EQRInjuryType::Bleeding;
			if (Chosen!=INDEX_NONE && !bBleeds && (Dose.IsNone() || !OutDose.IsNone())) continue;
			Chosen=I;
			OutDose=Dose;
			if (bBleeds) break;
		}
		return Chosen;
	}
}

void AQRNPCColonist::TickMedicJob()
{
	using namespace QRMedicWork;
	UWorld* World=GetWorld();
	if (!World || !Brain) return;
	const FVector Here=GetActorLocation();
	UQRSurvivalComponent* Worst=nullptr;
	AActor* Patient=nullptr;
	float Most=0.f;
	const auto* Life=UQRCampLife::Get(this);
	// Those who belong here: the crew, and the players.
	TArray<AActor*> Ours;
	for (AQRNPCColonist* One : UQRColonyActorIndex::Colonists(this))
		if (One->bRecruited && !One->IsColonistDead()) Ours.Add(One);
	for (FConstPlayerControllerIterator It=World->GetPlayerControllerIterator(); It; ++It)
		if (const APlayerController* PC=It->Get(); PC && PC->GetPawn()) Ours.Add(PC->GetPawn());
	for (AActor* Each : Ours)
	{
		if (Each==this || Each->IsHidden() ||      // hidden: away scouting
			FVector::DistSquared(Here,Each->GetActorLocation())>double(MaxClaimRangeCm)*MaxClaimRangeCm) continue;
		auto* Body=Each->FindComponentByClass<UQRSurvivalComponent>();
		// Never the dead, and never raiders.
		if (!Body || Body->bIsDead || Each->FindComponentByClass<UQRRaidPartyAI>()) continue;
		const float Share=Body->GetHealthPercent();
		const bool bIllOrHurt=!Body->ActiveInjuries.IsEmpty();
		if (Share>=.999f && !bIllOrHurt) continue;
		// Whoever is being seen to is not left half treated for a small difference.
		const float Now=QRMedic::Urgency(Share,Body->HasInjury(EQRInjuryType::Bleeding),bIllOrHurt)+(Each==CarePatient.Get() ? .15f : 0.f)+
			(Life && Cast<AQRNPCColonist>(Each) && Life->SickbedOf(*CastChecked<AQRNPCColonist>(Each)) ? QRFever::BedFirst : 0.f);
		if (Now<=Most) continue;
		Most=Now;
		Worst=Body;
		Patient=Each;
	}
	if (CarePatient.Get()!=Patient)
	{
		CarePatient=Patient;
		CareHours=0.f;
		CareKind=0;
		CareDose=NAME_None;
		bCareDressed=bCareEased=false;
	}
	WorkBlocker=NAME_None;
	if (!Worst)
	{
		// Nobody left: back to the home post, not to the last patient's place.
		Brain->AssignedWorkPost=Brain->HomePosition;
		WorkReport=TEXT("Nobody is hurt or ill");
		return;
	}
	bAtTask=true;
	const auto* Villager=Cast<AQRNPCActor>(Patient);
	const FString Name=Villager ? Villager->DisplayName.ToString() : FString(TEXT("a wounded person"));

	FName Dose;
	const int32 Index=NextWound(*this,*Worst,Dose);
	const EQRInjuryType Kind=Index!=INDEX_NONE ? Worst->ActiveInjuries[Index].Type : EQRInjuryType::None;
	const bool bSevere=Index!=INDEX_NONE && Worst->ActiveInjuries[Index].Severity>=EQRInjurySeverity::Severe;
	const QRMedic::FTreat Fits=QRMedic::For(QRMedic::Ill(Kind),bSevere);
	if (Kind==EQRInjuryType::None && !bCareEased)
		if (const char* Easing=QRMedic::ForHealth(Worst->GetHealthPercent()); Easing && StoreWith(*this,FName(ANSI_TO_TCHAR(Easing))))
			Dose=FName(ANSI_TO_TCHAR(Easing));
	if (CareKind!=uint8(Kind)) { CareKind=uint8(Kind); CareHours=0.f; }

	// First to the store that has it, then to the patient. It is taken out of the
	// store at the bedside, so nothing is lost when the walk ends otherwise.
	if (!Dose.IsNone() && CareDose!=Dose)
	{
		const AQRDepotActor* Store=StoreWith(*this,Dose);
		Brain->AssignedWorkPost=Store->GetActorLocation();
		Brain->CurrentTarget=Brain->AssignedWorkPost;
		WorkReport=FString::Printf(TEXT("Fetching %s for %s"),*FQRItemCatalog::DisplayNameOf(Dose).ToString(),*Name);
		if (FVector::Dist2D(Here,Store->GetActorLocation())>StoreReachCm) return;
		CareDose=Dose;
	}
	Brain->AssignedWorkPost=Patient->GetActorLocation();
	WorkReport=TEXT("Tending ")+Name;
	if (FVector::Dist2D(Here,Patient->GetActorLocation())>ReachCm) return;

	const float Potency=UQRResearchComponent::ColonyBonus(this,FName(TEXT("MedicineEffectivenessBonus")))*QRPeople::Of(*this).Heal;
	AQRDepotActor* Shelf=Dose.IsNone() ? nullptr : StoreWith(*this,Dose);
	if (Shelf && Shelf->Storage->TryRemoveItem(Dose,1))
	{
		if (Kind==EQRInjuryType::None)
		{
			Worst->ApplyHealing(QRMedic::HealthFrom(std::string_view(TCHAR_TO_ANSI(*Dose.ToString().ToUpper())))*Potency);
			bCareEased=true;
		}
		else if (QRMedic::IsIllness(QRMedic::Ill(Kind))) Worst->TakeMedicine(Dose,Fits.Heal*Potency);
		else Worst->TreatInjury(Kind,Fits.Heal*Potency);
		CareDose=NAME_None;
		CareHours=0.f;
		bCareDressed=true;
		const FString What=FQRItemCatalog::DisplayNameOf(Dose).ToString();
		WorkReport=FString::Printf(TEXT("Tending %s    /    %s used"),*Name,*What);
		if (auto* Player=Cast<AQRCharacter>(Patient))
			Player->NotifyHUD(FText::FromString(FString::Printf(TEXT("%s tends to you: %s."),*DisplayName.ToString(),*What)));
	}
	else if (Kind!=EQRInjuryType::None)
	{
		// Without anything that fits, only time and two hands.
		CareHours+=GetActorTickInterval()/SecondsPerHour*SkillRate*Potency;
		if (Fits.Best)
		{
			WorkBlocker=TEXT("Medicine");
			WorkReport=FString::Printf(TEXT("Tending %s by hand    /    no %s in the stores"),*Name,
				*FQRItemCatalog::DisplayNameOf(FName(ANSI_TO_TCHAR(Fits.Best))).ToString());
		}
		if (CareHours>=Fits.ByHand)
		{
			Worst->TreatInjury(Kind,.5f);
			CareHours=0.f;
		}
	}
	Worst->ApplyHealing(QRMedic::Mends(MedicHealPerTick,bCareDressed)*SkillRate*Potency);
	if (Worst->GetHealthPercent()>=.999f && Worst->ActiveInjuries.IsEmpty()) CreditTask(EQRNPCRole::Medic,TEXT("Patient"));
}

// One dressing for the way, when the stores have any. It lies in the pack and
// goes back to the stores with the rest when it was not needed.
void AQRNPCColonist::PackDressing()
{
	auto* Pack=FindComponentByClass<UQRInventoryComponent>();
	if (!HasAuthority() || !Pack) return;
	if (HasDressing()) { UQRMissionDirector::Note(this,"Dressings"); return; }
	for (const char* Each : QRMedic::Along)
	{
		const FName Id(ANSI_TO_TCHAR(Each));
		const AQRDepotActor* Store=QRMedicWork::StoreWith(*this,Id);
		if (!Store) continue;
		for (const auto& Item : Store->Storage->Items)
			if (Item && Item->IsValid() && Item->Definition->ItemId==Id)
			{
				if (Store->Storage->TransferStackTo(Pack,Item,1)>0) UQRMissionDirector::Note(this,"Dressings");
				return;
			}
	}
}

bool AQRNPCColonist::HasDressing() const
{
	const auto* Pack=FindComponentByClass<UQRInventoryComponent>();
	if (Pack)
		for (const char* Each : QRMedic::Along)
			if (Pack->CountItem(FName(ANSI_TO_TCHAR(Each)))>0) return true;
	return false;
}

bool AQRNPCColonist::UseDressing()
{
	auto* Pack=FindComponentByClass<UQRInventoryComponent>();
	if (HasAuthority() && Pack)
		for (int32 I=UE_ARRAY_COUNT(QRMedic::Along)-1; I>=0; --I)      // the plain one first
			if (Pack->TryRemoveItem(FName(ANSI_TO_TCHAR(QRMedic::Along[I])),1)) return true;
	return false;
}
