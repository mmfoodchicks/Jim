#include "QRCodexWidget.h"
#include "QRItemCatalog.h"
#include "QRFieldBrowser.h"
#include "Components/WrapBox.h"
#include "Components/EditableTextBox.h"
#include "QRCodexSubsystem.h"
#include "QRCharacter.h"
#include "QRColonyBoardComponent.h"
#include "QRLegacyRules.h"
#include "QRPaperDirector.h"
#include "QRPaperRules.h"
#include "QRRemnantSite.h"
#include "QRStoryDirector.h"
#include "QRStoryText.h"
#include "QRUISound.h"
#include "QRUIInput.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"


// ─── Category button ──────────────────────────────────────────────

UQRCodexCategoryButton::UQRCodexCategoryButton()
{
	OnClicked.AddDynamic(this, &UQRCodexCategoryButton::HandleClicked);
}

void UQRCodexCategoryButton::HandleClicked()
{
	QRUISound::PlayClick(this);
	if (!Owner.IsValid()) return;
	if (Course) Owner->CommitCourse(Course);
	else if (EntryId.IsNone()) Owner->SetCategory(Category);
	else Owner->SelectEntry(EntryId);
}


// ─── Main widget ──────────────────────────────────────────────────

UQRCodexWidget::UQRCodexWidget(const FObjectInitializer& OI) : Super(OI)
{
	SetIsFocusable(true);
}


namespace QRJournal
{
	using State = EQRCodexDiscoveryState;
	const TCHAR* Stage(State Value)
	{
		switch (Value)
		{
		case State::Observed: return TEXT("Observed");
		case State::Sampled: return TEXT("Sampled");
		case State::Pending: return TEXT("Pending research");
		case State::Known: return TEXT("Researched");
		case State::Mastered: return TEXT("Mastered");
		default: return TEXT("Unknown");
		}
	}

	// Local reference pages never enter saves, research or mission counters.
	struct FGuide { FName Id; const TCHAR* Heading; const TCHAR* Note; const TCHAR* Art; };
	const FGuide Guides[] = {
		{TEXT("QRGuide_Tools"),TEXT("First cutting edge"),TEXT("Look for loose stone on open ground. Press B to check the stone flake recipe. A flake gives you a cutting edge for gathering bark and fiber. Keep a branch for your next tool."),TEXT("TOL_STONE_FLAKE")},
		{TEXT("QRGuide_Fiber"),TEXT("Gathering fiber"),TEXT("Look low around the landing site for ferns and fiber grass. Move close, aim at the plant and press F when prompted. Check hand crafting for bindings before spending your last fiber."),TEXT("MAT_FIBER_BUNDLE")},
		{TEXT("QRGuide_Study"),TEXT("Reading wildlife"),TEXT("Stay within 35 m and hold V while aiming at an animal or its remains. Keep your distance from young animals and watch the adults. Open Fauna to revisit the evidence."),nullptr},
		{TEXT("QRGuide_Water"),TEXT("Checking drinking water"),TEXT("Select your canteen and check the label on the belt. Safe and Unsafe describe the contents. Empty means you need a refill. Check again after filling from a new source."),nullptr},
		{TEXT("QRGuide_Wear"),TEXT("Tool condition"),TEXT("The strip below a tool shows its remaining condition. Red means 20% or less. Check the inventory tooltip for exact wear before leaving camp."),TEXT("TOL_STONE_PICK")},
		{TEXT("QRGuide_Defence"),TEXT("Defending the camp"),TEXT("Raiders come for something: food, medicine, weapons or remnant parts. Open walls, dark corners and too few guards draw them in. Put a watch post on the side they come from, a weapon rack and an ammunition locker close to the walls, a safe room and a rally point behind them. Later a gun nest for a guard and a sentry turret: both need rifle rounds and a cleaning kit now and then, the turret needs power as well. Your people use all of it by themselves. A raider killed with a full sack drops it."),nullptr}
	};

	const FGuide* Guide(FName Id)
	{
		for (const auto& Page : Guides) if (Page.Id==Id) return &Page;
		return nullptr;
	}

	FName Section(FName Cat)
	{
		if (Cat==TEXT("Remnants")) return TEXT("Remnant");
		if (Cat==TEXT("Final Clan") || Cat==TEXT("Final_Clan")) return TEXT("FinalClan");
		return Cat;
	}

	FString Label(FName Cat)
	{
		if (Cat.IsNone()) return TEXT("All");
		if (Cat==TEXT("Item")) return TEXT("Materials & gear");
		if (Cat==TEXT("Biome")) return TEXT("Biomes");
		if (Cat==TEXT("POI")) return TEXT("Places");
		if (Cat==TEXT("Remnant")) return TEXT("Remnants");
		if (Cat==TEXT("FinalClan")) return TEXT("Final Clan");
		if (Cat==UQRPaperDirector::Section) return TEXT("Recovered notes");
		return Cat.ToString();
	}

	// The main story's chapters are pages too: one per mission reached, in
	// order, plus the colony's record once it is written. Built from the
	// replicated board, so a guest reads the same story.
	const FName StorySection(TEXT("Story"));
	const FName TrailId(TEXT("QRTrail_Obscura"));   // what is known of the capital
	const int32 RecordPage=QRStory::Count;
	FName StoryId(int32 Index) { return FName(*FString::Printf(TEXT("QRStory_%02d"),Index)); }
	int32 StoryIndex(FName Id)
	{
		const FString Text=Id.ToString();
		return Text.StartsWith(TEXT("QRStory_")) ? FCString::Atoi(*Text.RightChop(8)) : INDEX_NONE;
	}
	void StoryPages(const UQRColonyBoardComponent* Board,TArray<FQRCodexEntry>& Out)
	{
		if (!Board || !Board->Story.bOn) return;
		const FQRStoryBoard& Told=Board->Story;
		for (int32 I=0; I<QRStory::Count; ++I)
		{
			const bool bDone=(Told.Finished>>I)&1;
			if (!bDone && !QRStoryText::IsOpen(Told,I)) continue;
			FQRCodexEntry E;
			E.Id=StoryId(I);
			E.Category=StorySection;
			E.DisplayName=FText::FromString(QRStoryText::Words(QRStory::Table[I].Title));
			E.State=bDone ? State::Known : State::Observed;
			Out.Add(E);
		}
		if (!Told.Report.IsEmpty())
		{
			FQRCodexEntry E;
			E.Id=StoryId(RecordPage);
			E.Category=StorySection;
			E.DisplayName=FText::FromString(TEXT("The colony's record"));
			E.State=State::Known;
			Out.Add(E);
		}
		if (const FString Trail=UQRStoryDirector::TrailTitle(Told); !Trail.IsEmpty())
		{
			FQRCodexEntry E;
			E.Id=TrailId;
			E.Category=StorySection;
			E.DisplayName=FText::FromString(Trail);
			E.State=State::Known;
			Out.Add(E);
		}
	}

