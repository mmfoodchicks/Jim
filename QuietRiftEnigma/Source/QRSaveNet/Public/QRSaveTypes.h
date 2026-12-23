#pragma once

#include "CoreMinimal.h"
#include "QRTypes.h"
#include "QRTechNode.h"
#include "QRMicroResearch.h"
#include "QRMapSave.h"
#include "QRSurvivalComponent.h"   // FQRInjury
#include "QRSaveTypes.generated.h"

// Where an item was equipped when saved. Mirrors the paper-doll slots.
// SaveVersion 2+; v1 saves leave everything at None and rely on the
// legacy HandSlot/bHasHandSlot fields below.
UENUM()
enum class EQRSavedEquipSlot : uint8
{
	None = 0,
	Helm,
	ChestArmour,
	LegsArmour,
	ChestRig,
	Backpack,
	Hand,
	Offhand,
};

// Serializable item snapshot for save/load
USTRUCT()
struct QRSAVENET_API FQRItemSaveData
{
	GENERATED_BODY()

	UPROPERTY() FName ItemId;
	UPROPERTY() int32 Quantity = 1;
	UPROPERTY() float Durability = -1.0f;
	UPROPERTY() float SpoilProgress = 0.0f;
	UPROPERTY() EQREdibilityState EdibilityState = EQREdibilityState::Unknown;
	UPROPERTY() FGuid InstanceGuid;

	// v1.17 fields — must be persisted so food safety and bulk rules survive reload
	UPROPERTY() EQRFoodOriginClass FoodOriginClass = EQRFoodOriginClass::Unknown;
	UPROPERTY() float PackageIntegrity = 1.0f;

	// SaveVersion 2: spatial placement, so the player's hand-arranged grid
	// layout survives reload instead of being re-packed at random.
	UPROPERTY() EQRContainerKind ContainerKind = EQRContainerKind::None;
	UPROPERTY() int32 GridX = -1;
	UPROPERTY() int32 GridY = -1;
	UPROPERTY() bool bRotated = false;

	// SaveVersion 2: non-None means this entry was equipped, not loose in
	// the grid. Restored via the matching TryEquip* path on load.
	UPROPERTY() EQRSavedEquipSlot EquippedSlot = EQRSavedEquipSlot::None;

	// SaveVersion 9: canteen water and a weapon's loaded rounds
	// (UQRItemInstance). Defaults = empty, unsafe, never loaded.
	UPROPERTY() int32 LiquidML = 0;
	UPROPERTY() bool bLiquidSafe = false;
	UPROPERTY() int32 LoadedRounds = -1;

	// SaveVersion 16: attachments fitted to a weapon and a bow's chosen
	// arrow type (UQRItemInstance::FittedParts). Empty on older saves.
	UPROPERTY() TArray<FName> FittedParts;

	// SaveVersion 16: a jam stays in the gun (UQRItemInstance::bJammed).
	UPROPERTY() bool bJammed = false;
};

// SaveVersion 4: an item lying on the ground (dropped, wreck loot not yet
// picked up, loot overflow, death drops), with its per-instance state.
USTRUCT()
struct QRSAVENET_API FQRWorldItemSaveData
{
	GENERATED_BODY()

	UPROPERTY() FQRItemSaveData Item;
	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() FRotator Rotation = FRotator::ZeroRotator;
	// False = fresh loot: restore with the definition's defaults.
	UPROPERTY() bool bHasInstanceState = false;
	// Blueprint subclass path (a crash site's WorldItemClass). Empty =
	// the native AQRWorldItem.
	UPROPERTY() FString ClassPath;
	// v16: scattered by the world, nobody of ours ever held it.
	UPROPERTY() bool bWreckLoot = false;
};

// SaveVersion 5: one faction camp's strategy sim (UQRCampSimComponent,
// game module -- mirrored here field by field; AQRGameMode copies it).
// Keyed by CampId, which is stable across loads (same seed, same spawn
// order). Deployed raiders are folded into MilitaryStrength at capture.
USTRUCT()
struct QRSAVENET_API FQRCampSaveData
{
	GENERATED_BODY()

	UPROPERTY() FName CampId;
	UPROPERTY() int32 Population = 5;
	UPROPERTY() int32 MilitaryStrength = 2;
	UPROPERTY() float Resources = 0.0f;
	UPROPERTY() float Hostility = 0.4f;
	UPROPERTY() float HoursSinceLastRaid = 0.0f;
	UPROPERTY() float HoursSinceLastDefeat = 9999.0f;
	UPROPERTY() int32 SuccessfulRaids = 0;
	UPROPERTY() int32 NextRaidSerial = 1;
	UPROPERTY() int32 LastCreditedSerial = 0;
	UPROPERTY() float PopulationFraction = 0.0f;
	// SaveVersion 16: the camp's leader died in a raid. Older saves: alive.
	UPROPERTY() bool bLeaderDead = false;
	// SaveVersion 16: the camp as a neighbour (AQRFactionCamp). False on an
	// older save: the camp starts where its kind starts (QRCampRules.h).
	UPROPERTY() bool bNeighbour = false;
	UPROPERTY() float Trust = 0.0f;           // towards the player's colony
	UPROPERTY() float QuietHours = 0.0f;      // since somebody last spoke with them
	UPROPERTY() float GateShutHours = 0.0f;   // nobody stands at the gate for this long
	UPROPERTY() int32 GateKeeper = 0;         // how many have stood there before
	// Food, water and medicine in person-days (negative = not counted yet),
	// and the goods they have out, put there on ShelfDay.
	UPROPERTY() float Food = -1.0f;
	UPROPERTY() float Water = -1.0f;
	UPROPERTY() float Medicine = -1.0f;
	UPROPERTY() TArray<FQRItemSaveData> Goods;
	UPROPERTY() int32 ShelfDay = 0;
	UPROPERTY() TMap<FName, int32> Spoils;    // of the goods: taken from us in raids, not bought back yet
	UPROPERTY() float AidToday = 0.0f;        // trust already won today by help
	UPROPERTY() float TradeToday = 0.0f;      // and by trade
	UPROPERTY() bool bMet = false;            // somebody has talked with them
	UPROPERTY() int32 Dealings = 0;           // deals made and gifts taken, ever
	UPROPERTY() bool bFallen = false;         // given up: nobody lives there any more
	UPROPERTY() int32 Leaving = 0;            // reasons to walk out not acted on yet (a bit per QRCamp::Why)
	UPROPERTY() int32 HungerLeft = 0;         // gone from hunger since the last group
	UPROPERTY() float TrainPause = 0.0f;      // hours without new soldiers, after a death at home
	UPROPERTY() float Provoked = 0.0f;        // hours for which they shoot at sight, after an attack
	// The capital's garrison only: what became of Director Imrie
	// (QRCampHome::Fate) and since which day, and whether it still fights.
	UPROPERTY() uint8 ImrieFate = 0;
	UPROPERTY() int32 ImrieDay = 0;
	UPROPERTY() bool bStoodDown = false;
};

// Serializable weapon runtime state (per-equipped weapon on a survivor)
USTRUCT()
struct QRSAVENET_API FQRWeaponSaveData
{
	GENERATED_BODY()

	UPROPERTY() FName WeaponItemId;
	UPROPERTY() int32 CurrentAmmo = 0;
	UPROPERTY() float FoulingFactor = 0.0f;
	UPROPERTY() bool bIsJammed = false;
};

// Serializable inventory snapshot
USTRUCT()
struct QRSAVENET_API FQRInventorySaveData
{
	GENERATED_BODY()

	UPROPERTY() TArray<FQRItemSaveData> Items;
	UPROPERTY() FQRItemSaveData HandSlot;
	UPROPERTY() bool bHasHandSlot = false;              // distinguishes "empty hand slot" from "no save data"
	UPROPERTY() EQRHandsSlotState HandsSlotState = EQRHandsSlotState::Empty;
};

// Serializable leader component state (v1.4 / v1.17)
USTRUCT()
struct QRSAVENET_API FQRLeaderSaveData
{
	GENERATED_BODY()

	// Aptitude axes
	UPROPERTY() float LeadershipAptitude = 5.0f;
	UPROPERTY() float SkillAptitude = 5.0f;
	UPROPERTY() float Composure = 5.0f;

	// Morale
	UPROPERTY() float MoraleIndex = 50.0f;
	UPROPERTY() float MoraleResilience = 30.0f;
	UPROPERTY() float MoraleGradient = 0.0f;
	UPROPERTY() float LeaderXP = 0.0f;
	UPROPERTY() float DefectionRisk = 0.0f;
	UPROPERTY() float MoralCompassVector = 0.0f;

	// Issue escalation pipeline
	UPROPERTY() EQRLeaderIssueState IssueState = EQRLeaderIssueState::None;
	UPROPERTY() float IssueEscalationScore = 0.0f;
	UPROPERTY() float BlockerDurationHours = 0.0f;

	// Camp alignment (8-axis; padded/truncated to current axis count on load)
	UPROPERTY() TArray<float> CampPolicyVector;
	UPROPERTY() float CampAlignmentScore = 0.0f;

