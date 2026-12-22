#include "Wildlife/QRWildlife_Elites.h"
#include "QRGameMode.h"
#include "QRMountHusbandryComponent.h"
#include "QRWildlifeAIController.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"

FQREliteKind FQREliteKind::Of(FName Parent)
{
	// In the order of QRElites::Kinds.
	UClass* const Classes[] = {
		AQRWildlife_PillarbackTitan::StaticClass(),
		AQRWildlife_SutureWispPrime::StaticClass(),
		AQRWildlife_RipperGalepack::StaticClass(),
		AQRWildlife_DiggerSapper::StaticClass(),
		AQRWildlife_CourserStormline::StaticClass(),
		AQRWildlife_DrayBastion::StaticClass(),
	};
	static_assert(UE_ARRAY_COUNT(Classes) == QRElites::Count, "one class per elite kind");
	FQREliteKind Out;
	for (int32 I = 0; I < QRElites::Count; ++I)
	{
		if (Parent != FName(UTF8_TO_TCHAR(QRElites::Kinds[I].Parent))) continue;
		Out.Rules = &QRElites::Kinds[I];
		Out.Cls = Classes[I];
		break;
	}
	return Out;
}

namespace QREliteStats
{
	// More of the same from a bigger body.
	static void Bigger(TArray<FQRWildlifeDrop>& Drops, float Times)
	{
		for (FQRWildlifeDrop& D : Drops)
		{
			D.MinQuantity = FMath::RoundToInt32(D.MinQuantity * Times);
			D.MaxQuantity = FMath::RoundToInt32(D.MaxQuantity * Times);
		}
	}
	// The Proof Token: something it had swallowed or grown around.
	static void Token(TArray<FQRWildlifeDrop>& Drops, int32 Group)
	{
		Drops.Add({ FName("LDR_PROOF_TOKEN"), 1, 1, float(QRElites::TokenChance(Group)) });
	}
}

// ── Pillarback Titan ───────────────────────────────────────────

AQRWildlife_PillarbackTitan::AQRWildlife_PillarbackTitan()
{
	BodyOfSpecies      = SpeciesId;
	SpeciesId          = FName("ANI_PILLARBACK_TITAN");
	SpeciesDisplayName = FText::FromString("Pillarback Titan");
	MaxHealth          = 1415.0f;                    // bible 920 against the Hauler's 520
	MassKg             = 4600.0f;
	MoveSpeedCharge    = 430.0f;                     // faster than a walk, slower than a sprint
	NoiseFactor        = 1.0f;                       // bible 0.45 against 0.35
	BodyLengthMeters   = 12.5f;
	BodyHeightMeters   = 6.9f;
	AttackDamage       = 70.0f;
	AttackRange        = 620.0f;
	AttackIntervalSeconds = 3.0f;
	StompDamageRadius  = 950.0f;
	StompDamage        = 75.0f;
	CarcassDespawnHours = 6.5f;                      // bible: spoils in 8 h, the Hauler in 10
	QREliteStats::Bigger(DeathDrops, 1.7f);          // bible meat 160 against 95, hide 44 against 26
	QREliteStats::Token(DeathDrops, 1);
	SkinTint  = FLinearColor(0.62f, 0.55f, 0.47f);
	SkinGlow  = FLinearColor(0.10f, 0.045f, 0.006f);
	SightLine = FText::FromString("A Pillarback, far bigger than the others. Its back glows. It has seen you, and it isn't moving away.");

	Heat = CreateDefaultSubobject<UPointLightComponent>(TEXT("Heat"));
	Heat->SetupAttachment(RootComponent);
	Heat->SetRelativeLocation(FVector(-120.0f, 0.0f, 300.0f));
	Heat->Intensity = 6000.0f;
	Heat->LightColor = FColor(255, 150, 50);
	Heat->AttenuationRadius = 1400.0f;
	Heat->CastShadows = false;
}

