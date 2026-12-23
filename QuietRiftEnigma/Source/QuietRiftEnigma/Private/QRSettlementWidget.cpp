#include "QRSettlementWidget.h"
#include "QRColonyActorIndex.h"
#include "QRCharacter.h"
#include "QRCampFood.h"
#include "QRColonyBoardComponent.h"
#include "QRDepotActor.h"
#include "QRStockRules.h"
#include "QRMapRules.h"
#include "QRRouteNote.h"
#include "QRRouteRules.h"
#include "QRDragSled.h"
#include "Wildlife/QRPenRules.h"
#include "QRCropRules.h"
#include "QRFoodLore.h"
#include "QRFoodRules.h"
#include "QRFarmPlotActor.h"
#include "QRFoodStore.h"
#include "QRFieldMenu.h"
#include "QRFramePiece.h"
#include "QRPowerRules.h"
#include "QRGameState.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRSurvivalComponent.h"
#include "QRNPCColonist.h"
#include "QRTeamRules.h"
#include "QRUIInput.h"
#include "QRItemCatalog.h"
#include "QRUISound.h"
#include "QRKeys.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/ScrollBox.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace QRSettlement
{
	// Beds this depot serves: the same 80 m the work orders count stores in.
	static TArray<AQRFarmPlotActor*> Beds(UWorld* World,const AActor* Depot)
	{
		TArray<AQRFarmPlotActor*> List;
		for (TActorIterator<AQRFarmPlotActor> It(World); It; ++It)
			if (FVector::DistSquared(It->GetActorLocation(),Depot->GetActorLocation())<=8000.*8000.) List.Add(*It);
		return List;
	}
	static TArray<AQRNPCColonist*> DirtyFarmers(UWorld* World)
	{
		TArray<AQRNPCColonist*> List;
		for (AQRNPCColonist* It : UQRColonyActorIndex::Colonists(World))
			if (It->bRecruited && !It->IsColonistDead() && QRCrop::Dirty(It->CropContam)) List.Add(It);
		return List;
	}
	static const TCHAR* PrimaryFocus[]={TEXT("Doctrine  /  Work pace"),TEXT("Technique  /  Task skill"),
		TEXT("Logistics  /  Travel")};
	static const TCHAR* AlternateFocus[]={TEXT("Doctrine  /  Team morale"),TEXT("Technique  /  Faster setup"),
		TEXT("Logistics  /  Supply efficiency")};

	// The pens and who lives in them, then those that go free. What people
	// have to do about it stands in the animal's own line.
	// How the crew lives, one line a matter. Worries stand first.
	static void Living(const UQRColonyBoardComponent& Board,TFunctionRef<void(const FString&,bool)> Label)
	{
		if (Board.Camp.IsEmpty()) return;
		Label(TEXT("THE CAMP    /    What the crew lives on"),true);
		for (int32 Pass=0; Pass<2; ++Pass)
			for (const FQRCampLine& One : Board.Camp)
				if (One.bWorry==(Pass==0)) Label((One.bWorry ? TEXT("!  ") : TEXT(""))+One.Head+TEXT("    /    ")+One.Text,false);
	}
	static void Livestock(const UQRColonyBoardComponent& Board,TFunctionRef<void(const FString&,bool)> Label)
	{
		if (!Board.Pens.IsEmpty() || !Board.Animals.IsEmpty())
		{
			Label(TEXT("ANIMALS    /    Pens, fodder and health"),true);
			const auto Head=[&Label](const FQRAnimalNote& One)
			{
				const QRPen::EWorry Worry=QRPen::EWorry(One.Worry);
				FString Line=TEXT("        ")+(One.Name.IsEmpty() ? One.Kind : One.Name+TEXT(", ")+One.Kind);
				if (!One.Said.IsEmpty())
				{
					Label(Line+TEXT("    /    ")+One.Said,false);
					return;
				}
				if (One.bYoung) Line+=TEXT(", young");
				if (One.Trust<100) Line+=FString::Printf(TEXT("    /    trust %d %%"),One.Trust);
				if (Worry==QRPen::EWorry::Sick || Worry==QRPen::EWorry::Unseen)
					Line+=TEXT("    /    ")+FString(UTF8_TO_TCHAR(QRPen::Said(Worry)));
				if (One.Hunger>=20) Line+=FString::Printf(TEXT("    /    hungry %d %%"),One.Hunger);
				if (One.Thirst>=20) Line+=FString::Printf(TEXT("    /    thirsty %d %%"),One.Thirst);
				if (One.Upset>=20) Line+=FString::Printf(TEXT("    /    upset %d %%"),One.Upset);
				if (Worry==QRPen::EWorry::None && One.Upset<20) Line+=TEXT("    /    well");
				if (One.Training) Line+=FString::Printf(TEXT("    /    training %d of 3"),One.Training);
				FString Worn;
				for (int32 Row=0; Row<QRPen::GearCount; ++Row)
					if (One.Gear & (1<<Row))
						Worn+=(Worn.IsEmpty() ? TEXT("    /    ") : TEXT(", "))+
							FQRItemCatalog::DisplayNameOf(FName(UTF8_TO_TCHAR(QRPen::Gears[Row].Id))).ToString();
				Label(Line+Worn,false);
			};
			for (int32 I=0; I<Board.Pens.Num(); ++I)
			{
				const FQRPenNote& Pen=Board.Pens[I];
				FString Line=FString::Printf(TEXT("%s    /    %d of %d places    /    fodder for %d meals    /    water %d L"),
					*Pen.Name,Pen.Taken,Pen.Places,Pen.Meals,Pen.Litres);
				if (Pen.Dirt>=20) Line+=FString::Printf(TEXT("    /    dirt %d %%"),Pen.Dirt);
				if (Pen.Sickening>=40) Line+=FString::Printf(TEXT("    /    sickness close, %d %%"),Pen.Sickening);
				if (Pen.Gate) Line+=TEXT("    /    ")+FString(UTF8_TO_TCHAR(QRPen::Said(QRPen::EWorry(Pen.Gate))));
				Label(Line,false);
				for (const FQRAnimalNote& One : Board.Animals)
					if (One.Pen==I+1) Head(One);
			}
			bool bFree=false;
			for (const FQRAnimalNote& One : Board.Animals)
				if (One.Pen==0 || One.Pen>Board.Pens.Num())
				{
					if (!bFree) Label(TEXT("In no pen"),false);
					bFree=true;
					Head(One);
				}
		}
		if (!Board.Hunters.IsEmpty())
		{
			Label(TEXT("HUNTERS    /    What waits around the camp at night"),true);
			Label(Board.Hunters,false);
		}
		if (!Board.Grids.IsEmpty())
		{
			Label(TEXT("POWER    /    Crouch and press F at a power piece for the whole list"),true);
			for (int32 I=0; I<Board.Grids.Num(); ++I)
			{
				const FQRGridNote& Grid=Board.Grids[I];
				const QRPower::State Now=QRPower::State(Grid.State);
				if (Now==QRPower::State::Unplugged) continue;
				Label(FString::Printf(TEXT("Grid %d: %s    /    %s"),I+1,ANSI_TO_TCHAR(QRPower::StateWord(Now)),*Grid.Sum),false);
				if (Now!=QRPower::State::Powered && !Grid.Help.IsEmpty()) Label(Grid.Help[0],false);
			}
		}
		if (!Board.Legacy.Trouble.IsEmpty() || !Board.Legacy.Camps.IsEmpty())
		{
			Label(TEXT("PEOPLE    /    Who means to go, and who went"),true);
			if (!Board.Legacy.Trouble.IsEmpty()) Label(Board.Legacy.Trouble,false);
			for (const FString& Line : Board.Legacy.Ways) Label(Line,false);
			for (const FString& Line : Board.Legacy.Camps) Label(Line,false);
		}
	}

	static TArray<AQRNPCColonist*> Members(UWorld* World)
	{
		TArray<AQRNPCColonist*> List;
		for (AQRNPCColonist* It : UQRColonyActorIndex::Colonists(World))
			if (It->bRecruited && !It->IsColonistDead()) List.Add(It);
		List.Sort([](const AQRNPCColonist& A,const AQRNPCColonist& B)
		{
			if (A.Leads()!=B.Leads()) return A.Leads();
			return A.DisplayName.ToString()<B.DisplayName.ToString();
		});
		return List;
	}

	static AQRNPCColonist* Resident(const TArray<AQRNPCColonist*>& Crew, AQRFramePiece* Site)
	{
		// A guest can open the panel before the piece's id has arrived.
		const FGuid Place=Site->Guid();
		if (!Place.IsValid()) return nullptr;
		for (auto* C : Crew)
			if (C->Career.Bunk==Place || C->Career.Office==Place || C->Career.School==Place) return C;
		return nullptr;
	}

	static FString Bill(const AQRNPCColonist* C,int32 AuraIndex,int32 Count)
	{
		const auto Cost=QRTeam::Trial(C->Career.Auras[AuraIndex].Tier,Count,C->Career.Trials);
		return FString::Printf(TEXT("%d days   /   %d Proof Tokens\n%d food    %d medicine    %d scrap metal"),
			Cost.Days,Cost.Tokens,Cost.Food,Cost.Meds,Cost.Parts);
	}
}

