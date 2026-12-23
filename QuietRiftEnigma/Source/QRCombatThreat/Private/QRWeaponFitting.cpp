// Attachments, kinds of rounds and timed jam clearing for UQRWeaponComponent.
// Rules (what fits where, what each part and arrow does) are in
// QRArmoryRules.h; this file is the engine side.

#include "QRWeaponComponent.h"
#include "QRArmoryRules.h"
#include "QRArrowFieldRules.h"
#include "QRArmoryIds.h"
#include "QRCartridgeRules.h"
#include "QRItemInstance.h"
#include "QRItemDefinition.h"
#include "QRInventoryComponent.h"
#include "QRSurvivalComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "Engine/HitResult.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include <vector>
#include "UObject/Package.h"

FOnQRArrowLanded UQRWeaponComponent::OnArrowLanded;

namespace QRWeaponFittingDetail
{
	FText ItemName(FName ItemId)
	{
		const UQRItemDefinition* Def = UQRItemDefinition::FindById(ItemId);
		return (Def && !Def->DisplayName.IsEmpty()) ? Def->DisplayName : FText::FromName(ItemId);
	}

	FText SlotName(EQRAttachSlot AttachSlot)
	{
		switch (AttachSlot)
		{
		case EQRAttachSlot::Muzzle:      return NSLOCTEXT("QR", "SlotMuzzle", "muzzle");
		case EQRAttachSlot::Underbarrel: return NSLOCTEXT("QR", "SlotUnder", "underbarrel");
		case EQRAttachSlot::Stock:       return NSLOCTEXT("QR", "SlotStock", "stock");
		case EQRAttachSlot::Magazine:    return NSLOCTEXT("QR", "SlotMag", "magazine");
		case EQRAttachSlot::Optic:       return NSLOCTEXT("QR", "SlotOptic", "optic");
		default:                         return FText::GetEmpty();
		}
	}

	// The gun's fitted ids as the rules read them.
	std::vector<std::string> RuleIds(const TArray<FName>& Ids)
	{
		std::vector<std::string> Out;
		Out.reserve(Ids.Num());
		for (const FName& Id : Ids) Out.push_back(QRRuleId(Id));
		return Out;
	}
}

// ── Attachments ─────────────────────────────────────────────────────

EQRAttachSlot UQRWeaponComponent::SlotOfPart(FName PartId)
{
	return static_cast<EQRAttachSlot>(QRArmoryRules::PartFor(QRRuleId(PartId)).Slot);
}

FName UQRWeaponComponent::GetFittedPart(const UQRItemInstance* Gun, EQRAttachSlot AttachSlot)
{
	if (!Gun || AttachSlot == EQRAttachSlot::None) return NAME_None;
	for (const FName& Fitted : Gun->FittedParts)
	{
		if (SlotOfPart(Fitted) == AttachSlot) return Fitted;
	}
	return NAME_None;
}

bool UQRWeaponComponent::GunHasSlot(FName WeaponId, EQRAttachSlot AttachSlot)
{
	if (AttachSlot == EQRAttachSlot::None) return false;
	return (QRArmoryRules::GunFor(QRRuleId(WeaponId)).Slots
		& QRArmoryRules::Bit(static_cast<QRArmoryRules::ESlot>(AttachSlot))) != 0;
}

bool UQRWeaponComponent::CarriesItem(const UQRItemInstance* Item) const
{
	const AActor* Holder = GetOwner();
	const UQRInventoryComponent* Inv = Holder ? Holder->FindComponentByClass<UQRInventoryComponent>() : nullptr;
	if (!Inv || !Item) return false;
	return Inv->HandSlot == Item || Inv->OffhandSlot == Item || Inv->Items.Contains(Item);
}