	// v6: the stat the live blocker is about (the colony's food item).
	UPROPERTY() FName CurrentBlockerStat;
};

// Save data for a single survivor
USTRUCT()
struct QRSAVENET_API FQRSurvivorSaveData
{
	GENERATED_BODY()

	UPROPERTY() FName SurvivorId;
	UPROPERTY() FText DisplayName;
	UPROPERTY() FVector WorldLocation = FVector::ZeroVector;
	UPROPERTY() float Health = 100.0f;
	UPROPERTY() float Hunger = 80.0f;
	UPROPERTY() float Thirst = 80.0f;
	UPROPERTY() float Fatigue = 100.0f;
	UPROPERTY() EQRNPCRole Role = EQRNPCRole::Unassigned;
	UPROPERTY() float MoraleIndex = 50.0f;
	UPROPERTY() bool bIsAlive = true;
	UPROPERTY() FQRInventorySaveData Inventory;
	UPROPERTY() TMap<EQRNPCRole, float> SkillLevels;
	UPROPERTY() FQRWeaponSaveData EquippedWeapon;    // v1.17: persists weapon fouling/jam/ammo

	// SaveVersion 2: active injuries persist — a fracture survives a reload
	// instead of healing for free, and oxygen/temperature resume where they
	// were instead of resetting to defaults.
	UPROPERTY() TArray<FQRInjury> ActiveInjuries;
	UPROPERTY() float Oxygen = 100.0f;
	UPROPERTY() float CoreTemperature = 37.0f;

	// SaveVersion 16: meals not felt yet, and mg of each food poison in the
	// body (QRFoodRules.h), so a reload is no cure.
	UPROPERTY() TArray<FQRMeal> Meals;
	UPROPERTY() TArray<float> PoisonInBody;
};

// SaveVersion 16: what the people of this world know about one food (UQRFoodLore).
USTRUCT()
struct QRSAVENET_API FQRFoodSaveData
{
	GENERATED_BODY()

	UPROPERTY() FName Food;
	UPROPERTY() uint8 Known = 0;            // QRFood::EKnown
	UPROPERTY() bool  bCookedTried = false;
	UPROPERTY() float BenchHours = 0.0f;    // what a sample on the Research Bench still needs
	UPROPERTY() uint8 Worms = 0;            // parasites raw: 0 not known, 1 none, 2 yes
};

// Save data for a harvestable node (tree, rock, etc.)
USTRUCT()
struct QRSAVENET_API FQRHarvestNodeSaveData
{
	GENERATED_BODY()

	UPROPERTY() FGuid NodeGuid;
	UPROPERTY() float RemainingYield = 1.0f;
	UPROPERTY() float RegrowthTimeHours = 0.0f;
	// SaveVersion 16: strokes of axe or pick since the last yield.
	UPROPERTY() int32 Work = 0;
};

// What a pen, trough or waterer holds besides goods (v16, AQRPenPiece)
USTRUCT()
struct QRSAVENET_API FQRPenSaveData
{
	GENERATED_BODY()

	UPROPERTY() float Filth = 0.0f;           // 0 clean .. 1 foul
	UPROPERTY() float Sickening = 0.0f;       // 1: the next one falls sick
	UPROPERTY() float Litres = 0.0f;          // waterer
	UPROPERTY() float Eaten = 0.0f;           // trough: meals gone from the unit they are at
	UPROPERTY() bool  bBroken = false;
	UPROPERTY() bool  bOpen = false;
	UPROPERTY() TArray<float> Courting;       // days, by QRPen::Beasts row
};

// What a water cask or rain catcher holds, in litres (v16, AQRCampPiece)
USTRUCT()
struct QRSAVENET_API FQRCampPieceSaveData
{
	GENERATED_BODY()

	UPROPERTY() float Clean = 0.0f;
	UPROPERTY() float Raw = 0.0f;
};

// Save data for a placed buildable/station
USTRUCT()
struct QRSAVENET_API FQRBuildableSaveData
{
	GENERATED_BODY()

	UPROPERTY() FGuid BuildableGuid;
	// Absent in older saves. Those pieces use their original mesh pivots.
	UPROPERTY() bool bFramed = false;
	UPROPERTY() bool bDoorOpen = false;
	UPROPERTY() bool bLampOff=false;
	UPROPERTY() float WallProgress=1.f;
	UPROPERTY() float ExposureHours=0.f;
	UPROPERTY() TMap<FName,int32> Salvage;
	UPROPERTY() FName StationTag;
	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() FRotator Rotation = FRotator::ZeroRotator;
	UPROPERTY() float Health = 1.0f;
	UPROPERTY() TArray<FQRItemSaveData> StoredItems;

	// SaveVersion 2: row id into DT_BuildCatalog — what kind of piece this
	// is, so load can respawn the right mesh. Matches UQRBuildPieceTag::PieceId.
	UPROPERTY() FName PieceId;

	// SaveVersion 6: gameplay-piece state (UQRBuildModeComponent::
	// Capture/ApplyPieceState). A depot's contents go in StoredItems above;
	// a farm plot's crop goes here. CropState is EQREarthCropBaseState.
	UPROPERTY() FName CropSeedId;
	UPROPERTY() FName CropYieldId;
	UPROPERTY() float CropGrowthHours = 0.0f;
	UPROPERTY() uint8 CropState = 0;
	UPROPERTY() bool bCropHarvestable = false;

	// SaveVersion 8 (F6-6): a crafting station's queue and its in-flight
	// craft (inputs were already consumed when it started, so dropping it
	// ate them), plus a Research Bench's project. Bench storage goes in
	// StoredItems.
	UPROPERTY() TArray<FName> CraftQueue;
	UPROPERTY() FName CraftRecipeId;
	UPROPERTY() float CraftTimeRemaining = 0.0f;
	UPROPERTY() float CraftTotalTime = 0.0f;
	UPROPERTY() FName ResearchProjectId;

	// SaveVersion 16: fuel left in a station with a fire (seconds of work,
	// QRFuelRules.h). -1 = not recorded (older saves, pieces with no fire):
	// the station keeps what it starts with.
	UPROPERTY() float FuelSeconds = -1.0f;

	// SaveVersion 16: a power piece (QRPowerRules.h). A generator's fuel is
	// FuelSeconds above; these are a battery bank's charge and the switch.
	// Zero / false in older saves, which have no power pieces.
	UPROPERTY() float StoredKWh = 0.0f;
	UPROPERTY() bool bPowerOff = false;

	// SaveVersion 16: the escape craft (QREscape::State): the ship parts
	// bolted in, a bit each; the one that hangs in the frame, 1 to 3, and how
	// far it is bolted in. Zero in older saves, which have no craft.
	UPROPERTY() uint8 ShipPartsIn = 0;
	UPROPERTY() uint8 ShipPartHangs = 0;
	UPROPERTY() float ShipPartWork = 0.0f;

	// SaveVersion 16: how spoiled the food in the pot already was. The roast
	// comes out no fresher than what went in.
	UPROPERTY() float RoastSpoil = 0.0f;

	// SaveVersion 16: what the craft in hand was really paid with, stand-ins
	// included. Cancelling it gives these back. Empty in older saves: then
	// the recipe's own list goes back.
	UPROPERTY() TMap<FName, int32> CraftPaid;

	// SaveVersion 16: what a depot is for (QRDepot::Kind). Zero in older
	// saves: a general store.
	UPROPERTY() uint8 DepotKind = 0;

	// Food stores (v16): how long each raw food on a drying rack has hung
	// there, and how long a cold store stays cold without power (game hours).
	UPROPERTY() TMap<FName, float> DryingHours;
	UPROPERTY() float ColdHours = 0.0f;

	// Workshop (v16): the Inverter Module bolted into a Remnant Printer, and
	// the thing being taken apart at a bench: it has left its owner's pack.
	UPROPERTY() bool bStabilizer = false;
	UPROPERTY() TArray<FQRItemSaveData> WorkItems;

	// Pens, troughs and waterers (v16). A trough's fodder is StoredItems.
	UPROPERTY() FQRPenSaveData Pen;

	// Water casks and rain catchers (v16).
	UPROPERTY() FQRCampPieceSaveData Camp;

	// SaveVersion 16: how worn a power piece or a powered bench is, 0 to 100
	// (QRUpkeepRules.h). Zero in older saves: as good as new.
	UPROPERTY() float MachineWear = 0.0f;
	UPROPERTY() bool bBrokenDown = false;
};

// One codex entry snapshot — mirrors the game module's FQRCodexEntry,
// which can't live here (the game module depends on QRSaveNet, not the
// reverse). Conversion happens in UQRCodexSubsystem::Export/ImportEntries.
USTRUCT()
struct QRSAVENET_API FQRCodexEntrySaveData
{
	GENERATED_BODY()

	UPROPERTY() FName Id;
	UPROPERTY() FName Category;
	UPROPERTY() EQRCodexDiscoveryState State = EQRCodexDiscoveryState::Undiscovered;
	UPROPERTY() FText DisplayName;
	UPROPERTY() FText Description;
	UPROPERTY() int32 SeenCount = 0;
	UPROPERTY() FDateTime FirstSeen;
};

