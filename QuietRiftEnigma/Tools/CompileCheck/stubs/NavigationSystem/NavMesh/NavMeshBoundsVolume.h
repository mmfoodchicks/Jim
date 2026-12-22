#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "GameFramework/Volume.h"
#include "AI/Navigation/NavigationTypes.h"
class ANavMeshBoundsVolume : public AVolume
{
	UE_STUB_CLASS(ANavMeshBoundsVolume, AVolume)
	ANavMeshBoundsVolume(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() FNavAgentSelector SupportedAgents;
	virtual void PostRegisterAllComponents() override; virtual void PostUnregisterAllComponents() override;
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override; virtual void PostEditUndo() override; static void OnPostEngineInit();
#endif
};
