#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Components/ActorComponent.h"
#include "AI/Navigation/NavigationTypes.h"
class UNavigationSystemV1; enum class ENavigationInvokerPriority : uint8;
class UNavigationInvokerComponent : public UActorComponent
{
	UE_STUB_CLASS(UNavigationInvokerComponent, UActorComponent)
	UNavigationInvokerComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	float GetGenerationRadius() const; float GetRemovalRadius() const; void RegisterWithNavigationSystem(UNavigationSystemV1& NavSys); void SetGenerationRadii(const float GenerationRadius, const float RemovalRadius); virtual void Activate(bool bReset = false) override; virtual void Deactivate() override; virtual void PostInitProperties() override;
protected:
	UPROPERTY() float TileGenerationRadius; UPROPERTY() float TileRemovalRadius; UPROPERTY() FNavAgentSelector SupportedAgents; UPROPERTY() ENavigationInvokerPriority Priority;
};
