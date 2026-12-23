#include "QRMapWidget.h"
#include "QRCartographyBoard.h"
#include "QRFieldBrowser.h"
#include "QRGameState.h"
#include "QRMapComponent.h"
#include "QRMapDirector.h"
#include "QRMapRules.h"
#include "QRMapText.h"
#include "QRMapWords.h"
#include "QRNPCColonist.h"
#include "QRCharacter.h"
#include "QRUIInput.h"
#include "QRSky.h"
#include "QRUISound.h"
#include "QRKeys.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"

namespace QRMapScreen
{
	constexpr double NoticeSeconds = 7.0;
	constexpr double WalkedCm = 2500.0;      // distances on the page are redone after this much walking
	constexpr double BoardCm = 520.0;
	constexpr int32 NearestShown = 7;

	using QRMapText::Words;

	// Game hours since dawn of day 1, on a guest's machine as well.
	static double NowHour(const UObject* Context)
	{
		const UWorld* World = Context ? Context->GetWorld() : nullptr;
		const AQRGameState* State = World ? World->GetGameState<AQRGameState>() : nullptr;
		return State ? (double(State->GetDayNumber()-1)+State->GetDayProgress())*24.0 : 0.0;
	}

	static bool CanRubOut(const FQRMapMark& M)
	{
		return (M.Flags&QRMap::Rumour) || (M.Kind<QRMap::MarkCount && QRMap::IsPin(QRMap::EMark(M.Kind)) && !(M.Flags&QRMap::FromScout));
	}

	static FString Story(const FQRMapMark& M)
	{
		if (M.Flags&QRMap::Rumour) return TEXT("Somebody spoke of it. Somewhere inside the ring.");
		if (M.Flags&QRMap::FromScout) return FString::Printf(TEXT("A scout saw it, day %d."),M.Day);
		const QRMap::EMark Kind = QRMap::EMark(M.Kind);
		if (Kind==QRMap::EMark::Home || Kind==QRMap::EMark::Cradle) return FString();
		return (QRMap::IsPin(Kind) ? TEXT("Set by hand, day ") : TEXT("Found on day "))+FString::FromInt(M.Day)+TEXT(".");
	}

	static const FQRMapMark* Find(const UQRMapComponent* Sheet, int32 Id)
	{
		return Sheet && Id ? Sheet->Marks.FindByPredicate([Id](const FQRMapMark& M) { return M.Id==Id; }) : nullptr;
	}
}

// ── A button ────────────────────────────────────────────────────────────

UQRMapButton::UQRMapButton()
{
	OnClicked.AddDynamic(this,&UQRMapButton::HandleClicked);
}

void UQRMapButton::HandleClicked()
{
	QRUISound::PlayClick(this);
	if (Screen.IsValid()) Screen->Press(What,Id,Who.Get());
}

// ── The screen ──────────────────────────────────────────────────────────

UQRMapWidget::UQRMapWidget(const FObjectInitializer& OI) : Super(OI)
{
	SetIsFocusable(true);
}

TSharedRef<SWidget> UQRMapWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		auto* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;
		auto* Body = QRFieldBrowser::Panel(WidgetTree,Canvas,TEXT("MAP"),1360,790);
		Heading = Cast<UTextBlock>(Body->GetChildAt(0));
		auto* Row = QRFieldBrowser::Split(WidgetTree,Body);
		Paper = WidgetTree->ConstructWidget<UQRMapSheetView>(UQRMapSheetView::StaticClass());
		Paper->Attach(this);
		QRFieldBrowser::Pane(WidgetTree,Row,9)->AddChildToVerticalBox(Paper)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		auto* Column = QRFieldBrowser::Pane(WidgetTree,Row,4);
		TabStrip = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Column->AddChildToVerticalBox(TabStrip);
		Pages = QRFieldBrowser::Scroll(WidgetTree,Column);
		Notice = QRFieldMenu::Wrap(WidgetTree,Column,FString(),13,QRFieldUI::Dawn);
		AddButton(AddRow(Column,0.f),TEXT("Fold the map    /    ")+QRKeys::Name(EQRKey::Map)+TEXT(" or Esc"),EQRMapPress::Close,0);
	}
	return Super::RebuildWidget();
}