bool UQRWeaponComponent::CanFit(const UQRItemInstance* Gun, const UQRItemInstance* Part, FText& OutReason) const
{
	OutReason = FText::GetEmpty();
	if (!Gun || !Part || !Gun->Definition || !Part->Definition || !Gun->IsValid() || !Part->IsValid()
		|| !CarriesItem(Gun) || !CarriesItem(Part))
	{
		OutReason = NSLOCTEXT("QR", "FitNotCarried", "You need both the weapon and the part in your pack.");
		return false;
	}
	const FName GunId  = Gun->Definition->ItemId;
	const FName PartId = Part->Definition->ItemId;
	const FText PartName = QRWeaponFittingDetail::ItemName(PartId);
	const FText GunName  = QRWeaponFittingDetail::ItemName(GunId);
	switch (QRArmoryRules::CanFit(QRRuleId(GunId), QRRuleId(PartId), QRWeaponFittingDetail::RuleIds(Gun->FittedParts)))
	{
	case QRArmoryRules::EFit::Ok:
		return true;
	case QRArmoryRules::EFit::NotAPart:
		OutReason = FText::Format(NSLOCTEXT("QR", "FitNotPart", "The {0} is not a weapon attachment."), PartName);
		return false;
	case QRArmoryRules::EFit::NoSlotOnGun:
		OutReason = FText::Format(NSLOCTEXT("QR", "FitNoSlot", "The {0} has no {1} mount."), GunName,
			QRWeaponFittingDetail::SlotName(SlotOfPart(PartId)));
		return false;
	case QRArmoryRules::EFit::SlotTaken:
		OutReason = FText::Format(NSLOCTEXT("QR", "FitTaken", "Take the {0} off the {1} first."),
			QRWeaponFittingDetail::ItemName(GetFittedPart(Gun, SlotOfPart(PartId))), GunName);
		return false;
	case QRArmoryRules::EFit::ZoomTooStrong:
		OutReason = FText::Format(NSLOCTEXT("QR", "FitZoom", "The {0} is too much scope for the {1}."), PartName, GunName);
		return false;
	}
	return false;
}

UQRInventoryComponent* UQRWeaponComponent::Pack() const
{
	return GetOwner() ? GetOwner()->FindComponentByClass<UQRInventoryComponent>() : nullptr;
}

void UQRWeaponComponent::RequestFit(UQRItemInstance* Gun, UQRItemInstance* Part)
{
	const AActor* Holder = GetOwner();
	UQRInventoryComponent* Mine = Pack();
	if (Holder && Holder->HasAuthority()) DoFit(Gun, Part);
	else if (const int32 Number = Mine ? Mine->Ask(Gun) : 0) Server_Fit(Number, Gun, Part);
}

void UQRWeaponComponent::RequestUnfit(UQRItemInstance* Gun, EQRAttachSlot AttachSlot)
{
	const AActor* Holder = GetOwner();
	UQRInventoryComponent* Mine = Pack();
	if (Holder && Holder->HasAuthority()) DoUnfit(Gun, AttachSlot);
	else if (const int32 Number = Mine ? Mine->Ask(Gun) : 0) Server_Unfit(Number, Gun, AttachSlot);
}

void UQRWeaponComponent::Server_Fit_Implementation(int32 Number, UQRItemInstance* Gun, UQRItemInstance* Part)
{
	UQRInventoryComponent* Mine = Pack();
	if (Mine && Mine->Accept(Number)) DoFit(Gun, Part);
}

void UQRWeaponComponent::Server_Unfit_Implementation(int32 Number, UQRItemInstance* Gun, EQRAttachSlot AttachSlot)
{
	UQRInventoryComponent* Mine = Pack();
	if (Mine && Mine->Accept(Number)) DoUnfit(Gun, AttachSlot);
}

void UQRWeaponComponent::DoFit(UQRItemInstance* Gun, UQRItemInstance* Part)
{
	AActor* Holder = GetOwner();
	UQRInventoryComponent* Inv = Holder ? Holder->FindComponentByClass<UQRInventoryComponent>() : nullptr;
	FText Reason;
	// CanFit also proves both items are this owner's: the pointers came
	// from a client.
	if (!Inv || !CanFit(Gun, Part, Reason))
	{
		if (!Reason.IsEmpty()) Notice(Reason);
		return;
	}
	const FName PartId = Part->Definition->ItemId;
	if (!Inv->ConsumeInstance(Part, 1)) return;
	Gun->FittedParts.Add(PartId);
	if (Gun == BoundItem.Get())
	{
		BindItemInstance(Gun);   // the gun in hand changes at once
		OnAmmoChanged.Broadcast(CurrentAmmo);
	}
	Inv->OnInventoryChanged.Broadcast();
	Notice(FText::Format(NSLOCTEXT("QR", "FitDone", "Fitted the {0} to the {1}."),
		QRWeaponFittingDetail::ItemName(PartId), QRWeaponFittingDetail::ItemName(Gun->Definition->ItemId)));
}

