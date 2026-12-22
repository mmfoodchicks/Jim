#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
class FInBunch; class UChannel; class UNetConnection; class UNetDriver; class UPendingNetGame; class UWorld;
namespace EAcceptConnection { enum Type { Reject, Accept, Ignore }; const TCHAR* ToString(EAcceptConnection::Type FailureType); }
class FNetworkNotify { public: virtual ~FNetworkNotify(); virtual EAcceptConnection::Type NotifyAcceptingConnection() = 0; virtual void NotifyAcceptedConnection(UNetConnection* Connection) = 0; virtual bool NotifyAcceptingChannel(UChannel* Channel) = 0; virtual void NotifyControlMessage(UNetConnection* Connection, uint8 MessageType, FInBunch& Bunch) = 0; };
