#include "Prologue/QRAssessmentTarget.h"
#include "Prologue/QRAssessmentRules.h"
#include "QRMeshFit.h"
#include "QRUISound.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"

namespace QRAssessmentShapes
{
	static const FVector Up(0.0, 0.0, 1.0), Front(1.0, 0.0, 0.0);
	static const FLinearColor White(0.75f, 0.75f, 0.72f), Red(0.55f, 0.03f, 0.02f), Steel(0.09f, 0.1f, 0.11f), Yellow(0.75f, 0.5f, 0.03f);

	static void Solid(UBoxComponent* Box, const FVector& Half)
	{
		Box->SetBoxExtent(Half);
		Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Box->SetCollisionResponseToAllChannels(ECR_Block);
		Box->SetCanEverAffectNavigation(false);
	}
}

// ── The plate ────────────────────────────────────────────────────
// The map puts the actor a metre above the deck, facing the firing line. The
// plate is 60 cm wide and a metre high, and turns about its lower edge.

AQRAssessmentTarget::AQRAssessmentTarget()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetupAttachment(RootComponent);
	Hinge->SetRelativeLocation(FVector(0.0, 0.0, -30.0));
	Plate = CreateDefaultSubobject<UBoxComponent>(TEXT("Plate"));
	Plate->SetupAttachment(Hinge);
	Plate->SetRelativeLocation(FVector(0.0, 0.0, 50.0));
	QRAssessmentShapes::Solid(Plate, FVector(3.0, 30.0, 50.0));
}

void AQRAssessmentTarget::BeginPlay()
{
	Super::BeginPlay();
	using namespace QRAssessmentShapes;
	UStaticMesh* Block = QRMeshFit::Cube();
	QRMeshFit::Paint(QRMeshFit::Bar(this, Hinge, Block, FVector(0.0, 0.0, 50.0), Up, Front, FVector(100.0, 60.0, 5.0)), White);
	QRMeshFit::Paint(QRMeshFit::Bar(this, Hinge, Block, FVector(2.0, 0.0, 58.0), Up, Front, FVector(34.0, 34.0, 3.0)), Red);
	QRMeshFit::Paint(QRMeshFit::Bar(this, Hinge, Block, FVector(3.0, 0.0, 58.0), Up, Front, FVector(14.0, 14.0, 3.0)), White);
	QRMeshFit::Paint(QRMeshFit::Bar(this, RootComponent, Block, FVector(-4.0, 0.0, -65.0), Up, Front, FVector(70.0, 8.0, 6.0)), Steel);
}

float AQRAssessmentTarget::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const float Taken = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	NotifyHit();
	return Taken;
}

void AQRAssessmentTarget::NotifyHit()
{
	if (!QRAssessment::TargetStands(SinceHit)) return;
	SinceHit = 0.f;
	SetActorTickEnabled(true);
	QRUISound::PlayCue(this, GetActorLocation(), TEXT("Shield_Metal_Impact_1-3"), 0.7f, 1.35f);
	OnTargetHit.Broadcast(this);
}

void AQRAssessmentTarget::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	SinceHit += DeltaSeconds;
	// Away from the shooter: leaning back is a positive pitch.
	Hinge->SetRelativeRotation(FRotator(QRAssessment::TargetLean(SinceHit), 0.f, 0.f));
	if (QRAssessment::TargetStands(SinceHit)) SetActorTickEnabled(false);
}

// ── The panel ────────────────────────────────────────────────────
// Stands across the way to the axe box, thin from front to back (Y), and can
// be hit from either side.

AQRStrikePad::AQRStrikePad()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Panel = CreateDefaultSubobject<UBoxComponent>(TEXT("Panel"));
	Panel->SetupAttachment(RootComponent);
	QRAssessmentShapes::Solid(Panel, FVector(50.0, 6.0, 70.0));
	Flash = CreateDefaultSubobject<UPointLightComponent>(TEXT("Flash"));
	Flash->SetupAttachment(RootComponent);
	Flash->SetLightColor(FLinearColor(1.f, 0.55f, 0.2f));
	Flash->SetAttenuationRadius(300.f);
	Flash->SetIntensity(0.f);
	Flash->SetCastShadows(false);
}

void AQRStrikePad::BeginPlay()
{
	Super::BeginPlay();
	using namespace QRAssessmentShapes;
	const FVector Across(0.0, 1.0, 0.0);
	UStaticMesh* Block = QRMeshFit::Cube();
	QRMeshFit::Paint(QRMeshFit::Bar(this, RootComponent, Block, FVector::ZeroVector, Up, Across, FVector(140.0, 100.0, 12.0)), Steel);
	for (const double Face : {-6.0, 6.0})
	{
		QRMeshFit::Paint(QRMeshFit::Bar(this, RootComponent, Block, FVector(0.0, Face, 0.0), Up, Across, FVector(56.0, 56.0, 3.0)), Yellow);
		QRMeshFit::Paint(QRMeshFit::Bar(this, RootComponent, Block, FVector(0.0, Face * 1.2, 0.0), Up, Across, FVector(30.0, 30.0, 3.0)), Red);
	}
}

float AQRStrikePad::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const float Taken = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	NotifyHit();
	return Taken;
}

void AQRStrikePad::NotifyHit()
{
	if (SinceBlow < 0.25f) return;   // one swing is one blow, however it is reported
	SinceBlow = 0.f;
	SetActorTickEnabled(true);
	QRUISound::PlayCue(this, GetActorLocation(), TEXT("Shield_Metal_Impact_1-3"), 1.f, 0.8f);
	OnStruck.Broadcast(this);
}

void AQRStrikePad::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	SinceBlow += DeltaSeconds;
	Flash->SetIntensity(3000.f * FMath::Max(0.f, 1.f - SinceBlow / 0.2f));
	if (SinceBlow > 0.5f) SetActorTickEnabled(false);
}