void UQRMapWidget::NativeDestruct()
{
	if (UQRMapComponent* Sheet = Heard.Get())
	{
		Sheet->OnAnswer.Remove(AnswerHandle);
		if (Table.IsValid()) Sheet->Server_LeaveBoard();
	}
	AnswerHandle.Reset();
	Heard.Reset();
	Table.Reset();
	Super::NativeDestruct();
}

UQRMapComponent* UQRMapWidget::Link() const
{
	return UQRMapComponent::For(Cast<AQRCharacter>(GetOwningPlayerPawn()));
}

void UQRMapWidget::Listen()
{
	UQRMapComponent* Sheet = Link();
	if (Sheet==Heard.Get()) return;
	if (UQRMapComponent* Old = Heard.Get()) Old->OnAnswer.Remove(AnswerHandle);
	AnswerHandle.Reset();
	Heard = Sheet;
	if (Sheet) AnswerHandle = Sheet->OnAnswer.AddUObject(this,&UQRMapWidget::HandleAnswer);
	bDirty = true;
}

void UQRMapWidget::Open(AQRCartographyBoard* InTable)
{
	Table = InTable;
	PageShown = 0;
	Armed = 0;
	Selected = 0;
	bJustOpened = true;
	Listen();
	if (Heading) Heading->SetText(InTable ? NSLOCTEXT("QR","MapBoardTitle","MAP BOARD") : NSLOCTEXT("QR","MapTitle","MAP"));
	const AActor* Middle = InTable ? static_cast<const AActor*>(InTable) : GetOwningPlayerPawn();
	if (Paper && Middle) Paper->LookAt(Middle->GetActorLocation().X/100.0,Middle->GetActorLocation().Y/100.0);
	Refresh();
}

void UQRMapWidget::Close()
{
	QRUISound::PlayClick(this);
	APlayerController* PC = GetOwningPlayer();
	RemoveFromParent();
	QRUIInput::ReturnToGame(PC);
}

bool UQRMapWidget::Allowed() const
{
	const APawn* Me = GetOwningPlayerPawn();
	return Me && Table.IsValid() &&
		FVector::DistSquared(Me->GetActorLocation(),Table->GetActorLocation())<FMath::Square(QRMapScreen::BoardCm);
}

void UQRMapWidget::NativeTick(const FGeometry& Geometry, float Dt)
{
	Super::NativeTick(Geometry,Dt);
	Listen();
	const double Now = FPlatformTime::Seconds();
	if (NoticeUntil>0.0 && Now>NoticeUntil)
	{
		NoticeUntil = 0.0;
		if (Notice) Notice->SetText(FText::GetEmpty());
	}
	const UQRMapComponent* Sheet = Heard.Get();
	if (Sheet && SeenMarks!=Sheet->MarksRev) bDirty = true;
	if (Now>=NextLook)
	{
		NextLook = Now+0.5;
		if (Table.IsStale() || (Table.IsValid() && !Allowed()))
		{
			// Walked off, or the board came down: the map in the hands stays.
			if (UQRMapComponent* Mine = Heard.Get()) Mine->Server_LeaveBoard();
			Table.Reset();
			PageShown = 0;
			if (Heading) Heading->SetText(NSLOCTEXT("QR","MapTitle","MAP"));
			bDirty = true;
		}
		if (const APawn* Me = GetOwningPlayerPawn())
			bDirty |= FVector::DistSquared2D(Me->GetActorLocation(),BuiltAt)>FMath::Square(QRMapScreen::WalkedCm);
	}
	if (bDirty) Refresh();
}

void UQRMapWidget::HandleAnswer(const FString& Said)
{
	if (Said.IsEmpty()) QRUISound::PlayConfirm(this);
	else QRUISound::PlayDeny(this);
	if (Notice) Notice->SetText(FText::FromString(Said));
	NoticeUntil = Said.IsEmpty() ? 0.0 : FPlatformTime::Seconds()+QRMapScreen::NoticeSeconds;
}

