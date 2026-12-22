#pragma once
#include "CoreMinimal.h"
#include "Engine/HitResult.h"
#include "Engine/NetSerialization.h"
#include "Templates/SubclassOf.h"
class AActor; class UDamageType;
struct FDamageEvent
{
	UE_STUB_STRUCT(FDamageEvent)
	FDamageEvent(); FDamageEvent(FDamageEvent const& InDamageEvent); explicit FDamageEvent(TSubclassOf<class UDamageType> InDamageTypeClass); virtual ~FDamageEvent(); FDamageEvent& operator=(const FDamageEvent&);
	UPROPERTY() TSubclassOf<class UDamageType> DamageTypeClass; static const int32 ClassID = 0;
	virtual int32 GetTypeID() const; virtual bool IsOfType(int32 InID) const; virtual void GetBestHitInfo(AActor const* HitActor, AActor const* HitInstigator, struct FHitResult& OutHitInfo, FVector& OutImpulseDir) const;
};
struct FPointDamageEvent : public FDamageEvent
{
	UE_STUB_STRUCT(FPointDamageEvent) UPROPERTY() float Damage; UPROPERTY() FVector_NetQuantizeNormal ShotDirection; UPROPERTY() struct FHitResult HitInfo; static const int32 ClassID = 1;
	FPointDamageEvent(); FPointDamageEvent(float InDamage, const struct FHitResult& InHitInfo, FVector const& InShotDirection, TSubclassOf<class UDamageType> InDamageTypeClass); virtual int32 GetTypeID() const override; virtual bool IsOfType(int32 InID) const override; virtual void GetBestHitInfo(AActor const* HitActor, AActor const* HitInstigator, struct FHitResult& OutHitInfo, FVector& OutImpulseDir) const override;
};
struct FRadialDamageParams
{
	UE_STUB_STRUCT(FRadialDamageParams) UPROPERTY() float BaseDamage; UPROPERTY() float MinimumDamage; UPROPERTY() float InnerRadius; UPROPERTY() float OuterRadius; UPROPERTY() float DamageFalloff;
	FRadialDamageParams(); FRadialDamageParams(float InBaseDamage, float InInnerRadius, float InOuterRadius, float InDamageFalloff); FRadialDamageParams(float InBaseDamage, float InMinimumDamage, float InInnerRadius, float InOuterRadius, float InDamageFalloff); FRadialDamageParams(float InBaseDamage, float InRadius); float GetDamageScale(float DistanceFromEpicenter) const; float GetMaxRadius() const;
};
struct FRadialDamageEvent : public FDamageEvent
{
	UE_STUB_STRUCT(FRadialDamageEvent) UPROPERTY() FRadialDamageParams Params; UPROPERTY() FVector Origin; UPROPERTY() TArray<struct FHitResult> ComponentHits; static const int32 ClassID = 2;
	FRadialDamageEvent(); virtual int32 GetTypeID() const override; virtual bool IsOfType(int32 InID) const override; virtual void GetBestHitInfo(AActor const* HitActor, AActor const* HitInstigator, struct FHitResult& OutHitInfo, FVector& OutImpulseDir) const override;
};