void UQRWeaponComponent::DoUnfit(UQRItemInstance* Gun, EQRAttachSlot AttachSlot)
{
	AActor* Holder = GetOwner();
	UQRInventoryComponent* Inv = Holder ? Holder->FindComponentByClass<UQRInventoryComponent>() : nullptr;
	if (!Inv || !Gun || !Gun->Definition || !CarriesItem(Gun)) return;
	const FName PartId = GetFittedPart(Gun, AttachSlot);
	if (PartId.IsNone()) return;

	// A longer magazine comes off: the rounds that no longer fit go back to
	// the pack as the kind they are. The gun may lie in the pack, so what it
	// holds without the part is read off a weapon set up as this gun.
	const bool bHeld = Gun == BoundItem.Get();
	const int32 Place = Gun->FittedParts.Find(PartId);
	Gun->FittedParts.RemoveAt(Place);
	UQRWeaponComponent* Bare = NewObject<UQRWeaponComponent>(GetTransientPackage());
	Bare->ConfigureForWeaponId(Gun->Definition->ItemId);
	Bare->BindItemInstance(Gun);
	const int32 Extra = FMath::Max(0, (bHeld ? CurrentAmmo : Gun->LoadedRounds) - Bare->MagazineCapacity);
	const FName RoundId = Bare->GetReloadAmmoId();
	const bool bFree = bHeld ? IsAmmoFree() : RoundId.IsNone();
	const UQRItemDefinition* RoundDef = Extra > 0 && !bFree ? UQRItemDefinition::FindById(RoundId) : nullptr;
	const int32 Left = RoundDef ? Inv->AddLoad(RoundDef, Extra, Bare->LoadedAs) : 0;

	const UQRItemDefinition* PartDef = UQRItemDefinition::FindById(PartId);
	int32 Remainder = 0;
	if (Left > 0 || !PartDef || Inv->TryAddByDefinition(PartDef, 1, Remainder) != EQRInventoryResult::Success || Remainder > 0)
	{
		// All of it or none.
		if (RoundDef && Extra > Left) Inv->TakeLoad(RoundId, Bare->LoadedAs, Extra - Left);
		Gun->FittedParts.Insert(PartId, Place);
		Notice(Left > 0 ? NSLOCTEXT("QR", "UnfitNoRoomRounds", "No room in your pack for the rounds that come out with it.")
			: NSLOCTEXT("QR", "UnfitNoRoom", "No room in your pack for that part."));
		return;
	}
	if (Extra > 0) Gun->LoadedRounds = Bare->MagazineCapacity;
	if (bHeld)
	{
		BindItemInstance(Gun);
		if (Extra > 0) CurrentAmmo = MagazineCapacity;
		OnAmmoChanged.Broadcast(CurrentAmmo);
	}
	Inv->OnInventoryChanged.Broadcast();
	Notice(FText::Format(NSLOCTEXT("QR", "UnfitDone", "Took the {0} off the {1}."),
		QRWeaponFittingDetail::ItemName(PartId), QRWeaponFittingDetail::ItemName(Gun->Definition->ItemId)));
}