	// People who break away, and what is left of a colony that ended. Off the
	// board too, with the story or without it (UQRLegacyDirector writes them).
	const FName LeftId(TEXT("QRLegacy_Left"));
	const FName RemainsId(TEXT("QRLegacy_Remains"));
	bool IsRecord(FName Id) { return Id==LeftId || Id==RemainsId || Id==TrailId; }
	void LegacyPages(const UQRColonyBoardComponent* Board,TArray<FQRCodexEntry>& Out)
	{
		if (!Board) return;
		const FQRLegacyBoard& Told=Board->Legacy;
		const auto Add=[&Out](FName Id,const TCHAR* Heading)
		{
			FQRCodexEntry E;
			E.Id=Id;
			E.Category=StorySection;
			E.DisplayName=FText::FromString(Heading);
			E.State=State::Known;
			Out.Add(E);
		};
		if (!Told.Trouble.IsEmpty() || !Told.Camps.IsEmpty()) Add(LeftId,TEXT("People who break away"));
		if (!Told.Page.IsEmpty()) Add(RemainsId,TEXT("What remains"));
	}

	// Raids: one page each, the newest first, off the replicated board as well
	// (UQRDefenceDirector writes them).
	const FName RaidSection(TEXT("Raids"));
	int32 RaidIndex(FName Id)
	{
		const FString Text=Id.ToString();
		return Text.StartsWith(TEXT("QRRaid_")) ? FCString::Atoi(*Text.RightChop(7)) : INDEX_NONE;
	}
	const FQRRaidReport* Raid(const UObject* Near,FName Id)
	{
		const UQRColonyBoardComponent* Board=UQRColonyBoardComponent::Get(Near);
		const int32 Index=RaidIndex(Id);
		return Board && Board->Raids.IsValidIndex(Index) ? &Board->Raids[Index] : nullptr;
	}
	void RaidPages(const UQRColonyBoardComponent* Board,TArray<FQRCodexEntry>& Out)
	{
		if (!Board) return;
		for (int32 I=0; I<Board->Raids.Num(); ++I)
		{
			FQRCodexEntry E;
			E.Id=FName(*FString::Printf(TEXT("QRRaid_%02d"),I));
			E.Category=RaidSection;
			E.DisplayName=FText::FromString(FString::Printf(TEXT("%s, day %d"),*Board->Raids[I].Title,Board->Raids[I].Day));
			E.State=State::Known;
			Out.Add(E);
		}
	}

	// The host writes the Places down, in its own journal. On a guest's
	// machine their names come over with the story.
	void SentPlaces(const UQRColonyBoardComponent* Board, TArray<FQRCodexEntry>& Out)
	{
		if (!Board || !Board->GetOwner() || Board->GetOwner()->HasAuthority()) return;
		TMap<FString,int32> Said;   // three wrecks may share a name
		for (const FString& Name : Board->Story.Places)
		{
			FQRCodexEntry E;
			E.Id=FName(*FString::Printf(TEXT("QRPlace_%s_%d"),*Name,++Said.FindOrAdd(Name)));
			E.Category=TEXT("POI");
			E.DisplayName=FText::FromString(Name);
			E.State=State::Observed;
			E.SeenCount=1;
			Out.Add(E);
		}
	}

	// Remnant sites somebody has been to, read off the sites themselves: every
	// machine has them, so a guest reads the same and no page is out of date.
	const AQRRemnantSite* Site(const UObject* Near, FName Id)
	{
		TArray<AQRRemnantSite*> Sites;
		AQRRemnantSite::All(Near ? Near->GetWorld() : nullptr,Sites);
		for (const AQRRemnantSite* One : Sites) if (One->GetVisited()>0 && One->GetCodexId()==Id) return One;
		return nullptr;
	}
	void SitePages(const UObject* Near, TArray<FQRCodexEntry>& Out)
	{
		TArray<AQRRemnantSite*> Sites;
		AQRRemnantSite::All(Near ? Near->GetWorld() : nullptr,Sites);
		for (const AQRRemnantSite* One : Sites)
		{
			if (One->GetVisited()==0) continue;
			FQRCodexEntry E;
			E.Id=One->GetCodexId();
			E.Category=TEXT("Remnant");
			E.DisplayName=FText::FromString(One->GetSiteName());
			E.Description=FText::FromString(One->GetPageText());
			E.State=One->GetVisited()>1 ? State::Known : State::Observed;
			E.SeenCount=1;
			Out.Add(E);
		}
	}

	// Notes that were found. The board says which, for guests as well; the
	// words are the table's (QRPaperRules.h). A few standing pages follow from them.
	int32 PaperRow(FName Id) { return QRPaper::Find(TCHAR_TO_UTF8(*Id.ToString())); }
	const QRPaper::FFact* Fact(FName Id)
	{
		const int32 Index=QRPaper::FindFact(TCHAR_TO_UTF8(*Id.ToString()));
		return Index>=0 ? &QRPaper::Facts[Index] : nullptr;
	}
	void PaperPages(const UQRColonyBoardComponent* Board,TArray<FQRCodexEntry>& Out)
	{
		if (!Board) return;
		bool bOrders=false;
		for (const FQRPaperNote& Note : Board->Papers)
		{
			const int32 Row=PaperRow(Note.Id);
			if (Row<0) continue;
			bOrders|=QRPaper::IsFromDirector(Row);
			FQRCodexEntry E;
			E.Id=Note.Id;
			E.Category=UQRPaperDirector::Section;
			E.DisplayName=FText::FromString(UTF8_TO_TCHAR(QRPaper::Table[Row].Title));
			E.Description=FText::FromString(Note.Where);
			E.State=State::Known;
			Out.Add(E);
		}
		const QRPaper::FFact* Director=bOrders ? Fact(FName(QRPaper::DirectorPage)) : nullptr;
		if (!Director) return;
		FQRCodexEntry E;
		E.Id=FName(Director->Id);
		E.Category=FName(Director->Section);
		E.DisplayName=FText::FromString(UTF8_TO_TCHAR(Director->Title));
		E.State=State::Known;
		Out.Add(E);
	}

	FQRCodexEntry Entry(UQRCodexSubsystem* Book, FName Id)
	{
		TArray<FQRCodexEntry> Sent;
		SentPlaces(UQRColonyBoardComponent::Get(Book),Sent);
		for (const FQRCodexEntry& E : Sent) if (E.Id==Id) return E;
		return Book->GetEntry(Id);
	}

