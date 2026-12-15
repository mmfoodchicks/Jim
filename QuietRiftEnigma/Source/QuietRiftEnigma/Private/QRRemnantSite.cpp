#include "QRRemnantSite.h"
#include "QRSurvivalComponent.h"
#include "QRGameMode.h"
#include "QRResearchComponent.h"
#include "QRCodexSubsystem.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRWorldItem.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Components/PointLightComponent.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

AQRRemnantSite::AQRRemnantSite()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicatingMovement(false);

	ProximitySphere = CreateDefaultSubobject<USphereComponent>(TEXT("ProximitySphere"));
	SetRootComponent(ProximitySphere);
	ProximitySphere->InitSphereRadius(1200.0f);
	ProximitySphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	ProximitySphere->SetCollisionResponseToAllChannels(ECR_Overlap);
	ProximitySphere->SetGenerateOverlapEvents(true);

	StructureMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StructureMesh"));
	StructureMesh->SetupAttachment(ProximitySphere);
	StructureMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	StructureMesh->SetCollisionProfileName(TEXT("BlockAll"));

	PulseLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("PulseLight"));
	PulseLight->SetupAttachment(StructureMesh);
	PulseLight->SetIntensity(400.0f);
	PulseLight->SetLightColor(FLinearColor(0.6f, 0.85f, 1.0f));
	PulseLight->SetAttenuationRadius(800.0f);

	// Default research yield curve — Dormant baseline 1.0×, peaks at
	// Active 2.0×, Hostile drops to 0.4× since approach is dangerous.
	ResearchYieldByState.Add(EQRRemnantWakeState::Dormant,   1.0f);
	ResearchYieldByState.Add(EQRRemnantWakeState::Stirring,  1.3f);
	ResearchYieldByState.Add(EQRRemnantWakeState::Active,    2.0f);
	ResearchYieldByState.Add(EQRRemnantWakeState::Hostile,   0.4f);
	ResearchYieldByState.Add(EQRRemnantWakeState::Subsiding, 1.5f);
}

void AQRRemnantSite::BeginPlay()
{
	Super::BeginPlay();
	if (ProximitySphere)
	{
		ProximitySphere->OnComponentBeginOverlap.AddDynamic(this, &AQRRemnantSite::HandleSphereBeginOverlap);
		ProximitySphere->OnComponentEndOverlap.AddDynamic(this, &AQRRemnantSite::HandleSphereEndOverlap);
	}

	ApplyKindVisual();
	ApplyVisualForState();
}

void AQRRemnantSite::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRRemnantSite, WakeState);
}

void AQRRemnantSite::SetWakeState(EQRRemnantWakeState NewState)
{
	if (!HasAuthority() || WakeState == NewState) return;
	WakeState = NewState;
	OnRep_WakeState();
	if (WakeState == EQRRemnantWakeState::Hostile)
	{
		HostileTimer = 0.0f;
	}
}

void AQRRemnantSite::OnRep_WakeState()
{
	OnWakeStateChanged.Broadcast(WakeState);
	ApplyVisualForState();
}

float AQRRemnantSite::CurrentResearchYieldScalar() const
{
	if (const float* Found = ResearchYieldByState.Find(WakeState)) return *Found;
	return 1.0f;
}

void AQRRemnantSite::ApplyKindVisual()
{
	// Kind-specific structure mesh — the library ships one per wake
	// archetype. A designer-set mesh is kept; one this function set
	// before (e.g. under the default Kind) is replaced.
	if (!StructureMesh) return;
	if (StructureMesh->GetStaticMesh() && !bAutoAssignedMesh) return;

	const TCHAR* KindName =
		Kind == EQRRemnantStructureType::PowerCore        ? TEXT("PowerCore") :
		Kind == EQRRemnantStructureType::DataArchive      ? TEXT("DataArchive") :
		Kind == EQRRemnantStructureType::ResonanceChamber ? TEXT("ResonanceChamber") :
		TEXT("SignalSpire");
	const FString Path = FString::Printf(
		TEXT("/Game/Meshes/Remnant/SM_REM_STR_%s.SM_REM_STR_%s"), KindName, KindName);
	if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *Path))
	{
		StructureMesh->SetStaticMesh(M);
		bAutoAssignedMesh = true;
		const float MaxExtent = M->GetBounds().BoxExtent.GetMax();
		if (MaxExtent > 1.0f)
		{
			StructureMesh->SetRelativeScale3D(FVector(600.0f / MaxExtent)); // ~12 m
		}
	}
}