// Research / Tech Node save state
USTRUCT()
struct QRSAVENET_API FQRResearchSaveData
{
	GENERATED_BODY()

	UPROPERTY() TArray<FQRTechNodeRuntime> TechNodeStates;
	UPROPERTY() TArray<FQRMicroResearchRuntime> MicroResearchStates;
	UPROPERTY() TArray<FName> MicroResearchQueue;
	// v16: the three studies the bench proposes, why, and how often the list
	// can still be changed today. Empty = drawn afresh.
	UPROPERTY() TArray<FName> StudyOffers;
	UPROPERTY() TArray<uint8> StudyWhy;
	UPROPERTY() int32 StudyOthersLeft = 1;
	// v8: reference parts the colony has presented at a Research Bench.
	UPROPERTY() TArray<FName> KnownReferenceIds;
	UPROPERTY() TMap<FName, EQRCodexDiscoveryState> CodexStates;
};

// World chunk delta — only stores what changed from worldgen baseline
USTRUCT()
struct QRSAVENET_API FQRChunkDelta
{
	GENERATED_BODY()

	UPROPERTY() FIntVector ChunkCoord = FIntVector::ZeroValue;
	UPROPERTY() TArray<FQRHarvestNodeSaveData> HarvestNodes;
	UPROPERTY() TArray<FQRBuildableSaveData> Buildables;
	UPROPERTY() TArray<FName> DestroyedActorIds;
};

UENUM()
enum class EQRLeaderDuty : uint8 { Office, FieldWork, Escort, Training };

USTRUCT()
struct QRSAVENET_API FQRTeamAura
{
	GENERATED_BODY()
	UPROPERTY() bool bAlternative=false;
	UPROPERTY() int32 Tier=1;
	UPROPERTY() float Value=0.f;
};

USTRUCT()
struct QRSAVENET_API FQRColonistCareer
{
	GENERATED_BODY()
	UPROPERTY() EQRNPCRole Specialty=EQRNPCRole::Unassigned;
	UPROPERTY() TArray<int32> JobXP;
	UPROPERTY() EQRNPCRole DeliveryCredit=EQRNPCRole::Unassigned;
	UPROPERTY() FName DeliveryProduct;
	UPROPERTY() uint8 Focus=0;
	UPROPERTY() FName Bottleneck;
	UPROPERTY() float BlockedHours=0.f;
	UPROPERTY() bool bRecoveryGoal=false;
	UPROPERTY() bool bVeteran=false;
	UPROPERTY() float XP=0.f;
	UPROPERTY() float Skill=0.f;
	UPROPERTY() float Composure=0.f;
	UPROPERTY() FGuid Office;
	UPROPERTY() FGuid Bunk;
	UPROPERTY() EQRLeaderDuty Duty=EQRLeaderDuty::Office;
	UPROPERTY() TArray<FQRTeamAura> Auras;
	UPROPERTY() float ShakenHours=0.f;
	// SaveVersion 16: what it is that shakes them (QRStrainRules.h; 0 with hours
	// left = plainly shaken, as in older saves), since when, and whether they
	// have come through something like it before.
	UPROPERTY() uint8 StrainKind=0;
	UPROPERTY() FString StrainAbout;
	UPROPERTY() bool bProven=false;
	UPROPERTY() int32 Trials=0;
	UPROPERTY() int32 TrainingSlot=INDEX_NONE;
	UPROPERTY() float TrainingHours=0.f;
	UPROPERTY() float CooldownHours=0.f;
	UPROPERTY() FGuid School;
	UPROPERTY() FGuid InstructorOffice;
	UPROPERTY() bool bRollTier=false;
	// Save v16: the working day (QRWorkdayRules.h). An older save starts rested.
	UPROPERTY() float Tiredness=0.f;       // 0 rested .. 100 spent
	UPROPERTY() bool bSpent=false;         // stopped work, resting
	UPROPERTY() FString LastMishap;        // what went wrong last, for their report
	UPROPERTY() float MishapHour=-1.f;     // game hours; negative = never
	// Out hunting beyond the camp until this game hour; 0 = not away.
	UPROPERTY() double HuntBackHour=0.;
	UPROPERTY() float HuntHours=0.f;       // how long that trip is
	// Wants to leave (QRMoraleRules.h): the game hour they go, 0 = no thought
	// of it, below 0 = on the way out; the cause they named; talked round or
	// content until this hour; the last day a player asked them to stay.
	UPROPERTY() double LeaveAtHour=0.;
	UPROPERTY() double StayUntilHour=0.;
	UPROPERTY() uint8 LeaveCause=0;
	UPROPERTY() int32 AskedDay=-1;
	// How many go together with this one, themselves included; 0 = alone.
	UPROPERTY() uint8 LeaveWith=0;
	// Raids they ran from lately, and the game hour of the last (or of the last one forgotten).
	UPROPERTY() uint8 Runs=0;
	UPROPERTY() double RunHour=0.;
	// A player chose this job: no head of department moves them. And the game
	// hour a head last did, 0 = never.
	UPROPERTY() bool bJobFixed=false;
	// SaveVersion 16: what their home is like (QRHome::Grade). Looked at anew
	// all the time; saved so that the first night after loading counts right.
	UPROPERTY() uint8 HomeGrade=1;
	// SaveVersion 16: before this game hour they do not catch camp fever again.
	UPROPERTY() double FeverSafeHour=0.;
	UPROPERTY() double PlacedHour=0.;
};

// One NPC's mid-game snapshot. AQRNPCActor instances aren't level-
// authored so saving the class + location means load can respawn them
// where they walked off to instead of reverting to the spawner ring.
USTRUCT()
struct QRSAVENET_API FQRNPCSaveData
{
	GENERATED_BODY()

	UPROPERTY() FString ActorLabel;          // QR_Village_03_Theo_Beckford etc.
	UPROPERTY() FString NPCClassPath;        // soft path to subclass; resolved on load
	UPROPERTY() FText   DisplayName;
	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() FRotator Rotation = FRotator::ZeroRotator;

	// Brain memory -- so a colonist who'd walked to their work post
	// at the moment of save is still standing there on reload.
	UPROPERTY() FVector HomePosition       = FVector::ZeroVector;
	UPROPERTY() FVector AssignedWorkPost   = FVector::ZeroVector;
	UPROPERTY() FVector AssignedBed        = FVector::ZeroVector;
	UPROPERTY() uint8   BrainState         = 0;   // EQRNPCBrainState

	// SaveVersion 3: colonist job role (EQRNPCRole). Dropping this made
	// every colonist forget their job on reload — the job AI keyed off a
	// role that reset to Unassigned.
	UPROPERTY() uint8   ColonistRole       = 0;
	UPROPERTY() FQRColonistCareer Career;
	UPROPERTY() FQRInventorySaveData WorkPack;

	// SaveVersion 10: villager recruitment. A survivor met but not yet
	// recruited keeps their trust, need and whether it was met. Older
	// saves default to recruited (every colonist was a member then).
	UPROPERTY() bool    bRecruited         = true;
	UPROPERTY() float   Rapport            = 20.0f;
	UPROPERTY() uint8   SurvivorNeed       = 0;   // EQRSurvivorNeed; 0 = re-pick from the name
	UPROPERTY() bool    bNeedMet           = false;

	// SaveVersion 16: this person's own morale (the registry record,
	// without the field overlay). Negative = not saved; they rejoin at
	// the colony average, as every colonist did before v16.
	UPROPERTY() float   Morale             = -1.0f;

	// SaveVersion 16: wounds. Negative = not saved; they come back whole,
	// as every colonist did before v16.
	UPROPERTY() float   Health             = -1.0f;
	UPROPERTY() TArray<FQRInjury> ActiveInjuries;

	// SaveVersion 16: how dirty this farmer's hands are for an Earth crop
	// (0..3, QRCropRules.h) and the game hours a scrub still protects them.
	UPROPERTY() float   CropContam         = 0.0f;
	UPROPERTY() float   WashHours          = 0.0f;

	// SaveVersion 14: the person's look. None = pick a fresh one from the
	// name (older saves); the uniform is not saved, it follows the job.
	UPROPERTY() FName   AppearancePreset;
	UPROPERTY() int32   AppearanceSeed     = 0;
	UPROPERTY() uint8   AppearanceBody     = 0;   // EQRBodyType
};

// One co-op guest's character, kept in the host's save (v16). PlayerKey is
// the unique net id when the platform has a stable one, else the player
// name (rules: QRGuestRoster.h in the game module). Armour, hand, offhand
// and loaded rounds ride in Inventory, as they do for the host.
USTRUCT()
struct QRSAVENET_API FQRGuestSaveData
{
	GENERATED_BODY()