	TArray<FQRCodexEntry> Visible(UQRCodexSubsystem* Book)
	{
		TArray<FQRCodexEntry> Result;
		StoryPages(UQRColonyBoardComponent::Get(Book),Result);
		LegacyPages(UQRColonyBoardComponent::Get(Book),Result);
		RaidPages(UQRColonyBoardComponent::Get(Book),Result);
		for (const auto& Page : Guides)
		{
			FQRCodexEntry E;
			E.Id=Page.Id;
			E.Category=TEXT("Survival");
			E.DisplayName=FText::FromString(Page.Heading);
			E.State=State::Known;
			Result.Add(E);
		}
		for (FName Cat : Book->GetKnownCategories())
		{
			if (Cat.IsNone() || Cat==UQRPaperDirector::Section) continue;
			for (auto& E : Book->GetEntriesByCategory(Cat))
			{
				if (E.Id.IsNone() || E.State==State::Undiscovered || Guide(E.Id) || Site(Book,E.Id)) continue;
				E.Category=Section(Cat);
				Result.Add(MoveTemp(E));
			}
		}
		SentPlaces(UQRColonyBoardComponent::Get(Book),Result);
		SitePages(Book,Result);
		PaperPages(UQRColonyBoardComponent::Get(Book),Result);
		return Result;
	}

	// What the list and the open page are made of, in one line each. The open
	// journal compares them now and then and is written again when one changed:
	// a line on a mission, a new raid, a site somebody else has studied.
	FString ListMark(UQRCodexSubsystem* Book)
	{
		FString Out;
		for (const FQRCodexEntry& E : Visible(Book))
			Out+=E.Id.ToString()+FString::Printf(TEXT("|%d|"),int32(E.State))+E.DisplayName.ToString()+TEXT(";");
		return Out;
	}
	FString PageMark(UQRCodexSubsystem* Book, FName Id, APawn* Reader)
	{
		const UQRColonyBoardComponent* Board=UQRColonyBoardComponent::Get(Book);
		if (const int32 Index=StoryIndex(Id); Index!=INDEX_NONE)
		{
			if (!Board || !Board->Story.bOn) return FString();
			const FQRStoryBoard& Told=Board->Story;
			if (Index<0 || Index>=QRStory::Count) return FString::Join(Told.Report,TEXT("|"));
			FString Out=FString::Printf(TEXT("%lld|%d|"),Told.Finished,int32(Told.Ending));
			for (int32 I=0; I<QRStory::LineCount(QRStory::Table[Index]); ++I)
				Out+=QRStoryText::ReadoutOf(Told,Index,I)+(QRStoryText::LineMetOf(Told,Index,I) ? TEXT("+") : TEXT("-"));
			Out+=QRStoryText::Hint(QRStory::Table[Index],Told,Reader,true);
			return Index==QRStory::RootHold ? Out+QRStoryText::RootWords(Told) : Out;
		}
		if (Id==TrailId) return Board ? UQRStoryDirector::TrailTitle(Board->Story)+UQRStoryDirector::TrailText(Board->Story) : FString();
		if (IsRecord(Id))
		{
			if (!Board) return FString();
			const FQRLegacyBoard& Told=Board->Legacy;
			return Told.Trouble+FString::Join(Told.Ways,TEXT("|"))+FString::Join(Told.Camps,TEXT("|"))+FString::Join(Told.Page,TEXT("|"))+
				FString::Printf(TEXT("|%d%d"),Told.EndDay,Told.bOver ? 1 : 0);
		}
		if (const FQRRaidReport* Told=Raid(Book,Id)) return Told->Title+FString::Join(Told->Lines,TEXT("|"));
		if (const AQRRemnantSite* Place=Site(Book,Id)) return Place->GetPageText()+FString::Printf(TEXT("|%d"),int32(Place->GetVisited()));
		if (Guide(Id) || PaperRow(Id)>=0 || Fact(Id)) return FString();
		const FQRCodexEntry E=Entry(Book,Id);
		return FString::Printf(TEXT("%d|%d|"),int32(E.State),E.SeenCount)+E.Description.ToString();
	}

	FString Title(const FQRCodexEntry& E)
	{
		if (E.State==State::Undiscovered) return TEXT("Unidentified");
		// An entry without a written name still reads as words, never as its row id.
		return E.DisplayName.IsEmpty() ? FQRItemCatalog::DisplayNameOf(E.Id).ToString() : E.DisplayName.ToString();
	}
}

TSharedRef<SWidget> UQRCodexWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		auto* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;
		auto* Body = QRFieldBrowser::Panel(WidgetTree,Canvas,TEXT("FIELD JOURNAL"));
		CategoryTabs = WidgetTree->ConstructWidget<UWrapBox>(UWrapBox::StaticClass());
		CategoryTabs->SetInnerSlotPadding(FVector2D(5,5));
		Body->AddChildToVerticalBox(CategoryTabs)->SetPadding(FMargin(0,0,0,10));
		Search = QRFieldMenu::SearchBox(WidgetTree,Body,TEXT("Search records, guide text or discovery stage"));
		Search->OnTextChanged.AddDynamic(this,&UQRCodexWidget::HandleSearch);
		ProgressText = QRFieldUI::Line(WidgetTree,Body,TEXT(""),12,QRFieldUI::Dawn);
		auto* Row = QRFieldBrowser::Split(WidgetTree,Body);
		EntryList = QRFieldBrowser::Scroll(WidgetTree,QRFieldBrowser::Pane(WidgetTree,Row,3));
		Detail = QRFieldBrowser::Scroll(WidgetTree,QRFieldBrowser::Pane(WidgetTree,Row,4));
		QRFieldUI::MenuAction(WidgetTree,Body,TEXT("Close journal    /    Esc                  Hold V in the field to study wildlife"))->OnClicked.AddDynamic(this,&UQRCodexWidget::HandleClose);
	}
	return Super::RebuildWidget();
}

void UQRCodexWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (GetWorld()) Codex = GetWorld()->GetSubsystem<UQRCodexSubsystem>();
	if (Codex) Codex->OnEntryUpdated.AddUniqueDynamic(this,&UQRCodexWidget::HandleDiscovery);
	RefreshJournal();
}

void UQRCodexWidget::NativeDestruct()
{
	if (Codex) Codex->OnEntryUpdated.RemoveDynamic(this,&UQRCodexWidget::HandleDiscovery);
	if (CouncilHandle.IsValid())
		if (UQRColonyRelayComponent* Relay=UQRColonyRelayComponent::For(Cast<AQRCharacter>(GetOwningPlayerPawn())))
			Relay->OnAnswer.Remove(CouncilHandle);
	CouncilHandle.Reset();
	Codex = nullptr;
	Super::NativeDestruct();
}

void UQRCodexWidget::HandleDiscovery(FName, EQRCodexDiscoveryState)
{
	LiveCheck = 0.0f;   // the next frame looks (NativeTick)
}

void UQRCodexWidget::HandleSearch(const FText& Text)
{
	Query = Text.ToString().TrimStartAndEnd();
	RefreshEntryList();
}

