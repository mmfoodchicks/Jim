#include "QRCodexSubsystem.h"
#include "QRFoodLore.h"
#include "QRPaperDirector.h"
#include "Misc/DateTime.h"


bool UQRCodexSubsystem::Record(FName Id, FName Category, FText DisplayName,
	EQRCodexDiscoveryState NewState)
{
	if (Id.IsNone()) return false;
	FQRCodexEntry& E = Entries.FindOrAdd(Id);
	const EQRCodexDiscoveryState OldState = E.State;

	if (E.Id.IsNone())
	{
		E.Id          = Id;
		E.Category    = Category;
		E.DisplayName = DisplayName;
		E.FirstSeen   = FDateTime::UtcNow();
	}
	++E.SeenCount;

	// State is monotonic — never regresses.
	if (static_cast<uint8>(NewState) > static_cast<uint8>(E.State))
	{
		E.State = NewState;
	}

	if (E.State != OldState)
	{
		OnEntryUpdated.Broadcast(Id, E.State);
		return true;
	}
	return false;
}


void UQRCodexSubsystem::RecordFauna(FName Id, const FText& Name, const FText& Notes,bool bUpdateEvidence)
{
	RecordStudied(TEXT("Fauna"),Id,Name,Notes,bUpdateEvidence);
}

void UQRCodexSubsystem::RecordFlora(FName Id, const FText& Name, const FText& Notes)
{
	RecordStudied(TEXT("Flora"),Id,Name,Notes,false);
}

void UQRCodexSubsystem::RecordRemnant(FName Id, const FText& Name, const FText& Notes)
{
	RecordStudied(TEXT("Remnant"), Id, Name, Notes, false);
}

void UQRCodexSubsystem::RecordPaper(FName Id, const FText& Name, const FText& Where)
{
	RecordStudied(UQRPaperDirector::Section, Id, Name, Where, false);
}

void UQRCodexSubsystem::RecordStudied(FName Category, FName Id, const FText& Name, const FText& Notes, bool bUpdateEvidence)
{
	if (Id.IsNone()) return;
	FQRCodexEntry& Entry = Entries.FindOrAdd(Id);
	// A legacy world item may already have created a generic Item row.
	Entry.Category = Category;
	Entry.DisplayName = Name;
	if (bUpdateEvidence || Entry.Description.IsEmpty()) Entry.Description = Notes;
	Record(Id,Category,Name,EQRCodexDiscoveryState::Known);
}

FQRCodexEntry UQRCodexSubsystem::WithFood(const FQRCodexEntry& Entry) const
{
	FQRCodexEntry Out = Entry;
	if (Entry.Category != TEXT("Fauna") && Entry.Category != TEXT("Flora")) return Out;
	const FString Food = UQRFoodLore::DescribeSpecies(this, Entry.Id);
	if (!Food.IsEmpty())
		Out.Description = FText::FromString(Entry.Description.IsEmpty() ? Food : Entry.Description.ToString() + TEXT("\n\n") + Food);
	return Out;
}

FQRCodexEntry UQRCodexSubsystem::GetEntry(FName Id) const
{
	if (const FQRCodexEntry* Found = Entries.Find(Id)) return WithFood(*Found);
	return FQRCodexEntry();
}


TArray<FQRCodexEntry> UQRCodexSubsystem::GetEntriesByCategory(FName Category) const
{
	TArray<FQRCodexEntry> Out;
	for (const TPair<FName, FQRCodexEntry>& KV : Entries)
	{
		if (KV.Value.Category == Category) Out.Add(WithFood(KV.Value));
	}
	Out.Sort([](const FQRCodexEntry& A, const FQRCodexEntry& B)
	{
		return A.DisplayName.ToString() < B.DisplayName.ToString();
	});
	return Out;
}


TArray<FName> UQRCodexSubsystem::GetKnownCategories() const
{
	TSet<FName> Set;
	for (const TPair<FName, FQRCodexEntry>& KV : Entries)
	{
		Set.Add(KV.Value.Category);
	}
	TArray<FName> Out = Set.Array();
	Out.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });
	return Out;
}


int32 UQRCodexSubsystem::CountByCategoryAndState(FName Category,
	EQRCodexDiscoveryState State) const
{
	int32 Count = 0;
	for (const TPair<FName, FQRCodexEntry>& KV : Entries)
	{
		if (KV.Value.Category == Category && KV.Value.State == State) ++Count;
	}
	return Count;
}


void UQRCodexSubsystem::ExportEntries(TArray<FQRCodexEntrySaveData>& Out) const
{
	Out.Reset(Entries.Num());
	for (const TPair<FName, FQRCodexEntry>& KV : Entries)
	{
		const FQRCodexEntry& E = KV.Value;
		FQRCodexEntrySaveData S;
		S.Id          = E.Id;
		S.Category    = E.Category;
		S.State       = E.State;
		S.DisplayName = E.DisplayName;
		S.Description = E.Description;
		S.SeenCount   = E.SeenCount;
		S.FirstSeen   = E.FirstSeen;
		Out.Add(MoveTemp(S));
	}
}


void UQRCodexSubsystem::ImportEntries(const TArray<FQRCodexEntrySaveData>& In)
{
	for (const FQRCodexEntrySaveData& S : In)
	{
		if (S.Id.IsNone()) continue;
		FQRCodexEntry& E = Entries.FindOrAdd(S.Id);
		if (E.Id.IsNone())
		{
			E.Id          = S.Id;
			E.Category    = S.Category;
			E.DisplayName = S.DisplayName;
			E.Description = S.Description;
			E.FirstSeen   = S.FirstSeen;
		}
		if ((S.Category==TEXT("Fauna") || S.Category==TEXT("Flora")) && !S.Description.IsEmpty())
		{
			E.Category = S.Category;
			E.DisplayName = S.DisplayName;
			if (E.Description.IsEmpty()) E.Description = S.Description;
		}
		// Monotonic merge — discoveries made this session before the save
		// applied (load happens a few frames into the world) aren't lost.
		E.SeenCount = FMath::Max(E.SeenCount, S.SeenCount);
		if (static_cast<uint8>(S.State) > static_cast<uint8>(E.State))
		{
			E.State = S.State;
			OnEntryUpdated.Broadcast(E.Id, E.State);
		}
	}
}