	UPROPERTY() FString PlayerKey;
	UPROPERTY() FQRSurvivorSaveData PlayerData;
	UPROPERTY() FQRInventorySaveData Inventory;
	UPROPERTY() TArray<FName> HotbarSlotItemIds;
	UPROPERTY() TArray<FGuid> HotbarSlotGuids;
	UPROPERTY() int32 HotbarActiveSlot = -1;
	// SaveVersion 16: how this guest looks and is called. False = never chosen here.
	UPROPERTY() bool bLookChosen = false;
	UPROPERTY() FQRCharacterAppearance Look;
	UPROPERTY() FQRPlayerIdentity Identity;
};

// SaveVersion 16: a farm bed's contamination state. The crop is saved
// with the build piece (FQRBuildableSaveData); this sits beside it and is
// matched to the bed by location.
USTRUCT()
struct QRSAVENET_API FQRPlotHygieneSaveData
{
	GENERATED_BODY()
	UPROPERTY() FVector Location = FVector::ZeroVector;
	// Pressure x hours, and hours, over the current grow cycle.
	UPROPERTY() float ExposureSum = 0.f;
	UPROPERTY() float ExposureHours = 0.f;
	UPROPERTY() float FarmerScore = 0.f;
	UPROPERTY() float LimeHours = 0.f;
	UPROPERTY() float CleanWaterHours = 0.f;
	// 0 rain-fed, 1 pool or creek, 2 brine.
	UPROPERTY() uint8 WaterKind = 0;
	// Share of this crop that storms have taken.
	UPROPERTY() float StormLoss = 0.f;
	// A crop nobody knows yet, and one that turned out to be poison.
	UPROPERTY() bool bTrial = false;
	UPROPERTY() bool bDropAfter = false;
};

// SaveVersion 16: the weather. bSet false = an older save, which starts
// with a fresh plan (UQRWeatherComponent::Capture / Restore).
USTRUCT()
struct QRSAVENET_API FQRWeatherSaveData
{
	GENERATED_BODY()
	UPROPERTY() bool bSet = false;
	UPROPERTY() EQRWeatherEvent Now = EQRWeatherEvent::None;
	UPROPERTY() float Strength = 0.f;
	UPROPERTY() float HoursLeft = 0.f;
	UPROPERTY() EQRWeatherEvent Last = EQRWeatherEvent::None;
	UPROPERTY() EQRWeatherEvent Next = EQRWeatherEvent::None;
	UPROPERTY() float NextStrength = 0.f;
	UPROPERTY() float NextLastsHours = 0.f;
	UPROPERTY() float HoursUntilNext = 0.f;
};

// SaveVersion 16: how bold the hunters round the camp have become
// (UQRPredatorDirector). An older save starts with a quiet country.
USTRUCT()
struct QRSAVENET_API FQRPredatorSaveData
{
	GENERATED_BODY()
	UPROPERTY() float Pressure = 0.f;
	UPROPERTY() float Noise = 0.f;
	UPROPERTY() double QuietUntil = 0.0;   // game hours; no visit before
	UPROPERTY() int32 Mornings = 0;        // that began with tracks
	UPROPERTY() FString News;              // for the first person back at the camp
};

// SaveVersion 16: animals killed on one stretch of ground, so a hunted-out
// valley stays quiet until its herds come back (AQRFaunaStreamer).
USTRUCT()
struct QRSAVENET_API FQRFaunaCellSave
{
	GENERATED_BODY()
	UPROPERTY() int32 X = 0;
	UPROPERTY() int32 Y = 0;
	UPROPERTY() uint8 Slot = 0;
	UPROPERTY() uint8 Lost = 0;
	UPROPERTY() double AtHour = 0.0;
	UPROPERTY() uint8 Taken = 0;   // of its elite
};

// SaveVersion 16: a tame or part-tamed animal (UQRMountHusbandryComponent).
// Everything wild is streamed, not saved.
USTRUCT()
struct QRSAVENET_API FQRMountSaveData
{
	GENERATED_BODY()
	UPROPERTY() FName SpeciesId;
	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.0f;
	UPROPERTY() float Health = 0.0f;
	UPROPERTY() float DaysTamed = 0.0f;
	UPROPERTY() bool bIsTamed = false;
	UPROPERTY() float Stress = 0.0f;
	UPROPERTY() float HoursSinceLastCare = 0.0f;
	UPROPERTY() FString MountName;
	UPROPERTY() FString KeeperName;
	// The load of a pack animal.
	UPROPERTY() FQRInventorySaveData Load;
	// Elites: the ground they came from. Z < 0: an ordinary one.
	UPROPERTY() FIntVector EliteGround = FIntVector(0, 0, -1);

	// Life in a pen and with people (QRPenRules.h). Zero in older saves: fed,
	// well, grown, untrained and bare.
	UPROPERTY() float Hunger = 0.0f;
	UPROPERTY() float Thirst = 0.0f;
	UPROPERTY() float Training = 0.0f;
	UPROPERTY() float Grown = 0.0f;
	UPROPERTY() float ProductClock = 0.0f;
	UPROPERTY() float IllHours = 0.0f;
	UPROPERTY() float UnseenHours = 0.0f;
	UPROPERTY() uint8 Waiting = 0;
	UPROPERTY() bool bTreated = false;
	UPROPERTY() bool bYoung = false;
	UPROPERTY() bool bPenned = false;
	UPROPERTY() bool bHobbled = false;
	UPROPERTY() TArray<FName> Gear;
};

// SaveVersion 16: a dead animal with something left to cut off it
// (AQRCarcassBody). Older saves left it behind.
USTRUCT()
struct QRSAVENET_API FQRCarcassSaveData
{
	GENERATED_BODY()
	UPROPERTY() FName SpeciesId;
	UPROPERTY() FVector Location = FVector::ZeroVector;   // the actor's, not the ground
	UPROPERTY() float Yaw = 0.0f;
	UPROPERTY() bool bYoung = false;
	UPROPERTY() float LainSeconds = 0.0f;    // on the world clock, of StaysSeconds
	UPROPERTY() float StaysSeconds = 400.0f;
	UPROPERTY() int32 Herd = 0;
	UPROPERTY() FString Cause;
	UPROPERTY() bool bFlockCame = false;
	UPROPERTY() int32 CutsLeft = 1;
	UPROPERTY() int32 TearsLeft = 0;         // scraps for bare hands
	// What is on it, what is left of that and how much there was.
	UPROPERTY() TArray<FName> Parts;
	UPROPERTY() TArray<int32> Left;
	UPROPERTY() TArray<int32> Whole;
};

// SaveVersion 16: a wild animal milked within the last day, so that its herd
// is not full again whenever it comes back into view.
USTRUCT()
struct QRSAVENET_API FQRMilkedSave
{
	GENERATED_BODY()
	UPROPERTY() int32 Herd = 0;
	UPROPERTY() int32 Member = 0;
	UPROPERTY() double Hour = 0.0;
};

// SaveVersion 16: the herds that move from pasture to pasture. Where each one
// is follows from Days; Met is where people last saw a herd they know.
USTRUCT()
struct QRSAVENET_API FQRHerdMetSave
{
	GENERATED_BODY()
	UPROPERTY() int32 X = 0;
	UPROPERTY() int32 Y = 0;
	UPROPERTY() int32 Slot = 0;
	UPROPERTY() int32 Pasture = 0;
};
USTRUCT()
struct QRSAVENET_API FQRHerdSaveData
{
	GENERATED_BODY()
	UPROPERTY() double Days = -1.0;
	UPROPERTY() int32 Tracked = 0;
	UPROPERTY() TArray<FQRHerdMetSave> Met;
};

// The colony's dog. No name: an older save, or none has been given yet.
USTRUCT()
struct QRSAVENET_API FQRDogSaveData
{
	GENERATED_BODY()
	UPROPERTY() FString Name;
	UPROPERTY() float Health = 1.0f;      // share of its full health
	UPROPERTY() float DownHours = 0.0f;   // game hours it still lies there
	UPROPERTY() bool bStays = false;      // guards Post instead of a person
	UPROPERTY() FVector Place = FVector::ZeroVector;   // where it is
	UPROPERTY() FVector Post = FVector::ZeroVector;    // it may lie knocked down away from it
	UPROPERTY() float Yaw = 0.0f;
};

// SaveVersion 16: a travois or drag sled standing in the world with its
// load (AQRDragSled). One that is being pulled is saved where it is.
USTRUCT()
struct QRSAVENET_API FQRSledSaveData
{
	GENERATED_BODY()
	UPROPERTY() FName ItemId;
	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.0f;
	UPROPERTY() FQRInventorySaveData Load;
};

// Colony-level contracts survive changes of department head. Active and
// completed flags use the existing mission ID lists.
USTRUCT()
struct QRSAVENET_API FQRWorkOrders
{
	GENERATED_BODY()
	UPROPERTY() float TimberDelay=0.f;
	UPROPERTY() float QuarryDelay=0.f;
	UPROPERTY() float TimberFocusHours=0.f;
	UPROPERTY() int32 Logs=0;
	UPROPERTY() int32 Minerals=0;
	UPROPERTY() TArray<FGuid> Walls;
	// SaveVersion 16: what the player wants kept in stock, by QRStock::Good.
	// Empty, as in older saves, = the crew sees to it as before.
	UPROPERTY() TArray<int32> Wishes;
	// Also 16, for the leaders' requests: the last days with a storm, whether
	// it hurt one of the crew, and what anybody has studied ("Hunter.<id>",
	// "Fauna.<id>", "Flora.<id>").
	UPROPERTY() TArray<int32> Storms;
	UPROPERTY() bool StormHurt=false;
	UPROPERTY() TArray<FName> Studied;
};

