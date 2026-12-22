#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
enum class EStreamingSourceTargetState : uint8 { Loaded, Activated };
enum class EStreamingSourcePriority : uint8 { Highest = 0, High = 64, Normal = 128, Low = 192, Lowest = 255, Default = Normal };
enum class EStreamingSourceTargetBehavior : uint8 { Include, Exclude };
struct FStreamingSourceShape { UE_STUB_STRUCT(FStreamingSourceShape) FStreamingSourceShape(); UPROPERTY() bool bUseGridLoadingRange; UPROPERTY() float LoadingRangeScale; UPROPERTY() float Radius; UPROPERTY() bool bIsSector; UPROPERTY() float SectorAngle; UPROPERTY() FVector Location; UPROPERTY() FRotator Rotation; FString ToString() const; };
struct FWorldPartitionStreamingSource
{
	FWorldPartitionStreamingSource(); FWorldPartitionStreamingSource(const FWorldPartitionStreamingSource& Other); FWorldPartitionStreamingSource(FWorldPartitionStreamingSource&& Other); FColor GetDebugColor() const; FBox CalcBounds(float InGridLoadingRange, FName InGridName, bool bCalcIn2D = false) const; FString ToString() const;
	FName Name; FVector Location; FRotator Rotation; EStreamingSourceTargetState TargetState; bool bBlockOnSlowLoading; EStreamingSourcePriority Priority; FVector Velocity; bool bUseVelocityContributionToCellsSorting; FColor DebugColor; TSet<FName> TargetGrids; EStreamingSourceTargetBehavior TargetBehavior; TArray<FStreamingSourceShape> Shapes; bool bRemote; bool bReplay; bool bForce2D;
};
struct IWorldPartitionStreamingSourceProvider { virtual ~IWorldPartitionStreamingSourceProvider(); virtual bool GetStreamingSources(TArray<FWorldPartitionStreamingSource>& StreamingSources) const; virtual const UObject* GetStreamingSourceOwner() const = 0; protected: virtual bool GetStreamingSource(FWorldPartitionStreamingSource& StreamingSource) const = 0; };
