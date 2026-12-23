#pragma once

// Director Imrie and his patience. The capital's anger (0 to 100) rises when
// its posts fall, when somebody meddles at the Remnant sites and when the
// colony learns what the Remnant left. At WarnAt he lets the colony know, at
// ComesAt he says it once more, and then his own guard comes: few, straight
// here, and they never turn back. Who keeps quiet is forgotten again.
// Engine-free; tested by Tools/Tests/imrie_rules.cpp.

namespace QRImrie
{
	constexpr float WarnAt        = 40.0f;
	constexpr float ComesAt       = 75.0f;
	constexpr float ForgottenAt   = 25.0f;   // below this he starts over
	constexpr float CooldownHours = 72.0f;   // between two of his own raids
	constexpr float NoticeHours   = 10.0f;   // from the last word to the guard setting out
	constexpr float SpentOnRaid   = 35.0f;   // what a raid of his takes off his anger
	constexpr float QuietHours    = 48.0f;   // nothing new for so long, then it cools
	constexpr float CoolPerHour   = 0.5f;
	constexpr float PerStudy      = 12.0f;   // the colony learned one Remnant matter
	constexpr float MarchShare    = 0.5f;    // of the usual march: no stops, no stealth
	constexpr int   GuardLeast    = 4;
	constexpr int   GuardMost     = 9;

	// What the colony can learn that he counts as his.
	inline constexpr const char* Studies[] = { "TN_REMNANT_STUDY_T1", "TN_REMNANT_INTERFACE_T2", "TN_SENTRY_T4" };

	struct Mood
	{
		float Anger  = 0.0f;
		float Since  = 0.0f;   // hours since his guard last set out
		float Quiet  = 0.0f;   // hours without a new reason
		float Before = 0.0f;   // the anger at the last look
		float Notice = 0.0f;   // hours since he said it for the last time
		int   Told   = 0;      // 0 nothing, 1 warned, 2 told that they come
	};

	enum class Beat { None, Warn, Last, Come, Forgotten };

	inline Beat Tick(Mood& M, float Hours, bool bCanCome)
	{
		if (M.Anger > M.Before + 0.01f) M.Quiet = 0.0f;
		else M.Quiet += Hours;
		if (M.Quiet > QuietHours)
		{
			const float Cool = M.Quiet - QuietHours < Hours ? M.Quiet - QuietHours : Hours;
			M.Anger = M.Anger > Cool * CoolPerHour ? M.Anger - Cool * CoolPerHour : 0.0f;
		}
		M.Before = M.Anger;
		if (M.Told == 2) M.Notice += Hours;

		if (M.Told > 0 && M.Anger < ForgottenAt) { M.Told = 0; M.Notice = 0.0f; return Beat::Forgotten; }
		// He only says his guard is getting ready when there is one.
		if (M.Told < 2 && M.Anger >= ComesAt && bCanCome) { M.Told = 2; M.Notice = 0.0f; return Beat::Last; }
		if (M.Told < 1 && M.Anger >= WarnAt) { M.Told = 1; return Beat::Warn; }
		// He thinks better of it when the colony kept quiet after the last word.
		if (M.Told == 2 && M.Anger < WarnAt) { M.Told = 1; M.Notice = 0.0f; }
		if (M.Told == 2 && M.Anger >= ComesAt && M.Since >= CooldownHours && M.Notice >= NoticeHours && bCanCome)
		{
			M.Anger -= SpentOnRaid;
			M.Before = M.Anger;
			M.Since = M.Notice = 0.0f;
			M.Told = 1;
			return Beat::Come;
		}
		return Beat::None;
	}

	// How many come. Threat = QRDifficulty::Threat.
	inline int Guard(float Anger, float Threat)
	{
		const float Over = Anger > ComesAt ? (Anger - ComesAt) / (100.0f - ComesAt) : 0.0f;
		const int Many = int((float(GuardLeast) + 4.0f * Over) * Threat + 0.5f);
		return Many < GuardLeast ? GuardLeast : Many > GuardMost ? GuardMost : Many;
	}
}
