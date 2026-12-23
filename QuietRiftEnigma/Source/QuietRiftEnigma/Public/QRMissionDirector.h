#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DataTable.h"
#include "QRTypes.h"
#include "QRSaveTypes.h"
#include "QRMissionDirector.generated.h"


/**
 * Mission template family — drives objective tracking.
 *
 *   FetchItem    : pick up N of an item id
 *   KillTarget   : kill N wildlife of a species (or NPC of a faction)
 *   ScoutPOI     : reach within radius of a POI
 *   EscortNPC    : protect an NPC while they move to a POI
 *   ResearchItem : study an item / species enough to advance Codex
 */
UENUM(BlueprintType)
enum class EQRMissionFamily : uint8
{
	FetchItem    UMETA(DisplayName = "Fetch Item"),
	KillTarget   UMETA(DisplayName = "Kill Target"),
	ScoutPOI     UMETA(DisplayName = "Scout POI"),
	EscortNPC    UMETA(DisplayName = "Escort NPC"),
	ResearchItem UMETA(DisplayName = "Research Item"),
};


/**
 * Where a mission's rewards come from — the GDD's No-Pocket-OP law
 * (RewardSourceValidation, Master GDD v1.4 Mission & Leadership pass):
 * every reward must have a believable survival source. The director
 * enforces each source's rules at grant time:
 *
 *   NPCPersonal     : a person hands you a few things from their own
 *                     pack — item quantities capped (no one carries 40
 *                     rifles), XP allowed.
 *   FactionStockpile: items are WITHDRAWN from a real depot that
 *                     actually has them. Stockpile empty = no reward,
 *                     and the log says so. No materializing.
 *   SiteContainer   : items spawn as world pickups at the mission site
 *                     ("recovered from the wreck"), never into pocket.
 *   Infrastructure  : the reward is the structure/system itself — no
 *                     pocket items granted.
 *   Knowledge       : codex/research advancement only — items stripped.
 *   Morale          : colony morale bump only — items stripped.
 */
UENUM(BlueprintType)
enum class EQRRewardSource : uint8
{
	NPCPersonal      UMETA(DisplayName = "NPC Personal"),
	FactionStockpile UMETA(DisplayName = "Faction Stockpile"),
	SiteContainer    UMETA(DisplayName = "Site Container"),
	Infrastructure   UMETA(DisplayName = "Infrastructure"),
	Knowledge        UMETA(DisplayName = "Knowledge"),
	Morale           UMETA(DisplayName = "Morale"),
};


/**
 * MissionLocationFallbackRule — controls placement when a named POI
 * didn't spawn in this world. Resolution cascades from the authored
 * rule down to GenerateMinorPOI, which always produces a point.
 */
UENUM(BlueprintType)
enum class EQRMissionLocationRule : uint8
{
	ExactPOI         UMETA(DisplayName = "Exact POI"),
	RegionHint       UMETA(DisplayName = "Region Hint"),
	BiomeHint        UMETA(DisplayName = "Biome Hint"),
	FactionOwned     UMETA(DisplayName = "Faction Owned"),
	GenerateMinorPOI UMETA(DisplayName = "Generate Minor POI"),
};


/**
 * DataTable row for procedural mission templates. RowName is the
 * template's MissionId. Designer authors a pool of these and the
 * director rolls one when the player has bandwidth (no active mission
 * of this family, conditions met).
 *
 * Master GDD §1 design law: rewards must come from believable survival
 * sources — recovered items, faction stockpiles, leader trust, etc.
 * Don't author rewards here that contradict that.
 */
