#include "QRFoodLore.h"
#include "QRCampFood.h"
#include "QRCharacter.h"
#include "QRColonyActorIndex.h"
#include "QRColonyBoardComponent.h"
#include "QRColonyStateComponent.h"
#include "QRCraftingBench.h"
#include "QRFieldStudy.h"
#include "QRFoodWords.h"
#include "QRGameMode.h"
#include "QRGameState.h"
#include "QRHarvestableBase.h"
#include "QRHotbarComponent.h"
#include "QRInventoryComponent.h"
#include "QRItemCatalog.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMissionDirector.h"
#include "QRNPCColonist.h"
#include "QRResearchComponent.h"
#include "QRSaveTypes.h"
#include "QRSurvivalComponent.h"
#include "QRWildlifeBase.h"
#include "QRWorldGenSubsystem.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

namespace QRFoodLoreImpl
{
	constexpr float  BenchReachCm = 500.0f;
	constexpr double WarnSeconds  = 6.0;
	constexpr double TellGapHours = 12.0;
	constexpr float  SkipHours    = 0.5f;   // more than this in a second: the clock was moved

	static FText Say(const std::string& Words) { return FText::FromString(UTF8_TO_TCHAR(Words.c_str())); }

	static std::string NameOf(FName Item) { return TCHAR_TO_UTF8(*FQRItemCatalog::DisplayNameOf(Item).ToString()); }

	// The raw food an item stands for (a crate of tubers is tubers), by the
	// table's own spelling. Its text is a literal, or Id itself.
	static FName Key(FName Item)
	{
		const QRFood::FSource* Row = QRFood::FindFood(TCHAR_TO_ANSI(*Item.ToString()));
		return Row ? FName(Row->Food.data()) : Item;
	}

	// Id keeps the text the row may point into.
	struct FRow
	{
		explicit FRow(FName Food) : Id(TCHAR_TO_ANSI(*Food.ToString())), Source(QRFood::SourceOr(Id)) {}
		FRow(const FRow&) = delete;
		const std::string Id;
		const QRFood::FSource Source;
	};

	static QRFood::FFacts Facts(const FQRFoodNote& Note)
	{
		QRFood::FFacts F;
		F.Known        = static_cast<QRFood::EKnown>(FMath::Min<int32>(Note.Known, 3));
		F.bCookedTried = Note.bCookedTried;
		F.Waiting      = static_cast<QRFood::EWait>(FMath::Min<int32>(Note.Waiting, 2));
		F.Sign         = static_cast<QRFood::ESign>(FMath::Min<int32>(Note.Sign, 2));
		F.Poison       = static_cast<QRFood::EPoison>(FMath::Min<int32>(Note.Poison, QRFood::Kinds));
		F.Raw          = static_cast<QRFood::EHarm>(FMath::Min<int32>(Note.RawHarm, 3));
		F.Cooked       = static_cast<QRFood::EHarm>(FMath::Min<int32>(Note.CookedHarm, 3));
		F.RawSafe      = Note.RawSafe;
		F.CookedSafe   = Note.CookedSafe;
		F.Worms        = static_cast<QRFood::EWorms>(FMath::Min<int32>(Note.Worms, 2));
		return F;
	}

	// What everybody can read about a raw food.
	static FQRFoodNote Read(const UObject* WorldContext, FName Food)
	{
		if (const UQRColonyBoardComponent* Board = UQRColonyBoardComponent::Get(WorldContext))
			for (const FQRFoodNote& Note : Board->Foods)
				if (Note.Food == Food) return Note;
		FQRFoodNote Blank;
		Blank.Food = Food;
		return Blank;
	}

	static bool IsFood(const UQRItemInstance* Item)
	{
		return Item && Item->Definition && Item->Definition->Category == EQRItemCategory::Food;
	}

	static QRFood::EOrigin OriginOf(const UQRItemInstance* Item)
	{
		return QRFood::OriginOf(TCHAR_TO_ANSI(*Item->Definition->ItemId.ToString()));
	}

	// An Earth crop in a dish fills a share of it and needs no finding out.
	static bool IsWild(FName Raw)
	{
		return QRFood::OriginOf(TCHAR_TO_ANSI(*Raw.ToString())) == QRFood::EOrigin::Alien;
	}

	static bool ByResearchBench(const AQRCharacter* Player)
	{
		if (!Player) return false;
		for (const AActor* Site : UQRColonyActorIndex::Benches(Player))
		{
			const AQRCraftingBench* Bench = Cast<AQRCraftingBench>(Site);
			if (Bench && Bench->IsResearchBench()
				&& FVector::DistSquared(Bench->GetActorLocation(), Player->GetActorLocation()) < FMath::Square(BenchReachCm)) return true;
		}
		return false;
	}

	static void FoodCommand(const TArray<FString>& Args, UWorld* World)
	{
		UQRFoodLore* Lore = World && World->GetAuthGameMode() ? World->GetSubsystem<UQRFoodLore>() : nullptr;
		if (Lore) Lore->LogWorld(Args.Num() > 0 && Args[0].Equals(TEXT("learn"), ESearchCase::IgnoreCase));
	}

