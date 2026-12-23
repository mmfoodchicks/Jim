#include "QRCarriedLightComponent.h"
#include "QRCarryLightRules.h"
#include "QRCave.h"
#include "QRCharacter.h"
#include "QRGameMode.h"
#include "QRGameState.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRPowerPiece.h"
#include "QRSky.h"
#include "QRSurvivalComponent.h"
#include "QRUISound.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

namespace QRCarriedLight
{
	constexpr float TendEvery = 0.25f;
	constexpr double WriteStep = 0.5;        // the item is sent to its owner whenever it changes
	constexpr float FlameSize = 0.3f;        // the borrowed fire is a camp fire

	// From the eyes: a hand and a forehead, both inside the capsule, so that a
	// wall the player stands against can't swallow the light.
	static const FVector HandAt(24.0, 20.0, -4.0), BrowAt(26.0, 0.0, 10.0);

	static const FName& TorchItem() { static const FName Id(UTF8_TO_TCHAR(QRCarryLight::TorchId)); return Id; }
	static const FName& LampItem()  { static const FName Id(UTF8_TO_TCHAR(QRCarryLight::LampId)); return Id; }
	static const FName& CellItem()  { static const FName Id(UTF8_TO_TCHAR(QRCarryLight::CellId)); return Id; }

	static bool IsA(const UQRItemInstance* One, const FName& Id)
	{
		return One && One->IsValid() && One->Definition->ItemId == Id;
	}

	// The burning end: a held thing has its grip at the origin, so the end is
	// the side of the longest axis that reaches farthest from it.
	static FVector Tip(const UStaticMeshComponent* Held)
	{
		const UStaticMesh* Body = Held ? Held->GetStaticMesh().Get() : nullptr;
		if (!Body) return FVector::ZeroVector;
		const FBox Box = Body->GetBoundingBox();
		FVector End = Box.GetCenter();
		const FVector Size = Box.GetSize();
		const int32 Axis = Size.X >= Size.Y && Size.X >= Size.Z ? 0 : Size.Y >= Size.Z ? 1 : 2;
		End[Axis] = FMath::Abs(Box.Max[Axis]) >= FMath::Abs(Box.Min[Axis]) ? Box.Max[Axis] : Box.Min[Axis];
		return End;
	}

	static bool IsDark(const AActor& Who)
	{
		const AQRGameState* State = Who.GetWorld() ? Who.GetWorld()->GetGameState<AQRGameState>() : nullptr;
		return (State && State->GetDayProgress() > 0.5f) || AQRCave::Covers(Who.GetWorld(), Who.GetActorLocation());
	}
}

UQRCarriedLightComponent::UQRCarriedLightComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

void UQRCarriedLightComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UQRCarriedLightComponent, Lit);
	DOREPLIFETIME(UQRCarriedLightComponent, TorchLeft);
	DOREPLIFETIME(UQRCarriedLightComponent, LampLeft);
}

AQRCharacter* UQRCarriedLightComponent::Carrier() const
{
	return Cast<AQRCharacter>(GetOwner());
}

float UQRCarriedLightComponent::SeenTimes(const AActor* Who)
{
	const auto* Light = Who ? Who->FindComponentByClass<UQRCarriedLightComponent>() : nullptr;
	if (!Light || !Light->Lit) return 1.0f;
	return float(QRCarryLight::SeenTimes(QRCarryLight::EKind(Light->Lit), QRCarriedLight::IsDark(*Who)));
}

void UQRCarriedLightComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AQRCharacter* Me = Carrier();
	if (!Me) return;
	if (Me->HasAuthority())
	{
		SinceTended += DeltaTime;
		if (SinceTended >= QRCarriedLight::TendEvery)
		{
			SinceTended = 0.0f;
			Tend(*Me);
		}
	}
	if (GetNetMode() != NM_DedicatedServer) Shine(*Me);
}

void UQRCarriedLightComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	PutOut();
	Super::EndPlay(EndPlayReason);
}

// ── The host ──────────────────────────────────────

void UQRCarriedLightComponent::Tell(AQRCharacter& Me, QRCarryLight::ETold What) const
{
	if (const char* Line = QRCarryLight::Says(What)) Me.NotifyHUD(FText::FromString(UTF8_TO_TCHAR(Line)));
}

// The fullest of them.
UQRItemInstance* UQRCarriedLightComponent::FindLamp(const AQRCharacter& Me) const
{
	UQRItemInstance* Best = nullptr;
	const auto Look = [&Best](UQRItemInstance* One)
	{
		if (QRCarriedLight::IsA(One, QRCarriedLight::LampItem()) && (!Best || One->Durability > Best->Durability)) Best = One;
	};
	if (!Me.Inventory) return nullptr;
	for (const TObjectPtr<UQRItemInstance>& Entry : Me.Inventory->Items) Look(Entry.Get());
	Look(Me.Inventory->HandSlot.Get());
	return Best;
}

void UQRCarriedLightComponent::Tend(AQRCharacter& Me)
{
	using namespace QRCarryLight;
	const AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	const double Hour = GM ? GM->GetTotalGameHours() : 0.0;
	const double Passed = LastHour < 0.0 ? 0.0 : Hour - LastHour;
	LastHour = Hour;
	const bool bFree = GM && GM->bCreativeMode;
	const bool bAble = Me.IsPlayerControlled() && Me.Inventory && Me.Survival && !Me.Survival->bIsDead;

	// The torch in the hand. A new one in the hand is a burning one.
	UQRItemInstance* Held = bAble ? Me.Inventory->HandSlot.Get() : nullptr;
	if (!QRCarriedLight::IsA(Held, QRCarriedLight::TorchItem())) Held = nullptr;
	if (Held != Torch.Get())
	{
		Torch = Held;
		bDoused = false;
		bTorchLowSaid = false;
		TorchWritten = Held ? Held->Durability : 0.0f;
		TorchNow = double(TorchWritten);
	}
	bool bBurns = Held && !bDoused && !(Me.GetCharacterMovement() && Me.GetCharacterMovement()->IsSwimming());
	if (bBurns && !bFree)
	{
		float Strength = 0.0f;
		const bool bRain = QRSky::Now(this, Strength) == QRWeather::ESky::AcidRain;
		const double Wet = bRain ? double(Strength) * (1.0 - double(QRSky::Cover(GetWorld(), Me.GetActorLocation(), &Me))) : 0.0;
		TorchNow = TorchAfter(TorchNow, Passed, Wet);
		if (TorchNow <= 0.0)
		{
			bBurns = false;
			Torch = nullptr;
			Me.Inventory->ConsumeInstance(Held, 1);
			Tell(Me, ETold::TorchOut);
		}
		else
		{
			if (FMath::Abs(TorchNow - double(TorchWritten)) >= QRCarriedLight::WriteStep)
			{
				TorchWritten = float(TorchNow);
				Held->Durability = TorchWritten;
			}
			if (TorchNow <= LowAt && !bTorchLowSaid)
			{
				bTorchLowSaid = true;
				Tell(Me, ETold::TorchLow);
			}
		}
	}

	// The headlamp, wherever it is carried.
	UQRItemInstance* Piece = bAble ? FindLamp(Me) : nullptr;
	if (Piece != Lamp.Get() || (Piece && !FMath::IsNearlyEqual(Piece->Durability, LampWritten, 0.01f)))
	{
		Lamp = Piece;
		LampWritten = Piece ? Piece->Durability : 0.0f;
		LampNow = double(LampWritten);
	}
	if (!Piece) bLampOn = false;
	const bool bJam = bLampOn && QRSky::Jams(this);
	if (bJam && !bJamSaid) Tell(Me, ETold::Jammed);
	bJamSaid = bJam;
	if (Piece && !bFree)
	{
		bool bPlugged = false;
		if (LampNow < Full)
		{
			const UQRPowerGridSubsystem* Grid = UQRPowerGridSubsystem::Get(this);
			bPlugged = Grid && UQRPowerGridSubsystem::Feeds(Grid->PlugFor(Me.GetActorLocation()));
		}
		LampNow = LampAfter(LampNow, Passed, bLampOn && !bJam, bPlugged);
		if (LampNow <= Spent && bLampOn)
		{
			if (Me.Inventory->TryRemoveItem(QRCarriedLight::CellItem(), 1))
			{
				LampNow = Full;
				Tell(Me, ETold::FreshCell);
			}
			else
			{
				bLampOn = false;
				Tell(Me, ETold::LampDry);
			}
		}
		if (LampNow > LowAt) bLampLowSaid = false;
		else if (bLampOn && !bLampLowSaid)
		{
			bLampLowSaid = true;
			Tell(Me, ETold::LampLow);
		}
		if (FMath::Abs(LampNow - double(LampWritten)) >= QRCarriedLight::WriteStep || (LampNow <= Spent && LampWritten > float(Spent)))
		{
			LampWritten = float(LampNow);
			Piece->Durability = LampWritten;
		}
	}

	Lit = uint8((bBurns ? int32(EKind::Torch) : 0) | (Piece && bLampOn && !bJam ? int32(EKind::Lamp) : 0));
	TorchLeft = uint8(FMath::Clamp(FMath::CeilToInt32(float(bFree ? Full : TorchNow)), 0, 100));
	LampLeft = uint8(FMath::Clamp(FMath::CeilToInt32(float(bFree ? Full : LampNow)), 0, 100));
}

