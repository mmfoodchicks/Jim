#pragma once
#include "QRWildlifeBase.h"
#include "Wildlife/QRDogFollow.h"
#include "QRWildlife_ColonyDog.generated.h"

struct FQRDogSaveData;
class AQRCharacter;

// ANM_COLONY_DOG_001 — German Shepherd, colony companion animal.
//
// The only Earth fauna in the game: working dogs shipped frozen-embryo
// on the colony ark and raised planetside. Lives around settlements,
// not in the wild -- qr_spawn_starter_village places a couple with the
// colonists. Fully skinned out of the box: the German_Shepherd_3D_Model
// Fab pack ships mesh + idle/walk/run loops on its own skeleton, wired
// here through the base class's single-node anim slots (the first
// species to exercise that path -- everything else still uses the
// shape-coded placeholder until its pack lands).
//
// Ambient role: a stray never attacks and flees briefly when hurt. The
// colony's own dog (bFollowHost) goes with one person, or minds the place it
// was told to: it warns of hunters and raiders, goes for whoever comes for
// its person (QRDogFight), falls back when badly hurt, and is knocked down
// instead of killed. A bandage or six hours of rest get it up again.
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlife_ColonyDog : public AQRWildlifeBase
{
	GENERATED_BODY()
public:
	AQRWildlife_ColonyDog();

	// Authority only: the colony's own dog. Extra dogs in editor-authored
	// villages keep roaming.
	bool bFollowHost = false;
	void ThinkCompanion(class AQRWildlifeAIController* AI, double Now);
	static bool FindCompanionSpot(UWorld* World, const FVector& Center, double Yaw,
		const AQRWildlife_ColonyDog* Existing, FVector& Out);

	// It minds a place, not a person.
	bool IsOnGuard() const { return bStays; }
	virtual bool IsDown() const override { return bDown; }

	// Server, on somebody's whistle: called off a fight, or back from its
	// post. False = there was nothing for it to do.
	static bool Heed(AQRCharacter& By);

	// A line for the settlement screen. False = there is no such dog.
	static bool Describe(const UObject* WorldContext, FString& OutName, FString& OutKind, FString& OutLine);

	static void Capture(UWorld* World, FQRDogSaveData& Out);
	static void Restore(UWorld* World, const FQRDogSaveData& In);

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void OnThreatDetected_Implementation(AActor* Threat) override;
	virtual float HurtFrom(const AActor* Causer, float Amount) const override;
	virtual bool GoesDown(AActor* Causer) override;
	virtual bool CanInteract_Implementation(AQRCharacter* By) const override;
	virtual FText GetInteractPrompt_Implementation(AQRCharacter* By) const override;
	virtual void Interact_Implementation(AQRCharacter* By) override;
	virtual FText InteractName() const override;

private:
	// What F does, from what everybody's machine knows.
	enum class EDeed : uint8 { Nothing, Tend, NoBandage, Treat, Dress, Pet, Stay, Call };
	EDeed NextDeed(const AQRCharacter& By) const;

	// Empty on a stray.
	UPROPERTY(Replicated) FString DogName;
	// Who it goes with. Whoever called it last; the host while nobody has.
	UPROPERTY(Replicated) TObjectPtr<AQRCharacter> Ward;
	UPROPERTY(Replicated) bool bStays = false;
	UPROPERTY(ReplicatedUsing = OnRep_Down) bool bDown = false;
	UFUNCTION() void OnRep_Down();

	FQRDogFollow Follow;
	double NextRecovery = 0;
	double NextMove = 0;
	FVector LastGoal = FVector::ZeroVector;
	FVector Post = FVector::ZeroVector;

	void Rest(class AQRWildlifeAIController& AI);
	void PassHours(double GameHour);
	void GetUp(double Share);
	// One short step over open level ground, where there is no nav mesh yet.
	void ShortStep(class AQRWildlifeAIController& AI, const FVector& Toward, double KeepOff);
	double LastHour = -1.0;
	double DownFor = 0.0;       // game hours still to lie there
	double HoldStillUntil = 0;

	// One line on its person's screen. It starts with the dog's name.
	void Say(const FString& What) const;

	// Warns of a hunter or raiders nearby (QRDogWarn).
	bool Sniff(const AQRCharacter* With, double Now);
	TWeakObjectPtr<AActor> LastDanger;
	double NextSniff = 0;
	double LastWarnAt = -1.0e9;
	double PointUntil = 0;

	// Whoever it goes for (QRDogFight). True = it is busy with somebody.
	bool Fight(class AQRWildlifeAIController& AI, const FVector& Ground, const AQRCharacter* With, double Now);
	AActor* PickFoe(const FVector& Ground, const AQRCharacter* With, double Now) const;
	double RankOf(const AActor& Who, const FVector& Ground, const AQRCharacter* With, double Now) const;
	void Bite(AActor& Enemy);
	void LetGo(class AQRWildlifeAIController& AI);
	TWeakObjectPtr<AActor> Foe;
	TWeakObjectPtr<AActor> BittenBy;
	TWeakObjectPtr<AActor> Shunned;
	double BittenAt = -1.0e9;
	double BitAt = 0;           // last time it got its teeth in
	double NextBite = 0;
	double NextLook = 0;
	double NextWord = 0;
	double ShunnedAt = -1.0e9;
	FVector ShunnedFrom = FVector::ZeroVector;   // where that one stood
	double HeelUntil = 0;
	bool bFallsBack = false;

	void LieDown(bool bLie);
	FTransform Upright;
	bool bLying = false;
};