void UQRSettlementAction::Press()
{
	if (auto* Menu=Panel.Get())
	{
		Menu->PressedRecord=RecordId;
		Menu->Execute(Action,Subject.Get(),Offer);
	}
}

UQRSettlementWidget::UQRSettlementWidget(const FObjectInitializer& Init) : Super(Init)
{
	SetIsFocusable(true);
}

TSharedRef<SWidget> UQRSettlementWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		auto* Canvas=WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget=Canvas;
		Canvas->SetVisibility(ESlateVisibility::Visible);
		auto* Sheet=QRFieldUI::Sheet(WidgetTree,Canvas,540,680,HAlign_Right,22);
		auto* Body=WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Sheet->SetContent(Body);
		QRFieldUI::Line(WidgetTree,Body,TEXT("QUIET RIFT     /     SETTLEMENT"),11,QRFieldUI::Ice,120,6);
		Heading=QRFieldUI::Line(WidgetTree,Body,TEXT(""),22,QRFieldUI::Paper,35,10);
		Feedback=QRFieldMenu::Wrap(WidgetTree,Body,TEXT(""),13,QRFieldUI::Dawn,12);
		Scroll=WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		Body->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Rows=WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Scroll->AddChild(Rows);
		auto* Done=QRFieldUI::MenuAction(WidgetTree,Body,TEXT("Close    /    ")+QRKeys::Name(EQRKey::Interact));
		Done->OnClicked.AddDynamic(this,&UQRSettlementWidget::Close);
	}
	return Super::RebuildWidget();
}

void UQRSettlementWidget::OpenAt(AActor* InSite)
{
	Site=InSite;
	Feedback->SetText(FText::FromString(InSite && InSite->IsA<AQRDragSled>() ?
		TEXT("Pick a stack to load it or to take it off.") : InSite && InSite->IsA<AQRDepotActor>() ?
		TEXT("Pick a stack to move it. Orders for the farm and the mission board are below.") :
		TEXT("Pick a villager to see what you can assign here.")));
	Link();
	Refresh();
}

bool UQRSettlementWidget::Accessible() const
{
	const auto* Player=Cast<AQRCharacter>(GetOwningPlayerPawn());
	return Player && !(Player->Survival && Player->Survival->bIsDead) && Site.IsValid() &&
		!Site->IsActorBeingDestroyed() && Player->GetDistanceTo(Site.Get())<450.f;
}

