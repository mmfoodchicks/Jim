#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Interface.h"
class ULandscapeInfo; class ULandscapeSplinesComponent;
class ULandscapeSplineInterface : public UInterface { UE_STUB_CLASS(ULandscapeSplineInterface, UInterface) ULandscapeSplineInterface(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); };
class ILandscapeSplineInterface
{
	UE_STUB_INTERFACE(LandscapeSplineInterface)
public:
	virtual FGuid GetLandscapeGuid() const PURE_VIRTUAL(ILandscapeSplineInterface::GetLandscapeGuid, return FGuid();); virtual ULandscapeSplinesComponent* GetSplinesComponent() const PURE_VIRTUAL(ILandscapeSplineInterface::GetSplinesComponent, return nullptr;); virtual FTransform LandscapeActorToWorld() const PURE_VIRTUAL(ILandscapeSplineInterface::LandscapeActorToWorld, return FTransform::Identity;); virtual ULandscapeInfo* GetLandscapeInfo() const PURE_VIRTUAL(ILandscapeSplineInterface::GetLandscapeInfo, return nullptr;); virtual bool SupportsForeignSplineMesh() const PURE_VIRTUAL(ILandscapeSplineInterface::SupportsForeignSplineMesh, return false;);
};
