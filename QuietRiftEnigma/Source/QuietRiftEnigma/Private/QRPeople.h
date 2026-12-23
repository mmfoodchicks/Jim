#pragma once

#include "CoreMinimal.h"
#include "QRNPCColonist.h"
#include "QRTraitRules.h"

// What somebody of the crew is like (QRTraitRules.h), read from their name.
namespace QRPeople
{
	inline uint32 NameOf(const AQRNPCColonist& Who) { return GetTypeHash(Who.DisplayName.ToString()); }
	inline QRTrait::FRow Of(const AQRNPCColonist& Who) { return QRTrait::Sum(QRTrait::Of(NameOf(Who))); }
	inline QRTrait::FTrade TradeOf(const AQRNPCColonist& Who) { return QRTrait::Trade(int32(Who.Career.Specialty), NameOf(Who)); }
	inline FString Wide(const char* Words) { return UTF8_TO_TCHAR(Words); }

	// "Night Owl, Heavy Lifter"
	inline FString Names(const AQRNPCColonist& Who)
	{
		const QRTrait::FPair Pair = QRTrait::Of(NameOf(Who));
		return Wide(QRTrait::Rows[Pair.First].Name) + (Pair.Second < 0 ? FString() : TEXT(", ") + Wide(QRTrait::Rows[Pair.Second].Name));
	}
	// The same with what each of them means, a line for each.
	inline FString Meaning(const AQRNPCColonist& Who)
	{
		const QRTrait::FPair Pair = QRTrait::Of(NameOf(Who));
		FString Out;
		for (const int32 Row : { Pair.First, Pair.Second })
			if (Row >= 0) Out += (Out.IsEmpty() ? TEXT("") : TEXT("\n")) + Wide(QRTrait::Rows[Row].Name) + TEXT(": ") + Wide(QRTrait::Rows[Row].Says);
		return Out;
	}
	// They are no stranger to this job: they did it before the crash.
	inline bool Knows(const AQRNPCColonist& Who, EQRNPCRole Job) { return Job != EQRNPCRole::Unassigned && TradeOf(Who).Also == int32(Job); }
}