void UQRCodexWidget::SetCategory(FName Category)
{
	CurrentCategory = QRJournal::Section(Category);
	RefreshJournal();
}

void UQRCodexWidget::RefreshJournal()
{
	RefreshCategories();
	RefreshEntryList();
}

void UQRCodexWidget::RefreshCategories()
{
	if (!CategoryTabs || !Codex) return;
	CategoryTabs->ClearChildren();
	TArray<FName> Categories = {NAME_None,QRJournal::StorySection,TEXT("Flora"),TEXT("Fauna"),TEXT("Survival"),
		TEXT("Item"),TEXT("Biome"),TEXT("POI")};
	const auto Records = QRJournal::Visible(Codex);
	TMap<FName,int32> Counts;
	for (const auto& E : Records)
	{
		Categories.AddUnique(E.Category);
		++Counts.FindOrAdd(E.Category);
	}
	if (!Categories.Contains(CurrentCategory)) CurrentCategory=NAME_None;
	for (FName Cat : Categories)
	{
		auto* B = WidgetTree->ConstructWidget<UQRCodexCategoryButton>(UQRCodexCategoryButton::StaticClass());
		B->Category = Cat;
		B->Owner = this;
		const bool bCurrent = Cat==CurrentCategory;
		QRFieldUI::Style(B,bCurrent ? QRFieldUI::Action : QRFieldUI::Well,10,6);
		const int32 Total = Cat.IsNone() ? Records.Num() : Counts.FindRef(Cat);
		auto* Tab = QRFieldMenu::Card(WidgetTree,B);
		QRFieldUI::Line(WidgetTree,Tab,QRJournal::Label(Cat)+FString::Printf(TEXT("   %d"),Total),
			12,bCurrent ? QRFieldUI::Dawn : QRFieldUI::Paper);
		Tab->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,bCurrent ? QRFieldUI::Dawn : QRFieldUI::Well,2));
		CategoryTabs->AddChild(B);
	}
}

void UQRCodexWidget::RefreshEntryList()
{
	if (!EntryList || !Codex || !ProgressText) return;
	auto Entries = QRJournal::Visible(Codex);
	using QRJournal::Title;
	using QRJournal::Stage;
	Entries.RemoveAll([this](const FQRCodexEntry& E)
	{
		if (!CurrentCategory.IsNone() && E.Category!=CurrentCategory) return true;
		if (Query.IsEmpty() || Title(E).Contains(Query) || QRJournal::Label(E.Category).Contains(Query)) return false;
		if (const auto* Page=QRJournal::Guide(E.Id))
			return !FString(Page->Note).Contains(Query) && !FString(TEXT("Guide")).Contains(Query);
		if (const int32 Row=QRJournal::PaperRow(E.Id); Row>=0)
			return !FString(UTF8_TO_TCHAR(QRPaper::Table[Row].Words)).Contains(Query) && !FString(UTF8_TO_TCHAR(QRPaper::Table[Row].By)).Contains(Query);
		if (const auto* Known=QRJournal::Fact(E.Id)) return !FString(UTF8_TO_TCHAR(Known->Words)).Contains(Query);
		if (const auto* Told=QRJournal::Raid(Codex,E.Id))
			return !FString::Join(Told->Lines,TEXT(" ")).Contains(Query);
		if (E.State>=EQRCodexDiscoveryState::Known && E.Description.ToString().Contains(Query)) return false;
		return !FString(Stage(E.State)).Contains(Query);
	});
	Entries.Sort([](const FQRCodexEntry& A,const FQRCodexEntry& B)
	{
		// The story first and in the order it happened; the rest by name.
		const int32 ChapterA=QRJournal::StoryIndex(A.Id), ChapterB=QRJournal::StoryIndex(B.Id);
		if (ChapterA!=INDEX_NONE || ChapterB!=INDEX_NONE)
			return ChapterB==INDEX_NONE || (ChapterA!=INDEX_NONE && ChapterA<ChapterB);
		const int32 RaidA=QRJournal::RaidIndex(A.Id), RaidB=QRJournal::RaidIndex(B.Id);
		if (RaidA!=INDEX_NONE || RaidB!=INDEX_NONE)
			return RaidB==INDEX_NONE || (RaidA!=INDEX_NONE && RaidA<RaidB);
		return QRJournal::Title(A)<QRJournal::Title(B);
	});
	if (!Entries.ContainsByPredicate([this](const FQRCodexEntry& E){return E.Id==SelectedId;}))
		SelectedId = Entries.IsEmpty() ? NAME_None : Entries[0].Id;

	ListSeen = QRJournal::ListMark(Codex);
	EntryList->ClearChildren();
	EntryList->ScrollToStart();
	int32 Complete = 0, GuideCount = 0;
	for (const auto& E : Entries)
	{
		const bool bChapter = QRJournal::StoryIndex(E.Id)!=INDEX_NONE;
		const bool bNote = QRJournal::PaperRow(E.Id)>=0, bKnownPage = QRJournal::Fact(E.Id)!=nullptr;
		const bool bGuide = bChapter || bNote || bKnownPage || QRJournal::IsRecord(E.Id) || QRJournal::RaidIndex(E.Id)!=INDEX_NONE || QRJournal::Guide(E.Id)!=nullptr;
		if (bGuide) ++GuideCount;
		else if (E.State>=EQRCodexDiscoveryState::Known) ++Complete;
		auto* B = WidgetTree->ConstructWidget<UQRCodexCategoryButton>(UQRCodexCategoryButton::StaticClass());
		B->EntryId = E.Id;
		B->Owner = this;
		QRFieldUI::Style(B,E.Id==SelectedId ? QRFieldUI::Action : QRFieldUI::Well);
		auto* Card = QRFieldMenu::Card(WidgetTree,B);
		QRFieldMenu::Wrap(WidgetTree,Card,Title(E),15,QRFieldUI::Paper,3);
		QRFieldMenu::Wrap(WidgetTree,Card,QRJournal::Label(E.Category)+TEXT("    /    ")+(bChapter ? (E.State>=EQRCodexDiscoveryState::Known ? TEXT("Done") : TEXT("Now")) : !bGuide ? Stage(E.State) :
			bNote ? TEXT("Note") : bKnownPage || QRJournal::IsRecord(E.Id) ? TEXT("Record") : QRJournal::RaidIndex(E.Id)!=INDEX_NONE ? TEXT("Report") : TEXT("Guide")),
			11,E.State>=EQRCodexDiscoveryState::Known ? QRFieldUI::Dawn : QRFieldUI::Ice);
		EntryList->AddChild(B);
	}
	ProgressText->SetText(FText::FromString(FString::Printf(TEXT("%d discoveries    /    %d researched or mastered    /    %d pages of story, notes, raids and guides"),Entries.Num()-GuideCount,Complete,GuideCount)));
	ShowDetail();
}