	FAutoConsoleCommandWithWorldAndArgs FoodConsoleCommand(
		TEXT("qr.Food"),
		TEXT("qr.Food: log which foods are poisonous in this world (host only). qr.Food learn: people also know all of them, as if tested."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&FoodCommand));
}

UQRFoodLore* UQRFoodLore::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UQRFoodLore>() : nullptr;
}

bool UQRFoodLore::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UQRFoodLore::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.GetNetMode() == NM_Client) return;
	UQRSurvivalComponent::OnMealFelt().AddUObject(this, &UQRFoodLore::HandleFelt);
}

void UQRFoodLore::Deinitialize()
{
	UQRSurvivalComponent::OnMealFelt().RemoveAll(this);
	Super::Deinitialize();
}

// ── Screens ──────────────────────────────────────────────────────

FText UQRFoodLore::Describe(const UQRItemInstance* Item)
{
	using namespace QRFoodLoreImpl;
	if (!IsFood(Item)) return FText::GetEmpty();
	if (!QRCampFood::Usable(Item->SpoilProgress))
		return NSLOCTEXT("QR", "FoodGoneOff", "Gone off: it makes you ill for a day, and fire does not help.");

	const FName Id = Item->Definition->ItemId;
	switch (OriginOf(Item))
	{
	case QRFood::EOrigin::Sealed:
		return Item->IsSealed() ? NSLOCTEXT("QR", "FoodSealed", "Sealed: safe to eat.")
			: NSLOCTEXT("QR", "FoodLeaked", "The package has leaked: eat it soon.");
	case QRFood::EOrigin::EarthCrop:
		return NSLOCTEXT("QR", "FoodEarthCrop", "Earth crop: safe to eat raw or cooked.");
	case QRFood::EOrigin::Dish:
	case QRFood::EOrigin::Dried:
	{
		const bool bDried = OriginOf(Item) == QRFood::EOrigin::Dried;
		const TArray<FName>& Inputs = Item->GetIngredients();
		if (Inputs.IsEmpty())
			return bDried ? NSLOCTEXT("QR", "FoodDried", "Dried: it keeps for weeks. Safe to eat.") : NSLOCTEXT("QR", "FoodCooked", "Cooked: safe to eat.");
		std::string Names, Lines;
		for (int32 Index = 0; Index < Inputs.Num(); ++Index)
		{
			const std::string Name = NameOf(Inputs[Index]);
			Names += (Index == 0 ? "" : Index + 1 == Inputs.Num() ? " and " : ", ") + Name;
			if (!IsWild(Inputs[Index])) continue;
			QRFood::FFacts F = Facts(Read(Item, Inputs[Index]));
			// Several pieces shrink into one dried serving.
			if (F.Raw == QRFood::EHarm::None && F.RawSafe * FRow(Inputs[Index]).Source.Servings < 0.99f) F.Raw = QRFood::EHarm::Mild;
			const std::string Line = bDried ? QRFood::DriedCard(F, Name) : QRFood::DishCard(F, Name);
			if (!Line.empty()) Lines += " " + Line;
		}
		return Say((bDried ? "Dried from " : "Made from ") + Names + "." + (Lines.empty() ? std::string(" Safe to eat.") : Lines));
	}
	default: break;
	}

	const FRow Row(Id);
	QRFood::FFacts F = Facts(Read(Item, Key(Id)));
	// A crate holds more than one piece.
	const float Pieces = QRFood::ServingsIn(Row.Id) / FMath::Max(Row.Source.Servings, 0.01f);
	if (Pieces > 1.01f && F.RawSafe < 99)
	{
		F.RawSafe = FMath::FloorToInt32(static_cast<float>(F.RawSafe) / Pieces);
		if (F.RawSafe == 0 && F.Raw == QRFood::EHarm::None) F.Raw = QRFood::EHarm::Mild;
	}
	return Say(QRFood::RawCard(F, Row.Source));
}

FString UQRFoodLore::DescribeSpecies(const UObject* WorldContext, FName Species)
{
	using namespace QRFoodLoreImpl;
	const QRFood::FSource* Source = Species.IsNone() ? nullptr : QRFood::FindSpecies(TCHAR_TO_ANSI(*Species.ToString()));
	if (!Source) return FString();
	const FName Food(Source->Food.data());
	return FString::Printf(TEXT("%s: %s"), UTF8_TO_TCHAR(NameOf(Food).c_str()),
		UTF8_TO_TCHAR(QRFood::RawCard(Facts(Read(WorldContext, Food)), *Source).c_str()));
}

