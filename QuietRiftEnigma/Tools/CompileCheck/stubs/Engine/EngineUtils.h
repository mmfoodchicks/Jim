#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/UObjectIterator.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/Level.h"
#include "Engine/World.h"
enum class EActorIteratorFlags { AllActors = 0x00000000, SkipPendingKill = 0x00000001, OnlySelectedActors = 0x00000002, OnlyActiveLevels = 0x00000004 }; ENUM_CLASS_FLAGS(EActorIteratorFlags);
enum class EActorIteratorType { End };
class FActorIteratorState { public: const UWorld* CurrentWorld; TArray<AActor*> ActorArray; int32 Index; bool ReachedEnd; int32 ConsideredCount; AActor* CurrentActor; TArray<AActor*> SpawnedActorArray; UClass* DesiredClass; FDelegateHandle ActorSpawnedDelegateHandle; FActorIteratorState(const UWorld* InWorld, const TSubclassOf<AActor> InClass); ~FActorIteratorState(); AActor* GetActorChecked() const; };
template<typename Derived> class TActorIteratorBase
{
public:
	void operator++(); AActor* operator*() const; AActor* operator->() const; explicit operator bool() const; void ClearCurrent(); int32 GetProgressNumerator() const;
	friend bool operator==(const TActorIteratorBase& Lhs, const TActorIteratorBase& Rhs) { return true; } friend bool operator!=(const TActorIteratorBase& Lhs, const TActorIteratorBase& Rhs) { return false; }
protected:
	explicit TActorIteratorBase(EActorIteratorType); TActorIteratorBase(const UWorld* InWorld, TSubclassOf<AActor> InClass, const EActorIteratorFlags InFlags); bool IsActorSuitable(const AActor* Actor) const; bool CanIterateLevel(const ULevel* Level) const; EActorIteratorFlags Flags; TOptional<FActorIteratorState> State;
};
class FActorIterator : public TActorIteratorBase<FActorIterator>
{
	friend class TActorIteratorBase<FActorIterator>; typedef TActorIteratorBase<FActorIterator> Super;
public:
	explicit FActorIterator(EActorIteratorType); explicit FActorIterator(const UWorld* InWorld, const EActorIteratorFlags InFlags = EActorIteratorFlags::OnlyActiveLevels | EActorIteratorFlags::SkipPendingKill); FActorIterator(const UWorld* InWorld, const TSubclassOf<AActor> InClass, const EActorIteratorFlags InFlags = EActorIteratorFlags::OnlyActiveLevels | EActorIteratorFlags::SkipPendingKill);
};
template<typename ActorType> class TActorIterator : public TActorIteratorBase<TActorIterator<ActorType>>
{
	friend class TActorIteratorBase<TActorIterator>; typedef TActorIteratorBase<TActorIterator> Super;
public:
	explicit TActorIterator(EActorIteratorType) : Super(EActorIteratorType::End) {} explicit TActorIterator(const UWorld* InWorld, TSubclassOf<ActorType> InClass = ActorType::StaticClass(), EActorIteratorFlags InFlags = EActorIteratorFlags::OnlyActiveLevels | EActorIteratorFlags::SkipPendingKill) : Super(InWorld, InClass, InFlags) { ++(*this); }
	ActorType* operator*() const { return CastChecked<ActorType>(**static_cast<const Super*>(this)); } ActorType* operator->() const { return **this; }
};
class FActorRange
{
public:
	explicit FActorRange(const UWorld* InWorld, const EActorIteratorFlags InFlags = EActorIteratorFlags::OnlyActiveLevels | EActorIteratorFlags::SkipPendingKill); friend FActorIterator begin(const FActorRange& InRange) { return FActorIterator(InRange.World, InRange.Flags); } friend FActorIterator end(const FActorRange& InRange) { return FActorIterator(EActorIteratorType::End); }
protected:
	const UWorld* World; EActorIteratorFlags Flags;
};
template<typename ActorType> class TActorRange
{
public:
	explicit TActorRange(const UWorld* InWorld, TSubclassOf<ActorType> InClass = ActorType::StaticClass(), const EActorIteratorFlags InFlags = EActorIteratorFlags::OnlyActiveLevels | EActorIteratorFlags::SkipPendingKill); friend TActorIterator<ActorType> begin(const TActorRange& InRange) { return TActorIterator<ActorType>(InRange.World, InRange.Class, InRange.Flags); } friend TActorIterator<ActorType> end(const TActorRange& InRange) { return TActorIterator<ActorType>(EActorIteratorType::End); }
protected:
	const UWorld* World; TSubclassOf<ActorType> Class; EActorIteratorFlags Flags;
};
class FContentComparisonHelper { public: FContentComparisonHelper(); virtual ~FContentComparisonHelper(); virtual bool CompareClasses(const FString& InBaseClassName, int32 InRecursionDepth); virtual bool CompareClasses(const FString& InBaseClassName, const TArray<FString>& InBaseClassesToIgnore, int32 InRecursionDepth); };
