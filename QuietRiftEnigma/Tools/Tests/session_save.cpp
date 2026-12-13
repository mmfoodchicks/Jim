// Run from QuietRiftEnigma: c++ -std=c++17 Tools/Tests/session_save.cpp -o /tmp/qr_save && /tmp/qr_save
#include "../../Source/QuietRiftEnigma/Public/QRSessionSave.h"
#include <cassert>

int main()
{
	using Start = FQRSessionSave::EStart;
	FQRSessionSave Slot;
	assert(!Slot.CanSave(false));
	assert(!Slot.Begin(Start::NewGame, true));
	assert(!Slot.CanSave(true));
	assert(Slot.CanSave(false));
	assert(!Slot.BeginQuickLoad()); // old world still on disk
	Slot.OnWriteComplete(false);
	assert(!Slot.BeginQuickLoad());
	Slot.OnWriteComplete(true);
	assert(Slot.BeginQuickLoad());
	assert(!Slot.IsStartupRead() && !Slot.CanSave(false));
	assert(!Slot.BeginQuickLoad());
	Slot.FinishRead(true);
	assert(Slot.HasSnapshot() && !Slot.CanSave(false));
	Slot.AppliedToPlayer();
	assert(Slot.CanSave(false));

	FQRSessionSave Resume;
	assert(Resume.Begin(Start::Auto, true));
	assert(Resume.IsStartupRead() && !Resume.CanSave(false));
	Resume.FinishRead(true);
	assert(!Resume.CanSave(false)); // host not possessed
	Resume.AppliedToPlayer();
	assert(!Resume.CanSave(true));  // boot still running
	assert(Resume.CanSave(false));
	assert(Resume.BeginQuickLoad());
	Resume.FinishRead(false);
	assert(Resume.IsProtected() && !Resume.CanSave(false));

	FQRSessionSave Fresh;
	assert(!Fresh.Begin(Start::Auto, false));
	assert(Fresh.CanSave(false));

	for (int Exists = 0; Exists <= 1; ++Exists)
	{
		FQRSessionSave Failed;
		assert(Failed.Begin(Start::Continue, Exists != 0));
		Failed.FinishRead(false); // missing, corrupt, incompatible or timed out
		Failed.FinishRead(true);  // late callback
		Failed.AppliedToPlayer();
		Failed.OnWriteComplete(true);
		assert(Failed.IsProtected() && !Failed.HasSnapshot());
		assert(!Failed.CanSave(false) && !Failed.BeginQuickLoad());
	}
}
