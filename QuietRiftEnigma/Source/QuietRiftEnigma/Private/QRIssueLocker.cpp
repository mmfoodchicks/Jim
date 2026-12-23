#include "Prologue/QRIssueLocker.h"
#include "Prologue/QRAssessmentRules.h"
#include "Prologue/QRAssessmentStation.h"
#include "Prologue/QRPrologueSubsystem.h"
#include "QRCharacter.h"
#include "QRHotbarComponent.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMeshFit.h"
#include "QRUISound.h"
#include "QRWorldItem.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

#define LOCTEXT_NAMESPACE "QRIssueLocker"

AQRIssueLocker::AQRIssueLocker()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Reach = CreateDefaultSubobject<UBoxComponent>(TEXT("Reach"));
	Reach->SetupAttachment(RootComponent);
	Reach->InitBoxExtent(FVector(32.0, 50.0, 60.0));
	// Something to look at, nothing to bump into.
	Reach->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Reach->SetCollisionResponseToAllChannels(ECR_Ignore);
	Reach->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Reach->SetCanEverAffectNavigation(false);
}

void AQRIssueLocker::BeginPlay()
{
	Super::BeginPlay();
	Hub = UQRPrologueSubsystem::Get(this);
	if (Hub && !StripStationId.IsNone()) Hub->OnStationEvent.AddDynamic(this, &AQRIssueLocker::HandleStation);

	const FVector Up(0.0, 0.0, 1.0), Front(1.0, 0.0, 0.0);
	UStaticMesh* Block = QRMeshFit::Cube();
	const auto Part = [&](const FVector& Middle, const FVector& Size, const FLinearColor& Tone)
	{
		QRMeshFit::Paint(QRMeshFit::Bar(this, RootComponent, Block, Middle, Up, Front, Size), Tone);
	};
	// The thumb plate to sign on.
	Part(FVector(StripStationId.IsNone() ? 30.0 : 12.0, 40.0, 15.0), FVector(18.0, 12.0, 3.0), FLinearColor(0.02f, 0.35f, 0.55f));
	if (StripStationId.IsNone()) return;   // the kit locker is part of the ship

	// A shallow box on the wall, red for the axe, with what is in it on show.
	const std::vector<QRAssessment::FGrant> Grants = QRAssessment::ReadGrants(TCHAR_TO_UTF8(*GrantSpec));
	const bool bAxe = GrantSpec.Contains(TEXT("HATCHET"));
	Part(FVector(8.0, 0.0, 10.0), FVector(90.0, 70.0, 6.0), bAxe ? FLinearColor(0.45f, 0.02f, 0.02f) : FLinearColor(0.05f, 0.06f, 0.07f));
	double Low = 20.0;
	for (const QRAssessment::FGrant& Grant : Grants)
	{
		const UQRItemDefinition* Def = UQRItemDefinition::FindById(FName(UTF8_TO_TCHAR(Grant.Item.c_str())));
		UStaticMesh* Shape = Def ? Def->WorldMesh.LoadSynchronous() : nullptr;
		if (!Shape) continue;
		// As large as it is, on its side.
		const FVector Size = Shape->GetBoundingBox().GetSize();
		TArray<double> Sides = { Size.X, Size.Y, Size.Z };
		Sides.Sort();
		if (UStaticMeshComponent* Shown = QRMeshFit::Bar(this, RootComponent, Shape, FVector(14.0, -4.0, Low), FVector(0.0, 1.0, 0.0), Front,
			FVector(Sides[2], Sides[1], Sides[0]))) Goods.Add(Shown);
		Low -= 24.0;
	}
}

void AQRIssueLocker::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Hub) Hub->OnStationEvent.RemoveDynamic(this, &AQRIssueLocker::HandleStation);
	Super::EndPlay(Reason);
}

// Open while its station is; a map without stations has nobody to ask.
bool AQRIssueLocker::StationWaits() const
{
	const AQRAssessmentStation* Station = AQRAssessmentStation::ForLocker(this);
	return !Station || (Station->IsOpen() && !Station->IsDone());
}

bool AQRIssueLocker::CanInteract_Implementation(AQRCharacter* By) const
{
	if (!By || !By->Inventory) return false;
	return bOut || (StationWaits() && (!bServed || !StripStationId.IsNone()));
}

