#include "QRCarcassSite.h"
#include "QRCarrion.h"
#include "QRCarcassBody.h"
#include "QRWorldItem.h"
#include "QRMountHusbandryComponent.h"
#include "QRSaveTypes.h"
#include "QRWildlifeBase.h"
#include "QRWildlifeActor.h"
#include "QRCharacter.h"
#include "QRGameMode.h"
#include "Components/MeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

namespace QRCarrion
{
	static double Clock(const UWorld* World)
	{
		if (const auto* GM=World->GetAuthGameMode<AQRGameMode>()) return GM->WorldTimeSeconds;
		return World->GetTimeSeconds();
	}

	static bool PlayerNear(const AActor* Site,double Range)
	{
		for (auto It=Site->GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			const APlayerController* PC = It->Get();
			if (PC && PC->GetPawn() && FVector::DistSquared(PC->GetPawn()->GetActorLocation(),
				Site->GetActorLocation())<=Range*Range) return true;
		}
		return false;
	}

	static FString Source(AActor* Killer)
	{
		if (!IsValid(Killer)) return {};
		if (const auto* Animal=Cast<AQRWildlifeBase>(Killer)) return Animal->SpeciesDisplayName.ToString();
		if (const auto* Animal=Cast<AQRWildlifeActor>(Killer)) return Animal->ItemId.IsNone() ? FString() : Animal->ItemId.ToString();
		if (Cast<AQRCharacter>(Killer) || Cast<AQRCharacter>(Killer->GetInstigator()) ||
			Cast<AQRCharacter>(Killer->GetOwner())) return TEXT("Human activity");
		return {};
	}

	static void Reduce(AQRWorldItem* Drop,int32 Value)
	{
		if (Value<=0) { Drop->Quantity=0; Drop->Destroy(); }
		else if (Value!=Drop->Quantity)
		{
			Drop->Quantity=Value;
			Drop->ForceNetUpdate();
		}
	}
}

AQRCarcassSite::AQRCarcassSite()
{
	bReplicates=true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Site")));
	Beetles=CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Beetles"));
	Beetles->SetupAttachment(GetRootComponent());
	Beetles->SetCanEverAffectNavigation(false);
	Beetles->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Beetles->SetCastShadow(false);
}

void AQRCarcassSite::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRCarcassSite,Age);
	DOREPLIFETIME(AQRCarcassSite,Meat);
	DOREPLIFETIME(AQRCarcassSite,Bodies);
	DOREPLIFETIME(AQRCarcassSite,SameSpecies);
	DOREPLIFETIME(AQRCarcassSite,HerdLosses);
	DOREPLIFETIME(AQRCarcassSite,SimilarDeaths);
	DOREPLIFETIME(AQRCarcassSite,Cause);
}

AQRCarcassSite* AQRCarcassSite::Start(AActor* Body,FName Species,AActor* Killer)
{
	if (!IsValid(Body) || !Body->HasAuthority()) return nullptr;
	const auto* Animal=Cast<AQRWildlifeBase>(Body);
	const auto* GM=Body->GetWorld()->GetAuthGameMode<AQRGameMode>();
	const double Day=GM && GM->DayLengthRealSeconds>0 ? GM->DayLengthRealSeconds : 1200.;
	const double Hours=Animal && Animal->CarcassDespawnHours>0 ? Animal->CarcassDespawnHours : 8.;
	const double Seconds=FMath::Max(1.,Hours*Day/24.);
	FVector Ground=Body->GetActorLocation();
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRRemains),false,Body);
	if (Body->GetWorld()->LineTraceSingleByChannel(Hit,Ground+FVector(0,0,60),
		Ground-FVector(0,0,1600),ECC_WorldStatic,Query)) Ground=Hit.ImpactPoint;
	FActorSpawnParameters Args;
	Args.Owner=Body;
	Args.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto* Site=Body->GetWorld()->SpawnActor<AQRCarcassSite>(AQRCarcassSite::StaticClass(),Ground,FRotator::ZeroRotator,Args);
	if (Site)
	{
		Site->Lifetime=Seconds;
		Site->Herd=Animal ? Animal->HerdGroupId : 0;
		Site->SpeciesId=Species;
		Site->bCalledFlock=Body->IsA<AQRScavengerFlight>();
		Site->Cause=QRCarrion::Source(Killer);
		Site->Survey();
	}
	else Body->SetLifeSpan(float(Seconds));
	return Site;
}

