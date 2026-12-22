#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
class AActor; class UFont;
struct FDebugTextInfo { UE_STUB_STRUCT(FDebugTextInfo) FDebugTextInfo(); UPROPERTY() TObjectPtr<class AActor> SrcActor; UPROPERTY() FVector SrcActorOffset; UPROPERTY() FVector SrcActorDesiredOffset; UPROPERTY() FString DebugText; UPROPERTY() float TimeRemaining; UPROPERTY() float Duration; UPROPERTY() FColor TextColor; UPROPERTY() uint32 bAbsoluteLocation:1; UPROPERTY() uint32 bKeepAttachedToActor:1; UPROPERTY() uint32 bDrawShadow:1; UPROPERTY() FVector OrigActorLocation; UPROPERTY() TObjectPtr<class UFont> Font; UPROPERTY() float FontScale; };
