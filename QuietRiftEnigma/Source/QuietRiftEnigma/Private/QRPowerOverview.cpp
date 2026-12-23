#include "QRPowerPiece.h"
#include "QRPowerNote.h"
#include "QRColonyActorIndex.h"
#include "QRColonyBoardComponent.h"
#include "QRCoreSettings.h"
#include "QRCraftingBench.h"
#include "QRCraftingComponent.h"
#include "QRDefenceDirector.h"
#include "QRDefencePiece.h"
#include "QRDepotActor.h"
#include "QRFoodStore.h"
#include "QRFuelRules.h"
#include "QRMending.h"
#include "Engine/World.h"

// The overview of every grid, written by the host after each step for the
// panel each player can open (UQRPowerSheetWidget): what it makes, what it
// needs, what is stored, what stands still and what would help.

namespace QRPowerBook
{
	// Equal things share a line: "3 x Floodlight Post   0.3 kW".
	struct FLine
	{
		FString What;
		FString Note;
		int32 Count = 0;
		float KW = 0.0f;
		float OfKW = 0.0f;   // its rating, for a source
	};

	struct FPage
	{
		TArray<FLine> Makes, Needs, Dark;
	};

	static void Add(TArray<FLine>& Into, const FString& What, const FString& Note = FString(), float KW = 0.0f, float OfKW = 0.0f)
	{
		FLine* Line = Into.FindByPredicate([&](const FLine& One) { return One.What == What && One.Note == Note; });
		if (!Line)
		{
			Line = &Into.AddDefaulted_GetRef();
			Line->What = What;
			Line->Note = Note;
		}
		++Line->Count;
		Line->KW += KW;
		Line->OfKW += OfKW;
	}

	static FString Kilowatts(float KW)
	{
		return KW > 0.0f && KW < 0.095f ? FString::Printf(TEXT("%.2f kW"), KW) : FString::Printf(TEXT("%.1f kW"), KW);
	}

	static FString About(float Hours)
	{
		return Hours < 1.0f ? FString(TEXT("less than an hour")) : FString::Printf(TEXT("about %d h"), FMath::RoundToInt(Hours));
	}

	static TArray<FString> Told(const TArray<FLine>& Lines)
	{
		TArray<FString> Out;
		for (const FLine& Line : Lines)
		{
			FString Text = Line.Count > 1 ? FString::Printf(TEXT("%d x %s"), Line.Count, *Line.What) : Line.What;
			if (Line.OfKW > 0.0f) Text += FString::Printf(TEXT("   %.1f of %.1f kW"), Line.KW, Line.OfKW);
			else if (Line.KW > 0.0f) Text += TEXT("   ") + Kilowatts(Line.KW);
			if (!Line.Note.IsEmpty()) Text += TEXT("   /   ") + Line.Note;
			Out.Add(MoveTemp(Text));
		}
		return Out;
	}

	static TArray<FString> Advice(const QRPower::View& Seen, const TArray<FLine>& Needs)
	{
		TArray<FString> Out;
		const unsigned Help = QRPower::WhatHelps(Seen);
		if (Help & QRPower::HelpFuel)
			Out.Add(FString::Printf(TEXT("Put fuel in the generator: %.1f kW more. Charcoal is best, branches and logs give half."), Seen.DryKW));
		if (Help & QRPower::HelpSwitchOn)
			Out.Add(FString::Printf(TEXT("Switch on what is off: up to %.1f kW more."), Seen.OffKW));
		if (Help & QRPower::HelpSky)
			Out.Add(FString::Printf(TEXT("Give panels and spires open sky, fell the trees over them: %.1f kW more now."), Seen.CoveredKW));
		if (Help & QRPower::HelpBank)
			Out.Add(TEXT("Build a battery bank: it keeps what is left over by day for the night."));
		if (Help & QRPower::HelpBuild)
			Out.Add(FString::Printf(TEXT("Build one more source: %.1f kW are missing."), FMath::Max(Seen.NeedsKW - Seen.CanMakeKW, 0.1f)));
		if (Help & QRPower::HelpLess)
		{
			const FLine* Most = nullptr;
			for (const FLine& Line : Needs) if (Line.KW > 0.0f && (!Most || Line.KW > Most->KW)) Most = &Line;
			if (Most) Out.Add(FString::Printf(TEXT("Or switch something off. What takes most: %s, %s."), *Most->What, *Kilowatts(Most->KW)));
		}
		if (!Out.IsEmpty()) return Out;
		if (Seen.NeedsKW <= 0.0f) Out.Add(TEXT("Nothing on this grid asks for power."));
		else if (Seen.BatteryKW < -0.001f) Out.Add(FString::Printf(TEXT("Nothing yet. The batteries carry %s."), *Kilowatts(-Seen.BatteryKW)));
		else Out.Add(FString::Printf(TEXT("Nothing. %.1f kW are to spare."), FMath::Max(Seen.CanMakeKW - Seen.NeedsKW, 0.0f)));
		return Out;
	}
}

