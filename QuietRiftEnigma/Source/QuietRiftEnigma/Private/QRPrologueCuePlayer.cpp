#include "Prologue/QRPrologueCuePlayer.h"
#include "Prologue/QRPrologueSubsystem.h"
#include "Prologue/QRPrologueRules.h"
#include "QRPrologueData.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace QRCueLook
{
	static constexpr float UpkeepSeconds = 0.05f;
	static constexpr double PaGapSeconds = 0.4;
}

void UQRPrologueCuePlayer::Start(UWorld* InWorld)
{
	PlayWorld = InWorld;
	Cues = QRPrologueData::LoadTable(QRPrologue::DT_Cues);
	if (!Cues)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Prologue] DT_PrologueCues is not seeded: no cue will play. Run qr_seed_prologue_tables.run()."));
	}
	if (InWorld)
	{
		InWorld->GetTimerManager().SetTimer(UpkeepTimer, this, &UQRPrologueCuePlayer::Upkeep, QRCueLook::UpkeepSeconds, true);
	}
}

void UQRPrologueCuePlayer::Shutdown()
{
	if (UWorld* World = PlayWorld.Get()) World->GetTimerManager().ClearTimer(UpkeepTimer);
	StopAll(0.f);
	PlayWorld.Reset();
}

double UQRPrologueCuePlayer::Now() const
{
	// Audio time stops with the pause menu and ignores the cinematic's slow motion.
	const UWorld* World = PlayWorld.Get();
	return World ? World->GetAudioTimeSeconds() : 0.0;
}

bool UQRPrologueCuePlayer::IsVoiceBus(EQRCueBus Bus)
{
	return Bus == EQRCueBus::VO || Bus == EQRCueBus::PA || Bus == EQRCueBus::Intercom || Bus == EQRCueBus::PlayerVO;
}

const FQRPrologueCueRow* UQRPrologueCuePlayer::FindRow(FName CueId) const
{
	return Cues ? Cues->FindRow<FQRPrologueCueRow>(CueId, TEXT("PrologueCue"), false) : nullptr;
}

bool UQRPrologueCuePlayer::HasCue(FName CueId) const
{
	return FindRow(CueId) != nullptr;
}

USoundBase* UQRPrologueCuePlayer::PickSound(const FQRPrologueCueRow& Row) const
{
	TSoftObjectPtr<USoundBase> Take = Row.Sound;
	if (Row.Bus == EQRCueBus::PlayerVO)
	{
		// 0 = voice A, 1 = voice B, 2 = silent (the caption still shows).
		const int32 Voice = FQRPrologueSettings::GetInt(TEXT("PlayerVoice"), 0);
		if (Voice == 2) return nullptr;
		if (Voice == 1 && !Row.SoundB.IsNull()) Take = Row.SoundB;
	}
	if (Take.IsNull()) return nullptr;
	if (USoundBase* Loaded = Take.Get()) return Loaded;
	// Most lines have no recording yet. Asking the package first avoids a load error per line.
	if (!FPackageName::DoesPackageExist(Take.ToSoftObjectPath().GetLongPackageName())) return nullptr;
	return Take.LoadSynchronous();
}

float UQRPrologueCuePlayer::Play(FName CueId, AActor* Source)
{
	const FQRPrologueCueRow* Row = FindRow(CueId);
	if (!Row)
	{
		if (!WarnedCues.Contains(CueId))
		{
			WarnedCues.Add(CueId);
			UE_LOG(LogTemp, Warning, TEXT("[Prologue] unknown cue %s"), *CueId.ToString());
		}
		return 0.f;
	}
	if (Row->Bus == EQRCueBus::PA && !Row->bLoop && Now() < BusyUntil[static_cast<int32>(EQRCueBus::PA)])
	{
		PaQueue.Add({ CueId, Source });
		USoundBase* Sound = PickSound(*Row);
		return QRPrologueRules::CueSeconds(Sound ? Sound->GetDuration() : 0.f, Row->FallbackSeconds, Row->Subtitle.ToString().Len());
	}
	return StartNow(CueId, *Row, Source);
}