void UQRWeaponComponent::ApplyFittedParts()
{
	// Only parts this weapon has a slot for count (the list can briefly be
	// the previous gun's).
	const std::string GunId = QRRuleId(WeaponItemId);
	const QRArmoryRules::FGun Gun = QRArmoryRules::GunFor(GunId);
	QRArmoryRules::FMods Mods;
	LoadedAs = NAME_None;
	for (const FName& PartId : ActiveParts)
	{
		if (UQRItemInstance::IsLoadWord(PartId)) LoadedAs = PartId;
		const std::string Part = QRRuleId(PartId);
		const QRArmoryRules::FPart Row = QRArmoryRules::PartFor(Part);
		if (Row.Slot == QRArmoryRules::ESlot::None || !(Gun.Slots & QRArmoryRules::Bit(Row.Slot))
			|| Row.Zoom > Gun.MaxZoom) continue;
		QRArmoryRules::Add(Mods, Part);
	}
	RecoilPitch          = BareRecoilPitch * Mods.KickV;
	RecoilYawRandomRange = FMath::Max(BareRecoilYaw, 0.0f) * Mods.KickH;
	MagazineCapacity     = QRArmoryRules::MagSize(BareMagazine, Mods.Mag);
	ReloadTimeSeconds    = BareReload * Mods.Reload;
	PartSpreadMult       = Mods.Spread;
	PartAimSpreadMult    = Mods.AimSpread;
	PartNoiseMult        = Mods.Noise;
	PartZoom             = FMath::Max(Mods.Zoom, Gun.BuiltInZoom);
	bPartOptic           = Mods.bOptic;
	AimSeconds           = QRArmoryRules::AimSeconds(GunId) + Mods.AimAdd;
	const AActor* Holder = GetOwner();
	if (Holder && Holder->HasAuthority()) bHasSuppressor = Mods.bSuppressed;
}

void UQRWeaponComponent::OnRep_ActiveParts()
{
	ApplyFittedParts();
	OnAmmoChanged.Broadcast(CurrentAmmo);   // the magazine size may have changed
}

float UQRWeaponComponent::GetNoiseRadiusMeters() const
{
	return IsFirearm() ? FireNoiseRadiusMeters * PartNoiseMult * QRArmoryRules::RoundFor(QRRuleId(GetReloadAmmoId())).Noise : 0.0f;
}

void UQRWeaponComponent::GetScopeView(bool& bOutScope, float& OutZoomMultiplier) const
{
	const bool bHeld = WeaponState != EQRWeaponState::Holstered && UsesAmmo();
	bOutScope = bHeld && PartZoom >= 4.0f;
	OutZoomMultiplier = bOutScope ? QRArmoryRules::ScopeViewMultiplier(PartZoom) : 1.0f;
}

void UQRWeaponComponent::Notice(const FText& Message)
{
	if (Message.IsEmpty()) return;
	const APawn* Holder = Cast<APawn>(GetOwner());
	if (Holder && Holder->HasAuthority() && !Holder->IsLocallyControlled() && Holder->GetController())
	{
		Client_Notice(Message);
		return;
	}
	OnWeaponNotice.Broadcast(Message);
}

void UQRWeaponComponent::Client_Notice_Implementation(const FText& Message)
{
	OnWeaponNotice.Broadcast(Message);
}

// ── Kinds of arrows, bolts and rounds ───────────────────────────────

namespace QRWeaponKinds
{
	static FName Id(FName Kind)
	{
		return FName(ANSI_TO_TCHAR(std::string(QRCartridge::IdOfKey(QRRuleId(Kind))).c_str()));
	}
	static FName Load(FName Kind)
	{
		const QRCartridge::ELoad How = QRCartridge::LoadOfKey(QRRuleId(Kind));
		return How == QRCartridge::ELoad::Good ? FName(NAME_None) : FName(QRCartridge::WordOf(How).data());
	}
	static FName Make(FName RoundId, FName Load)
	{
		return FName(ANSI_TO_TCHAR(QRCartridge::KeyOf(QRRuleId(RoundId), QRCartridge::LoadOf(QRRuleId(Load))).c_str()));
	}
}

FName UQRWeaponComponent::GetLoadedKind() const
{
	const FName Id = GetReloadAmmoId();
	return Id.IsNone() || !UsesAmmo() ? FName(NAME_None) : QRWeaponKinds::Make(Id, LoadedAs);
}

FName UQRWeaponComponent::KindOf(const UQRItemInstance* Rounds)
{
	return Rounds && Rounds->Definition ? QRWeaponKinds::Make(Rounds->Definition->ItemId, Rounds->GetLoad()) : FName(NAME_None);
}

