#pragma once
#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "QRPrologueTypes.generated.h"

class USoundBase; class UStaticMesh; class USkeletalMesh; class UAnimSequence;

// Contract shared by every prologue track (PROLOGUE_DESIGN.md §11.2).
namespace QRPrologue
{
	inline const TCHAR* DT_Cues       = TEXT("/Game/QuietRift/Data/Prologue/DT_PrologueCues.DT_PrologueCues");
	inline const TCHAR* DT_Beats      = TEXT("/Game/QuietRift/Data/Prologue/DT_PrologueBeats.DT_PrologueBeats");
	inline const TCHAR* DT_Dialogue   = TEXT("/Game/QuietRift/Data/Prologue/DT_PrologueDialogue.DT_PrologueDialogue");
	inline const TCHAR* DT_Assessment = TEXT("/Game/QuietRift/Data/Prologue/DT_PrologueAssessment.DT_PrologueAssessment");
	inline const TCHAR* DT_Passengers = TEXT("/Game/QuietRift/Data/Prologue/DT_ProloguePassengers.DT_ProloguePassengers");
	inline const TCHAR* DT_Shots      = TEXT("/Game/QuietRift/Data/Prologue/DT_PrologueShots.DT_PrologueShots");
	inline const TCHAR* DT_CameraKeys = TEXT("/Game/QuietRift/Data/Prologue/DT_PrologueCameraKeys.DT_PrologueCameraKeys");
	inline const TCHAR* DT_Debris     = TEXT("/Game/QuietRift/Data/Prologue/DT_PrologueDebris.DT_PrologueDebris");
	inline const TCHAR* VoiceFolder   = TEXT("/Game/QuietRift/Audio/Prologue/VO");
	// Maps live in /Game/Maps, and travel uses the long path (a short name
	// costs a recursive content scan before the load).
	inline const TCHAR* ShipMap        = TEXT("L_Prologue_Ship");
	inline const TCHAR* ShipMapPackage = TEXT("/Game/Maps/L_Prologue_Ship");
	inline const TCHAR* ShipGameMode   = TEXT("/Script/QuietRiftEnigma.QRPrologueGameMode");
	inline const TCHAR* DefaultSurfaceMap = TEXT("/Game/Maps/L_DevTest");

	// Tags beyond §11.2's table that the director's stand-ins look for.
	inline const TCHAR* Tag_Station      = TEXT("PRO_Station");      // on every assessment station actor
	inline const TCHAR* Tag_PlayerCradle = TEXT("PRO_Cradle_614");   // the player's cradle (real or placeholder)

	// Beat the cradle reports when the player climbs in.
	inline const TCHAR* Beat_PodEntered = TEXT("PRO_PodEntered");
}

UENUM(BlueprintType)
enum class EQRPrologueState : uint8 { None, TitleCard, MedBayWake, ShipOpen, PostAssessment, PodSequence, FallCinematic, Handoff, Done };

UENUM(BlueprintType)
enum class EQRPrologueSequence : uint8 { Pod, Fall, SurfaceWake };

UENUM(BlueprintType)
enum class EQRPrologueSkip : uint8 { Station, Assessment, Cinematic, Prologue };

UENUM(BlueprintType)
enum class EQRStationEvent : uint8 { Entered, Passed, Failed, Hinted, SkipOffered, Skipped, Exited };

UENUM(BlueprintType)
enum class EQRAssessmentCheck : uint8 { Baseline, SprintTime, JumpGap, Vault, CrouchDuct, LeanRead, LockerIssue, OpenInventory, EatDrink, FiringLane, StrikePad, OpenCodex, OpenPause, SignOff };

UENUM(BlueprintType)
enum class EQRCueBus : uint8 { VO, PA, Intercom, PlayerVO, SFX, Ambience, Music };

UENUM(BlueprintType)
enum class EQRShipLightState : uint8 { Normal, Night, Alarm, Dark };

UENUM(BlueprintType)
enum class EQRCardStyle : uint8 { ShipLog, GameTitle };

UENUM(BlueprintType)
enum class EQRBeatAction : uint8 { PlayCue, StopBus, LowPass, SetLights, Fade, Blink, Blur, Vignette, Chromatic, FovPulse, Shake, Flash, TimeDilation, BackdropSpin, LookAssist, WindowState, WindowOverlay, ClockText, SpawnDebris, Stage, Mark };

UENUM(BlueprintType)
enum class EQRCineCameraMode : uint8 { PodPOV, Exterior, Black };

UENUM(BlueprintType)
enum class EQRCineInterp : uint8 { Linear, EaseIn, EaseOut, EaseInOut, Cut };

UENUM(BlueprintType)
enum class EQRDebrisKind : uint8 { HullPanel, Truss, Cradle, Pod, CargoLander, Tote, Cluster, Body, ShipHalf, Trail };

