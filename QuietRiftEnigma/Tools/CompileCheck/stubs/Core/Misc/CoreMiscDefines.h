#pragma once
#include "UEStub.h"
struct FPlatformUserId
{
	FPlatformUserId() = default; static FPlatformUserId CreateFromInternalId(int32 InInternalId); int32 GetInternalId() const; bool operator==(const FPlatformUserId& Other) const; bool IsValid() const;
	UE_DEPRECATED(5.0, "Implicit conversion to int32 is deprecated") constexpr operator int32() const { return InternalId; }
private:
	int32 InternalId = -1;
};
uint32 GetTypeHash(const FPlatformUserId& UserId); inline const FPlatformUserId PLATFORMUSERID_NONE;
struct FInputDeviceId
{
	FInputDeviceId() = default; static FInputDeviceId CreateFromInternalId(int32 InInternalId); int32 GetId() const; bool operator==(const FInputDeviceId& Other) const; bool operator>(const FInputDeviceId& Other) const; bool operator>=(const FInputDeviceId& Other) const; bool IsValid() const;
private:
	int32 InternalId = -1;
};
uint32 GetTypeHash(const FInputDeviceId& InputId); inline const FInputDeviceId INPUTDEVICEID_NONE;