// One leader directive row's standing with the colony (UQRMissionDirector).
// The row itself is data (DT_LeaderDirectives); this is only what play changed.
USTRUCT()
struct QRSAVENET_API FQRDirectiveSaveData
{
	GENERATED_BODY()
	UPROPERTY() FName Id;
	UPROPERTY() bool bActive=false;
	// Hours the trigger has held with the head at the desk, before issue.
	UPROPERTY() float WaitHours=0.f;
	// Hours before the row may be asked again.
	UPROPERTY() float CooldownHours=0.f;
	// Leader patience left and times it has run out, while active.
	UPROPERTY() float EscalateLeft=0.f;
	UPROPERTY() int32 Escalations=0;
	// Per objective clause: the reading at issue and the best since.
	UPROPERTY() TArray<int32> Start;
	UPROPERTY() TArray<int32> Best;
	// Walls already counted toward a "walls built or repaired" clause.
	UPROPERTY() TArray<FGuid> Counted;
};

// SaveVersion 16: the last undertaking of the Root Cause ending
// (QRRootCauseRules.h, UQRStoryDirector). One site our people hold.
USTRUCT()
struct QRSAVENET_API FQRRootSiteSave
{
	GENERATED_BODY()
	UPROPERTY() FName Site;                // AQRRemnantSite::SiteId
	UPROPERTY() float Grip=0.0f;           // how firmly, 0..100
	UPROPERTY() float Slipped=0.0f;        // hours until it can be taken hold of again
	UPROPERTY() float Door=100.0f;         // what the people there can still take from others
	UPROPERTY() float Thinned=0.0f;        // of the others, towards the next one less
	UPROPERTY() float Next=1.0f;           // hours to the next push
	UPROPERTY() float Open=0.0f;           // hours one still waits for an answer
};

// Somebody who keeps a site, or is on the way there or home.
USTRUCT()
struct QRSAVENET_API FQRRootCrewSave
{
	GENERATED_BODY()
	UPROPERTY() FString Who;               // by name, as scouts are
	UPROPERTY() FName Site;
	UPROPERTY() uint8 Leg=0;               // 0 on the way there, 1 there, 2 on the way home
	UPROPERTY() float Hours=0.0f;          // of the way, still to go
	UPROPERTY() bool bHurt=false;
};

USTRUCT()
struct QRSAVENET_API FQRRootSaveData
{
	GENERATED_BODY()
	UPROPERTY() uint8 Stage=0;             // QRRoot::EStage
	UPROPERTY() uint8 Way=0;               // QRRoot::EWay
	UPROPERTY() float Into=0.0f;           // hours since it began
	UPROPERTY() float Held=0.0f;           // of those, with enough sites held at once
	UPROPERTY() float Short=0.0f;
	UPROPERTY() float Wait=0.0f;           // hours until it can be tried again
	UPROPERTY() int32 Need=1;
	UPROPERTY() int32 Tries=0;             // times it went wrong
	UPROPERTY() int32 Parties=0;           // others who set out because of it
	UPROPERTY() bool bStorm=false;         // it has brought its storm
	UPROPERTY() bool bNothingLeft=false;   // every site was burned out before it was done
	UPROPERTY() FString Why;               // it went wrong last time
	UPROPERTY() TArray<FQRRootSiteSave> Sites;
	UPROPERTY() TArray<FQRRootCrewSave> Crew;
};

// The main questline (UQRStoryDirector). Which missions are finished is
// also in CompletedMissionIds, so a save without this record rejoins the
// story from its world; this adds what cannot be read back from the world.
USTRUCT()
struct QRSAVENET_API FQRStorySaveData
{
	GENERATED_BODY()
	// False in every save from before the story: the director then walks the
	// chain once, silently, to where the world already is.
	UPROPERTY() bool bJoined=false;
	// Missions left out because this world has nothing for them (no camp generated...).
	UPROPERTY() TArray<FName> Skipped;
	// MissionIds and the day each was finished, in step. 0 = before the record began.
	UPROPERTY() TArray<FName> DoneIds;
	UPROPERTY() TArray<int32> DoneDays;
	// Objective lines of the current mission already met (bit per line).
	UPROPERTY() FName LineMission;
	UPROPERTY() int32 LineBits=0;
	// Things finished at a Camp Workbench (MQ_006 counts the first).
	UPROPERTY() int32 BenchCrafts=0;
	// The council's course (QRStory::Ending) and the day it was chosen.
	UPROPERTY() uint8 Ending=0;
	UPROPERTY() int32 CommitDay=0;
	// The dawn after it: the last one judged, and whether one counted.
	UPROPERTY() int32 DawnJudged=0;
	UPROPERTY() bool bDawnHeld=false;
	// What has come of the night before it (QRLastNight::EPart).
	UPROPERTY() uint8 NightParts=0;
	// A beacon was answered. Stays true when it is taken down.
	UPROPERTY() bool bSignalHeard=false;
	// The outcome record, one sentence per entry, as written at the ending.
	UPROPERTY() TArray<FString> Report;
	// The trail to the capital (QRObscuraRules.h): the most of each kind of
	// lead ever held, whether the place was seen (1) and known for what it is
	// (2), and the day of that.
	UPROPERTY() TArray<int32> Trail;
	UPROPERTY() uint8 Obscura=0;
	UPROPERTY() int32 ObscuraDay=0;
	// The last undertaking of the Root Cause ending.
	UPROPERTY() FQRRootSaveData Root;
};

// SaveVersion 16: what a raid cost, as the journal tells it. The same record
// is replicated to guests (UQRColonyBoardComponent::Raids).
USTRUCT(BlueprintType)
struct QRSAVENET_API FQRRaidReport
{
	GENERATED_BODY()

	UPROPERTY() int32 Day=0;
	UPROPERTY() float Hour=0.0f;
	UPROPERTY() FString Title;
	UPROPERTY() TArray<FString> Lines;
	UPROPERTY() TArray<FString> Advice;
	// Something or somebody was lost.
	UPROPERTY() bool bLoss=false;
};

// SaveVersion 16: the colony's defence (UQRDefenceDirector), newest report first.
USTRUCT()
struct QRSAVENET_API FQRDefenceSaveData
{
	GENERATED_BODY()

	UPROPERTY() TArray<FQRRaidReport> Reports;
};

// SaveVersion 16: one of the capital's posts (AQRCapitalOutpost).
USTRUCT()
struct QRSAVENET_API FQRPostSaveData
{
	GENERATED_BODY()
	UPROPERTY() FName Id;
	UPROPERTY() bool bDown=false;          // out of action
	UPROPERTY() int32 GuardsLeft=-1;       // -1 = full strength
	UPROPERTY() float Relief=0.0f;         // hours towards the next guard
	UPROPERTY() float Work=0.0f;           // 0..1 of the job done
	UPROPERTY() bool bBossGone=false;      // whoever commanded it is dead or taken
	UPROPERTY() bool bEmpty=false;         // the capital has nobody there yet
	UPROPERTY() bool bBurned=false;        // and never will again
	UPROPERTY() bool bWasDown=false;       // the story counts a post once, held again or not
	UPROPERTY() float LostHours=0.0f;      // since it was put out of action
};

// SaveVersion 16: a camp that other camps founded (UQRCampMoves). Its numbers
// are in FactionCamps under the same id.
USTRUCT()
struct QRSAVENET_API FQRFoundedCampSaveData
{
	GENERATED_BODY()
	UPROPERTY() FName CampId;
	UPROPERTY() FVector Location=FVector::ZeroVector;
	UPROPERTY() float Yaw=0.0f;
	UPROPERTY() uint8 Kind=0;              // QRCamp::Kind
	UPROPERTY() float Leadership=5.0f;
};

USTRUCT()
struct QRSAVENET_API FQRCampMovesSaveData
{
	GENERATED_BODY()
	UPROPERTY() TArray<FQRFoundedCampSaveData> Founded;
	// How long each camp has been hungry, and crowded; when it last moved.
	UPROPERTY() TMap<FName,float> Hungry;
	UPROPERTY() TMap<FName,float> Crowded;
	UPROPERTY() TMap<FName,double> Moved;
	UPROPERTY() double LastHour=-1.0e6;    // the last move anywhere
	UPROPERTY() float Budget=0.0f;         // what the capital has put by for its posts, in days
	UPROPERTY() int32 Splits=0;            // second places founded so far
	UPROPERTY() bool bRaidersSplit=false;  // one of them by raiders
};

// SaveVersion 16: one errand that is running (QRMissionErrand). Which one it
// is and what it asks for stands in its table; this is who, where and how far.
USTRUCT()
struct QRSAVENET_API FQRErrandSaveData
{
	GENERATED_BODY()

