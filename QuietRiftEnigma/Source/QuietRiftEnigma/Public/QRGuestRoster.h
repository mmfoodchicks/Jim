#pragma once

// Co-op guest bookkeeping, engine-free (Tools/Tests/guest_roster.cpp).
//
// The host's save keeps one record per guest. A record is applied to the
// guest's pawn exactly once per visit: on the first join after it was
// loaded or written, never again while they stay connected, and again
// after they leave and come back.
//
// Key = the platform's unique net id when there is one (Steam / EOS), else
// the player name. Without an online service every machine reports the
// same kind of throwaway id, so the name is what tells two guests apart:
// two guests using the same name share one record.
#include <set>
#include <string>

namespace QRGuestRoster
{
	// UniqueId: the net id's string form, empty when the id is invalid.
	// bStableId: false for the null online subsystem, whose ids change
	// between runs and would never match a saved record.
	inline std::string Key(const std::string& UniqueId, bool bStableId, const std::string& PlayerName)
	{
		if (bStableId && !UniqueId.empty()) return "id:" + UniqueId;
		if (!PlayerName.empty()) return "name:" + PlayerName;
		return std::string();   // nothing to key on: this guest is not saved
	}

	// Where guest number Index (0-based, join order) stands relative to
	// the anchor: a ring 2.5 m out, so nobody spawns inside the host.
	inline void RingOffsetCm(int Index, float& OutX, float& OutY)
	{
		static const float Dirs[8][2] = {
			{ 1.0f, 0.0f }, { 0.0f, 1.0f }, { -1.0f, 0.0f }, { 0.0f, -1.0f },
			{ 0.7071f, 0.7071f }, { -0.7071f, 0.7071f }, { -0.7071f, -0.7071f }, { 0.7071f, -0.7071f } };
		const int Slot = ((Index % 8) + 8) % 8;
		const float Radius = 250.0f + 150.0f * static_cast<float>((Index < 0 ? 0 : Index) / 8);
		OutX = Dirs[Slot][0] * Radius;
		OutY = Dirs[Slot][1] * Radius;
	}

	// Which connected guests already have their record (or a fresh start).
	class FApplied
	{
	public:
		// True the first time for a key: apply the record now.
		bool BeginVisit(const std::string& GuestKey)
		{
			if (GuestKey.empty()) return false;
			return Applied.insert(GuestKey).second;
		}
		bool IsVisiting(const std::string& GuestKey) const { return Applied.count(GuestKey) > 0; }
		// They left: the next join applies the record written at that moment.
		void EndVisit(const std::string& GuestKey) { Applied.erase(GuestKey); }
		// A load into a running game replaced every record.
		void Reset() { Applied.clear(); }

	private:
		std::set<std::string> Applied;
	};
}
