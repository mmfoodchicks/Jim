#pragma once

// VERA delivery rules, free of Unreal so Tools/Tests/vera.cpp can run them.
// UQRVeraSubsystem wraps these. All times are seconds on one clock (the
// subsystem passes platform real time, so pausing doesn't freeze a subtitle).
namespace QRVeraLogic
{
	// Same order as EQRVeraTone.
	constexpr int ToneCount = 10;
	constexpr unsigned char Professional = 0;
	constexpr unsigned char Flirtatious = 5;
	inline const char* ToneName(int Tone)
	{
		static const char* const Names[ToneCount] = {
			"Professional","Endearing","Sassy","Sarcastic","Motherly",
			"Flirtatious","Military","Enthusiastic","Unhinged","Minimalist"};
		return Tone>=0 && Tone<ToneCount ? Names[Tone] : "";
	}

	// Same order as EQRVeraFrequency. Silent: only what the player asks for
	// (previews). Essential: plus urgent warnings. Normal: plus discoveries
	// and the journal greeting. Frequent: greets more often.
	enum : unsigned char { Silent = 0, Essential = 1, Normal = 2, Frequent = 3, FrequencyCount = 4 };
	inline const char* FrequencyName(int Frequency)
	{
		static const char* const Names[FrequencyCount] = {"Silent","Essential","Normal","Frequent"};
		return Frequency>=0 && Frequency<FrequencyCount ? Names[Frequency] : "";
	}

	// Same order as EQRVeraPriority, lowest first (Design Bible: imminent
	// danger, requested responses, discoveries, then ambient remarks).
	enum : unsigned char { Ambient = 0, Discovery = 1, Requested = 2, Urgent = 3 };

	// Case-insensitive match against a name table. -1 when unknown.
	template<class CharT>
	int MatchName(const CharT* Text, const char* (*NameOf)(int), int Count)
	{
		if (!Text) return -1;
		for (int Index = 0; Index<Count; ++Index)
		{
			const char* Name = NameOf(Index);
			int At = 0;
			for (;; ++At)
			{
				int A = int(Text[At]), B = int((unsigned char)Name[At]);
				if (A>='A' && A<='Z') A += 'a'-'A';
				if (B>='A' && B<='Z') B += 'a'-'A';
				if (A!=B) break;
				if (A==0) return Index;
			}
		}
		return -1;
	}
	template<class CharT> int ToneFromName(const CharT* Text) { return MatchName(Text,&ToneName,ToneCount); }
	template<class CharT> int FrequencyFromName(const CharT* Text) { return MatchName(Text,&FrequencyName,FrequencyCount); }

	// One local player's choices, as read back from the settings file.
	struct Prefs
	{
		int Tone = Professional;
		int Frequency = Normal;
		bool bSubtitles = true;
		bool bAllowFlirtatious = false;
	};
	// Unknown values fall back to the defaults. Flirtatious stays opt-in:
	// without the opt-in it reads back as Professional.
	inline Prefs Sanitize(Prefs In)
	{
		if (In.Tone<0 || In.Tone>=ToneCount) In.Tone = Professional;
		if (In.Tone==Flirtatious && !In.bAllowFlirtatious) In.Tone = Professional;
		if (In.Frequency<0 || In.Frequency>=FrequencyCount) In.Frequency = Normal;
		return In;
	}

	inline bool Permits(unsigned char Frequency, unsigned char Priority)
	{
		if (Priority==Requested) return true;
		if (Frequency==Silent) return false;
		if (Priority==Urgent) return true;
		return Frequency>=Normal;
	}

	// Fires once per crossing into critical health; re-arms only after a real
	// recovery, so hovering at the line doesn't repeat the warning. Death
	// disarms it until the next recovery (a revive refills health).
	constexpr float CriticalAt = .2f;   // matches the vitals HUD "Critical health" (QRFieldGeometry::Low)
	constexpr float RearmAt = .35f;
	struct CriticalGate
	{
		bool bArmed = true;
		bool Step(float Fraction, bool bAlive)
		{
			if (!bAlive) { bArmed = false; return false; }
			if (Fraction>=RearmAt) { bArmed = true; return false; }
			if (bArmed && Fraction<=CriticalAt) { bArmed = false; return true; }
			return false;
		}
	};