FText UQRWeaponComponent::KindName(FName AmmoKind)
{
	const FText Name = QRWeaponFittingDetail::ItemName(QRWeaponKinds::Id(AmmoKind));
	const QRCartridge::ELoad Load = QRCartridge::LoadOfKey(QRRuleId(AmmoKind));
	return Load == QRCartridge::ELoad::Good ? Name
		: FText::FromString(FString(ANSI_TO_TCHAR(QRCartridge::Adjective(Load))) + TEXT(" ") + Name.ToString());
}

FText UQRWeaponComponent::GetKindNote() const
{
	const FName Id = GetReloadAmmoId();
	if (Id.IsNone() || !UsesAmmo()) return FText::GetEmpty();
	if (WeaponType == EQRWeaponType::Bow || Id != AmmoItemId) return KindName(GetLoadedKind());
	return FText::FromString(ANSI_TO_TCHAR(QRCartridge::Adjective(QRCartridge::LoadOf(QRRuleId(LoadedAs)))));
}

int32 UQRWeaponComponent::CountKind(FName AmmoKind) const
{
	const AActor* Holder = GetOwner();
	const UQRInventoryComponent* Inv = Holder ? Holder->FindComponentByClass<UQRInventoryComponent>() : nullptr;
	return Inv && !AmmoKind.IsNone() ? Inv->CountLoad(QRWeaponKinds::Id(AmmoKind), QRWeaponKinds::Load(AmmoKind)) : 0;
}

void UQRWeaponComponent::GetCarriedAmmoTypes(TArray<FName>& OutAmmoKinds) const
{
	OutAmmoKinds.Reset();
	if (!UsesAmmo() || AmmoItemId.IsNone()) return;
	const AActor* Holder = GetOwner();
	const UQRInventoryComponent* Inv = Holder ? Holder->FindComponentByClass<UQRInventoryComponent>() : nullptr;
	if (!Inv) return;
	const std::string OwnId = QRRuleId(AmmoItemId);
	for (const UQRItemInstance* Item : Inv->Items)
	{
		if (!Item || !Item->IsValid()) continue;
		const FName Id = Item->Definition->ItemId;
		if (QRArmoryRules::SameFamily(OwnId, QRRuleId(Id))) OutAmmoKinds.AddUnique(KindOf(Item));
	}
	// The plain one first, then good, rough and match, the rest by name, so a
	// "next kind" key is stable.
	OutAmmoKinds.Sort([&OwnId](const FName& A, const FName& B)
	{
		const std::string KeyA = QRRuleId(A), KeyB = QRRuleId(B);
		const int PlaceA = QRCartridge::Order(QRCartridge::IdOfKey(KeyA) == OwnId, QRCartridge::LoadOfKey(KeyA));
		const int PlaceB = QRCartridge::Order(QRCartridge::IdOfKey(KeyB) == OwnId, QRCartridge::LoadOfKey(KeyB));
		return PlaceA != PlaceB ? PlaceA < PlaceB : A.LexicalLess(B);
	});
}

FName UQRWeaponComponent::NextKind() const
{
	if (WeaponType == EQRWeaponType::Bow) return NAME_None;
	TArray<FName> Kinds;
	GetCarriedAmmoTypes(Kinds);
	Kinds.Remove(GetLoadedKind());
	return Kinds.Num() > 0 ? Kinds[0] : FName(NAME_None);
}

void UQRWeaponComponent::SetKind(FName AmmoKind)
{
	const FName Id = QRWeaponKinds::Id(AmmoKind);
	const FName Load = QRWeaponKinds::Load(AmmoKind);
	EquippedAmmoItemId = Id == AmmoItemId ? FName(NAME_None) : Id;
	if (UQRItemInstance* Gun = BoundItem.Get())
	{
		// The choice stays with this weapon (saved with it).
		const std::string OwnId = QRRuleId(AmmoItemId);
		Gun->FittedParts.RemoveAll([&OwnId](const FName& Fitted) { return QRArmoryRules::SameFamily(OwnId, QRRuleId(Fitted)); });
		if (!EquippedAmmoItemId.IsNone()) Gun->FittedParts.Add(EquippedAmmoItemId);
		Gun->SetLoad(Load);
	}
	ActiveParts.RemoveAll([](const FName& Part) { return UQRItemInstance::IsLoadWord(Part); });
	if (!Load.IsNone()) ActiveParts.Add(Load);
	ApplyFittedParts();
}

