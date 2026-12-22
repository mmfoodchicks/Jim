#include "QRNPCAppearance.h"
#include "QRNPCActor.h"
#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/RandomStream.h"
#include "Misc/Crc.h"
#include "ReferenceSkeleton.h"

// ─────────────────────────────────────────────────────────────────────
// Asset paths. The QuantumCharacter pack is borrowed content: these
// pieces are referenced, never edited. Its skeleton was rigged on the
// UE5 mannequin's: every body bone sits exactly where Manny's does
// (checked bone by bone, 0.0 cm apart), so Manny's MM_ clips drive it
// without stretching.
// ─────────────────────────────────────────────────────────────────────
namespace
{
	const TCHAR* const QCMod = TEXT("/Game/QuantumCharacter/Mesh/Modules/");

	const TCHAR* const MannyPaths[] = {
		TEXT("/Game/ControlRig/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"),
		TEXT("/Game/ControlRig/Characters/Mannequins/Meshes/SKM_Manny.SKM_Manny"),
	};
	const TCHAR* const QuinnPaths[] = {
		TEXT("/Game/ControlRig/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple"),
		TEXT("/Game/ControlRig/Characters/Mannequins/Meshes/SKM_Quinn.SKM_Quinn"),
	};
	static_assert(UE_ARRAY_COUNT(MannyPaths) == UE_ARRAY_COUNT(QuinnPaths), "body path lists pair up");

	// Tintable copies of the pack's cloth materials, built by
	// Tools/EditorScripts/qr_setup_characters.py.
	const TCHAR* const TintMaterialDir = TEXT("/Game/QuietRift/Characters/Materials/");

	// A feminine kit, rigged to the UE5 mannequin skeleton in Quinn's
	// proportions (bind pose = SKM_Quinn), is not in the project yet.
	// When one lands at these paths it is used with Quinn as the leader.
	const TCHAR* const FemKitDir = TEXT("/Game/QuietRift/Characters/Feminine/");

	// Bones the kit is skinned to. A leader without them (a Blueprint
	// body on another skeleton) is not dressed.
	const TCHAR* const RequiredBones[] = {
		TEXT("pelvis"), TEXT("spine_05"), TEXT("neck_02"), TEXT("head"),
		TEXT("upperarm_l"), TEXT("lowerarm_r"), TEXT("hand_l"),
		TEXT("thigh_l"), TEXT("calf_r"), TEXT("foot_r"), TEXT("ball_l"),
	};

	enum class ETintSlot : uint8 { None, Shirt, Pants, Gear };

	ETintSlot TintSlotForMaterial(const FString& MaterialName)
	{
		// Material asset names as the pack ships them ("M_Jeasn" is the
		// pack's own spelling).
		if (MaterialName.StartsWith(TEXT("M_Shirt")))      return ETintSlot::Shirt;
		if (MaterialName.StartsWith(TEXT("M_Jea")))        return ETintSlot::Pants;
		if (MaterialName.StartsWith(TEXT("M_Bulletproof"))
			|| MaterialName.StartsWith(TEXT("M_Drops"))
			|| MaterialName.StartsWith(TEXT("M_Holster"))
			|| MaterialName.StartsWith(TEXT("M_Cap")))     return ETintSlot::Gear;
		return ETintSlot::None;
	}

	// Average fabric colour (linear). qr_setup_characters.py normalises
	// each texture by its own mean, so these are what the cloth reads as
	// overall, with the scan's weave and wear kept.
	const FLinearColor CivilianShirts[] = {
		{0.10f, 0.13f, 0.20f}, // faded navy
		{0.20f, 0.20f, 0.12f}, // olive
		{0.30f, 0.13f, 0.07f}, // rust
		{0.07f, 0.07f, 0.08f}, // charcoal
		{0.33f, 0.28f, 0.20f}, // sand
		{0.08f, 0.16f, 0.10f}, // forest
		{0.18f, 0.20f, 0.25f}, // slate
		{0.20f, 0.07f, 0.07f}, // maroon
		{0.25f, 0.25f, 0.24f}, // ash
	};
	const FLinearColor GuardShirts[]   = { {0.12f, 0.13f, 0.08f}, {0.10f, 0.11f, 0.09f}, {0.14f, 0.12f, 0.08f} };
	const FLinearColor MedicShirts[]   = { {0.55f, 0.57f, 0.58f}, {0.45f, 0.55f, 0.60f} };
	const FLinearColor ScoutShirts[]   = { {0.14f, 0.18f, 0.10f}, {0.20f, 0.17f, 0.11f} };
	const FLinearColor VeteranShirts[] = { {0.06f, 0.08f, 0.12f}, {0.09f, 0.09f, 0.07f} };
	const FLinearColor RaiderShirts[]  = { {0.03f, 0.03f, 0.03f}, {0.10f, 0.02f, 0.02f} };

