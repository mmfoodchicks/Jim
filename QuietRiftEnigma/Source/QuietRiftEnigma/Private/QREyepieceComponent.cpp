#include "QREyepieceComponent.h"
#include "QRCharacter.h"
#include "QREyepieceRules.h"
#include "QRGameMode.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMapCornerWidget.h"
#include "QRNPCColonist.h"
#include "QRPowerPiece.h"
#include "QRPowerRules.h"
#include "Blueprint/UserWidget.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ConfigCacheIni.h"
#include "Net/UnrealNetwork.h"

namespace QREyepieceLocal
{
	// The settings screen writes the switch here; without it the map is shown.
	const TCHAR* const Section = TEXT("/Script/QuietRiftEnigma.UserSettings");
	const TCHAR* const Key = TEXT("HudMap");
	constexpr int32 HudLayer = 9;           // under the rest of the HUD
	constexpr float TalkReachCm = 1000.0f;  // as far as AQRCharacter::DoColonistTalk allows

	static const FName& Item() { static const FName Id(UTF8_TO_TCHAR(QREyepiece::ItemId)); return Id; }
	static const FName& Lens() { static const FName Id(UTF8_TO_TCHAR(QREyepiece::LensId)); return Id; }

	static bool IsEngineer(const AQRNPCColonist* Who)
	{
		return Who && Who->bRecruited && !Who->IsColonistDead()
			&& (Who->ColonistRole == EQRNPCRole::Engineer || Who->Career.Specialty == EQRNPCRole::Engineer);
	}

	// With bWantLens the best one to look through, without it one that still
	// needs a lens. Null: none.
	static UQRItemInstance* Find(const AQRCharacter& Me, bool bWithoutLens, bool* bOutLens = nullptr)
	{
		UQRItemInstance* Best = nullptr;
		double Top = -1.0;
		if (!Me.Inventory) return nullptr;
		for (const TObjectPtr<UQRItemInstance>& Entry : Me.Inventory->Items)
		{
			UQRItemInstance* One = Entry.Get();
			if (!One || !One->IsValid() || One->Definition->ItemId != Item()) continue;
			const bool bLens = One->FittedParts.Contains(Lens());
			if (bWithoutLens && bLens) continue;
			const double Rank = QREyepiece::Rank(bLens, double(One->Durability));
			if (Rank <= Top) continue;
			Top = Rank;
			Best = One;
			if (bOutLens) *bOutLens = bLens;
		}
		return Best;
	}
}

UQREyepieceComponent::UQREyepieceComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 1.0f;
	SetIsReplicatedByDefault(true);
}

void UQREyepieceComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UQREyepieceComponent, State, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UQREyepieceComponent, Percent, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UQREyepieceComponent, bFilling, COND_OwnerOnly);
}

AQRCharacter* UQREyepieceComponent::Wearer() const
{
	return Cast<AQRCharacter>(GetOwner());
}

void UQREyepieceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AQRCharacter* Me = Wearer();
	if (!Me || !Me->IsPlayerControlled()) { TakeDown(); return; }
	if (Me->HasAuthority()) Tend(*Me);
	if (Me->IsLocallyControlled()) ShowOrHide(*Me);
}

void UQREyepieceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	TakeDown();
	Super::EndPlay(EndPlayReason);
}

// ── The host ──────────────────────────────────────

bool UQREyepieceComponent::NearPower() const
{
	const UQRPowerGridSubsystem* Grid = UQRPowerGridSubsystem::Get(this);
	const AActor* Me = GetOwner();
	if (!Grid || !Me) return false;
	for (const TWeakObjectPtr<AQRPowerPiece>& Entry : Grid->GetPieces())
	{
		const AQRPowerPiece* Piece = Entry.Get();
		if (Piece && Piece->GridState == uint8(QRPower::State::Powered)
			&& FVector::DistSquared(Piece->GetActorLocation(), Me->GetActorLocation()) < FMath::Square(QREyepiece::PlugCm))
		{
			return true;
		}
	}
	return false;
}