float UQRPrologueCuePlayer::StartNow(FName CueId, const FQRPrologueCueRow& Row, AActor* Source)
{
	UWorld* World = PlayWorld.Get();
	if (!World) return 0.f;

	USoundBase* Sound = PickSound(Row);
	const float Seconds = QRPrologueRules::CueSeconds(Sound ? Sound->GetDuration() : 0.f, Row.FallbackSeconds, Row.Subtitle.ToString().Len());
	const int32 BusIndex = static_cast<int32>(Row.Bus);
	const float Volume = QRPrologueRules::DbToLinear(Row.VolumeDb);

	if (Row.bLoop)
	{
		// Asking for a loop that is already running must not stack a second copy.
		for (const FQRLiveCue& Entry : Live)
		{
			if (Entry.CueId == CueId && Entry.Audio && Entry.Audio->IsPlaying()) return Seconds;
		}
	}

	if (Sound)
	{
		UAudioComponent* Audio = nullptr;
		if (Source && Row.bAttachToSource && Source->GetRootComponent())
		{
			Audio = UGameplayStatics::SpawnSoundAttached(Sound, Source->GetRootComponent(), NAME_None, FVector::ZeroVector,
				EAttachLocation::KeepRelativeOffset, false, Volume, 1.f, 0.f, nullptr, nullptr, false);
		}
		else if (Source)
		{
			Audio = UGameplayStatics::SpawnSoundAtLocation(World, Sound, Source->GetActorLocation(), FRotator::ZeroRotator,
				Volume, 1.f, 0.f, nullptr, nullptr, false);
		}
		else
		{
			Audio = UGameplayStatics::SpawnSound2D(World, Sound, Volume, 1.f, 0.f, nullptr, false, false);
		}
		if (Audio)
		{
			FQRLiveCue Entry;
			Entry.Audio = Audio;
			Entry.CueId = CueId;
			Entry.Bus = Row.Bus;
			Entry.BaseVolume = Volume;
			Entry.bLoop = Row.bLoop;
			Entry.bDucker = Row.bDuckOthers;
			if (!Entry.bDucker && !IsVoiceBus(Entry.Bus)) Audio->SetVolumeMultiplier(Volume * DuckLevel);
			ApplyLowPass(Audio, LowPassHz[BusIndex]);
			Live.Add(Entry);
		}
	}

	if (!Row.bLoop)
	{
		BusyUntil[BusIndex] = FMath::Max(BusyUntil[BusIndex], Now() + static_cast<double>(Seconds));
		if (Row.bDuckOthers) DuckUntil = FMath::Max(DuckUntil, Now() + static_cast<double>(Seconds));
	}

	if (!Row.Subtitle.IsEmpty())
	{
		if (UQRPrologueSubsystem* Hub = GetTypedOuter<UQRPrologueSubsystem>())
		{
			Hub->ShowSubtitle(Row.Speaker, Row.Subtitle, QRPrologueRules::SubtitleSeconds(Seconds));
		}
	}
	return Seconds;
}

