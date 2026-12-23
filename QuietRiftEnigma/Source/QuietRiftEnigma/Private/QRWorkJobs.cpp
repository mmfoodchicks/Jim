// The two jobs done at a bench: the cook and the researcher. The bench a
// person runs (Station) is handed out by AQRNPCColonist::AdvanceTeams.
// Fires, generators and worn tools are the engineer's round: QRHaulerComponent.
#include "QRNPCColonist.h"
#include "QRCampCount.h"
#include "QRCampFood.h"
#include "QRCampLife.h"
#include "QRColonyActorIndex.h"
#include "QRColonyBoardComponent.h"
#include "QRCraftingBench.h"
#include "QRCraftingComponent.h"
#include "QRDepotActor.h"
#include "QRFoodLore.h"
#include "QRFuelRules.h"
#include "QRGameMode.h"
#include "QRInventoryComponent.h"
#include "QRItemCatalog.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMicroResearchRules.h"
#include "QRNPCBrainComponent.h"
#include "QRResearchComponent.h"
#include "QRTechNode.h"
#include "QRWorkdayRules.h"
#include "Engine/World.h"

namespace QRBenchJobs
{
	constexpr float StoreRangeCm=8000.f;    // as UQRHaulerComponent::SearchRadiusCm
	static int32 RationsIn(const UQRItemDefinition* Def)
	{
		return Def && Def->Category==EQRItemCategory::Food ?
			QRWorkday::Rations(Def->FoodStats.CaloriesRaw,Def->FoodStats.CaloriesCooked) : 0;
	}
	static bool StationNear(const AQRNPCColonist& Person,double RangeCm)
	{
		for (AActor* Table : UQRColonyActorIndex::Benches(&Person))
		{
			const auto* Bench=Cast<AQRCraftingBench>(Table);
			if (Bench && Bench->CrewRole()==Person.ColonistRole && Person.Brain &&
				FVector::DistSquared(Bench->GetActorLocation(),Person.Brain->HomePosition)<RangeCm*RangeCm) return true;
		}
		return false;
	}
	// People found out that even one cooked piece of this makes ill.
	static bool KnownToHarm(const AQRNPCColonist& Person,FName Raw)
	{
		if (const auto* Board=UQRColonyBoardComponent::Get(&Person))
			for (const FQRFoodNote& Note : Board->Foods)
				if (Note.Food==Raw) return Note.CookedHarm>0;
		return false;
	}
	static void TakeUpWork(AQRCraftingBench& Bench,UQRResearchComponent& Research,bool bProjects)
	{
		struct FOption { FName Id; float Points; };
		TArray<FOption> List;
		if (bProjects)
		{
			for (const FQRTechNodeRuntime& Each : Research.TechNodeStates)
				if (const UQRTechNode* Node=Each.State==EQRTechNodeState::ResearchPending ? Research.GetNodeDefinition(Each.TechNodeId) : nullptr;
					Node && Research.CanTakePoints(Each.TechNodeId) && Research.GetMissingReferences(Each.TechNodeId).IsEmpty())
					List.Add({Each.TechNodeId,Node->ResearchPointsRequired-Each.AccumulatedResearchPoints});
		}
		else
			for (const QRMicro::Def& Study : QRMicro::Table)
				if (const FName Id(ANSI_TO_TCHAR(Study.Id)); Study.Live && Research.GetMicroResearchStacks(Id)<Study.MaxLevels &&
					(Research.IsMicroPaid(Id) || Research.IsStudyOffered(Id)))
					List.Add({Id,Study.Points-Research.GetMicroPoints(Id)});
		List.Sort([](const FOption& A,const FOption& B) { return A.Points!=B.Points ? A.Points<B.Points : A.Id.LexicalLess(B.Id); });
		FText Why;
		for (const FOption& Each : List)
			if (bProjects ? Bench.StartProjectFor(Each.Id,nullptr,Why) : Bench.StartStudyFor(Each.Id,nullptr,Why)) return;
	}
	// The fire burns, or something in reach would light it.
	static bool CanBurn(const UQRCraftingComponent& Craft,UQRInventoryComponent* Pack)
	{
		if (Craft.IsLit()) return true;
		for (const char* Id : QRFuel::AutoOpen)
			if (Craft.GetAvailableCountFor(FName(ANSI_TO_TCHAR(Id)),Pack)>0) return true;
		return false;
	}
}