bool UQRFoodLore::CanTaste(const UQRItemInstance* Item)
{
	using namespace QRFoodLoreImpl;
	if (!IsFood(Item) || !QRCampFood::Usable(Item->SpoilProgress)) return false;
	const QRFood::EOrigin Origin = OriginOf(Item);
	if (Origin == QRFood::EOrigin::Alien)
	{
		const QRFood::FFacts F = Facts(Read(Item, Key(Item->Definition->ItemId)));
		return !QRFood::KnowsRaw(F) && F.Waiting != QRFood::EWait::Tasted;
	}
	if (Origin != QRFood::EOrigin::Dish && Origin != QRFood::EOrigin::Dried) return false;
	for (const FName& Input : Item->GetIngredients())
	{
		const QRFood::FFacts F = Facts(Read(Item, Input));
		const bool bKnown = Origin == QRFood::EOrigin::Dish ? QRFood::KnowsCooked(F) : QRFood::KnowsRaw(F);
		if (IsWild(Input) && !bKnown && F.Waiting != QRFood::EWait::Tasted) return true;
	}
	return false;
}

bool UQRFoodLore::CanTest(const AQRCharacter* Player, const UQRItemInstance* Item)
{
	using namespace QRFoodLoreImpl;
	if (!IsFood(Item) || !QRCampFood::Usable(Item->SpoilProgress) || OriginOf(Item) != QRFood::EOrigin::Alien) return false;
	const QRFood::FFacts F = Facts(Read(Item, Key(Item->Definition->ItemId)));
	return F.Known != QRFood::EKnown::Tested && F.Waiting != QRFood::EWait::Bench && ByResearchBench(Player);
}

// ── Orders ───────────────────────────────────────────────────────

void UQRFoodLore::Ask(AQRCharacter* Player, EOrder Order, const UQRItemInstance* Item, AActor* Subject)
{
	if (UQRColonyRelayComponent* Relay = UQRColonyRelayComponent::For(Player))
		Relay->Server_Order(Subject, Order, nullptr, Item ? Item->InstanceGuid : FGuid(), NAME_None);
}

bool UQRFoodLore::Handle(AQRCharacter* Player, uint8 Action, AActor* Subject, const FGuid& ItemGuid)
{
	if (Action < Taste || Action > Study) return false;
	UQRFoodLore* Lore = Get(Player);
	if (!Lore || !Player->Survival || Player->Survival->bIsDead) return true;
	if (Action == Study) { Lore->Observe(Player, Subject); return true; }

	// Only what this player holds or carries, whatever a guest asks for.
	const UQRInventoryComponent* Pack = Player->Inventory;
	if (!Pack || !ItemGuid.IsValid()) return true;
	UQRItemInstance* Item = nullptr;
	for (UQRItemInstance* Held : {Pack->HandSlot.Get(), Pack->OffhandSlot.Get()})
		if (Held && Held->InstanceGuid == ItemGuid) Item = Held;
	for (const TObjectPtr<UQRItemInstance>& Carried : Pack->Items)
		if (Carried && Carried->InstanceGuid == ItemGuid) Item = Carried;
	if (!Item || !Item->IsValid()) return true;
	if (Action == Taste) Lore->TasteItem(Player, Item);
	else                 Lore->TestItem(Player, Item);
	return true;
}

void UQRFoodLore::TasteItem(AQRCharacter* Player, const UQRItemInstance* Item)
{
	using namespace QRFoodLoreImpl;
	if (!CanTaste(Item)) return;
	bool bTasted = false;
	for (const FQRMeal& Bite : MealsIn(Item, /*bTaste*/ true))
	{
		// The board everybody reads is up to a second behind.
		FRecord& Record = Records.FindOrAdd(Bite.Food);
		if (Record.TasteHours > 0.0f) continue;
		Record.TasteHours = QRFood::TasteHours;
		Player->Survival->Swallow(Bite);
		bTasted = true;
	}
	// A tenth of a piece: nothing is used up.
	if (bTasted)
		Player->NotifyHUD(FText::Format(NSLOCTEXT("QR", "FoodTasting", "You chew a little {0} and spit most of it out. You will know in an hour."),
			FQRItemCatalog::DisplayNameOf(Item->Definition->ItemId)));
}

void UQRFoodLore::TestItem(AQRCharacter* Player, UQRItemInstance* Item)
{
	using namespace QRFoodLoreImpl;
	if (!IsFood(Item) || !CanTest(Player, Item)) return;
	int32 Running = 0;
	for (const TPair<FName, FRecord>& Entry : Records) Running += Entry.Value.BenchHours > 0.0f ? 1 : 0;
	if (Running >= QRFood::TestsAtOnce)
	{
		Player->NotifyHUD(NSLOCTEXT("QR", "FoodBenchFull", "The Research Bench holds three samples already. Wait for a result."), EQRNote::Refused);
		return;
	}
	const FName Id = Item->Definition->ItemId;
	FRecord& Record = Records.FindOrAdd(Key(Id));
	if (Record.BenchHours > 0.0f || Record.Known >= static_cast<uint8>(QRFood::EKnown::Tested)) return;
	if (!Player->Inventory->ConsumeInstance(Item, 1)) return;
	if (!Item->IsValid() && Player->Hotbar) Player->Hotbar->ForgetInstance(Item);
	Record.BenchHours = QRFood::TestHours;
	Player->NotifyHUD(FText::Format(NSLOCTEXT("QR", "FoodTesting", "A sample of {0} is on the Research Bench. The result takes two hours."),
		FQRItemCatalog::DisplayNameOf(Id)));
}