void UQRCodexWidget::OpenStudy(FName Id)
{
	if (Search) Search->SetText(FText::GetEmpty());
	Query.Reset();
	// Wherever that page is filed: an animal, a plant, a note.
	const auto Pages = QRJournal::Visible(Codex);
	const FQRCodexEntry* Wanted = Pages.FindByPredicate([Id](const FQRCodexEntry& E) { return E.Id==Id; });
	SetCategory(Wanted ? Wanted->Category : FName(TEXT("Fauna")));
	SelectEntry(Id);
	if (!EntryList) return;
	for (int32 I=0; I<EntryList->GetChildrenCount(); ++I)
	{
		auto* B = Cast<UQRCodexCategoryButton>(EntryList->GetChildAt(I));
		if (B && B->EntryId==Id) EntryList->ScrollWidgetIntoView(B,false);
	}
}

void UQRCodexWidget::SelectEntry(FName Id)
{
	SelectedId = Id;
	if (!EntryList) return;
	for (int32 I=0; I<EntryList->GetChildrenCount(); ++I)
		if (auto* B = Cast<UQRCodexCategoryButton>(EntryList->GetChildAt(I)))
			QRFieldUI::Style(B,B->EntryId==Id ? QRFieldUI::Action : QRFieldUI::Well);
	ShowDetail();
}