void AQRCarcassSite::BeginPlay()
{
	Super::BeginPlay();
	BornAt=QRCarrion::Clock(GetWorld());
	GetWorldTimerManager().SetTimer(PulseTimer,this,&AQRCarcassSite::Pulse,1.f,true);
}

void AQRCarcassSite::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(PulseTimer);
	GetWorldTimerManager().ClearTimer(CrawlTimer);
	if (HasAuthority() && Reason==EEndPlayReason::Destroyed)
	{
		for (auto& Stack:Portions)
			if (auto* Drop=Stack.Item.Get()) Drop->Destroy();
		if (auto* Body=Cuts.Get()) Body->Destroy();
	}
	Super::EndPlay(Reason);
}

AQRCarcassSite* AQRCarcassSite::ForBody(const AActor* Body)
{
	for (TActorIterator<AQRCarcassSite> It(Body->GetWorld()); It; ++It)
		if (It->GetOwner()==Body) return *It;
	return nullptr;
}

void AQRCarcassSite::CaptureAll(UWorld* World,TArray<FQRCarcassSaveData>& Out)
{
	Out.Reset();
	if (!World) return;
	for (TActorIterator<AQRCarcassSite> It(World); It; ++It)
	{
		const auto* Animal=Cast<AQRWildlifeBase>(It->GetOwner());
		const AQRCarcassBody* Body=It->Cuts.Get();
		if (!Animal || !Body || Body->bIsDepleted || It->Age>=QRCarrion::Gone) continue;
		FQRCarcassSaveData& S=Out.AddDefaulted_GetRef();
		S.SpeciesId=Animal->SpeciesId;
		S.Location=Animal->GetActorLocation();
		S.Yaw=float(Animal->GetActorRotation().Yaw);
		S.bYoung=Animal->bJuvenile;
		S.LainSeconds=float(FMath::Max(0.,QRCarrion::Clock(World)-It->BornAt));
		S.StaysSeconds=float(It->Lifetime);
		S.Herd=It->Herd;
		S.Cause=It->Cause;
		S.bFlockCame=It->bCalledFlock;
		Body->Capture(S);
	}
}

int32 AQRCarcassSite::RestoreAll(UWorld* World,const TArray<FQRCarcassSaveData>& In)
{
	if (!World) return 0;
	// What lies here now died in the session that is being replaced.
	TArray<AQRCarcassSite*> Old;
	for (TActorIterator<AQRCarcassSite> It(World); It; ++It) Old.Add(*It);
	for (AQRCarcassSite* Site:Old)
	{
		if (AActor* Body=Site->GetOwner()) Body->Destroy();
		Site->Destroy();
	}
	int32 Made=0;
	for (const FQRCarcassSaveData& S:In)
	{
		if (S.LainSeconds>=S.StaysSeconds) continue;
		AQRWildlifeBase* Animal=AQRWildlifeBase::LayDown(World,UQRMountHusbandryComponent::ClassOf(S.SpeciesId),S.Location,S.Yaw,S.bYoung);
		AQRCarcassSite* Site=Animal ? Start(Animal,S.SpeciesId,nullptr) : nullptr;
		if (!Site) { if (Animal) Animal->Destroy(); continue; }
		Site->Lifetime=FMath::Max(1.,double(S.StaysSeconds));
		Site->BornAt=QRCarrion::Clock(World)-S.LainSeconds;
		// Where it was, or the first pulse would take the rot off once more.
		Site->Age=QRCarrion::AgeAt(S.LainSeconds,Site->Lifetime);
		Site->Herd=S.Herd;
		Site->Cause=S.Cause;
		Site->bCalledFlock=S.bFlockCame;
		if (AQRCarcassBody* Body=AQRCarcassBody::Restore(Animal,S,Site)) Site->Attach(Body);
		++Made;
	}
	return Made;
}

