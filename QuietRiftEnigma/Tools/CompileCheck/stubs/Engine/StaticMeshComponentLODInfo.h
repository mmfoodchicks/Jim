#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
class UStaticMeshComponent; class FColorVertexBuffer;
struct FStaticMeshComponentLODInfo { UE_STUB_STRUCT(FStaticMeshComponentLODInfo) FStaticMeshComponentLODInfo(); FStaticMeshComponentLODInfo(UStaticMeshComponent* InOwningComponent); ~FStaticMeshComponentLODInfo(); FColorVertexBuffer* OverrideVertexColors; UStaticMeshComponent* OwningComponent; void CleanUp(); void ReleaseResources(); };