	// Journal greeting: the first open of an expedition, then at most once per gap.
	inline double GreetingGap(unsigned char Frequency) { return Frequency>=Frequent ? 90. : 600.; }
	inline bool GreetingDue(double Now, double LastGreeting, unsigned char Frequency)
	{
		return LastGreeting<0. || Now-LastGreeting>=GreetingGap(Frequency);
	}

	// Subtitle time from the localized text length.
	inline double ReadSeconds(int Characters)
	{
		const double Seconds = 1.5+.06*(Characters<0 ? 0 : Characters);
		return Seconds<2. ? 2. : (Seconds>7. ? 7. : Seconds);
	}
	// How long a line may wait behind another before it's stale.
	inline double QueueLife(unsigned char Priority)
	{
		switch (Priority)
		{
		case Urgent: return 8.;
		case Requested: return 4.;
		case Discovery: return 10.;
		default: return 3.;
		}
	}

	struct Item
	{
		int Key = -1;               // one per event: the same event never waits twice
		unsigned char Priority = Ambient;
		double Duration = 0.;
		double ExpireAt = 0.;
	};
	enum OfferResult : unsigned char { Dropped, Started, Interrupted, Queued };
	struct StepResult
	{
		bool bEnded = false;        // the showing line ran its time
		bool bStarted = false;      // a waiting line began (Next)
		Item Next;
	};

	// One line shows at a time. A higher priority cuts the current line off at
	// once (it isn't resumed). A newer preview replaces an older one. Anything
	// else waits, briefly, and the best waiting line goes next.
	struct Arbiter
	{
		static constexpr int Cap = 4;
		Item Current;
		bool bShowing = false;
		double EndAt = 0.;
		Item Queue[Cap];
		int Count = 0;

		bool Holds(int Key) const
		{
			if (bShowing && Current.Key==Key) return true;
			for (int Index = 0; Index<Count; ++Index)
				if (Queue[Index].Key==Key) return true;
			return false;
		}

		OfferResult Offer(const Item& In, double Now)
		{
			if (In.Priority==Requested)
			{
				for (int Index = Count-1; Index>=0; --Index)
					if (Queue[Index].Priority==Requested) RemoveAt(Index);
			}
			else if (Holds(In.Key)) return Dropped;
			if (!bShowing)
			{
				Start(In,Now);
				return Started;
			}
			if (In.Priority>Current.Priority || (In.Priority==Requested && Current.Priority==Requested))
			{
				Start(In,Now);
				return Interrupted;
			}
			Item Waiting = In;
			Waiting.ExpireAt = Now+QueueLife(In.Priority);
			if (Count<Cap)
			{
				Queue[Count++] = Waiting;
				return Queued;
			}
			int Weakest = 0;
			for (int Index = 1; Index<Count; ++Index)
				if (Queue[Index].Priority<Queue[Weakest].Priority) Weakest = Index;
			if (Queue[Weakest].Priority>=In.Priority) return Dropped;
			RemoveAt(Weakest);
			Queue[Count++] = Waiting;
			return Queued;
		}

		StepResult Advance(double Now)
		{
			StepResult Result;
			if (bShowing && Now>=EndAt)
			{
				bShowing = false;
				Result.bEnded = true;
			}
			if (bShowing) return Result;
			for (int Index = Count-1; Index>=0; --Index)
				if (Queue[Index].ExpireAt<=Now) RemoveAt(Index);
			int Best = -1;
			for (int Index = 0; Index<Count; ++Index)
				if (Best<0 || Queue[Index].Priority>Queue[Best].Priority) Best = Index;
			if (Best>=0)
			{
				Result.Next = Queue[Best];
				RemoveAt(Best);
				Start(Result.Next,Now);
				Result.bStarted = true;
			}
			return Result;
		}

		// After a frequency change: drop what the new setting no longer allows.
		// Returns true when the showing line was cut.
		bool Purge(unsigned char Frequency)
		{
			for (int Index = Count-1; Index>=0; --Index)
				if (!Permits(Frequency,Queue[Index].Priority)) RemoveAt(Index);
			if (bShowing && !Permits(Frequency,Current.Priority))
			{
				bShowing = false;
				return true;
			}
			return false;
		}

		void Clear()
		{
			bShowing = false;
			Count = 0;
		}

	private:
		void Start(const Item& In, double Now)
		{
			Current = In;
			bShowing = true;
			EndAt = Now+In.Duration;
		}
		void RemoveAt(int At)
		{
			for (int Index = At; Index+1<Count; ++Index) Queue[Index] = Queue[Index+1];
			--Count;
		}
	};
}