// ── What is asked for ───────────────────────────────────────────────────

void UQRMapWidget::Press(EQRMapPress What, int32 Id, AQRNPCColonist* Who)
{
	UQRMapComponent* Sheet = Heard.Get();
	switch (What)
	{
	case EQRMapPress::Close:  Close(); return;
	case EQRMapPress::Tab:    PageShown = Id; bJustOpened = false; break;
	case EQRMapPress::Arm:    Armed = Armed==Id ? 0 : uint8(Id); Selected = 0; break;
	case EQRMapPress::Select:
		Selected = Selected==Id ? 0 : Id;
		if (const FQRMapMark* M = QRMapScreen::Find(Sheet,Selected)) if (Paper) Paper->LookAt(M->X,M->Y);
		break;
	case EQRMapPress::Layer:  if (Paper) Paper->ShowLayers(Id); break;
	case EQRMapPress::FindMe:
		if (const APawn* Me = GetOwningPlayerPawn()) if (Paper) Paper->LookAt(Me->GetActorLocation().X/100.0,Me->GetActorLocation().Y/100.0);
		return;
	case EQRMapPress::FindHome:
		if (Sheet) for (const FQRMapMark& M : Sheet->Marks)
			if (M.Kind==uint8(QRMap::EMark::Home) && Paper) Paper->LookAt(M.X,M.Y);
		return;
	case EQRMapPress::RubOut:
		if (Sheet) Sheet->Server_RubOut(Id);
		Selected = 0;
		break;
	case EQRMapPress::ScoutsGoOut: if (Sheet) Sheet->Server_ScoutsGoOut(Id!=0); return;
	case EQRMapPress::SendBlank:
	case EQRMapPress::SendToPin:   if (Sheet && Who) Sheet->Server_SendScout(Who,What==EQRMapPress::SendToPin ? Id : 0); return;
	case EQRMapPress::PinReport:   if (Sheet) Sheet->Server_PinReport(Id); return;
	}
	bDirty = true;
}

void UQRMapWidget::SheetClicked(double Xm, double Ym, int32 MarkId)
{
	if (Armed)
	{
		if (UQRMapComponent* Sheet = Heard.Get()) Sheet->Server_Pin(Armed,float(Xm),float(Ym));
		Armed = 0;
	}
	else
	{
		if (MarkId && MarkId!=Selected) QRUISound::PlayClick(this);
		Selected = MarkId;
		if (MarkId) PageShown = 0;
	}
	bJustOpened = false;
	bDirty = true;
}

void UQRMapWidget::SheetRightClicked(int32 MarkId)
{
	UQRMapComponent* Sheet = Heard.Get();
	const FQRMapMark* M = QRMapScreen::Find(Sheet,MarkId);
	if (Armed) Armed = 0;   // put the pin back
	else if (M && QRMapScreen::CanRubOut(*M))
	{
		Sheet->Server_RubOut(MarkId);
		if (Selected==MarkId) Selected = 0;
	}
	bDirty = true;
}

// ── The column beside the sheet ─────────────────────────────────────────

UHorizontalBox* UQRMapWidget::AddRow(UVerticalBox* Body, float Below)
{
	auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Body->AddChildToVerticalBox(Row)->SetPadding(FMargin(0,0,0,Below));
	return Row;
}

UQRMapButton* UQRMapWidget::AddButton(UHorizontalBox* Row, const FString& Copy, EQRMapPress What, int32 Id,
	bool bLit, AQRNPCColonist* Who)
{
	auto* B = WidgetTree->ConstructWidget<UQRMapButton>(UQRMapButton::StaticClass());
	B->What = What;
	B->Id = Id;
	B->Who = Who;
	B->Screen = this;
	QRFieldUI::Style(B,bLit ? QRFieldUI::Action : QRFieldUI::Well,6,8);
	QRFieldMenu::Caption(WidgetTree,B,*Copy,13);
	auto* Cell = Row->AddChildToHorizontalBox(B);
	Cell->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	Cell->SetPadding(FMargin(2,0));
	return B;
}

