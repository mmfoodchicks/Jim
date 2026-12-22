#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "InputCoreTypes.h"
#include "UObject/Class.h"
enum class EInputActionValueType : uint8 { Boolean, Axis1D, Axis2D, Axis3D };
struct FInputActionValue
{
	UE_STUB_STRUCT(FInputActionValue)
	using Axis1D = float; using Axis2D = FVector2D; using Axis3D = FVector;
	FInputActionValue() = default; FInputActionValue(const FInputActionValue&) = default; FInputActionValue& operator=(const FInputActionValue&) = default;
	explicit FInputActionValue(bool bInValue); FInputActionValue(Axis1D InValue); FInputActionValue(Axis2D InValue); FInputActionValue(Axis3D InValue); FInputActionValue(EInputActionValueType InValueType, Axis3D InValue); explicit FInputActionValue(const FKey KeyDefault);
	void Reset(); FInputActionValue& operator+=(const FInputActionValue& Rhs); FInputActionValue& operator*=(float Scalar); friend FInputActionValue operator*(const FInputActionValue& Lhs, float Rhs); friend FInputActionValue operator+(FInputActionValue Lhs, const FInputActionValue& Rhs); float operator[](int32 Index) const;
	template<typename T> inline T Get() const { static_assert(sizeof(T) == 0, "Unsupported conversion for type"); }
	bool IsNonZero(float Tolerance = UE_KINDA_SMALL_NUMBER) const; FInputActionValue& ConvertToType(EInputActionValueType Type); FInputActionValue& ConvertToType(const FInputActionValue& Other); EInputActionValueType GetValueType() const; static EInputActionValueType GetValueTypeFromKey(FKey Key); float GetMagnitudeSq() const; float GetMagnitude() const; FString ToString() const;
protected:
	UPROPERTY() FVector Value; UPROPERTY() EInputActionValueType ValueType;
};
template<> bool FInputActionValue::Get<bool>() const; template<> FInputActionValue::Axis1D FInputActionValue::Get<FInputActionValue::Axis1D>() const; template<> FInputActionValue::Axis2D FInputActionValue::Get<FInputActionValue::Axis2D>() const; template<> FInputActionValue::Axis3D FInputActionValue::Get<FInputActionValue::Axis3D>() const;