USTRUCT(BlueprintType)
struct QUIETRIFTENIGMA_API FQRPrologueCueRow : public FTableRowBase
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cue") EQRCueBus Bus = EQRCueBus::VO;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cue") FName Speaker;            // passenger id, ORA, POD, PLAYER, or None (caption)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cue") FText Subtitle;           // pronoun + {key:X} tokens; [brackets] = caption
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cue") TSoftObjectPtr<USoundBase> Sound;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cue") TSoftObjectPtr<USoundBase> SoundB;   // player take B
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cue") float FallbackSeconds = 0.f;         // 0 = 0.9 + 0.06 per char
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cue") float VolumeDb = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cue") bool bLoop = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cue") bool bDuckOthers = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cue") bool bAttachToSource = false;
};

USTRUCT(BlueprintType)
struct QUIETRIFTENIGMA_API FQRPrologueBeatRow : public FTableRowBase
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Beat") EQRPrologueSequence Sequence = EQRPrologueSequence::Pod;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Beat") float Time = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Beat") EQRBeatAction Action = EQRBeatAction::Mark;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Beat") FName Target;             // actor tag, if any
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Beat") float A = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Beat") float B = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Beat") float C = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Beat") FString Param;
};

USTRUCT(BlueprintType)
struct QUIETRIFTENIGMA_API FQRAssessmentStationRow : public FTableRowBase
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station") int32 Order = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station") FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station") EQRAssessmentCheck Check = EQRAssessmentCheck::Baseline;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station") float ParamA = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station") float ParamB = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station") float ParamC = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station") FName IntroCue;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station") FName IntroCue2;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station") FName PassCue;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station") FName FailCue;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station") FName HintCue;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station") FText Prompt;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station") float HintAfterSeconds = 45.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station") float SkipAfterSeconds = 150.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station") bool bStrictOrder = true;
};

USTRUCT(BlueprintType)
struct QUIETRIFTENIGMA_API FQRCineShotRow : public FTableRowBase
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shot") float StartTime = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shot") float EndTime = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shot") EQRCineCameraMode Mode = EQRCineCameraMode::PodPOV;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shot") FName KeyTrack;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shot") float FocalLengthMM = 24.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shot") float Aperture = 4.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shot") bool bExteriorOptional = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shot") FName Stage;              // Space | Descent | Black
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shot") FString Note;
};

USTRUCT(BlueprintType)
struct QUIETRIFTENIGMA_API FQRCineKeyRow : public FTableRowBase
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Key") FName Track;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Key") float Time = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Key") FVector Location = FVector::ZeroVector;   // cm, relative to the Stage anchor
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Key") FRotator Rotation = FRotator::ZeroRotator;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Key") float FOV = 90.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Key") EQRCineInterp Interp = EQRCineInterp::EaseInOut;
};

USTRUCT(BlueprintType)
struct QUIETRIFTENIGMA_API FQRCineDebrisRow : public FTableRowBase
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Debris") FName Group;              // spawned by a SpawnDebris beat
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Debris") float SpawnTime = 0.f;    // relative to the group trigger
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Debris") EQRDebrisKind Kind = EQRDebrisKind::HullPanel;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Debris") TSoftObjectPtr<UStaticMesh> Mesh;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Debris") TSoftObjectPtr<USkeletalMesh> SkelMesh;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Debris") TSoftObjectPtr<UAnimSequence> Pose;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Debris") FVector Location = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Debris") FRotator Rotation = FRotator::ZeroRotator;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Debris") FVector Velocity = FVector::ZeroVector;     // cm/s
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Debris") FVector AngularVelocityDeg = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Debris") float Scale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Debris") int32 Count = 1;          // >1 = instanced cluster
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Debris") float Spread = 0.f;       // cm, cluster radius
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Debris") float LifeSeconds = 30.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Debris") bool bGraphic = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Debris") FName Stage;
};

USTRUCT(BlueprintType)
struct QUIETRIFTENIGMA_API FQRPassengerRow : public FTableRowBase
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger") FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger") FText Role;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger") FName SpawnTag;           // PRO_NPC_<Id>
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger") TSoftObjectPtr<USkeletalMesh> Mesh;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger") FLinearColor Tint = FLinearColor::White;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger") float Scale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger") FName StartNodeId;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger") FName RepeatNodeId;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger") FName PostNodeId;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger") EQRPrologueState AutoTalkOnState = EQRPrologueState::None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger") bool bHideOnPost = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Passenger") FName CradleId;
};

// Settings in GGameUserSettingsIni, section /Script/QuietRiftEnigma.UserSettings (same as QRSettingsWidget).
struct QUIETRIFTENIGMA_API FQRPrologueSettings
{
	static bool  GetBool(const TCHAR* Key, bool bDefault);
	static float GetFloat(const TCHAR* Key, float Default);
	static int32 GetInt(const TCHAR* Key, int32 Default);
	static void  SetBool(const TCHAR* Key, bool b);
	static void  SetFloat(const TCHAR* Key, float F);
	static void  SetInt(const TCHAR* Key, int32 I);
	// Keys: Subtitles, SubtitleScale, SpeakerNames, ReduceCameraShake, ReduceFlashing,
	//       ReduceGraphicContent, PlayPrologue, PrologueSeen, PlayerVoice, TitleDropShown
};
