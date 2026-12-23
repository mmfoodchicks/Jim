#include "Prologue/QRWakeKitBag.h"
#include "Prologue/QRSurfaceWake.h"
#include "Prologue/QRSurfaceWakeRules.h"
#include "QRCharacter.h"
#include "QRHotbarComponent.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRLootedRegistry.h"
#include "QRUISound.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

#define LOCTEXT_NAMESPACE "QRWakeKitBag"

namespace QRWakeKit
{
	static const FName BagMesh(TEXT("SM_QR_TorporKit"));
	// One bag in every world: a fixed name in the list of what has been looted.
	static const FGuid Id(0x51525741u, 0x4B454B49u, 0x54363134u, 0x00000001u);
	// The case without its cord, a finger's width larger all round, so the
	// look lands on this and not on the clearing behind it.
	static const FVector Middle(0.0, 0.0, 18.0), Reach(36.0, 28.0, 25.0);
	static constexpr float BlinkSeconds = 1.6f, FlashSeconds = 0.16f, FlashStrength = 900.f;
}

AQRWakeKitBag::AQRWakeKitBag()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	bReplicates = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Bag = CreateDefaultSubobject<UBoxComponent>(TEXT("Bag"));
	Bag->SetupAttachment(RootComponent);
	Bag->SetRelativeLocation(QRWakeKit::Middle);
	Bag->SetBoxExtent(QRWakeKit::Reach);
	// Something to look at, nothing to bump into: the bag's own mesh does that.
	Bag->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Bag->SetCollisionResponseToAllChannels(ECR_Ignore);
	Bag->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Bag->SetCanEverAffectNavigation(false);

	Strobe = CreateDefaultSubobject<UPointLightComponent>(TEXT("Strobe"));
	Strobe->SetupAttachment(RootComponent);
	Strobe->SetRelativeLocation(FVector(0.0, 0.0, 52.0));
	Strobe->SetLightColor(FLinearColor(1.f, 0.42f, 0.10f));
	Strobe->SetAttenuationRadius(420.f);
	Strobe->SetIntensity(0.f);
	Strobe->SetCastShadows(false);
}

bool AQRWakeKitBag::WasOpened(const UWorld* World)
{
	const UQRLootedRegistry* Looted = World ? World->GetSubsystem<UQRLootedRegistry>() : nullptr;
	return Looted && Looted->HasBeenLooted(QRWakeKit::Id);
}

AQRWakeKitBag* AQRWakeKitBag::Place(UWorld* World)
{
	if (!World || World->GetNetMode() == NM_Client || WasOpened(World)) return nullptr;
	const UStaticMeshComponent* Dressing = AQRSurfaceWake::FindPiece(World, QRWakeKit::BagMesh);
	if (!Dressing) return nullptr;
	const FTransform Where(Dressing->GetComponentQuat(), Dressing->GetComponentLocation());
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World->SpawnActor<AQRWakeKitBag>(StaticClass(), Where, Params);
}

void AQRWakeKitBag::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Beat = FMath::Fmod(float(GetWorld()->GetTimeSeconds()), QRWakeKit::BlinkSeconds);
	Strobe->SetIntensity(Beat < QRWakeKit::FlashSeconds ? QRWakeKit::FlashStrength : 0.f);
}

bool AQRWakeKitBag::CanInteract_Implementation(AQRCharacter* By) const
{
	return By && By->Inventory && !By->IsHidden();   // hidden: still lying in the pod
}

FText AQRWakeKitBag::GetInteractPrompt_Implementation(AQRCharacter* By) const
{
	return LOCTEXT("Open", "Open the emergency kit");
}

void AQRWakeKitBag::Interact_Implementation(AQRCharacter* By)
{
	UQRLootedRegistry* Looted = GetWorld()->GetSubsystem<UQRLootedRegistry>();
	if (!HasAuthority() || !By || !By->Inventory || !Looted || IsActorBeingDestroyed()) return;
	if (Looted->HasBeenLooted(QRWakeKit::Id)) return;

	int32 Given = 0;
	for (const QRSurfaceWake::FKitItem& Item : QRSurfaceWake::KitItems)
	{
		const UQRItemDefinition* Def = UQRItemDefinition::FindById(FName(ANSI_TO_TCHAR(Item.Id)));
		UQRItemInstance* Taken = Def ? By->Inventory->ForceAddByDefinition(Def, Item.Count) : nullptr;
		if (!Taken) continue;
		++Given;
		// Within reach at once: the next free quick slot.
		if (UQRHotbarComponent* Bar = By->Hotbar)
		{
			for (int32 Free = 0; Free < UQRHotbarComponent::NumSlots; ++Free)
			{
				if (Bar->Slots.IsValidIndex(Free) && Bar->Slots[Free] == Taken) break;   // it topped up a stack there
				if (!Bar->Slots.IsValidIndex(Free) || Bar->Slots[Free]) continue;
				Bar->AssignSlot(Free, Taken);
				break;
			}
		}
	}
	if (Given == 0)
	{
		// Nothing was seeded: leave it shut rather than empty.
		UE_LOG(LogTemp, Warning, TEXT("[SurfaceWake] none of the kit's items has a definition (run qr_seed_items)"));
		By->NotifyHUD(LOCTEXT("Stuck", "The clasps will not open."), EQRNote::Refused);
		return;
	}
	Looted->MarkLooted(QRWakeKit::Id);
	By->NotifyHUD(LOCTEXT("Taken", "Emergency kit: two bandages, a ration and a multi-tool."), EQRNote::PickedUp);
	QRUISound::PlayCue(this, GetActorLocation(), TEXT("Shield_Metal_Impact_1-3"), 0.35f, 1.5f);
	Destroy();
}

#undef LOCTEXT_NAMESPACE