bool UQRWeaponComponent::ReachForRounds()
{
	UQRInventoryComponent* Mine = Pack();
	const FName Kind = GetLoadedKind();
	UQRItemInstance* Deep = Mine && !IsAmmoFree()
		? Mine->DeepRounds(QRWeaponKinds::Id(Kind), QRWeaponKinds::Load(Kind)) : nullptr;
	if (!Deep) return false;
	Mine->ReachFor(Deep, [this]
	{
		TGuardValue<bool> Got(bRoundsOut, true);
		TGuardValue<bool> Loose(bLooseOnly, true);
		BeginReload();
	});
	return true;
}

void UQRWeaponComponent::RequestLoadAmmo(FName AmmoKind)
{
	const AActor* Holder = GetOwner();
	UQRInventoryComponent* Mine = Pack();
	if (Holder && Holder->HasAuthority()) DoLoadAmmo(AmmoKind, true);
	else if (const int32 Number = Mine ? Mine->Ask(nullptr) : 0) Server_LoadAmmo(Number, AmmoKind);
}

void UQRWeaponComponent::Server_LoadAmmo_Implementation(int32 Number, FName AmmoKind)
{
	UQRInventoryComponent* Mine = Pack();
	if (Mine && Mine->Accept(Number)) DoLoadAmmo(AmmoKind, true);
}

void UQRWeaponComponent::DoLoadAmmo(FName AmmoKind, bool bSayIt)
{
	AActor* Holder = GetOwner();
	UQRInventoryComponent* Inv = Holder ? Holder->FindComponentByClass<UQRInventoryComponent>() : nullptr;
	if (!UsesAmmo() || AmmoItemId.IsNone() || AmmoKind.IsNone() || !Inv
		|| WeaponState == EQRWeaponState::Holstered) return;
	if (!QRArmoryRules::SameFamily(QRRuleId(AmmoItemId), QRRuleId(QRWeaponKinds::Id(AmmoKind))))
	{
		if (bSayIt) Notice(FText::Format(NSLOCTEXT("QR", "AmmoWrongKind", "{0} will not go on this."), KindName(AmmoKind)));
		return;
	}
	if (AmmoKind == GetLoadedKind()) return;
	if (bIsJammed)
	{
		if (bSayIt) Notice(NSLOCTEXT("QR", "AmmoJamFirst", "Clear the jam first."));
		return;
	}
	const bool bFree = IsAmmoFree();
	if (!bFree && CountKind(AmmoKind) <= 0)
	{
		if (bSayIt) Notice(FText::Format(NSLOCTEXT("QR", "AmmoNone", "No {0}."), KindName(AmmoKind)));
		return;
	}

	// What is on the string or in the magazine goes back in the pack, all of
	// it or none.
	CancelReload();
	if (!bFree && CurrentAmmo > 0)
	{
		const FName OldId = GetReloadAmmoId();
		const int32 Left = Inv->AddLoad(UQRItemDefinition::FindById(OldId), CurrentAmmo, LoadedAs);
		if (Left > 0)
		{
			Inv->TakeLoad(OldId, LoadedAs, CurrentAmmo - Left);
			if (bSayIt) Notice(NSLOCTEXT("QR", "AmmoNoRoom", "No room in your pack for what is loaded now."));
			return;
		}
		CurrentAmmo = 0;
	}

	SetKind(AmmoKind);
	if (bFree)
	{
		CurrentAmmo = MagazineCapacity;
		WeaponState = EQRWeaponState::Ready;
	}
	else
	{
		if (UQRItemInstance* Gun = BoundItem.Get()) Gun->LoadedRounds = 0;
		WeaponState = EQRWeaponState::Empty;
		TGuardValue<bool> Loose(bLooseOnly, true);
		BeginReload();
	}
	OnAmmoChanged.Broadcast(CurrentAmmo);
	if (bSayIt) Notice(FText::Format(WeaponType == EQRWeaponType::Bow ? NSLOCTEXT("QR", "AmmoNocked", "{0} ready.")
		: NSLOCTEXT("QR", "AmmoNextKind", "Loading {0}."), KindName(AmmoKind)));
}