void AQRCarcassSite::Track(AQRWorldItem* Drop)
{
	if (!IsValid(Drop)) return;
	const FString Id=Drop->ItemId.ToString();
	if (!Id.StartsWith(TEXT("FOD_")) || !Id.Contains(TEXT("_MEAT"))) return;
	Portions.Add(FPortions{Drop,Drop->Quantity});
	Meat+=Drop->Quantity;
}

void AQRCarcassSite::Attach(AQRCarcassBody* Body)
{
	Cuts=Body;
	UpdateMeat();
}

void AQRCarcassSite::Stripped()
{
	if (!HasAuthority()) return;
	Meat=0;
	// Leave the picked frame a moment, then clear it and this site.
	if (AActor* Body=GetOwner()) Body->SetLifeSpan(40.f);
	SetLifeSpan(41.f);
}

void AQRCarcassSite::UpdateMeat()
{
	Meat=Cuts.IsValid() ? Cuts->MeatLeft() : 0;
	for (const auto& Stack:Portions)
		if (const auto* Drop=Stack.Item.Get()) Meat+=Drop->Quantity;
}

bool AQRCarcassSite::HasFood() const
{
	if (!IsValid(GetOwner()) || Age>=QRCarrion::Rot || Meat<=0) return false;
	if (!HasAuthority()) return true;
	for (const auto& Stack:Portions)
		if (Stack.Item.IsValid() && Stack.Item->Quantity>0) return true;
	return Cuts.IsValid() && Cuts->MeatLeft()>0;
}

bool AQRCarcassSite::Feed()
{
	if (!HasAuthority() || !HasFood() || GetWorld()->GetTimeSeconds()<NextMeal) return false;
	for (auto& Stack:Portions)
	{
		if (auto* Drop=Stack.Item.Get(); Drop && Drop->Quantity>0)
		{
			QRCarrion::Reduce(Drop,Drop->Quantity-1);
			NextMeal=GetWorld()->GetTimeSeconds()+12.f;
			UpdateMeat();
			return true;
		}
	}
	if (Cuts.IsValid() && Cuts->TakeBite())
	{
		NextMeal=GetWorld()->GetTimeSeconds()+12.f;
		UpdateMeat();
		return true;
	}
	return false;
}

void AQRCarcassSite::Survey()
{
	Bodies=SameSpecies=SimilarDeaths=HerdLosses=1;
	for (TActorIterator<AQRCarcassSite> It(GetWorld()); It; ++It)
	{
		if (*It==this || !IsValid(It->GetOwner()) ||
			FVector::DistSquared(It->GetActorLocation(),GetActorLocation())>FMath::Square(QRCarrion::Nearby)) continue;
		++Bodies;
		if (!SpeciesId.IsNone() && It->SpeciesId==SpeciesId) ++SameSpecies;
		if (Herd>0 && Herd==It->Herd && SpeciesId==It->SpeciesId) ++HerdLosses;
		if (!Cause.IsEmpty() && It->Cause==Cause) ++SimilarDeaths;
	}
}

AQRCarcassSite* AQRCarcassSite::FindFood(UWorld* World,const FVector& From,bool bPredator)
{
	AQRCarcassSite* Choice=nullptr;
	double Best=1.;
	for (TActorIterator<AQRCarcassSite> It(World); It; ++It)
	{
		if (!It->HasFood()) continue;
		const double Range=QRCarrion::ScentRange(bPredator,It->Bodies,It->Age);
		if (Range<=0) continue;
		const double Score=FVector::DistSquared(From,It->GetActorLocation())/(Range*Range);
		if (Score<Best) { Best=Score; Choice=*It; }
	}
	return Choice;
}

