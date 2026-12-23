#include "QRWildlifeActor.h"
#include "QRWildlifeBase.h"
#include "Wildlife/QRWildlife_AshbackBoar.h"
#include "Engine/World.h"
#include "UObject/UObjectHash.h"

namespace QRWildlifeActorLocal
{
	// "ANM_ShardbackGrazer" and "ANI_SHARDBACK_GRAZER" are the same animal.
	static FString Plain(FName Id)
	{
		FString Text = Id.ToString();
		int32 Bar = INDEX_NONE;
		if (Text.FindChar(TEXT('_'), Bar)) Text.RightChopInline(Bar + 1);
		Text.ReplaceInline(TEXT("_"), TEXT(""));
		return Text.ToLower();
	}
}

UClass* AQRWildlifeActor::AnimalOf(FName Id)
{
	if (Id.IsNone()) return nullptr;
	const FString Wanted = QRWildlifeActorLocal::Plain(Id);
	UClass* Alike = nullptr;
	TArray<UClass*> Kinds;
	GetDerivedClasses(AQRWildlifeBase::StaticClass(), Kinds, true);
	for (UClass* Kind : Kinds)
	{
		if (!Kind || Kind->HasAnyClassFlags(CLASS_Abstract)) continue;
		const FName Species = GetDefault<AQRWildlifeBase>(Kind)->SpeciesId;
		if (Species == Id) return Kind;
		if (!Alike && !Species.IsNone() && QRWildlifeActorLocal::Plain(Species) == Wanted) Alike = Kind;
	}
	return Alike;
}

void AQRWildlifeActor::BeginPlay()
{
	Super::BeginPlay();
	UWorld* World = GetWorld();
	if (!HasAuthority() || !World || !World->IsGameWorld()) return;

	// No name, or an animal that never got a body: a boar.
	UClass* Kind = AnimalOf(ItemId);
	if (!Kind) Kind = AQRWildlife_AshbackBoar::StaticClass();
	const float Tall = FMath::Max(GetDefault<AQRWildlifeBase>(Kind)->BodyHeightMeters, 0.5f) * 100.f;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	World->SpawnActor<AQRWildlifeBase>(Kind, GetActorLocation() + FVector(0, 0, Tall),
		FRotator(0, GetActorRotation().Yaw, 0), Params);
	Destroy();
}