	UPROPERTY() FName   Id;
	UPROPERTY() uint8   Step = 0;          // QRMissionErrand::EStep
	UPROPERTY() int32   Way = -1;          // the answer that was chosen
	UPROPERTY() int32   Roll = 0;          // 0..99, thrown when it began
	UPROPERTY() float   Hours = 0.0f;      // since it began
	UPROPERTY() float   StepHours = 0.0f;  // since this step began
	UPROPERTY() FString Subject;           // who it is about
	UPROPERTY() FString Teller;            // who of the camp tells it
	UPROPERTY() FName   CampId;            // another camp it is about
	UPROPERTY() FName   FoeId;             // a contract: the raiders or the third camp in it
	UPROPERTY() FVector Place = FVector::ZeroVector;
	UPROPERTY() FString PlaceName;
	UPROPERTY() FVector Where = FVector::ZeroVector;   // the person, animal or damage
	UPROPERTY() FString What;
	UPROPERTY() int32   Number = 0;
	UPROPERTY() FName   Item;              // a repeatable mission: the id its goal names
	UPROPERTY() FString Purpose;           // and what that is for, in words
	UPROPERTY() int32   Beside = 0;        // tasks they finished with a player near
	UPROPERTY() TArray<FVector> Spots;     // the things out there that belong to it
	UPROPERTY() int32   Used = 0;          // bit per spot
	UPROPERTY() bool    bBack = false;
	UPROPERTY() bool    bAnimalDead = false;   // the one that came with it
	UPROPERTY() float   Quiet = 0.0f;      // seconds
	UPROPERTY() int32   Evenings = 0;
	UPROPERTY() int32   LastEvening = -1;  // day number
	UPROPERTY() TArray<FString> Asked;
	UPROPERTY() float   Held = 0.0f;       // hours everything else has been in order
	UPROPERTY() TArray<int32> Best;        // per clause of this step
	UPROPERTY() TArray<int32> Start;
};

USTRUCT()
struct QRSAVENET_API FQRErrandPastSaveData
{
	GENERATED_BODY()

	UPROPERTY() FName  Id;
	UPROPERTY() int32  Times = 0;
	UPROPERTY() double EndedHour = 0.0;    // AQRGameMode::GetTotalGameHours
};

// SaveVersion 16: what was agreed with another camp for good (QRContract::Pact).
USTRUCT()
struct QRSAVENET_API FQRPactSaveData
{
	GENERATED_BODY()

	UPROPERTY() FName  CampId;
	UPROPERTY() uint8  Kind = 0;               // QRContract::Pact
	UPROPERTY() double LastHour = -1000.0;     // the bell rang, somebody crossed the lights
};

// SaveVersion 16: the side quests (UQRMissionQuests).
USTRUCT()
struct QRSAVENET_API FQRQuestSaveData
{
	GENERATED_BODY()

	UPROPERTY() TArray<FQRErrandSaveData>     Open;
	UPROPERTY() TArray<FQRErrandPastSaveData> Past;
	UPROPERTY() int32  LastSort = -1;          // QRQuest::Sort
	UPROPERTY() double LastBeganHour = -1000.0;
	UPROPERTY() TArray<int32> PlacesUsed;      // no place carries the same quest twice
	UPROPERTY() TMap<FString, float> Lifts;    // who rests how much above the common mood
	// The repeatable missions (QRMissionTaskRules.h): the last one, and what
	// the last few were about, so that nothing comes twice running.
	UPROPERTY() FName  LastTask;
	UPROPERTY() double LastTaskHour = -1000.0;
	UPROPERTY() TArray<FName>   TaskAbout;     // newest last
	UPROPERTY() TArray<FVector> Roads;         // where the ways with a light half way lead
	// The contracts of the other camps (QRContractRules.h).
	UPROPERTY() double LastContractHour = -1000.0;
	UPROPERTY() TMap<FName, double>     CampRests;   // when each camp's last one ended
	UPROPERTY() TArray<FQRPactSaveData> Pacts;
};

// SaveVersion 16: one cave (AQRCave). A cave without a row is as the world
// made it. How its rooms lie comes from the seed.
USTRUCT()
struct QRSAVENET_API FQRCaveSaveData
{
	GENERATED_BODY()
	UPROPERTY() FName Id;                  // "Cave_00" on
	UPROPERTY() TArray<float> Strain;      // by room, 0 to 100
	UPROPERTY() uint8 Frames=0;            // one bit for each that stands
	UPROPERTY() uint8 Blocked=0;           // one bit for each room whose way is shut
	UPROPERTY() TArray<uint8> LeftToDig;   // by room, what is left of the fallen rock
	UPROPERTY() double QuietUntil=0.0;     // total game hours: nothing lives there until then
	UPROPERTY() double LastHours=-1.0;
};

// SaveVersion 16: one Remnant site (AQRRemnantSite). A site without a row is
// asleep and nobody has touched it.
USTRUCT()
struct QRSAVENET_API FQRRemnantSaveData
{
	GENERATED_BODY()
	UPROPERTY() FName Id;                  // "Remnant_00" to "Remnant_03"
	UPROPERTY() uint8 Wake=0;              // EQRRemnantWakeState
	UPROPERTY() float Level=0.0f;          // 0..100, what moves the state
	UPROPERTY() float OverLeft=0.0f;       // seconds of an overclock still to come
	UPROPERTY() float SpentHours=0.0f;     // until it can overclock again
	UPROPERTY() double LastHours=-1.0;     // total game hours up to which it was run
	UPROPERTY() uint8 Taken=0;             // one bit per spot (QRRemnant::ESpot)
	UPROPERTY() uint8 Fed=0;               // the same: slabs that were given power
	UPROPERTY() uint8 Words=0;             // most language fragments ever read there at once
	UPROPERTY() double SpokenHours=-1000.0;
	UPROPERTY() float EyeHealth=0.0f;      // 0 = whole
	UPROPERTY() double EyeBlindUntil=0.0;  // total game hours
	UPROPERTY() uint8 Hold=0;              // QRRemnant::EHold
	// Whose people hold it, or want it back, and what comes next.
	UPROPERTY() FName HolderCamp;
	UPROPERTY() FString HolderName;
	UPROPERTY() int32 Guards=0;            // of the garrison, still alive
	UPROPERTY() int32 GuardsFull=0;
	UPROPERTY() float Relief=0.0f;         // hours towards the next guard
	UPROPERTY() float ClockHours=0.0f;     // until somebody comes for it (QRRemnant::FClock)
	UPROPERTY() int32 ClockTimes=0;
	UPROPERTY() bool bWarned=false;
	UPROPERTY() int32 Party=0;             // of theirs, there to take it
	UPROPERTY() float PartyHours=0.0f;     // for so long
	UPROPERTY() bool bCore=false;          // in the relay
	UPROPERTY() bool bStabilizer=false;
	UPROPERTY() uint8 Tray=0;              // things waiting in it
	UPROPERTY() float TrayHours=0.0f;      // towards the next
	UPROPERTY() bool bPapers=false;        // the garrison's chest is still full
	UPROPERTY() bool bBossGone=false;      // whoever commanded this garrison is dead or taken
	UPROPERTY() bool bBurning=false;       // its heart is cut: it blows when the overclock ends
	UPROPERTY() TArray<int32> Tally;       // what happened there, by QRRemnant::ETally
	UPROPERTY() uint8 RootPart=0;          // in the relay, for the last undertaking: QRRoot::EWay it is for
};

// SaveVersion 16: a wreck others have been at (QRDaysPass.h).
USTRUCT()
struct QRSAVENET_API FQRPickedSaveData
{
	GENERATED_BODY()
	UPROPERTY() FGuid Wreck;
	UPROPERTY() FVector Place=FVector::ZeroVector;
	UPROPERTY() int32 Taken=0;             // things
	UPROPERTY() bool bTold=false;          // a player came and saw it
};

// SaveVersion 16: somebody who gave up, or was locked up (UQRCaptiveDirector).
USTRUCT()
struct QRSAVENET_API FQRCaptiveSaveData
{
	GENERATED_BODY()
	UPROPERTY() FGuid Id;
	UPROPERTY() uint8 Who=0;               // QRCaptive::Who
	UPROPERTY() uint8 State=0;             // QRCaptive::State
	UPROPERTY() FString Called;
	UPROPERTY() FName CampId;              // whose they were; none = nobody's camp
	UPROPERTY() FString CampName;
	UPROPERTY() bool bCapital=false;       // one of the Concordat's
	UPROPERTY() uint8 Tier=0;              // EQRRaidExperienceTier
	UPROPERTY() FVector At=FVector::ZeroVector;
	UPROPERTY() float Health=1.0f;         // share of full
	UPROPERTY() float Trust=0.0f;
	UPROPERTY() int32 Look=1;              // seed of their face
	UPROPERTY() uint8 Body=0;              // EQRBodyType
	UPROPERTY() uint8 Kit=0;               // EQRNPCUniform
	UPROPERTY() int32 AskedDay=-1;         // last asked something
	UPROPERTY() int32 HeldDays=0;
	UPROPERTY() bool bCounted=false;       // their camp counts as leaderless
};