void AQRNPCColonist::TickCookJob()
{
	using namespace QRBenchJobs;
	auto* Bench=Station.Get();
	auto* Craft=Bench ? Bench->Crafting.Get() : nullptr;
	auto* Pack=FindComponentByClass<UQRInventoryComponent>();
	const auto* GM=GetWorld()->GetAuthGameMode<AQRGameMode>();
	if (!Craft || !Pack || !GM)
	{
		const bool bAny=StationNear(*this,MaxClaimRangeCm);
		WorkBlocker=bAny ? FName() : FName(TEXT("Station"));
		WorkReport=bAny ? FString(TEXT("Waiting for a free fire")) : Guidance(WorkBlocker);
		return;
	}
	WorkBlocker=NAME_None;
	if (Craft->IsCrafting())
	{
		const FQRRecipeTableRow* Row=Craft->GetRecipe(Craft->CurrentRecipeId);
		bAtTask=true;
		WorkReport=TEXT("At the fire    /    ")+(Row ? FQRItemCatalog::DisplayNameOf(Row->OutputItemId).ToString() : FString(TEXT("Cooking")));
		return;
	}
	// Some dishes are cooked one after the other, then they all go to the
	// stores at once (UQRHaulerComponent).
	int32 Ready=0, Dishes=0;
	for (const auto& Item : Pack->Items)
	{
		if (!Item || !Item->IsValid()) continue;
		Ready+=Item->Quantity;
		Dishes+=RationsIn(Item->Definition)*Item->Quantity;
	}
	// Nobody has to be asked to put the kettle on: raw water in the casks first.
	if (auto* Life=UQRCampLife::Get(this); Life && Ready==0 && Life->BoilWater(*this,*Craft)) { bAtTask=true; return; }
	const auto Bring=[this,Ready]()
	{
		if (Ready>0) WorkReport=TEXT("Bringing the meals to the stores");
		return Ready>0;
	};
	if (Ready>=QRWorkday::DishesAtOnce) { Bring(); return; }
	if (!CanBurn(*Craft,Pack) || !Craft->RecipeQueue.IsEmpty())
	{
		if (Bring()) return;
		// A cold fire, or somebody's order that waits for its ingredients. The
		// cook's own order is given up: something was taken away under it.
		const bool bBurns=CanBurn(*Craft,Pack);
		const FQRRecipeTableRow* First=bBurns ? Craft->GetRecipe(Craft->RecipeQueue[0]) : nullptr;
		if (First && Craft->RecipeQueue.Num()==1 && Career.DeliveryCredit==EQRNPCRole::Cook &&
			First->OutputItemId==Career.DeliveryProduct)
		{
			Craft->ClearQueue();
			Career.DeliveryCredit=EQRNPCRole::Unassigned;
			Career.DeliveryProduct=NAME_None;
		}
		WorkBlocker=bBurns ? FName(TEXT("Inputs")) : FName(TEXT("Fire"));
		WorkReport=Guidance(WorkBlocker);
		return;
	}

	// Meals may lie in any store of the camp, wherever they were carried. What
	// can be cooked comes from the stores this fire is served from.
	const auto IsFood=[](const UQRItemInstance* Item)
	{
		return Item && Item->IsValid() && Item->Definition->Category==EQRItemCategory::Food && QRCampFood::Usable(Item->SpoilProgress);
	};
	for (const AQRDepotActor* Depot : AQRDepotActor::Within(this,Brain->HomePosition,StoreRangeCm))
	{
		if (!Depot->TakesDeliveries()) continue;
		for (const auto& Item : Depot->Storage->Items)
			if (const int32 Worth=IsFood(Item) ? RationsIn(Item->Definition) : 0; Worth>=2) Dishes+=Worth*Item->Quantity;
	}
	TArray<UQRInventoryComponent*> Stores;
	AQRDepotActor::StoragesServing(GetWorld(),Bench->GetActorLocation(),Stores);
	TMap<FName,float> Turning;      // the ripest stack of each food
	for (const UQRInventoryComponent* Store : Stores)
		for (const auto& Item : Store->Items)
			if (IsFood(Item))
			{
				float& Ripest=Turning.FindOrAdd(Item->Definition->ItemId);
				Ripest=FMath::Max(Ripest,Item->SpoilProgress);
			}
	const int32 Wish=QRCampCount::Wish(this,QRStock::Good::Meals);
	const int32 Target=QRStock::Want(Wish,QRWorkday::MealTarget(CampHeads(this),GM->FoodRationPerColonistPerDay));
	if (Dishes>=Target)
	{
		if (!Bring()) WorkReport=Wish==0 ? FString(TEXT("No meals wanted, says the stock list")) :
			FString::Printf(TEXT("%s meals in store    /    %d rations"),Wish<0 ? TEXT("Two days of") : TEXT("Enough"),Dishes);
		return;
	}

	FName Best;
	float BestScore=0.f;
	for (const FName Id : Craft->GetAllRecipeIds())
	{
		const FQRRecipeTableRow* Row=Craft->IsRecipeForThisStation(Id) ? Craft->GetRecipe(Id) : nullptr;
		if (!Row || Row->bNPCOnly) continue;
		const int32 Out=RationsIn(UQRItemDefinition::FindById(Row->OutputItemId))*Row->OutputQty;
		if (Out<2) continue;        // medicine, or no meal
		int32 In=0, Times=1;
		float Ripest=0.f;
		for (const FQRRecipeIngredient& Part : Row->GetIngredients())
		{
			if (Part.Quantity<1 || Times<1) continue;
			Times=KnownToHarm(*this,Part.ItemId) ? 0 :
				FMath::Min(Times,Craft->GetAvailableCountFor(Part.ItemId,Pack)/Part.Quantity);
			In+=Part.bIsReusable ? 0 : RationsIn(UQRItemDefinition::FindById(Part.ItemId))*Part.Quantity;
			Ripest=FMath::Max(Ripest,Turning.FindRef(Part.ItemId));
		}
		if (Times<1) continue;
		const float Score=QRWorkday::CookScore(In,Out,Ripest,Row->CraftTimeSeconds,TeamFocus);
		FText Why;
		if (Score<=BestScore || !Craft->IsRecipeAvailable(Id,Why)) continue;
		BestScore=Score;
		Best=Id;
	}
	if (Best.IsNone())
	{
		if (Bring()) return;
		WorkBlocker=TEXT("Food");
		WorkReport=Guidance(WorkBlocker);
		return;
	}
	// One at a time: a dish that waits its turn can lose its ingredients, or
	// be done when nobody stands here to take it.
	FText Why;
	if (!Craft->QueueRecipeFor(Best,Pack,Why)) { WorkReport=Why.ToString(); return; }
	bAtTask=true;
	const FName Dish=Craft->GetRecipe(Best)->OutputItemId;
	// The dishes land in the cook's pack; bringing them to the stores is what
	// earns the trade experience (UQRHaulerComponent::Unload).
	Career.DeliveryCredit=EQRNPCRole::Cook;
	Career.DeliveryProduct=Dish;
	WorkReport=TEXT("At the fire    /    ")+FQRItemCatalog::DisplayNameOf(Dish).ToString();
}

