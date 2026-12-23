#include "QRResourceStreamer.h"
#include "QRForestForage.h"
#include "QRCrashClearing.h"
#include "QRGameMode.h"
#include "QRProceduralScatterActor.h"
#include "Flora/QRFlora_FerricBloom.h"
#include "Flora/QRFlora_RustcapFungus.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"

void AQRResourceStreamer::FForestNode::Reduce(bool bEmpty)
{
	if (bReduced==bEmpty || !Batch.IsValid()) return;
	FTransform Pose=Original;
	if (bEmpty) Pose.SetScale3D(Pose.GetScale3D()*.12);
	// Leave the index intact. RemoveInstance can reorder other resources.
	if (Batch->UpdateInstanceTransform(Index,Pose,true,true,true)) bReduced=bEmpty;
}

void AQRResourceStreamer::ClearForestNodes()
{
	for (auto& Pair:ForestNodes)
	{
		Pair.Value.Reduce(false);
		if (auto* Node=Pair.Value.Node.Get()) Node->Destroy();
	}
	ForestNodes.Reset();
}

void AQRResourceStreamer::RefreshForestNodes(const TArray<FVector>& Viewers)
{
	// A node lives while any player is near it.
	auto NearAnyViewer=[&Viewers](const FVector& At,double Range)
	{
		for (const FVector& Each:Viewers)
			if (FVector::DistSquared(At,Each)<=Range*Range) return true;
		return false;
	};
	using QRForestForage::Kind;
	const double Now=NowGameHours();
	for (auto It=ForestNodes.CreateIterator(); It; ++It)
	{
		FForestNode& Live=It->Value;
		auto* Node=Live.Node.Get();
		if (Node)
		{
			SyncMemory(It->Key,Node,Now);
			if (const auto* Saved=Memory.Find(It->Key); Saved && Saved->RegrowAtHour>=0 && Now>=Saved->RegrowAtHour)
			{
				Node->ForceRegrow();
				Memory.Remove(It->Key);
			}
			Live.Reduce(Node->bIsDepleted);
		}
		if (!Live.Batch.IsValid() || !Node ||
			!NearAnyViewer(Node->GetActorLocation(),1250.))
		{
			if (Node) Node->Destroy();
			// Keep the reduced visual while visible, even outside the interaction
			// ring. Its original pose is needed when a sleep advances the clock.
			// Somebody comes back: the empty node is made again below (Visit reaches
			// farther than 6 m), for a guest whose own copy of the plant is whole.
			const auto* Saved=Memory.Find(It->Key);
			if (Live.bReduced && Live.Batch.IsValid() && Saved && Now<Saved->RegrowAtHour &&
				!NearAnyViewer(Live.Original.GetLocation(),600.)) continue;
			Live.Reduce(false);
			It.RemoveCurrent();
		}
	}

	// Only nearby instances acquire a query sphere. The HISM remains
	// responsible for the mesh, materials, culling and shadows.
	constexpr double Radius=800.;
	for (const FVector& Viewer:Viewers)
	{
	auto Visit=[&](AActor* Field)
	{
		if (!IsValid(Field)) return;
		TInlineComponentArray<UHierarchicalInstancedStaticMeshComponent*> Batches;
		Field->GetComponents(Batches);
		for (auto* H:Batches)
		{
			if (!IsValid(H) || !H->IsRegistered() || !H->IsVisible() ||
				H->Bounds.GetBox().ComputeSquaredDistanceToPoint(Viewer)>Radius*Radius) continue;
			const UStaticMesh* Mesh=H->GetStaticMesh();
			if (!Mesh) continue;
			const FString MeshName=Mesh->GetName();
			const FTCHARToUTF8 Utf8(*MeshName);
			const std::string_view Label(reinterpret_cast<const char*>(Utf8.Get()),Utf8.Length());
			if (QRForestForage::Classify(Label,0)==Kind::Ignore) continue;
			for (int32 Index:H->GetInstancesOverlappingSphere(Viewer,Radius,true))
			{
				FTransform Pose;
				if (!H->GetInstanceTransform(Index,Pose,true)) continue;
				const FBox Box=Mesh->GetBoundingBox().TransformBy(Pose);
				const FVector Center=Box.GetCenter();
				if (FVector::DistSquared(Center,Viewer)>Radius*Radius) continue;
				const auto Type=QRForestForage::Classify(Label,Box.GetSize().Z);
				const FIntPoint Tile=TileAt(Center);
				const FIntVector Key(Tile.X,Tile.Y,QRForestForage::Slot(
					FMath::RoundToInt32(Center.X),FMath::RoundToInt32(Center.Y),Type));
				if (ForestNodes.Contains(Key)) continue;
				// A reduced instance can have an offset pivot, hence a new
				// world-space centre. Do not promote its stump a second time.
				bool bExisting=false;
				for (auto& Pair:ForestNodes)
					if (Pair.Value.Batch.Get()==H && Pair.Value.Index==Index) { bExisting=true; break; }
				if (bExisting) continue;
				UClass* Cls=AQRMineralNode::StaticClass();
				if (Type==Kind::Bloom) Cls=AQRFlora_FerricBloom::StaticClass();
				if (Type==Kind::Fungi) Cls=AQRFlora_RustcapFungus::StaticClass();
				const FTransform Spawn(FRotator::ZeroRotator,Center);
				auto* Node=GetWorld()->SpawnActorDeferred<AQRHarvestableBase>(Cls,Spawn,this,nullptr,
					ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
				if (!Node) continue;
				Node->SceneRadiusCm=FMath::Clamp(float(Box.GetExtent().GetMax()*.72),32.f,100.f);
				Node->bClockedExternally=true;
				Node->NodeId=FName(*FString::Printf(TEXT("RN_%d_%d_%d"),Key.X,Key.Y,Key.Z));
				if (auto* Mineral=Cast<AQRMineralNode>(Node))
				{
					Mineral->Kind=Type==Kind::Gravel ? EQRNodeKind::Pebbles :
						Type==Kind::Boulder ? EQRNodeKind::Stone :
						Type==Kind::Branch ? EQRNodeKind::Sticks : EQRNodeKind::Fiber;
				}
				Node->FinishSpawning(Spawn);
				if (auto* Saved=Memory.Find(Key))
				{
					if (Saved->RegrowAtHour>=0 && Saved->RegrowAtHour<=Now) Memory.Remove(Key);
					else
					{
						Node->RestoreCharges(Saved->Fraction<=0 ? 0 :
							FMath::Max(1,FMath::RoundToInt(Saved->Fraction*Node->MaxHarvestCharges)));
						if (Saved->Fraction>0) Node->RestoreWork(Saved->Work);
					}
				}
				FForestNode& Live=ForestNodes.Add(Key);
				Live.Batch=H;
				Live.Index=Index;
				Live.Original=Pose;
				Live.Node=Node;
				Live.Reduce(Node->bIsDepleted);
			}
		}
	};
	if (auto* GM=GetWorld()->GetAuthGameMode<AQRGameMode>()) Visit(GM->GetCrashClearing());
	for (TActorIterator<AQRProceduralScatterActor> It(GetWorld()); It; ++It) Visit(*It);
	}
}
