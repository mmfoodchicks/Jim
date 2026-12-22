#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Interface.h"
class USkeletalMesh;
class UInterface_PreviewMeshProvider : public UInterface { UE_STUB_CLASS(UInterface_PreviewMeshProvider, UInterface) UInterface_PreviewMeshProvider(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); };
class IInterface_PreviewMeshProvider { UE_STUB_INTERFACE(Interface_PreviewMeshProvider) virtual void SetPreviewMesh(USkeletalMesh* PreviewMesh, bool bMarkAsDirty = true) = 0; virtual USkeletalMesh* GetPreviewMesh(bool bFindIfNotSet = false) = 0; virtual USkeletalMesh* GetPreviewMesh() const = 0; };