void UQRWeaponComponent::ApplyArrowHit(AActor* HitActor, const FHitResult& Hit)
{
	if (!HitActor) return;
	const FName ShotId = GetReloadAmmoId();
	const QRArmoryRules::FArrow Arrow = QRArmoryRules::ArrowFor(QRRuleId(ShotId));

	// Blast: everything near the point, the shooter included. The thing
	// struck already took the arrow itself.
	if (Arrow.RadiusCm > 0.0f)
	{
		AActor* Shooter = GetOwner();
		const float Blast = BaseDamage * 0.75f;
		TArray<AActor*> Skip;
		Skip.Add(HitActor);
		// Off the surface: from the exact impact point the blast's own
		// line of sight can end in the ground it landed on.
		const FVector Centre = FVector(Hit.ImpactPoint) + FVector(Hit.ImpactNormal) * 15.0f;
		UGameplayStatics::ApplyRadialDamageWithFalloff(this, Blast, Blast * 0.25f, Centre,
			Arrow.RadiusCm / 3.0f, Arrow.RadiusCm, 1.0f, nullptr, Skip, Shooter,
			Shooter ? Shooter->GetInstigatorController() : nullptr);
		Multicast_ArrowFX(Hit.ImpactPoint, 1, nullptr, 0.0f);
	}
	if (Arrow.MarkSeconds > 0.0f && Cast<APawn>(HitActor))
	{
		Multicast_ArrowFX(Hit.ImpactPoint, 2, HitActor, Arrow.MarkSeconds);
	}
	else if (Arrow.MarkSeconds > 0.0f && HitActor->FindComponentByClass<UQRSurvivalComponent>())
	{
		Multicast_ArrowFX(Hit.ImpactPoint, 2, HitActor, Arrow.MarkSeconds);
	}
	OnArrowLanded.Broadcast(this, HitActor, Hit, ShotId);
}

void UQRWeaponComponent::ShowArrow(const FVector& Point, uint8 Kind, AActor* Target, float Seconds)
{
	if (GetOwner() && GetOwner()->HasAuthority()) Multicast_ArrowFX(Point, Kind, Target, Seconds);
}