FString AQRCarcassSite::Readout() const
{
	static const TCHAR* Stages[]={TEXT("Fresh"),TEXT("Turning"),TEXT("Decaying"),TEXT("Advanced decay"),TEXT("Picked over")};
	return FString::Printf(TEXT("%s  /  %d usable meat%s"),Stages[QRCarrion::Stage(Age)],Meat,
		Bodies>=QRCarrion::Cluster ? TEXT("  /  Multiple deaths") : TEXT(""));
}

FString AQRCarcassSite::Evidence() const
{
	FString Report=FString(TEXT("Last examination\n"))+Readout()+TEXT("\nCause of death  /  ")+
		(Cause.IsEmpty() ? FString(TEXT("Undetermined")) : Cause);
	if (Bodies>=QRCarrion::Cluster)
	{
		Report+=FString::Printf(TEXT("\n%d bodies within 45 m, %d of this species."),Bodies,SameSpecies);
		if (SimilarDeaths>1) Report+=FString::Printf(TEXT(" %d share this cause."),SimilarDeaths);
		if (HerdLosses>=QRCarrion::Cluster) Report+=FString::Printf(TEXT(" %d belonged to this herd."),HerdLosses);
		else if (SameSpecies>=QRCarrion::Cluster) Report+=TEXT(" Possible herd loss.");
		Report+=TEXT(" Watch for predators drawn to the site.");
	}
	return Report;
}

void AQRCarcassSite::Pulse()
{
	if (HasAuthority())
	{
		if (!IsValid(GetOwner())) { Destroy(); return; }
		const int32 Previous=Age;
		Age=FMath::Max(Previous,QRCarrion::AgeAt(QRCarrion::Clock(GetWorld())-BornAt,Lifetime));
		if (Age>=QRCarrion::Gone)
		{
			GetOwner()->Destroy();
			Destroy();
			return;
		}
		if (QRCarrion::Stage(Age)!=QRCarrion::Stage(Previous))
		{
			for (auto& Stack:Portions)
				if (auto* Drop=Stack.Item.Get())
					QRCarrion::Reduce(Drop,QRCarrion::Remaining(Stack.Initial,Drop->Quantity,Previous,Age));
			if (auto* Body=Cuts.Get()) Body->Spoil(Previous,Age);
		}
		UpdateMeat();
		if (Age>=LastSurvey+5)
		{
			Survey();
			LastSurvey=Age;
		}
		if (!bCalledFlock && Age>=18 && GetWorld()->GetTimeSeconds()>=NextCall && HasFood())
		{
			NextCall=GetWorld()->GetTimeSeconds()+4.;
			if (QRCarrion::PlayerNear(this,12000.)) CallFlock();
		}
	}
	if (GetNetMode()==NM_DedicatedServer) return;
	if (IsValid(GetOwner()) && TintStage<QRCarrion::Stage(Age)) WeatherBody();
	const bool bShow=Age>=35 && Age<330 && QRCarrion::PlayerNear(this,1700.);
	if (!bShow)
	{
		if (Beetles->GetInstanceCount()) Beetles->ClearInstances();
		GetWorldTimerManager().ClearTimer(CrawlTimer);
		return;
	}
	if (!bCheckedBeetles)
	{
		bCheckedBeetles=true;
		Beetles->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,
			TEXT("/Game/Meshes/wildlife/SM_ANM_IronmantleBeetle.SM_ANM_IronmantleBeetle")));
	}
	if (Beetles->GetStaticMesh() && !GetWorldTimerManager().IsTimerActive(CrawlTimer))
		GetWorldTimerManager().SetTimer(CrawlTimer,this,&AQRCarcassSite::Crawl,.125f,true);
}

