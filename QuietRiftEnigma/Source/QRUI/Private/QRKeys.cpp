#include "QRKeys.h"
#include "Misc/ConfigCacheIni.h"
#include <string>

namespace QRKeysLocal
{
	static const TCHAR* const Section = TEXT("/Script/QuietRiftEnigma.UserSettings");
	static FKey Chosen[QRKeyRules::Rows];
	static bool bRead = false;
	static bool bPad = false;
	static int32 Changes = 0;

	static FKey Default(int32 Row) { return FKey(FName(ANSI_TO_TCHAR(QRKeyRules::Table[Row].Key))); }
	static FString IniName(int32 Row) { return FString(TEXT("Key_")) + ANSI_TO_TCHAR(QRKeyRules::Table[Row].Id); }

	static void Read()
	{
		if (bRead) return;
		bRead = true;
		for (int32 I = 0; I < QRKeyRules::Rows; ++I) Chosen[I] = Default(I);
		if (!GConfig) return;
		for (int32 I = 0; I < QRKeyRules::Rows; ++I)
		{
			FString Saved;
			if (!GConfig->GetString(Section, *IniName(I), Saved, GGameUserSettingsIni) || Saved.IsEmpty()) continue;
			const FKey Key{ FName(*Saved) };
			if (QRKeys::MayUse(Key)) Chosen[I] = Key;
		}
		// A file edited by hand may give two things the same key: the later one goes back.
		for (int32 I = 0; I < QRKeyRules::Rows; ++I)
		{
			for (int32 J = 0; J < I; ++J) if (Chosen[I] == Chosen[J]) Chosen[I] = Default(I);
		}
	}

	static void Write()
	{
		if (!GConfig) return;
		for (int32 I = 0; I < QRKeyRules::Rows; ++I)
		{
			if (Chosen[I] == Default(I)) GConfig->RemoveKey(Section, *IniName(I), GGameUserSettingsIni);
			else GConfig->SetString(Section, *IniName(I), *Chosen[I].GetFName().ToString(), GGameUserSettingsIni);
		}
		GConfig->Flush(false, GGameUserSettingsIni);
		++Changes;
	}
}

FKey QRKeys::Of(EQRKey What)
{
	QRKeysLocal::Read();
	return QRKeysLocal::Chosen[static_cast<int32>(What)];
}

FKey QRKeys::AlsoOf(EQRKey What)
{
	const char* Second = QRKeyRules::Of(What).Also;
	if (!*Second || Of(What) != QRKeysLocal::Default(static_cast<int32>(What))) return FKey();
	const FKey Key{ FName(ANSI_TO_TCHAR(Second)) };
	for (const FKey& Other : QRKeysLocal::Chosen) if (Other == Key) return FKey();
	return Key;
}

FKey QRKeys::PadOf(EQRKey What)
{
	const char* Button = QRKeyRules::Of(What).Pad;
	return *Button ? FKey(FName(ANSI_TO_TCHAR(Button))) : FKey();
}

bool QRKeys::Is(EQRKey What, const FKey& Pressed)
{
	return Pressed.IsValid() && (Pressed == Of(What) || Pressed == AlsoOf(What));
}

bool QRKeys::MayUse(const FKey& Key)
{
	return Key.IsValid() && !Key.IsGamepadKey() && !Key.IsTouch() && !Key.IsAxis1D() && !Key.IsAxis2D() && !Key.IsAxis3D()
		&& Key != EKeys::Escape && Key != EKeys::LeftCommand && Key != EKeys::RightCommand && Key != EKeys::AnyKey;
}

EQRKey QRKeys::Give(EQRKey What, const FKey& Key)
{
	QRKeysLocal::Read();
	if (What == EQRKey::Pause || What >= EQRKey::Count || !MayUse(Key)) return EQRKey::Count;
	const EQRKey Had = QRKeyRules::Swap(QRKeysLocal::Chosen, What, Key);
	QRKeysLocal::Write();
	return Had;
}

void QRKeys::Reset()
{
	QRKeysLocal::Read();
	for (int32 I = 0; I < QRKeyRules::Rows; ++I) QRKeysLocal::Chosen[I] = QRKeysLocal::Default(I);
	QRKeysLocal::Write();
}

bool QRKeys::AnyChanged()
{
	QRKeysLocal::Read();
	for (int32 I = 0; I < QRKeyRules::Rows; ++I) if (QRKeysLocal::Chosen[I] != QRKeysLocal::Default(I)) return true;
	return false;
}

int32 QRKeys::Edition() { return QRKeysLocal::Changes; }

FString QRKeys::NameOfKey(const FKey& Key)
{
	if (!Key.IsValid()) return TEXT("-");
	const FString Id = Key.GetFName().ToString();
	if (const char* Short = QRKeyRules::ShortOf(TCHAR_TO_ANSI(*Id))) return ANSI_TO_TCHAR(Short);
	return Key.GetDisplayName().ToString();
}

FString QRKeys::Name(EQRKey What)
{
	if (UsesPad())
	{
		const FKey Button = PadOf(What);
		if (Button.IsValid()) return NameOfKey(Button) + (QRKeyRules::Of(What).bHold ? TEXT(" (hold)") : TEXT(""));
	}
	return NameOfKey(Of(What));
}

FString QRKeys::Say(const FString& Text)
{
	if (Text.IsEmpty() || (!UsesPad() && !AnyChanged())) return Text;
	using FWord = std::basic_string<TCHAR>;
	FWord Work(*Text);
	const bool bChanged = QRKeyRules::Reword(Work, [](int Row) -> FWord
	{
		const EQRKey What = static_cast<EQRKey>(Row);
		if (!UsesPad() && Of(What) == QRKeysLocal::Default(Row)) return FWord();
		return FWord(*Name(What));
	});
	return bChanged ? FString(Work.c_str()) : Text;
}

FText QRKeys::Say(const FText& Text)
{
	if (Text.IsEmpty() || (!UsesPad() && !AnyChanged())) return Text;
	const FString Was = Text.ToString();
	const FString Now = Say(Was);
	return Now == Was ? Text : FText::FromString(Now);
}

bool QRKeys::UsesPad() { return QRKeysLocal::bPad; }
void QRKeys::NoteDevice(bool bPad) { QRKeysLocal::bPad = bPad; }