USTRUCT()
struct QRSAVENET_API FQRCaptivesSaveData
{
	GENERATED_BODY()
	UPROPERTY() TArray<FQRCaptiveSaveData> People;
	UPROPERTY() int32 Leads=0;             // to the capital, from prisoners
	UPROPERTY() int32 Taken=0;             // how many ever gave up
	UPROPERTY() int32 Won=0;               // and joined us
	UPROPERTY() int32 Freed=0;             // brought home from a cell
};

// SaveVersion 16: rounds between two depots (UQRRouteDirector). The goods are
// in the pack, on the sled and on the animal, which are saved by themselves.
USTRUCT()
struct QRSAVENET_API FQRRouteSaveData
{
	GENERATED_BODY()
	UPROPERTY() int32 Id=0;
	UPROPERTY() FVector From=FVector::ZeroVector;
	UPROPERTY() FVector To=FVector::ZeroVector;
	UPROPERTY() FString Who;               // empty = whoever is free
	UPROPERTY() bool bAnybody=true;        // a different porter may take the next round
	UPROPERTY() uint8 Takes=255;           // QRDepot::Kind there, 255 = nothing
	UPROPERTY() uint8 Brings=255;          // and back
	UPROPERTY() uint8 With=0;              // QRRoute::EWith
	UPROPERTY() uint8 Step=0;              // QRRoute::EStep
	UPROPERTY() float TroubleAt=-1.0f;     // share of this leg where robbers wait
	UPROPERTY() double NextHour=0.0;       // game hours: the next round not before this
	UPROPERTY() bool bEnds=false;          // over once they are home
	UPROPERTY() int32 Rounds=0;
	UPROPERTY() float LastKg=0.0f;         // brought home by the last round
	UPROPERTY() int32 Robberies=0;
};

USTRUCT()
struct QRSAVENET_API FQRRoutesSaveData
{
	GENERATED_BODY()
	UPROPERTY() TArray<FQRRouteSaveData> Routes;
	UPROPERTY() int32 Serial=0;
};

// SaveVersion 16: people who left another camp and ask to be let into the
// player's (UQRNeighbourDirector). One group at a time.
USTRUCT()
struct QRSAVENET_API FQRNeighbourSaveData
{
	GENERATED_BODY()
	UPROPERTY() int32 Count=0;             // how many of them are left; 0 = no group
	UPROPERTY() FName FromCamp;
	UPROPERTY() uint8 Reason=0;            // QRCamp::Why
	UPROPERTY() float HoursToArrive=0.0f;  // more than 0 = still on the way
	UPROPERTY() float HoursWaiting=0.0f;   // at the edge of the camp
	UPROPERTY() float HoursSince=9999.0f;  // since the last group set out
	UPROPERTY() int32 Groups=0;            // reached the colony so far (also their dice)
	UPROPERTY() int32 Answered=0;          // of those, taken in, sent away or gone
	UPROPERTY() int32 TakenIn=0;           // people
	UPROPERTY() int32 SentAway=0;
	// Those of the group who once lived in the colony, as they were (UQRLegacyDirector).
	UPROPERTY() TArray<FQRNPCSaveData> Known;
	// The posts round the capital. One this has no row for is as worldgen made it.
	UPROPERTY() TArray<FQRPostSaveData> Posts;
	// Director Imrie (QRImrieRules.h).
	UPROPERTY() float CapitalAnger=0.0f;
	UPROPERTY() float CapitalSince=0.0f;   // hours since his own guard set out
	UPROPERTY() float CapitalQuiet=0.0f;
	UPROPERTY() float CapitalBefore=0.0f;
	UPROPERTY() float CapitalNotice=0.0f;
	UPROPERTY() uint8 CapitalTold=0;
	UPROPERTY() int32 CapitalStudies=-1;   // -1 = not counted yet
	// Wrecks others went through (QRScavengedRules.h).
	UPROPERTY() TArray<FQRPickedSaveData> Picked;
	UPROPERTY() float PickHours=0.0f;
};

// SaveVersion 16: a camp made by people who left this colony together
// (UQRLegacyDirector). Its stores, trust and head count are in FactionCamps
// under the same id; this is what only our own people have.
USTRUCT()
struct QRSAVENET_API FQRBreakawaySaveData
{
	GENERATED_BODY()
	UPROPERTY() FName CampId;
	UPROPERTY() FVector Location=FVector::ZeroVector;
	UPROPERTY() float Yaw=0.0f;
	UPROPERTY() FString Founder;           // who spoke for them
	UPROPERTY() uint8 Cause=0;             // QRMorale::Cause: what they left over
	UPROPERTY() double LeftAtHour=0.0;
	UPROPERTY() float StandsIn=0.0f;       // hours until the camp is up
	UPROPERTY() float PartingTrust=0.0f;   // how they thought of us when they went
	UPROPERTY() float RightHours=0.0f;     // how long it has been put right at home
	UPROPERTY() double AskAgainHour=0.0;   // no asking before this
	UPROPERTY() int32 Refused=0;           // times they asked to come back and were sent away
	UPROPERTY() bool bOver=false;          // nobody of ours lives there any more
	UPROPERTY() TArray<FQRNPCSaveData> People;  // as they were when they left
};

// SaveVersion 16: people who go together, and what is left when nobody is.
USTRUCT()
struct QRSAVENET_API FQRLegacySaveData
{
	GENERATED_BODY()
	// The group that is forming (QRLegacy::FTrouble). Who belongs to it is in
	// each one's Career.LeaveWith.
	UPROPERTY() uint8 Cause=0;
	UPROPERTY() float Brewing=0.0f;
	UPROPERTY() double GoAtHour=0.0;
	UPROPERTY() double QuietUntilHour=0.0;
	UPROPERTY() uint8 Told=0;
	UPROPERTY() FString Speaker;
	UPROPERTY() int32 Asked=0;             // how many of them a player has asked to stay
	UPROPERTY() int32 Groups=0;            // how many have gone, ever
	UPROPERTY() TArray<FQRBreakawaySaveData> Camps;
	UPROPERTY() double RaidSeenHour=-1.0;  // the last raid report that was read, game hours

	// The colony's life (QRLegacy::FLife).
	UPROPERTY() int32 Most=0;              // most people at once
	UPROPERTY() float EmptyHours=0.0f;
	UPROPERTY() bool bOver=false;
	UPROPERTY() int32 EndDay=0;            // the day it last ended, 0 = never
	UPROPERTY() int32 Ends=0;
	UPROPERTY() float LonelyHours=0.0f;    // since then, towards somebody coming
	UPROPERTY() TArray<FString> Page;      // what remained
	UPROPERTY() TArray<FString> Dead;      // names, in order
	UPROPERTY() TArray<FString> Gone;      // of those who left, in order
	UPROPERTY() int32 GoneMore=0;          // left, past the list
};

// SaveVersion 16: how the crew lives (UQRCampLife). The defaults are an older
// save: the wreck's water tank is then found full, so no camp starts dry.
USTRUCT()
struct QRSAVENET_API FQRCampLifeSaveData
{
	GENERATED_BODY()
	UPROPERTY() bool bTankKnown=false;
	UPROPERTY() float Tank=0.0f;           // litres left in the wreck
	UPROPERTY() float DryDays=0.0f;
	UPROPERTY() TArray<FVector> Shores;    // where they fetch water
	UPROPERTY() int32 MostPlayers=1;       // at once, so far: decides how many starters stay
	UPROPERTY() double FeverQuiet=0.;      // game hour; no camp fever starts before it
	UPROPERTY() int32 Served=0;            // so many of Legacy.Dead have had their service
	UPROPERTY() TArray<FGuid> FoundAt;     // wrecks where somebody waited, found or not
};

// Top-level save game structure
USTRUCT()
struct QRSAVENET_API FQRGameSaveData
{
	GENERATED_BODY()

	// Incremented whenever the save layout changes (see UQRSaveGameSystem::MigrateToCurrentVersion)
	UPROPERTY() int32 SaveVersion = 0;

	// Save slot metadata
	UPROPERTY() FString SaveSlotName;
	UPROPERTY() FDateTime SaveTimestamp;
	UPROPERTY() int32 WorldSeed = 0;
	UPROPERTY() double WorldTimeSeconds = 0.0;   // older saves hold a float; it converts
	UPROPERTY() int32 DayNumber = 0;
	// v16: for the list of saves. Older saves know neither.
	UPROPERTY() float HourOfDay = -1.0f;
	UPROPERTY() FString Place;

	// Player data
	UPROPERTY() FQRSurvivorSaveData PlayerData;
	UPROPERTY() FQRInventorySaveData PlayerInventory;

	// Player identity (name, pronouns, voice profile reference). Defaulted
	// by UQRPronounLibrary::MakeDefaultIdentity for legacy saves.
	UPROPERTY() FQRPlayerIdentity PlayerIdentity;

