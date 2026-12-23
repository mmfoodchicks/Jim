#include "QRCarcassBody.h"
#include "QRCarcassSite.h"
#include "QRCarrion.h"
#include "QRSaveTypes.h"
#include "QRWildlifeBase.h"
#include "QRGameplayTags.h"
#include "Wildlife/QRButcherRules.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"

namespace QRCarcassBodyLocal
{
	static const FName ScrapId(TEXT("FOD_RAW_MEAT"));

	// "Tool" is the parent of every tool tag, so any swung tool matches it.
	// An axe tag on a yield would make the swing code treat this as a tree.
	static FGameplayTag AnyTool()
	{
		const FGameplayTag Parent = FGameplayTag::RequestGameplayTag(FName(TEXT("Tool")), false);
		return Parent.IsValid() ? Parent : FGameplayTag(QRGameplayTags::Tool_Knife);
	}

	static FQRHarvestYield Entry(FName Id, int32 Qty, const FGameplayTag& Tool)
	{
		FQRHarvestYield Y;
		Y.ItemId = Id;
		Y.MinQuantity = Qty;
		Y.MaxQuantity = Qty;
		Y.DropChance = 1.0f;
		Y.RequiredToolTag = Tool;
		return Y;
	}
}

AQRCarcassBody::AQRCarcassBody()
{
	RegrowthTimeHours = 0.0f;       // a body does not grow back
	bClockedExternally = true;
	ResearchPointsPerHarvest = 0.25f;
	SceneRadiusCm = 70.0f;          // no mesh of its own: the dead animal is the visual
	DisplayName = NSLOCTEXT("QR", "CarcassName", "Carcass");
}

AQRCarcassBody* AQRCarcassBody::Lay(AQRWildlifeBase* Animal, const TArray<FQRWildlifeDrop>& Rolled, AQRCarcassSite* Remains)
{
	if (!Animal) return nullptr;
	TArray<FPart> Found;
	for (const FQRWildlifeDrop& D : Rolled)
	{
		if (D.ItemId.IsNone() || D.MinQuantity <= 0) continue;
		FPart P;
		P.ItemId = D.ItemId;
		P.Left = P.Initial = D.MinQuantity;
		P.Kind = uint8(QRButcher::PartOf(TCHAR_TO_ANSI(*D.ItemId.ToString().ToUpper())));
		Found.Add(P);
	}
	return Put(Animal, MoveTemp(Found), QRButcher::Cuts(Animal->MassKg), QRButcher::HandTears(Animal->MassKg), Remains);
}

void AQRCarcassBody::Capture(FQRCarcassSaveData& Out) const
{
	Out.CutsLeft = RemainingCharges;
	Out.TearsLeft = TearsLeft;
	for (const FPart& P : Parts)
	{
		Out.Parts.Add(P.ItemId);
		Out.Left.Add(P.Left);
		Out.Whole.Add(P.Initial);
	}
}

AQRCarcassBody* AQRCarcassBody::Restore(AQRWildlifeBase* Animal, const FQRCarcassSaveData& Saved, AQRCarcassSite* Remains)
{
	TArray<FPart> Found;
	for (int32 I = 0; I < Saved.Parts.Num(); ++I)
	{
		if (Saved.Parts[I].IsNone() || !Saved.Left.IsValidIndex(I) || Saved.Left[I] <= 0) continue;
		FPart P;
		P.ItemId = Saved.Parts[I];
		P.Left = Saved.Left[I];
		P.Initial = FMath::Max(P.Left, Saved.Whole.IsValidIndex(I) ? Saved.Whole[I] : 0);
		P.Kind = uint8(QRButcher::PartOf(TCHAR_TO_ANSI(*P.ItemId.ToString().ToUpper())));
		Found.Add(P);
	}
	return Put(Animal, MoveTemp(Found), Saved.CutsLeft, Saved.TearsLeft, Remains);
}

AQRCarcassBody* AQRCarcassBody::Put(AQRWildlifeBase* Animal, TArray<FPart>&& Found, int32 CutsLeft, int32 Tears, AQRCarcassSite* Remains)
{
	UWorld* W = Animal ? Animal->GetWorld() : nullptr;
	if (!W || !Animal->HasAuthority() || Found.Num() == 0) return nullptr;

	// The toppled body, not the old capsule, is what the player aims at.
	const FBox Box = Animal->FieldStudyBounds();
	const FVector At = Box.IsValid ? Box.GetCenter() : Animal->GetActorLocation();
	const float Reach = Box.IsValid ? float(Box.GetExtent().GetMax()) * 0.75f : 70.0f;

	AQRCarcassBody* Body = W->SpawnActorDeferred<AQRCarcassBody>(AQRCarcassBody::StaticClass(),
		FTransform(At), Animal, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Body) return nullptr;
	Body->Parts = MoveTemp(Found);
	Body->CutCount = QRButcher::Cuts(Animal->MassKg);
	Body->CutsMade = FMath::Clamp(Body->CutCount - CutsLeft, 0, Body->CutCount - 1);
	Body->TearsLeft = Tears;
	Body->SceneRadiusCm = FMath::Clamp(Reach, 45.0f, 170.0f);
	Body->SpeciesId = Animal->SpeciesId;
	Body->DisplayName = FText::Format(NSLOCTEXT("QR", "CarcassOf", "{0} carcass"), Animal->SpeciesDisplayName);
	Body->RemainsSite = Remains;
	Body->FinishSpawning(FTransform(At));
	return Body;
}