bool AQRRemnantSite::TryStudy(AActor* By, FText& OutMessage)
{
	if (!HasAuthority()) return false;

	if (WakeState == EQRRemnantWakeState::Hostile)
	{
		OutMessage = NSLOCTEXT("QR", "RemnantHostile", "Too dangerous to approach.");
		return false;
	}

	AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!GM || !GM->Research)
	{
		return false;
	}

	const float NowH = GM->GetTotalGameHours();
	if (LastStudyGameHour >= 0.0f && NowH - LastStudyGameHour < StudyCooldownGameHours)
	{
		const int32 HoursLeft = FMath::Max(1, FMath::CeilToInt(StudyCooldownGameHours - (NowH - LastStudyGameHour)));
		OutMessage = FText::Format(
			NSLOCTEXT("QR", "RemnantStudyCooldown", "Nothing new here yet. Come back in {0} h."),
			FText::AsNumber(HoursLeft));
		return false;
	}

	const float Points = BaseStudyPoints * CurrentResearchYieldScalar();
	GM->Research->AddResearchPoints(Points, EQRResearchFamily::Remnant);
	LastStudyGameHour = NowH;

	const UEnum* KindEnum = StaticEnum<EQRRemnantStructureType>();
	const FText KindText = KindEnum
		? KindEnum->GetDisplayNameTextByValue(static_cast<int64>(Kind))
		: FText::FromString(TEXT("Remnant"));
	if (UQRCodexSubsystem* Codex = GetWorld()->GetSubsystem<UQRCodexSubsystem>())
	{
		const FName CodexId(*FString::Printf(TEXT("REM_%s"),
			KindEnum ? *KindEnum->GetNameStringByValue(static_cast<int64>(Kind)) : TEXT("Site")));
		Codex->Record(CodexId, TEXT("Remnant"), KindText, EQRCodexDiscoveryState::Observed);
	}

	OutMessage = FText::Format(
		NSLOCTEXT("QR", "RemnantStudied", "Studied the {0} (+{1} Remnant research)"),
		KindText, FText::AsNumber(FMath::RoundToInt(Points)));

	// Hand an item to the studier, or drop it at their feet if they're full.
	auto GiveItem = [this, By](FName ItemId, int32 Qty) -> bool
	{
		const UQRItemDefinition* Def = UQRItemDefinition::FindById(ItemId);
		if (!Def)
		{
			UE_LOG(LogTemp, Warning, TEXT("[QRRemnant] %s has no item definition -- run qr_seed_master_items"),
				*ItemId.ToString());
			return false;
		}
		int32 Rem = Qty;
		if (UQRInventoryComponent* Inv = By ? By->FindComponentByClass<UQRInventoryComponent>() : nullptr)
		{
			Inv->TryAddByDefinition(Def, Qty, Rem);
		}
		if (Rem > 0 && By)
		{
			FActorSpawnParameters SP;
			SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
			if (AQRWorldItem* Drop = GetWorld()->SpawnActor<AQRWorldItem>(AQRWorldItem::StaticClass(),
				By->GetActorLocation() + By->GetActorForwardVector() * 80.0f, FRotator::ZeroRotator, SP))
			{
				Drop->InitializeFrom(Def, Rem);
			}
		}
		return true;
	};

	// Studies of an Active site walk a fixed reward ladder (S6-9, slice 6
	// diff review F6D-2). Each rung is learned as it is handed over, so it
	// is once-only per world; afterwards every Active study yields a Data
	// Core (the T4 Remnant research spends two) and a Voidfilament Strand.
	//   1. Remnant Printhead         -- top Remnant research reference.
	//   2. Encrypted Core Capsule    -- reference for the T3/T4 nodes.
	//   3. Proof Token ("Remnant trials") -- reference, and the T4 supply.
	if (WakeState == EQRRemnantWakeState::Active)
	{
		static const FName PrintheadId(TEXT("REF_REMNANT_PRINTHEAD"));
		static const FName CapsuleId(TEXT("REF_ENCRYPTED_CORE_CAPSULE"));
		static const FName TokenId(TEXT("LDR_PROOF_TOKEN"));
		static const FName DataCoreId(TEXT("TEC_DATA_CORE"));

		if (!GM->Research->IsReferenceKnown(PrintheadId))
		{
			GM->Research->LearnReference(PrintheadId);
			GiveItem(PrintheadId, 1);
			OutMessage = FText::Format(
				NSLOCTEXT("QR", "RemnantPrinthead", "{0}\nRecovered a Remnant Printhead."), OutMessage);
		}
		else if (!GM->Research->IsReferenceKnown(CapsuleId))
		{
			GM->Research->LearnReference(CapsuleId);
			GiveItem(CapsuleId, 1);
			OutMessage = FText::Format(
				NSLOCTEXT("QR", "RemnantCapsule", "{0}\nRecovered an Encrypted Core Capsule."), OutMessage);
		}
		else if (!GM->Research->IsReferenceKnown(TokenId))
		{
			GM->Research->LearnReference(TokenId);
			GiveItem(TokenId, 1);
			OutMessage = FText::Format(
				NSLOCTEXT("QR", "RemnantToken", "{0}\nThe site yields a Proof Token."), OutMessage);
		}
		else
		{
			// Voidfilament is the T3 sniper-round material; Remnant sites
			// are its only source.
			static const FName VoidfilamentId(TEXT("MAT_VOIDFILAMENT_STRAND"));
			// The original one-time token could never cover even a T1 trial.
			// Repeat active-site studies still require the site cooldown.
			GiveItem(TokenId, 1);
			GiveItem(DataCoreId, 1);
			GiveItem(VoidfilamentId, 1);
			OutMessage = FText::Format(
				NSLOCTEXT("QR", "RemnantDataCore", "{0}\nRecovered a Proof Token, Data Core and Voidfilament Strand."), OutMessage);
		}
	}
	return true;
}

