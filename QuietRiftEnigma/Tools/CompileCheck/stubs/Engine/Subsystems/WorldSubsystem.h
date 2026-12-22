#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "Subsystems/Subsystem.h"
#include "Tickable.h"
class UWorld;
class UWorldSubsystem : public USubsystem
{
	UE_STUB_CLASS(UWorldSubsystem, USubsystem) UWorldSubsystem(); UWorldSubsystem(const FObjectInitializer& ObjectInitializer);
	virtual UWorld* GetWorld() const override final; UWorld& GetWorldRef() const; virtual bool ShouldCreateSubsystem(UObject* Outer) const override; virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void PostInitialize(); virtual void PreDeinitialize(); virtual void OnWorldBeginPlay(UWorld& InWorld); virtual void OnWorldEndPlay(UWorld& InWorld); virtual void OnWorldComponentsUpdated(UWorld& World); virtual void UpdateStreamingState(); void EnsureHasCalledPostInitialize() const; void EnsureHasCalledBeginPlay() const;
protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const;
};
class UTickableWorldSubsystem : public UWorldSubsystem, public FTickableGameObject
{
	UE_STUB_CLASS(UTickableWorldSubsystem, UWorldSubsystem) UTickableWorldSubsystem(); UTickableWorldSubsystem(const FObjectInitializer& ObjectInitializer);
	virtual UWorld* GetTickableGameObjectWorld() const override; virtual ETickableTickType GetTickableTickType() const override; virtual bool IsAllowedToTick() const override final; virtual void Tick(float DeltaTime) override; virtual TStatId GetStatId() const override PURE_VIRTUAL(UTickableWorldSubsystem::GetStatId, return TStatId(););
	virtual void Initialize(FSubsystemCollectionBase& Collection) override; virtual void Deinitialize() override; virtual void BeginDestroy() override; bool IsInitialized() const;
private:
	bool bInitialized = false;
};
