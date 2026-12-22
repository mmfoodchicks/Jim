#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
class UActorComponent; class USceneComponent; class AActor;
enum class EComponentCreationMethod : uint8 { Native, SimpleConstructionScript, UserConstructionScript, Instance };
enum class ECacheApplyPhase { PostSimpleConstructionScript, PostUserConstructionScript, NonConstructionScript };
