// Spare magazines for UQRWeaponComponent: which one a reload takes, the swap,
// filling and emptying one by hand. Rules and numbers: QRMagazineRules.h.

#include "QRWeaponComponent.h"
#include "QRArmoryIds.h"
#include "QRArmoryRules.h"
#include "QRCartridgeRules.h"
#include "QRInventoryComponent.h"
#include "QRItemCatalog.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMagazineRules.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"

namespace QRWeaponMagazine
{
	// The key of what is in it, as UQRWeaponComponent::KindOf writes it for a stack.
	static FName KindIn(const UQRItemInstance& Magazine)
	{
		return FName(ANSI_TO_TCHAR(QRCartridge::KeyOf(QRRuleId(Magazine.RoundsOf()),
			QRCartridge::LoadOf(QRRuleId(Magazine.GetLoad()))).c_str()));
	}
	static FName IdOf(FName Kind)
	{
		return FName(ANSI_TO_TCHAR(std::string(QRCartridge::IdOfKey(QRRuleId(Kind))).c_str()));
	}
	static FName LoadOf(FName Kind)
	{
		const QRCartridge::ELoad How = QRCartridge::LoadOfKey(QRRuleId(Kind));
		return How == QRCartridge::ELoad::Good ? FName(NAME_None) : FName(QRCartridge::WordOf(How).data());
	}
	static const QRMag::FKind* Of(const UQRItemInstance* Item)
	{
		return Item && Item->IsValid() ? QRMag::Find(QRRuleId(Item->Definition->ItemId)) : nullptr;
	}
	template <typename FEach>
	static void ForEach(const UQRInventoryComponent& Pack, const QRMag::FKind& Kind, FEach Each)
	{
		for (UQRItemInstance* Held : {Pack.HandSlot.Get(), Pack.OffhandSlot.Get()}) if (Of(Held) == &Kind) Each(Held);
		for (UQRItemInstance* Item : Pack.Items) if (Of(Item) == &Kind) Each(Item);
	}
}

UQRItemInstance* UQRWeaponComponent::FindSpare() const
{
	const UQRInventoryComponent* Mine = Pack();
	const QRMag::FKind* Kind = IsFirearm() ? QRMag::ForRound(QRRuleId(AmmoItemId)) : nullptr;
	if (!Mine || !Kind) return nullptr;
	const FName Now = GetLoadedKind();
	const bool bLoose = CountKind(Now) > 0;
	UQRItemInstance* Best = nullptr;
	double BestWorth = 0.0;
	QRWeaponMagazine::ForEach(*Mine, *Kind, [&](UQRItemInstance* Item)
	{
		const int32 Inside = Item->RoundsInside();
		if (!QRMag::Helps(*Kind, Inside, CurrentAmmo, bLoose)) return;
		const double Worth = QRMag::Worth(*Kind, Inside, Mine->ReachSeconds(Item) <= 0.0f, QRWeaponMagazine::KindIn(*Item) == Now);
		if (Worth <= BestWorth) return;
		Best = Item;
		BestWorth = Worth;
	});
	return Best;
}

int32 UQRWeaponComponent::CountSpareMagazines(int32& OutRounds) const
{
	OutRounds = 0;
	const UQRInventoryComponent* Mine = Pack();
	const QRMag::FKind* Kind = IsFirearm() ? QRMag::ForRound(QRRuleId(AmmoItemId)) : nullptr;
	if (!Mine || !Kind) return 0;
	int32 Many = 0;
	QRWeaponMagazine::ForEach(*Mine, *Kind, [&](const UQRItemInstance* Item)
	{
		const int32 Inside = Item->RoundsInside();
		if (Inside <= 0) return;
		++Many;
		OutRounds += Inside;
	});
	return Many;
}

// Bare time for guns without a magazine that comes out; those with one are
// quick with a spare and slow with loose rounds.
float UQRWeaponComponent::SecondsToReload()
{
	if (IsAmmoFree() || !IsFirearm() || !QRMag::ForRound(QRRuleId(AmmoItemId))) return ReloadTimeSeconds;
	if (bSwapping) return static_cast<float>(QRMag::SwapSeconds(ReloadTimeSeconds));
	const int32 Rounds = FMath::Min(MagazineCapacity - CurrentAmmo, CountKind(GetLoadedKind()));
	if (!bToldOfSpares && Rounds > QRMag::AtATime)
	{
		bToldOfSpares = true;
		Notice(NSLOCTEXT("QR", "MagLoose", "Loading loose rounds. A filled spare magazine goes in faster."));
	}
	return static_cast<float>(QRMag::LooseSeconds(ReloadTimeSeconds, Rounds));
}

// The two change places: what was left in the gun lies in the spare now.
void UQRWeaponComponent::SwapIn(UQRItemInstance* Magazine)
{
	const FName Old = GetLoadedKind(), New = QRWeaponMagazine::KindIn(*Magazine);
	const int32 Inside = Magazine->RoundsInside();
	Magazine->SetRounds(CurrentAmmo, QRWeaponMagazine::IdOf(Old), QRWeaponMagazine::LoadOf(Old));
	if (New != Old) SetKind(New);
	FinishReload(Inside);
	if (UQRInventoryComponent* Mine = Pack()) Mine->OnInventoryChanged.Broadcast();
}

// ── Filling one by hand ─────────────────────────────────────────────