void UQRCarriedLightComponent::Switch()
{
	const AQRCharacter* Me = Carrier();
	if (!Me) return;
	if (Me->HasAuthority()) DoSwitch();
	else Server_Switch();
}

void UQRCarriedLightComponent::Server_Switch_Implementation()
{
	DoSwitch();
}

void UQRCarriedLightComponent::DoSwitch()
{
	AQRCharacter* Me = Carrier();
	if (!Me || !Me->Survival || Me->Survival->bIsDead) return;
	Tend(*Me);
	if (Torch.IsValid()) bDoused = !bDoused;
	else if (Lamp.IsValid())
	{
		bLampOn = !bLampOn;
		bLampLowSaid = false;
	}
	else
	{
		Tell(*Me, QRCarryLight::ETold::NoLight);
		return;
	}
	Tend(*Me);
}

// ── Every machine that draws ──────────────────────

void UQRCarriedLightComponent::PutOut()
{
	if (Flame) Flame->DestroyComponent();
	if (Beam) Beam->DestroyComponent();
	if (Fire) Fire->DestroyComponent();
	Flame = nullptr;
	Beam = nullptr;
	Fire = nullptr;
}

void UQRCarriedLightComponent::Shine(AQRCharacter& Me)
{
	using namespace QRCarryLight;
	const bool bMine = Me.IsLocallyControlled();
	const bool bTorch = Has(EKind(Lit), EKind::Torch), bLamp = Has(EKind(Lit), EKind::Lamp);

	// The carrier's lights hang on the eyes; for the others the lamp follows
	// the way they look and the flame the hand.
	USceneComponent* Eyes = bMine ? static_cast<USceneComponent*>(Me.FirstPersonCamera.Get()) : Me.GetRootComponent();
	UStaticMeshComponent* Stick = bMine ? Me.HeldItemMesh.Get() : Me.HeldItemMeshTP.Get();
	if (!Eyes) return;

	if (bTorch != (Flame != nullptr))
	{
		if (Flame) Flame->DestroyComponent();
		if (Fire) Fire->DestroyComponent();
		Flame = nullptr;
		Fire = nullptr;
		if (bTorch)
		{
			const FShine Kind = ShineOf(EKind::Torch);
			Flame = NewObject<UPointLightComponent>(&Me);
			Flame->SetupAttachment(bMine || !Stick ? Eyes : Stick);
			Flame->SetRelativeLocation(bMine || !Stick ? QRCarriedLight::HandAt : QRCarriedLight::Tip(Stick));
			Flame->SetMobility(EComponentMobility::Movable);
			Flame->IntensityUnits = ELightUnits::Candelas;
			Flame->SetIntensity(float(Kind.Candela));
			Flame->SetLightColor(FLinearColor(float(Kind.Red), float(Kind.Green), float(Kind.Blue)));
			Flame->SetAttenuationRadius(float(Kind.ReachCm));
			Flame->SetSourceRadius(6.0f);
			Flame->SetCastShadows(true);
			Flame->RegisterComponent();
			QRUISound::PlayCue(this, Me.GetActorLocation(), TEXT("Whoosh_4-1"), 0.35f, 1.3f);
		}
	}
	if (Flame)
	{
		const double Now = GetWorld()->GetTimeSeconds();
		Flame->SetIntensity(float(ShineOf(EKind::Torch).Candela * Flicker(Now, double(TorchLeft))));
		// The hand may still be bringing the torch up.
		if (!Fire && Stick && Stick->IsVisible() && Stick->GetStaticMesh())
		{
			if (UNiagaraSystem* Kind = LoadObject<UNiagaraSystem>(nullptr,
				TEXT("/Game/Vefects/Free_Fire/Shared/Particles/NS_Fire_Small_Simple.NS_Fire_Small_Simple"), nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				Fire = UNiagaraFunctionLibrary::SpawnSystemAttached(Kind, Stick, NAME_None, QRCarriedLight::Tip(Stick),
					FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, false);
				if (Fire)
				{
					// Flames rise, whatever way the stick is held.
					Fire->SetUsingAbsoluteRotation(true);
					Fire->SetUsingAbsoluteScale(true);
					Fire->SetWorldRotation(FRotator::ZeroRotator);
					Fire->SetWorldScale3D(FVector(QRCarriedLight::FlameSize));
				}
			}
		}
	}

	if (bLamp != (Beam != nullptr))
	{
		if (Beam) Beam->DestroyComponent();
		Beam = nullptr;
		if (bLamp)
		{
			const FShine Kind = ShineOf(EKind::Lamp);
			Beam = NewObject<USpotLightComponent>(&Me);
			Beam->SetupAttachment(Eyes);
			Beam->SetMobility(EComponentMobility::Movable);
			Beam->IntensityUnits = ELightUnits::Candelas;
			Beam->SetIntensity(float(Kind.Candela));
			Beam->SetLightColor(FLinearColor(float(Kind.Red), float(Kind.Green), float(Kind.Blue)));
			Beam->SetAttenuationRadius(float(Kind.ReachCm));
			Beam->SetInnerConeAngle(float(LampInnerDeg));
			Beam->SetOuterConeAngle(float(LampOuterDeg));
			Beam->SetCastShadows(true);
			Beam->SetRelativeLocation(bMine ? QRCarriedLight::BrowAt : FVector(26.0, 0.0, double(Me.BaseEyeHeight) + 10.0));
			Beam->RegisterComponent();
		}
		if (bMine) QRUISound::PlayCue(this, Me.GetActorLocation(), TEXT("Click_1-1"), 0.5f, 1.0f);
	}
	if (Beam)
	{
		Beam->SetIntensity(float(ShineOf(EKind::Lamp).Candela * Fade(double(LampLeft))));
		if (!bMine)
		{
			Beam->SetRelativeLocation(FVector(26.0, 0.0, double(Me.BaseEyeHeight) + 10.0));
			Beam->SetRelativeRotation(FRotator(FRotator::NormalizeAxis(Me.GetBaseAimRotation().Pitch), 0.0, 0.0));
		}
	}
}