void UQRSettlementWidget::NativeTick(const FGeometry& Geometry,float DeltaTime)
{
	Super::NativeTick(Geometry,DeltaTime);
	if (!Accessible()) { Close(); return; }
	StatusTimer+=DeltaTime;
	if (CrewStatus && StatusTimer>=1.f) { StatusTimer=0.f; UpdateCrewStatus(); }
	// A guest's rows follow replication: redraw once it has landed.
	if (RedrawIn>0.f && (RedrawIn-=DeltaTime)<=0.f) Refresh();
}

FReply UQRSettlementWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry,const FKeyEvent& Key)
{
	if (Key.GetKey()==EKeys::Escape || QRKeys::Is(EQRKey::Interact,Key.GetKey()))
	{
		if (!Key.IsRepeat()) Close();
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry,Key);
}

void UQRSettlementWidget::Close()
{
	auto* PC=GetOwningPlayer();
	if (auto* Wire=Relay.Get()) Wire->OnAnswer.Remove(AnswerHandle);
	Relay.Reset();
	RemoveFromParent();
	if (PC) QRUIInput::ReturnToGame(PC);
}

void UQRSettlementWidget::NativeDestruct()
{
	// Travel and reload tear the panel down without Close.
	if (auto* Wire=Relay.Get()) Wire->OnAnswer.Remove(AnswerHandle);
	Relay.Reset();
	Super::NativeDestruct();
}

void UQRSettlementWidget::Option(const FString& Label,int32 Action,UObject* Subject,FName RecordId)
{
	auto* B=WidgetTree->ConstructWidget<UQRSettlementAction>(UQRSettlementAction::StaticClass());
	B->Panel=this;
	B->Action=Action;
	B->Subject=Subject;
	B->Offer=Label;
	B->RecordId=RecordId;
	B->OnClicked.AddDynamic(B,&UQRSettlementAction::Press);
	QRFieldUI::Style(B,QRFieldUI::Well,13,9);
	auto* T=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	QRFieldUI::Type(T,13,QRFieldUI::Paper);
	T->SetAutoWrapText(true);
	T->SetText(FText::FromString(Label));
	CastChecked<UButtonSlot>(B->AddChild(T))->SetHorizontalAlignment(HAlign_Fill);
	Rows->AddChildToVerticalBox(B)->SetPadding(FMargin(0,3,5,3));
}

// One line per good; the open one shows the amounts. Two presses set a wish.
void UQRSettlementWidget::StockList()
{
	const auto* Board=UQRColonyBoardComponent::Get(this);
	const FString Gap=TEXT("        ");
	for (int32 I=0; I<QRStock::GoodCount; ++I)
	{
		const QRStock::FAbout& Row=QRStock::Goods[I];
		const FString Id=UTF8_TO_TCHAR(Row.Id.data());
		const int32 Now=Board && Board->Wishes.IsValidIndex(I) ? Board->Wishes[I] : QRStock::NoWish;
		Option(FString::Printf(TEXT("%s%s    /    %s"),*Gap,UTF8_TO_TCHAR(Row.Name),
			Now<0 ? *FString::Printf(TEXT("%s decide"),UTF8_TO_TCHAR(Row.Crew)) : Now==0 ? TEXT("None wanted") : *FString::Printf(TEXT("Keep %d"),Now)),
			QRSettlement::SetWish,nullptr,FName(*Id));
		if (OpenGood!=FName(*Id)) continue;
		for (const int32 Amount : QRStock::Amounts)
			if (Amount!=Now)
				Option(Gap+Gap+(Amount ? FString::Printf(TEXT("Keep %d"),Amount) : FString(TEXT("Bring no more"))),
					QRSettlement::SetWish,nullptr,FName(*FString::Printf(TEXT("%s %d"),*Id,Amount)));
		if (Now>=0)
			Option(Gap+Gap+FString::Printf(TEXT("Leave it to the %s"),*FString(UTF8_TO_TCHAR(Row.Crew)).ToLower()),
				QRSettlement::SetWish,nullptr,FName(*FString::Printf(TEXT("%s %d"),*Id,QRStock::NoWish)));
	}
}

// ── Sowing ──────────────────────────────────────────────────────────────

// One line per food in the stores that grows in a bed. A trial goes to the bed
// that stands furthest from the others, the rest to one with the usual tubers.
void UQRSettlementWidget::SowList(const UQRColonyBoardComponent* Board,const TArray<AQRFarmPlotActor*>& Farm,TConstArrayView<int32> Stock)
{
	bool bHead=false;
	for (int32 I=0; I<Stock.Num(); ++I)
	{
		const QRCrop::FCrop& Crop=QRCrop::Crops[I];
		const FName Id(UTF8_TO_TCHAR(Crop.Id.data()));
		if (Stock[I]<=0) continue;
		const FQRFoodNote* Lore=Board ? Board->Foods.FindByPredicate([Id](const FQRFoodNote& One) { return One.Food==Id; }) : nullptr;
		const bool bTrial=Crop.bWild && (!Lore || Lore->Known<uint8(QRFood::EKnown::Tasted)) && !AQRGameState::IsCreativeMode(this);
		AQRFarmPlotActor* Best=nullptr;
		double Top=-1.0;
		for (AQRFarmPlotActor* Bed : Farm)
		{
			if (Bed->PlantedSeedId==Id) continue;
			double Worth=Bed->PlantedSeedId.IsNone() ? 2.0 : Bed->PlantedSeedId==TEXT("FOD_LATTICE_TUBER") ? 1.0 : 0.0;
			if (bTrial)
			{
				Worth=1.0e9;
				for (const AQRFarmPlotActor* Other : Farm)
					if (Other!=Bed) Worth=FMath::Min(Worth,double(Bed->GetDistanceTo(Other)));
			}
			if (Worth>Top) { Top=Worth; Best=Bed; }
		}
		if (!Best) continue;
		if (!bHead) QRFieldMenu::Wrap(WidgetTree,Rows,TEXT("SOW    /    One piece is the seed. In your hand it can be sown in any bed"),13,QRFieldUI::Ice,7);
		bHead=true;
		Option(FString::Printf(TEXT("Sow %s%s    /    %d in stock    /    In place of: %s"),*FQRItemCatalog::DisplayNameOf(Id).ToString(),
			bTrial ? TEXT(" as a trial") : TEXT(""),Stock[I],*Best->GetPromptName().ToString()),QRSettlement::Sow,Best,Id);
	}
}

