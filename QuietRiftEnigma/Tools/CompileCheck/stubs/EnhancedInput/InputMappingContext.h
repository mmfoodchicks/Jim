#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Engine/DataAsset.h"
#include "EnhancedActionKeyMapping.h"
#include "GameplayTagContainer.h"
#include "InputCoreTypes.h"
class UInputAction; class FDataValidationContext; enum class EDataValidationResult : uint8;
enum class EMappingContextRegistrationTrackingMode : uint8 { Untracked, CountRegistrations };
enum class EMappingContextInputModeFilterOptions : uint8 { UseProjectDefaultQuery, UseCustomQuery, DoNotFilter };
class UInputMappingContext : public UDataAsset
{
	UE_STUB_CLASS(UInputMappingContext, UDataAsset)
	UInputMappingContext(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() FText ContextDescription;
	void ForEachKeyMapping(TFunctionRef<void(const FEnhancedActionKeyMapping&)>&& Func) const; FGameplayTagQuery GetInputModeQuery() const; FEnhancedActionKeyMapping& GetMapping(TArray<FEnhancedActionKeyMapping>::SizeType Index); const TArray<FEnhancedActionKeyMapping>& GetMappings() const; const TArray<FEnhancedActionKeyMapping>& GetMappingsForProfile(const FString& ProfileId) const;
	TArray<FString> GetProfilesWithOverridenMappings() const; EMappingContextRegistrationTrackingMode GetRegistrationTrackingMode() const; bool HasMappingForInputAction(const UInputAction* Action) const; bool HasMappingsForProfile(const FString& ProfileId) const; UFUNCTION() FEnhancedActionKeyMapping& MapKey(const UInputAction* Action, FKey ToKey); virtual void PostLoad() override;
	virtual void Serialize(FArchive& Ar) override; bool ShouldFilterMappingByInputMode() const; UFUNCTION() void UnmapAll(); UFUNCTION() void UnmapAllKeysFromAction(const UInputAction* Action); UFUNCTION() void UnmapKey(const UInputAction* Action, FKey Key); static bool ShouldShowInputModeQuery();
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
protected:
	UPROPERTY() TArray<FEnhancedActionKeyMapping> Mappings;
};