	const FLinearColor Pants[] = {
		{0.05f, 0.08f, 0.14f}, // denim
		{0.12f, 0.12f, 0.12f}, // grey
		{0.18f, 0.15f, 0.10f}, // khaki
		{0.06f, 0.06f, 0.05f}, // black
		{0.15f, 0.09f, 0.05f}, // brown
	};
	const FLinearColor RaiderPants[] = { {0.03f, 0.03f, 0.03f}, {0.05f, 0.04f, 0.03f} };

	const FLinearColor GearCivilian[] = { {0.18f, 0.12f, 0.06f}, {0.12f, 0.12f, 0.10f}, {0.22f, 0.19f, 0.13f} };
	const FLinearColor GearGuard[]    = { {0.09f, 0.10f, 0.07f} };
	const FLinearColor GearScout[]    = { {0.16f, 0.14f, 0.09f} };
	const FLinearColor GearVeteran[]  = { {0.07f, 0.07f, 0.07f} };
	const FLinearColor GearRaider[]   = { {0.04f, 0.03f, 0.03f} };

	template <int32 N>
	FLinearColor Pick(const FLinearColor (&Pool)[N], FRandomStream& Rng)
	{
		return Pool[Rng.RandRange(0, N - 1)];
	}

	// Per-world asset cache: a found asset is kept weakly, a missing one
	// is not looked up again (each miss would be a failed disk lookup per
	// NPC). Reset when the world changes, so running the setup script
	// between PIE sessions is picked up.
	struct FAssetCache
	{
		TWeakObjectPtr<const UWorld> World;
		TMap<FString, TWeakObjectPtr<UObject>> Found;
		TSet<FString> Missing;
		TSet<FString> Warned;
	};
	FAssetCache& Cache(const UWorld* World)
	{
		// Shared by every live world (two PIE clients share one cache);
		// cleared once the world it started with is gone.
		static FAssetCache C;
		if (!C.World.IsValid())
		{
			C.World = World;
			C.Found.Reset();
			C.Missing.Reset();
			C.Warned.Reset();
		}
		return C;
	}

	template <typename T>
	T* LoadCached(const UWorld* World, const FString& Path)
	{
		FAssetCache& C = Cache(World);
		if (C.Missing.Contains(Path)) return nullptr;
		if (const TWeakObjectPtr<UObject>* Hit = C.Found.Find(Path))
		{
			if (T* Obj = Cast<T>(Hit->Get())) return Obj;
		}
		T* Obj = LoadObject<T>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (Obj) C.Found.Add(Path, Obj);
		else     C.Missing.Add(Path);
		return Obj;
	}

	// One warning per message per world.
	void WarnOnce(const UWorld* World, const FString& Message)
	{
		FAssetCache& C = Cache(World);
		if (C.Warned.Contains(Message)) return;
		C.Warned.Add(Message);
		UE_LOG(LogTemp, Warning, TEXT("[QRCast] %s"), *Message);
	}

	FString AssetPath(const TCHAR* Dir, const TCHAR* Name)
	{
		return FString::Printf(TEXT("%s%s.%s"), Dir, Name, Name);
	}

	struct FPiece
	{
		const TCHAR* Dir;
		const TCHAR* Name;
		bool bRequired;
	};