// ── Rounds ──────────────────────────────────────────────────────────────

TArray<FQRStoreNote> UQRSettlementWidget::RouteEnds(const UQRColonyBoardComponent& Board,const AQRDepotActor& Depot) const
{
	TArray<FQRStoreNote> Ends;
	const FVector Here=Depot.GetActorLocation();
	for (const FQRStoreNote& One : Board.Stores)
	{
		const double Far=FVector::Dist2D(One.At,Here)/100.0;
		if (Far>=QRRoute::MinM && Far<=QRRoute::MaxM) Ends.Add(One);
	}
	Ends.Sort([&Here](const FQRStoreNote& A,const FQRStoreNote& B) { return FVector::DistSquared2D(A.At,Here)<FVector::DistSquared2D(B.At,Here); });
	return Ends;
}

FString UQRSettlementWidget::RouteSpec() const
{
	return FString::Printf(TEXT("%.0f %.0f %d %d %d%s%s"),RouteTo.X,RouteTo.Y,RouteTakes,RouteBrings,RouteWith,
		RouteWho.IsEmpty() ? TEXT("") : TEXT(" "),*RouteWho);
}

// Each press on a line of the new round moves it on to the next choice.
void UQRSettlementWidget::TurnRoute(FName Part)
{
	const auto* Board=UQRColonyBoardComponent::Get(this);
	const auto* Depot=Cast<AQRDepotActor>(Site.Get());
	if (!Board || !Depot) return;
	const auto Good=[](int32 Now) { return Now>=QRDepot::KindCount ? 0 : Now+1>=QRDepot::KindCount ? int32(QRRoute::Nothing) : Now+1; };
	if (Part==TEXT("open"))
	{
		bNewRoute=!bNewRoute;
		if (bNewRoute) RouteTakes=int32(Depot->GetKind());
	}
	else if (Part==TEXT("to"))
	{
		const TArray<FQRStoreNote> Ends=RouteEnds(*Board,*Depot);
		const int32 Now=Ends.IndexOfByPredicate([this](const FQRStoreNote& One) { return One.At.Equals(RouteTo,10.0); });
		if (!Ends.IsEmpty()) RouteTo=Ends[(Now+1)%Ends.Num()].At;
	}
	else if (Part==TEXT("takes")) RouteTakes=Good(RouteTakes);
	else if (Part==TEXT("brings")) RouteBrings=Good(RouteBrings);
	else if (Part==TEXT("with")) RouteWith=(RouteWith+1)%QRRoute::WithCount;
	else if (Part==TEXT("who"))
	{
		TArray<FString> Porters;
		for (const AQRNPCColonist* It : QRSettlement::Members(GetWorld()))
			if (It->ColonistRole==EQRNPCRole::Hauler) Porters.Add(It->DisplayName.ToString());
		const int32 Now=Porters.IndexOfByKey(RouteWho);
		RouteWho=Porters.IsValidIndex(Now+1) ? Porters[Now+1] : FString();
	}
}

void UQRSettlementWidget::RouteList(const UQRColonyBoardComponent& Board,const AQRDepotActor& Depot)
{
	const TArray<FQRStoreNote> Ends=RouteEnds(Board,Depot);
	const FVector Here=Depot.GetActorLocation();
	const auto Far=[&Here](const FVector& At)
	{
		const FVector Off=At-Here;
		return FString::Printf(TEXT("%d m %s"),QRMap::SpokenMetres(Off.Size2D()/100.0),
			ANSI_TO_TCHAR(QRMap::Compass(QRMap::BearingDeg(QRMap::EastOf(Off.X),QRMap::NorthOf(Off.Y)))));
	};
	const auto Named=[&Board](const FVector& At)
	{
		const FQRStoreNote* Found=Board.Stores.FindByPredicate([&At](const FQRStoreNote& One) { return One.At.Equals(At,300.0); });
		return Found ? Found->Name : FString(TEXT("a depot that is gone"));
	};
	const auto Goods=[](int32 Kind) { return FString(QRRoute::IsGood(Kind) ? UTF8_TO_TCHAR(QRDepot::Kinds[Kind].Holds) : TEXT("nothing")); };
	bool bAny=false;
	for (const FQRRouteNote& One : Board.Routes)
	{
		const bool bFrom=One.From.Equals(Here,300.0);
		if (!bFrom && !One.To.Equals(Here,300.0)) continue;
		if (!bAny) QRFieldMenu::Wrap(WidgetTree,Rows,TEXT("SUPPLY RUNS    /    Between this depot and others"),13,QRFieldUI::Ice,7);
		bAny=true;
		const FVector& Other=bFrom ? One.To : One.From;
		QRFieldMenu::Wrap(WidgetTree,Rows,(bFrom ? TEXT("To ") : TEXT("From "))+Named(Other)+TEXT(", ")+Far(Other)+TEXT("\n")+One.Text,13,QRFieldUI::Soft,7);
		Option(TEXT("End this run"),QRSettlement::EndRoute,nullptr,FName(*FString::FromInt(One.Id)));
	}
	if (Ends.IsEmpty() || Depot.PullRadiusCm<=0.f) return;
	Option(bNewRoute ? TEXT("New run to another depot    /    Leave it") : TEXT("New run to another depot    /    Set it up"),QRSettlement::DraftRoute,nullptr,TEXT("open"));
	if (!bNewRoute) return;
	if (!Ends.ContainsByPredicate([this](const FQRStoreNote& One) { return One.At.Equals(RouteTo,10.0); })) RouteTo=Ends[0].At;
	const FString Gap=TEXT("        ");
	const auto Line=[&](const TCHAR* Head,const FString& Now,const TCHAR* Part)
	{
		Option(Gap+Head+TEXT("    /    ")+Now,QRSettlement::DraftRoute,nullptr,FName(Part));
	};
	Line(TEXT("Goes to"),Named(RouteTo)+TEXT(", ")+Far(RouteTo),TEXT("to"));
	Line(TEXT("Takes there"),Goods(RouteTakes),TEXT("takes"));
	Line(TEXT("Brings back"),Goods(RouteBrings),TEXT("brings"));
	Line(TEXT("How"),ANSI_TO_TCHAR(QRRoute::WithWords(QRRoute::EWith(RouteWith))),TEXT("with"));
	Line(TEXT("Who"),RouteWho.IsEmpty() ? FString(TEXT("whichever porter is free")) : RouteWho,TEXT("who"));
	const double Metres=FVector::Dist2D(RouteTo,Here)/100.0;
	const int32 Hours=FMath::CeilToInt32(QRRoute::LegHours(Metres,QRRoute::EWith(RouteWith),1.f)+QRRoute::LegHours(Metres,QRRoute::EWith(RouteWith),0.f));
	Option(Gap+FString::Printf(TEXT("Start the run    /    About %d h there and back"),Hours),QRSettlement::StartRoute,nullptr,FName(*RouteSpec()));
}