void UQRFoodLore::Observe(AQRCharacter* Player, const AActor* Subject)
{
	using namespace QRFoodLoreImpl;
	if (!Player || !IsValid(Subject)
		|| FVector::Dist(Subject->GetActorLocation(), Player->GetActorLocation()) > QRFieldStudy::Range + 500.0f) return;

	TArray<FName> Foods;
	const auto Add = [&Foods](FName Species, FName Item)
	{
		const QRFood::FSource* Source = !Species.IsNone() ? QRFood::FindSpecies(TCHAR_TO_ANSI(*Species.ToString()))
			: QRFood::FindFood(TCHAR_TO_ANSI(*Item.ToString()));
		// Trimmings come from any animal: looking at one says nothing about the heap.
		if (Source && !Source->Species.empty()) Foods.AddUnique(FName(Source->Food.data()));
	};
	if (const AQRWildlifeBase* Animal = Cast<AQRWildlifeBase>(Subject))
	{
		Add(Animal->SpeciesId, NAME_None);
		for (const FQRWildlifeDrop& Drop : Animal->HarvestDrops) Add(NAME_None, Drop.ItemId);
		for (const FQRWildlifeDrop& Drop : Animal->DeathDrops)   Add(NAME_None, Drop.ItemId);
	}
	else if (const AQRHarvestableBase* Plant = Cast<AQRHarvestableBase>(Subject))
	{
		Add(Plant->SpeciesId, NAME_None);
		for (const FQRHarvestYield& Yield : Plant->HarvestYields) Add(NAME_None, Yield.ItemId);
	}
	for (const FName& Food : Foods)
	{
		if (!Learn(Food, static_cast<uint8>(QRFood::EKnown::Observed))) continue;
		const FRow Row(Food);
		Player->NotifyHUD(Say(NameOf(Food) + ". " + QRFood::RawCard(Facts(Truth(Food)), Row.Source)));
	}
}

// ── Eating ───────────────────────────────────────────────────────

TArray<FQRMeal> UQRFoodLore::MealsIn(const UQRItemInstance* Item, bool bTaste) const
{
	using namespace QRFoodLoreImpl;
	TArray<FQRMeal> Out;
	if (!IsFood(Item)) return Out;
	const auto Add = [&](FName Food, float Servings, bool bCooked)
	{
		const FRow Row(Food);
		FQRMeal& Meal   = Out.AddDefaulted_GetRef();
		Meal.Food       = Food;
		Meal.Poison     = PoisonOf(Food);
		Meal.Dose       = DoseOf(Food, bTaste ? QRFood::TasteShare * Row.Source.Servings : Servings, bCooked);
		Meal.HoursLeft  = bTaste ? QRFood::TasteHours : QRFood::MealHours;
		Meal.bCooked    = bCooked;
		Meal.bTaste     = bTaste;
		Meal.bGentle    = bTaste || QRFood::Gentle(Row.Source, bCooked);
	};
	const QRFood::EOrigin Origin = OriginOf(Item);
	switch (Origin)
	{
	case QRFood::EOrigin::Alien:
	{
		const FName Food = Key(Item->Definition->ItemId);
		const float Servings = QRFood::ServingsIn(TCHAR_TO_ANSI(*Item->Definition->ItemId.ToString()));
		Add(Food, Servings, false);
		const float Load = bTaste ? 0.0f : QRSick::WormDose(WormsOf(Food), Servings, /*bRaw*/ true, LevelFor(Food));
		if (Load > 0.0f)
		{
			FQRMeal& Eggs  = Out.AddDefaulted_GetRef();
			Eggs.Food      = Food;
			Eggs.Sickness  = static_cast<uint8>(QRSick::EKind::Worms);
			Eggs.Dose      = Load;
			Eggs.HoursLeft = QRSick::FeltAfter(QRSick::EKind::Worms);
		}
		break;
	}
	case QRFood::EOrigin::Dish:
	case QRFood::EOrigin::Dried:
		// One serving, shared evenly by the raw foods in it. Drying kills
		// parasites, but only fire takes poison out.
		for (const FName& Input : Item->GetIngredients())
			if (IsWild(Input)) Add(Input, 1.0f / static_cast<float>(Item->GetIngredients().Num()), Origin == QRFood::EOrigin::Dish);
		break;
	default: break;
	}
	return Out;
}

