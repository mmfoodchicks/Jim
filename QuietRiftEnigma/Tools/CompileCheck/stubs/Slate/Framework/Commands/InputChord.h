#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "InputCoreTypes.h"
#include "GenericPlatform/GenericApplication.h"
struct FInputChord
{
	enum ERelationshipType { None, Same, Masked, Masks };
	UE_STUB_STRUCT(FInputChord)
	FInputChord(); FInputChord(const FKey InKey); FInputChord(const FKey InKey, const bool bInShift, const bool bInCtrl, const bool bInAlt, const bool bInCmd); FInputChord(const FKey InKey, const EModifierKey::Type InModifierKeys); FInputChord(const EModifierKey::Type InModifierKeys, const FKey InKey); FInputChord(const FInputChord& Other); FInputChord(FInputChord&& Other);
	UPROPERTY() uint32 bAlt:1; UPROPERTY() uint32 bCmd:1; UPROPERTY() uint32 bCtrl:1; UPROPERTY() uint32 bShift:1; UPROPERTY() FKey Key;
	FText GetInputText(const bool bLongDisplayName = true) const; FText GetKeyText(const bool bLongDisplayName = true) const; FText GetModifierText(TOptional<FText> ModifierAppender = TOptional<FText>()) const; ERelationshipType GetRelationship(const FInputChord& OtherChord) const; bool HasAnyModifierKeys() const; bool IsValidChord() const; bool NeedsAlt() const; bool NeedsCommand() const; bool NeedsControl() const;
	bool NeedsShift() const; void Set(const FInputChord& InTemplate); bool operator!=(const FInputChord& Other) const; FInputChord& operator=(const FInputChord& Other); FInputChord& operator=(FInputChord&& Other); bool operator==(const FInputChord& Other) const;
};
