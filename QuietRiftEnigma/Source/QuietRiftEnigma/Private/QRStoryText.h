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

	// A chapter that can be worked on now: the one shown, or a way to the
	// council that is open beside it.
	inline bool IsOpen(const FQRStoryBoard& Story,int32 Mission)
	{
		return Mission>=0 && !((Story.Finished>>Mission)&1) &&
			(Mission==Story.Mission || (QRStory::IsWay(Mission) && ((Story.Ways>>(Mission-QRStory::FirstWay))&1)));
	}

	// The same as LineMet for any open chapter.
	inline bool LineMetOf(const FQRStoryBoard& Story,int32 Mission,int32 Index)
	{
		return QRStory::IsWay(Mission) ? (Story.WayBits>>((Mission-QRStory::FirstWay)*QRStory::MaxLines+Index))&1 : LineMet(Story,Index);
	}

	// Everything the page of the last undertaking shows, to tell whether it changed.
	inline FString RootWords(const FQRStoryBoard& Story)
	{
		FString Out=FString::Printf(TEXT("%d %d %d "),Story.Mission,int32(Story.Root.Stage),int32(Story.Root.Way))+Story.Root.Status+FString::Join(Story.Root.Shut,TEXT("|"));
		for (const FQRRootRow& Site : Story.Root.Sites) Out+=Site.Name+Site.Words+FString::FromInt(Site.Orders);
		return Out;
	}

	// "3 / 4", "Done" or nothing for a yes-or-no line still open.
	inline FString ReadoutOf(const FQRStoryBoard& Story,int32 Mission,int32 Index)
	{
		if (LineMetOf(Story,Mission,Index)) return TEXT("Done");
		const bool bWay=QRStory::IsWay(Mission);
		const int32 At=bWay ? (Mission-QRStory::FirstWay)*QRStory::MaxLines+Index : Index;
		const TArray<int32>& Asked=bWay ? Story.WayWant : Story.Want;
		const TArray<int32>& Got=bWay ? Story.WayHave : Story.Have;
		const int32 Want=Asked.IsValidIndex(At) ? Asked[At] : 1;
		const int32 Have=Got.IsValidIndex(At) ? Got[At] : 0;
		return Want>1 ? FString::Printf(TEXT("%d / %d"),Have,Want) : FString();
	}
	inline FString Readout(const FQRStoryBoard& Story,int32 Index) { return ReadoutOf(Story,Story.Mission,Index); }

	// The hint, with a direction only where the player would know one: a
	// survivor calling out, people waiting at the edge of the camp, a post the
	// raiders came from. Given from the way the reader faces; nobody here
	// carries a compass.
	inline FString Hint(const QRStory::Row& Row,const FQRStoryBoard& Story,const APawn* Reader,bool bInJournal=false)
	{
		FString Out=Words(Row.Hint);
		const int32 Index=QRStory::Find(Row.Id);
		// The last undertaking: what is next is worked out by the host.
		if (Index==QRStory::RootHold && Index==Story.Mission && !Story.Root.Status.IsEmpty())
			return Story.Root.Status+(bInJournal ? FString() : FString(TEXT(" The journal (K) has all of it under Story.")));
		// The night after the council asks for more on some courses.
		const FString Night=Index==QRStory::LastNight ? Words(QRStory::HoldHint(QRStory::Ending(Story.Ending))) : FString();
		if (!Night.IsEmpty()) Out+=TEXT(" ")+Night;
		if (QRStory::IsWay(Index) && !bInJournal) Out+=TEXT(" There are other ways to the council: the journal (K) lists them all under Story.");
		if (Story.bHasPlace && Reader)
		{
			const FVector To=Story.Place-Reader->GetActorLocation();
			const FVector Facing=Reader->GetControlRotation().Vector();
			const std::string Way=QRStory::Direction(To.X,To.Y,Facing.X,Facing.Y);
			Out+=FString(Out.IsEmpty() ? TEXT("") : TEXT(" "))+
				(Row.Place==QRStory::Where::Newcomers ? TEXT("They are waiting: ") : Row.Place==QRStory::Where::Post ? TEXT("The nearest one: ")
				: TEXT("Someone is calling: "))+FString(UTF8_TO_TCHAR(Way.c_str()))+TEXT(".");
		}
		return Out;
	}
}