bool AQRWildlife_PillarbackTitan::ToleratesPerson(const APawn* Person, bool bHurtByThem) const
{
	return !bHurtByThem && Person &&
		FVector::Dist2D(Person->GetActorLocation(), GetActorLocation()) > QRElites::TitanAngerCm;
}

void AQRWildlife_PillarbackTitan::OnThreatDetected_Implementation(AActor* Threat)
{
	if (!Threat) return;
	const bool bHurt = HealthSeen > 0.0f && CurrentHealth < HealthSeen - 0.5f;
	HealthSeen = CurrentHealth;
	// Beaten down to its last third it leaves like any other animal.
	if (AIState == EQRWildlifeAIState::Fleeing_Injured) return;
	const double Gap = FVector::Dist2D(Threat->GetActorLocation(), GetActorLocation());
	if (!bHurt && Gap > QRElites::TitanAngerCm) return;
	if (AIState != EQRWildlifeAIState::Charging && AIState != EQRWildlifeAIState::Attacking) Voice(EVoice::Charge);
	SetAIState(EQRWildlifeAIState::Charging);
}

void AQRWildlife_PillarbackTitan::OnDied_Implementation(AActor* Killer)
{
	if (Heat) Heat->SetVisibility(false);
	Super::OnDied_Implementation(Killer);
}

// ── Suture Wisp Prime ──────────────────────────────────────────

AQRWildlife_SutureWispPrime::AQRWildlife_SutureWispPrime()
{
	BodyOfSpecies      = SpeciesId;
	SpeciesId          = FName("PRD_SUTURE_WISP_PRIME");
	SpeciesDisplayName = FText::FromString("Suture Wisp Prime");
	MaxHealth          = 311.0f;                     // bible 380 against 220
	HideArmour         = 0.14f;                      // bible BaseDR
	MassKg             = 170.0f;
	BodyLengthMeters   = 2.1f;
	BodyHeightMeters   = 1.85f;
	AttackDamage       = 27.0f;                      // bible 38 against 28
	BindRangeCm        = float(QRElites::PrimeBind.RangeCm);
	BindSeconds        = float(QRElites::PrimeBind.Seconds);
	BindEverySeconds   = float(QRElites::PrimeBind.EverySec);
	QREliteStats::Bigger(DeathDrops, 1.5f);
	QREliteStats::Token(DeathDrops, 1);
	SkinTint  = FLinearColor(0.10f, 0.09f, 0.13f);   // black oil
	SkinGlow  = FLinearColor(0.012f, 0.004f, 0.028f);
	SightLine = FText::FromString("Something tall and black folds itself between the rocks. Its filaments reach a long way.");
}

bool AQRWildlife_SutureWispPrime::SpeciesThink(AQRWildlifeAIController& Brain, float Now)
{
	// Bible NightPredatorAggroMult 1.55; the ordinary hunter's night is in
	// QRWildlifeEcology::HuntNotice already.
	const AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	Brain.PlayerNoticeScale = GM && GM->IsCurrentlyNight() ? 1.55f / 1.35f : 1.0f;
	return Super::SpeciesThink(Brain, Now);
}

// ── Vane Rippers, Gale Pack ────────────────────────────────────

AQRWildlife_RipperGalepack::AQRWildlife_RipperGalepack()
{
	BodyOfSpecies      = SpeciesId;
	SpeciesId          = FName("PRD_VANE_RIPPERS_GALEPACK");
	SpeciesDisplayName = FText::FromString("Gale Ripper");
	bDoubleFlank       = true;
	MassKg             = 72.0f;
	MoveSpeedWalk      = 430.0f;                     // bible 5.2 m/s against 4.6
	MoveSpeedFlee      = 680.0f;
	MoveSpeedCharge    = 565.0f;
	BodyLengthMeters   = 1.55f;
	BodyHeightMeters   = 1.18f;
	AttackDamage       = 18.0f;                      // bible
	QREliteStats::Token(DeathDrops, 9);              // six to twelve share one chance
	SkinTint  = FLinearColor(0.34f, 0.36f, 0.40f);   // dark grey
	SightLine = FText::FromString("Vanes on both sides of you, more than you can count. They're waiting for each other.");
}