USTRUCT(BlueprintType)
struct QUIETRIFTENIGMA_API FQRMissionTemplateRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EQRMissionFamily Family = EQRMissionFamily::FetchItem;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (MultiLine = true))
	FText Description;

	// FetchItem: the ItemId to gather. KillTarget: the SpeciesId.
	// ScoutPOI: the POI archetype id. EscortNPC: the destination POI.
	// ResearchItem: the species/item id to Research.
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName TargetId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "1"))
	int32 TargetQuantity = 1;

	// Reward XP applied to the originating leader / faction.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0"))
	int32 RewardXP = 50;

	// Reward items (ItemId → Quantity). Comes out of a real stockpile
	// per GDD design law; designer should match this to an NPC's
	// realistic inventory.
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TMap<FName, int32> RewardItems;

	// 0..1 weight when the director rolls a new mission. Higher = more
	// likely. Set to 0 to take a template out of rotation.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0", ClampMax = "1"))
	float RollWeight = 1.0f;

	// No-Pocket-OP: where the reward comes from. Validated at grant time
	// — see EQRRewardSource. Defaults to the strictest common case.
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EQRRewardSource RewardSource = EQRRewardSource::FactionStockpile;

	// Placement rule for location-bearing families (ScoutPOI, EscortNPC,
	// and any fetch whose target is site-bound).
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EQRMissionLocationRule LocationRule = EQRMissionLocationRule::RegionHint;

	// ScoutPOI: how close (meters) the player must get to complete.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "5"))
	float ScoutRadiusMeters = 30.0f;
};


/**
 * One leader directive the game can offer. Built by
 * Tools/EditorScripts/qr_import_leader_directives.py from the design
 * sheet (DT_MissionsLeaderDirectives.csv) and DT_LeaderDirectiveBindings.csv;
 * only rows whose trigger and objective the game can measure are imported.
 * Trigger / Objective / Requires use the clause grammar in QRDirectiveRules.h.
 */
USTRUCT(BlueprintType)
struct QUIETRIFTENIGMA_API FQRLeaderDirectiveRow : public FTableRowBase
{
	GENERATED_BODY()

	// The department whose head asks.
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EQRNPCRole LeaderRole = EQRNPCRole::Unassigned;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 Tier = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Title;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FString Trigger;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FString Objective;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FString Requires;
	// One label per objective clause, ';' separated.
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FString PartLabels;
	// What the head says while the problem lasts.
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Concern;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 Priority = 5;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Severity = 0.5f;
	// Hours of patience per escalation; 0 = by tier.
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float EscalateHours = 0.0f;
	// Hours before it can be asked again once answered; 0 = once only.
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float RepeatHours = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float RewardXP = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float RewardDeptMorale = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float RewardColonyMorale = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName RewardFocus;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float RewardFocusHours = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText FailureText;
};

/**
 * One live mission instance derived from a template.
 */
USTRUCT(BlueprintType)
struct QUIETRIFTENIGMA_API FQRActiveMission
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) FName MissionId;     // matches template RowName
	UPROPERTY(BlueprintReadOnly) FName TargetId;
	UPROPERTY(BlueprintReadOnly) int32 TargetQuantity = 1;
	UPROPERTY(BlueprintReadOnly) int32 CurrentProgress = 0;
	UPROPERTY(BlueprintReadOnly) EQRMissionFamily Family = EQRMissionFamily::FetchItem;
	UPROPERTY(BlueprintReadOnly) FDateTime IssuedAt;

	// Resolved world location for ScoutPOI / EscortNPC / site missions.
	// Set at issue time via the template's MissionLocationFallbackRule.
	UPROPERTY(BlueprintReadOnly) FVector TargetLocation = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly) bool bHasTargetLocation = false;
	UPROPERTY(BlueprintReadOnly) float ScoutRadiusMeters = 30.0f;

	// A leader's directive. It does not take one of the procedural slots,
	// player pickups never advance it, and its progress is whatever the
	// issuer last measured from the colony (depot stock, wall condition...).
	UPROPERTY(BlueprintReadOnly) bool bDirective = false;
	// Directive wording; procedural missions take theirs from the template.
	UPROPERTY(BlueprintReadOnly) FText Title;
	UPROPERTY(BlueprintReadOnly) FText Detail;

	// Game hours since issue. Procedural missions expire on it.
	UPROPERTY(BlueprintReadOnly) float AgeHours = 0.0f;
};


DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMissionIssued,    FName, MissionId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMissionCompleted, FName, MissionId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMissionProgress, FName, MissionId, int32, NewProgress);


