#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
enum ECollisionTraceFlag : int { CTF_UseDefault, CTF_UseSimpleAndComplex, CTF_UseSimpleAsComplex, CTF_UseComplexAsSimple, CTF_MAX };
enum EPhysicsType : int { PhysType_Default, PhysType_Kinematic, PhysType_Simulated };
namespace EBodyCollisionResponse { enum Type : int { BodyCollision_Enabled, BodyCollision_Disabled }; }