void UQRCodexWidget::ShowDetail()
{
	if (!Detail || !Codex) return;
	PageSeen = QRJournal::PageMark(Codex,SelectedId,GetOwningPlayerPawn());
	auto* Body = QRFieldBrowser::Page(WidgetTree,Detail);
	if (SelectedId.IsNone())
	{
		if (Query.IsEmpty() && CurrentCategory!=TEXT("Fauna"))
		{
			QRFieldMenu::Wrap(WidgetTree,Body,QRJournal::Label(CurrentCategory),21,QRFieldUI::Paper,10);
			QRFieldMenu::Wrap(WidgetTree,Body,TEXT("No discoveries recorded here yet. Open Survival for field techniques."),14,QRFieldUI::Soft);
			return;
		}
		QRFieldMenu::Wrap(WidgetTree,Body,Query.IsEmpty()
			? TEXT("Explore to fill your journal. Aim at an animal or its remains within 35 m and hold V to study it.")
			: TEXT("No matching records. Try All entries or press Esc to clear the search."),14,QRFieldUI::Soft);
		return;
	}
	if (QRJournal::StoryIndex(SelectedId)!=INDEX_NONE)
	{
		ShowStoryPage(Body);
		return;
	}
	if (const auto* Told = QRJournal::Raid(Codex,SelectedId))
	{
		const int32 Minutes = FMath::Clamp(FMath::RoundToInt(Told->Hour*60.f),0,24*60-1);
		QRFieldMenu::Wrap(WidgetTree,Body,FString::Printf(TEXT("RAIDS    /    DAY %d, %02d:%02d"),Told->Day,Minutes/60,Minutes%60),
			12,QRFieldUI::Dawn,6,90);
		QRFieldMenu::Wrap(WidgetTree,Body,Told->Title,21,QRFieldUI::Paper,12);
		Body->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,Told->bLoss ? QRFieldUI::Dawn : QRFieldUI::Action,2));
		for (const FString& Line : Told->Lines) QRFieldMenu::Wrap(WidgetTree,Body,Line,16,QRFieldUI::Paper,8);
		if (Told->Advice.Num()>0) QRFieldMenu::Wrap(WidgetTree,Body,TEXT("BEFORE THE NEXT ONE"),12,QRFieldUI::Ice,6,90);
		for (const FString& Line : Told->Advice) QRFieldMenu::Wrap(WidgetTree,Body,Line,15,QRFieldUI::Paper,8);
		return;
	}
	if (SelectedId==QRJournal::LeftId || SelectedId==QRJournal::RemainsId)
	{
		const UQRColonyBoardComponent* Told=UQRColonyBoardComponent::Get(this);
		if (!Told) return;
		const FQRLegacyBoard& Legacy=Told->Legacy;
		const bool bRemains=SelectedId==QRJournal::RemainsId;
		QRFieldMenu::Wrap(WidgetTree,Body,bRemains ? FString::Printf(TEXT("THE COLONY    /    DAY %d"),Legacy.EndDay) : FString(TEXT("THE COLONY    /    ITS PEOPLE")),
			12,QRFieldUI::Dawn,6,90);
		QRFieldMenu::Wrap(WidgetTree,Body,bRemains ? TEXT("What remains") : TEXT("People who break away"),21,QRFieldUI::Paper,12);
		Body->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,QRFieldUI::Dawn,2));
		if (bRemains)
		{
			for (const FString& Line : Legacy.Page) QRFieldMenu::Wrap(WidgetTree,Body,Line,16,QRFieldUI::Paper,10);
			QRFieldMenu::Wrap(WidgetTree,Body,UTF8_TO_TCHAR(QRLegacy::PageFooter(Legacy.bOver)),14,QRFieldUI::Soft,8);
			return;
		}
		if (!Legacy.Trouble.IsEmpty()) QRFieldMenu::Wrap(WidgetTree,Body,Legacy.Trouble,16,QRFieldUI::Paper,10);
		if (Legacy.Ways.Num()>0) QRFieldMenu::Wrap(WidgetTree,Body,TEXT("WHAT WOULD KEEP THEM"),12,QRFieldUI::Ice,6,90);
		for (const FString& Line : Legacy.Ways) QRFieldMenu::Wrap(WidgetTree,Body,Line,15,QRFieldUI::Paper,8);
		if (Legacy.Camps.Num()>0) QRFieldMenu::Wrap(WidgetTree,Body,TEXT("THOSE WHO WENT"),12,QRFieldUI::Ice,6,90);
		for (const FString& Line : Legacy.Camps) QRFieldMenu::Wrap(WidgetTree,Body,Line,15,QRFieldUI::Paper,8);
		return;
	}
	if (SelectedId==QRJournal::TrailId)
	{
		const UQRColonyBoardComponent* Told=UQRColonyBoardComponent::Get(this);
		if (!Told) return;
		QRFieldMenu::Wrap(WidgetTree,Body,TEXT("STORY    /    THE CAPITAL"),12,QRFieldUI::Dawn,6,90);
		QRFieldMenu::Wrap(WidgetTree,Body,UQRStoryDirector::TrailTitle(Told->Story),21,QRFieldUI::Paper,12);
		Body->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,QRFieldUI::Action,2));
		QRFieldMenu::Wrap(WidgetTree,Body,UQRStoryDirector::TrailText(Told->Story),15,QRFieldUI::Paper,10);
		return;
	}
	if (const AQRRemnantSite* Place = QRJournal::Site(Codex,SelectedId))
	{
		QRFieldMenu::Wrap(WidgetTree,Body,Place->GetVisited()>1 ? TEXT("REMNANTS    /    STUDIED") : TEXT("REMNANTS    /    SEEN, NOT STUDIED YET"),12,QRFieldUI::Dawn,6,90);
		QRFieldMenu::Wrap(WidgetTree,Body,Place->GetSiteName(),21,QRFieldUI::Paper,12);
		Body->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,QRFieldUI::Action,2));
		QRFieldMenu::Wrap(WidgetTree,Body,Place->GetPageText(),15,QRFieldUI::Paper,10);
		return;
	}
	const auto Paragraphs=[&](const char* Words,int32 Size)
	{
		TArray<FString> Parts;
		FString(UTF8_TO_TCHAR(Words)).ParseIntoArray(Parts,TEXT("|"));
		for (const FString& Part : Parts) QRFieldMenu::Wrap(WidgetTree,Body,Part,Size,QRFieldUI::Paper,10);
	};
	if (const int32 Row=QRJournal::PaperRow(SelectedId); Row>=0)
	{
		const UQRColonyBoardComponent* Told=UQRColonyBoardComponent::Get(this);
		const FQRPaperNote* Note=Told ? Told->Papers.FindByPredicate([this](const FQRPaperNote& One) { return One.Id==SelectedId; }) : nullptr;
		if (!Note) return;
		QRFieldMenu::Wrap(WidgetTree,Body,FString::Printf(TEXT("RECOVERED NOTES    /    %d OF %d FOUND"),Told->Papers.Num(),QRPaper::Count),12,QRFieldUI::Dawn,6,90);
		QRFieldMenu::Wrap(WidgetTree,Body,UTF8_TO_TCHAR(QRPaper::Table[Row].Title),21,QRFieldUI::Paper,4);
		QRFieldMenu::Wrap(WidgetTree,Body,UTF8_TO_TCHAR(QRPaper::Table[Row].By),13,QRFieldUI::Ice,12);
		Body->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,QRFieldUI::Action,2));
		Paragraphs(QRPaper::Table[Row].Words,16);
		QRFieldMenu::Wrap(WidgetTree,Body,Note->Where,13,QRFieldUI::Soft);
		return;
	}
	if (const auto* Known=QRJournal::Fact(SelectedId))
	{
		QRFieldMenu::Wrap(WidgetTree,Body,FString(UTF8_TO_TCHAR(Known->Section)).ToUpper()+TEXT("    /    WHAT IS KNOWN"),12,QRFieldUI::Dawn,6,90);
		QRFieldMenu::Wrap(WidgetTree,Body,UTF8_TO_TCHAR(Known->Title),21,QRFieldUI::Paper,12);
		Body->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,QRFieldUI::Action,2));
		Paragraphs(Known->Words,16);
		return;
	}
	if (const auto* Page = QRJournal::Guide(SelectedId))
	{
		QRFieldMenu::Wrap(WidgetTree,Body,TEXT("SURVIVAL    /    FIELD GUIDE"),12,QRFieldUI::Dawn,6,90);
		QRFieldMenu::Wrap(WidgetTree,Body,Page->Heading,21,QRFieldUI::Paper,12);
		Body->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,QRFieldUI::Action,2));
		if (Page->Art)
			if (auto* Def = UQRItemDefinition::FindById(FName(Page->Art)))
				QRFieldBrowser::Item(WidgetTree,Body,Def);
		QRFieldMenu::Wrap(WidgetTree,Body,Page->Note,16,QRFieldUI::Paper,10);
		return;
	}
	const auto E = QRJournal::Entry(Codex,SelectedId);
	if (E.Id.IsNone() || E.State==EQRCodexDiscoveryState::Undiscovered) return;
	QRFieldMenu::Wrap(WidgetTree,Body,QRJournal::Label(QRJournal::Section(E.Category)).ToUpper()+TEXT("    /    ")+QRJournal::Stage(E.State),12,QRFieldUI::Dawn,6,90);
	QRFieldMenu::Wrap(WidgetTree,Body,QRJournal::Title(E),21,QRFieldUI::Paper,12);
	Body->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,QRFieldUI::Action,2));
	QRFieldMenu::Wrap(WidgetTree,Body,FString::Printf(TEXT("Records    /    %d"),E.SeenCount),13,QRFieldUI::Soft,6);
	if (E.FirstSeen.GetTicks()>0)
		QRFieldMenu::Wrap(WidgetTree,Body,FString(TEXT("First logged    /    "))+E.FirstSeen.ToString(TEXT("%Y-%m-%d %H:%M UTC")),12,QRFieldUI::Soft,12);
	using Discovery = EQRCodexDiscoveryState;
	auto SectionHeading = [&](const TCHAR* Heading)
	{
		QRFieldMenu::Wrap(WidgetTree,Body,Heading,12,QRFieldUI::Ice,6,90);
	};
	if (E.State<Discovery::Known)
	{
		SectionHeading(TEXT("FIELD NOTES"));
		const TCHAR* Prompt = nullptr;
		if (E.State==Discovery::Pending) Prompt=TEXT("Research pending.");
		else if (E.Category==TEXT("Fauna")) Prompt=TEXT("Study a living specimen or its remains with V. Look for young nearby before approaching.");
		else if (E.Category==TEXT("Flora")) Prompt=TEXT("Where does it grow? Check the soil, canopy cover and distance from water.");
		else if (E.Category==TEXT("Biome")) Prompt=TEXT("Watch the transition at the edge. Which plants and animals cross it?");
		else if (E.Category==TEXT("POI")) Prompt=TEXT("Look for tracks, shelter and a safe route back.");
		else if (E.Category==TEXT("Item")) Prompt=TEXT("Check available recipes before using the last of this supply.");
		else if (QRJournal::Section(E.Category)==TEXT("Remnant")) Prompt=TEXT("Watch for changes in light or sound as you approach.");
		if (Prompt) QRFieldMenu::Wrap(WidgetTree,Body,Prompt,15,QRFieldUI::Paper,12);
		else QRFieldMenu::Wrap(WidgetTree,Body,TEXT("Contact logged. No further details confirmed."),15,QRFieldUI::Soft,12);
	}
	FText Copy = E.Description;
	if (E.Category==TEXT("Item") && E.State>=EQRCodexDiscoveryState::Sampled)
	{
		if (auto* Def = UQRItemDefinition::FindById(E.Id))
		{
			SectionHeading(TEXT("HANDLING"));
			QRFieldBrowser::Item(WidgetTree,Body,Def);
			if (Copy.IsEmpty()) Copy = Def->Description;
		}
	}
	if (E.State>=EQRCodexDiscoveryState::Known && !Copy.IsEmpty())
	{
		SectionHeading(E.Category==TEXT("Fauna") ? TEXT("FIELD STUDY") : TEXT("FINDINGS"));
		QRFieldMenu::Wrap(WidgetTree,Body,QRKeys::Say(Copy.ToString()),15,QRFieldUI::Paper);
	}
}

