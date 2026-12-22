#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
struct FWidgetStateBitfield
{
	UE_STUB_STRUCT(FWidgetStateBitfield)
	FWidgetStateBitfield(); FWidgetStateBitfield(const FName InStateName); FWidgetStateBitfield(const FName InStateName, const uint8 InValue);
	void ClearEnumState(const FWidgetStateBitfield& EnumStateBitfield); void ClearEnumState(FName EnumStateName); void ClearEnumState(uint8 EnumStateIndex); bool HasAllBinaryFlags(const FWidgetStateBitfield& InBitfield) const; bool HasAllEnumFlags(const FWidgetStateBitfield& InBitfield) const; bool HasAllFlags(const FWidgetStateBitfield& InBitfield) const;
	bool HasAnyBinaryFlags(const FWidgetStateBitfield& InBitfield) const; bool HasAnyEnumFlags(const FWidgetStateBitfield& InBitfield) const; bool HasAnyFlags(const FWidgetStateBitfield& InBitfield) const; bool HasBinaryStates() const; bool HasEmptyUsedEnumStates() const; bool HasEnumStates() const; FWidgetStateBitfield Intersect(const FWidgetStateBitfield& Rhs) const; void NegateBinaryStates(); void NegateEnumStates();
	void NegateStates(); void SetBinaryState(uint8 BinaryStateIndex, bool BinaryStateValue); void SetBinaryState(const FWidgetStateBitfield& BinaryStateBitfield, bool BinaryStateValue); void SetBinaryStateSlow(FName BinaryStateName, bool BinaryStateValue); void SetEnumState(const FWidgetStateBitfield& EnumStateBitfield); void SetEnumState(uint8 EnumStateIndex, uint8 EnumStateValue);
	void SetEnumStateSlow(FName EnumStateName, uint8 EnumStateValue); void SetState(const FWidgetStateBitfield& InBitfield); FWidgetStateBitfield Union(const FWidgetStateBitfield& Rhs) const; explicit operator bool() const; FWidgetStateBitfield operator~() const;
private:
	uint64 BinaryStates;
};
