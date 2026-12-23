#include "QRDismantle.h"
#include "QRDismantleRules.h"
#include "QRItemCatalog.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRCartridgeRules.h"

namespace QRApartNames
{
	static const TCHAR* const Prefix = TEXT("APART:");
	static constexpr int32 PrefixLen = 6;

	// "APART:<item>:<guid>" -> its two parts; the guid may be missing.
	static bool Split(FName Job, FString& OutItem, FString& OutGuid)
	{
		FString Rest = Job.ToString();
		if (!Rest.StartsWith(Prefix)) return false;
		Rest.RightChopInline(PrefixLen);
		if (!Rest.Split(TEXT(":"), &OutItem, &OutGuid))
		{
			OutItem = Rest;
			OutGuid.Reset();
		}
		return !OutItem.IsEmpty();
	}

	static const QRDismantle::Row* RowOf(FName ItemId)
	{
		return QRDismantle::Find(std::string_view(TCHAR_TO_ANSI(*ItemId.ToString())));
	}

	static void AddTo(TArray<FQRApartPart>& Out, FName ItemId, int32 Count)
	{
		if (ItemId.IsNone() || Count <= 0) return;
		for (FQRApartPart& Part : Out)
		{
			if (Part.ItemId == ItemId)
			{
				Part.Count += Count;
				return;
			}
		}
		FQRApartPart& Part = Out.AddDefaulted_GetRef();
		Part.ItemId = ItemId;
		Part.Count  = Count;
	}

	static void Fill(TArray<FQRApartPart>& Out, const QRDismantle::Row& Row, int32 Units)
	{
		for (int32 I = 0; I < QRDismantle::PartKinds(Row); ++I)
		{
			AddTo(Out, FName(ANSI_TO_TCHAR(Row.Parts[I].Id)), QRDismantle::CountOut(Row, I, Units));
		}
	}
}

bool FQRApart::DoneAt(FName StationTag)
{
	for (const QRDismantle::Bench At : {QRDismantle::Bench::Workbench, QRDismantle::Bench::Armory,
		QRDismantle::Bench::Grinder, QRDismantle::Bench::Electronics})
	{
		if (StationTag == FName(ANSI_TO_TCHAR(QRDismantle::StationTag(At)))) return true;
	}
	return false;
}

FString FQRApart::WhyNot(FName ItemId)
{
	const char* Why = QRDismantle::Refusal(std::string_view(TCHAR_TO_ANSI(*ItemId.ToString())));
	return Why ? FString(ANSI_TO_TCHAR(Why)) : FString();
}

FQRApart FQRApart::Of(const UQRItemInstance* Thing)
{
	FQRApart Out;
	if (!Thing || !Thing->IsValid())
	{
		Out.Reason = FText::FromString(TEXT("There is nothing to take apart."));
		return Out;
	}
	const FName ItemId = Thing->Definition->ItemId;
	const QRDismantle::Row* Row = QRApartNames::RowOf(ItemId);
	if (!Row)
	{
		Out.Reason = FText::FromString(TEXT("Can't be taken apart: ") + WhyNot(ItemId));
		return Out;
	}
	Out.Station = FName(ANSI_TO_TCHAR(QRDismantle::StationTag(Row->At)));
	Out.Batch   = Row->Batch;
	Out.Seconds = float(Row->Seconds);

	const float Most = Thing->Definition->MaxDurability;
	const float Condition = Most > 0.0f && Thing->Durability >= 0.0f ? Thing->Durability / Most : -1.0f;
	const int32 All   = QRDismantle::UnitsIn(*Row);
	const int32 Units = QRDismantle::UnitsOut(*Row, Condition);
	const FName Load = Thing->GetLoad();
	const bool bRough = Thing->IsCartridge() && Load == FName(QRCartridge::WordOf(QRCartridge::ELoad::Rough).data());
	if (bRough) QRApartNames::AddTo(Out.Parts, FName(ANSI_TO_TCHAR(QRDismantle::RoughRounds.Id)), QRDismantle::RoughRounds.Count);
	else QRApartNames::Fill(Out.Parts, *Row, Units);
	if (Units < All) QRApartNames::Fill(Out.Sound, *Row, All);

	// Fitted parts come off whole. A bow keeps the arrow it is set to shoot in
	// the same list: that is no part, but it says which arrow is on the string.
	FName Loaded;
	for (const FName& Fitted : Thing->FittedParts)
	{
		const FString Id = Fitted.ToString();
		// CMP_ is a component somebody built in later: the lens of a Map Eyepiece.
		if (Id.StartsWith(TEXT("ATT_")) || Id.StartsWith(TEXT("CMP_"))) QRApartNames::AddTo(Out.Whole, Fitted, 1);
		else if (Id.StartsWith(TEXT("AMO_"))) Loaded = Fitted;
	}
	if (const QRDismantle::Magazine* Mag = QRDismantle::MagazineOf(std::string_view(TCHAR_TO_ANSI(*ItemId.ToString()))))
	{
		if (Loaded.IsNone()) Loaded = FName(ANSI_TO_TCHAR(Mag->Round));
		const int32 Rounds = QRDismantle::RoundsIn(*Mag, Thing->LoadedRounds);
		QRApartNames::AddTo(Out.Whole, Loaded, Rounds);
		if (Rounds > 0) Out.Whole.Last().Load = Load;   // new in the list: nothing else comes off as rounds
	}
	Out.bWaterLost = Thing->LiquidML > 0;
	return Out;
}

FName FQRApart::RequestFor(const UQRItemInstance* Thing)
{
	if (!Thing || !Thing->Definition) return NAME_None;
	return FName(*FString::Printf(TEXT("APART:%s:%s"), *Thing->Definition->ItemId.ToString(),
		*Thing->InstanceGuid.ToString(EGuidFormats::Digits)));
}

FName FQRApart::JobFor(FName ItemId)
{
	return FName(*FString::Printf(TEXT("APART:%s"), *ItemId.ToString()));
}

bool FQRApart::IsJob(FName Id)
{
	return !Id.IsNone() && Id.ToString().StartsWith(QRApartNames::Prefix);
}

FName FQRApart::ItemOf(FName Job)
{
	FString Item, Guid;
	return QRApartNames::Split(Job, Item, Guid) ? FName(*Item) : NAME_None;
}

FGuid FQRApart::GuidOf(FName Request)
{
	FString Item, Digits;
	FGuid Out;
	if (!QRApartNames::Split(Request, Item, Digits) || !FGuid::Parse(Digits, Out)) return FGuid();
	return Out;
}

FText FQRApart::JobName(FName Job)
{
	return FText::FromString(FString(TEXT("Take apart: ")) + FQRItemCatalog::DisplayNameOf(ItemOf(Job)).ToString());
}

FString FQRApart::List(const TArray<FQRApartPart>& Things)
{
	FString Out;
	for (const FQRApartPart& Part : Things)
	{
		if (!Out.IsEmpty()) Out += TEXT(", ");
		const QRCartridge::ELoad Load = QRCartridge::LoadOf(std::string_view(TCHAR_TO_ANSI(*Part.Load.ToString().ToUpper())));
		Out += FString::Printf(TEXT("%d %s%s"), Part.Count,
			Load == QRCartridge::ELoad::Rough ? TEXT("rough ") : Load == QRCartridge::ELoad::Match ? TEXT("match ") : TEXT(""),
			*FQRItemCatalog::DisplayNameOf(Part.ItemId).ToString());
	}
	return Out;
}
