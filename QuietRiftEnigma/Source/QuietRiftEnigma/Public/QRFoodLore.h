#pragma once

#include "CoreMinimal.h"
#include "QRSicknessRules.h"
#include "Subsystems/WorldSubsystem.h"
#include "QRFoodLore.generated.h"

class AQRCharacter;
class AQRNPCColonist;
class UQRItemInstance;
class UQRSurvivalComponent;
struct FQRFoodSaveData;
struct FQRMeal;

// One raw food as every player reads it (UQRColonyBoardComponent::Foods). The
// server fills in only what people have found out, so a guest's machine never
// knows more than the card says. The numbers are the enums of QRFoodRules.h.
USTRUCT()
struct FQRFoodNote
{
	GENERATED_BODY()

	UPROPERTY() FName Food;
	UPROPERTY() uint8 Known = 0;          // QRFood::EKnown
	UPROPERTY() bool  bCookedTried = false;
	UPROPERTY() uint8 Waiting = 0;        // 1 somebody has tasted it, 2 on the Research Bench
	UPROPERTY() uint8 Sign = 0;           // QRFood::ESign
	UPROPERTY() uint8 Poison = 0;         // QRFood::EPoison
	UPROPERTY() uint8 RawHarm = 0;        // QRFood::EHarm of one piece
	UPROPERTY() uint8 CookedHarm = 0;     // and of one dish
	UPROPERTY() uint8 RawSafe = 99;       // pieces at one sitting that do nothing
	UPROPERTY() uint8 CookedSafe = 99;
	UPROPERTY() uint8 Worms = 0;          // parasites raw: 0 not known, 1 none, 2 yes
};

/**
 * Knowing what can be eaten. Which plant or animal is poisonous belongs to the
 * world and comes from its seed (QRFoodRules.h). What its people have found out
 * is kept here on the server, reaches every player through the colony board and
 * is saved with the world.
 *
 * Ways to learn, cheapest first: field study (V), a careful taste, a meal, a
 * sample on the Research Bench. Eating a dish tells about the cooked food.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRFoodLore : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UQRFoodLore* Get(const UObject* WorldContext);

	// ── Screens, host and guest alike ────────
	// The item card's line about a food; empty for anything else.
	static FText Describe(const UQRItemInstance* Item);
	// The journal's line about an animal or a plant as food; empty if it is none.
	static FString DescribeSpecies(const UObject* WorldContext, FName Species);
	// Whether the item menu offers these.
	static bool CanTaste(const UQRItemInstance* Item);
	static bool CanTest(const AQRCharacter* Player, const UQRItemInstance* Item);

	// ── Orders ───────────────────────────────
	// Sent through UQRColonyRelayComponent::Server_Order, beside the numbers
	// of QRSettlement and QRParley.
	enum EOrder : uint8 { Taste = 90, Test, Study };
	static void Ask(AQRCharacter* Player, EOrder Order, const UQRItemInstance* Item, AActor* Subject = nullptr);
	// On the server. False: not an order about food.
	static bool Handle(AQRCharacter* Player, uint8 Action, AActor* Subject, const FGuid& ItemGuid);

	// ── Eating (server) ──────────────────────
	// False: people know this makes ill, or see that it has gone off, and the
	// player has just been told. The same food again within a few seconds is eaten.
	bool MayEat(AQRCharacter* Player, const UQRItemInstance* Item);
	// Gives the body what one unit of Item carries. True: nobody knew this food.
	bool Eat(AQRCharacter* Player, const UQRItemInstance* Item);

	// What one unit of Item carries for a body to Swallow: one meal for each
	// raw food in it, and one more for its parasites. Nothing for sealed food
	// and Earth crops.
	TArray<FQRMeal> MealsIn(const UQRItemInstance* Item, bool bTaste = false) const;

	// ── The colony at table (server) ─────────
	// Would people serve this, going by what they know.
	QRSick::EServe ServingOf(const UQRItemInstance* Item) const;
	// Nobody knows yet whether it is poisonous: one person eats it before the
	// others get any.
	bool NeedsTaster(const UQRItemInstance* Item) const;
	// Whether it counts as food in the stores: served as it is, or, with a cook
	// at work, once it has been on the fire.
	bool Feeds(const UQRItemInstance* Item, bool bCookAtWork) const;
	// Somebody eats one unit that carries these. True: nobody knew this food.
	bool Serve(UQRSurvivalComponent& Body, const TArray<FQRMeal>& Meals);

	// ── The world and its people (server) ────
	// mg that so many servings of a raw food carry, after what people know.
	float DoseOf(FName Food, float Servings, bool bCooked) const;
	uint8 PoisonOf(FName Food) const;             // QRFood::EPoison
	float WormsOf(FName Food) const;              // in one raw serving, 1 makes a person ill
	int32 ProtocolLevel(bool bAnimal) const;      // 0..10
	// True when it was news. Known is a QRFood::EKnown and never goes down.
	bool Learn(FName Food, uint8 Known, bool bCookedTried = false);
	uint8 KnownOf(FName Food) const;              // QRFood::EKnown
	// Somebody grew it and watched: as good as a test. The answer, ready to read.
	FString Prove(FName Food, const FString& Where);
	void Observe(AQRCharacter* Player, const AActor* Subject);

	// Called once a second by the mission director, for the colony board.
	// Also the clock of the samples on the bench.
	void Publish(TArray<FQRFoodNote>& Out);

	// For play-tests ("qr.Food" in the console): every food of this world with
	// its poison goes to the log. bLearn: people now know them all, as tested.
	void LogWorld(bool bLearn);

	void Capture(TArray<FQRFoodSaveData>& Out) const;
	void Restore(const TArray<FQRFoodSaveData>& Saved);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

private:
	struct FRecord
	{
		uint8 Known = 0;
		bool  bCookedTried = false;
		float BenchHours = 0.0f;   // a sample on the Research Bench: game hours left
		float TasteHours = 0.0f;   // somebody waits for the answer to a taste
		uint8 Worms = 0;           // as in FQRFoodNote; a test tells as well
	};
	TMap<FName, FRecord> Records;
	// When the camp last heard that a food made somebody ill (game hours).
	TMap<FName, double> LastTold;

	// Who has been warned about which item, and until when (world seconds).
	struct FWarning { TWeakObjectPtr<AQRCharacter> Player; FName Item; double Until = 0.0; };
	TArray<FWarning> Warnings;
	double ClockHours = -1.0;

	int32 WorldSeed() const;
	// Everything about a food, known to people or not.
	FQRFoodNote Truth(FName Food) const;
	void TasteItem(AQRCharacter* Player, const UQRItemInstance* Item);
	void TestItem(AQRCharacter* Player, UQRItemInstance* Item);
	void HandleFelt(UQRSurvivalComponent& Body, const FQRMeal& Meal, uint8 Harm);
	void HandleSick(UQRSurvivalComponent& Body, const FQRMeal& Meal, uint8 Harm);
	void TellCamp(AQRNPCColonist& Who, FName Food, const FText& Words);
	int32 LevelFor(FName Raw) const;              // what people know that takes some out
};
