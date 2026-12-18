#include "QRWreckAssembly.h"
#include "QRCollisionCheck.h"
#include "QRCodexArt.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "PhysicsEngine/BodySetup.h"

namespace
{
	using QRWreckAssembly::ESet;

	struct FWreckPiece { const TCHAR* Name; bool bRequired; };

	// Names after SM_QR_. Required pieces carry the decks and floors; a
	// set without them is not built at all.
	TArrayView<const FWreckPiece> SetPieces(ESet Set)
	{
		static const FWreckPiece RingB[] = {
			{ TEXT("B3_Main"), true },   { TEXT("B3_Crew"), true },   { TEXT("B3_Service"), true },
			{ TEXT("B3_Cap"), false },   { TEXT("B3_Galley"), false }, { TEXT("B3_Outfit"), false },
			{ TEXT("B3_Fracture"), false },
			{ TEXT("B4_Main"), true },   { TEXT("B4_Crew"), true },   { TEXT("B4_Service"), true },
			{ TEXT("B4_Cap"), false },   { TEXT("B4_CradleBanks"), false }, { TEXT("B4_Whitebox"), false },
			{ TEXT("B4_Outfit"), false }, { TEXT("B4_Fracture"), false },
		};
		static const FWreckPiece BoreEight[] = {
			{ TEXT("Bore08_Frame"), true },     { TEXT("Bore08_Galleries"), true },
			{ TEXT("Bore08_Shell"), true },     { TEXT("Bore08_WestTrain"), false },
			{ TEXT("Bore08_EastTrain"), false }, { TEXT("Bore08_Hoist"), false },
			{ TEXT("Bore08_Rupture"), false },  { TEXT("Bore08_Shop"), false },
		};
		switch (Set)
		{
		case ESet::RingB:     return RingB;
		case ESet::BoreEight: return BoreEight;
		default:              return {};
		}
	}

	// Imported meshes of a set, or empty when a required one is missing.
	// Ignores qr.CodexArt: the host decided (IsAvailable) and replicated it.
	TArray<UStaticMesh*> LoadSet(ESet Set)
	{
		TArray<UStaticMesh*> Out;
		for (const FWreckPiece& P : SetPieces(Set))
		{
			UStaticMesh* M = QRCodexArt::Mesh(TEXT("POIProps"), P.Name, true);
			if (!M && P.bRequired) return {};
			if (M) Out.Add(M);
		}
		return Out;
	}
}

bool QRWreckAssembly::IsAvailable(ESet Set)
{
	return QRCodexArt::Enabled() && LoadSet(Set).Num() > 0;
}

FBox QRWreckAssembly::LocalBounds(ESet Set)
{
	FBox Box(ForceInit);
	for (const UStaticMesh* M : LoadSet(Set))
	{
		Box += M->GetBoundingBox();
	}
	return Box;
}

TArray<UStaticMeshComponent*> QRWreckAssembly::Build(AActor* Owner, USceneComponent* Parent,
	ESet Set, const FTransform& Relative)
{
	TArray<UStaticMeshComponent*> Out;
	if (!Owner || !Parent) return Out;
	FTransform At = Relative;
	At.SetScale3D(FVector::OneVector);
	for (UStaticMesh* M : LoadSet(Set))
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner);
		C->SetupAttachment(Parent);
		C->SetStaticMesh(M);
		C->SetRelativeTransform(At);
		// Hulls, or Complex-As-Simple (qr_check_art_collision.py sets it on
		// walk-in decks so doorways and stairs match what you see).
		if (QRCollisionCheck::BlocksPawns(M))
		{
			// Same profile as the clearing's wreck pieces: ground traces
			// for loot, plants and nodes (WorldStatic) pass through decks.
			C->SetCollisionProfileName(TEXT("BlockAllDynamic"));
			C->SetCanEverAffectNavigation(true);
		}
		else
		{
			// Overhead dressing (hoist, rupture) ships without hulls. A deck
			// listed here lost its hulls on import: walk-through.
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCanEverAffectNavigation(false);
			UE_LOG(LogTemp, Log, TEXT("[QRCollision] %s: %s has no collision (overhead dressing, or its hulls did not import)"),
				*Owner->GetName(), *M->GetName());
		}
		C->SetGenerateOverlapEvents(false);
		C->RegisterComponent();
		Out.Add(C);
	}
	return Out;
}
