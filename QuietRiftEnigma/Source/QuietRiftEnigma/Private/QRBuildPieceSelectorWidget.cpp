#include "QRBuildPieceSelectorWidget.h"
#include "QRFieldMenu.h"
#include "QRMenuState.h"
#include "QRItemCatalog.h"
#include "QRFramePiece.h"
#include "QRFieldShelter.h"
#include "QRPowerPiece.h"
#include "QRCartographyBoard.h"
#include "QRWashStand.h"
#include "QREscapeCraft.h"
#include "QRFoodStore.h"
#include "QRDefencePiece.h"
#include "QRPenPiece.h"
#include "QRCampPiece.h"
#include "QRCraftingBench.h"
#include "InputCoreTypes.h"
#include "QRBuildModeComponent.h"
#include "QRBuildTypes.h"
#include "QRUISound.h"
#include "QRUIInput.h"
#include "QRKeys.h"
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
#include "Engine/DataTable.h"
#include "GameFramework/PlayerController.h"

UQRBuildPieceButton::UQRBuildPieceButton()
{
	OnClicked.AddDynamic(this, &UQRBuildPieceButton::HandleClicked);
}

void UQRBuildPieceButton::HandleClicked()
{
	auto* Picker = Cast<UQRBuildPieceSelectorWidget>(OwningWidget.Get());
	if (FilterIndex!=INDEX_NONE)
	{
		if (Picker) Picker->ChooseFilter(FilterIndex);
		return;
	}
	if (!Picker || !TargetBuild.IsValid() || PieceId.IsNone()) return;
	FText Reason;
	if (!TargetBuild->IsPieceUnlocked(PieceId,Reason))
	{
		QRUISound::PlayDeny(this);
		Picker->Bind(TargetBuild.Get());
		return;
	}
	TargetBuild->SelectPiece(PieceId);
	if (!TargetBuild->GhostActor)
	{
		QRUISound::PlayDeny(this);
		return;
	}
	QRUISound::PlayConfirm(this);
	Picker->CloseAndReturnToGame();
}

UQRBuildPieceSelectorWidget::UQRBuildPieceSelectorWidget(const FObjectInitializer& OI)
	: Super(OI)
{
	SetIsFocusable(true);
}

TSharedRef<SWidget> UQRBuildPieceSelectorWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;
		// The chooser is modal. A click in a gap must never place a ghost.
		Canvas->SetVisibility(ESlateVisibility::Visible);

		auto* Panel = QRFieldUI::Sheet(WidgetTree,Canvas,494,644,HAlign_Right);
		auto* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Panel->SetContent(Column);
		TitleText = QRFieldUI::Line(WidgetTree,Column,TEXT("CONSTRUCTION"),21,QRFieldUI::Paper,100,4);
		Summary = QRFieldUI::Line(WidgetTree,Column,TEXT(""),12,QRFieldUI::Dawn,15,12);
		Search = QRFieldMenu::SearchBox(WidgetTree,Column,TEXT("Find a piece, category or material"));
		Search->OnTextChanged.AddDynamic(this,&UQRBuildPieceSelectorWidget::HandleSearch);
		Filters = QRFieldMenu::Tabs<UQRBuildPieceButton>(WidgetTree,Column,this,
			{TEXT("All"),TEXT("Stocked"),TEXT("Stations"),TEXT("Locked"),TEXT("Cabin")});
		List = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		Column->AddChildToVerticalBox(List)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		Column->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,QRFieldUI::Action,2))->SetPadding(FMargin(0,8));
		QRFieldMenu::Wrap(WidgetTree,Column,TEXT("Preview any unlocked plan. Placing it takes the materials from your pack first, then from depots within reach of the spot."),12,QRFieldUI::Soft,6);
		QRFieldUI::Line(WidgetTree,Column,FString::Printf(TEXT("%s Place    %s Rotate    %s Plans    %s Dismantle    %s Exit"),
			*QRKeys::Name(EQRKey::Fire),*QRKeys::Name(EQRKey::Reload),*QRKeys::Name(EQRKey::Craft),*QRKeys::Name(EQRKey::Interact),*QRKeys::Name(EQRKey::Drop)),11,QRFieldUI::Ice,10,8);
		CloseButton = QRFieldUI::MenuAction(WidgetTree,Column,TEXT("Close picker"));
		CloseButton->OnClicked.AddDynamic(this, &UQRBuildPieceSelectorWidget::HandleClose);
	}
	return Super::RebuildWidget();
}

