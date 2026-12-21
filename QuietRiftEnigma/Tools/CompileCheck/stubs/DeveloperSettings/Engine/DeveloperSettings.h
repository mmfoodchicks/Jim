#pragma once
#include "UObject/UnrealType.h"
class UDeveloperSettings : public UObject { UE_STUB_CLASS(UDeveloperSettings, UObject) UDeveloperSettings(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); virtual FName GetContainerName() const; virtual FName GetCategoryName() const; virtual FName GetSectionName() const; protected: FName CategoryName; FName SectionName; };
#if WITH_EDITOR
#endif