// One chapter of the main story: why, what was asked, and what it changed.
// The current chapter shows live counts; The Last Council carries the choice.
void UQRCodexWidget::ShowStoryPage(UVerticalBox* Body)
{
	const UQRColonyBoardComponent* Board=UQRColonyBoardComponent::Get(this);
	const int32 Index=QRJournal::StoryIndex(SelectedId);
	if (!Board || !Board->Story.bOn) return;
	const FQRStoryBoard& Told=Board->Story;
	if (Index==QRJournal::RecordPage)
	{
		QRFieldMenu::Wrap(WidgetTree,Body,TEXT("STORY    /    EPILOGUE"),12,QRFieldUI::Dawn,6,90);
		QRFieldMenu::Wrap(WidgetTree,Body,TEXT("The colony's record"),21,QRFieldUI::Paper,12);
		Body->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,QRFieldUI::Action,2));
		for (const FString& Sentence : Told.Report) QRFieldMenu::Wrap(WidgetTree,Body,Sentence,16,QRFieldUI::Paper,10);
		QRFieldMenu::Wrap(WidgetTree,Body,QRStoryText::Words(QRStory::ReportFooter(QRStory::Ending(Told.Ending))),13,QRFieldUI::Soft);
		return;
	}
	if (Index<0 || Index>=QRStory::Count) return;
	const QRStory::Row& Row=QRStory::Table[Index];
	const bool bDone=(Told.Finished>>Index)&1;
	const bool bNow=QRStoryText::IsOpen(Told,Index);
	const FString Act=Row.Act>=6 ? FString(TEXT("EPILOGUE"))
		: FString::Printf(TEXT("ACT %d    /    %s"),Row.Act,*QRStoryText::Words(QRStory::ActNames[Row.Act]).ToUpper());
	QRFieldMenu::Wrap(WidgetTree,Body,FString(TEXT("STORY    /    "))+Act,12,QRFieldUI::Dawn,6,90);
	QRFieldMenu::Wrap(WidgetTree,Body,QRStoryText::Words(Row.Title),21,QRFieldUI::Paper,12);
	Body->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,QRFieldUI::Action,2));
	QRFieldMenu::Wrap(WidgetTree,Body,QRStoryText::Words(Row.Story),16,QRFieldUI::Paper,12);
	QRFieldMenu::Wrap(WidgetTree,Body,bNow ? TEXT("TO DO") : TEXT("WHAT IT TOOK"),12,QRFieldUI::Ice,6,90);
	for (int32 I=0; I<QRStory::LineCount(Row); ++I)
	{
		FString Copy=QRStoryText::Words(Row.Lines[I].Text);
		if (bNow)
		{
			const FString Amount=QRStoryText::ReadoutOf(Told,Index,I);
			if (!Amount.IsEmpty()) Copy+=TEXT("    /    ")+Amount;
		}
		QRFieldMenu::Wrap(WidgetTree,Body,Copy,15,bNow && !QRStoryText::LineMetOf(Told,Index,I) ? QRFieldUI::Paper : QRFieldUI::Soft,4);
	}
	if (bDone)
	{
		if (Row.Changed[0])
		{
			QRFieldMenu::Wrap(WidgetTree,Body,TEXT("WHAT IT CHANGED"),12,QRFieldUI::Ice,6,90);
			QRFieldMenu::Wrap(WidgetTree,Body,QRStoryText::Words(Row.Changed),15,QRFieldUI::Paper,10);
		}
		const int32 Day=Told.DoneDays.IsValidIndex(Index) ? Told.DoneDays[Index] : 0;
		if (Day>0) QRFieldMenu::Wrap(WidgetTree,Body,FString::Printf(TEXT("Finished on day %d."),Day),13,QRFieldUI::Soft);
		return;
	}
	const FString Help=QRStoryText::Hint(Row,Told,GetOwningPlayerPawn(),true);
	if (!Help.IsEmpty() && Index!=QRStory::Council)
	{
		QRFieldMenu::Wrap(WidgetTree,Body,TEXT("HOW"),12,QRFieldUI::Ice,6,90);
		QRFieldMenu::Wrap(WidgetTree,Body,Help,15,QRFieldUI::Paper,10);
	}
	if (QRStory::IsWay(Index))
		QRFieldMenu::Wrap(WidgetTree,Body,TEXT("There are several ways to the council: a signal, a craft, a camp that lasts, or knowing what the Remnant sites answer to. Any one of them opens it, and the others stay open until the council has chosen."),13,QRFieldUI::Soft);
	if (Index==QRStory::RootHold) ShowUndertaking(Body);
	if (Index!=QRStory::Council) return;

	// The council. Every course is named; only one the camp can really
	// follow can be chosen, and the others say what is missing.
	QRFieldMenu::Wrap(WidgetTree,Body,TEXT("THE CHOICE"),12,QRFieldUI::Ice,6,90);
	if (!CouncilNotice.IsEmpty()) QRFieldMenu::Wrap(WidgetTree,Body,CouncilNotice,15,QRFieldUI::Dawn,10);
	if (bCouncilDone || Told.Ending!=0) return;
	QRFieldMenu::Wrap(WidgetTree,Body,TEXT("This cannot be taken back. Everyone in the camp lives with it."),14,QRFieldUI::Soft,10);
	for (const QRStory::Ending Path : {QRStory::Ending::Settlement,QRStory::Ending::Rescue,QRStory::Ending::Escape,QRStory::Ending::RootCause})
	{
		const FString Name=QRStoryText::Words(QRStory::EndingName(Path));
		if (const char* Why=QRStory::EndingBlock(Path,QRStory::Mask(Told.Finished)))
		{
			QRFieldMenu::Wrap(WidgetTree,Body,Name,15,QRFieldUI::Soft,2);
			QRFieldMenu::Wrap(WidgetTree,Body,QRStoryText::Words(Why),13,QRFieldUI::Soft,10);
			continue;
		}
		AddOrder(Body,uint8(Path),Name,QRStoryText::Words(QRStory::EndingPromise(Path)));
	}
}

// A button that sends something to the host: a choice of the council, or an order.
UQRCodexCategoryButton* UQRCodexWidget::AddOrder(UVerticalBox* Body, uint8 Course, const FString& Title, const FString& Line)
{
	auto* Choice=WidgetTree->ConstructWidget<UQRCodexCategoryButton>(UQRCodexCategoryButton::StaticClass());
	Choice->Course=Course;
	Choice->Owner=this;
	QRFieldUI::Style(Choice,QRFieldUI::Action);
	auto* Face=QRFieldMenu::Card(WidgetTree,Choice);
	QRFieldMenu::Wrap(WidgetTree,Face,Title,16,QRFieldUI::Paper,2);
	if (!Line.IsEmpty()) QRFieldMenu::Wrap(WidgetTree,Face,Line,13,QRFieldUI::Ice);
	Body->AddChildToVerticalBox(Choice)->SetPadding(FMargin(0,0,0,10));
	return Choice;
}

