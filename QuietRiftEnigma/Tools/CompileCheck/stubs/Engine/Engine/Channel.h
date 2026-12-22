#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
class FInBunch; class FOutBunch; class UNetConnection; enum class EChannelCloseReason : uint8;
enum class EChannelCreateFlags : uint32 { None = (1 << 0), OpenedLocally = (1 << 1) };
class UChannel : public UObject
{
	UE_STUB_CLASS(UChannel, UObject) UChannel(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	uint32 bIsInDormancyHysteresis:1; uint32 bIsReplicationPaused:1; uint32 bOpenedForCheckpoint:1; uint32 bPausedUntilReliableACK:1; uint32 bPendingDormancy:1; uint32 bPooled:1; uint32 Broken; uint32 bTornOff:1; int32 ChIndex; FName ChName; uint32 Closing; TObjectPtr<UNetConnection> Connection; uint32 Dormant; FInBunch* InPartialBunch; FInBunch* InRec; int32 NumInRec; int32 NumOutRec; uint32 OpenAcked;
	uint32 OpenedLocally; uint32 OpenTemporary; FOutBunch* OutRec; uint32 SentClosingBunch;
public:
	virtual void AddedToChannelPool(); virtual void AppendMustBeMappedGuids(FOutBunch* Bunch); void AssertInSequenced(); virtual bool CanStopTicking() const; virtual int64 Close(EChannelCloseReason Reason); void ConditionalCleanUp(const bool bForDestroy, EChannelCloseReason CloseReason); virtual FString Describe(); virtual bool HasAcknowledgedAllReliableData() const;
	virtual void Init(UNetConnection* InConnection, int32 InChIndex, EChannelCreateFlags CreateFlags); int32 IsNetReady(bool Saturate); bool IsNetReady(); void PrintReliableBunchBuffer(); virtual bool ReadyForDormancy(bool suppressLogs = false); virtual void ReceivedAck(int32 AckPacketId); void ReceivedAcks(); bool ReceivedAcks(EChannelCloseReason& OutCloseReason); virtual void ReceivedBunch(FInBunch& Bunch);
	virtual void ReceivedNak(int32 NakPacketId); void ReceivedRawBunch(FInBunch& Bunch, bool& bOutSkipAck); bool ReceivedSequencedBunch(FInBunch& Bunch); virtual void ReInit(); virtual void SetClosingFlag(); virtual void StartBecomingDormant(); virtual void Tick(); virtual void BeginDestroy() override; virtual void Serialize(FArchive& Ar) override;
protected:
	virtual void BecomeDormant(); virtual bool CleanUp(const bool bForDestroy, EChannelCloseReason CloseReason); virtual bool IsReplicationPaused() const; virtual void SetReplicationPaused(bool InbIsReplicationPaused);
};
