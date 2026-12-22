#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Interface.h"
class AActor; class UGameplayTask; class UGameplayTasksComponent;
namespace FGameplayTasks { inline constexpr uint8 DefaultPriority = 127; inline constexpr uint8 ScriptedPriority = 192; }
class UGameplayTaskOwnerInterface : public UInterface { UE_STUB_CLASS(UGameplayTaskOwnerInterface, UInterface) UGameplayTaskOwnerInterface(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); };
class IGameplayTaskOwnerInterface
{
	UE_STUB_INTERFACE(GameplayTaskOwnerInterface)
	virtual UGameplayTasksComponent* GetGameplayTasksComponent(const UGameplayTask& Task) const; virtual AActor* GetGameplayTaskOwner(const UGameplayTask* Task) const; virtual AActor* GetGameplayTaskAvatar(const UGameplayTask* Task) const; virtual uint8 GetGameplayTaskDefaultPriority() const;
	virtual void OnGameplayTaskInitialized(UGameplayTask& Task); virtual void OnGameplayTaskActivated(UGameplayTask& Task); virtual void OnGameplayTaskDeactivated(UGameplayTask& Task);
};
