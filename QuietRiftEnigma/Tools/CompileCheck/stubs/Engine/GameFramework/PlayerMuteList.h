#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Online/CoreOnline.h"
#include "GameFramework/OnlineReplStructs.h"
class APlayerController;
enum class EVoiceBlockReasons : uint8 { None = 0, Muted = 1 << 0, Gameplay = 1 << 1, Blocked = 1 << 2, BlockedBy = 1 << 3 };
struct FPlayerMuteList { UE_STUB_STRUCT(FPlayerMuteList) FPlayerMuteList(); UPROPERTY() bool bHasVoiceHandshakeCompleted; UPROPERTY() int32 VoiceChannelIdx; void ServerMutePlayer(APlayerController* OwningPC, const FUniqueNetIdRepl& MuteId); void ServerUnmutePlayer(APlayerController* OwningPC, const FUniqueNetIdRepl& UnmuteId); void ServerBlockPlayer(APlayerController* OwningPC, const FUniqueNetIdRepl& BlockId); void ServerUnblockPlayer(APlayerController* OwningPC, const FUniqueNetIdRepl& UnblockId); void GameplayMutePlayer(APlayerController* OwningPC, const FUniqueNetIdRepl& MuteId); void GameplayUnmutePlayer(APlayerController* OwningPC, const FUniqueNetIdRepl& UnmuteId); void GameplayUnmuteAllPlayers(APlayerController* OwningPC); bool IsPlayerMuted(const FUniqueNetId& PlayerId); };
