#include "QRCarcassSite.h"
#include "QRWildlifeBase.h"
#include "QRSurvivalComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "QRMissionDirector.h"
#include "QRWorldItem.h"
#include "QRItemDefinition.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

AQRScavengerFlight::AQRScavengerFlight()
{
	bReplicates=true;
	SetReplicateMovement(true);
	PrimaryActorTick.bCanEverTick=true;
	PrimaryActorTick.TickInterval=.033f;
	Silhouette=CreateDefaultSubobject<USphereComponent>(TEXT("FlightQuery"));
	SetRootComponent(Silhouette);
	Silhouette->InitSphereRadius(48.f);
	Silhouette->SetCanEverAffectNavigation(false);
	Silhouette->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Silhouette->SetCollisionResponseToAllChannels(ECR_Ignore);
	Silhouette->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
	Visual=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FlightMesh"));
	Visual->SetupAttachment(Silhouette);
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Visual->SetCanEverAffectNavigation(false);
}

void AQRScavengerFlight::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRScavengerFlight,bChoir);
	DOREPLIFETIME(AQRScavengerFlight,bDown);
}

FName AQRScavengerFlight::Species() const
{
	return FName(bChoir ? TEXT("PRD_CARRION_CHOIR") : TEXT("ANM_PaleRafter"));
}

FText AQRScavengerFlight::Label() const
{
	return FText::FromString(bChoir ? TEXT("Carrion Choir") : TEXT("Pale Rafter"));
}

void AQRScavengerFlight::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority())
	{
		SetActorTickEnabled(false);
		OnRep_Form();
	}
}

void AQRScavengerFlight::Arrive(bool bFlock)
{
	bChoir=bFlock;
	OnRep_Form();
	if (!Visual->GetStaticMesh()) Destroy();
}