void AQRCarcassSite::WeatherBody()
{
	// Only modify the visible animal's local material instances. Other
	// animals sharing this mesh keep their original material and colour.
	const int32 NextStage=QRCarrion::Stage(Age);
	const FLinearColor Shades[]={
		FLinearColor::White, FLinearColor(.89f,.91f,.83f), FLinearColor(.70f,.76f,.56f),
		FLinearColor(.52f,.53f,.39f), FLinearColor(.38f,.34f,.26f)};
	const FLinearColor Change=Shades[NextStage]/Shades[TintStage];
	TInlineComponentArray<UMeshComponent*> Meshes;
	GetOwner()->GetComponents(Meshes);
	for (auto* Mesh:Meshes)
	{
		if (!Mesh || !Mesh->IsVisible()) continue;
		for (int32 I=0; I<Mesh->GetNumMaterials(); ++I)
		{
			auto* Mat=Mesh->GetMaterial(I);
			const FName Param(TEXT("Tint"));
			FLinearColor Existing;
			if (!Mat || !Mat->GetVectorParameterValue(FHashedMaterialParameterInfo(Param),Existing)) continue;
			if (auto* Dynamic=Mesh->CreateDynamicMaterialInstance(I))
				Dynamic->SetVectorParameterValue(Param,Existing*Change);
		}
	}
	TintStage=NextStage;
}

void AQRCarcassSite::Crawl()
{
	// Three cosmetic instances, no pawn, hit proxy, navigation or loot.
	const auto Bounds=Beetles->GetStaticMesh()->GetBounds();
	const double Scale=6./FMath::Max(1.,double(Bounds.BoxExtent.GetMax()));
	const double Time=GetWorld()->GetTimeSeconds();
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRBeetle),false,GetOwner());
	const int32 Count=Age>=120 ? 3 : 2;
	for (int32 I=0; I<Count; ++I)
	{
		const double T=Time*(.35+.06*I)+I*2.1+GetUniqueID()%37;
		const double R=45.+20.*I+12.*FMath::Sin(T*3.);
		const FVector Across(FMath::Cos(T),FMath::Sin(T),0.);
		const FVector Here=GetActorLocation()+Across*R;
		FHitResult Hit;
		FTransform Pose=FTransform::Identity;
		Pose.SetScale3D(FVector::ZeroVector);
		Pose.SetTranslation(Here);
		if (GetWorld()->LineTraceSingleByChannel(Hit,Here+FVector(0,0,100),Here-FVector(0,0,140),ECC_WorldStatic,Query))
		{
			const FQuat Facing=FRotationMatrix::MakeFromZX(Hit.ImpactNormal,FVector(-Across.Y,Across.X,0.)).ToQuat();
			const FVector Offset=FVector(0,0,Bounds.BoxExtent.Z)-Bounds.Origin;
			Pose=FTransform(Facing,Hit.ImpactPoint+Facing.RotateVector(Offset*Scale),FVector(Scale));
		}
		if (I>=Beetles->GetInstanceCount()) Beetles->AddInstance(Pose,true);
		else Beetles->UpdateInstanceTransform(I,Pose,true,I==Count-1,true);
	}
}

void AQRCarcassSite::CallFlock()
{
	int32 Active=0;
	for (TActorIterator<AQRScavengerFlight> It(GetWorld()); It; ++It)
	{
		if (It->IsDown()) continue;
		if (++Active>=6 || FVector::DistSquared(It->GetActorLocation(),GetActorLocation())<2500.*2500.) return;
	}
	// Only call from open ground. A cave ceiling should not spawn visitors
	// on the other side of the rock.
	const FVector Start=GetActorLocation()+FVector(0,0,95);
	const FVector Arrival=GetActorLocation()+FVector(0,0,1550);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRFlockSky),false,GetOwner());
	if (GetWorld()->LineTraceTestByChannel(Start,Arrival,ECC_WorldStatic,Query)) return;
	FActorSpawnParameters Args;
	Args.Owner=this;
	Args.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (auto* Visitor=GetWorld()->SpawnActor<AQRScavengerFlight>(AQRScavengerFlight::StaticClass(),Arrival,FRotator::ZeroRotator,Args))
	{
		bCalledFlock=true;
		Visitor->Arrive(Bodies>=QRCarrion::Cluster);
	}
}
