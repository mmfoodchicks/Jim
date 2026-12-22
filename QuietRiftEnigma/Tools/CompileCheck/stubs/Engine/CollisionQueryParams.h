#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "StubStats.h"
class AActor; class UPrimitiveComponent;
#define SCENE_QUERY_STAT_ONLY(QueryName) QUICK_USE_CYCLE_STAT(QueryName, STATGROUP_CollisionTags)
#define SCENE_QUERY_STAT_NAME_ONLY(QueryName) [](){ static FName StaticName(#QueryName); return StaticName; }()
#define SCENE_QUERY_STAT(QueryName) SCENE_QUERY_STAT_NAME_ONLY(QueryName), SCENE_QUERY_STAT_ONLY(QueryName)
enum class EQueryMobilityType { Any, Static, Dynamic };
typedef uint8 FMaskFilter;
struct FCollisionQueryParams
{
	typedef TArray<uint32, TInlineAllocator<8>> IgnoreComponentsArrayType; typedef TArray<uint32, TInlineAllocator<4>> IgnoreSourceObjectsArrayType; typedef IgnoreSourceObjectsArrayType IgnoreActorsArrayType;
	FName TraceTag; FName OwnerTag; bool bTraceComplex; bool bFindInitialOverlaps; bool bReturnFaceIndex; bool bReturnPhysicalMaterial; bool bIgnoreBlocks; bool bIgnoreTouches; bool bSkipNarrowPhase; bool bTraceIntoSubComponents; bool bReplaceHitWithSubComponents; EQueryMobilityType MobilityType; FMaskFilter IgnoreMask; TStatId StatId; bool bDebugQuery; static struct FCollisionQueryParams DefaultQueryParam; static TStatId GetUnknownStatId();
private:
	mutable bool bComponentListUnique; mutable IgnoreComponentsArrayType IgnoreComponents; IgnoreSourceObjectsArrayType IgnoreSourceObjects; void Internal_AddIgnoredComponent(const uint32 ComponentID);
public:
	FCollisionQueryParams(); explicit FCollisionQueryParams(FName InTraceTag, bool bInTraceComplex = false, const AActor* InIgnoreActor = nullptr); explicit FCollisionQueryParams(FName InTraceTag, const TStatId& InStatId, bool bInTraceComplex = false, const AActor* InIgnoreActor = nullptr);
	const IgnoreComponentsArrayType& GetIgnoredComponents() const; const IgnoreActorsArrayType& GetIgnoredActors() const; const IgnoreActorsArrayType& GetIgnoredSourceObjects() const; void ClearIgnoredComponents(); void ClearIgnoredActors(); void ClearIgnoredSourceObjects(); void SetNumIgnoredComponents(int32 NewNum); FString ToString() const;
	void AddIgnoredActor(const AActor* InIgnoreActor); void AddIgnoredActor(const uint32 InIgnoreActorID); void AddIgnoredActors(const TArray<AActor*>& InIgnoreActors); void AddIgnoredActors(const TArray<const AActor*>& InIgnoreActors); void AddIgnoredActors(const TArray<TWeakObjectPtr<const AActor>>& InIgnoreActors); void AddIgnoredSourceObject(const UObject* InIgnoreActor); void AddIgnoredSourceObject(const uint32 InIgnoreActorID); void AddIgnoredSourceObject(const TWeakObjectPtr<const UObject>& InIgnoreObject); void AddIgnoredSourceObjects(const TArray<UObject*>& InIgnoreObjects); void AddIgnoredSourceObjects(const TArray<const UObject*>& InIgnoreObjects); void AddIgnoredSourceObjects(const TArray<TWeakObjectPtr<const UObject>>& InIgnoreObjects);
	void AddIgnoredComponent(const UPrimitiveComponent* InIgnoreComponent); void AddIgnoredComponent(const TWeakObjectPtr<UPrimitiveComponent>& InIgnoreComponent); void AddIgnoredComponents(const TArray<UPrimitiveComponent*>& InIgnoreComponents); void AddIgnoredComponents(const TArray<TWeakObjectPtr<UPrimitiveComponent>>& InIgnoreComponents); void AddIgnoredComponent_LikelyDuplicatedRoot(const UPrimitiveComponent* InIgnoreComponent);
};
struct FComponentQueryParams : public FCollisionQueryParams { FComponentQueryParams(); explicit FComponentQueryParams(FName InTraceTag, const AActor* InIgnoreActor = nullptr, const FCollisionEnabledMask InShapeCollisionMask = 0); explicit FComponentQueryParams(FName InTraceTag, const TStatId& InStatId, const AActor* InIgnoreActor = nullptr, const FCollisionEnabledMask InShapeCollisionMask = 0); static struct FComponentQueryParams DefaultComponentQueryParams; FCollisionEnabledMask ShapeCollisionMask; };
struct FCollisionResponseParams { struct FCollisionResponseContainer CollisionResponse; FCollisionResponseParams(ECollisionResponse DefaultResponse = ECR_Block); FCollisionResponseParams(const FCollisionResponseContainer& ResponseContainer); static struct FCollisionResponseParams DefaultResponseParam; };
struct FCollisionObjectQueryParams
{
	enum InitType { AllObjects, AllStaticObjects, AllDynamicObjects }; int32 ObjectTypesToQuery; FMaskFilter IgnoreMask; static struct FCollisionObjectQueryParams DefaultObjectQueryParam;
	FCollisionObjectQueryParams(); FCollisionObjectQueryParams(ECollisionChannel QueryChannel); FCollisionObjectQueryParams(const TArray<TEnumAsByte<EObjectTypeQuery>>& ObjectTypes); FCollisionObjectQueryParams(enum FCollisionObjectQueryParams::InitType QueryType); FCollisionObjectQueryParams(int32 InObjectTypesToQuery);
	void AddObjectTypesToQuery(ECollisionChannel QueryChannel); void RemoveObjectTypesToQuery(ECollisionChannel QueryChannel); int32 GetQueryBitfield() const; bool IsValid() const; static bool IsValidObjectQuery(ECollisionChannel QueryChannel); static FCollisionObjectQueryParams::InitType GetCollisionChannelFromOverlapFilter(EOverlapFilterOption Filter); void DoVerify() const;
};