void AQRNPCColonist::TickResearcherJob()
{
	auto* Bench=Station.Get();
	auto* Research=Bench && Bench->IsResearchBench() ? Bench->GetResearch() : nullptr;
	if (!Research)
	{
		const bool bAny=QRBenchJobs::StationNear(*this,MaxClaimRangeCm);
		WorkBlocker=bAny ? FName() : FName(TEXT("Station"));
		WorkReport=bAny ? FString(TEXT("Waiting for a free Research Bench")) : Guidance(WorkBlocker);
		return;
	}
	// A head who was told what matters picks the next work: projects or colony
	// studies, the shortest that can be paid. Balanced: the player decides.
	if (Bench->ResearchProjectId.IsNone() && TeamFocus) QRBenchJobs::TakeUpWork(*Bench,*Research,TeamFocus==1);
	const FName Project=Bench->ResearchProjectId;
	WorkBlocker=NAME_None;
	if (Project.IsNone())
	{
		WorkBlocker=TEXT("Project");
		WorkReport=Guidance(WorkBlocker);
		return;
	}
	FString Title;
	float Done=0.f, Goal=0.f;
	if (UQRResearchComponent::IsMicroResearch(Project))
	{
		const QRMicro::Def* Study=QRMicro::Find(std::string_view(TCHAR_TO_UTF8(*Project.ToString())));
		if (!Study) return;
		Title=UTF8_TO_TCHAR(Study->Name);
		Done=Research->GetMicroPoints(Project);
		Goal=Study->Points;
	}
	else
	{
		const auto* Node=Research->GetNodeDefinition(Project);
		const auto* Now=Research->FindNodeRuntime(Project);
		if (!Node || !Now) return;
		Title=Node->DisplayName.IsEmpty() ? FQRItemCatalog::PrettyName(Project) : Node->DisplayName.ToString();
		Done=Now->AccumulatedResearchPoints;
		Goal=Node->ResearchPointsRequired;
		// Reference parts in the stores are read without being told to.
		if (!Research->GetMissingReferences(Project).IsEmpty())
		{
			if (const int32 Learned=Bench->StudyPartsFor(nullptr))
			{
				bAtTask=true;
				CreditTask(EQRNPCRole::Researcher,TEXT("Parts"));
				WorkReport=FString::Printf(TEXT("Read %d reference part(s) from the stores"),Learned);
				return;
			}
			if (Done>=Goal)
			{
				WorkBlocker=TEXT("Parts");
				WorkReport=Guidance(WorkBlocker);
				return;
			}
		}
	}
	if (Done>=Goal) { WorkReport=Title+TEXT("    /    Points complete, something else is missing"); return; }
	bAtTask=true;
	LabDone+=Bench->LabRate*GetActorTickInterval();
	if (LabDone>=QRWorkday::PointsPerCredit)
	{
		LabDone-=QRWorkday::PointsPerCredit;
		CreditTask(EQRNPCRole::Researcher,TEXT("Research"));
	}
	WorkReport=FString::Printf(TEXT("%s    /    %d%%"),*Title,FMath::Clamp(FMath::FloorToInt(100.f*Done/FMath::Max(Goal,1.f)),0,99));
}
