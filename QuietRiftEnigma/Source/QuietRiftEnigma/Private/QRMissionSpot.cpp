#include "QRMissionSpot.h"
#include "QRCharacter.h"
#include "QRColonyBoardComponent.h"
#include "QRMissionErrand.h"
#include "QRMissionTaskRules.h"
#include "QRMissionQuests.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"

AQRMissionSpot::AQRMissionSpot()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(false);
	SetNetUpdateFrequency(2.0f);
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Ground")));

	Look = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Look"));
	Look->SetupAttachment(GetRootComponent());
	Look->SetCollisionProfileName(TEXT("BlockAll"));
	Look->SetGenerateOverlapEvents(false);
	Look->SetCanEverAffectNavigation(false);

	Reach = CreateDefaultSubobject<USphereComponent>(TEXT("Reach"));
	Reach->SetupAttachment(GetRootComponent());
	Reach->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Reach->SetCollisionResponseToAllChannels(ECR_Ignore);
	Reach->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Reach->SetGenerateOverlapEvents(false);
	Reach->SetCanEverAffectNavigation(false);

	Glint = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glint"));
	Glint->SetupAttachment(GetRootComponent());
	Glint->SetRelativeLocation(FVector(0.0, 0.0, 45.0));
	Glint->SetIntensityUnits(ELightUnits::Lumens);
	Glint->SetIntensity(60.0f);
	Glint->SetAttenuationRadius(260.0f);
	Glint->SetLightColor(FLinearColor(1.0f, 0.82f, 0.55f));
	Glint->SetCastShadows(false);
}

void AQRMissionSpot::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRMissionSpot, QuestPlusOne);
	DOREPLIFETIME(AQRMissionSpot, WayPlusOne);
	DOREPLIFETIME(AQRMissionSpot, Number);
	DOREPLIFETIME(AQRMissionSpot, bUsed);
	DOREPLIFETIME(AQRMissionSpot, bOver);
}

void AQRMissionSpot::Setup(int32 InQuest, int32 InWay, int32 InNumber)
{
	QuestPlusOne = uint8(InQuest + 1);
	WayPlusOne = uint8(InWay + 1);
	Number = uint8(InNumber);
}

const QRQuest::Prop* AQRMissionSpot::About() const
{
	const QRQuest::Quest* Mine = QRTask::RowAt(GetQuest());
	if (!Mine) return nullptr;
	const int32 Way = int32(WayPlusOne) - 1;
	const QRQuest::Prop& Things = Way < 0 ? Mine->Things : Mine->Ways[FMath::Clamp(Way, 0, 3)].Things;
	return Things.Count > 0 ? &Things : nullptr;
}

void AQRMissionSpot::BeginPlay()
{
	Super::BeginPlay();
	Dress();
}

void AQRMissionSpot::Dress()
{
	const QRQuest::Prop* Mine = About();
	if (!Mine || Look->GetStaticMesh()) return;
	UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, ANSI_TO_TCHAR(Mine->Mesh));
	const double Size = 100.0 * Mine->SizeM;
	Look->SetStaticMesh(Shape);
	Stand(!QRQuest::Rises(*Mine));
	// Nobody trips over a token in the grass.
	if (Size < 100.0) Look->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Reach->SetSphereRadius(float(FMath::Clamp(Size * 0.55, 38.0, 160.0)));
	Reach->SetRelativeLocation(FVector(0.0, 0.0, FMath::Min(Size * 0.4, 90.0)));
	if (bUsed || bOver) OnRep_Used();
}

void AQRMissionSpot::Stand(bool bUpright)
{
	const UStaticMesh* Shape = Look->GetStaticMesh();
	const QRQuest::Prop* Mine = About();
	if (!Shape || !Mine) return;
	const double Factor = 100.0 * Mine->SizeM / FMath::Max(1.0, Shape->GetBoundingBox().GetSize().GetMax());
	const FRotator Turn(bUpright ? 0.0f : 90.0f, 0.0f, 0.0f);
	const FBox Bounds = Shape->GetBoundingBox().TransformBy(FTransform(Turn, FVector::ZeroVector, FVector(Factor)));
	Look->SetRelativeScale3D(FVector(Factor));
	Look->SetRelativeLocationAndRotation(FVector(-Bounds.GetCenter().X, -Bounds.GetCenter().Y, -Bounds.Min.Z), Turn);
}

void AQRMissionSpot::OnRep_Used()
{
	const QRQuest::Prop* Mine = About();
	if ((!bUsed && !bOver) || !Mine) return;
	Reach->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Glint->SetVisibility(false);
	if (!bUsed) return;
	if (QRQuest::Rises(*Mine)) Stand(true);
	if (QRQuest::Goes(*Mine))
	{
		Look->SetVisibility(false);
		Look->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (QRQuest::Burns(*Mine) && !bOver && GetNetMode() != NM_DedicatedServer)
		if (UNiagaraSystem* Fire = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/Vefects/Free_Fire/Shared/Particles/NS_Fire_Medium_Smoke.NS_Fire_Medium_Smoke")))
			UNiagaraFunctionLibrary::SpawnSystemAttached(Fire, GetRootComponent(), NAME_None, FVector::ZeroVector, FRotator::ZeroRotator,
				EAttachLocation::KeepRelativeOffset, true);
}

void AQRMissionSpot::MarkUsed()
{
	if (!HasAuthority() || bUsed) return;
	bUsed = true;
	OnRep_Used();
	ForceNetUpdate();
}

void AQRMissionSpot::Retire()
{
	if (!HasAuthority() || bOver) return;
	bOver = true;
	OnRep_Used();
	ForceNetUpdate();
	TWeakObjectPtr<AQRMissionSpot> WeakThis(this);
	GetWorldTimerManager().SetTimer(Going, FTimerDelegate::CreateLambda([WeakThis]()
	{
		AQRMissionSpot* Self = WeakThis.Get();
		if (!Self) return;
		double Away = 0.0;
		QRMissionErrand::NearestPlayer(Self->GetWorld(), Self->GetActorLocation(), Away);
		if (Away > 9000.0) Self->Destroy();
	}), 25.0f, true);
}

bool AQRMissionSpot::CanInteract_Implementation(AQRCharacter* By) const
{
	return By && !bUsed && !bOver && About();
}

FText AQRMissionSpot::GetInteractPrompt_Implementation(AQRCharacter* /*By*/) const
{
	const QRQuest::Prop* Mine = About();
	if (!Mine) return FText::GetEmpty();
	return FText::FromString(FString(ANSI_TO_TCHAR(Mine->Verb)) + TEXT(" ") + FString(ANSI_TO_TCHAR(Mine->Name)).ToLower());
}

void AQRMissionSpot::Interact_Implementation(AQRCharacter* By)
{
	UQRMissionQuests* Quests = HasAuthority() && By && !bUsed && !bOver ? UQRMissionQuests::Get(this) : nullptr;
	const QRQuest::Quest* Mine = QRTask::RowAt(GetQuest());
	if (!Quests || !Mine) return;
	// The thing itself holds the sheet: look at it and decide.
	const FName Id(ANSI_TO_TCHAR(Mine->Id));
	if (Quests->AsksFor(Id) && Mine->Holder == QRQuest::Voice::Thing)
	{
		if (UQRColonyRelayComponent* Relay = UQRColonyRelayComponent::For(By)) Relay->Client_OpenQuest(Id);
		return;
	}
	FString Line;
	const bool bDone = Quests->UseSpot(*this, *By, Line);
	if (!Line.IsEmpty()) By->NotifyHUD(FText::FromString(Line), bDone ? EQRNote::Good : EQRNote::Refused);
}