FString UQRMapWidget::WayTo(double Xm, double Ym) const
{
	const APawn* Me = GetOwningPlayerPawn();
	if (!Me) return FString();
	const FVector At = Me->GetActorLocation()/100.0;
	const double E = QRMap::EastOf(Xm)-QRMap::EastOf(At.X), N = QRMap::NorthOf(Ym)-QRMap::NorthOf(At.Y);
	const double Gap = FMath::Sqrt(E*E+N*N);
	return Gap<15.0 ? FString(TEXT("right here")) : QRMapScreen::Words(QRMap::Far(Gap)+" "+QRMap::Compass(QRMap::BearingDeg(E,N)));
}

void UQRMapWidget::Refresh()
{
	if (!Pages || !TabStrip) return;
	bDirty = false;
	if (const APawn* Me = GetOwningPlayerPawn()) BuiltAt = Me->GetActorLocation();
	const UQRMapComponent* Sheet = Heard.Get();
	if (Sheet) SeenMarks = Sheet->MarksRev;

	int32 Fresh = 0;
	if (Sheet) for (const FQRScoutReport& R : Sheet->Page.Reports) Fresh += !R.bPinned;
	if (!Table.IsValid()) PageShown = 0;
	else if (bJustOpened && Fresh) { PageShown = 2; bJustOpened = false; }

	TabStrip->ClearChildren();
	if (Table.IsValid())
	{
		auto* Row = AddRow(TabStrip,10.f);
		AddButton(Row,TEXT("Map"),EQRMapPress::Tab,0,PageShown==0);
		AddButton(Row,TEXT("Scouts"),EQRMapPress::Tab,1,PageShown==1);
		AddButton(Row,Fresh ? FString::Printf(TEXT("Reports (%d)"),Fresh) : FString(TEXT("Reports")),EQRMapPress::Tab,2,PageShown==2);
	}

	const float Was = Pages->GetScrollOffset();
	auto* Body = QRFieldBrowser::Page(WidgetTree,Pages);
	if (Table.IsValid()) QRFieldMenu::Wrap(WidgetTree,Body,QRSky::Outlook(this),13,QRFieldUI::Ice,12);
	if (!Sheet) QRFieldMenu::Wrap(WidgetTree,Body,TEXT("The sheet is still blank."),14,QRFieldUI::Soft);
	else if (PageShown==1) ScoutPage(Body,*Sheet);
	else if (PageShown==2) ReportPage(Body,*Sheet);
	else MapPage(Body,*Sheet);
	Pages->SetScrollOffset(Was);
}

