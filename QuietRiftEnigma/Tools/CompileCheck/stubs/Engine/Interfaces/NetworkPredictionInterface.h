#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Interface.h"
class FReferenceCollector;
class FNetworkPredictionData_Client { public: FNetworkPredictionData_Client(); virtual ~FNetworkPredictionData_Client(); virtual void AddStructReferencedObjects(FReferenceCollector& Collector) const; };
class FNetworkPredictionData_Server { public: FNetworkPredictionData_Server(); virtual ~FNetworkPredictionData_Server(); virtual void ResetForcedUpdateState(); virtual void AddStructReferencedObjects(FReferenceCollector& Collector) const; float ServerTimeStamp; float ServerTimeBeginningForcedUpdates; float ServerTimeLastForcedUpdate; uint8 bTriggeringForcedUpdates:1; uint8 bForcedUpdateDurationExceeded:1; uint8 bLastRequestNeedsForcedUpdates:1; };
class UNetworkPredictionInterface : public UInterface { UE_STUB_CLASS(UNetworkPredictionInterface, UInterface) UNetworkPredictionInterface(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); };
class INetworkPredictionInterface
{
	UE_STUB_INTERFACE(NetworkPredictionInterface)
	virtual void SendClientAdjustment(); virtual bool ForcePositionUpdate(float DeltaTime); virtual void SmoothCorrection(const FVector& OldLocation, const FQuat& OldRotation, const FVector& NewLocation, const FQuat& NewRotation); virtual class FNetworkPredictionData_Client* GetPredictionData_Client() const; virtual class FNetworkPredictionData_Server* GetPredictionData_Server() const; virtual bool HasPredictionData_Client() const; virtual bool HasPredictionData_Server() const; virtual void ResetPredictionData_Client(); virtual void ResetPredictionData_Server();
};
