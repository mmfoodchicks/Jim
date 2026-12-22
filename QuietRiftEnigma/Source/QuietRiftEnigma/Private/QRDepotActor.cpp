#include "QRDepotActor.h"
#include "QRColonyActorIndex.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRWorkTools.h"
#include "Net/UnrealNetwork.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "QRBuildSupplyRules.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace QRDepotKinds
{
	// QRDepotRules.h knows the item categories by number.
	static_assert(int(EQRItemCategory::Food)==QRDepot::CatFood && int(EQRItemCategory::Weapon)==QRDepot::CatWeapon &&
		int(EQRItemCategory::Ammo)==QRDepot::CatAmmo && int(EQRItemCategory::Attachment)==QRDepot::CatAttachment &&
		int(EQRItemCategory::ReferenceComp)==QRDepot::CatReference && int(EQRItemCategory::Medicine)==QRDepot::CatMedicine &&
		int(EQRItemCategory::Blueprint_Item)==QRDepot::CatBlueprint);

	struct FPlace { QRDepot::Kind Home=QRDepot::Kind::General; bool bTool=false; };

	// Looked up once per item: porters ask for every stack in every store.
	static FPlace PlaceOf(const UQRItemDefinition* Def)
	{
		static TMap<FName,FPlace> Known;
		if (!Def) return FPlace();
		if (const FPlace* Found=Known.Find(Def->ItemId)) return *Found;
		FPlace Place;
		const FString Id=Def->ItemId.ToString().ToUpper();
		Place.Home=QRDepot::HomeOf(std::string_view(TCHAR_TO_UTF8(*Id)),int(Def->Category));
		TArray<FGameplayTag> ToolTags;
		QRHeldToolTags(Def,ToolTags);
		// "Blade" in the name of a vane or a saw pattern does not make a tool.
		Place.bTool=!ToolTags.IsEmpty() && Def->Category!=EQRItemCategory::Resource &&
			Def->Category!=EQRItemCategory::Component && Def->Category!=EQRItemCategory::ReferenceComp;
		return Known.Add(Def->ItemId,Place);
	}
}

AQRDepotActor::AQRDepotActor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	InteractSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractSphere"));
	SetRootComponent(InteractSphere);
	InteractSphere->InitSphereRadius(150.0f);
	InteractSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractSphere->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	DepotMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DepotMesh"));
	DepotMesh->SetupAttachment(InteractSphere);
	DepotMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	// Visible default — depots had no mesh asset on any code path. The
	// project's own depot station mesh (authored at scale, so no rescale);
	// the tuber crate scaled to ~2.4 m if it's missing.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> DepotAsset(
		TEXT("/Game/Meshes/stations/SM_ST_DEPOT"));
	if (DepotAsset.Succeeded())
	{
		DepotMesh->SetStaticMesh(DepotAsset.Object);
	}
	else
	{
		static ConstructorHelpers::FObjectFinder<UStaticMesh> DefaultCrate(
			TEXT("/Game/Meshes/Food/SM_FOD_TUBER_CRATE"));
		if (DefaultCrate.Succeeded())
		{
			DepotMesh->SetStaticMesh(DefaultCrate.Object);
			const float MaxExtent = DefaultCrate.Object->GetBounds().BoxExtent.GetMax();
			if (MaxExtent > 1.0f)
			{
				DepotMesh->SetRelativeScale3D(FVector(120.0f / MaxExtent)); // ~2.4 m crate
			}
		}
	}

	// Depot inventory is generous by default — a stockpile, not a
	// player pocket. Designer can tune the grid + carry capacity.
	Storage = CreateDefaultSubobject<UQRInventoryComponent>(TEXT("Storage"));

	// A fixed stockpile must not inherit a player's four pocket slots.
	Storage->MaxSlots=Storage->BaseSlots=96;
	Storage->InventoryGridW=12;
	Storage->InventoryGridH=8;
	Storage->MaxCarryWeightKg=Storage->BaseCarryWeightKg=650.f;
	Storage->MaxVolumeLiters=Storage->BaseVolumeLiters=900.f;
	DisplayName = FText::FromString(TEXT("Storage Depot"));
}

void AQRDepotActor::BeginPlay()
{
	Super::BeginPlay();
	UQRColonyActorIndex::Enter(this);
}

void AQRDepotActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UQRColonyActorIndex::Leave(this);
	Super::EndPlay(EndPlayReason);
}

void AQRDepotActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRDepotActor, DepotKind);
}

void AQRDepotActor::SetKind(QRDepot::Kind Kind)
{
	if (!HasAuthority() || int(Kind)>=QRDepot::KindCount) return;
	DepotKind=uint8(Kind);
	OnRep_DepotKind();
	ForceNetUpdate();
}