void AQRCarcassBody::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		// The base gives a mesh-less node one charge; a body has its cuts.
		MaxHarvestCharges = FMath::Max(CutCount, 1);
		RemainingCharges = FMath::Max(1, MaxHarvestCharges - CutsMade);
		OnHarvested.AddDynamic(this, &AQRCarcassBody::HandleCut);
		Offer();
	}
	else
	{
		// Yields are not replicated. This much lets a client's prompt say
		// "left click" with an edge in hand; the server decides the rest.
		HarvestYields.Reset();
		HarvestYields.Add(QRCarcassBodyLocal::Entry(QRCarcassBodyLocal::ScrapId, 1, QRCarcassBodyLocal::AnyTool()));
	}
}

FText AQRCarcassBody::GetInteractVerb() const
{
	return NSLOCTEXT("QR", "VerbButcher", "Butcher");
}

int32 AQRCarcassBody::MeatLeft() const
{
	int32 Sum = 0;
	for (const FPart& P : Parts)
	{
		if (P.Kind == uint8(QRButcher::EPart::Meat)) Sum += P.Left;
	}
	return Sum;
}

void AQRCarcassBody::Offer()
{
	using namespace QRCarcassBodyLocal;
	HarvestYields.Reset();
	bScrapOffered = false;
	if (!HasAuthority() || bIsDepleted) return;

	const int32 CutsLeft = RemainingCharges;
	const FGameplayTag Rough = AnyTool();
	const FGameplayTag Knife(QRGameplayTags::Tool_Knife);

	// Hands get a scrap while meat is left, but never the last cut: the
	// body is finished with a tool or not at all.
	bScrapOffered = TearsLeft > 0 && CutsLeft > 1 && MeatLeft() > 0;

	int32 Tagged = 0;
	for (int32 Pass = 0; Pass < 2 && Tagged == 0; ++Pass)
	{
		HarvestYields.Reset();
		for (FPart& P : Parts)
		{
			const bool bBone = P.Kind == uint8(QRButcher::EPart::Bone);
			// Second pass: only bone is left and its turn has not come. Take it now.
			P.Offered = QRButcher::Share(P.Left, CutsLeft, bBone && Pass == 0);
			// The scrap is the same item: one line in the pickup message, not two.
			if (bScrapOffered && P.ItemId == ScrapId) P.Offered = 0;
			if (P.Offered <= 0) continue;
			const bool bFine = P.Kind == uint8(QRButcher::EPart::Fine);
			HarvestYields.Add(Entry(P.ItemId, P.Offered, bFine ? Knife : Rough));
			++Tagged;
		}
	}
	if (Tagged == 0)
	{
		// Scavengers and rot left nothing worth a cut.
		HarvestYields.Reset();
		bScrapOffered = false;
		RemainingCharges = 0;
		bIsDepleted = true;
		OnDepleted();
		return;
	}
	if (bScrapOffered) HarvestYields.Add(Entry(ScrapId, 1, FGameplayTag()));
}

void AQRCarcassBody::HandleCut(AQRHarvestableBase* Node, TArray<FQRHarvestYield> Yields)
{
	if (!HasAuthority() || Node != this) return;
	bool bTool = false;
	bool bScrap = false;
	for (const FQRHarvestYield& Y : Yields)
	{
		if (Y.RequiredToolTag.IsValid()) bTool = true; else bScrap = true;
	}
	if (!bTool && !bScrap) return;

	if (bScrap)
	{
		--TearsLeft;
		for (FPart& P : Parts)
		{
			if (P.ItemId == QRCarcassBodyLocal::ScrapId && P.Left > 0) { --P.Left; break; }
		}
	}
	if (bTool)
	{
		// Whatever was on the table is gone, taken or ruined by the wrong edge.
		for (FPart& P : Parts)
		{
			P.Left = FMath::Max(0, P.Left - P.Offered);
			P.Offered = 0;
		}
	}
	else if (!bIsDepleted)
	{
		++RemainingCharges;   // tearing by hand is not a cut
	}
	if (!bIsDepleted) Offer();
}

bool AQRCarcassBody::TakeBite()
{
	if (!HasAuthority() || bIsDepleted) return false;
	for (FPart& P : Parts)
	{
		if (P.Kind == uint8(QRButcher::EPart::Meat) && P.Left > 0)
		{
			--P.Left;
			Offer();
			return true;
		}
	}
	return false;
}

void AQRCarcassBody::Spoil(int32 PreviousAge, int32 Age)
{
	if (!HasAuthority() || bIsDepleted) return;
	for (FPart& P : Parts)
	{
		if (P.Kind != uint8(QRButcher::EPart::Meat)) continue;
		P.Left = QRCarrion::Remaining(P.Initial, P.Left, PreviousAge, Age);
	}
	Offer();
}

void AQRCarcassBody::OnDepleted_Implementation()
{
	Super::OnDepleted_Implementation();
	if (!HasAuthority()) return;
	if (AQRCarcassSite* Remains = RemainsSite.Get()) Remains->Stripped();
	SetLifeSpan(2.0f);
}