void UQRPrologueCuePlayer::Upkeep()
{
	const double Time = Now();

	// Finished one-shots go; loops stay until their bus is stopped.
	for (int32 Index = Live.Num() - 1; Index >= 0; --Index)
	{
		UAudioComponent* Audio = Live[Index].Audio;
		if (!IsValid(Audio) || (!Audio->IsPlaying() && !Audio->bIsPaused))
		{
			if (IsValid(Audio)) Audio->DestroyComponent();
			Live.RemoveAtSwap(Index);
		}
	}

	// Ambience, music and effects sit under a ducking line.
	const float Floor = QRPrologueRules::DbToLinear(QRPrologueRules::DuckDb);
	const bool bDuck = Time < DuckUntil;
	const float Target = bDuck ? Floor : 1.f;
	if (!FMath::IsNearlyEqual(DuckLevel, Target, 0.001f))
	{
		const float FadeSeconds = bDuck ? QRPrologueRules::DuckFadeDown : QRPrologueRules::DuckFadeUp;
		const float Step = (1.f - Floor) * QRCueLook::UpkeepSeconds / FadeSeconds;
		DuckLevel = FMath::FInterpConstantTo(DuckLevel, Target, 1.f, Step);
		for (const FQRLiveCue& Entry : Live)
		{
			if (Entry.Audio && !Entry.bDucker && !IsVoiceBus(Entry.Bus))
			{
				Entry.Audio->SetVolumeMultiplier(Entry.BaseVolume * DuckLevel);
			}
		}
	}

	// The next announcement starts once the speaker is free.
	if (PaQueue.Num() > 0 && Time >= BusyUntil[static_cast<int32>(EQRCueBus::PA)] + QRCueLook::PaGapSeconds)
	{
		const FWaitingCue Next = PaQueue[0];
		PaQueue.RemoveAt(0);
		if (const FQRPrologueCueRow* Row = FindRow(Next.CueId)) StartNow(Next.CueId, *Row, Next.Source.Get());
	}
}

void UQRPrologueCuePlayer::StopBus(EQRCueBus Bus, float FadeSeconds)
{
	for (int32 Index = Live.Num() - 1; Index >= 0; --Index)
	{
		if (Live[Index].Bus != Bus) continue;
		// At the end of a world the components can be gone before this list is.
		if (UAudioComponent* Audio = Live[Index].Audio; IsValid(Audio))
		{
			Audio->bAutoDestroy = true;
			if (FadeSeconds > 0.f) Audio->FadeOut(FadeSeconds, 0.f); else Audio->Stop();
		}
		Live.RemoveAtSwap(Index);
	}
	BusyUntil[static_cast<int32>(Bus)] = 0.0;
	if (Bus == EQRCueBus::PA) PaQueue.Reset();
}

void UQRPrologueCuePlayer::StopCue(FName CueId, float FadeSeconds)
{
	for (int32 Index = Live.Num() - 1; Index >= 0; --Index)
	{
		if (Live[Index].CueId != CueId) continue;
		// At the end of a world the components can be gone before this list is.
		if (UAudioComponent* Audio = Live[Index].Audio; IsValid(Audio))
		{
			Audio->bAutoDestroy = true;
			if (FadeSeconds > 0.f) Audio->FadeOut(FadeSeconds, 0.f); else Audio->Stop();
		}
		Live.RemoveAtSwap(Index);
	}
}

void UQRPrologueCuePlayer::StopAll(float FadeSeconds)
{
	for (int32 Bus = 0; Bus < BusCount; ++Bus) StopBus(static_cast<EQRCueBus>(Bus), FadeSeconds);
	DuckUntil = 0.0;
}

void UQRPrologueCuePlayer::SetBusLowPass(EQRCueBus Bus, float CutoffHz)
{
	LowPassHz[static_cast<int32>(Bus)] = FMath::Max(CutoffHz, 0.f);
	for (const FQRLiveCue& Entry : Live)
	{
		if (Entry.Bus == Bus) ApplyLowPass(Entry.Audio, CutoffHz);
	}
}

void UQRPrologueCuePlayer::ApplyLowPass(UAudioComponent* Audio, float CutoffHz)
{
	if (!Audio) return;
	Audio->SetLowPassFilterEnabled(CutoffHz > 0.f);
	if (CutoffHz > 0.f) Audio->SetLowPassFilterFrequency(CutoffHz);
}

bool UQRPrologueCuePlayer::IsVoicePlaying() const
{
	if (PaQueue.Num() > 0) return true;
	const double Time = Now();
	for (int32 Bus = 0; Bus < BusCount; ++Bus)
	{
		if (IsVoiceBus(static_cast<EQRCueBus>(Bus)) && Time < BusyUntil[Bus]) return true;
	}
	return false;
}