void UQRSettlementWidget::Refresh()
{
	using namespace QRSettlement;
	if (!Accessible()) { Close(); return; }
	auto* Player=CastChecked<AQRCharacter>(GetOwningPlayerPawn());
	Rows->ClearChildren();
	CrewStatus=nullptr;
	auto Label=[&](const FString& Text,bool bAccent=false)
	{
		QRFieldMenu::Wrap(WidgetTree,Rows,Text,13,bAccent ? QRFieldUI::Ice : QRFieldUI::Soft,7);
	};
	if (auto* Sled=Cast<AQRDragSled>(Site.Get()))
	{
		Heading->SetText(Sled->Title());
		for (const AQRDragSled::FRow& Row : Sled->Rows(Player))
		{
			if (Row.Action) Option(Row.Text,Row.Action,Row.Item);
			else Label(Row.Text,Row.bAccent);
		}
		return;
	}
	if (auto* Depot=Cast<AQRDepotActor>(Site.Get()))
	{
		Heading->SetText(Depot->DisplayName);
		// What it is for, how full it is, and what lies here that should not.
		const auto* Larder=Cast<AQRFoodStore>(Depot);
		const QRDepot::Kind Use=Depot->GetKind();
		int32 Own=0, Stray=0;
		for (const AQRDepotActor* Other : UQRColonyActorIndex::Depots(this))
		{
			// What hangs on a drying rack is not stock.
			if (!Other || !Other->Storage || Other->GetKind()!=Use || Other->PullRadiusCm<=0.f) continue;
			for (const auto& Item : Other->Storage->Items)
			{
				if (!Item || !Item->IsValid()) continue;
				if (AQRDepotActor::HomeOf(Item->Definition)==Use) Own+=Item->Quantity;
				else if (Other==Depot && Depot->FitOf(Item->Definition)==0) Stray+=Item->Quantity;
			}
		}
		FString StoreLine=Larder ? Larder->GetStateLine().ToString() :
			FString(TEXT("Made for "))+UTF8_TO_TCHAR(QRDepot::About(Use).Holds)+TEXT(".");
		if (Use!=QRDepot::Kind::General && Depot->PullRadiusCm>0.f)
		{
			const int32 Of=QRStock::OfStore(Use);
			const auto* Shared=UQRColonyBoardComponent::Get(this);
			const int32 Wanted=QRStock::Want(Of>=0 && Shared && Shared->Wishes.IsValidIndex(Of) ? Shared->Wishes[Of] : QRStock::NoWish,
				QRDepot::Target(Use,Members(GetWorld()).Num()));
			StoreLine+=FString::Printf(TEXT("\n%d in stores of this kind, %d wanted%s"),Own,Wanted,Own<Wanted ? TEXT("    /    Short") : TEXT(""));
		}
		if (Stray) StoreLine+=FString::Printf(TEXT("\n%d piece(s) belong elsewhere. Porters carry them off when another store takes them."),Stray);
		Label(StoreLine);
		if (!Larder) Option(bChoosingUse ? TEXT("What this depot is for    /    Keep it as it is") : TEXT("What this depot is for    /    Change"),SetUse);
		if (bChoosingUse && !Larder)
			for (int32 I=0; I<QRDepot::KindCount; ++I)
			{
				const QRDepot::FAbout& Row=QRDepot::Kinds[I];
				if (I!=int32(Use)) Option(FString(TEXT("        "))+UTF8_TO_TCHAR(Row.Name)+TEXT("    /    ")+UTF8_TO_TCHAR(Row.Holds),
					SetUse,nullptr,FName(UTF8_TO_TCHAR(Row.Id.data())));
			}
		if (!Larder)
		{
			Option(bStockList ? TEXT("What we keep in stock    /    Close the list") : TEXT("What we keep in stock    /    Set how much"),SetWish);
			if (bStockList) StockList();
		}
		if (!Larder) Label(TEXT("Crew borrow working axes and picks here. Leave space for tools and deliveries."));
		if (const auto* Shared=UQRColonyBoardComponent::Get(this)) RouteList(*Shared,*Depot);
		if (const auto* Shared=UQRColonyBoardComponent::Get(this); Shared && Depot->PullRadiusCm>0.f) Living(*Shared,Label);
		for (int32 Side=0; Side<2; ++Side)
		{
			auto* Inv=Side ? Depot->Storage.Get() : Player->Inventory.Get();
			Label(Side ? TEXT("STOCKPILE    /    Take a stack") : TEXT("PACK    /    Store a stack"),true);
			const TArray<UQRItemInstance*> Goods=Inv ? Inv->GetLooseGoods() : TArray<UQRItemInstance*>();
			if (Goods.IsEmpty()) { Label(TEXT("Empty")); continue; }
			for (UQRItemInstance* Item : Goods)
				Option(FString::Printf(TEXT("%s    × %d"),
					*Item->Definition->DisplayName.ToString(),Item->Quantity),Side ? Take : Store,Item);
		}
		// The depot doubles as the mission board: the one place a mission
		// that can't be finished can be dropped to free its slot.
		const UQRColonyBoardComponent* Board=UQRColonyBoardComponent::Get(this);
		if (Board && !Board->Lines.IsEmpty())
		{
			Label(TEXT("MISSION BOARD    /    Abandon a mission to free its slot"),true);
			for (const FQRBoardLine& M : Board->Lines)
			{
				FString Line=M.Target>0 ? FString::Printf(TEXT("%s    %d / %d"),*M.Title,M.Done,M.Target) : M.Title+TEXT("    waits for your answer");
				if (M.bSideQuest) Line+=TEXT("\n")+M.Detail;
				if (!M.bCanAbandon)
				{
					Label(M.bSideQuest ? Line : Line+TEXT("\nThe leader's request. It ends when the colony has what it needs."));
					continue;
				}
				const bool bConfirm=Pending==M.Id.ToString();
				Option(FString::Printf(TEXT("%s%s\nLapses in %d h"),bConfirm ? TEXT("Confirm abandon    /    ") : TEXT("Abandon    /    "),
					*Line,M.HoursLeft),Abandon,nullptr,M.Id);
			}
		}
		// The farm: why each bed is at risk and the orders that clear it.
		// Ash and seed come out of the stores the beds are served from.
		const auto Farm=Beds(GetWorld(),Depot);
		if (!Farm.IsEmpty() && Depot->Storage)
		{
			Label(TEXT("FARM BEDS    /    Contamination"),true);
			int32 Ash=0, Seeds[UE_ARRAY_COUNT(QRCrop::Crops)]={};
			for (const AQRDepotActor* Near : AQRDepotActor::Within(Depot,Depot->GetActorLocation(),8000.f))
			{
				Ash+=Near->Storage->CountItem(AQRFarmPlotActor::WoodAshId());
				for (int32 I=0; I<int32(UE_ARRAY_COUNT(QRCrop::Crops)); ++I)
					Seeds[I]+=Near->Storage->CountItem(FName(UTF8_TO_TCHAR(QRCrop::Crops[I].Id.data())));
			}
			int32 Clean=0;
			for (auto* Bed : Farm)
			{
				const bool bToxic=Bed->SoilIsToxic() && !Bed->IsLimed() && Bed->IsVulnerable();
				if (!Bed->AtRisk() && !bToxic && Bed->PressureNow()<1.f) { ++Clean; continue; }
				Label(Bed->RiskReport());
				if (Bed->AtRisk())
				{
					const bool bConfirm=Pending==Bed->GetName();
					Option(bConfirm ? TEXT("Confirm burn    /    The standing crop is lost") :
						TEXT("Burn order    /    Destroy this crop and re-sow clean seed"),BurnBed,Bed);
				}
				if (bToxic) Option(FString::Printf(TEXT("Lime this bed    /    1 Wood Ash Bag  (%d in stock)"),Ash),LimeBed,Bed);
			}
			if (Clean) Label(FString::Printf(TEXT("%d bed(s) with nothing pressing on them."),Clean));
			const auto Hands=DirtyFarmers(GetWorld());
			if (!Hands.IsEmpty())
			{
				FString Names;
				for (auto* Farmer : Hands)
					Names+=FString::Printf(TEXT("%s%s %.1f"),Names.IsEmpty() ? TEXT("") : TEXT(",  "),
						*Farmer->DisplayName.ToString(),Farmer->CropContam);
				Label(TEXT("Dirty hands carry native biology onto Earth crops:   ")+Names+
					TEXT("\nIt halves each day on its own."));
				Option(FString::Printf(TEXT("Farmers scrub up    /    1 Wood Ash Bag  (%d in stock)    /    Clean for 2 days"),Ash),Scrub);
			}
			// Everything else than tubers grows where the player sows it.
			SowList(Board,Farm,MakeArrayView(Seeds));
		}
		if (Board) Livestock(*Board,Label);
		return;
	}
	auto* Frame=CastChecked<AQRFramePiece>(Site.Get());
	const bool bSchool=Frame->PlanId()==AQRFramePiece::SchoolId();
	const bool bBed=AQRFramePiece::IsBed(Frame->PlanId());
	Heading->SetText(FText::FromString(bSchool ? TEXT("FIELD SCHOOL") : bBed ? TEXT("CREW BUNK") : TEXT("LEADER OFFICE")));
	auto Crew=Members(GetWorld());
	auto* Current=Resident(Crew,Frame);
	Label(Current ? FString(TEXT("ASSIGNED    /    "))+Current->DisplayName.ToString() : TEXT("AVAILABLE"),true);
	if (bBed)
	{
		Label(UQRCampLife::HomeLine(*Frame));
		if (Current) Option(TEXT("Release bunk"),Release,Current);
		else for (auto* Person : Crew)
			Option(Person->DisplayName.ToString()+TEXT("    /    ")+Person->GetRoleLabel().ToString()+
				(Person->Career.Bunk.IsValid() ? TEXT("    /    Move here") : TEXT("    /    Assign")),Assign,Person);
		return;
	}
	if (!Selected.IsValid() || !Crew.Contains(Selected.Get()))
	{
		Label(bSchool ? TEXT("One slot per trial. A second leader teaches the course.") :
			TEXT("A leader supervises their current job. Builders and engineers share Engineering. Change jobs in conversation before promotion."));
		if (!bSchool && !Crew.IsEmpty()) Option(TEXT("Call a drill    /    Everybody but the watch runs to a safe room or rally point"),CallDrill);
		for (auto* Person : Crew)
		{
			if (bSchool && !Person->Leads()) continue;
			Option(Person->DisplayName.ToString()+TEXT("    /    ")+Person->GetRoleLabel().ToString()+
				TEXT("\n")+Person->Profile(),Select,Person);
		}
		if (Crew.IsEmpty()) Label(TEXT("Recruit villagers first."));
		return;
	}
	auto* C=Selected.Get();
	const auto& Job=C->Career;
	Option(TEXT("‹    All residents"),Roster);
	Label(C->DisplayName.ToString()+TEXT("    /    ")+C->GetRoleLabel().ToString(),true);
	Label(C->Profile());
	if (!bSchool && C==Current)
	{
		CrewStatus=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(CrewStatus,13,QRFieldUI::Ice);
		CrewStatus->SetAutoWrapText(true);
		Rows->AddChild(CrewStatus);
		UpdateCrewStatus();
	}
	if (Job.Auras.Num()!=3) return;
	if (C->Leads() && !C->AtDesk())
		Label(C->IsTraining() ? TEXT("Team effects paused during training.") : TEXT("Field duty   /   +12 team morale   /   Office effects paused."));
	for (auto* Trainee : Crew)
		if (C->Leads() && Trainee->Career.InstructorOffice==Job.Office)
			Label(TEXT("Teaching   /   Office effects paused."));
	Label(FString::Printf(TEXT("Level %d    /    %s    /    Office pace %+.0f%%"),C->LeaderLevel(),
		C->FitsDepartment() ? TEXT("Specialty match") : TEXT("Mismatch • all buffs suspended"),100.f*(C->CommandRate()-1.f)),true);
	if (C->IsTraining()) Label(FString::Printf(TEXT("Training    %.1f hours left%s"),Job.TrainingHours,
		Job.InstructorOffice.IsValid() ? TEXT("") : TEXT("    /    Waiting for instructor")));
	else if (Job.CooldownHours>0.f) Label(FString::Printf(TEXT("Next trial in %.1f days"),Job.CooldownHours/24.f));
	if (!bSchool && C==Current && !C->IsTraining())
	{
		if (C->AtDesk())
		{
			const auto Team=AQRNPCColonist::Department(C->ColonistRole);
			struct FFocus { EQRNPCRole Team; const TCHAR* First; const TCHAR* Second; };
			static const FFocus Known[]={
				{EQRNPCRole::Gatherer,TEXT("Glassbark"),TEXT("Other materials")},
				{EQRNPCRole::Miner,TEXT("Stone"),TEXT("Scrap and ore")},
				{EQRNPCRole::Engineer,TEXT("Build"),TEXT("Repair")},
				{EQRNPCRole::Cook,TEXT("Food about to turn"),TEXT("The biggest dishes")},
				{EQRNPCRole::Researcher,TEXT("Take up projects, paid from the stores"),TEXT("Take up colony studies, paid from the stores")},
				{EQRNPCRole::Scout,TEXT("Hunt for meat"),TEXT("Hunt for hides")}};
			const FFocus* Steers=nullptr;
			for (const FFocus& Each : Known) if (Each.Team==Team) Steers=&Each;
			if (Steers)
			{
				const TCHAR* First=Steers->First;
				const TCHAR* Second=Steers->Second;
				if (C->FitsDepartment())
					Option(FString(TEXT("Cycle priority    /    "))+(Job.Focus==1 ? First : Job.Focus==2 ? Second : TEXT("Balanced")),CycleFocus,C);
				else Label(TEXT("Priority orders require a matching specialty."));
			}
			Label(TEXT("Field duty suspends command and all three buffs. The team gains 12 morale until recall."));
			Option(TEXT("Help with field work"),Work,C);
			Option(TEXT("Escort me    /    Respond to threats"),Escort,C);
		}
		else Option(TEXT("Recall to office"),Recall,C);
		Option(TEXT("Relieve leader    /    Colony morale −4"),Dismiss,C);
	}
	else if (!bSchool && !C->Leads())
		Option(Job.bVeteran ? TEXT("Appoint veteran    /    No instability") :
			Current ? TEXT("Replace leader    /    Colony morale −4") : TEXT("Appoint to this office"),Promote,C);
	if (bSchool)
	{
		Label(TEXT("Both leaders lose their team effects during training. Costs come from loose pack items and nearby depots. Cooldown is 14 days."));
		if (AQRGameState::IsCreativeMode(this)) Label(TEXT("Creative    /    Material costs waived"));
	}
	for (int32 I=0; I<3; ++I)
	{
		const auto& Aura=Job.Auras[I];
		const bool bMorale=I==0 && Aura.bAlternative;
		Label(FString::Printf(TEXT("%s    •    T%d    +%.1f%s"),Aura.bAlternative ? AlternateFocus[I] : PrimaryFocus[I],
			Aura.Tier,Aura.Value*(bMorale ? 50.f : 100.f),bMorale ? TEXT(" morale") : TEXT("%")),true);
		if (bSchool && !Current && C->AtDesk() && Job.CooldownHours<=0.f)
		{
			Label(Bill(C,I,Crew.Num()));
			Option(TEXT("Reroll value within tier"),ValueRoll+I,C);
			Option(TEXT("Reroll focus, tier and value"),FullRoll+I,C);
		}
	}
}