void UQRPowerGridSubsystem::Publish() const
{
	UQRColonyBoardComponent* Board = UQRColonyBoardComponent::Get(this);
	if (!Board || Views.Num() != GridCount) return;
	const float Day = FMath::Max(GetDefault<UQRCoreSettings>()->DayLengthSeconds, 1.0f);

	// One page a grid, and a last one for what hangs on no line.
	TArray<QRPowerBook::FPage> Pages;
	Pages.SetNum(GridCount + 1);
	TArray<FQRGridNote> Notes;
	Notes.SetNum(GridCount + 1);
	TArray<bool> bPlaced, bShock;
	TArray<int32> Broken;
	Broken.Init(0, GridCount + 1);
	bPlaced.Init(false, GridCount + 1);
	bShock.Init(false, GridCount + 1);
	for (int32 Index = 0; Index < Pieces.Num(); ++Index)
	{
		const AQRPowerPiece* Piece = Pieces[Index].Get();
		const QRPower::Piece* Def = Piece ? Piece->GetDef() : nullptr;
		if (!Def || !PieceGrid.IsValidIndex(Index)) continue;
		const int32 Page = PieceGrid[Index] >= 0 ? PieceGrid[Index] : GridCount;
		QRPowerBook::FPage& To = Pages[Page];
		const FString What = ANSI_TO_TCHAR(Def->Name);
		if (!bPlaced[Page])
		{
			Notes[Page].At = Piece->GetActorLocation();
			bPlaced[Page] = true;
		}
		bShock[Page] |= Piece->bShocked;
		const FString Off = Piece->Upkeep.bBroken ? TEXT("broken down, needs ") + QRMending::Bill(Piece) : Piece->bShocked ? TEXT("shocked, back in a moment") : Piece->bSwitchedOn ? TEXT("") : TEXT("switched off");
		if (Piece->Upkeep.bBroken) ++Broken[Page];
		switch (Def->What)
		{
		case QRPower::Kind::Generator:
		case QRPower::Kind::Solar:
		case QRPower::Kind::Wind:
		{
			if (!Off.IsEmpty()) { QRPowerBook::Add(To.Makes, What, Off); break; }
			FString Note;
			if (Def->What == QRPower::Kind::Generator)
				Note = Piece->GetFuel() <= 0.0f ? FString(TEXT("no fuel"))
					: FString::Printf(TEXT("fuel for %s at full load"), *QRPowerBook::About(QRFuel::GameMinutes(Piece->GetFuel(), Day) / 60.0f));
			else
				Note = ANSI_TO_TCHAR(QRPower::CoverNote(Def->What, float(Piece->CoverPercent) / 100.0f));
			QRPowerBook::Add(To.Makes, What, Note, float(Piece->OutputTenths) / 10.0f, Def->OutputKW);
			break;
		}
		case QRPower::Kind::Battery:
			if (!Off.IsEmpty()) QRPowerBook::Add(To.Makes, What, Off);
			break;
		default:
			if (Page == GridCount)
			{
				if (Piece->bSwitchedOn) QRPowerBook::Add(To.Dark, What, Piece->Upkeep.bBroken ? Off : FString());
				break;
			}
			QRPowerBook::Add(To.Needs, What, Off, Off.IsEmpty() ? Def->LoadKW : 0.0f);
			if (Off.IsEmpty() && !Piece->bLive)
				QRPowerBook::Add(To.Dark, What, Def->What == QRPower::Kind::Beacon ? TEXT("silent, it needs its whole load") : TEXT(""));
			break;
		}
	}
	for (int32 Index = 0; Index < Benches.Num(); ++Index)
	{
		const AQRCraftingBench* Bench = Benches[Index].Get();
		const UQRCraftingComponent* Work = Bench ? Bench->Crafting.Get() : nullptr;
		if (!Work || Work->PowerNeed == 0 || !BenchGrid.IsValidIndex(Index)) continue;
		const int32 Page = BenchGrid[Index] >= 0 ? BenchGrid[Index] : GridCount;
		const QRPower::Need Wants = QRPower::Need(Work->PowerNeed);
		const FString What = Bench->DisplayName.ToString();
		if (Page == GridCount)
		{
			if (Wants == QRPower::Need::Required) QRPowerBook::Add(Pages[Page].Dark, What);
			continue;
		}
		if (Work->Upkeep.bBroken)
		{
			++Broken[Page];
			QRPowerBook::Add(Pages[Page].Dark, What, TEXT("broken down, needs ") + QRMending::Bill(Bench));
			continue;
		}
		const bool bIdle = Work->CurrentRecipeId.IsNone();
		QRPowerBook::Add(Pages[Page].Needs, What, bIdle ? TEXT("standing by") : TEXT(""), Work->GetPowerDrawKW());
		const QRPower::State Now = Views[Page].Now;
		if (Now == QRPower::State::Powered) continue;
		QRPowerBook::Add(Pages[Page].Dark, What, Wants == QRPower::Need::Optional ? FString(TEXT("works by hand, a fifth slower"))
			: Now == QRPower::State::NoPower ? FString(TEXT("nothing can be made"))
			: FString::Printf(TEXT("works at %d %%"), FMath::RoundToInt(100.0f * Work->GetPowerRate())));
	}
	for (const AQRDepotActor* Depot : UQRColonyActorIndex::Depots(this))
	{
		const AQRFoodStore* Cold = Cast<AQRFoodStore>(Depot);
		if (!Cold || Cold->GetLoadKW() <= 0.0f) continue;
		const AQRPowerPiece* Plug = Cold->GetPlug();
		const int32 Page = Plug && Plug->GridNumber > 0 && Plug->GridNumber <= GridCount ? Plug->GridNumber - 1 : GridCount;
		const FString What = Cold->DisplayName.ToString();
		if (Page < GridCount) QRPowerBook::Add(Pages[Page].Needs, What, FString(), Cold->GetLoadKW());
		if (!Cold->HasPower()) QRPowerBook::Add(Pages[Page].Dark, What, TEXT("warms up"));
	}
	if (const UQRDefenceDirector* Plan = UQRDefenceDirector::Get(this))
	{
		for (const TWeakObjectPtr<AQRDefencePiece>& Entry : Plan->GetPieces())
		{
			const AQRDefencePiece* Turret = Entry.Get();
			if (!Turret || Turret->GetPlace() != QRDefence::Place::Turret) continue;
			const AQRPowerPiece* Plug = PlugFor(Turret->GetActorLocation());
			const int32 Page = Plug && Plug->GridNumber > 0 && Plug->GridNumber <= GridCount ? Plug->GridNumber - 1 : GridCount;
			const FString What = Turret->PrettyName().ToString();
			const float Load = Turret->GetLoadKW();
			if (Page < GridCount) QRPowerBook::Add(Pages[Page].Needs, What, Load > 0.0f ? FString() : FString(ANSI_TO_TCHAR(QRDefence::GunWord(Turret->GunNow()))), Load);
			if (Load > 0.0f && !Turret->HasPower()) QRPowerBook::Add(Pages[Page].Dark, What, TEXT("does not fire"));
		}
	}

	for (int32 Page = 0; Page < GridCount; ++Page)
	{
		FQRGridNote& Note = Notes[Page];
		const QRPower::View& Seen = Views[Page];
		Note.State = uint8(Seen.Now);
		Note.Sum = FString::Printf(TEXT("Can make %.1f kW now, needs %s"), Seen.CanMakeKW, *QRPowerBook::Kilowatts(Seen.NeedsKW));
		Note.bBanks = Seen.CapacityKWh > 0.0f;
		if (Note.bBanks)
		{
			Note.BankPercent = uint8(FMath::Clamp(FMath::RoundToInt(100.0f * Seen.StoredKWh / Seen.CapacityKWh), 0, 100));
			Note.Stored = FString::Printf(TEXT("%.1f of %.0f kWh"), Seen.StoredKWh, Seen.CapacityKWh);
			const float Left = QRPower::BankHours(Seen);
			if (Seen.BatteryKW < -0.001f) Note.Stored += TEXT(", empty in ") + QRPowerBook::About(Left);
			else if (Seen.BatteryKW > 0.001f) Note.Stored += TEXT(", full in ") + QRPowerBook::About(Left);
		}
		else Note.Stored = TEXT("No battery bank");
		Note.Makes = QRPowerBook::Told(Pages[Page].Makes);
		Note.Needs = QRPowerBook::Told(Pages[Page].Needs);
		Note.Dark = QRPowerBook::Told(Pages[Page].Dark);
		if (bShock[Page]) Note.Help.Add(TEXT("An EMP arrow has put part of it out. That passes in a few seconds."));
		else Note.Help = QRPowerBook::Advice(Seen, Pages[Page].Needs);
		if (Broken[Page] > 0) Note.Help.Insert(Broken[Page] == 1 ? FString(TEXT("Repair what has broken down, or leave it to an engineer with parts in the stores."))
			: FString::Printf(TEXT("Repair the %d machines that have broken down, or leave them to an engineer with parts in the stores."), Broken[Page]), 0);
	}
	// What hangs on no line at all.
	if (Pages[GridCount].Dark.IsEmpty()) Notes.SetNum(GridCount);
	else
	{
		Notes[GridCount].Dark = QRPowerBook::Told(Pages[GridCount].Dark);
		Notes[GridCount].Help.Add(FString::Printf(TEXT("Build a generator, battery or relay within %.0f m of them."), QRPower::PlugMeters));
	}
	Board->Grids = MoveTemp(Notes);
}