void UQRMapWidget::MapPage(UVerticalBox* Body, const UQRMapComponent& Sheet)
{
	using namespace QRMapScreen;
	const auto Head = [&](const TCHAR* Copy) { QRFieldUI::Line(WidgetTree,Body,Copy,11,QRFieldUI::Dawn,120,5); };

	Head(TEXT("PINS"));
	UHorizontalBox* Row = nullptr;
	for (int32 K=int32(QRMap::EMark::PinShelter); K<QRMap::MarkCount; ++K)
	{
		if ((K-int32(QRMap::EMark::PinShelter))%3==0) Row = AddRow(Body,4.f);
		AddButton(Row,Words(QRMap::MarkName(QRMap::EMark(K))),EQRMapPress::Arm,K,Armed==K);
	}
	QRFieldMenu::Wrap(WidgetTree,Body,Armed ? TEXT("Click the map where it belongs. Right click puts the pin back.") :
		TEXT("Pick a pin, then click the map. Right click rubs one out."),12,QRFieldUI::Soft,14);

	if (const FQRMapMark* M = Find(&Sheet,Selected))
	{
		Head(TEXT("THIS MARK"));
		QRFieldMenu::Wrap(WidgetTree,Body,UQRMapDirector::TitleOf(*M),18,QRFieldUI::Paper,2);
		const FString Way = WayTo(M->X,M->Y);
		if (!Way.IsEmpty()) QRFieldMenu::Wrap(WidgetTree,Body,Way,14,QRFieldUI::Ice,2);
		const FString Told = Story(*M);
		if (!Told.IsEmpty()) QRFieldMenu::Wrap(WidgetTree,Body,Told,13,QRFieldUI::Soft,6);
		if (CanRubOut(*M)) AddButton(AddRow(Body,8.f),TEXT("Rub it out"),EQRMapPress::RubOut,M->Id);
	}

	// What is closest, so a mark can be found without searching the paper.
	const APawn* Me = GetOwningPlayerPawn();
	if (Me && !Sheet.Marks.IsEmpty())
	{
		const FVector At = Me->GetActorLocation()/100.0;
		TArray<const FQRMapMark*> Near;
		for (const FQRMapMark& M : Sheet.Marks) Near.Add(&M);
		const auto Gap = [&At](const FQRMapMark& M) { return FMath::Square(M.X-At.X)+FMath::Square(M.Y-At.Y); };
		Near.Sort([&Gap](const FQRMapMark& A, const FQRMapMark& B) { return Gap(A)<Gap(B); });
		Head(TEXT("CLOSEST"));
		int32 Water = 0, Told = 0;
		for (const FQRMapMark* M : Near)
		{
			if (Told>=NearestShown) break;
			if (M->Kind==uint8(QRMap::EMark::Water) && ++Water>2) continue;   // pools would fill the list
			AddButton(AddRow(Body,3.f),UQRMapDirector::TitleOf(*M)+((M->Flags&QRMap::Rumour) ? TEXT("?") : TEXT(""))+TEXT("    ")+WayTo(M->X,M->Y),
				EQRMapPress::Select,M->Id,M->Id==Selected);
			++Told;
		}
	}

	QRFieldUI::Line(WidgetTree,Body,FString(),4,QRFieldUI::Soft);
	Head(TEXT("SHOW"));
	Row = AddRow(Body,4.f);
	AddButton(Row,TEXT("Where I am"),EQRMapPress::FindMe,0);
	if (Sheet.Marks.ContainsByPredicate([](const FQRMapMark& M) { return M.Kind==uint8(QRMap::EMark::Home); }))
		AddButton(Row,TEXT("Our camp"),EQRMapPress::FindHome,0);
	const int32 On = Paper ? Paper->GetLayers() : 3;
	Row = AddRow(Body,8.f);
	AddButton(Row,TEXT("All ground"),EQRMapPress::Layer,3,On==3);
	AddButton(Row,TEXT("Walked"),EQRMapPress::Layer,1,On==1);
	AddButton(Row,TEXT("Scouted"),EQRMapPress::Layer,2,On==2);
	QRFieldMenu::Wrap(WidgetTree,Body,Words(QRMap::Area(Sheet.GetGround().SquareKm()))+TEXT(" on this sheet."),12,QRFieldUI::Soft);
}