bool UQRFoodLore::MayEat(AQRCharacter* Player, const UQRItemInstance* Item)
{
	using namespace QRFoodLoreImpl;
	const UWorld* World = GetWorld();
	if (!World || !Player || !Player->Survival || !IsFood(Item)) return true;
	const FName Id = Item->Definition->ItemId;
	std::string Words;
	const int32 Rot = QRSick::SpoiledSeverity(Item->SpoilProgress);
	if (Rot >= 0) Words = QRFood::SpoiledWarnNote(NameOf(Id), Rot > 0);
	for (const FQRMeal& Meal : MealsIn(Item))
	{
		if (!Words.empty()) break;
		const QRFood::FFacts F = Facts(Truth(Meal.Food));
		if (Meal.Sickness != 0)
		{
			if (F.Worms == QRFood::EWorms::Carries) Words = QRFood::WormWarnNote(NameOf(Meal.Food));
			continue;
		}
		if (Meal.Poison == 0 || !(Meal.bCooked ? QRFood::KnowsCooked(F) : QRFood::KnowsRaw(F))) continue;
		const float InBody = Player->Survival->PoisonInBody(Meal.Poison, /*bWithMeals*/ true);
		const QRFood::EHarm Harm = QRFood::HarmOf(QRFood::AfterDose(InBody, Meal.Dose, Meal.bGentle));
		if (Harm == QRFood::EHarm::None) continue;
		Words = QRFood::WarnNote(NameOf(Meal.Food), F, Harm, Meal.bCooked, QRFood::HarmOf(Meal.Dose) == QRFood::EHarm::None);
	}
	if (Words.empty()) return true;

	const double Now = World->GetTimeSeconds();
	Warnings.RemoveAll([Now](const FWarning& W) { return W.Until < Now || !W.Player.IsValid(); });
	for (int32 Index = 0; Index < Warnings.Num(); ++Index)
	{
		if (Warnings[Index].Player != Player || Warnings[Index].Item != Id) continue;
		Warnings.RemoveAt(Index);
		return true;   // told, and eats it all the same
	}
	Warnings.Add({Player, Id, Now + WarnSeconds});
	Player->NotifyHUD(Say(Words), EQRNote::Refused);
	return false;
}

bool UQRFoodLore::Eat(AQRCharacter* Player, const UQRItemInstance* Item)
{
	return Player && Player->Survival && Serve(*Player->Survival, MealsIn(Item));
}

bool UQRFoodLore::Serve(UQRSurvivalComponent& Body, const TArray<FQRMeal>& Meals)
{
	using namespace QRFoodLoreImpl;
	bool bUnknown = false;
	for (const FQRMeal& Meal : Meals)
	{
		const QRFood::FFacts F = Facts(Truth(Meal.Food));
		const bool bNews = Meal.Sickness == 0 && !(Meal.bCooked ? QRFood::KnowsCooked(F) : QRFood::KnowsRaw(F));
		if (bNews || Meal.Poison != 0 || Meal.Sickness != 0) Body.Swallow(Meal);
		bUnknown |= bNews;
	}
	return bUnknown;
}

QRSick::EServe UQRFoodLore::ServingOf(const UQRItemInstance* Item) const
{
	using namespace QRFoodLoreImpl;
	if (!IsFood(Item) || !QRCampFood::Usable(Item->SpoilProgress)) return QRSick::EServe::Never;
	const bool bRaw = OriginOf(Item) == QRFood::EOrigin::Alien;
	bool bUnknown = false;
	for (const FQRMeal& Meal : MealsIn(Item))
	{
		if (Meal.Sickness != 0) continue;   // judged below by what people know, not by what is there
		const QRFood::FFacts F = Facts(Truth(Meal.Food));
		if (!(Meal.bCooked ? QRFood::KnowsCooked(F) : QRFood::KnowsRaw(F))) bUnknown = true;
		else if (Meal.Poison != 0 && QRFood::HarmOf(QRFood::AfterDose(0.0f, Meal.Dose, Meal.bGentle)) != QRFood::EHarm::None)
			return QRSick::EServe::Never;
		if (!bRaw) continue;
		if (F.Worms == QRFood::EWorms::Carries) return QRSick::EServe::Never;
		const FRow Row(Meal.Food);
		if (F.Worms == QRFood::EWorms::Unknown && QRSick::WormRisk(Row.Source) > 0.0f) bUnknown = true;
	}
	return bUnknown ? QRSick::EServe::Unknown : QRSick::EServe::Safe;
}

bool UQRFoodLore::NeedsTaster(const UQRItemInstance* Item) const
{
	using namespace QRFoodLoreImpl;
	for (const FQRMeal& Meal : MealsIn(Item))
	{
		if (Meal.Sickness != 0) continue;   // parasites take two days to show, nobody can wait for that
		const QRFood::FFacts F = Facts(Truth(Meal.Food));
		if (!(Meal.bCooked ? QRFood::KnowsCooked(F) : QRFood::KnowsRaw(F))) return true;
	}
	return false;
}

bool UQRFoodLore::Feeds(const UQRItemInstance* Item, bool bCookAtWork) const
{
	using namespace QRFoodLoreImpl;
	if (ServingOf(Item) != QRSick::EServe::Never) return true;
	if (!bCookAtWork || !IsFood(Item) || !QRCampFood::Usable(Item->SpoilProgress) || OriginOf(Item) != QRFood::EOrigin::Alien) return false;
	const FName Food = Key(Item->Definition->ItemId);
	const FRow Row(Food);
	const QRFood::FFacts F = Facts(Truth(Food));
	return Row.Source.bCooks && (F.Cooked == QRFood::EHarm::None || !QRFood::KnowsCooked(F));
}

