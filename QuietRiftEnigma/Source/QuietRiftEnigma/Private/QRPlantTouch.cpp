#include "QRPlantTouch.h"
#include "QRCharacter.h"
#include "QRExposureComponent.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRSurvivalComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace QRPlantTouch
{
	static UQRItemInstance* Gloves(const UQRInventoryComponent* Pack)
	{
		static const FName Id(TEXT("EQP_WORK_GLOVES"));
		const auto Good = [](const UQRItemInstance* Item)
		{
			return Item && Item->IsValid() && Item->Definition->ItemId == Id && !Item->IsBroken();
		};
		if (!Pack) return nullptr;
		if (Good(Pack->HandSlot)) return Pack->HandSlot;
		for (UQRItemInstance* Item : Pack->Items) if (Good(Item)) return Item;
		return nullptr;
	}

	bool Reach(AActor* Who, float Health, const FText& Said)
	{
		AQRCharacter* Person = Cast<AQRCharacter>(Who);
		if (!Person || !Person->HasAuthority()) return false;
		if (UQRItemInstance* Pair = Gloves(Person->Inventory))
		{
			Pair->ApplyDurabilityDamage(1.0f);
			if (Pair->IsBroken())
				Person->NotifyHUD(NSLOCTEXT("QR", "GlovesDone", "Your work gloves are worn through."), EQRNote::Refused);
			return true;
		}
		if (Person->Survival) Person->Survival->ApplyDamage(Health);
		// Once in a while: the health bar says the rest.
		static TMap<TWeakObjectPtr<AActor>, double> Told;
		const double Now = Person->GetWorld()->GetTimeSeconds();
		double* Last = Told.Find(Person);
		if (!Last || Now < *Last || Now - *Last > 20.0)
		{
			for (auto It = Told.CreateIterator(); It; ++It) if (!It->Key.IsValid()) It.RemoveCurrent();
			Told.Add(Person, Now);
			Person->NotifyHUD(Said, EQRNote::Refused);
		}
		return false;
	}

	void Near(const AActor* Plant, double RadiusCm, TArray<AQRCharacter*>& Out)
	{
		Out.Reset();
		const UWorld* World = Plant ? Plant->GetWorld() : nullptr;
		if (!World) return;
		for (auto It = World->GetPlayerControllerIterator(); It; ++It)
		{
			AQRCharacter* Person = It->Get() ? Cast<AQRCharacter>(It->Get()->GetPawn()) : nullptr;
			if (!Person || (Person->Survival && Person->Survival->bIsDead)) continue;
			const FVector To = Person->GetActorLocation() - Plant->GetActorLocation();
			if (FMath::Abs(To.Z) < 350.0 && To.SizeSquared2D() < FMath::Square(RadiusCm)) Out.Add(Person);
		}
	}

	void Dust(const AActor* Plant, double RadiusCm, float Strength, float Seconds)
	{
		TArray<AQRCharacter*> People;
		Near(Plant, RadiusCm, People);
		FQRDangers What;
		What.Taint = Strength;
		for (AQRCharacter* Person : People) if (Person->Exposure) Person->Exposure->Feel(What, Seconds);
	}
}
