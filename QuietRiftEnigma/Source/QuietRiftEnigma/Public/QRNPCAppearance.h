#pragma once

#include "CoreMinimal.h"
#include "QRLookRules.h"
#include "QRTypes.h"
#include "QRNPCAppearance.generated.h"

class AActor;
class AQRNPCActor;
class UPrimitiveComponent;
class USkeletalMesh;
class USkeletalMeshComponent;
class UWorld;

/**
 * NPC appearance (2026-12-18).
 *
 * Every villager and raider keeps the stock mannequin as an invisible
 * animation leader: the brain plays the same MM_ idle / walk / run clips
 * on it as before. The visible body is the photoreal, MetaHuman-based
 * QuantumCharacter kit (head, forearms, shirt, jeans and gear pieces),
 * each a USkeletalMeshComponent following the leader by bone name
 * (SetLeaderPoseComponent). If any required piece is missing the kit is
 * not built and the mannequin stays visible, exactly as before.
 *
 * The look is persistent: body type and seed are saved (save v14) and
 * replicated, so every machine and every reload dresses the same person
 * the same way. The uniform follows the colonist's job (a new guard puts
 * on a vest and holster).
 *
 * Clothing colours need the tintable material instances built once by
 * Tools/EditorScripts/qr_setup_characters.py; without them each piece
 * keeps the pack's own colours.
 *
 * Players wear the same kit (WearLook), with the pieces and colours they
 * chose in the character creator (QRLookRules.h) instead of a seed.
 */

// What a person wears on top of the base clothes. Chosen from the job,
// not saved (a job change re-dresses).
UENUM(BlueprintType)
enum class EQRNPCUniform : uint8
{
	Civilian UMETA(DisplayName = "Civilian"),   // shirt + jeans
	Worker   UMETA(DisplayName = "Worker"),     // + tool pouches
	Guard    UMETA(DisplayName = "Guard"),      // + vest + holster
	Medic    UMETA(DisplayName = "Medic"),      // pale shirt
	Scout    UMETA(DisplayName = "Scout"),      // + pouches + cap
	Veteran  UMETA(DisplayName = "Veteran"),    // + vest + patch (department heads, veterans)
	Raider   UMETA(DisplayName = "Raider"),     // full dark kit
};

USTRUCT(BlueprintType)
struct QUIETRIFTENIGMA_API FQRNPCAppearance
{
	GENERATED_BODY()

	// Outfit family. QRAppearance::SurvivorPreset() = the modular
	// photoreal kit; QRAppearance::AuthoredPreset() = keep whatever mesh
	// a Blueprint or a pilot (Bram) assigned. None = not chosen yet.
	UPROPERTY(BlueprintReadOnly, Category = "QR|NPC|Appearance")
	FName Preset;

	// Colours and optional pieces. Stable per person.
	UPROPERTY(BlueprintReadOnly, Category = "QR|NPC|Appearance")
	int32 Seed = 0;

	UPROPERTY(BlueprintReadOnly, Category = "QR|NPC|Appearance")
	EQRBodyType BodyType = EQRBodyType::Masculine;

	UPROPERTY(BlueprintReadOnly, Category = "QR|NPC|Appearance")
	EQRNPCUniform Uniform = EQRNPCUniform::Civilian;

	bool IsSet() const { return !Preset.IsNone(); }

	bool operator==(const FQRNPCAppearance& Other) const
	{
		return Preset == Other.Preset && Seed == Other.Seed
			&& BodyType == Other.BodyType && Uniform == Other.Uniform;
	}
	bool operator!=(const FQRNPCAppearance& Other) const { return !(*this == Other); }
};

namespace QRAppearance
{
	inline FName SurvivorPreset() { static const FName N(TEXT("Survivor")); return N; }
	inline FName AuthoredPreset() { static const FName N(TEXT("Authored")); return N; }

	// Known starter / veteran names map to a body type; anything else
	// is picked from the name hash. Independent of pronouns.
	QUIETRIFTENIGMA_API EQRBodyType BodyTypeForName(const FString& Name);

	// Stable non-zero seed from a name.
	QUIETRIFTENIGMA_API int32 SeedForName(const FString& Name);

	QUIETRIFTENIGMA_API EQRNPCUniform UniformForRole(EQRNPCRole Role);

	// The stock mannequin whose proportions suit the body type
	// (Manny for Masculine, Quinn for Feminine), or null.
	QUIETRIFTENIGMA_API USkeletalMesh* LoadLeaderBody(EQRBodyType BodyType, const UWorld* World);

	// True for stand-in bodies (any stock mannequin copy, the raw
	// QuantumCharacter mesh, the debug cube): replaced by the leader for
	// the body type and dressed. Anything else is an authored body.
	QUIETRIFTENIGMA_API bool IsFallbackMannequin(const USkeletalMesh* Mesh);

	// Builds the visible kit on NPC->MeshComp (which must hold a UE5
	// mannequin-skeleton leader). Appends the created components to
	// OutParts. False = nothing built; the caller leaves the leader
	// visible. Never call on a dedicated server.
	bool DressNPC(AQRNPCActor* NPC, const FQRNPCAppearance& Look,
		TArray<TObjectPtr<UPrimitiveComponent>>& OutParts);

	// ── Players ────────────────────────────────────────────
	// What the packs in this project can show for one build of body: which
	// rows the character creator offers. Loads the kit.
	QUIETRIFTENIGMA_API QRLook::Kit KitFor(EQRBodyType BodyType, const UWorld* World);

	// The look a player chose, as saved and sent, and as the creator counts it.
	QUIETRIFTENIGMA_API QRLook::Choice ChoiceOf(const FQRCharacterAppearance& Look);
	QUIETRIFTENIGMA_API FQRCharacterAppearance LookOf(const QRLook::Choice& Choice);

	// Puts a chosen look on a body: the right mannequin, the height, the kit.
	// Parts holds the pieces between calls and is emptied first. A missing pack
	// leaves the plain mannequin, a body of a Blueprint's own is only scaled.
	struct FWorn
	{
		bool bDressed = false;
		bool bNewBody = false;   // the mesh was swapped: its clip has to be started again
	};
	QUIETRIFTENIGMA_API FWorn WearLook(AActor* Host, USkeletalMeshComponent* Leader,
		const FQRCharacterAppearance& Look, TArray<TObjectPtr<UPrimitiveComponent>>& Parts);
}
