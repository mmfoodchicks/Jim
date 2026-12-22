#pragma once

// Writes a mark onto somebody's own map sheet from outside the map: who holds a
// Remnant site, and the search area for the capital.

#include "QRCharacter.h"
#include "QRMapComponent.h"
#include "QRMapDirector.h"
#include "QRMapRules.h"

namespace QRMapNote
{
	// True when the sheet is different afterwards. One that was rubbed out stays
	// so; a full sheet gives up its oldest water, as UQRMapDirector does it.
	inline bool Put(UQRMapDirector::FSheet& Sheet, const FQRMapMark& Fresh)
	{
		if (Sheet.Removed.Contains((Fresh.Flags & QRMap::Rumour) ? -Fresh.Id : Fresh.Id)) return false;
		if (FQRMapMark* Old=Sheet.Marks.FindByPredicate([&Fresh](const FQRMapMark& M) { return M.Id==Fresh.Id; }))
		{
			if (Old->Flags==Fresh.Flags && Old->X==Fresh.X && Old->Y==Fresh.Y && Old->RadiusM==Fresh.RadiusM && Old->Label==Fresh.Label) return false;
			*Old=Fresh;
			return true;
		}
		if (Sheet.Marks.Num()>=QRMap::MaxMarks)
		{
			const int32 Wet=Sheet.Marks.IndexOfByPredicate([](const FQRMapMark& M) { return M.Kind==static_cast<uint8>(QRMap::EMark::Water); });
			if (Wet==INDEX_NONE) return false;
			Sheet.Marks.RemoveAt(Wet);
		}
		Sheet.Marks.Add(Fresh);
		return true;
	}

	inline void Send(const AQRCharacter& Person, const UQRMapDirector::FSheet& Sheet)
	{
		if (UQRMapComponent* Link=UQRMapComponent::For(&Person)) Link->SetMarks(Sheet.Marks);
	}
}
