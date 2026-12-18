#include "QRVeraLines.h"
#include "QRVeraSubsystem.h"

// Every tone states the same fact; urgent lines lead with it. The completed
// study lines are the Design Bible's preview table (Docs/UI/ATLAS/ATLAS_VERA.md).
// Health advice stays cause-neutral: VERA doesn't know why health fell.
namespace QRVeraLines
{
	static FText StudyCompleteLine(EQRVeraTone Tone)
	{
		switch (Tone)
		{
		case EQRVeraTone::Endearing:    return NSLOCTEXT("QRVera", "StudyComplete.Endearing", "Nice find, sweetheart. I saved your notes.");
		case EQRVeraTone::Sassy:        return NSLOCTEXT("QRVera", "StudyComplete.Sassy", "Look at you, field scientist. Logged.");
		case EQRVeraTone::Sarcastic:    return NSLOCTEXT("QRVera", "StudyComplete.Sarcastic", "Another triumph for standing very still. Recorded.");
		case EQRVeraTone::Motherly:     return NSLOCTEXT("QRVera", "StudyComplete.Motherly", "Saved it, love. Check your footing on the way back.");
		case EQRVeraTone::Flirtatious:  return NSLOCTEXT("QRVera", "StudyComplete.Flirtatious", "You have a good eye. I saved that one.");
		case EQRVeraTone::Military:     return NSLOCTEXT("QRVera", "StudyComplete.Military", "Study complete. Record filed.");
		case EQRVeraTone::Enthusiastic: return NSLOCTEXT("QRVera", "StudyComplete.Enthusiastic", "We got it! Take a look at the new entry.");
		case EQRVeraTone::Unhinged:     return NSLOCTEXT("QRVera", "StudyComplete.Unhinged", "The archive demands another specimen. This one is filed.");
		case EQRVeraTone::Minimalist:   return NSLOCTEXT("QRVera", "StudyComplete.Minimalist", "Logged.");
		default:                        return NSLOCTEXT("QRVera", "StudyComplete.Professional", "Specimen recorded. Field notes updated.");
		}
	}

	static FText HealthCriticalLine(EQRVeraTone Tone)
	{
		switch (Tone)
		{
		case EQRVeraTone::Endearing:    return NSLOCTEXT("QRVera", "HealthCritical.Endearing", "Health critical, sweetheart. Get somewhere safe and treat it.");
		case EQRVeraTone::Sassy:        return NSLOCTEXT("QRVera", "HealthCritical.Sassy", "Health critical. Get safe and sort it out. Now.");
		case EQRVeraTone::Sarcastic:    return NSLOCTEXT("QRVera", "HealthCritical.Sarcastic", "Health critical. Not a drill. Get safe and treat it.");
		case EQRVeraTone::Motherly:     return NSLOCTEXT("QRVera", "HealthCritical.Motherly", "Health critical, love. Get somewhere safe and see to yourself.");
		case EQRVeraTone::Flirtatious:  return NSLOCTEXT("QRVera", "HealthCritical.Flirtatious", "Health critical. Get somewhere safe. I want you back in one piece.");
		case EQRVeraTone::Military:     return NSLOCTEXT("QRVera", "HealthCritical.Military", "Health critical. Get to safety. Treat now.");
		case EQRVeraTone::Enthusiastic: return NSLOCTEXT("QRVera", "HealthCritical.Enthusiastic", "Health critical! Get somewhere safe and treat it, quick!");
		case EQRVeraTone::Unhinged:     return NSLOCTEXT("QRVera", "HealthCritical.Unhinged", "Health critical. The archive refuses to lose you. Get safe and treat it.");
		case EQRVeraTone::Minimalist:   return NSLOCTEXT("QRVera", "HealthCritical.Minimalist", "Health critical.");
		default:                        return NSLOCTEXT("QRVera", "HealthCritical.Professional", "Health critical. Get somewhere safe and treat it now.");
		}
	}