	// Swap each tintable cloth slot for a dynamic instance of our tint
	// material. Index 0 is the original: a missing tint material leaves
	// the pack's colour.
	void TintPart(UMeshComponent* Part, const UWorld* World,
		const FLinearColor& Shirt, const FLinearColor& Trousers, const FLinearColor& Gear)
	{
		for (int32 i = 0; i < Part->GetNumMaterials(); ++i)
		{
			UMaterialInterface* Orig = Part->GetMaterial(i);
			if (!Orig) continue;
			const FString OrigName = Orig->GetName();
			const ETintSlot Slot = TintSlotForMaterial(OrigName);
			if (Slot == ETintSlot::None) continue;

			const FString MIName = FString::Printf(TEXT("MI_QRChar_%s"), *OrigName);
			UMaterialInterface* Tintable = LoadCached<UMaterialInterface>(World,
				AssetPath(TintMaterialDir, *MIName));
			if (!Tintable)
			{
				WarnOnce(World, FString::Printf(
					TEXT("no %s -- clothes keep the pack colours. Run qr_setup_characters.run() once."),
					*MIName));
				continue;
			}
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Tintable, Part);
			if (!MID) continue;
			const FLinearColor Color = Slot == ETintSlot::Shirt ? Shirt
				: Slot == ETintSlot::Pants ? Trousers : Gear;
			MID->SetVectorParameterValue(TEXT("Tint"), Color);
			MID->SetScalarParameterValue(TEXT("TintAmount"), 0.88f);
			Part->SetMaterial(i, MID);
		}
	}

	USkeletalMeshComponent* AddFollower(AQRNPCActor* NPC, USkeletalMeshComponent* Leader,
		USkeletalMesh* Mesh)
	{
		USkeletalMeshComponent* Part = NewObject<USkeletalMeshComponent>(NPC, NAME_None, RF_Transient);
		if (!Part) return nullptr;
		Part->SetupAttachment(Leader);
		Part->SetSkeletalMesh(Mesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		// Bounds come from the (animated) leader; the follower picks its
		// own LOD from screen size instead of the leader's forced LOD 0.
		Part->bUseBoundsFromLeaderPoseComponent = true;
		Part->bSyncAttachParentLOD = false;
		Part->RegisterComponent();
		Part->SetLeaderPoseComponent(Leader);
		return Part;
	}
}


namespace QRAppearance
{
	EQRBodyType BodyTypeForName(const FString& Name)
	{
		static const TCHAR* const FeminineNames[] = {
			TEXT("Asha"), TEXT("Cyra"), TEXT("Enna"), TEXT("Iona"),
		};
		static const TCHAR* const MasculineNames[] = {
			TEXT("Bram"), TEXT("Dev"), TEXT("Frey"), TEXT("Goran"), TEXT("Hale"),
			TEXT("Tarin"), TEXT("Marek"),
		};
		for (const TCHAR* N : FeminineNames)  if (Name.Equals(N, ESearchCase::IgnoreCase)) return EQRBodyType::Feminine;
		for (const TCHAR* N : MasculineNames) if (Name.Equals(N, ESearchCase::IgnoreCase)) return EQRBodyType::Masculine;
		return (FCrc::StrCrc32(*Name.ToLower()) & 1u) ? EQRBodyType::Feminine : EQRBodyType::Masculine;
	}

	int32 SeedForName(const FString& Name)
	{
		const int32 Seed = static_cast<int32>(FCrc::StrCrc32(*Name.ToLower()) & 0x7fffffffu);
		return Seed != 0 ? Seed : 1;
	}

	EQRNPCUniform UniformForRole(EQRNPCRole Role)
	{
		switch (Role)
		{
		case EQRNPCRole::Guard:     return EQRNPCUniform::Guard;
		case EQRNPCRole::Hunter:
		case EQRNPCRole::Scout:     return EQRNPCUniform::Scout;
		case EQRNPCRole::Medic:     return EQRNPCUniform::Medic;
		case EQRNPCRole::Leader:    return EQRNPCUniform::Veteran;
		case EQRNPCRole::Gatherer:
		case EQRNPCRole::Hauler:
		case EQRNPCRole::Builder:
		case EQRNPCRole::Miner:
		case EQRNPCRole::Farmer:
		case EQRNPCRole::Engineer:  return EQRNPCUniform::Worker;
		default:                    return EQRNPCUniform::Civilian;
		}
	}

	USkeletalMesh* LoadLeaderBody(EQRBodyType BodyType, const UWorld* World)
	{
		const bool bFem = BodyType == EQRBodyType::Feminine;
		// Own body first; the other body beats no body.
		TArray<const TCHAR*, TInlineAllocator<4>> Order;
		Order.Append(bFem ? QuinnPaths : MannyPaths, UE_ARRAY_COUNT(MannyPaths));
		Order.Append(bFem ? MannyPaths : QuinnPaths, UE_ARRAY_COUNT(QuinnPaths));
		for (const TCHAR* P : Order)
		{
			if (USkeletalMesh* M = LoadCached<USkeletalMesh>(World, P)) return M;
		}
		return nullptr;
	}