	// Player character appearance (body sliders, face shape, skin / hair /
	// eye colors, hair / facial-hair indices). Defaulted by
	// UQRCharacterCustomizationLibrary::MakeDefaultAppearance for legacy
	// saves. Decoupled from PlayerIdentity so body type and pronouns stay
	// orthogonal — a Feminine-bodied character with He pronouns is valid.
	UPROPERTY() FQRCharacterAppearance PlayerAppearance;
	// SaveVersion 16: the look and the identity above are only filled since then.
	// False = an older file: the look then comes from the player's own settings.
	UPROPERTY() bool bPlayerLookChosen = false;

	// Colony data
	UPROPERTY() TArray<FQRSurvivorSaveData> SurvivorData;
	UPROPERTY() FQRResearchSaveData ResearchData;
	UPROPERTY() TArray<FQRBuildableSaveData> ColonyBuildables;
	UPROPERTY() float ColonyMorale = 50.0f;
	UPROPERTY() float LeadershipInstability=0.f;
	UPROPERTY() EQREndingPath EndingPath = EQREndingPath::None;

	// Leader state per leader type (keyed by EQRLeaderType cast to uint8 for TMap serialization)
	UPROPERTY() TMap<uint8, FQRLeaderSaveData> LeaderStates;

	// Quest/Mission data
	UPROPERTY() TArray<FName> CompletedMissionIds;
	UPROPERTY() TArray<FName> ActiveMissionIds;
	UPROPERTY() FQRWorkOrders WorkOrders;
	UPROPERTY() TArray<FQRDirectiveSaveData> Directives;
	// Main questline. Unreleased v16 field: the default is a save from before the story.
	UPROPERTY() FQRStorySaveData Story;
	UPROPERTY() FQRNeighbourSaveData Neighbours;
	UPROPERTY() FQRLegacySaveData Legacy;
	UPROPERTY() FQRCaptivesSaveData Captives;
	UPROPERTY() FQRRoutesSaveData Routes;
	UPROPERTY() FQRCampMovesSaveData CampMoves;
	UPROPERTY() FQRCampLifeSaveData CampLife;
	UPROPERTY() FQRDefenceSaveData Defence;
	UPROPERTY() FQRQuestSaveData Quests;

	// SaveVersion 16: contamination on each farm bed (empty = clean beds).
	UPROPERTY() TArray<FQRPlotHygieneSaveData> PlotHygiene;

	// SaveVersion 16: hunted ground, and the animals the player keeps.
	UPROPERTY() TArray<FQRFaunaCellSave> FaunaCells;
	UPROPERTY() TArray<FQRMountSaveData> TamedMounts;
	UPROPERTY() TArray<FQRMilkedSave> Milked;
	UPROPERTY() TArray<FQRCarcassSaveData> Carcasses;
	UPROPERTY() FQRHerdSaveData Herds;
	UPROPERTY() FQRDogSaveData Dog;

	// SaveVersion 16: hauling sleds and what is on them. Empty on older saves.
	UPROPERTY() TArray<FQRSledSaveData> Sleds;

	// SaveVersion 16: everybody's map, the map board, and scouts who are
	// out. Older saves start with blank sheets.
	UPROPERTY() FQRMapSaveData Map;

	// SaveVersion 16: the storm that is on and the one that comes next.
	UPROPERTY() FQRWeatherSaveData Weather;
	UPROPERTY() FQRPredatorSaveData Predators;

	// SaveVersion 16: the state of the Remnant sites and what was taken from
	// them. Older saves: every site is asleep and whole.
	UPROPERTY() TArray<FQRRemnantSaveData> Remnants;

	// v16: caves (AQRCave): how loose each roof is, frames, fallen rock.
	UPROPERTY() TArray<FQRCaveSaveData> Caves;

	// SaveVersion 2: the mission director's live instances (template id →
	// current progress), so in-flight procedural missions resume mid-count.
	UPROPERTY() TMap<FName, int32> DirectorMissionProgress;

	// SaveVersion 8 (F6-9): each live mission's target and quantity. A
	// leader directive patches the template's target (the food it asks
	// for), so restarting from the template alone lost it on load.
	UPROPERTY() TMap<FName, FName> DirectorMissionTargets;
	UPROPERTY() TMap<FName, int32> DirectorMissionQuantities;

	// SaveVersion 16: game hours each live mission has been on the board,
	// so a reload doesn't restart its expiry clock.
	UPROPERTY() TMap<FName, float> DirectorMissionAgeHours;

	// World delta
	UPROPERTY() TArray<FQRChunkDelta> ChunkDeltas;

	// Loot persistence — GUIDs of containers the player has already looted.
	// UQRLootedRegistry exports/imports this set on save / load so emptied
	// containers stay empty across reloads.
	UPROPERTY() TArray<FGuid> LootedContainerIds;

	// SaveVersion 2: full codex (SeenCount / FirstSeen / per-entry state).
	// The research component's CodexStates map only carries discovery
	// states; this is the K-key codex widget's data.
	UPROPERTY() TArray<FQRCodexEntrySaveData> CodexEntries;

	// SaveVersion 2: every brain-carrying AQRNPCActor in the world. Lets
	// a saved village survive reload with each colonist where they walked
	// to, not back at the spawner ring.
	UPROPERTY() TArray<FQRNPCSaveData> NPCActors;

	// Faction data
	UPROPERTY() TMap<FName, float> FactionTrustScores;

	// SaveVersion 3: hotbar bindings — per-slot item ids (None = empty
	// slot) + the active slot index. Captured/applied by AQRGameMode
	// directly: UQRHotbarComponent lives in the game module, which
	// QRSaveNet cannot reference, so this is the documented exception to
	// the everything-in-FQRSaveSnapshot rule.
	UPROPERTY() TArray<FName> HotbarSlotItemIds;
	UPROPERTY() int32 HotbarActiveSlot = -1;

	// SaveVersion 15: the exact item each hotbar slot points at
	// (UQRItemInstance::InstanceGuid, parallel to HotbarSlotItemIds;
	// invalid = empty). Two axes or two water skins come back on the
	// slots they were on, with their own wear. Older saves match by id.
	UPROPERTY() TArray<FGuid> HotbarSlotGuids;

	// SaveVersion 4: ground items. Captured/applied by AQRGameMode (the
	// AQRWorldItem actor is game-module) -- same documented exception as
	// the hotbar. Without this, wreck loot either re-scattered on every
	// load or (once that was fixed) vanished if not yet picked up.
	UPROPERTY() TArray<FQRWorldItemSaveData> WorldItems;
	// True when WorldItems was captured (v4+). A v3 save deserializes this
	// as false, so the loader can tell "no ground items" from "never saved
	// ground items" and keep the world's freshly scattered loot.
	UPROPERTY() bool bWorldItemsCaptured = false;

	// SaveVersion 4: the generated world's size. 0 = not recorded (v3):
	// the game mode's bootstrap size is used.
	UPROPERTY() float WorldMapSizeKm = 0.0f;
	UPROPERTY() float WorldCellSizeMeters = 0.0f;

	// SaveVersion 5: faction camp sims. Without this every load reset
	// every camp to Pop 5 / Mil 2 / Hostility 0.4, so most camps could
	// never build up to a first raid inside one session.
	UPROPERTY() TArray<FQRCampSaveData> FactionCamps;

	// SaveVersion 6: the colony's starter infrastructure (storage depot,
	// farm plots, weapon rack) has been placed. A v5 save reads false, so
	// the loader adds it once to an older village; v6 saves always carry
	// true, so a depot the player later removes stays removed.
	UPROPERTY() bool bColonyInfraSeeded = false;

	// SaveVersion 7: the worldgen algorithm version the world was built
	// with (UQRWorldGenSubsystem::WorldGenVersion). A v6-and-older save
	// reads 0 = legacy worldgen, so it rebuilds the exact world it was
	// played on.
	UPROPERTY() int32 WorldGenVersion = 0;

	// SaveVersion 7: remnant site id → total game hours at its last
	// Study (AQRRemnantSite::LastStudyGameHour). Keeps the once-a-day
	// cooldown across quit-and-resume.
	UPROPERTY() TMap<FName, float> RemnantLastStudyHours;

	// SaveVersion 8: the starter Camp Workbench has been placed. A v7 save
	// reads false, so the loader adds the bench once (crafting needs a
	// station since slice 6); v8 saves always carry true.
	UPROPERTY() bool bStarterWorkbenchSeeded = false;

	// SaveVersion 9: survival (false) or creative (true). Creative = free
	// ammo + the item browser. Pre-v9 saves migrate to true: they were all
	// played with free ammo and the browser.
	UPROPERTY() bool bCreativeMode = false;

	// v16: how hard the world is, QRDifficulty::ELevel. Older files are Normal.
	UPROPERTY() uint8 Difficulty = 1;

	// v16: co-op guests' characters, one record each. The host's own
	// character stays in PlayerData / PlayerInventory above. Guests who are
	// offline at save time keep the record from when they left.
	UPROPERTY() TArray<FQRGuestSaveData> GuestPlayers;

	// v16: what people have found out about eating the wild things of this
	// world. Which of them are poisonous comes from the seed and isn't saved.
	UPROPERTY() TArray<FQRFoodSaveData> FoodKnowledge;
};