void UQRMapWidget::ScoutPage(UVerticalBox* Body, const UQRMapComponent& Sheet)
{
	using namespace QRMapScreen;
	const bool bGo = Sheet.Page.bScoutsGoOut;
	AddButton(AddRow(Body,6.f),bGo ? TEXT("Scouts go out every morning") : TEXT("Scouts wait to be sent"),EQRMapPress::ScoutsGoOut,bGo ? 0 : 1,bGo);
	if (!Sheet.Page.Note.IsEmpty()) QRFieldMenu::Wrap(WidgetTree,Body,Sheet.Page.Note,13,QRFieldUI::Dawn,10);

	// The pin a scout can be sent to: the picked one, else the closest.
	const FQRMapMark* Goal = Find(&Sheet,Selected);
	if (Goal && Goal->Kind!=uint8(QRMap::EMark::PinScout)) Goal = nullptr;
	if (!Goal && Table.IsValid())
	{
		const FVector At = Table->GetActorLocation()/100.0;
		double Best = 1.0e18;
		for (const FQRMapMark& M : Sheet.Marks)
		{
			const double Gap = FMath::Square(M.X-At.X)+FMath::Square(M.Y-At.Y);
			if (M.Kind==uint8(QRMap::EMark::PinScout) && Gap<Best) { Goal = &M; Best = Gap; }
		}
	}

	const double Now = NowHour(this);
	int32 Scouts = 0;
	for (TActorIterator<AQRNPCColonist> It(GetWorld()); It; ++It)
	{
		AQRNPCColonist* Who = *It;
		if (!Who->bRecruited || Who->ColonistRole!=EQRNPCRole::Scout || Who->IsColonistDead()) continue;
		++Scouts;
		const FString Name = Who->DisplayName.ToString();
		QRFieldMenu::Wrap(WidgetTree,Body,Name,16,QRFieldUI::Paper,1);
		const FQRScoutTrip* Trip = Sheet.Page.Trips.FindByPredicate([&Name](const FQRScoutTrip& T) { return T.Who==Name; });
		if (Trip)
		{
			QRFieldMenu::Wrap(WidgetTree,Body,FString::Printf(TEXT("Out %s, %s. Back %s."),
				ANSI_TO_TCHAR(QRMap::Compass(Trip->Sector*360.0/QRMap::Sectors)),*Words(QRMap::Far(Trip->ReachM)),
				*Words(QRMap::BackWhen(Now,Trip->BackHour))),13,QRFieldUI::Ice,12);
			continue;
		}
		QRFieldMenu::Wrap(WidgetTree,Body,Who->WorkReport.IsEmpty() ? FString(TEXT("In camp")) : Who->WorkReport,13,QRFieldUI::Soft,4);
		auto* Row = AddRow(Body,12.f);
		AddButton(Row,TEXT("Send to blank ground"),EQRMapPress::SendBlank,0,false,Who);
		if (Goal) AddButton(Row,TEXT("Send to the pin"),EQRMapPress::SendToPin,Goal->Id,false,Who);
	}
	QRFieldMenu::Wrap(WidgetTree,Body,Scouts ?
		TEXT("A scout leaves in the morning, walks one way out and another way home, and draws what they saw once they are back. A \"Scout here\" pin tells them where to look.") :
		TEXT("Somebody with the scout's job walks out in the morning and draws what they saw once they are back."),12,QRFieldUI::Soft);
}

void UQRMapWidget::ReportPage(UVerticalBox* Body, const UQRMapComponent& Sheet)
{
	if (Sheet.Page.Reports.IsEmpty())
	{
		QRFieldMenu::Wrap(WidgetTree,Body,TEXT("No reports yet. Bring your own map to the board after a long walk, or send a scout."),14,QRFieldUI::Soft);
		return;
	}
	for (const FQRScoutReport& R : Sheet.Page.Reports)
	{
		QRFieldUI::Line(WidgetTree,Body,FString::Printf(TEXT("DAY %d    %s"),R.Day,*R.Who.ToUpper()),11,QRFieldUI::Dawn,90,3);
		QRFieldMenu::Wrap(WidgetTree,Body,R.Text,14,R.bPinned ? QRFieldUI::Soft : QRFieldUI::Paper,5);
		if (R.bPinned) QRFieldMenu::Wrap(WidgetTree,Body,TEXT("On the map."),12,QRFieldUI::Soft,14);
		else AddButton(AddRow(Body,14.f),TEXT("Pin to the map"),EQRMapPress::PinReport,R.Id);
	}
}

// ── Keys ────────────────────────────────────────────────────────────────

FReply UQRMapWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key)
{
	if (Key.GetKey()!=EKeys::Escape && !QRKeys::Is(EQRKey::Map,Key.GetKey())) return Super::NativeOnPreviewKeyDown(Geometry,Key);
	if (!Key.IsRepeat())
	{
		if (Armed && Key.GetKey()==EKeys::Escape) { Armed = 0; bDirty = true; }
		else Close();
	}
	return FReply::Handled();
}

FReply UQRMapWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	// Clicks beside the page don't reach the game.
	if (Event.GetEffectingButton()==EKeys::LeftMouseButton || Event.GetEffectingButton()==EKeys::RightMouseButton) return FReply::Handled();
	return Super::NativeOnMouseButtonDown(Geometry,Event);
}