// All at Once: the three ways with their prices, and the sites one by one with
// who keeps them. Everything here was worked out by the host.
void UQRCodexWidget::ShowUndertaking(UVerticalBox* Body)
{
	using EOrder=UQRStoryDirector::EOrder;
	const UQRColonyBoardComponent* Board=UQRColonyBoardComponent::Get(this);
	if (!Board) return;
	const FQRRootBoard& Told=Board->Story.Root;
	if (!OrderNotice.IsEmpty()) QRFieldMenu::Wrap(WidgetTree,Body,OrderNotice,15,QRFieldUI::Dawn,10);

	const bool bRuns=Told.Stage==uint8(QRRoot::EStage::Running);
	QRFieldMenu::Wrap(WidgetTree,Body,bRuns ? TEXT("THE WAY YOU CHOSE") : TEXT("THREE WAYS TO GO ABOUT IT"),12,QRFieldUI::Ice,6,90);
	for (int32 I=1; I<int32(QRRoot::EWay::Count); ++I)
	{
		const QRRoot::FWay& Way=QRRoot::Of(QRRoot::EWay(I));
		const FString Name=QRStoryText::Words(Way.Name), Price=QRStoryText::Words(Way.What), After=TEXT("Afterwards: ")+QRStoryText::Words(Way.After);
		const FString Shut=Told.Shut.IsValidIndex(I) ? Told.Shut[I] : FString();
		if (Told.Way==I)
		{
			QRFieldMenu::Wrap(WidgetTree,Body,Name+TEXT("    /    chosen"),16,QRFieldUI::Paper,2);
			QRFieldMenu::Wrap(WidgetTree,Body,Price,14,QRFieldUI::Paper,2);
			QRFieldMenu::Wrap(WidgetTree,Body,After,14,QRFieldUI::Paper,12);
		}
		else if (bRuns) continue;
		else if (!Shut.IsEmpty())
		{
			QRFieldMenu::Wrap(WidgetTree,Body,Name,15,QRFieldUI::Soft,2);
			QRFieldMenu::Wrap(WidgetTree,Body,Shut,13,QRFieldUI::Soft,12);
		}
		else AddOrder(Body,UQRStoryDirector::OrderOf(EOrder::Choose,I),Name,Price+TEXT(" ")+After);
	}

	QRFieldMenu::Wrap(WidgetTree,Body,TEXT("THE SITES YOU KNOW"),12,QRFieldUI::Ice,6,90);
	if (Told.Sites.IsEmpty()) QRFieldMenu::Wrap(WidgetTree,Body,TEXT("None yet."),14,QRFieldUI::Soft,10);
	for (const FQRRootRow& Site : Told.Sites)
	{
		QRFieldMenu::Wrap(WidgetTree,Body,Site.Name,16,QRFieldUI::Paper,2);
		QRFieldMenu::Wrap(WidgetTree,Body,Site.Words,14,Site.Orders ? QRFieldUI::Paper : QRFieldUI::Soft,Site.Orders ? 6 : 12);
		if (Site.Orders & 1) AddOrder(Body,UQRStoryDirector::OrderOf(EOrder::Send,Site.Number),TEXT("Send somebody to keep it"),
			TEXT("Whoever suits the work best and can be spared goes there on foot."));
		if (Site.Orders & 2) AddOrder(Body,UQRStoryDirector::OrderOf(EOrder::Home,Site.Number),TEXT("Call everybody home from there"),FString());
	}
}

void UQRCodexWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry,DeltaTime);
	LiveCheck-=DeltaTime;
	if (LiveCheck>0.f || !Detail || !EntryList || !Codex) return;
	LiveCheck=2.f;
	const bool bList=QRJournal::ListMark(Codex)!=ListSeen;
	if (!bList && QRJournal::PageMark(Codex,SelectedId,GetOwningPlayerPawn())==PageSeen) return;
	// The reader stays where they were, in the list and on the page.
	const FName Reading=SelectedId;
	const float ListAt=EntryList->GetScrollOffset(), PageAt=Detail->GetScrollOffset();
	if (bList) RefreshJournal();
	else ShowDetail();
	if (bList) EntryList->SetScrollOffset(ListAt);
	if (SelectedId==Reading) Detail->SetScrollOffset(PageAt);
}

void UQRCodexWidget::CommitCourse(uint8 Course)
{
	UQRColonyRelayComponent* Relay=UQRColonyRelayComponent::For(Cast<AQRCharacter>(GetOwningPlayerPawn()));
	bOrderAsked=Course>=uint8(UQRStoryDirector::EOrder::Choose);
	if (!Relay)
	{
		(bOrderAsked ? OrderNotice : CouncilNotice)=TEXT("The camp cannot hear you right now. Try again in a moment.");
		ShowDetail();
		return;
	}
	if (!CouncilHandle.IsValid()) CouncilHandle=Relay->OnAnswer.AddUObject(this,&UQRCodexWidget::HandleCouncilAnswer);
	bCouncilAsked=true;
	Relay->Server_CommitCourse(Course);
}

void UQRCodexWidget::HandleCouncilAnswer(const FString& Message, bool bDone)
{
	// The same line carries settlement orders; only our own question is ours.
	if (!bCouncilAsked) return;
	bCouncilAsked=false;
	if (bOrderAsked) OrderNotice=Message;
	else
	{
		bCouncilDone=bDone;
		CouncilNotice=Message;
	}
	const float Offset=Detail && bOrderAsked ? Detail->GetScrollOffset() : 0.f;
	ShowDetail();
	if (Offset>0.f) Detail->SetScrollOffset(Offset);
}

void UQRCodexWidget::HandleClose()
{
	QRUISound::PlayClick(this);
	APlayerController* PC = GetOwningPlayer();
	RemoveFromParent();
	QRUIInput::ReturnToGame(PC);
}

FReply UQRCodexWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key)
{
	if (Key.GetKey()!=EKeys::Escape) return Super::NativeOnPreviewKeyDown(Geometry,Key);
	if (!Key.IsRepeat())
	{
		if (Search && !Search->GetText().IsEmpty())
		{
			Search->SetText(FText::GetEmpty());
			if (!Query.IsEmpty()) HandleSearch(FText::GetEmpty());
			SetKeyboardFocus();
		}
		else HandleClose();
	}
	return FReply::Handled();
}

FReply UQRCodexWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	// Do not forward clicks on empty panel space to gameplay.
	if (Event.GetEffectingButton()==EKeys::LeftMouseButton) return FReply::Handled();
	return Super::NativeOnMouseButtonDown(Geometry,Event);
}