FText AQRIssueLocker::GetInteractPrompt_Implementation(AQRCharacter* By) const
{
	if (bOut) return LOCTEXT("PutBack", "Put it back");
	if (CanInteract_Implementation(By)) return PromptText;
	return bServed ? LOCTEXT("Served", "Signed for") : LOCTEXT("Shut", "Locked until it's your turn");
}

void AQRIssueLocker::Interact_Implementation(AQRCharacter* By)
{
	if (!HasAuthority() || !CanInteract_Implementation(By)) return;
	if (bOut)
	{
		TakeBack(*By);
		QRUISound::PlayClick(this);
		return;
	}
	Give(*By);
}

void AQRIssueLocker::Give(AQRCharacter& To)
{
	const std::vector<QRAssessment::FGrant> Grants = QRAssessment::ReadGrants(TCHAR_TO_UTF8(*GrantSpec));
	FString Said;
	for (const QRAssessment::FGrant& Grant : Grants)
	{
		const FName ItemId(UTF8_TO_TCHAR(Grant.Item.c_str()));
		const UQRItemDefinition* Def = UQRItemDefinition::FindById(ItemId);
		UQRItemInstance* Item = Def ? To.Inventory->ForceAddByDefinition(Def, Grant.Quantity) : nullptr;
		if (!Item)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Prologue] %s has no '%s' to give (run qr_seed_items)"), *GetName(), *ItemId.ToString());
			continue;
		}
		if (Grant.WaterML >= 0) { Item->LiquidML = Grant.WaterML; Item->bLiquidSafe = true; }
		if (Grant.Rounds >= 0) Item->LoadedRounds = Grant.Rounds;
		if (Grant.QuickSlot > 0 && To.Hotbar) To.Hotbar->AssignSlot(Grant.QuickSlot - 1, Item);
		if (!StripStationId.IsNone()) Lent.AddUnique(ItemId);
		if (!Said.IsEmpty()) Said += TEXT(", ");
		Said += Grant.Quantity > 1 ? FString::Printf(TEXT("%s x%d"), *Def->DisplayName.ToString(), Grant.Quantity) : Def->DisplayName.ToString();
	}
	// An empty box counts as served: nobody stays stuck at a station because the items were never made.
	bServed = true;
	bOut = Lent.Num() > 0;
	ShowGoods(false);
	QRUISound::PlayCue(this, GetActorLocation(), TEXT("Shield_Metal_Impact_1-3"), 0.3f, 1.5f);
	if (!Said.IsEmpty()) To.NotifyHUD(FText::FromString(Said), EQRNote::PickedUp);
}

bool AQRIssueLocker::TakeBack(AQRCharacter& From)
{
	bool bHad = false;
	if (UQRInventoryComponent* Pack = From.Inventory)
	{
		const UQRItemInstance* Held = Pack->HandSlot;
		if (Held && Held->Definition && Lent.Contains(Held->Definition->ItemId) && From.Hotbar) From.Hotbar->RestoreActiveSlot(-1);
		for (const FName& ItemId : Lent)
		{
			const int32 Count = Pack->CountItem(ItemId);
			if (Count > 0 && Pack->TryRemoveItem(ItemId, Count)) bHad = true;
		}
	}
	// And what was thrown down on the way.
	for (TActorIterator<AQRWorldItem> It(GetWorld()); It; ++It)
	{
		if (!Lent.Contains(It->ItemId)) continue;
		It->Destroy();
		bHad = true;
	}
	Lent.Reset();
	bOut = false;
	ShowGoods(true);
	return bHad;
}

void AQRIssueLocker::ShowGoods(bool bShown)
{
	for (UStaticMeshComponent* Shown : Goods) if (Shown) Shown->SetVisibility(bShown);
}

void AQRIssueLocker::HandleStation(FName Which, EQRStationEvent Event)
{
	if (Which != StripStationId || Event != EQRStationEvent::Exited || !bOut) return;
	AQRCharacter* Who = Cast<AQRCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Who || !TakeBack(*Who)) return;
	// "Range weapons don't leave the range."
	Hub->PlayCue(FName(*FString::Printf(TEXT("REY_%s_STRIP"), *StripStationId.ToString())));
}

#undef LOCTEXT_NAMESPACE
