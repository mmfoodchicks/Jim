// VERA delivery and preference rules, outside Unreal.
//   g++ -std=c++17 -Wall -Wextra -Wshadow -I../../Source/QuietRiftEnigma/Public vera.cpp -o vera && ./vera
//
// Sim mirrors UQRVeraSubsystem (Deliver, Present, Pump, Silence, PollHealth,
// NotifyStudyCompleted, NotifyJournalOpened, Load/SavePreferences) with
// GConfig replaced by a string map using the same "Field.<slot>" keys and
// the clock passed in. Lines are event ids; the text table is checked by
// test_vera_lines.py.
#include "QRVeraLogic.h"

#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace
{
	int Failures = 0;
	void Check(bool bOk, const char* What)
	{
		std::printf("  %s %s\n", bOk ? "ok  " : "FAIL", What);
		if (!bOk) ++Failures;
	}

	using namespace QRVeraLogic;
	enum Event { Preview = 0, HealthCritical = 1, StudyComplete = 2, JournalOpen = 3 };
	const double Seconds[4] = {3.5, 4.0, 3.0, 2.5};   // stand-ins for ReadSeconds(text length)

	using Ini = std::map<std::string, std::string>;
	std::string Key(const char* Field, int Slot) { return std::string(Field)+"."+std::to_string(Slot); }

	struct Shown { int Event; bool bInterrupted; int Tone; bool bPreview; };

	struct Sim
	{
		int Slot = 0;
		Prefs P;
		Arbiter Lines;
		CriticalGate Gate;
		double LastGreeting = -1.;
		struct Payload { int Tone; bool bPreview; };
		std::map<int, Payload> Waiting;
		int ShowingEvent = -1;
		bool bShowingPreview = false;
		std::vector<Shown> Log;
		std::vector<std::pair<int, bool>> Ended;

		void Load(const Ini& File)
		{
			Prefs Read;
			auto Find = [&](const char* Field) { auto It = File.find(Key(Field,Slot)); return It==File.end() ? (const std::string*)nullptr : &It->second; };
			if (auto* S = Find("Tone")) Read.Tone = ToneFromName(S->c_str());
			if (auto* S = Find("Frequency")) Read.Frequency = FrequencyFromName(S->c_str());
			if (auto* S = Find("Subtitles")) Read.bSubtitles = *S=="True";
			if (auto* S = Find("AllowFlirtatious")) Read.bAllowFlirtatious = *S=="True";
			P = Sanitize(Read);
		}
		void Save(Ini& File) const
		{
			File[Key("Tone",Slot)] = ToneName(P.Tone);
			File[Key("Frequency",Slot)] = FrequencyName(P.Frequency);
			File[Key("Subtitles",Slot)] = P.bSubtitles ? "True" : "False";
			File[Key("AllowFlirtatious",Slot)] = P.bAllowFlirtatious ? "True" : "False";
		}
		bool SetTone(int Tone, Ini& File)
		{
			if (Tone<0 || Tone>=ToneCount || (Tone==Flirtatious && !P.bAllowFlirtatious)) return false;
			P.Tone = Tone;
			Save(File);
			return true;
		}
		void SetFlirt(bool bAllow, Ini& File)
		{
			P.bAllowFlirtatious = bAllow;
			if (!bAllow && P.Tone==Flirtatious) P.Tone = Professional;
			Save(File);
		}
		void SetFrequency(int Frequency, Ini& File)
		{
			P.Frequency = Frequency;
			Silence((unsigned char)Frequency);
			Save(File);
		}

		void EndShowing(bool bInterrupted)
		{
			if (ShowingEvent<0) return;
			Ended.push_back({ShowingEvent, bInterrupted});
			ShowingEvent = -1;
			bShowingPreview = false;
		}
		void Present(int EventId, Payload Pay, bool bInterrupted)
		{
			ShowingEvent = EventId;
			bShowingPreview = Pay.bPreview;
			Waiting.erase(Lines.Current.Key);
			Log.push_back({EventId, bInterrupted, Pay.Tone, Pay.bPreview});
		}
		void Silence(unsigned char Frequency)
		{
			if (Lines.Purge(Frequency)) EndShowing(true);
			for (auto It = Waiting.begin(); It!=Waiting.end();)
				It = Lines.Holds(It->first) ? std::next(It) : Waiting.erase(It);
		}
		void Pump(double Now)
		{
			const StepResult Step = Lines.Advance(Now);
			if (Step.bEnded) EndShowing(false);
			for (auto It = Waiting.begin(); It!=Waiting.end();)
				It = (It->first!=Step.Next.Key && !Lines.Holds(It->first)) ? Waiting.erase(It) : std::next(It);
			if (Step.bStarted)
			{
				auto Found = Waiting.find(Step.Next.Key);
				if (Found!=Waiting.end()) Present(Step.Next.Key, Found->second, false);
			}
		}
		void Deliver(int EventId, unsigned char Priority, int Tone, bool bPreview, double Now)
		{
			if (!Permits((unsigned char)P.Frequency, Priority)) return;
			Pump(Now);
			Item Entry;
			Entry.Key = EventId;
			Entry.Priority = Priority;
			Entry.Duration = Seconds[EventId];
			switch (Lines.Offer(Entry, Now))
			{
			case Started: Present(EventId, {Tone, bPreview}, false); break;
			case Interrupted: EndShowing(true); Present(EventId, {Tone, bPreview}, true); break;
			case Queued: Waiting[EventId] = {Tone, bPreview}; break;
			default: break;
			}
		}
		bool PreviewTone(int Tone, double Now)
		{
			if (Tone<0 || Tone>=ToneCount || (Tone==Flirtatious && !P.bAllowFlirtatious)) return false;
			Deliver(Preview, Requested, Tone, true, Now);
			return true;
		}
		void StudyCompleted(bool bFirstStudy, double Now)
		{
			if (bFirstStudy) Deliver(StudyComplete, Discovery, P.Tone, false, Now);
		}
		void JournalOpened(double Now)
		{
			const unsigned char Frequency = (unsigned char)P.Frequency;
			if (!Permits(Frequency, Ambient) || !GreetingDue(Now, LastGreeting, Frequency)) return;
			LastGreeting = Now;
			Deliver(JournalOpen, Ambient, P.Tone, false, Now);
		}
		void Health(float Fraction, bool bAlive, double Now)
		{
			if (!bAlive)
			{
				Gate.Step(0.f, false);
				Silence(Silent);
				return;
			}
			if (Gate.Step(Fraction, true)) Deliver(HealthCritical, Urgent, P.Tone, false, Now);
		}
		int Count(int EventId) const
		{
			int N = 0;
			for (const Shown& S : Log) N += S.Event==EventId;
			return N;
		}
	};
}