	bool IsFallbackMannequin(const USkeletalMesh* Mesh)
	{
		if (!Mesh) return false;
		// Any stock mannequin copy: qr_assign_npc_appearance.py stamps
		// the first one it finds (ControlRig, FreeAnimsMixPack,
		// DynamicFalling...) on the class defaults. The whole
		// QuantumCharacter mesh is on its own skeleton, which the MM_
		// clips can't play, and the engine's debug cube is a placeholder.
		const FString Name = Mesh->GetName();
		if (Name.StartsWith(TEXT("SKM_Manny")) || Name.StartsWith(TEXT("SKM_Quinn"))) return true;
		if (Name == TEXT("SkeletalCube")) return true;
		return Mesh->GetPathName().StartsWith(TEXT("/Game/QuantumCharacter/"));
	}

	bool DressNPC(AQRNPCActor* NPC, const FQRNPCAppearance& Look,
		TArray<TObjectPtr<UPrimitiveComponent>>& OutParts)
	{
		USkeletalMeshComponent* Leader = NPC ? NPC->MeshComp.Get() : nullptr;
		USkeletalMesh* LeaderMesh = Leader ? Leader->GetSkeletalMeshAsset() : nullptr;
		const UWorld* World = NPC ? NPC->GetWorld() : nullptr;
		if (!LeaderMesh || !World) return false;

		const FReferenceSkeleton& LeaderRef = LeaderMesh->GetRefSkeleton();
		for (const TCHAR* Bone : RequiredBones)
		{
			if (LeaderRef.FindBoneIndex(FName(Bone)) == INDEX_NONE)
			{
				WarnOnce(World, FString::Printf(
					TEXT("%s's body %s has no '%s' bone -- not the UE5 mannequin skeleton, no outfit"),
					*NPC->GetName(), *LeaderMesh->GetName(), Bone));
				return false;
			}
		}

		// Fixed draw order keeps a person's colours stable when only the
		// uniform changes.
		FRandomStream Rng(Look.Seed);
		const int32 Roll = Rng.RandRange(0, 11);

		FLinearColor ShirtColor, PantsColor, GearColor;
		switch (Look.Uniform)
		{
		case EQRNPCUniform::Guard:   ShirtColor = Pick(GuardShirts, Rng);   break;
		case EQRNPCUniform::Medic:   ShirtColor = Pick(MedicShirts, Rng);   break;
		case EQRNPCUniform::Scout:   ShirtColor = Pick(ScoutShirts, Rng);   break;
		case EQRNPCUniform::Veteran: ShirtColor = Pick(VeteranShirts, Rng); break;
		case EQRNPCUniform::Raider:  ShirtColor = Pick(RaiderShirts, Rng);  break;
		default:                     ShirtColor = Pick(CivilianShirts, Rng); break;
		}
		PantsColor = Look.Uniform == EQRNPCUniform::Raider ? Pick(RaiderPants, Rng) : Pick(Pants, Rng);
		switch (Look.Uniform)
		{
		case EQRNPCUniform::Guard:   GearColor = Pick(GearGuard, Rng);    break;
		case EQRNPCUniform::Scout:   GearColor = Pick(GearScout, Rng);    break;
		case EQRNPCUniform::Veteran: GearColor = Pick(GearVeteran, Rng);  break;
		case EQRNPCUniform::Raider:  GearColor = Pick(GearRaider, Rng);   break;
		default:                     GearColor = Pick(GearCivilian, Rng); break;
		}

		TArray<FPiece> Pieces;
		bool bCap = false;
		if (Look.BodyType == EQRBodyType::Feminine)
		{
			Pieces = {
				{ FemKitDir, TEXT("SKM_QRF_Head"),  true },
				{ FemKitDir, TEXT("SKM_QRF_Arms"),  true },
				{ FemKitDir, TEXT("SKM_QRF_Shirt"), true },
				{ FemKitDir, TEXT("SKM_QRF_Pants"), true },
			};
		}
		else if (Look.Uniform == EQRNPCUniform::Raider)
		{
			// The pack's whole kitted soldier in one mesh: vest, pouches,
			// holster, cap and patch, all dyed dark.
			Pieces = { { TEXT("/Game/QuantumCharacter/Mesh/"), TEXT("SKM_QuantumCharacter"), true } };
		}
		else
		{
			Pieces = {
				{ QCMod, TEXT("SKM_Head"),               true },
				{ QCMod, TEXT("SKM_Arms"),               true },
				{ QCMod, TEXT("SKM_Shirt_RolledUp_Blue"), true },
				{ QCMod, TEXT("SKM_Jeans"),              true },
			};
			const FPiece Vest    { QCMod, TEXT("SKM_Bulletproof_Bege"),  false };
			const FPiece Pouches { QCMod, TEXT("SKM_Drops_1_Bege"),      false };
			const FPiece Holster { QCMod, TEXT("SKM_Holster_Hard_Bege"), false };
			const FPiece Patch   { QCMod, TEXT("SKM_Patch_Back"),        false };
			switch (Look.Uniform)
			{
			case EQRNPCUniform::Worker:
				Pieces.Add(Pouches);
				bCap = Roll % 3 == 0;
				break;
			case EQRNPCUniform::Guard:
				Pieces.Add(Vest);
				Pieces.Add(Holster);
				break;
			case EQRNPCUniform::Scout:
				Pieces.Add(Pouches);
				bCap = true;
				break;
			case EQRNPCUniform::Veteran:
				Pieces.Add(Vest);
				Pieces.Add(Patch);
				if (Roll % 2 == 0) Pieces.Add(Holster);
				break;
			case EQRNPCUniform::Civilian:
				bCap = Roll % 4 == 0;
				break;
			default:
				break;
			}
		}

		const int32 FirstNew = OutParts.Num();
		auto Undo = [&OutParts, FirstNew]()
		{
			for (int32 i = OutParts.Num() - 1; i >= FirstNew; --i)
			{
				if (UPrimitiveComponent* P = OutParts[i]) P->DestroyComponent();
			}
			OutParts.SetNum(FirstNew);
		};

		for (const FPiece& Piece : Pieces)
		{
			USkeletalMesh* Mesh = LoadCached<USkeletalMesh>(World, AssetPath(Piece.Dir, Piece.Name));
			if (!Mesh)
			{
				if (Piece.bRequired)
				{
					WarnOnce(World, Look.BodyType == EQRBodyType::Feminine
						? FString::Printf(TEXT("no photoreal feminine kit yet (%s%s) -- feminine bodies stay on the Quinn mannequin"),
							Piece.Dir, Piece.Name)
						: FString::Printf(TEXT("missing %s%s -- villagers stay on the mannequin"),
							Piece.Dir, Piece.Name));
					Undo();
					return false;
				}
				WarnOnce(World, FString::Printf(TEXT("missing optional piece %s%s"), Piece.Dir, Piece.Name));
				continue;
			}
			USkeletalMeshComponent* Part = AddFollower(NPC, Leader, Mesh);
			if (!Part)
			{
				if (Piece.bRequired) { Undo(); return false; }
				continue;
			}
			TintPart(Part, World, ShirtColor, PantsColor, GearColor);
			OutParts.Add(Part);
		}

		// The cap is a static mesh. When it was exported in character
		// space (sitting at head height, as the pack's other pieces are),
		// pin it to the head bone at the inverse of the head's bind pose
		// so it rides the animated head. A cap authored at the origin has
		// no known offset and is skipped.
		if (bCap)
		{
			const int32 HeadIdx = LeaderRef.FindBoneIndex(TEXT("head"));
			UStaticMesh* CapMesh = LoadCached<UStaticMesh>(World, AssetPath(QCMod, TEXT("SM_Cap_Bege")));
			if (CapMesh && HeadIdx != INDEX_NONE)
			{
				const FBoxSphereBounds B = CapMesh->GetBounds();
				if (B.Origin.Z > 120.0f && B.Origin.Z < 220.0f)
				{
					const FTransform HeadRef =
						FAnimationRuntime::GetComponentSpaceTransformRefPose(LeaderRef, HeadIdx);
					UStaticMeshComponent* Cap = NewObject<UStaticMeshComponent>(NPC, NAME_None, RF_Transient);
					Cap->SetupAttachment(Leader, TEXT("head"));
					Cap->SetStaticMesh(CapMesh);
					Cap->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					Cap->SetGenerateOverlapEvents(false);
					Cap->SetCanEverAffectNavigation(false);
					Cap->SetRelativeTransform(HeadRef.Inverse());
					Cap->RegisterComponent();
					TintPart(Cap, World, ShirtColor, PantsColor, GearColor);
					OutParts.Add(Cap);
				}
				else
				{
					WarnOnce(World, FString::Printf(
						TEXT("SM_Cap_Bege is centred at Z=%.0f, not at head height -- caps skipped"),
						B.Origin.Z));
				}
			}
		}

		return OutParts.Num() > FirstNew;
	}
}
