#pragma once

#include "Blueprint/WidgetTree.h"
#include "QRFieldGeometry.h"
#include "Components/ScrollBox.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

// Dim Jovian blue, opal type, warm horizon and pale cyan controls.
// Sizes are in UMG layout units, after the project's DPI curve.
namespace QRFieldUI
{
	inline const FLinearColor Ink(.008f,.016f,.030f,.975f);
	inline const FLinearColor Well(.019f,.036f,.061f,1);
	inline const FLinearColor Action(.025f,.155f,.18f,1);
	inline const FLinearColor Paper(.81f,.88f,.96f,1);
	inline const FLinearColor Soft(.47f,.61f,.73f,1);
	inline const FLinearColor Ice(.32f,.84f,.84f,1);
	inline const FLinearColor Dawn(.94f,.72f,.41f,1);
	inline const FLinearColor Danger(.27f,.046f,.036f,1);

	inline const FLinearColor Glass(.006f,.014f,.026f,.82f);
	inline const FLinearColor Alert(1.f,.35f,.22f,1);
	inline const FLinearColor MenuRow(.009f,.022f,.038f,.78f);

	inline UScaleBox* FitLine(UWidgetTree* Tree, UWidget* Content, EHorizontalAlignment Align=HAlign_Left)
	{
		auto* Fit = Tree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass());
		Fit->SetStretch(EStretch::ScaleToFit);
		Fit->SetStretchDirection(EStretchDirection::DownOnly);
		auto* Child = CastChecked<UScaleBoxSlot>(Fit->AddChild(Content));
		Child->SetHorizontalAlignment(Align);
		Child->SetVerticalAlignment(VAlign_Center);
		return Fit;
	}

	inline USizeBox* Rule(UWidgetTree* Tree, FLinearColor Tint, float Thickness)
	{
		auto* Box = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		auto* Strip = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Strip->SetBrushColor(Tint);
		Strip->SetPadding(FMargin(0));
		Strip->SetVisibility(ESlateVisibility::HitTestInvisible);
		Box->SetHeightOverride(Thickness);
		Box->SetContent(Strip);
		return Box;
	}

	inline void Type(UTextBlock* T, int32 Size, FLinearColor Tint, int32 Tracking=0)
	{
		FSlateFontInfo F = T->GetFont();
		F.Size = Size;
		F.LetterSpacing = Tracking;
		T->SetFont(F);
		T->SetColorAndOpacity(FSlateColor(Tint));
	}

	inline UTextBlock* Line(UWidgetTree* Tree, UVerticalBox* Box, const FString& Copy,
		int32 Size, FLinearColor Tint, int32 Tracking=0, float Below=0)
	{
		UTextBlock* T = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Type(T,Size,Tint,Tracking);
		T->SetText(FText::FromString(Copy));
		Box->AddChildToVerticalBox(T)->SetPadding(FMargin(0,0,0,Below));
		return T;
	}

	inline void Style(UButton* B, FLinearColor Base=Well, float X=12, float Y=7)
	{
		FButtonStyle S = B->GetStyle();
		auto Paint = [](FSlateBrush& Brush, FLinearColor Color)
		{
			Brush = FSlateBrush();
			Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
			Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
			Brush.OutlineSettings.CornerRadii = {4.f,4.f,4.f,4.f};
			Brush.TintColor = FSlateColor(Color);
		};
		Paint(S.Normal,Base);
		Paint(S.Hovered,FMath::Lerp(Base,Ice,.18f));
		Paint(S.Pressed,FMath::Lerp(Base,Ink,.44f));
		Paint(S.Disabled,Ink);
		S.NormalPadding = FMargin(X,Y);
		S.PressedPadding = FMargin(X,Y+1,X,FMath::Max(0.f,Y-1));
		B->SetStyle(S);
	}

	inline void MenuStyle(UButton* Button, FLinearColor Tint)
	{
		Style(Button,Tint,18,11);
		FButtonStyle ButtonStyle = Button->GetStyle();
		ButtonStyle.Hovered.TintColor = FSlateColor(FMath::Lerp(Tint,Ice,.21f));
		ButtonStyle.Disabled.TintColor = FSlateColor(FLinearColor(.004f,.012f,.023f,.58f));
		Button->SetStyle(ButtonStyle);
	}

	// Scale the intended size inside the existing fit constraint. Never scale
	// the editor, mouse coordinates, or the project's global DPI curve.
	float Scale();
	void SetScale(float Value);
	UScaleBox* Scaled(UWidgetTree* Tree, UWidget* Content);

	inline void Dock(UWidgetTree* Tree, UCanvasPanel* Canvas, UWidget* Content,
		QRFieldGeometry::Region R, EHorizontalAlignment X, EVerticalAlignment Y)
	{
		auto* Fit = Tree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass());
		Fit->SetStretch(EStretch::ScaleToFit);
		Fit->SetStretchDirection(EStretchDirection::DownOnly);
		Fit->SetVisibility(ESlateVisibility::HitTestInvisible);
		auto* Area = Canvas->AddChildToCanvas(Fit);
		Area->SetAnchors(FAnchors(R.Left,R.Top,R.Right,R.Bottom));
		Area->SetOffsets(FMargin(0));
		auto* Child = CastChecked<UScaleBoxSlot>(Fit->AddChild(Scaled(Tree,Content)));
		Child->SetHorizontalAlignment(X);
		Child->SetVerticalAlignment(Y);
	}

	inline void ScrollColumn(UWidgetTree* Tree, UBorder* Panel, UVerticalBox* Column)
	{
		auto* Scroll = Tree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		Panel->SetContent(Scroll);
		Scroll->AddChild(Column);
	}

	inline UBorder* Shade(UWidgetTree* Tree, UCanvasPanel* Canvas)
	{
		UBorder* BG = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		BG->SetBrushColor(FLinearColor(.002f,.006f,.012f,.65f));
		auto* S = Canvas->AddChildToCanvas(BG);
		S->SetAnchors(FAnchors(0,0,1,1));
		S->SetOffsets(FMargin(0));
		return BG;
	}

	// Fit both axes with a safe inset. Keep root canvas unscaled so
	// absolute-to-local cursor positions still work for popups.
	inline UBorder* Sheet(UWidgetTree* Tree, UCanvasPanel* Canvas, float Width, float Height,
		EHorizontalAlignment Align=HAlign_Center, float Inset=20, bool bFrameless=false, EVerticalAlignment Vertical=VAlign_Center)
	{
		UScaleBox* Fit = Tree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass());
		Fit->SetStretch(EStretch::ScaleToFit);
		Fit->SetStretchDirection(EStretchDirection::DownOnly);
		auto* S = Canvas->AddChildToCanvas(Fit);
		S->SetAnchors(FAnchors(.032f,.04f,.968f,.96f));
		S->SetOffsets(FMargin(0));
		Fit->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		USizeBox* Bounds = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Bounds->SetWidthOverride(Width);
		Bounds->SetHeightOverride(Height);
		auto* Placement = CastChecked<UScaleBoxSlot>(Fit->AddChild(Scaled(Tree,Bounds)));
		Placement->SetHorizontalAlignment(Align);
		Placement->SetVerticalAlignment(Vertical);
		UBorder* Panel = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Panel->SetPadding(FMargin(Inset));
		if (bFrameless)
		{
			Bounds->SetContent(Panel);
			Panel->SetBrushColor(FLinearColor::Transparent);
			return Panel;
		}
		UBorder* Rim = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Rim->SetBrushColor(FLinearColor(.13f,.26f,.32f,.92f));
		Rim->SetPadding(FMargin(1));
		Bounds->SetContent(Rim);
		Panel->SetBrushColor(Ink);
		Rim->SetContent(Panel);
		return Panel;
	}

	inline UButton* MenuAction(UWidgetTree* Tree, UVerticalBox* Parent,
		const FString& Label, TObjectPtr<UTextBlock>* Out=nullptr)
	{
		UButton* B = Tree->ConstructWidget<UButton>(UButton::StaticClass());
		Style(B,Well,18,10);
		UTextBlock* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Type(Text,15,Paper);
		Text->SetText(FText::FromString(Label));
		Text->SetAutoWrapText(true);
		CastChecked<UButtonSlot>(B->AddChild(Text))->SetHorizontalAlignment(HAlign_Fill);
		if (Out) *Out=Text;
		Parent->AddChildToVerticalBox(B)->SetPadding(FMargin(0,3));
		return B;
	}
}
