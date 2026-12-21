#pragma once

#include "CoreMinimal.h"
#include "QRLoadingScreenTypes.generated.h"

/**
 * Shared types for the loading screen (LOADING_SCREEN_DESIGN.md §6).
 * FROZEN CONTRACT: the loading-screen subsystem (UI track) and the
 * GameMode world-build pipeline (world track) both compile against this.
 */

// Why the loading screen is up. Kept for the whole load: a later
// BeginLoading() only claims the screen, it never changes the reason.
UENUM(BlueprintType)
enum class EQRLoadReason : uint8
{
	None         UMETA(DisplayName = "None"),
	NewSurvival  UMETA(DisplayName = "New Survival Game"),
	NewCreative  UMETA(DisplayName = "New Creative Game"),
	Continue     UMETA(DisplayName = "Continue"),
	ReturnToMenu UMETA(DisplayName = "Return To Menu"),
	DirectPlay   UMETA(DisplayName = "Direct Play"),   // PIE / standalone straight into a gameplay map
	Other        UMETA(DisplayName = "Other"),
	JoinGame     UMETA(DisplayName = "Join Game")       // a co-op guest connecting to a host
};

// One weighted stage of a loading phase. Weight is relative within the
// phase's plan (the world build's weights sum to 100 by convention).
USTRUCT(BlueprintType)
struct QUIETRIFTENIGMA_API FQRLoadStageDesc
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Loading")
	FName Id;

	// Stage line shown under the title ("Seeding biomes...").
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Loading")
	FText Label;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Loading", meta = (ClampMin = "0"))
	float Weight = 1.0f;

	FQRLoadStageDesc() = default;

	FQRLoadStageDesc(FName InId, const FText& InLabel, float InWeight)
		: Id(InId)
		, Label(InLabel)
		, Weight(InWeight)
	{
	}
};

// Canonical stage ids (LOADING_SCREEN_DESIGN.md §3). Use as FName(QRLoadStage::WorldGen).
namespace QRLoadStage
{
	inline constexpr const TCHAR* Travel    = TEXT("Travel");     // UI track: async map preload + LoadMap
	inline constexpr const TCHAR* Prepare   = TEXT("Prepare");    // seed roll / wait for the save load
	inline constexpr const TCHAR* WorldGen  = TEXT("WorldGen");   // incremental biome grid + POI plan
	inline constexpr const TCHAR* Landmarks = TEXT("Landmarks");  // POIs, fauna plan, caves, play spot
	inline constexpr const TCHAR* Wildlife  = TEXT("Wildlife");   // fauna queue + starter burst
	inline constexpr const TCHAR* Colony    = TEXT("Colony");     // infrastructure, village, dog, kit / save apply
	inline constexpr const TCHAR* Flora     = TEXT("Flora");      // resource + dressing streamers, level scatter
	inline constexpr const TCHAR* Paths     = TEXT("Paths");      // navmesh around the player
	inline constexpr const TCHAR* Light     = TEXT("Light");      // compile idle, texture streaming, exposure
}