void UQRFoodLore::HandleFelt(UQRSurvivalComponent& Body, const FQRMeal& Meal, uint8 Harm)
{
	using namespace QRFoodLoreImpl;
	AQRCharacter* Eater = Cast<AQRCharacter>(Body.GetOwner());
	if (Body.GetWorld() != GetWorld()) return;
	if (Meal.Sickness != 0) { HandleSick(Body, Meal, Harm); return; }
	if (Meal.Food.IsNone()) return;
	const QRFood::EHarm Felt = static_cast<QRFood::EHarm>(FMath::Min<int32>(Harm, 3));
	// A dish that made somebody ill has shown its poison as well.
	const bool bShown = !Meal.bCooked || Felt != QRFood::EHarm::None;
	const bool bNews = Learn(Meal.Food, static_cast<uint8>(bShown ? QRFood::EKnown::Tasted : QRFood::EKnown::Unknown), Meal.bCooked);
	if (FRecord* Record = Records.Find(Meal.Food)) if (Meal.bTaste) Record->TasteHours = 0.0f;
	if (!Eater)
	{
		AQRNPCColonist* Colonist = Cast<AQRNPCColonist>(Body.GetOwner());
		if (Colonist && Felt != QRFood::EHarm::None)
			TellCamp(*Colonist, Meal.Food, Say(QRFood::CampNote(TCHAR_TO_UTF8(*Colonist->DisplayName.ToString()), NameOf(Meal.Food),
				static_cast<QRFood::EPoison>(FMath::Min<int32>(Meal.Poison, QRFood::Kinds)), Meal.bCooked)));
		return;
	}

	const FRow Row(Meal.Food);
	const std::string Note = QRFood::FeltNote(NameOf(Meal.Food), static_cast<QRFood::EPoison>(FMath::Min<int32>(Meal.Poison, QRFood::Kinds)),
		Felt, Facts(Truth(Meal.Food)), Row.Source, Meal.bCooked, Meal.bTaste,
		bNews || Meal.bTaste);   // whoever tasted gets an answer, even if somebody else was faster
	if (!Note.empty()) Eater->NotifyHUD(Say(Note), Felt == QRFood::EHarm::None ? EQRNote::Good : EQRNote::Refused);
}

void UQRFoodLore::HandleSick(UQRSurvivalComponent& Body, const FQRMeal& Meal, uint8 Harm)
{
	using namespace QRFoodLoreImpl;
	if (Harm == 0) return;   // the body coped, and nobody is the wiser
	const QRSick::EKind Kind = static_cast<QRSick::EKind>(FMath::Min<int32>(Meal.Sickness, QRSick::Kinds));
	if (Kind == QRSick::EKind::Worms && !Meal.Food.IsNone()) Records.FindOrAdd(Key(Meal.Food)).Worms = static_cast<uint8>(QRFood::EWorms::Carries);
	if (AQRCharacter* Eater = Cast<AQRCharacter>(Body.GetOwner()))
		Eater->NotifyHUD(Say(QRFood::SickNote(Kind, Harm > 1, NameOf(Meal.Food))), EQRNote::Refused);
	else if (AQRNPCColonist* Colonist = Cast<AQRNPCColonist>(Body.GetOwner()); Colonist && Kind == QRSick::EKind::Worms)
		TellCamp(*Colonist, Meal.Food, Say(QRFood::CampWormNote(TCHAR_TO_UTF8(*Colonist->DisplayName.ToString()), NameOf(Meal.Food))));
}

void UQRFoodLore::TellCamp(AQRNPCColonist& Who, FName Food, const FText& Words)
{
	const AQRGameMode* Game = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!Game || !Who.bRecruited) return;
	Who.NoteMishap(FString::Printf(TEXT("fell ill from the %s; a medic can see to it"), UTF8_TO_TCHAR(QRFoodLoreImpl::NameOf(Food).c_str())), false);
	// The pot is for everybody: one word about it is enough.
	const double Now = Game->GetTotalGameHours();
	double& Last = LastTold.FindOrAdd(Food, -1000.0);
	if (Now - Last < QRFoodLoreImpl::TellGapHours) return;
	Last = Now;
	if (Game->MissionDirector) Game->MissionDirector->TellAll(Words);
	if (Game->ColonyState) Game->ColonyState->ApplyColonyMoraleEvent(-1.0f);
}

// ── The world and its people ─────────────────────────────────────

int32 UQRFoodLore::WorldSeed() const
{
	const UQRWorldGenSubsystem* WorldGen = GetWorld() ? GetWorld()->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
	return WorldGen ? WorldGen->WorldSeed : 0;
}

