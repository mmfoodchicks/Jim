#pragma once
#include "CoreMinimal.h"
#include "Subsystems/Subsystem.h"
class UGameInstance;
class UGameInstanceSubsystem : public USubsystem { UE_STUB_CLASS(UGameInstanceSubsystem, USubsystem) UGameInstanceSubsystem(); UGameInstanceSubsystem(const FObjectInitializer& ObjectInitializer); UGameInstance* GetGameInstance() const; };
