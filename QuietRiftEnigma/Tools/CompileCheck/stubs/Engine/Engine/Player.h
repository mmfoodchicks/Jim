#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "StubExec.h"
class APlayerController;
class UPlayer : public UObject, public FExec
{
	UE_STUB_CLASS(UPlayer, UObject) UPlayer(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() TObjectPtr<class APlayerController> PlayerController; UPROPERTY() int32 CurrentNetSpeed; UPROPERTY() int32 ConfiguredInternetSpeed; UPROPERTY() int32 ConfiguredLanSpeed;
	FString ConsoleCommand(const FString& Cmd, bool bWriteToLog = true); APlayerController* GetPlayerController(const UWorld* const InWorld) const; virtual void ReceivedPlayerController(APlayerController* NewController); virtual void SwitchController(class APlayerController* PC);
};
