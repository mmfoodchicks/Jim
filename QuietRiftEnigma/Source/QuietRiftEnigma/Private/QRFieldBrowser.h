#pragma once
#include "QRFieldMenu.h"
#include "QRItemPresentation.h"
#include "QRItemDefinition.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"

namespace QRFieldBrowser
{
	inline UVerticalBox* Panel(UWidgetTree* Tree, UCanvasPanel* Canvas, const TCHAR* Title,
		float Width=1060, float Height=650)
	{
		QRFieldUI::Shade(Tree,Canvas);
		auto* Body = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		QRFieldUI::Sheet(Tree,Canvas,Width,Height)->SetContent(Body);
		QRFieldUI::Line(Tree,Body,Title,22,QRFieldUI::Paper,110,9);
		return Body;
	}

	inline UHorizontalBox* Split(UWidgetTree* Tree, UVerticalBox* Body)
	{
		auto* Row = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		auto* Area = Body->AddChildToVerticalBox(Row);
		Area->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Area->SetPadding(FMargin(0,8,0,12));
		return Row;
	}

	inline UVerticalBox* Pane(UWidgetTree* Tree, UHorizontalBox* Row, float Weight)
	{
		auto* Column = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		auto* Cell = Row->AddChildToHorizontalBox(Column);
		FSlateChildSize Stretch(ESlateSizeRule::Fill);
		Stretch.Value = Weight;
		Cell->SetSize(Stretch);
		Cell->SetPadding(FMargin(5,0));
		return Column;
	}

	inline UScrollBox* Scroll(UWidgetTree* Tree, UVerticalBox* Column)
	{
		auto* List = Tree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		Column->AddChildToVerticalBox(List)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		return List;
	}

	inline UVerticalBox* Page(UWidgetTree* Tree, UScrollBox* List)
	{
		List->ClearChildren();
		List->ScrollToStart();
		auto* Body = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		List->AddChild(Body);
		return Body;
	}

	inline FString NameOf(const UQRItemDefinition* Def)
	{
		return Def->DisplayName.IsEmpty() ? Def->ItemId.ToString() : Def->DisplayName.ToString();
	}

	inline void Item(UWidgetTree* Tree, UVerticalBox* Body, const UQRItemDefinition* Def)
	{
		if (auto* Texture = QRItemPresentation::Icon(Def))
		{
			auto* Frame = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Frame->SetWidthOverride(104);
			Frame->SetHeightOverride(104);
			auto* Art = Tree->ConstructWidget<UImage>(UImage::StaticClass());
			Art->SetBrushFromTexture(Texture,false);
			Frame->SetContent(Art);
			Body->AddChildToVerticalBox(Frame)->SetHorizontalAlignment(HAlign_Left);
		}
		QRFieldMenu::Wrap(Tree,Body,FString::Printf(TEXT("%.2f kg    /    %.2f L    /    Stack %d"),
			Def->MassKg,Def->VolumeLiters,Def->MaxStackSize),13,QRFieldUI::Ice,12);
	}
}
