#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
class UUserWidget; struct FGeometry;
class UUserWidgetExtension : public UObject
{
	UE_STUB_CLASS(UUserWidgetExtension, UObject)
	virtual void Construct(); virtual void Destruct(); virtual void Initialize(); virtual void PreConstruct(bool bIsDesignTime); virtual bool RequiresTick() const; virtual void Tick(const FGeometry& MyGeometry, float InDeltaTime); UUserWidgetExtension(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
#if WITH_EDITOR
	virtual void InitializeInEditor();
#endif
protected:
	UUserWidget* GetUserWidget() const;
};