void UQREyepieceComponent::Tend(AQRCharacter& Me)
{
	using namespace QREyepiece;
	const AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	const double Hour = GM ? GM->GetTotalGameHours() : 0.0;
	const double Passed = LastHour < 0.0 ? 0.0 : Hour - LastHour;
	LastHour = Hour;
	const bool bFree = GM && GM->bCreativeMode;   // creative: no lens, no power needed

	bool bLens = false;
	UQRItemInstance* Piece = QREyepieceLocal::Find(Me, false, &bLens);
	if (Piece != Held.Get() || (Piece && !FMath::IsNearlyEqual(Piece->Durability, Written, 0.01f)))
	{
		// Another one, or somebody put a fresh cell in.
		Held = Piece;
		Written = Piece ? Piece->Durability : 0.0f;
		Charge = double(Written);
	}

	bFilling = Piece && bLens && !bFree && Charge < Full && NearPower();
	if (Piece && bLens && !bFree)
	{
		Charge = ChargeAfter(Charge, Passed, State == uint8(EState::On), bFilling);
		// The item is sent to its owner whenever this changes, so in steps.
		if (FMath::Abs(Charge - double(Written)) >= 0.5 || (Charge >= Full && Written < float(Full)))
		{
			Written = float(Charge);
			Piece->Durability = Written;
		}
	}

	const EState Was = EState(State);
	const EState Is = Now(Piece != nullptr, bLens || bFree, bFree ? Full : Charge, bWanted, Was);
	State = uint8(Is);
	Percent = uint8(FMath::Clamp(FMath::CeilToInt32(float(bFree ? Full : Charge)), 0, 100));
	if (const char* Line = Says(Was, Is)) Me.NotifyHUD(FText::FromString(UTF8_TO_TCHAR(Line)));
}

void UQREyepieceComponent::Server_Want_Implementation(bool bOn)
{
	bWanted = bOn;
}

// ── The engineer's part ─────────────────────────────

bool UQREyepieceComponent::CanAsk(const AQRNPCColonist* Who) const
{
	const AQRCharacter* Me = Wearer();
	return Me && QREyepieceLocal::IsEngineer(Who) && QREyepieceLocal::Find(*Me, true) != nullptr;
}

void UQREyepieceComponent::AskToFit(AQRNPCColonist* Who)
{
	AQRCharacter* Me = Wearer();
	if (!Me || !Who) return;
	if (Me->HasAuthority()) Fit(Who);
	else if (const int32 Number = Me->Inventory ? Me->Inventory->Ask(Who) : 0) Server_AskToFit(Number, Who);
}

void UQREyepieceComponent::Server_AskToFit_Implementation(int32 Number, AQRNPCColonist* Who)
{
	const AQRCharacter* Me = Wearer();
	if (!Me || !Me->Inventory || !Me->Inventory->Accept(Number)) return;
	Fit(Who);
}

void UQREyepieceComponent::Fit(AQRNPCColonist* Who)
{
	AQRCharacter* Me = Wearer();
	if (!Me || !Me->Inventory || !QREyepieceLocal::IsEngineer(Who)
		|| FVector::Dist(Who->GetActorLocation(), Me->GetActorLocation()) > QREyepieceLocal::TalkReachCm) return;
	UQRItemInstance* Piece = QREyepieceLocal::Find(*Me, true);
	if (!Piece)
	{
		Me->ReplyFrom(Who, NSLOCTEXT("QR", "EyeNone", "\"You have no eyepiece on you that needs a lens.\""));
		return;
	}
	if (!Me->Inventory->TryRemoveItem(QREyepieceLocal::Lens(), 1))
	{
		Me->ReplyFrom(Who, NSLOCTEXT("QR", "EyeBring", "\"I can do that. Bring me an Optic Lens and I will grind it to your eye.\""));
		return;
	}
	Piece->FittedParts.AddUnique(QREyepieceLocal::Lens());
	Me->Inventory->OnInventoryChanged.Broadcast();
	Tend(*Me);
	Me->ReplyFrom(Who, NSLOCTEXT("QR", "EyeDone",
		"\"There. It shows the map you drew, nothing more. When it runs dry, stand by anything that has power.\""));
}

// ── The wearer's machine ────────────────────────────

void UQREyepieceComponent::ShowOrHide(AQRCharacter& Me)
{
	bool bOn = true;
	if (GConfig) GConfig->GetBool(QREyepieceLocal::Section, QREyepieceLocal::Key, bOn, GGameUserSettingsIni);
	if (bOn != bTold)
	{
		bTold = bOn;
		if (Me.HasAuthority()) bWanted = bOn;
		else Server_Want(bOn);
	}
	if (!bOn || State != uint8(QREyepiece::EState::On)) { TakeDown(); return; }
	if (!Sheet)
	{
		APlayerController* PC = Cast<APlayerController>(Me.GetController());
		Sheet = PC ? CreateWidget<UQRMapCornerWidget>(PC, UQRMapCornerWidget::StaticClass()) : nullptr;
		if (Sheet) Sheet->AddToViewport(QREyepieceLocal::HudLayer);
	}
	if (Sheet) Sheet->ShowCharge(Percent, bFilling);
}

void UQREyepieceComponent::TakeDown()
{
	if (!Sheet) return;
	Sheet->RemoveFromParent();
	Sheet = nullptr;
}