void AQRScavengerFlight::OnRep_Form()
{
	auto* Asset=LoadObject<UStaticMesh>(nullptr,bChoir ?
		TEXT("/Game/Meshes/wildlife/SM_PRD_CARRION_CHOIR.SM_PRD_CARRION_CHOIR") :
		TEXT("/Game/Meshes/wildlife/SM_ANM_PaleRafter.SM_ANM_PaleRafter"));
	if (!Asset) return;
	Visual->SetStaticMesh(Asset);
	const auto Bounds=Asset->GetBounds();
	const double Width=bChoir ? 96. : 72.;
	const double Scale=Width/FMath::Max(1.,double(Bounds.BoxExtent.GetMax()));
	Visual->SetRelativeScale3D(FVector(Scale));
	// The Rafter asset is upright at rest. Pitch its long axis into the glide.
	const FQuat Pose=FRotator(bChoir ? 0. : -74.,0.,0.).Quaternion();
	Visual->SetRelativeRotation(Pose);
	Visual->SetRelativeLocation(Pose.RotateVector(-Bounds.Origin*Scale));
	Silhouette->SetSphereRadius(Width*.72);
	if (bDown) Silhouette->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

float AQRScavengerFlight::TakeDamage(float DamageAmount,const FDamageEvent& DamageEvent,
	AController* EventInstigator,AActor* DamageCauser)
{
	if (!HasAuthority() || bDown || DamageAmount<=0) return 0;
	const float Applied=Super::TakeDamage(DamageAmount,DamageEvent,EventInstigator,DamageCauser);
	if (Applied>0)
	{
		bDown=true;
		DownedBy=EventInstigator && EventInstigator->GetPawn() ? static_cast<AActor*>(EventInstigator->GetPawn()) : DamageCauser;
		SetOwner(nullptr);
		Silhouette->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		SetLifeSpan(12.f); // missed terrain or fell out of the world
		UQRMissionDirector::ReportSpeciesKilled(GetWorld(),Species(),1,DownedBy.Get());
		ForceNetUpdate();
	}
	return Applied;
}

void AQRScavengerFlight::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority()) return;
	const FVector Here=GetActorLocation();
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRGlider),false,this);
	FHitResult Hit;
	if (bDown)
	{
		FallSpeed+=FMath::Abs(GetWorld()->GetGravityZ())*DeltaSeconds;
		const FVector Next=Here-FVector(0,0,FallSpeed*DeltaSeconds);
		if (GetWorld()->LineTraceSingleByChannel(Hit,Here,Next,ECC_WorldStatic,Query))
		{
			SetActorRotation(FRotator(0,GetActorRotation().Yaw,0));
			SetActorLocation(Hit.ImpactPoint+FVector(0,0,Visual->Bounds.BoxExtent.Z));
			SetActorTickEnabled(false);
			SetLifeSpan(0.f);
			if (auto* GroundSite=AQRCarcassSite::Start(this,Species(),DownedBy.Get()))
			{
				const auto* Cut=UQRItemDefinition::FindById(TEXT("FOD_RAW_MEAT"));
				if (Cut)
				{
					FActorSpawnParameters Args;
					Args.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					auto* Drop=GetWorld()->SpawnActor<AQRWorldItem>(AQRWorldItem::StaticClass(),
						Hit.ImpactPoint+FVector(32,0,12),FRotator::ZeroRotator,Args);
					if (Drop)
					{
						Drop->InitializeFrom(Cut,1);
						GroundSite->Track(Drop);
					}
				}
			}
		}
		else SetActorLocation(Next);
		return;
	}
	auto* Site=Cast<AQRCarcassSite>(GetOwner());
	FlightTime+=DeltaSeconds;
	if (FlyAway>0 || !IsValid(Site) || !Site->HasFood())
	{
		FlyAway+=DeltaSeconds;
		SetActorLocation(Here+(GetActorForwardVector()*430.+FVector(0,0,520))*DeltaSeconds);
		if (FlyAway>4) Destroy();
		return;
	}
	const FVector Center=Site->GetActorLocation();
	// Keep circling while a hunter or survivor is guarding the body.
	// Check only during descent and once more at the point of feeding.
	if (FlightTime >= NextDive-4.f && (FlightTime >= NextSafetyCheck || FlightTime >= NextDive))
	{
		NextSafetyCheck = FlightTime + .5f;
		bool Guarded = false;
		for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			const APlayerController* PC = It->Get();
			const APawn* Visitor = PC ? PC->GetPawn() : nullptr;
			if (!Visitor || FVector::DistSquared(Visitor->GetActorLocation(), Center) > 850.*850.) continue;
			const auto* Vitals = Visitor->FindComponentByClass<UQRSurvivalComponent>();
			if (!Vitals || !Vitals->bIsDead) { Guarded = true; break; }
		}
		if (!Guarded)
		{
			for (TActorIterator<AQRWildlifeBase> It(GetWorld()); It; ++It)
			{
				if (It->IsDead() || It->IsDormant() || It->BehaviorRole != EQRWildlifeBehaviorRole::Predator) continue;
				if (FVector::DistSquared(It->GetActorLocation(),Center) < 650.*650.) { Guarded = true; break; }
			}
		}
		if (Guarded) NextDive = FlightTime + 9.f;
	}
	const double T=FlightTime*(bChoir ? .48 : .82);
	const double Dip=FMath::Clamp(1.-FMath::Abs(FlightTime-NextDive)/4.,0.,1.);
	const double Reach=FMath::Lerp(470.,65.,Dip)*FMath::Min(1.,FlightTime/4.);
	const double Height=FMath::Lerp(610.+55.*FMath::Sin(T*1.7),105.,Dip)+FMath::Max(0.,940.-FlightTime*170.);
	const FVector Goal=Center+FVector(FMath::Cos(T)*Reach,FMath::Sin(T)*Reach,Height);
	const FVector Next=Here+(Goal-Here).GetClampedToMaxSize(680.*DeltaSeconds);
	if (GetWorld()->LineTraceTestByChannel(Here,Next,ECC_WorldStatic,Query))
	{
		FlyAway=DeltaSeconds;
		return;
	}
	const FRotator Bank(0.,FMath::RadiansToDegrees(T)+90.,bChoir ? 0. : -14.);
	SetActorLocationAndRotation(Next,Bank);
	if (FlightTime>=NextDive)
	{
		Query.AddIgnoredActor(Site->GetOwner());
		if (FVector::DistSquared(Next,Center)<180.*180. &&
			!GetWorld()->LineTraceTestByChannel(Next,Center+FVector(0,0,30),ECC_WorldStatic,Query))
			Site->Feed();
		NextDive+=32.f;
	}
}