void AQRRemnantSite::ApplyVisualForState()
{
	if (!PulseLight) return;
	switch (WakeState)
	{
	case EQRRemnantWakeState::Dormant:
		PulseLight->SetIntensity(150.0f);
		PulseLight->SetLightColor(FLinearColor(0.40f, 0.55f, 0.70f));
		break;
	case EQRRemnantWakeState::Stirring:
		PulseLight->SetIntensity(400.0f);
		PulseLight->SetLightColor(FLinearColor(0.60f, 0.80f, 0.95f));
		break;
	case EQRRemnantWakeState::Active:
		PulseLight->SetIntensity(900.0f);
		PulseLight->SetLightColor(FLinearColor(0.85f, 0.95f, 1.00f));
		break;
	case EQRRemnantWakeState::Hostile:
		PulseLight->SetIntensity(1500.0f);
		PulseLight->SetLightColor(FLinearColor(1.00f, 0.30f, 0.20f));
		break;
	case EQRRemnantWakeState::Subsiding:
		PulseLight->SetIntensity(700.0f);
		PulseLight->SetLightColor(FLinearColor(0.95f, 0.60f, 0.40f));
		break;
	}
}

void AQRRemnantSite::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!HasAuthority()) return;

	// Hostile state ticks damage to overlapping actors and counts down
	// to auto-subside.
	if (WakeState == EQRRemnantWakeState::Hostile)
	{
		for (auto It = OverlapsInside.CreateIterator(); It; ++It)
		{
			if (AActor* A = It->Get())
			{
				if (UQRSurvivalComponent* Surv = A->FindComponentByClass<UQRSurvivalComponent>())
				{
					Surv->DrainHealth(HostileDamagePerSecond * DeltaTime);   // DoT: no armour, no hit cue
				}
			}
			else
			{
				It.RemoveCurrent();
			}
		}

		if (HostileAutoSubsideSeconds > 0.0f)
		{
			HostileTimer += DeltaTime;
			if (HostileTimer >= HostileAutoSubsideSeconds)
			{
				SetWakeState(EQRRemnantWakeState::Subsiding);
			}
		}
	}
}

void AQRRemnantSite::HandleSphereBeginOverlap(UPrimitiveComponent*, AActor* OtherActor,
	UPrimitiveComponent*, int32, bool, const FHitResult&)
{
	if (OtherActor && OtherActor != this)
	{
		OverlapsInside.Add(OtherActor);
	}
}

void AQRRemnantSite::HandleSphereEndOverlap(UPrimitiveComponent*, AActor* OtherActor,
	UPrimitiveComponent*, int32)
{
	if (OtherActor)
	{
		OverlapsInside.Remove(OtherActor);
	}
}
