#pragma once

// One QuickSave slot per session. No engine dependencies so the same state
// transitions can be tested without loading a world or touching a save file.
class FQRSessionSave
{
public:
	enum class EStart { Auto, NewGame, Continue };

	// A confirmed New Game skips the old slot, leaving it on disk until
	// the first real save. Continue must try the read even if the slot
	// disappeared between clicking Continue and opening the level.
	bool Begin(EStart Start, bool bSlotExists)
	{
		if (Start == EStart::NewGame)
		{
			State = EState::NewWorld;
			return false;
		}
		const bool bResume = Start == EStart::Continue || bSlotExists;
		State = bResume ? EState::ReadingStartup : EState::Ready;
		return bResume;
	}

	bool BeginQuickLoad()
	{
		if (State != EState::Ready) return false;
		State = EState::ReadingQuickLoad;
		return true;
	}

	bool IsStartupRead() const { return State == EState::ReadingStartup; }
	bool IsReading() const { return IsStartupRead() || State == EState::ReadingQuickLoad; }
	bool HasSnapshot() const { return State == EState::AwaitingPlayer; }
	bool IsProtected() const { return State == EState::Protected; }

	// A timeout is final. A callback arriving after it cannot unlock
	// writes or apply the old character to a different world.
	void FinishRead(bool bUsable)
	{
		if (!IsReading()) return;
		State = bUsable ? EState::AwaitingPlayer : EState::Protected;
	}

	void AppliedToPlayer()
	{
		if (HasSnapshot()) State = EState::Ready;
	}

	bool CanSave(bool bBuilding) const
	{
		return !bBuilding && (State == EState::Ready || State == EState::NewWorld);
	}

	void OnWriteComplete(bool bSuccess)
	{
		if (bSuccess && State == EState::NewWorld) State = EState::Ready;
	}

private:
	enum class EState { Starting, NewWorld, ReadingStartup, ReadingQuickLoad, AwaitingPlayer, Ready, Protected };
	EState State = EState::Starting;
};