int32 UQRFoodLore::ProtocolLevel(bool bAnimal) const
{
	const AQRGameState* State = GetWorld() ? GetWorld()->GetGameState<AQRGameState>() : nullptr;
	const UQRResearchComponent* Research = State ? State->Research.Get() : nullptr;
	if (!Research) return 0;
	int32 Level = 0;
	for (const QRFood::FProtocol& P : QRFood::Protocols)
		if ((bAnimal ? P.bAnimals : P.bPlants) && Research->IsTechUnlocked(FName(P.Node.data()))) Level += P.Levels;
	if (!bAnimal)
	{
		int32 Studies = 0;
		for (const TCHAR* Id : {TEXT("MR_FARMING_CLEAN_ROWS_5"), TEXT("MR_FARMING_CLEAN_ROWS_7"), TEXT("MR_FARMING_CLEAN_ROWS_10"),
			TEXT("MR_FARMING_CLEAN_ROWS_12"), TEXT("MR_FARMING_CLEAN_ROWS_15")})
			Studies += Research->GetMicroResearchStacks(FName(Id)) > 0 ? 1 : 0;
		Level += QRFood::CleanRowLevels(Studies);
	}
	return FMath::Min(Level, static_cast<int32>(QRFood::MostProtocols));
}

uint8 UQRFoodLore::PoisonOf(FName Food) const
{
	const QRFoodLoreImpl::FRow Row(QRFoodLoreImpl::Key(Food));
	return static_cast<uint8>(QRFood::NatureOf(WorldSeed(), Row.Source).Poison);
}

float UQRFoodLore::WormsOf(FName Food) const
{
	const QRFoodLoreImpl::FRow Row(QRFoodLoreImpl::Key(Food));
	return QRSick::WormsIn(WorldSeed(), Row.Source);
}

int32 UQRFoodLore::LevelFor(FName Raw) const
{
	const QRFoodLoreImpl::FRow Row(Raw);
	const FRecord* Record = Records.Find(Raw);
	const bool bTested = Record && Record->Known >= static_cast<uint8>(QRFood::EKnown::Tested);
	return ProtocolLevel(Row.Source.Body == QRFood::EBody::Animal) + (bTested ? QRFood::TestedLevels : 0);
}

float UQRFoodLore::DoseOf(FName Food, float Servings, bool bCooked) const
{
	const FName Raw = QRFoodLoreImpl::Key(Food);
	const QRFoodLoreImpl::FRow Row(Raw);
	return QRFood::DoseOf(QRFood::NatureOf(WorldSeed(), Row.Source), Servings, bCooked, LevelFor(Raw));
}

FQRFoodNote UQRFoodLore::Truth(FName Food) const
{
	const QRFoodLoreImpl::FRow Row(Food);
	const QRFood::FNature Nature = QRFood::NatureOf(WorldSeed(), Row.Source);
	const float Raw    = DoseOf(Food, Row.Source.Servings, false);
	const float Cooked = DoseOf(Food, 1.0f, true);
	FQRFoodNote Out;
	Out.Food       = Food;
	Out.Sign       = static_cast<uint8>(Nature.Sign);
	Out.Poison     = static_cast<uint8>(Nature.Poison);
	Out.RawHarm    = static_cast<uint8>(QRFood::HarmOf(QRFood::AfterDose(0.0f, Raw, QRFood::Gentle(Row.Source, false))));
	Out.CookedHarm = static_cast<uint8>(QRFood::HarmOf(QRFood::AfterDose(0.0f, Cooked, true)));
	Out.RawSafe    = static_cast<uint8>(QRFood::SafePieces(Raw));
	Out.CookedSafe = static_cast<uint8>(QRFood::SafePieces(Cooked));
	if (const FRecord* Record = Records.Find(Food))
	{
		Out.Known        = Record->Known;
		Out.bCookedTried = Record->bCookedTried;
		Out.Waiting      = Record->BenchHours > 0.0f ? 2 : Record->TasteHours > 0.0f ? 1 : 0;
		// Only as far as people know: this one never leaks.
		Out.Worms        = Record->Known < static_cast<uint8>(QRFood::EKnown::Tested) ? Record->Worms : WormsOf(Food) > 0.0f ? 2 : 1;
	}
	return Out;
}

bool UQRFoodLore::Learn(FName Food, uint8 Known, bool bCookedTried)
{
	const FName Raw = QRFoodLoreImpl::Key(Food);
	if (Raw.IsNone()) return false;
	FRecord& Record = Records.FindOrAdd(Raw);
	const bool bNews = Known > Record.Known || (bCookedTried && !Record.bCookedTried);
	Record.Known = FMath::Max(Record.Known, Known);
	Record.bCookedTried |= bCookedTried;
	return bNews;
}

uint8 UQRFoodLore::KnownOf(FName Food) const
{
	const FRecord* Record = Records.Find(QRFoodLoreImpl::Key(Food));
	return Record ? Record->Known : uint8(0);
}

FString UQRFoodLore::Prove(FName Food, const FString& Where)
{
	using namespace QRFoodLoreImpl;
	Learn(Food, static_cast<uint8>(QRFood::EKnown::Tested));
	const FName Raw = Key(Food);
	const FRow Row(Raw);
	return Where + TEXT(": ") + Say(NameOf(Raw) + ". " + QRFood::RawCard(Facts(Truth(Raw)), Row.Source)).ToString();
}

