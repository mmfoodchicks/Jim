#include "QRColonyActorIndex.h"
#include "QRDepotActor.h"
#include "QRNPCColonist.h"
#include "Engine/World.h"

namespace QRColonyIndex
{
	template <typename T>
	static TArray<T*> Live(const TArray<TWeakObjectPtr<T>>& From)
	{
		TArray<T*> List;
		List.Reserve(From.Num());
		for (const TWeakObjectPtr<T>& Entry : From)
			if (T* Actor=Entry.Get()) List.Add(Actor);
		return List;
	}
}

UQRColonyActorIndex* UQRColonyActorIndex::Of(const UObject* WorldContext)
{
	const UWorld* World=WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UQRColonyActorIndex>() : nullptr;
}

void UQRColonyActorIndex::Enter(AActor* Actor)
{
	UQRColonyActorIndex* Index=Of(Actor);
	if (!Index) return;
	if (AQRNPCColonist* Person=Cast<AQRNPCColonist>(Actor)) Index->People.AddUnique(Person);
	else if (AQRDepotActor* Depot=Cast<AQRDepotActor>(Actor)) Index->Stores.AddUnique(Depot);
	else Index->Tables.AddUnique(Actor);
}

void UQRColonyActorIndex::Leave(AActor* Actor)
{
	UQRColonyActorIndex* Index=Of(Actor);
	if (!Index) return;
	Index->People.RemoveAll([Actor](const TWeakObjectPtr<AQRNPCColonist>& Entry) { return !Entry.IsValid() || Entry.Get()==Actor; });
	Index->Stores.RemoveAll([Actor](const TWeakObjectPtr<AQRDepotActor>& Entry) { return !Entry.IsValid() || Entry.Get()==Actor; });
	Index->Tables.RemoveAll([Actor](const TWeakObjectPtr<AActor>& Entry) { return !Entry.IsValid() || Entry.Get()==Actor; });
}

TArray<AQRNPCColonist*> UQRColonyActorIndex::Colonists(const UObject* WorldContext)
{
	const UQRColonyActorIndex* Index=Of(WorldContext);
	return Index ? QRColonyIndex::Live(Index->People) : TArray<AQRNPCColonist*>();
}

TArray<AQRDepotActor*> UQRColonyActorIndex::Depots(const UObject* WorldContext)
{
	const UQRColonyActorIndex* Index=Of(WorldContext);
	return Index ? QRColonyIndex::Live(Index->Stores) : TArray<AQRDepotActor*>();
}

TArray<AActor*> UQRColonyActorIndex::Benches(const UObject* WorldContext)
{
	const UQRColonyActorIndex* Index=Of(WorldContext);
	return Index ? QRColonyIndex::Live(Index->Tables) : TArray<AActor*>();
}
