#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "QRNightDirector.generated.h"

class AQRCharacter;
class AQRFieldShelter;

/**
 * Sleeping when more than one person plays (QRNightRules.h). Lives on the
 * host, as a component of the game mode.
 *
 * Somebody lies down at a shelter or a bedroll (AQRCharacter::RestAtShelter).
 * Everybody else who is alive lies down too or agrees (Y). Then it goes dark
 * for a moment, everybody pays the food and water of those hours, and the time
 * jumps once, through AQRGameMode::AdvanceWorldTime. Until then every screen
 * says who is waited for (UQRColonyBoardComponent::Night, drawn above the belt).
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRNightDirector : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRNightDirector();
	static UQRNightDirector* Get(const UObject* WorldContext);

	// The caller has checked that they can sleep there (WhyNotRest).
	void LieDown(AQRCharacter* Who, AQRFieldShelter* Where);
	// Yes to the night somebody else asks for, or no: takes a yes back, gets up.
	void Answer(AQRCharacter* Who, bool bYes);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

private:
	struct FIn
	{
		TWeakObjectPtr<AQRCharacter> Body;
		TWeakObjectPtr<AQRFieldShelter> Where;
		FVector At = FVector::ZeroVector;
		double Since = 0.0;
		bool bLies = false;   // else awake and agreed
	};
	TArray<FIn> In;
	double DarkAt = -1.0;     // when it went dark; below 0 = it has not
	bool bNight = false;      // a night, not a nap by day

	FIn* Find(const AQRCharacter* Who);
	void Enter(AQRCharacter& Who, AQRFieldShelter* Where);
	void Leave(AQRCharacter* Who);
	void Step();
	void Pass(const TArray<AQRCharacter*>& Alive);
	void GoDark(bool bDark);
	void EverybodyUp(const FString& Why = FString());
};