void UQRFoodLore::Publish(TArray<FQRFoodNote>& Out)
{
	using namespace QRFoodLoreImpl;
	const AQRGameMode* Game = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!Game) return;

	const double Now = Game->GetTotalGameHours();
	const float Passed = ClockHours < 0.0 ? 0.0f : static_cast<float>(FMath::Clamp(Now - ClockHours, 0.0, 24.0));
	ClockHours = Now;
	// The night a player sleeps through is a night in bed for the sick as well.
	if (Passed > SkipHours)
		for (AQRNPCColonist* Colonist : UQRColonyActorIndex::Colonists(GetWorld()))
			if (Colonist && Colonist->Survival) Colonist->Survival->PassHours(Passed, /*bAsleep*/ true);
	for (TPair<FName, FRecord>& Entry : Records)
	{
		FRecord& Record = Entry.Value;
		Record.TasteHours = FMath::Max(0.0f, Record.TasteHours - Passed);
		if (Record.BenchHours <= 0.0f) continue;
		Record.BenchHours -= Passed;
		if (Record.BenchHours > 0.0f) continue;
		Record.BenchHours = 0.0f;
		Record.Known = static_cast<uint8>(QRFood::EKnown::Tested);
		const FRow Row(Entry.Key);
		if (Game->MissionDirector)
			Game->MissionDirector->TellAll(Say("Research Bench: " + NameOf(Entry.Key) + ". " + QRFood::RawCard(Facts(Truth(Entry.Key)), Row.Source)));
	}

	Out.Reset();
	for (const TPair<FName, FRecord>& Entry : Records)
	{
		FQRFoodNote Note = Truth(Entry.Key);
		const QRFood::FFacts F = Facts(Note);
		if (F.Known == QRFood::EKnown::Unknown && !F.bCookedTried && F.Waiting == QRFood::EWait::No && F.Worms == QRFood::EWorms::Unknown) continue;
		// Nothing leaves the server that nobody has found out.
		if (F.Known < QRFood::EKnown::Observed) Note.Sign = 0;
		if (!QRFood::KnowsRaw(F)) { Note.Poison = 0; Note.RawHarm = 0; Note.RawSafe = 99; }
		if (!QRFood::KnowsCooked(F)) { Note.CookedHarm = 0; Note.CookedSafe = 99; }
		Out.Add(Note);
	}
}

void UQRFoodLore::LogWorld(bool bLearn)
{
	using namespace QRFoodLoreImpl;
	UE_LOG(LogTemp, Log, TEXT("[QRFood] World seed %d. Protocol level: plants %d, animals %d."), WorldSeed(), ProtocolLevel(false), ProtocolLevel(true));
	for (const QRFood::FSource& Source : QRFood::Sources)
	{
		const FName Food(Source.Food.data());
		if (bLearn) Learn(Food, static_cast<uint8>(QRFood::EKnown::Tested), true);
		QRFood::FFacts F = Facts(Truth(Food));
		const int32 Was = static_cast<int32>(F.Known);
		F.Known = QRFood::EKnown::Tested;
		F.Worms = WormsOf(Food) > 0.0f ? QRFood::EWorms::Carries : QRFood::EWorms::Clean;
		UE_LOG(LogTemp, Log, TEXT("[QRFood] %s (known %d): %.1f mg a serving raw, %.1f cooked. %s"), *Food.ToString(), Was,
			DoseOf(Food, 1.0f, false), DoseOf(Food, 1.0f, true), UTF8_TO_TCHAR(QRFood::RawCard(F, Source).c_str()));
	}
}

// ── Saving ───────────────────────────────────────────────────────

void UQRFoodLore::Capture(TArray<FQRFoodSaveData>& Out) const
{
	Out.Reset();
	for (const TPair<FName, FRecord>& Entry : Records)
	{
		if (Entry.Value.Known == 0 && !Entry.Value.bCookedTried && Entry.Value.BenchHours <= 0.0f && Entry.Value.Worms == 0) continue;
		FQRFoodSaveData& Saved = Out.AddDefaulted_GetRef();
		Saved.Food         = Entry.Key;
		Saved.Known        = Entry.Value.Known;
		Saved.bCookedTried = Entry.Value.bCookedTried;
		Saved.BenchHours   = Entry.Value.BenchHours;
		Saved.Worms        = Entry.Value.Worms;
	}
}

void UQRFoodLore::Restore(const TArray<FQRFoodSaveData>& Saved)
{
	Records.Reset();
	LastTold.Reset();
	ClockHours = -1.0;   // the clock jumps to the saved hour as well
	for (const FQRFoodSaveData& Entry : Saved)
	{
		FRecord& Record = Records.FindOrAdd(QRFoodLoreImpl::Key(Entry.Food));
		Record.Known        = FMath::Min<uint8>(Entry.Known, static_cast<uint8>(QRFood::EKnown::Tested));
		Record.bCookedTried = Entry.bCookedTried;
		Record.BenchHours   = FMath::Clamp(Entry.BenchHours, 0.0f, QRFood::TestHours);
		Record.Worms        = FMath::Min<uint8>(Entry.Worms, 2);
	}
}