// ── Trench Diggers, Sapper ─────────────────────────────────────

AQRWildlife_DiggerSapper::AQRWildlife_DiggerSapper()
{
	BodyOfSpecies      = SpeciesId;
	SpeciesId          = FName("PRD_TRENCH_DIGGERS_SAPPER");
	SpeciesDisplayName = FText::FromString("Sapper");
	MaxHealth          = 282.0f;                     // bible 480 against 340
	MassKg             = 520.0f;
	BodyLengthMeters   = 3.5f;
	BodyHeightMeters   = 1.35f;
	AttackDamage       = 34.0f;
	WallDamagePerCycle = 67.0f;                      // bible BreachSeverity 0.60 against 0.40
	QREliteStats::Bigger(DeathDrops, 1.5f);
	QREliteStats::Token(DeathDrops, 3);
	SkinTint  = FLinearColor(0.22f, 0.11f, 0.09f);   // black and iron red
	SightLine = FText::FromString("The ground heaves. A tooth collar as wide as a cartwheel turns once and stops.");
}

// ── Ridge Courser, Stormline ───────────────────────────────────

AQRWildlife_CourserStormline::AQRWildlife_CourserStormline()
{
	BodyOfSpecies      = SpeciesId;
	SpeciesId          = FName("ANI_RIDGE_COURSER_STORMLINE");
	SpeciesDisplayName = FText::FromString("Stormline Courser");
	MaxHealth          = 255.0f;                     // bible 280 against 220
	MassKg             = 340.0f;
	MoveSpeedWalk      = 457.0f;                     // bible 5.6 m/s against 4.9
	MoveSpeedFlee      = 740.0f;
	BodyLengthMeters   = 2.95f;
	BodyHeightMeters   = 2.0f;
	Husbandry->CarryCapacityKg = 140.0f;             // bible
	Husbandry->RideWalkSpeed   = MoveSpeedWalk;
	Husbandry->RideRunSpeed    = 1150.0f;            // "sprint bursts feel unnatural": 11.5 m/s
	Husbandry->StaminaDrainRun = 6.5f;               // and they are bursts: 15 s
	Husbandry->StaminaRegen    = 9.0f;
	Husbandry->PanicThreshold  = 72.0f;              // bible BasePanic 0.26 against 0.22: 85 / 1.18
	Husbandry->BaseTameDays    = 7.0f;               // ours; the Courser takes 5
	QREliteStats::Token(DeathDrops, 1);
	SkinTint  = FLinearColor(0.50f, 0.58f, 0.72f);
	SightLine = FText::FromString("A Courser stands alone on the ridge, longer in the leg than any you have seen. It could be tamed, with patience.");
}

// ── Vaultback Dray, Bastion ────────────────────────────────────

AQRWildlife_DrayBastion::AQRWildlife_DrayBastion()
{
	BodyOfSpecies      = SpeciesId;
	SpeciesId          = FName("ANI_VAULTBACK_DRAY_BASTION");
	SpeciesDisplayName = FText::FromString("Bastion Dray");
	MaxHealth          = 440.0f;                     // bible 980 against 780
	HideArmour         = 0.10f;                      // ours: the plates
	MassKg             = 1350.0f;
	MoveSpeedWalk      = 164.0f;                     // bible 2.1 m/s against 2.3
	BodyLengthMeters   = 5.9f;
	BodyHeightMeters   = 3.55f;
	Husbandry->CarryCapacityKg = 420.0f;             // bible
	Husbandry->RideWalkSpeed   = 210.0f;
	Husbandry->RideRunSpeed    = 345.0f;
	Husbandry->BaseTameDays    = 13.0f;              // bible 18 days against 14
	QREliteStats::Bigger(DeathDrops, 1.3f);
	QREliteStats::Token(DeathDrops, 1);
	SkinTint  = FLinearColor(0.60f, 0.62f, 0.64f);
	SightLine = FText::FromString("A Dray with plates like a bunker door. Nothing out here bothers it. It could be tamed, with a lot of patience.");
}
