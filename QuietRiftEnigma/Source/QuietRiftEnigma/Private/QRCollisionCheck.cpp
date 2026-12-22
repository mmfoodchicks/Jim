// Copyright Quiet Rift: Enigma

#include "QRCollisionCheck.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/Material.h"
#include "MaterialDomain.h"
#include "Materials/MaterialInstance.h"
#include "PhysicsEngine/BodySetup.h"
#include "UObject/ObjectKey.h"
#include "UObject/UObjectIterator.h"

// Named, not anonymous: unity builds merge this file with others.
namespace QRCollisionCheckDetail
{
	TSet<FObjectKey>& Warned()
	{
		static TSet<FObjectKey> Set;
		return Set;
	}

	FString Short(const UObject* Object)
	{
		return Object ? Object->GetName() : FString(TEXT("<none>"));
	}

	// Why this slot would draw the engine checkerboard (or a flat, stretched
	// fill), or empty when it looks fine.
	FString SlotProblem(const UStaticMeshComponent* C, int32 Slot)
	{
		const UMaterialInterface* M = C->GetMaterial(Slot);
		if (!M) return TEXT("no material: engine default (checkerboard)");
		const UMaterial* Base = M->GetMaterial();
		if (!Base || Base == UMaterial::GetDefaultMaterial(MD_Surface))
			return TEXT("resolves to the engine default material (checkerboard)");
		if (Base->GetName().Contains(TEXT("WorldGridMaterial")))
			return TEXT("WorldGridMaterial (checkerboard)");
		if (Cast<UInstancedStaticMeshComponent>(C) && !Base->bUsedWithInstancedStaticMeshes)
			return FString::Printf(TEXT("%s lacks 'Used with Instanced Static Meshes': instances draw the checkerboard"),
				*Base->GetName());
		const UStaticMesh* Mesh = C->GetStaticMesh();
		if (Mesh && Mesh->IsNaniteEnabled() && !Base->bUsedWithNanite)
			return FString::Printf(TEXT("%s lacks 'Used with Nanite' on a Nanite mesh"), *Base->GetName());
		const EBlendMode Blend = Base->GetBlendMode();
		if (Mesh && Mesh->IsNaniteEnabled() && Blend != BLEND_Opaque && Blend != BLEND_Masked)
			return TEXT("translucent material on a Nanite mesh (Nanite draws the default material)");
		if (const UMaterialInstance* MI = Cast<UMaterialInstance>(M))
		{
			for (const TCHAR* Param : {TEXT("BaseColorTex"), TEXT("NormalTex"), TEXT("ORMTex")})
			{
				UTexture* Tex = nullptr;
				if (!MI->GetTextureParameterValue(FHashedMaterialParameterInfo(FName(Param)), Tex, false)) continue;
				if (!Tex) return FString::Printf(TEXT("%s has no %s"), *MI->GetName(), Param);
				if (Tex->GetName() == TEXT("DefaultTexture"))
					return FString::Printf(TEXT("%s %s is the engine DefaultTexture (grey checker)"), *MI->GetName(), Param);
			}
		}
		if (Mesh && Mesh->GetNumUVChannels(0) == 0)
			return TEXT("mesh has no UVs: texture is smeared (stretched)");
		return FString();
	}