UQRColonyRelayComponent* UQRSettlementWidget::Link()
{
	if (auto* Wire=Relay.Get()) return Wire;
	auto* Wire=UQRColonyRelayComponent::For(Cast<AQRCharacter>(GetOwningPlayerPawn()));
	if (Wire)
	{
		AnswerHandle=Wire->OnAnswer.AddUObject(this,&UQRSettlementWidget::HandleAnswer);
		Relay=Wire;
	}
	return Wire;
}

void UQRSettlementWidget::HandleAnswer(const FString& Message,bool bDone)
{
	Pending.Reset();
	if (bDone) QRUISound::PlayConfirm(this); else QRUISound::PlayDeny(this);
	if (!Message.IsEmpty()) Feedback->SetText(FText::FromString(Message));
	Refresh();
	const auto* Player=Cast<AQRCharacter>(GetOwningPlayerPawn());
	if (Player && !Player->HasAuthority()) RedrawIn=.45f;
}

// The panel decides nothing. It arms the orders that destroy something,
// then sends ids to the server and shows the sentence that comes back.
void UQRSettlementWidget::Execute(int32 Action,UObject* Subject,const FString& Offer)
{
	using namespace QRSettlement;
	if (!Accessible()) { Close(); return; }
	auto Say=[&](const TCHAR* Message)
	{
		Feedback->SetText(FText::FromString(Message));
		Refresh();
	};
	auto* C=Cast<AQRNPCColonist>(Subject);
	if (Action==Roster || Action==Select)
	{
		Pending.Reset();
		Selected=C;
		Scroll->ScrollToStart();
		return Say(TEXT("Review the assignment before committing."));
	}
	if (Action==SetUse && PressedRecord.IsNone())
	{
		bChoosingUse=!bChoosingUse;
		Refresh();
		return;
	}
	if (Action==SetUse) bChoosingUse=false;
	if (Action==DraftRoute)
	{
		TurnRoute(PressedRecord);
		Refresh();
		return;
	}
	if (Action==StartRoute) bNewRoute=false;
	if (Action==SetWish)
	{
		// Without an amount it only opens and closes a line of the list.
		const FString Asked=PressedRecord.ToString();
		if (PressedRecord.IsNone() || !Asked.Contains(TEXT(" ")))
		{
			if (PressedRecord.IsNone()) bStockList=!bStockList;
			OpenGood=PressedRecord==OpenGood ? FName() : PressedRecord;
			Refresh();
			return;
		}
		OpenGood=NAME_None;
	}
	// Two presses for anything that cannot be taken back.
	FString Key, Warning;
	if (Action==Abandon)
	{
		Key=PressedRecord.ToString();
		Warning=TEXT("Press again to abandon. Nothing is refunded or lost.");
	}
	else if (Action==BurnBed && Subject)
	{
		Key=Subject->GetName();
		Warning=TEXT("Press again to burn the crop. The bed is re-sown with the same clean seed.");
	}
	else if (C && (Action==Promote || Action==Dismiss || (Action>=ValueRoll && Action<FullRoll+3)))
	{
		const bool bTrial=Action>=ValueRoll;
		const int32 AuraIndex=(Action-ValueRoll)%3;
		if (bTrial && !C->Career.Auras.IsValidIndex(AuraIndex)) return;
		const FString Quote=bTrial ? Bill(C,AuraIndex,Members(GetWorld()).Num()) : Offer;
		Key=FString::Printf(TEXT("%d|%s|%s|%d"),Action,*C->GetName(),*Quote,int32(C->ColonistRole));
		Warning=TEXT("Select again to confirm    /    ")+C->DisplayName.ToString()+TEXT("\n")+Quote;
	}
	if (!Key.IsEmpty() && Pending!=Key)
	{
		Pending=Key;
		return Say(*Warning);
	}
	auto* Wire=Link();
	if (!Wire) return Say(TEXT("The colony is not answering yet. Try again in a moment."));
	const auto* Item=Cast<UQRItemInstance>(Subject);
	Wire->Server_Order(Site.Get(),uint8(Action),Cast<AActor>(Subject),Item ? Item->InstanceGuid : FGuid(),PressedRecord);
}