/**
 * Lives on AQRGameMode (or any persistent actor). Owns the active-
 * mission list + handles roll / progress / complete transitions.
 *
 * Listens to gameplay events:
 *   • UQRInventoryComponent::OnItemAdded     → FetchItem progress
 *   • AQRWildlifeActor death                  → KillTarget progress
 *   • AQRCharacter location overlap with POI  → ScoutPOI progress
 *   • UQRCodexSubsystem::OnEntryUpdated      → ResearchItem progress
 *
 * For v1 we ship the data model + roll + manual ReportProgress API;
 * the auto-listening hooks wire in a later pass when each system has
 * a stable event surface.
 */
// Host. While this stands on the stack, what a mission pays goes to this player
// (UQRMissionDirector::PayeeOf). Anybody who is no player changes nothing.
struct QUIETRIFTENIGMA_API FQRMissionDoer
{
	explicit FQRMissionDoer(class AActor* Who);
	~FQRMissionDoer();
	FQRMissionDoer(const FQRMissionDoer&) = delete;
	FQRMissionDoer& operator=(const FQRMissionDoer&) = delete;
private:
	TWeakObjectPtr<class AQRCharacter> Before;
};

UCLASS(ClassGroup=(QuietRift), meta=(BlueprintSpawnableComponent))
class QUIETRIFTENIGMA_API UQRMissionDirector : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRMissionDirector();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Missions")
	TObjectPtr<UDataTable> MissionTemplateTable;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Missions",
		meta = (ClampMin = "1", ClampMax = "10"))
	int32 MaxConcurrentMissions = 3;

	UPROPERTY(BlueprintReadOnly, Category = "QR|Missions")
	TArray<FQRActiveMission> ActiveMissions;

	UPROPERTY(BlueprintAssignable, Category = "QR|Missions|Events")
	FOnMissionIssued    OnMissionIssued;

	UPROPERTY(BlueprintAssignable, Category = "QR|Missions|Events")
	FOnMissionCompleted OnMissionCompleted;

	UPROPERTY(BlueprintAssignable, Category = "QR|Missions|Events")
	FOnMissionProgress  OnMissionProgress;

	// Give out a hunt from the template table: one at a time, only for an
	// animal that lives near the camp, and in step with the repeatable
	// missions (UQRMissionQuests). NAME_None when there is none to give.
	UFUNCTION(BlueprintCallable, Category = "QR|Missions")
	FName RollNewMission();

	// Start a specific template (bypasses the weighted roll). Used by
	// save-restore and scripted mission chains. Returns false when the
	// id is unknown, already active, or the concurrency cap is hit.
	UFUNCTION(BlueprintCallable, Category = "QR|Missions")
	bool StartMissionById(FName MissionId);

	// Leader-driven mission: a leader's IssueEscalationScore crossed
	// 100. Picks a template that fits the leader's domain (FetchItem
	// for stockpile blockers, ResearchItem for research stalls, etc.),
	// patches the TargetId to the blocker's stat, and issues. Returns
	// the issued MissionId, or NAME_None if no template fit.
	UFUNCTION(BlueprintCallable, Category = "QR|Missions")
	FName IssueDirectiveMission(EQRLeaderType LeaderType, FName AffectedStat);

	// Listen to the colony leader's OnQuestIssued (S4-G2). Only the
	// player colony's leader issues directive quests -- camp leaders are
	// enemy leaders. AQRGameMode calls this once the GameState's leader
	// exists (the director's own BeginPlay runs before worldgen, and used
	// to bind every leader in the world, camps included).
	void BindColonyLeader(class UQRLeaderComponent* Leader);

	// Report progress against an active mission. Family-aware: for
	// FetchItem you'd pass the item count delta; for KillTarget the
	// kill count delta; etc. Completes the mission when CurrentProgress
	// >= TargetQuantity.
	UFUNCTION(BlueprintCallable, Category = "QR|Missions")
	void ReportProgress(FName MissionId, int32 Delta);

	UFUNCTION(BlueprintCallable, Category = "QR|Missions")
	void CompleteMission(FName MissionId);

	// Drop a procedural mission from the board: no reward, no penalty, and
	// the template can be rolled again later. Directives are refused (they
	// end when the colony's state does). Returns true when one was dropped.
	UFUNCTION(BlueprintCallable, Category = "QR|Missions")
	bool AbandonMission(FName MissionId);

	// Age every mission and drop the procedural ones that have sat on the
	// board past their limit (QRMissionRules), so stale missions can't hold
	// all the slots. Driven in game hours by AQRGameMode.
	void AdvanceGameHours(float DeltaGameHours);

	// The name to show for a mission: a directive's own title, else the
	// template's display name, else the id.
	FText GetMissionTitle(const FQRActiveMission& Mission) const;

	// Game hours until a mission lapses; negative for one that never does.
	float GetMissionHoursLeft(const FQRActiveMission& Mission) const;

	// Fired when a mission lapses or is abandoned (not on completion).
	UPROPERTY(BlueprintAssignable, Category = "QR|Missions|Events")
	FOnMissionCompleted OnMissionWithdrawn;

	UFUNCTION(BlueprintPure, Category = "QR|Missions")
	bool IsMissionActive(FName MissionId) const;

	// Missions that count against MaxConcurrentMissions (directives don't).
	UFUNCTION(BlueprintPure, Category = "QR|Missions")
	int32 GetProceduralMissionCount() const;
	// Is a head of department waiting for the same as this goal asks for?
	bool LeaderAsksFor(const char* Goal) const;

	// ── Leader directives ───────────────────────────────────────
	// Issued and measured by the colony code (AQRGameMode), which owns the
	// state they are about. A directive already active under this id is
	// left alone. Returns true when the directive is active afterwards.
	bool IssueColonyDirective(FName DirectiveId, FName TargetId, int32 Quantity,
		const FText& Title, const FText& Detail);

	// Overwrite a directive's measured progress and (when positive) its
	// target. Never completes it: the issuer decides when the colony's
	// problem is really over.
	void SetDirectiveProgress(FName DirectiveId, int32 Measured, int32 Quantity = 0);

	// Close a directive. Completed broadcasts OnMissionCompleted; a
	// withdrawn one just leaves the board.
	void EndDirective(FName DirectiveId, bool bCompleted);

	// ── Department directives (DT_LeaderDirectives) ─────────────
	// /Game/QuietRift/Data/DT_LeaderDirectives. Without it only the two
	// requests the game always had (timber, stone) are offered.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "QR|Missions|Config")
	TObjectPtr<UDataTable> LeaderDirectiveTable;

	// Where each row stands. Saved through FQRSaveSnapshot::CaptureDirectives.
	UPROPERTY()
	TArray<FQRDirectiveSaveData> DirectiveStates;

	// One department head looks at the colony (server, slow tick). May
	// issue that desk's most pressing request, and measures, escalates,
	// completes or withdraws the one already out.
	void EvaluateDepartment(class AQRNPCColonist* Head, const FVector& Office, float Hours, bool bOnDuty);

	// Studies that requests on the board wait for: the bench keeps them on its list.
	void StudiesAsked(TArray<FName>& Out) const;

	// A wall was finished or repaired; counts once per wall toward any
	// active request with a "Count WallsDone" clause.
	void NoteWallDone(const FGuid& WallId);
	// A player has spoken with one of the crew.
	void NoteTalk(const FString& Name);
	// Counts something once for every live request that asks for it
	// (QRDirective::IsEvent).
	void NoteEvent(const ANSICHAR* Measure, const FGuid& What);

	// What a desk currently wants, for the colonist and settlement panels:
	// the live request with its progress (when bActiveToo), else the
	// concern its head is waiting to raise, else empty.
	FString DeskSummary(EQRNPCRole Desk, bool bActiveToo) const;
	// This desk has a request out. Between two, its head finds idle hands work.
	bool HasRequestOut(EQRNPCRole Desk) const;

	// A live request whose desk has had no head for six game hours (dead,
	// demoted, office dismantled) is withdrawn without blame. Nobody was
	// left to measure it, so it could never be answered, held one of the
	// two request slots and cost leader morale each time its patience ran out.
	void ReleaseHeadlessDesks(const TArray<EQRNPCRole>& Staffed, float Hours);
	TMap<FName, float> HeadlessHours;   // not saved: a load starts the wait again

	// Subscribe to gameplay events on the local player's components.
	// Called from BeginPlay; safe to re-call when the player respawns.
	UFUNCTION(BlueprintCallable, Category = "QR|Missions")
	void HookPlayerEvents(class AQRCharacter* Player);

	// Something a leader may have asked for was done once (QRDirective::Events).
	static void Note(const UObject* WorldContext, const ANSICHAR* Measure);
	// One of the crew was hurt at work: a storm that is on now was not safe.
	static void NoteHurt(const UObject* WorldContext);
	// A load was cut, dug or shot here: far out, and with a player near?
	static void NoteFarWork(const class AActor& Worker);

	// Host: this player picked up or made so many (UQRColonyRelayComponent). A
	// merge into a stack counts like a new one.
	void NotePickup(class AQRCharacter* Who, FName ItemId, int32 Qty);

	UFUNCTION(BlueprintCallable, Category = "QR|Missions")
	void UnhookPlayerEvents();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UPROPERTY()
	TWeakObjectPtr<class AQRCharacter> HookedPlayer;

	UFUNCTION()
	void HandleCodexUpdated(FName EntryId, EQRCodexDiscoveryState NewState);

	UFUNCTION()
	void HandleLeaderQuestIssued(EQRLeaderType LeaderType, FName AffectedStat);

	UPROPERTY()
	TWeakObjectPtr<class UQRLeaderComponent> BoundColonyLeader;

	// ── Instantiation, rewards, location (v2) ─────────────────────

	// Build the live instance from a template row: resolves the target
	// location through the MissionLocationFallbackRule cascade.
	void InstantiateMission(FName Id, const FQRMissionTemplateRow& Row);

	// No-Pocket-OP reward grant. Looks the template back up and routes
	// XP + items through the RewardSource rules (see EQRRewardSource).
	void GrantRewards(const FQRActiveMission& Mission);

	// MissionLocationFallbackRule cascade. Always succeeds by the time
	// it reaches GenerateMinorPOI (random navigable ring point).
	bool ResolveMissionLocation(const FQRMissionTemplateRow& Row,
		FName TargetId, FVector& OutLocation) const;

	// Reward helpers, one per source.
	int32 WithdrawFromStockpile(FName ItemId, int32 Quantity);   // returns granted
	void  SpawnSiteCache(const FQRActiveMission& Mission,
		const TMap<FName, int32>& Items);

	// 1 Hz: scout check for every player, then the public board.
	FTimerHandle ScoutTimerHandle;
	void TickScoutCheck();
	void LookAtCamp(float Seconds);
	bool bStormOn = false;
	float WatchedFor = 0.0f;   // seconds beside a calm herd

	// Who gets what a mission pays into a pack: whoever handed it in, or else
	// the player nearest to the place it was about.
	class AQRCharacter* PayeeOf(const FQRActiveMission& Mission) const;
	void PutInPack(class AQRCharacter& To, FName ItemId, int32 Count) const;

	// The main questline (QRStoryDirector.cpp), looked at on the same 1 Hz
	// beat. Made on first use, on the game mode beside this component.
	UPROPERTY() TObjectPtr<class UQRStoryDirector> Story;

	// QRColonyBoard.cpp: the replicated record guests read, the line each
	// player sends orders on, and a toast for everyone in the session.
	UPROPERTY() TObjectPtr<class UQRColonyBoardComponent> Board;
	void EnsureRelays();
public:
	// Also called by the host's tracker so its own counts never lag a tick.
	void PublishBoard();
	class UQRStoryDirector* GetStory();
	// Save bridge for the main questline: FQRGameSaveData::Story.
	void CaptureStory(FQRGameSaveData& Out);
	void ApplyStory(const FQRGameSaveData& Data);
	void TellAll(const FText& Line) const;

	// A fresh observation still counts if a new task names an already known species.
	void ReportRepeatStudy(FName Id) { HandleCodexUpdated(Id, EQRCodexDiscoveryState::Known); }

	// Called by AQRWildlifeActor when a tracked species dies. Static
	// helper iterates every active director (single director in v1)
	// and reports a KillTarget delta.
	static void ReportSpeciesKilled(class UWorld* World, FName SpeciesId, int32 Delta, class AActor* Killer = nullptr);
};