	static FText JournalOpenLine(EQRVeraTone Tone)
	{
		switch (Tone)
		{
		case EQRVeraTone::Endearing:    return NSLOCTEXT("QRVera", "JournalOpen.Endearing", "There you are. Your journal's ready.");
		case EQRVeraTone::Sassy:        return NSLOCTEXT("QRVera", "JournalOpen.Sassy", "Back to the books? Journal's open.");
		case EQRVeraTone::Sarcastic:    return NSLOCTEXT("QRVera", "JournalOpen.Sarcastic", "The journal. Riveting as ever. It's open.");
		case EQRVeraTone::Motherly:     return NSLOCTEXT("QRVera", "JournalOpen.Motherly", "Here's your journal, love. Keep an eye on your surroundings while you read.");
		case EQRVeraTone::Flirtatious:  return NSLOCTEXT("QRVera", "JournalOpen.Flirtatious", "Hello again. Your journal's open.");
		case EQRVeraTone::Military:     return NSLOCTEXT("QRVera", "JournalOpen.Military", "Journal open.");
		case EQRVeraTone::Enthusiastic: return NSLOCTEXT("QRVera", "JournalOpen.Enthusiastic", "Journal time! Everything you've recorded is right here.");
		case EQRVeraTone::Unhinged:     return NSLOCTEXT("QRVera", "JournalOpen.Unhinged", "The journal remembers everything. Well, everything you showed it.");
		case EQRVeraTone::Minimalist:   return NSLOCTEXT("QRVera", "JournalOpen.Minimalist", "Journal.");
		default:                        return NSLOCTEXT("QRVera", "JournalOpen.Professional", "Journal open. Your notes are current.");
		}
	}

	FText LineText(int32 Event, EQRVeraTone Tone)
	{
		switch (Event)
		{
		case HealthCritical: return HealthCriticalLine(Tone);
		case JournalOpen: return JournalOpenLine(Tone);
		default: return StudyCompleteLine(Tone);
		}
	}

	FName EventId(int32 Event)
	{
		switch (Event)
		{
		case Preview: return FName(TEXT("VERA.Preview"));
		case HealthCritical: return FName(TEXT("VERA.HealthCritical"));
		case JournalOpen: return FName(TEXT("VERA.JournalOpen"));
		default: return FName(TEXT("VERA.StudyComplete"));
		}
	}

	FName LineId(int32 Event, EQRVeraTone Tone)
	{
		const TCHAR* Line = Event==HealthCritical ? TEXT("HealthCritical")
			: (Event==JournalOpen ? TEXT("JournalOpen") : TEXT("StudyComplete"));
		return FName(*FString::Printf(TEXT("%s.%s"), Line, ANSI_TO_TCHAR(QRVeraLogic::ToneName(int32(Tone)))));
	}

	FText ToneLabel(EQRVeraTone Tone)
	{
		switch (Tone)
		{
		case EQRVeraTone::Endearing:    return NSLOCTEXT("QRVera", "Tone.Endearing", "Endearing");
		case EQRVeraTone::Sassy:        return NSLOCTEXT("QRVera", "Tone.Sassy", "Sassy");
		case EQRVeraTone::Sarcastic:    return NSLOCTEXT("QRVera", "Tone.Sarcastic", "Sarcastic");
		case EQRVeraTone::Motherly:     return NSLOCTEXT("QRVera", "Tone.Motherly", "Motherly");
		case EQRVeraTone::Flirtatious:  return NSLOCTEXT("QRVera", "Tone.Flirtatious", "Flirtatious");
		case EQRVeraTone::Military:     return NSLOCTEXT("QRVera", "Tone.Military", "Military");
		case EQRVeraTone::Enthusiastic: return NSLOCTEXT("QRVera", "Tone.Enthusiastic", "Enthusiastic");
		case EQRVeraTone::Unhinged:     return NSLOCTEXT("QRVera", "Tone.Unhinged", "Unhinged");
		case EQRVeraTone::Minimalist:   return NSLOCTEXT("QRVera", "Tone.Minimalist", "Minimalist");
		default:                        return NSLOCTEXT("QRVera", "Tone.Professional", "Professional");
		}
	}
}