void UQRWeaponComponent::Multicast_ArrowFX_Implementation(FVector_NetQuantize Point, uint8 Kind, AActor* Target, float Seconds)
{
	UWorld* W = GetWorld();
	if (!W || W->GetNetMode() == NM_DedicatedServer) return;

	// A short-lived holder carries the light, so it cleans itself up.
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (Kind == 1)
	{
		static TWeakObjectPtr<USoundBase> Bang;
		static bool bNoBang = false;
		if (!Bang.IsValid() && !bNoBang)
		{
			Bang = LoadObject<USoundBase>(nullptr,
				TEXT("/Game/Free_Sounds_Pack/cue/Explosion_Medium_2-1_Cue.Explosion_Medium_2-1_Cue"), nullptr,
				LOAD_NoWarn | LOAD_Quiet);
			bNoBang = !Bang.IsValid();
		}
		if (Bang.IsValid()) UGameplayStatics::PlaySoundAtLocation(this, Bang.Get(), Point);
		if (AActor* Flash = W->SpawnActor<AActor>(AActor::StaticClass(), FVector(Point), FRotator::ZeroRotator, SP))
		{
			UPointLightComponent* Light = NewObject<UPointLightComponent>(Flash);
			Flash->SetRootComponent(Light);
			Light->RegisterComponent();
			Light->SetWorldLocation(FVector(Point) + FVector(0.0f, 0.0f, 40.0f));
			Light->SetIntensity(60000.0f);
			Light->SetAttenuationRadius(900.0f);
			Light->SetLightColor(FLinearColor(1.0f, 0.62f, 0.25f));
			Light->SetCastShadows(false);
			Flash->SetLifeSpan(0.18f);
		}
	}
	else if (Kind == 2 && Target && Target->GetRootComponent())
	{
		// The tracker: a small red glow that rides the target, seen in the
		// dark and through brush.
		if (AActor* Tag = W->SpawnActor<AActor>(AActor::StaticClass(), Target->GetActorLocation(), FRotator::ZeroRotator, SP))
		{
			UPointLightComponent* Light = NewObject<UPointLightComponent>(Tag);
			Tag->SetRootComponent(Light);
			Light->RegisterComponent();
			Light->SetIntensity(2500.0f);
			Light->SetAttenuationRadius(450.0f);
			Light->SetLightColor(FLinearColor(1.0f, 0.08f, 0.05f));
			Light->SetCastShadows(false);
			Tag->AttachToComponent(Target->GetRootComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
			Tag->SetActorRelativeLocation(FVector(0.0f, 0.0f, 60.0f));
			Tag->SetLifeSpan(FMath::Clamp(Seconds, 1.0f, 600.0f));
		}
	}
	else if (Kind == 3)
	{
		// EMP: a short cold flash, wide and flat, and a falling tone.
		if (USoundBase* Zap = LoadObject<USoundBase>(nullptr,
			TEXT("/Game/Free_Sounds_Pack/cue/Sci-Fi_Interface_8-1_Cue.Sci-Fi_Interface_8-1_Cue"), nullptr, LOAD_NoWarn | LOAD_Quiet))
			UGameplayStatics::PlaySoundAtLocation(this, Zap, Point, 1.0f, 0.55f);
		if (AActor* Flash = W->SpawnActor<AActor>(AActor::StaticClass(), FVector(Point), FRotator::ZeroRotator, SP))
		{
			UPointLightComponent* Light = NewObject<UPointLightComponent>(Flash);
			Flash->SetRootComponent(Light);
			Light->RegisterComponent();
			Light->SetWorldLocation(FVector(Point) + FVector(0.0f, 0.0f, 60.0f));
			Light->SetIntensity(30000.0f);
			Light->SetAttenuationRadius(QRField::SurgeCm);
			Light->SetLightColor(FLinearColor(0.45f, 0.65f, 1.0f));
			Light->SetCastShadows(false);
			Flash->SetLifeSpan(0.25f);
		}
	}
	else if (Kind == 4 && Target && Target->GetRootComponent())
	{
		// Frost: a pale glow that stays on the body as long as the cold does.
		if (AActor* Rime = W->SpawnActor<AActor>(AActor::StaticClass(), Target->GetActorLocation(), FRotator::ZeroRotator, SP))
		{
			UPointLightComponent* Light = NewObject<UPointLightComponent>(Rime);
			Rime->SetRootComponent(Light);
			Light->RegisterComponent();
			Light->SetIntensity(1200.0f);
			Light->SetAttenuationRadius(260.0f);
			Light->SetLightColor(FLinearColor(0.6f, 0.85f, 1.0f));
			Light->SetCastShadows(false);
			Rime->AttachToComponent(Target->GetRootComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
			Rime->SetActorRelativeLocation(FVector(0.0f, 0.0f, 30.0f));
			Rime->SetLifeSpan(FMath::Clamp(Seconds, 1.0f, 60.0f));
		}
	}
}

// ── Jam clearing ────────────────────────────────────────────────────

float UQRWeaponComponent::BeginClearJam()
{
	UWorld* W = GetWorld();
	if (!bIsJammed && WeaponState != EQRWeaponState::Jammed) return 0.0f;
	if (!W || MalfunctionClearSeconds <= 0.05f)
	{
		ClearJam();
		return 0.0f;
	}
	FTimerManager& Timers = W->GetTimerManager();
	if (!Timers.IsTimerActive(JamTimerHandle))
	{
		bClearingJam = true;
		Timers.SetTimer(JamTimerHandle, this, &UQRWeaponComponent::HandleJamCleared, MalfunctionClearSeconds, false);
		if (IsFirearm()) Multicast_PlayReloadFX();   // the rack of the slide
		OnAmmoChanged.Broadcast(CurrentAmmo);        // the readout says so
	}
	return FMath::Max(0.0f, Timers.GetTimerRemaining(JamTimerHandle));
}

void UQRWeaponComponent::HandleJamCleared()
{
	ClearJam();
	Notice(FoulingFactor > 0.30f
		? NSLOCTEXT("QR", "JamClearedFouledTimed", "Jam cleared. This gun is fouled: use a Gun Cleaning Kit.")
		: NSLOCTEXT("QR", "JamClearedTimed", "Jam cleared."));
}
