#pragma once

#include "QRFieldUI.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include <initializer_list>

namespace QRFieldMenu
{
	using namespace QRFieldUI;
	inline UTextBlock* Wrap(UWidgetTree* Tree, UVerticalBox* Box, const FString& Caption,
		int32 Size, FLinearColor Color, float Below=0, int32 Tracking=0)
	{
		auto* T = Line(Tree,Box,Caption,Size,Color,Tracking,Below);
		T->SetAutoWrapText(true);
		return T;
	}

	inline UVerticalBox* Card(UWidgetTree* Tree, UButton* Button)
	{
		auto* Column = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		CastChecked<UButtonSlot>(Button->AddChild(Column))->SetHorizontalAlignment(HAlign_Fill);
		return Column;
	}

	inline UEditableTextBox* SearchBox(UWidgetTree* Tree, UVerticalBox* Column, const TCHAR* Hint)
	{
		auto* Search = Tree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass());
		Search->SetHintText(FText::FromString(Hint));
		auto* Box = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Box->SetHeightOverride(40);
		Box->SetContent(Search);
		Column->AddChildToVerticalBox(Box)->SetPadding(FMargin(0,0,0,8));
		return Search;
	}

	inline UTextBlock* Caption(UWidgetTree* Tree, UButton* Button, const TCHAR* Copy, int32 Size=13)
	{
		auto* T = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Type(T,Size,Paper);
		T->SetText(FText::FromString(QRKeys::Say(Copy)));
		CastChecked<UButtonSlot>(Button->AddChild(FitLine(Tree,T,HAlign_Center)))->SetHorizontalAlignment(HAlign_Fill);
		return T;
	}

	inline UButton* Control(UWidgetTree* Tree, UHorizontalBox* Row, const TCHAR* Copy, FLinearColor Color)
	{
		auto* B = Tree->ConstructWidget<UButton>(UButton::StaticClass());
		Style(B,Color,9,9);
		Caption(Tree,B,Copy);
		auto* Cell = Row->AddChildToHorizontalBox(B);
		Cell->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Cell->SetPadding(FMargin(3,0));
		return B;
	}

	inline void Highlight(UHorizontalBox* Row, int32 Selected)
	{
		if (!Row) return;
		for (int32 I=0; I<Row->GetChildrenCount(); ++I)
			Style(CastChecked<UButton>(Row->GetChildAt(I)),I==Selected ? Action : Well,5,7);
	}

	template<class TButton, class TOwner>
	UHorizontalBox* Tabs(UWidgetTree* Tree, UVerticalBox* Column, TOwner* Owner,
		std::initializer_list<const TCHAR*> Labels)
	{
		auto* Row = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Column->AddChildToVerticalBox(Row)->SetPadding(FMargin(0,0,0,8));
		for (const auto* Label : Labels)
		{
			auto* B = Tree->ConstructWidget<TButton>(TButton::StaticClass());
			B->FilterIndex = Row->GetChildrenCount();
			B->OwningWidget = Owner;
			Caption(Tree,B,Label,12);
			auto* Cell = Row->AddChildToHorizontalBox(B);
			Cell->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			Cell->SetPadding(FMargin(2,0));
		}
		Highlight(Row,0);
		return Row;
	}
}
