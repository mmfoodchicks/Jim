#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "StubStats.h"
class UWorld;
enum class ETickableTickType : uint8 { Conditional, Always, Never, NewObject };
class FTickableObjectBase { public: virtual ETickableTickType GetTickableTickType() const; virtual bool IsTickable() const; virtual bool IsAllowedToTick() const; virtual void Tick(float DeltaTime) = 0; virtual TStatId GetStatId() const = 0; protected: virtual ~FTickableObjectBase(); };
class FTickableGameObject : public FTickableObjectBase { public: FTickableGameObject(ETickableTickType StartingTickType = ETickableTickType::NewObject); FTickableGameObject(const FTickableGameObject&); FTickableGameObject(FTickableGameObject&&); FTickableGameObject& operator=(const FTickableGameObject&); FTickableGameObject& operator=(FTickableGameObject&&); virtual ~FTickableGameObject(); virtual bool IsTickableWhenPaused() const; virtual bool IsTickableInEditor() const; virtual UWorld* GetTickableGameObjectWorld() const; void SetTickableTickType(ETickableTickType NewTickType); static void TickObjects(UWorld* World, ELevelTick LevelTickType, bool bIsPaused, float DeltaSeconds); };