void UQRBuildPieceSelectorWidget::Bind(UQRBuildModeComponent* InBuild)
{
	Build = InBuild;
	FilterIndex=InBuild ? InBuild->PlanFilter : 0;
	if (Filters) QRFieldMenu::Highlight(Filters,FilterIndex);
	RebuildList();
}

void UQRBuildPieceSelectorWidget::HandleSearch(const FText& Text)
{
	Query = Text.ToString().TrimStartAndEnd();
	RebuildList();
}

void UQRBuildPieceSelectorWidget::ChooseFilter(int32 Index)
{
	FilterIndex = Index;
	if (Build) Build->PlanFilter=Index;
	QRFieldMenu::Highlight(Filters,FilterIndex);
	QRUISound::PlayClick(this);
	RebuildList();
}

FReply UQRBuildPieceSelectorWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key)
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

FReply UQRBuildPieceSelectorWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (Event.GetEffectingButton()==EKeys::LeftMouseButton) return FReply::Handled();
	return Super::NativeOnMouseButtonDown(Geometry,Event);
}

void UQRBuildPieceSelectorWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry,DeltaTime);
	RefreshAccum += DeltaTime;
	if (RefreshAccum<.75f) return;
	RefreshAccum = 0;
	RebuildList(false);
}

void UQRBuildPieceSelectorWidget::RebuildList(bool bReset)
{
	if (!List || !Summary) return;
	struct FEntry
	{
		FName Id;
		FString Name, Category, Cost, Lock;
		int32 Rank;
	};
	TArray<FEntry> Rows;
	int32 Stocked = 0;
	const UDataTable* Catalog = IsValid(Build.Get()) ? Build->PieceCatalog.Get() : nullptr;
	if (IsValid(Build.Get()))
	{
		for (const FName Id : Build->GetPieceIds())
		{
			const auto* Piece = Build->FindPieceRow(Id);
			if (!Piece) continue;
			FText Reason;
			const bool bOpen = Build->IsPieceUnlocked(Id,Reason);
			const bool bSupplied = Build->HasMaterialsFor(Id);
			const bool bStation = AQRCraftingBench::FindStationSpec(Id)!=nullptr;
			const bool bCabin=AQRFramePiece::Plans().Contains(Id) || Id==AQRBedroll::BedrollId() ||
				Id==AQRFieldShelter::PieceId();
			if (!QRMenuState::BuildTab(FilterIndex,bOpen,bSupplied,bStation,bCabin)) continue;
			const FString Name = Piece->DisplayName.IsEmpty() ? FQRItemCatalog::PrettyName(Id) : Piece->DisplayName.ToString();
			const FString Category = bStation ? FString(TEXT("Station")) :
				AQRPowerPiece::IsPowerPiece(Id) ? FString(TEXT("Power")) :
				AQRFoodStore::IsFoodPiece(Id) ? FString(TEXT("Food")) :
				StaticEnum<EQRBuildCategory>()->GetDisplayNameTextByValue(int64(Piece->Category)).ToString();
			TArray<FString> Parts;
			for (const auto& Cost : Piece->MaterialCost)
			{
				if (Cost.bIsReusable) continue;
				Parts.Add(Build->CostLine(Cost));
			}
			const FString CostText = Parts.IsEmpty() ? FString(TEXT("No materials needed")) : FString::Join(Parts,TEXT("    •    "));
			if (!Query.IsEmpty() && !Name.Contains(Query) && !Category.Contains(Query) &&
				!CostText.Contains(Query) && !Reason.ToString().Contains(Query)) continue;
			if (bOpen && bSupplied) ++Stocked;
			Rows.Add(FEntry{Id,Name,Category,CostText,Reason.ToString(),QRMenuState::BuildRank(bOpen,bSupplied)});
		}
	}
	Rows.Sort([this](const FEntry& A, const FEntry& B)
	{
		if (FilterIndex==4)
		{
			// Keep foundations first even when the player can only afford a door.
			const int32 StepA=AQRFramePiece::BuildOrder(A.Id);
			const int32 StepB=AQRFramePiece::BuildOrder(B.Id);
			if (StepA!=StepB) return StepA<StepB;
		}
		if (A.Rank!=B.Rank) return A.Rank<B.Rank;
		if (A.Category!=B.Category) return A.Category<B.Category;
		return A.Name==B.Name ? A.Id.LexicalLess(B.Id) : A.Name<B.Name;
	});
	const FName Current = IsValid(Build.Get()) ? Build->CurrentPieceId : NAME_None;
	FString Signature = Current.ToString()+(Catalog ? TEXT("|catalog") : TEXT("|missing"));
	for (const auto& E : Rows)
		Signature += FString::Printf(TEXT("|%s/%s/%s/%s/%s/%d"),*E.Id.ToString(),*E.Name,*E.Category,*E.Cost,*E.Lock,E.Rank);
	if (!bReset && Signature==LastRows) return;
	LastRows = MoveTemp(Signature);
	const float Offset = bReset ? 0.f : List->GetScrollOffset();
	List->ClearChildren();
	Summary->SetText(FText::FromString(FString::Printf(TEXT("%d shown     •     %d stocked     •     Have / need"),Rows.Num(),Stocked)));
	if (Rows.IsEmpty())
	{
		auto* Empty = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(Empty,14,QRFieldUI::Soft);
		Empty->SetAutoWrapText(true);
		Empty->SetText(FText::FromString(!Catalog ? TEXT("No construction plans available.") :
			TEXT("No matching plans. Try All or clear your search.")));
		List->AddChild(Empty);
	}
	for (const auto& E : Rows)
	{
		auto* Button = WidgetTree->ConstructWidget<UQRBuildPieceButton>(UQRBuildPieceButton::StaticClass());
		Button->PieceId = E.Id;
		Button->TargetBuild = Build.Get();
		Button->OwningWidget = this;
		QRFieldUI::Style(Button,Current==E.Id ? QRFieldUI::Action : QRFieldUI::Well,14,10);
		auto* Block = QRFieldMenu::Card(WidgetTree,Button);
		const TCHAR* State = E.Rank==2 ? TEXT("LOCKED") : E.Rank==1 ? TEXT("SHORT ON MATERIALS") : TEXT("STOCKED");
		QRFieldMenu::Wrap(WidgetTree,Block,FString::Printf(TEXT("%s    /    %s%s"),*E.Category.ToUpper(),
			State,Current==E.Id ? TEXT("    /    SELECTED") : TEXT("")),10,E.Rank ? QRFieldUI::Dawn : QRFieldUI::Ice,3,80);
		QRFieldMenu::Wrap(WidgetTree,Block,E.Name,15,QRFieldUI::Paper,4);
		FString Guide=AQRFramePiece::Hint(E.Id);
		if (E.Id==AQRBedroll::BedrollId()) Guide=TEXT("Under a roof   /   F twice to rest");
		if (E.Id==AQRFieldShelter::PieceId()) Guide=TEXT("Field camp   /   Dry ground or foundation");
		if (AQRPowerPiece::IsPowerPiece(E.Id)) Guide=AQRPowerPiece::Hint(E.Id);
		if (E.Id==AQRCartographyBoard::PieceId()) Guide=AQRCartographyBoard::Hint();
		if (E.Id==AQRWashStand::PieceId()) Guide=AQRWashStand::Hint();
		if (E.Id==AQREscapeCraft::PieceId()) Guide=AQREscapeCraft::Hint();
		if (AQRFoodStore::IsFoodPiece(E.Id)) Guide=AQRFoodStore::Hint(E.Id);
		if (AQRDefencePiece::IsDefencePiece(E.Id)) Guide=AQRDefencePiece::Hint(E.Id);
		if (AQRPenPiece::IsPenPiece(E.Id)) Guide=AQRPenPiece::Hint(E.Id);
		if (AQRCampPiece::IsCampThing(E.Id)) Guide=AQRCampPiece::Hint(E.Id);
		if (!Guide.IsEmpty()) QRFieldMenu::Wrap(WidgetTree,Block,Guide,12,QRFieldUI::Soft,3);
		QRFieldMenu::Wrap(WidgetTree,Block,E.Cost,12,E.Rank==1 ? QRFieldUI::Dawn : QRFieldUI::Ice);
		if (!E.Lock.IsEmpty()) QRFieldMenu::Wrap(WidgetTree,Block,E.Lock,12,QRFieldUI::Dawn);
		// A missing ingredient still permits a preview. Only research locks block selection.
		if (E.Rank==2) Button->SetIsEnabled(false);
		auto* Gap = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Gap->SetBrushColor(FLinearColor::Transparent);
		Gap->SetPadding(FMargin(0,0,4,6));
		Gap->SetContent(Button);
		List->AddChild(Gap);
	}
	List->SetScrollOffset(Offset);
}

void UQRBuildPieceSelectorWidget::HandleClose()
{
	QRUISound::PlayClick(this);
	CloseAndReturnToGame();
}

void UQRBuildPieceSelectorWidget::CloseAndReturnToGame()
{
	APlayerController* PC = GetOwningPlayer();
	if (IsValid(Build.Get()) && Build->CurrentPieceId.IsNone()) Build->ExitBuildMode();
	RemoveFromParent();
	QRUIInput::ReturnToGame(PC);
}