int main()
{
	std::printf("settings reload\n");
	{
		Ini File;
		Sim A;
		A.Load(File);
		Check(A.P.Tone==Professional && A.P.Frequency==Normal && A.P.bSubtitles && !A.P.bAllowFlirtatious,
			"fresh install: Professional, Normal, subtitles on, no opt-in");
		Check(!A.SetTone(Flirtatious, File), "Flirtatious refused without the opt-in");
		A.SetFlirt(true, File);
		Check(A.SetTone(Flirtatious, File), "Flirtatious allowed after the opt-in");
		A.P.bSubtitles = false;
		A.SetFrequency(Essential, File);
		Sim Reloaded;
		Reloaded.Load(File);
		Check(Reloaded.P.Tone==Flirtatious && Reloaded.P.Frequency==Essential && !Reloaded.P.bSubtitles && Reloaded.P.bAllowFlirtatious,
			"tone, frequency, subtitles and opt-in survive a reload");
		A.SetFlirt(false, File);
		Check(A.P.Tone==Professional, "turning the opt-in off returns the tone to Professional");
		Ini Hand = {{"Tone.0","Flirtatious"},{"AllowFlirtatious.0","False"}};
		Sim Edited;
		Edited.Load(Hand);
		Check(Edited.P.Tone==Professional, "a hand-edited Flirtatious without the opt-in loads as Professional");
		Ini Junk = {{"Tone.0","Grumpy"},{"Frequency.0","Loud"}};
		Sim Bad;
		Bad.Load(Junk);
		Check(Bad.P.Tone==Professional && Bad.P.Frequency==Normal, "unknown values fall back to defaults");
		Ini Case = {{"Tone.0","sArCaStIc"},{"Frequency.0","silent"}};
		Sim Mixed;
		Mixed.Load(Case);
		Check(Mixed.P.Tone==3 && Mixed.P.Frequency==Silent, "names match case-insensitively");
		for (int Tone = 0; Tone<ToneCount; ++Tone)
			if (ToneFromName(ToneName(Tone))!=Tone) Check(false, "tone names round-trip");
		Check(ToneFromName(L"Minimalist")==9, "wide-character names parse (TCHAR on Windows)");
	}

	std::printf("two local users\n");
	{
		Ini File;
		Sim One, Two;
		One.Slot = 0; Two.Slot = 1;
		One.Load(File); Two.Load(File);
		One.SetTone(6, File);                 // Military
		One.SetFrequency(Silent, File);
		Two.SetTone(8, File);                 // Unhinged
		Sim OneAgain, TwoAgain;
		OneAgain.Slot = 0; TwoAgain.Slot = 1;
		OneAgain.Load(File); TwoAgain.Load(File);
		Check(OneAgain.P.Tone==6 && OneAgain.P.Frequency==Silent, "player 1 keeps Military, Silent");
		Check(TwoAgain.P.Tone==8 && TwoAgain.P.Frequency==Normal, "player 2 keeps Unhinged, Normal");
		One.StudyCompleted(true, 0.);
		Two.StudyCompleted(true, 0.);
		Check(One.Count(StudyComplete)==0 && Two.Count(StudyComplete)==1, "silence for one player doesn't mute the other");
	}

	std::printf("repeated events\n");
	{
		Sim S;
		S.JournalOpened(0.);
		S.Pump(1.);
		S.JournalOpened(1.5);
		S.JournalOpened(5.);
		S.Pump(10.);
		S.JournalOpened(30.);
		Check(S.Count(JournalOpen)==1, "rapid journal opens greet once");
		S.JournalOpened(700.);
		Check(S.Count(JournalOpen)==2, "greets again after ten minutes");
		S.P.Frequency = Frequent;
		S.Pump(710.);
		S.JournalOpened(800.);
		Check(S.Count(JournalOpen)==3, "Frequent greets after 90 s");

		Sim H;
		H.Health(.5f, true, 0.);
		H.Health(.19f, true, .1);
		H.Health(.21f, true, .2);
		H.Health(.18f, true, .3);
		H.Health(.30f, true, .4);
		H.Health(.15f, true, .5);
		Check(H.Count(HealthCritical)==1, "hovering at the line warns once");
		H.Pump(20.);
		H.Health(.40f, true, 20.);
		H.Health(.10f, true, 21.);
		Check(H.Count(HealthCritical)==2, "re-arms after recovering past 35%");
		H.Health(0.f, false, 22.);
		Check(H.ShowingEvent<0 && H.Ended.back().second, "death cuts the warning");
		H.Health(1.f, true, 30.);
		H.Health(.1f, true, 31.);
		Check(H.Count(HealthCritical)==3, "warns again in the next life");

		Sim Study;
		Study.StudyCompleted(true, 0.);
		Study.Pump(10.);
		Study.StudyCompleted(false, 11.);
		Study.StudyCompleted(false, 30.);
		Check(Study.Count(StudyComplete)==1, "repeat studies of a known species stay quiet");
		Study.StudyCompleted(true, 40.);
		Study.StudyCompleted(true, 40.5);
		Check(Study.Count(StudyComplete)==2 && Study.Lines.Count==0, "a duplicate while one shows is dropped, not queued");
	}

	std::printf("silence\n");
	{
		Sim S;
		S.P.Frequency = Silent;
		S.Health(.1f, true, 0.);
		S.StudyCompleted(true, 0.);
		S.JournalOpened(0.);
		Check(S.Log.empty(), "Silent: no warning, discovery or greeting");
		Check(S.PreviewTone(3, 1.) && S.Count(Preview)==1, "Silent: a preview still plays");
		Check(S.LastGreeting<0., "a suppressed greeting isn't spent");

		Sim E;
		E.P.Frequency = Essential;
		E.StudyCompleted(true, 0.);
		E.JournalOpened(0.);
		E.Health(.1f, true, 0.);
		Check(E.Count(StudyComplete)==0 && E.Count(JournalOpen)==0 && E.Count(HealthCritical)==1, "Urgent only: just the warning");

		Ini File;
		Sim Q;
		Q.StudyCompleted(true, 0.);
		Q.SetFrequency(Silent, File);
		Check(Q.ShowingEvent<0 && Q.Ended.size()==1 && Q.Ended[0].second, "switching to Silent cuts the line mid-sentence");
		Sim W;
		W.Health(.1f, true, 0.);
		W.StudyCompleted(true, .5);
		W.SetFrequency(Essential, File);
		Check(W.ShowingEvent==HealthCritical && W.Lines.Count==0 && W.Waiting.empty(), "Urgent only keeps the warning and drops the waiting discovery");

		Sim Sub;
		Sub.P.bSubtitles = false;
		Sub.StudyCompleted(true, 0.);
		Check(Sub.Count(StudyComplete)==1, "subtitles off still delivers the event (flag hides the text)");
	}

	std::printf("urgent interruption\n");
	{
		Sim S;
		S.StudyCompleted(true, 0.);
		S.Health(.1f, true, 1.);
		Check(S.ShowingEvent==HealthCritical && S.Log.back().bInterrupted, "the warning cuts the discovery at once");
		Check(S.Ended.size()==1 && S.Ended[0].first==StudyComplete && S.Ended[0].second, "the cut line reports interrupted");
		S.Pump(10.);
		Check(S.Count(StudyComplete)==1, "a cut line isn't replayed");

		Sim Q;
		Q.Health(.1f, true, 0.);
		Q.StudyCompleted(true, 1.);
		Check(Q.ShowingEvent==HealthCritical && Q.Waiting.count(StudyComplete)==1, "a discovery waits behind the warning");
		Q.Pump(4.1);
		Check(Q.ShowingEvent==StudyComplete && Q.Count(StudyComplete)==1, "then plays when the warning ends");

		Sim X;
		X.Health(.1f, true, 0.);
		X.JournalOpened(1.);
		X.Pump(4.1);
		Check(X.Count(JournalOpen)==0 && X.Waiting.empty(), "a greeting that waited past 3 s is discarded");

		Sim P;
		P.JournalOpened(0.);
		P.PreviewTone(1, .5);
		Check(P.ShowingEvent==Preview && P.Log.back().bInterrupted, "a preview cuts the greeting");
		P.PreviewTone(4, .9);
		Check(P.ShowingEvent==Preview && P.Log.back().Tone==4 && P.Count(Preview)==2, "the newest preview replaces the last");
		P.Health(.1f, true, 1.);
		Check(P.ShowingEvent==HealthCritical, "a warning cuts a preview");
		P.PreviewTone(7, 1.2);
		P.PreviewTone(9, 1.3);
		Check(P.Lines.Count==1 && P.Waiting.size()==1 && P.Waiting[Preview].Tone==9, "previews behind a warning keep only the newest");
	}

	std::printf("preview leaves history alone\n");
	{
		Sim S;
		const CriticalGate Before = S.Gate;
		for (int Tone = 0; Tone<ToneCount; ++Tone) S.PreviewTone(Tone, double(Tone));
		Check(S.Count(Preview)==ToneCount-1, "nine tones preview; Flirtatious needs the opt-in");
		Check(S.LastGreeting<0. && S.Gate.bArmed==Before.bArmed, "no greeting or warning memory spent");
		S.Pump(100.);
		S.JournalOpened(100.);
		Check(S.Count(JournalOpen)==1, "the first real journal open still greets");
	}

	std::printf("old saves and new expeditions\n");
	{
		// VERA stores nothing in the save. A loaded save starts neutral: the
		// greeting and warning memory are per session, and the codex (saved
		// since v1) decides whether a study is a first.
		Sim Loaded;
		Loaded.Health(1.f, true, 0.);
		Check(Loaded.Log.empty(), "full health on load: nothing said");
		const bool bKnownInOldSave = true;
		Loaded.StudyCompleted(!bKnownInOldSave, 1.);
		Check(Loaded.Count(StudyComplete)==0, "a species Known in the old save doesn't re-announce");
		Loaded.JournalOpened(2.);
		Check(Loaded.Count(JournalOpen)==1, "first journal open of the session greets once");
		Sim LowOnLoad;
		LowOnLoad.Health(.12f, true, 0.);
		Check(LowOnLoad.Count(HealthCritical)==1, "loading at critical health warns once");
	}

	std::printf("timing\n");
	{
		Check(ReadSeconds(0)==2. && ReadSeconds(1000)==7., "subtitle time clamps to 2-7 s");
		Check(ReadSeconds(40)>ReadSeconds(10), "longer lines stay up longer");
	}

	std::printf(Failures ? "\n%d FAILED\n" : "\nall passed\n", Failures);
	return Failures ? 1 : 0;
}
