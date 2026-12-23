#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Prologue/QRPrologueSceneRules.h"
#include "Prologue/QRPrologueTypes.h"
#include "QRPrologueCinematic.generated.h"

class AQRCharacter;
class AQRCryoPodActor;
class AQRPrologueNPC;
class AQRScreenFX;
class AQRSpaceBackdrop;
class FQRWreckage;
class UCameraComponent;
class UMaterialInstanceDynamic;
class UParticleSystemComponent;
class UPointLightComponent;
class UProceduralMeshComponent;
class UStaticMeshComponent;

/**
 * The picture of the pod scene and the fall (PROLOGUE_DESIGN.md 6 and 7). The
 * director keeps the clock and the beat table; it plays sound, light, words and
 * fades itself and hands every beat of the picture to Beat. This actor owns the
 * sky, the screen effects, the wreckage, the stone and the player's cradle, and
 * moves the camera along DT_PrologueCameraKeys, shot by shot.
 *
 * Until the release the cradle stands in the bay and the outside turns round
 * it; from the release on the outside stands still and the pod flies in it.
 * Placed by the map script or spawned by the director. Without a cradle there
 * is no picture, and the director plays sound and words over black.
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRPrologueCinematic : public AActor
{
	GENERATED_BODY()

public:
	AQRPrologueCinematic();

	// F05 and F08 from outside. Off: they are seen from the pod.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prologue") bool bExteriorShots = true;

	// The one of this world, spawned when the map has none; everything it needs is ready.
	static AQRPrologueCinematic* FindOrSpawn(UWorld* World);
	bool HasPod() const { return Pod != nullptr; }

	// Takes the player's eyes for a sequence. False: there is nothing to show.
	bool Begin(EQRPrologueSequence Sequence, float FromSeconds, AQRCharacter* Who);
	void Beat(FName BeatId, const FQRPrologueBeatRow& Row);
	void Advance(float ToSeconds, float DeltaSeconds);
	// Gives the player's eyes back. Safe at any time, and more than once.
	void End();

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY() TObjectPtr<UCameraComponent> Outside;
	UPROPERTY() TObjectPtr<UPointLightComponent> Glare;          // the engine behind the bay, then the tube's lamps
	UPROPERTY() TObjectPtr<AQRSpaceBackdrop> Backdrop;
	UPROPERTY() TObjectPtr<AQRScreenFX> Effects;
	UPROPERTY() TObjectPtr<AQRCryoPodActor> Pod;
	UPROPERTY() TObjectPtr<AQRPrologueNPC> Umeh;
	UPROPERTY() TObjectPtr<AQRPrologueNPC> Lina;
	UPROPERTY() TArray<TObjectPtr<AQRCryoPodActor>> Others;

	UPROPERTY() TObjectPtr<UProceduralMeshComponent> StonePoint;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> StoneBody;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Capybara;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Cracks;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Teeth;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Shards;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Tube;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Chute;
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Plasma;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> PlasmaDyes;

	UPROPERTY() TArray<TObjectPtr<UParticleSystemComponent>> Air;

	TSharedPtr<FQRWreckage> Wreck;
	TArray<FQRCineShotRow> Shots;
	TArray<float> ShotStarts;
	TArray<QRPrologueScene::FShotKey> PodKeys;                   // every POD_ track, one after the other
	TMap<FName, TArray<QRPrologueScene::FShotKey>> Tracks;

	bool bReady = false, bPlaying = false;
	EQRPrologueSequence Playing = EQRPrologueSequence::Pod;
	double Clock = 0.0;                                          // runs on from the pod scene into the fall
	float Seconds = 0.f, Before = 0.f;
	FTransform Home;                                             // the player's eyes in the bay, facing the window
	FTransform Stage;                                            // the outside's frame after the release
	FVector PodInFrame = FVector::ZeroVector;
	double TubeRun = 0.0;                                        // cm of launch tube that went by
	bool bReleased = false, bDescent = false, bWindowGone = false, bSeenFromOutside = false;

	bool bStone = false;
	double StoneClock = 0.0, StoneTurn = 0.0;                    // seconds since it was seen
	float SlowShare = 1.f, SlowSeconds = 1.f, SlowFrom = -1.f;
	double GoneClock = 0.0;
	FVector WindowMiddle = FVector::ZeroVector, WindowHalf = FVector(700.0, 3.0, 120.0);

	void Prepare();
	void ClearPanes() const;
	void LoadTables();
	void BuildSets();
	void BuildGlass(const FVector& Struck);
	void StagePeople();
	void TickPeople();
	void TickPod();
	void TickFall();
	void TickStone(float DeltaSeconds);
	void TickPlasma();
	void SetWindow(const FString& State);
	void SetStage(const FString& Name, FName BeatId);
	void GoBlack();
	void LookFrom(float DeltaSeconds);
	bool Passed(float Moment) const { return Before < Moment && Seconds >= Moment; }
	FVector ViewPlace() const;
	AActor* Tagged(FName ActorTag) const;
};