FName UQRWeaponComponent::KindToFill(const UQRItemInstance* Magazine) const
{
	const QRMag::FKind* Kind = QRWeaponMagazine::Of(Magazine);
	const UQRInventoryComponent* Mine = Pack();
	if (!Kind || !Mine) return NAME_None;
	if (Magazine->RoundsInside() > 0)
	{
		const FName In = QRWeaponMagazine::KindIn(*Magazine);
		return CountKind(In) > 0 ? In : FName(NAME_None);
	}
	// Empty: the plain good ones first, as a gun chooses.
	FName Best;
	int Place = 0;
	for (const UQRItemInstance* Item : Mine->Items)
	{
		if (!Item || !Item->IsValid() || !QRArmoryRules::SameFamily(Kind->Round, QRRuleId(Item->Definition->ItemId))) continue;
		const FName One = KindOf(Item);
		const std::string Key = QRRuleId(One);
		const int At = QRCartridge::Order(QRCartridge::IdOfKey(Key) == Kind->Round, QRCartridge::LoadOfKey(Key));
		if (!Best.IsNone() && At >= Place) continue;
		Best = One;
		Place = At;
	}
	return Best;
}

bool UQRWeaponComponent::CanFill(const UQRItemInstance* Magazine) const
{
	const QRMag::FKind* Kind = QRWeaponMagazine::Of(Magazine);
	return Kind && Magazine->RoundsInside() < Kind->Holds && !KindToFill(Magazine).IsNone();
}

void UQRWeaponComponent::RequestFill(UQRItemInstance* Magazine, bool bTakeOut)
{
	const AActor* Holder = GetOwner();
	UQRInventoryComponent* Mine = Pack();
	if (Holder && Holder->HasAuthority()) DoFill(Magazine, bTakeOut);
	else if (const int32 Number = Mine ? Mine->Ask(Magazine) : 0) Server_Fill(Number, Magazine, bTakeOut);
}

void UQRWeaponComponent::Server_Fill_Implementation(int32 Number, UQRItemInstance* Magazine, bool bTakeOut)
{
	UQRInventoryComponent* Mine = Pack();
	if (Mine && Mine->Accept(Number)) DoFill(Magazine, bTakeOut);
}

void UQRWeaponComponent::DoFill(UQRItemInstance* Magazine, bool bTakeOut)
{
	UQRInventoryComponent* Mine = Pack();
	const QRMag::FKind* Kind = QRWeaponMagazine::Of(Magazine);
	UWorld* W = GetWorld();
	if (!Mine || !Kind || !W || !CarriesItem(Magazine)) return;
	if (WeaponState == EQRWeaponState::Reloading && SwapFor == Magazine) return;   // on its way into the gun
	W->GetTimerManager().ClearTimer(FillTimerHandle);
	Filling.Reset();
	if (bTakeOut)
	{
		const int32 Inside = Magazine->RoundsInside();
		if (Inside <= 0) return;
		const FName Id = Magazine->RoundsOf(), Load = Magazine->GetLoad();
		const int32 Left = Mine->AddLoad(UQRItemDefinition::FindById(Id), Inside, Load);
		Magazine->SetRounds(Left, Id, Load);
		Mine->OnInventoryChanged.Broadcast();
		if (Left > 0) Notice(FText::Format(NSLOCTEXT("QR", "MagNoRoom", "No room in your pack. {0} stay in the magazine."), FText::AsNumber(Left)));
		return;
	}
	if (Magazine->RoundsInside() >= Kind->Holds) return;
	if (KindToFill(Magazine).IsNone())
	{
		Notice(Magazine->RoundsInside() > 0
			? NSLOCTEXT("QR", "MagOtherKind", "You carry no more rounds of the kind that is in it.")
			: NSLOCTEXT("QR", "MagNoRounds", "You carry no loose rounds for it."));
		return;
	}
	Filling = Magazine;
	FillBegan = W->GetTimeSeconds();
	W->GetTimerManager().SetTimer(FillTimerHandle, this, &UQRWeaponComponent::FillSome,
		static_cast<float>(QRMag::SecondsARound * QRMag::AtATime), true);
	Notice(FText::Format(NSLOCTEXT("QR", "MagFilling", "Filling the {0}."), FQRItemCatalog::DisplayNameOf(Magazine->Definition->ItemId)));
}

void UQRWeaponComponent::FillSome()
{
	UWorld* W = GetWorld();
	UQRInventoryComponent* Mine = Pack();
	UQRItemInstance* Magazine = Filling.Get();
	const QRMag::FKind* Kind = QRWeaponMagazine::Of(Magazine);
	auto Stop = [&]
	{
		if (W) W->GetTimerManager().ClearTimer(FillTimerHandle);
		Filling.Reset();
	};
	// Both hands are needed for a shot or a reload.
	if (!Mine || !Kind || !CarriesItem(Magazine) || WeaponState == EQRWeaponState::Reloading || GetLastShotAt() > FillBegan) { Stop(); return; }

	const FName Rounds = KindToFill(Magazine);
	const int32 Inside = Magazine->RoundsInside();
	const FName Id = QRWeaponMagazine::IdOf(Rounds), Load = QRWeaponMagazine::LoadOf(Rounds);
	const int32 Got = Rounds.IsNone() ? 0 : Mine->TakeLoad(Id, Load, FMath::Min(QRMag::AtATime, Kind->Holds - Inside));
	if (Got > 0)
	{
		Magazine->SetRounds(Inside + Got, Id, Load);
		Mine->OnInventoryChanged.Broadcast();
	}
	if (Got > 0 && Inside + Got < Kind->Holds && !KindToFill(Magazine).IsNone()) return;
	Notice(FText::Format(NSLOCTEXT("QR", "MagFilled", "{0}: {1} of {2} rounds."),
		FQRItemCatalog::DisplayNameOf(Magazine->Definition->ItemId), FText::AsNumber(Magazine->RoundsInside()), FText::AsNumber(Kind->Holds)));
	Stop();
}
