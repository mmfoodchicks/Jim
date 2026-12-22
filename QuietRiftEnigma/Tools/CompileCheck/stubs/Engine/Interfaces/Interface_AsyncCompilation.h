#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Interface.h"
class UInterface_AsyncCompilation : public UInterface { UE_STUB_CLASS(UInterface_AsyncCompilation, UInterface) UInterface_AsyncCompilation(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); };
class IInterface_AsyncCompilation
{
	UE_STUB_INTERFACE(Interface_AsyncCompilation)
#if WITH_EDITOR
	virtual bool IsCompiling() const;
#endif
};
