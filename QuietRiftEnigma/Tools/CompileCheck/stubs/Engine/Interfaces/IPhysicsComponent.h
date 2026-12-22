#pragma once
#include "CoreMinimal.h"
namespace Chaos { struct FPhysicsObject; class FGeometryParticle_Stub; using FPhysicsObjectId = int32; }
class IPhysicsComponent { public: virtual ~IPhysicsComponent(); virtual Chaos::FPhysicsObject* GetPhysicsObjectById(Chaos::FPhysicsObjectId Id) const = 0; virtual Chaos::FPhysicsObject* GetPhysicsObjectByName(const FName& Name) const = 0; virtual TArray<Chaos::FPhysicsObject*> GetAllPhysicsObjects() const = 0; };