void AQRDepotActor::OnRep_DepotKind()
{
	if (GivenName.IsEmpty()) GivenName=DisplayName;
	const QRDepot::Kind Kind=GetKind();
	DisplayName=Kind==QRDepot::Kind::General ? GivenName : FText::FromString(UTF8_TO_TCHAR(QRDepot::About(Kind).Name));
	if (Storage) Storage->SpoilScale=QRDepot::SpoilScale(Kind);
}

int32 AQRDepotActor::KindNamed(FName Id)
{
	for (int32 I=0; I<QRDepot::KindCount; ++I)
		if (Id==FName(UTF8_TO_TCHAR(QRDepot::Kinds[I].Id.data()))) return I;
	return INDEX_NONE;
}

QRDepot::Kind AQRDepotActor::HomeOf(const UQRItemDefinition* Def)
{
	return QRDepotKinds::PlaceOf(Def).Home;
}

int32 AQRDepotActor::FitOf(const UQRItemDefinition* Def) const
{
	const QRDepotKinds::FPlace Place=QRDepotKinds::PlaceOf(Def);
	return QRDepot::Fit(GetKind(),Place.Home,Place.bTool);
}

bool AQRDepotActor::IsCrewTool(const UQRItemDefinition* Def)
{
	return QRDepotKinds::PlaceOf(Def).bTool;
}

AQRDepotActor* AQRDepotActor::StoreFor(const TArray<AQRDepotActor*>& Depots, const UQRItemDefinition* Def, const FVector& From,
	const TArray<FRoom>* Rooms)
{
	AQRDepotActor* Best=nullptr;
	int32 BestFit=-1;
	double BestDist=0.;
	for (int32 I=0; I<Depots.Num(); ++I)
	{
		AQRDepotActor* It=Depots[I];
		if (!It->TakesDeliveries()) continue;
		const int32 Fits=It->FitOf(Def);
		const double Dist=FVector::DistSquared(From,It->GetActorLocation());
		if (Fits<BestFit || (Fits==BestFit && Dist>=BestDist) ||
			!(Rooms ? It->HasRoomFor(Def,(*Rooms)[I]) : It->HasRoomFor(Def))) continue;
		Best=It;
		BestFit=Fits;
		BestDist=Dist;
	}
	return Best;
}

TArray<AQRDepotActor*> AQRDepotActor::Within(const UObject* WorldContext, const FVector& Place, float RadiusCm)
{
	TArray<AQRDepotActor*> Near;
	for (AQRDepotActor* It : UQRColonyActorIndex::Depots(WorldContext))
		if (It->Storage && FVector::DistSquared(Place,It->GetActorLocation())<=FMath::Square(double(RadiusCm))) Near.Add(It);
	Near.Sort([&Place](const AQRDepotActor& A, const AQRDepotActor& B)
	{
		return FVector::DistSquared(Place,A.GetActorLocation())<FVector::DistSquared(Place,B.GetActorLocation());
	});
	return Near;
}

AQRDepotActor::FRoom AQRDepotActor::RoomLeft() const
{
	const UQRInventoryComponent* Inv=Storage;
	return Inv ? FRoom{Inv->MaxCarryWeightKg-Inv->GetCurrentWeightKg(),Inv->MaxVolumeLiters-Inv->GetCurrentVolumeLiters()} : FRoom{};
}

bool AQRDepotActor::HasRoomFor(const UQRItemDefinition* Def, const FRoom& Left) const
{
	const UQRInventoryComponent* Inv=Storage;
	if (!Inv || !Inv->Takes(Def) || Def->MassKg>Left.Kg || Def->VolumeLiters>Left.Litres) return false;
	if (Inv->Items.Num()<Inv->MaxSlots) return true;
	for (const auto& Item : Inv->Items)
		if (Item && Item->Definition.Get()==Def && Item->Quantity<Def->MaxStackSize) return true;
	return false;
}

void AQRDepotActor::StoragesServing(const UWorld* World, const FVector& Site,
	TArray<UQRInventoryComponent*>& Out)
{
	Out.Reset();
	if (!World) return;
	struct FNear { UQRInventoryComponent* Store; double Dist; };
	TArray<FNear> Near;
	for (AQRDepotActor* It : UQRColonyActorIndex::Depots(World))
	{
		if (!It->Storage) continue;
		const double Dist=FVector::Dist(It->GetActorLocation(),Site);
		if (QRBuildSupply::DepotServes(Dist,It->PullRadiusCm)) Near.Add({It->Storage.Get(),Dist});
	}
	Near.Sort([](const FNear& A, const FNear& B) { return A.Dist<B.Dist; });
	for (const FNear& Entry : Near) Out.Add(Entry.Store);
}
