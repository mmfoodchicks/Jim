// What a second pair of hands meets, and why the pack takes a moment: who was
// first at a thing (QRFirstCome.h) and who somebody has to be wary of
// (QRReachRules.h). Called on the host only.

#include "QRCharacter.h"
#include "QRFirstCome.h"
#include "QRReachRules.h"
#include "QRDefenceDirector.h"
#include "QRGameState.h"
#include "QRInventoryComponent.h"
#include "QRWeaponComponent.h"
#include "QRWildlifeAIController.h"
#include "QRWildlifeBase.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace QRFirstCome
{
	struct FTaken
	{
		TWeakObjectPtr<const AActor> What, Who;
		double At = 0.0;
	};
	static TArray<FTaken> Lately;
	static constexpr double Moment = 4.0;        // ours: how long "just now" lasts
	static constexpr double OwnMoment = 1.5;

	static double NowFor(const AActor* Who)
	{
		const UWorld* W = Who ? Who->GetWorld() : nullptr;
		return W ? W->GetTimeSeconds() : 0.0;
	}

	void Took(const AActor* What, const AActor* Who)
	{
		if (!Who) return;
		const double Now = NowFor(Who);
		Lately.RemoveAll([Now](const FTaken& One) { return One.At > Now || Now - One.At > Moment || !One.Who.IsValid(); });
		Lately.Add({What, Who, Now});
	}

	bool Beaten(const AActor* What, const AActor* Who)
	{
		const double Now = NowFor(Who);
		if (!What)
		{
			return !Lately.ContainsByPredicate([Who, Now](const FTaken& One)
				{ return One.Who.Get() == Who && Now >= One.At && Now - One.At <= OwnMoment; });
		}
		return Lately.ContainsByPredicate([What, Who, Now](const FTaken& One)
			{ return One.What.Get() == What && One.Who.Get() != Who && Now >= One.At && Now - One.At <= Moment; });
	}

	FText Line() { return NSLOCTEXT("QR", "SomebodyFirst", "Somebody else was first."); }
}

double AQRCharacter::SecondsSinceHurt() const
{
	const UWorld* W = GetWorld();
	return W ? W->GetTimeSeconds() - LastHurtAt : 1.0e9;
}

double AQRCharacter::SecondsSinceFight() const
{
	const UWorld* W = GetWorld();
	if (!W || AQRGameState::IsCreativeMode(this)) return 1.0e9;
	if (SecondsSinceHurt() > QRReach::BlowSeconds && HasToHurry(this)) return 0.0;   // not from the blow alone
	const double SinceShot = Weapon ? W->GetTimeSeconds() - double(Weapon->GetLastShotAt()) : 1.0e9;
	return FMath::Min(SecondsSinceHurt(), SinceShot);
}

bool AQRCharacter::HasToHurry(const AActor* Who)
{
	const AQRCharacter* Me = Cast<AQRCharacter>(Who);
	const UWorld* W = Me ? Me->GetWorld() : nullptr;
	if (!W || (Me->Survival && Me->Survival->bIsDead) || AQRGameState::IsCreativeMode(Me)) return false;
	const FVector At = Me->GetActorLocation();
	QRReach::FNear N;
	N.SinceBlow = W->GetTimeSeconds() - Me->LastHurtAt;
	if (const UQRDefenceDirector* Watch = UQRDefenceDirector::Get(Me))
	{
		if (const AActor* Raider = Watch->NearestRaider(At, float(QRReach::RaiderCm)))
			N.RaiderCm = FVector::Dist(Raider->GetActorLocation(), At);
	}
	if (QRReach::Hurry(N)) return true;
	for (TActorIterator<AQRWildlifeBase> It(W); It; ++It)
	{
		if (It->IsDead() || It->IsDormant() || It->IsDown()) continue;
		const double Away = FVector::Dist(It->GetActorLocation(), At);
		if (Away > QRReach::BeastCm) continue;
		// Only one that is after somebody right now. A grazing herd is no hurry,
		// and one that only watches from the trees is not given away by this.
		const bool bAttacks = It->AIState == EQRWildlifeAIState::Charging || It->AIState == EQRWildlifeAIState::Attacking;
		const AQRWildlifeAIController* Brain = Cast<AQRWildlifeAIController>(It->GetController());
		if (!bAttacks || !Brain || !Cast<AQRCharacter>(Brain->HuntTarget())) continue;
		N.BeastCm = N.BeastCm < 0.0 ? Away : FMath::Min(N.BeastCm, Away);
	}
	return QRReach::Hurry(N);
}
