#pragma once
#include "CoreMinimal.h"
#include "Subsystems/Subsystem.h"
#include "Templates/Casts.h"
class APlayerController; class ULocalPlayer;
class ULocalPlayerSubsystem : public USubsystem
{
	UE_STUB_CLASS(ULocalPlayerSubsystem, USubsystem) ULocalPlayerSubsystem(); ULocalPlayerSubsystem(const FObjectInitializer& ObjectInitializer);
	template<typename LocalPlayerType = ULocalPlayer> LocalPlayerType* GetLocalPlayer() const; template<typename LocalPlayerType = ULocalPlayer> LocalPlayerType* GetLocalPlayerChecked() const; virtual void PlayerControllerChanged(APlayerController* NewPlayerController);
};