	void Diagnose(const TArray<FString>& Args, UWorld* World)
	{
		if (!World) return;
		const APlayerController* PC = World->GetFirstPlayerController();
		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		if (!Pawn)
		{
			UE_LOG(LogTemp, Warning, TEXT("[QRDiag] No player pawn to measure from."));
			return;
		}
		const double Radius = Args.Num() > 0 ? FMath::Max(1.0, FCString::Atod(*Args[0])) * 100.0 : 6000.0;
		const FVector Here = Pawn->GetActorLocation();
		int32 Checked = 0, NoCollision = 0, BadSlots = 0;
		UE_LOG(LogTemp, Log, TEXT("[QRDiag] Wrecks and props within %.0f m of %s"), Radius * .01, *Here.ToString());
		for (TObjectIterator<UStaticMeshComponent> It; It; ++It)
		{
			UStaticMeshComponent* C = *It;
			if (!C || C->GetWorld() != World || !C->IsRegistered() || !C->GetStaticMesh()) continue;
			if (FVector::Dist(C->Bounds.Origin, Here) > Radius + C->Bounds.SphereRadius) continue;
			const UStaticMesh* Mesh = C->GetStaticMesh();
			const FString Who = FString::Printf(TEXT("%s/%s (%s)"), *Short(C->GetOwner()), *C->GetName(), *Mesh->GetName());
			++Checked;
			const bool bWantsBlock = C->IsCollisionEnabled() &&
				C->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block;
			if (bWantsBlock && !QRCollisionCheck::BlocksPawns(Mesh))
			{
				++NoCollision;
				UE_LOG(LogTemp, Warning, TEXT("[QRDiag] WALK-THROUGH %s: component blocks Pawn but the mesh has no simple collision and is not Complex-As-Simple"), *Who);
			}
			else if (!C->IsCollisionEnabled() && C->Bounds.BoxExtent.GetMax() > 150.0 &&
				!Cast<UInstancedStaticMeshComponent>(C))
			{
				UE_LOG(LogTemp, Log, TEXT("[QRDiag] no collision (decor) %s"), *Who);
			}
			const TArray<FStaticMaterial>& Slots = Mesh->GetStaticMaterials();
			for (int32 I = 0; I < C->GetNumMaterials(); ++I)
			{
				const FString Problem = SlotProblem(C, I);
				if (Problem.IsEmpty()) continue;
				++BadSlots;
				UE_LOG(LogTemp, Warning, TEXT("[QRDiag] MATERIAL %s slot %d '%s': %s"), *Who, I,
					Slots.IsValidIndex(I) ? *Slots[I].MaterialSlotName.ToString() : TEXT("?"), *Problem);
			}
		}
		UE_LOG(LogTemp, Log, TEXT("[QRDiag] %d components checked: %d walk-through, %d material slots flagged. Exposure is not a material fault: compare with r.EyeAdaptation 0 / qr_setup_sky run(exposure_ev=...)."),
			Checked, NoCollision, BadSlots);
	}

	FAutoConsoleCommandWithWorldAndArgs DiagnoseCommand(
		TEXT("qr.DiagnoseWrecks"),
		TEXT("qr.DiagnoseWrecks [radius m = 60]: list nearby meshes that block pawns without collision, and material slots that draw the checkerboard or a stretched fill."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Diagnose));
}

namespace QRCollisionCheck
{
	using namespace QRCollisionCheckDetail;

	bool BlocksPawns(const UStaticMesh* Mesh)
	{
		const UBodySetup* Body = Mesh ? Mesh->GetBodySetup() : nullptr;
		if (!Body) return false;
		return Body->AggGeom.GetElementCount() > 0 || Body->CollisionTraceFlag == CTF_UseComplexAsSimple;
	}

	bool GuardPawnCollision(UStaticMeshComponent* C, double MaxFallbackCm)
	{
		UStaticMesh* Mesh = C ? C->GetStaticMesh() : nullptr;
		if (!Mesh) return false;
		if (BlocksPawns(Mesh)) return true;
		const FBox Local = Mesh->GetBoundingBox();
		const FVector Scaled = Local.GetSize() * C->GetComponentScale().GetAbs();
		const bool bSmall = Scaled.GetMax() <= MaxFallbackCm;
		bool bSeen = false;
		Warned().Add(FObjectKey(Mesh), &bSeen);
		if (!bSeen)
		{
			UE_LOG(LogTemp, Warning,
				TEXT("[QRCollision] %s has no simple collision and is not Complex-As-Simple: pawns walk through it%s. Run qr_check_art_collision.run() in the editor."),
				*Mesh->GetName(), bSmall ? TEXT(" (bounds box added at runtime)") : TEXT(""));
		}
		if (!bSmall || !C->GetOwner()) return false;
		UBoxComponent* Box = NewObject<UBoxComponent>(C->GetOwner());
		Box->SetupAttachment(C);
		Box->SetRelativeLocation(Local.GetCenter());
		Box->InitBoxExtent(Local.GetExtent());
		Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		Box->SetGenerateOverlapEvents(false);
		Box->SetCanEverAffectNavigation(C->CanEverAffectNavigation());
		Box->RegisterComponent();
		return true;
	}
}
