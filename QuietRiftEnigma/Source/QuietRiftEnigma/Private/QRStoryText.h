#pragma once

// The main story's words for the tracker and the journal, built from the
// replicated board so host and guest read the same thing.
#include "QRColonyBoardComponent.h"
#include "QRStoryRules.h"
#include "GameFramework/Pawn.h"

namespace QRStoryText
{
	inline FString Words(const char* Text) { return FString(UTF8_TO_TCHAR(Text ? Text : "")); }

	inline const QRStory::Row* Current(const UQRColonyBoardComponent* Board)
	{
		return Board && Board->Story.bOn && Board->Story.Mission>=0 && Board->Story.Mission<QRStory::Count
			? &QRStory::Table[Board->Story.Mission] : nullptr;
	}

	inline bool LineMet(const FQRStoryBoard& Story,int32 Index) { return (Story.LineBits>>Index)&1; }

	// "3 / 4", "Done" or nothing for a yes-or-no line still open.
	inline FString Readout(const FQRStoryBoard& Story,int32 Index)
	{
		if (LineMet(Story,Index)) return TEXT("Done");
		const int32 Want=Story.Want.IsValidIndex(Index) ? Story.Want[Index] : 1;
		const int32 Have=Story.Have.IsValidIndex(Index) ? Story.Have[Index] : 0;
		return Want>1 ? FString::Printf(TEXT("%d / %d"),Have,Want) : FString();
	}

	// The hint, with a direction only where the player would know one: a
	// survivor calling out. Given from the way the reader faces; nobody
	// here carries a compass.
	inline FString Hint(const QRStory::Row& Row,const FQRStoryBoard& Story,const APawn* Reader)
	{
		FString Out=Words(Row.Hint);
		if (Story.bHasPlace && Reader)
		{
			const FVector To=Story.Place-Reader->GetActorLocation();
			const FVector Facing=Reader->GetControlRotation().Vector();
			const std::string Way=QRStory::Direction(To.X,To.Y,Facing.X,Facing.Y);
			Out+=FString(Out.IsEmpty() ? TEXT("") : TEXT(" "))+TEXT("Someone is calling: ")+FString(UTF8_TO_TCHAR(Way.c_str()))+TEXT(".");
		}
		return Out;
	}
}
