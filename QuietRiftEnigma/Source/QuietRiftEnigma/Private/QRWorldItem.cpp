#include "QRWorldItem.h"
#include "QRItemDefinition.h"
#include "QRItemCatalog.h"
#include "QRItemInstance.h"
#include "QRInventoryComponent.h"
#include "QRCodexSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

AQRWorldItem::AQRWorldItem()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	InteractionVolume = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionVolume"));
	InteractionVolume->InitSphereRadius(45.0f);
	InteractionVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionVolume->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	RootComponent = InteractionVolume;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(InteractionVolume);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetMobility(EComponentMobility::Movable);
}

void AQRWorldItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRWorldItem, ItemId);
	DOREPLIFETIME(AQRWorldItem, Quantity);
}

void AQRWorldItem::BeginPlay()
{
	Super::BeginPlay();

	// Designer-placed actor: pull mesh + ids from the editor def reference.
	if (!DefinitionForEditorPlacement.IsNull() && ItemId.IsNone())
	{
		const UQRItemDefinition* Def = DefinitionForEditorPlacement.LoadSynchronous();
		InitializeFrom(Def, FMath::Max(1, Quantity));
	}
}

void AQRWorldItem::OnRep_ItemId()
{
	// Ordinary pickups replicate an ID, not a mesh component. Subclasses
	// such as the legacy wildlife actors own their own visuals.
	if (GetClass() == AQRWorldItem::StaticClass())
	{
		InitializeFrom(UQRItemDefinition::FindById(ItemId), Quantity);
	}
}

void AQRWorldItem::InitializeFrom(const UQRItemDefinition* Definition, int32 InQuantity)
{
	if (!Definition) return;
	ItemId   = Definition->ItemId;
	Quantity = FMath::Max(1, InQuantity);

	if (Mesh)
	{
		UStaticMesh* Loaded = Definition->WorldMesh.LoadSynchronous();
		if (!Loaded)
		{
			const FString Preferred = FQRItemCatalog::PreferredMeshPath(Definition->ItemId);
			if (!Preferred.IsEmpty())
			{
				Loaded = LoadObject<UStaticMesh>(nullptr, *Preferred, nullptr, LOAD_NoWarn | LOAD_Quiet);
			}
		}
		if (GetClass() == AQRWorldItem::StaticClass())
		{
			Mesh->SetRelativeLocation(FVector::ZeroVector);
			if (!Loaded)
			{
				// A catalog-only drop still needs a visible pickup target.
				Loaded = LoadObject<UStaticMesh>(nullptr,
					TEXT("/Game/Meshes/Handheld/SM_CMP_RESIN_POUCH.SM_CMP_RESIN_POUCH"));
				if (!Loaded) Loaded = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
				if (!Loaded) return;
				const FBoxSphereBounds Bounds = Loaded->GetBounds();
				const double Scale = 18.0 / FMath::Max(1.0, Bounds.BoxExtent.GetMax());
				Mesh->SetStaticMesh(Loaded);
				Mesh->SetRelativeScale3D(FVector(Scale));
				Mesh->SetRelativeLocation((FVector(0, 0, Bounds.BoxExtent.Z) - Bounds.Origin) * Scale);
				return;
			}
		}
		if (Loaded)
		{
			Mesh->SetStaticMesh(Loaded);

			// Clamp oversize source meshes so a dropped wildlife / world
			// item can't dwarf the player. Some Fab / placeholder meshes
			// import at 3-8 m which makes the dropped actor an unreadable
			// blue blob. Anything whose largest bounds extent exceeds
			// MaxAllowedHalfExtentCm gets scaled down uniformly.
			const FBoxSphereBounds B = Loaded->GetBounds();
			const float MaxExtent = FMath::Max3(B.BoxExtent.X, B.BoxExtent.Y, B.BoxExtent.Z);
			// 125 cm half = 2.5 m: photoreal spears / long rifles are real
			// size (2.2 m / 1.45 m) and should drop at that size.
			const float MaxAllowedHalfExtentCm = 125.0f;
			if (MaxExtent > MaxAllowedHalfExtentCm)
			{
				const float S = MaxAllowedHalfExtentCm / MaxExtent;
				Mesh->SetRelativeScale3D(FVector(S));
			}
			else
			{
				Mesh->SetRelativeScale3D(FVector(1.0f));
			}
		}
	}
}

void AQRWorldItem::CaptureInstanceState(const UQRItemInstance* From)
{
	if (!From) return;
	bHasInstanceState = true;
	Durability        = From->Durability;
	SpoilProgress     = From->SpoilProgress;
	EdibilityState    = From->EdibilityState;
	LiquidML          = From->LiquidML;
	bLiquidSafe       = From->bLiquidSafe;
	LoadedRounds      = From->LoadedRounds;
}

bool AQRWorldItem::TryPickup(AActor* Picker)
{
	if (!Picker || !HasAuthority()) return false;

	UQRInventoryComponent* Inv = Picker->FindComponentByClass<UQRInventoryComponent>();
	if (!Inv) return false;

	// Use the same registry and runtime catalog as spawning and save restore.
	const UQRItemDefinition* Def = DefinitionForEditorPlacement.LoadSynchronous();
	if (!Def || Def->ItemId != ItemId) Def = UQRItemDefinition::FindById(ItemId);
	if (!Def) return false;

	// Build the staging instance here (not TryAddByDefinition) so a
	// dropped item's durability / spoil / edibility / water / rounds
	// survive the pickup.
	UQRItemInstance* Staging = NewObject<UQRItemInstance>(Inv);
	Staging->Initialize(Def, Quantity);
	if (bHasInstanceState)
	{
		Staging->Durability     = Durability;
		Staging->SpoilProgress  = SpoilProgress;
		Staging->EdibilityState = EdibilityState;
		Staging->LiquidML       = LiquidML;
		Staging->bLiquidSafe    = bLiquidSafe;
		Staging->LoadedRounds   = LoadedRounds;
	}
	int32 Remainder = 0;
	const EQRInventoryResult R = Inv->TryAddItem(Staging, Remainder);
	if (R != EQRInventoryResult::Success && Remainder == Quantity)
	{
		// Couldn't take any of it — keep the world item around.
		return false;
	}

	// Partial pickup: leave the remainder on the ground.
	if (Remainder > 0)
	{
		Quantity = Remainder;
		return false;
	}

	// Codex: record pickup so the discovery tracker advances.
	if (UWorld* W = GetWorld())
	{
		if (UQRCodexSubsystem* Codex = W->GetSubsystem<UQRCodexSubsystem>())
		{
			Codex->Record(Def->ItemId, TEXT("Item"), Def->DisplayName,
				EQRCodexDiscoveryState::Sampled);
		}
	}

	Destroy();
	return true;
}