void UQRSettlementWidget::UpdateCrewStatus()
{
	auto* Head=Selected.Get();
	if (!Head || !CrewStatus) return;
	const auto Team=AQRNPCColonist::Department(Head->ColonistRole);
	TArray<FString> Lines;
	if (const auto* Board=UQRColonyBoardComponent::Get(this))
	{
		const FString Note=Board->DeskNote(Team);
		if (!Note.IsEmpty()) Lines.Add(Note);
	}
	Lines.Add(TEXT("ON THE ROSTER"));
	for (auto* Member : QRSettlement::Members(GetWorld()))
	{
		if (Member->Leads() || AQRNPCColonist::Department(Member->ColonistRole)!=Team) continue;
		FString Line=Member->DisplayName.ToString()+TEXT("   /   ")+
			(Member->IsSpent() ? FString(TEXT("Worn out, resting")) : Member->WorkReport.IsEmpty() ?
				FString(TEXT("At post or off shift")) : Member->WorkReport)+
			FString::Printf(TEXT("   •   strength %d%%"),100-FMath::RoundToInt(FMath::Clamp(Member->Career.Tiredness,0.f,100.f)));
		if (auto* Pack=Member->FindComponentByClass<UQRInventoryComponent>())
			for (const auto& I : Pack->Items)
				if (I && I->IsValid()) Line+=FString::Printf(TEXT("   •   %d × %s"),I->Quantity,
					*FQRItemCatalog::DisplayNameOf(I->Definition->ItemId).ToString());
		Lines.Add(Line);
	}
	const FString Text=FString::Join(Lines,TEXT("\n"));
	if (CrewStatus->GetText().ToString()!=Text) CrewStatus->SetText(FText::FromString(Text));
}
