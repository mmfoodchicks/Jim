#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "AI/Navigation/NavAreaBase.h"
#include "AI/Navigation/NavigationTypes.h"
class UNavArea : public UNavAreaBase
{
	UE_STUB_CLASS(UNavArea, UNavAreaBase)
	UNavArea(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() float DefaultCost; UPROPERTY() FColor DrawColor; UPROPERTY() FNavAgentSelector SupportedAgents;
	virtual void CopyFrom(TSubclassOf<UNavArea> AreaClass); uint16 GetAreaFlags() const; virtual float GetFixedAreaEnteringCost() const; bool HasFlags(uint16 InFlags) const; virtual void InitializeArea(); bool IsSupportingAgent(int32 AgentIndex) const; virtual void FinishDestroy() override; virtual void PostInitProperties() override; virtual void PostLoad() override; virtual void Serialize(FArchive& Ar) override;
	static FColor GetColor(UClass* AreaDefinitionClass);
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};
