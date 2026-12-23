#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRNPCAppearance.h"
#include "QRNPCActor.generated.h"

class USkeletalMeshComponent;
class USkeletalMesh;
class UCapsuleComponent;
class UQRDialogueComponent;
class UQRFactionComponent;
class UQRNPCBrainComponent;
class UQRCivilianReactionComponent;
class UQRSurvivalComponent;
class UPrimitiveComponent;

/**
 * Minimal NPC actor: capsule + skeletal mesh + dialogue + faction
 * components. Designer drops one in a level, picks a mesh (Mannequin /
 * FuturisticWarrior / etc.), assigns a DialogueTable + StartNodeId on
 * the Dialogue component, and the existing F-interact path in
 * AQRCharacter::Server_Interact auto-starts the conversation through
 * UQRDialogueComponent's reflective lookup.
 *
 * No AI / behavior tree — this is a stationary talkable NPC for v1.
 * Wildlife / hostile AI lives in QRColonyAI and is its own thing.
 */
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRNPCActor : public AActor
{
	GENERATED_BODY()

public:
	AQRNPCActor();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|NPC")
	TObjectPtr<UCapsuleComponent> CapsuleComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|NPC")
	TObjectPtr<USkeletalMeshComponent> MeshComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|NPC")
	TObjectPtr<UQRDialogueComponent> Dialogue;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|NPC")
	TObjectPtr<UQRFactionComponent> Faction;

	// Living-NPC layer. Brain drives wander/work/sleep loop; Reaction
	// owns Flee/Fight/Hide during raids and out-prioritizes the brain.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|NPC")
	TObjectPtr<UQRNPCBrainComponent> Brain;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|NPC")
	TObjectPtr<UQRCivilianReactionComponent> Reaction;

	// Health model. Weapons apply damage through this (the weapon
	// component looks it up first), raider melee hits it, medics heal
	// through it. NPCs had NO health sink at all before — every NPC and
	// raider was silently unkillable.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|NPC")
	TObjectPtr<UQRSurvivalComponent> Survival;

	// Generates runtime navmesh tiles around this NPC.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|NPC")
	TObjectPtr<class UNavigationInvokerComponent> NavInvoker;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|NPC")
	FText DisplayName;

	// Corpse lifetime after death before the actor is destroyed.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|NPC",
		meta = (ClampMin = "1", ClampMax = "600"))
	float CorpseDespawnSeconds = 30.0f;

	// Engine damage (bullets via ApplyPointDamage fallback, hazards,
	// explosions) routes into Survival — same pattern as AQRCharacter.
	virtual float TakeDamage(float DamageAmount, const struct FDamageEvent& DamageEvent,
		AController* EventInstigator, AActor* DamageCauser) override;

	// Soft pointer assigned by qr_assign_npc_appearance.py or a designer
	// BP subclass. Loaded on BeginPlay if MeshComp's slot is still empty.
	// Defaults to None so a designer-authored BP subclass with an
	// inline mesh isn't stomped on.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|NPC|Appearance")
	TSoftObjectPtr<USkeletalMesh> DefaultSkeletalMesh;

	// Visible "this one is hostile" tell for raiders: every villager and
	// raider shares the grey mannequin. Sets the colour on the common
	// tint parameter names of each material (a missing name is a no-op).
	void ApplyHostileTint(const FLinearColor& Color);

	// Persistent look (2026-12-18, QRNPCAppearance.h). Chosen on the
	// server at the first BeginPlay (colonists: from their name), saved
	// (v14) and replicated. The uniform follows the job.
	UPROPERTY(ReplicatedUsing = OnRep_Appearance, BlueprintReadOnly, Category = "QR|NPC|Appearance")
	FQRNPCAppearance Appearance;

	// Off = keep the mannequin (or the Blueprint's own mesh) visible.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|NPC|Appearance")
	bool bUseModularAppearance = true;

	// Server. Before FinishSpawning it only records the look; after
	// BeginPlay it re-dresses.
	void SetAppearance(const FQRNPCAppearance& NewLook);

	// Server: recompute the uniform from the current job; re-dresses
	// only when it changed. Cheap enough for a slow tick.
	void RefreshUniform();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

	// First look for an NPC with none (server). Base: a masculine
	// survivor seeded from the actor name.
	virtual FQRNPCAppearance MakeDefaultAppearance() const;

	// What the NPC wears for its current job.
	virtual EQRNPCUniform ComputeUniform() const;

	UFUNCTION()
	void OnRep_Appearance();

	// Bound to Survival->OnDeath: freezes the AI, poses the corpse,
	// drops blocking collision, schedules despawn.
	UFUNCTION()
	void HandleDied();

	// What a dead raider leaves on the ground, once (server). At most
	// three stacks (No-Pocket-OP): QRArmoryRules::RaiderLoot. Villagers
	// and other friendly people leave nothing.
	void DropBodyLoot();
	bool bBodyLootDropped = false;
	friend class UQRCaptiveDirector;   // what they put down when they give up

	// Subclass hook, last thing HandleDied does (the colonist marks its
	// colony-registry record dead here).
	virtual void OnNPCDied() {}

private:
	// Builds or rebuilds the visible kit for Appearance (no-op when it
	// already matches). Never builds on a dedicated server.
	void RefreshOutfit();
	void ClearOutfit();

	// Swap a fallback mannequin for the one matching the body type.
	void EnsureLeaderBody();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UPrimitiveComponent>> OutfitParts;

	FQRNPCAppearance DressedAppearance;
	bool  bDressed = false;
	uint8 SavedLeaderTickOption = 0;   // EVisibilityBasedAnimTickOption
};


/**
 * Level-placed spawner. On BeginPlay, spawns N copies of
 * NPCClass at the configured offsets and sets DisplayName.
 *
 * Designer use: drag into a level, set NPCClass to AQRNPCActor (or a
 * subclass with mesh/dialogue defaults filled in), tweak NumToSpawn
 * and Radius. Wildlife spawners use the same pattern with the
 * Wildlife actor swapped in.
 */
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRNPCSpawner : public AActor
{
	GENERATED_BODY()

public:
	AQRNPCSpawner();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Spawner")
	TSubclassOf<AQRNPCActor> NPCClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Spawner",
		meta = (ClampMin = "1", ClampMax = "32"))
	int32 NumToSpawn = 1;

	// Random scatter around the spawner location.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Spawner",
		meta = (ClampMin = "0", ClampMax = "5000"))
	float Radius = 250.0f;

	// Optional override list of display names — one per spawned NPC.
	// If shorter than NumToSpawn, leftovers use the actor default.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Spawner")
	TArray<FText> DisplayNames;

	virtual void BeginPlay() override;
};
