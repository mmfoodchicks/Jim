// Stats/Stats.h (Core) has no stub. The engine headers below need TStatId and the one macro every tickable uses.
#pragma once
#include "CoreMinimal.h"
#ifndef UE_STUB_STATID
#define UE_STUB_STATID
struct TStatId { TStatId(); bool IsValidStat() const; };
#define RETURN_QUICK_DECLARE_CYCLE_STAT(StatId, GroupId) return TStatId();
#define QUICK_USE_CYCLE_STAT(StatId, GroupId) (TStatId())
#endif
