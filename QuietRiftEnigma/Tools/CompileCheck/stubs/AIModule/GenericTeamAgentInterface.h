#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Interface.h"
class AActor;
namespace ETeamAttitude { enum Type : int { Friendly, Neutral, Hostile }; }
struct FGenericTeamId
{
	UE_STUB_STRUCT(FGenericTeamId) typedef TFunction<ETeamAttitude::Type(FGenericTeamId, FGenericTeamId)> FAttitudeSolverFunction; static const FGenericTeamId NoTeam;
	FGenericTeamId(uint8 InTeamID = NoTeamId); operator uint8() const; uint8 GetId() const; static FGenericTeamId GetTeamIdentifier(const AActor* TeamMember); static ETeamAttitude::Type GetAttitude(const AActor* A, const AActor* B); static ETeamAttitude::Type GetAttitude(FGenericTeamId TeamA, FGenericTeamId TeamB); static void SetAttitudeSolver(const FAttitudeSolverFunction& Solver); static void ResetAttitudeSolver();
protected:
	enum EPredefinedId { NoTeamId = 255 }; UPROPERTY() uint8 TeamID;
};
class UGenericTeamAgentInterface : public UInterface { UE_STUB_CLASS(UGenericTeamAgentInterface, UInterface) UGenericTeamAgentInterface(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); };
class IGenericTeamAgentInterface
{
	UE_STUB_INTERFACE(GenericTeamAgentInterface)
	virtual void SetGenericTeamId(const FGenericTeamId& TeamID); virtual FGenericTeamId GetGenericTeamId() const; virtual ETeamAttitude::Type GetTeamAttitudeTowards(const AActor& Other) const;
};
