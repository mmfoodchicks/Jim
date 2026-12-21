#pragma once
#include "UObject/UnrealType.h"
enum ELifetimeCondition { COND_None = 0, COND_InitialOnly, COND_OwnerOnly, COND_SkipOwner, COND_SimulatedOnly, COND_AutonomousOnly, COND_SimulatedOrPhysics, COND_InitialOrOwner, COND_Custom, COND_ReplayOrOwner, COND_ReplayOnly, COND_SimulatedOnlyNoReplay, COND_SimulatedOrPhysicsNoReplay, COND_SkipReplay, COND_Dynamic, COND_Never, COND_Max }; enum ELifetimeRepNotifyCondition { REPNOTIFY_OnChanged = 0, REPNOTIFY_Always = 1 };
class FLifetimeProperty { public: uint16 RepIndex; ELifetimeCondition Condition; ELifetimeRepNotifyCondition RepNotifyCondition; FLifetimeProperty(); FLifetimeProperty(int32 InRepIndex); };
