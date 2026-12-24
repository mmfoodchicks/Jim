#include "QRNPCAppearance.h"
#include "QRCharacterCustomizationLibrary.h"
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
#include "Misc/PackageName.h"
#include "ReferenceSkeleton.h"

// ─────────────────────────────────────────────────────────────────────
// Asset paths. The QuantumCharacter pack is borrowed content: these
// pieces are referenced, never edited. Its skeleton was rigged on the
// UE5 mannequin's: every body bone sits exactly where Manny's does
// (checked bone by bone, 0.0 cm apart), so Manny's MM_ clips drive it
// without stretching.
// ─────────────────────────────────────────────────────────────────────
namespace QRWardrobe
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

	// More heads, hair and beards are found by their file names, counted up
	// from here until a number is missing: SKM_QRM_Head_02.., SKM_QRM_Hair_01..,
	// SKM_QRM_Beard_01.. in this folder, SKM_QRF_... in the feminine one.
	// None exist yet (ART_NEEDED.md); the creator shows a row once they do.
	const TCHAR* const MascKitDir = TEXT("/Game/QuietRift/Characters/Masculine/");

	// Bones the kit is skinned to. A leader without them (a Blueprint
	// body on another skeleton) is not dressed.
	const TCHAR* const RequiredBones[] = {
		TEXT("pelvis"), TEXT("spine_05"), TEXT("neck_02"), TEXT("head"),
		TEXT("upperarm_l"), TEXT("lowerarm_r"), TEXT("hand_l"),
		TEXT("thigh_l"), TEXT("calf_r"), TEXT("foot_r"), TEXT("ball_l"),
	};

	enum class ETintSlot : uint8 { None, Shirt, Pants, Gear, Skin, Eyes };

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
		if (MaterialName == TEXT("M_Head") || MaterialName == TEXT("M_Arms")) return ETintSlot::Skin;
		if (MaterialName.StartsWith(TEXT("MI_Eye")))       return ETintSlot::Eyes;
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
		FString Name;
		bool bRequired;
		bool bHair = false;
	};

	// Everything that is dyed on one person. Skin, eyes and hair are only set
	// for players; villagers keep the scan's own.
	struct FPaints
	{
		FLinearColor Shirt, Trousers, Gear;
		TOptional<FLinearColor> Skin, Eyes, Hair;
	};

	const FName IrisParam(TEXT("IrisColor"));   // of the pack's own eye material

	// Swap each tintable cloth slot for a dynamic instance of our tint
	// material. Index 0 is the original: a missing tint material leaves
	// the pack's colour.
	void TintPart(UMeshComponent* Part, const UWorld* World, const FPaints& Paints)
	{
		for (int32 i = 0; i < Part->GetNumMaterials(); ++i)
		{
			UMaterialInterface* Orig = Part->GetMaterial(i);
			if (!Orig) continue;
			const FString OrigName = Orig->GetName();
			const ETintSlot Slot = TintSlotForMaterial(OrigName);
			if (Slot == ETintSlot::None) continue;
			if (Slot == ETintSlot::Eyes)
			{
				if (!Paints.Eyes) continue;
				if (UMaterialInstanceDynamic* Iris = UMaterialInstanceDynamic::Create(Orig, Part))
				{
					Iris->SetVectorParameterValue(IrisParam, *Paints.Eyes);
					Part->SetMaterial(i, Iris);
				}
				continue;
			}
			if (Slot == ETintSlot::Skin && !Paints.Skin) continue;

			const FString MIName = FString::Printf(TEXT("MI_QRChar_%s"), *OrigName);
			UMaterialInterface* Tintable = LoadCached<UMaterialInterface>(World,
				AssetPath(TintMaterialDir, *MIName));
			if (!Tintable)
			{
				WarnOnce(World, FString::Printf(
					TEXT("no %s -- it keeps the pack's own colour. Run qr_setup_characters.run() once."),
					*MIName));
				continue;
			}
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Tintable, Part);
			if (!MID) continue;
			const FLinearColor Color = Slot == ETintSlot::Skin ? *Paints.Skin
				: Slot == ETintSlot::Shirt ? Paints.Shirt
				: Slot == ETintSlot::Pants ? Paints.Trousers : Paints.Gear;
			MID->SetVectorParameterValue(TEXT("Tint"), Color);
			MID->SetScalarParameterValue(TEXT("TintAmount"), 0.88f);   // the skin graph has no such number
			Part->SetMaterial(i, MID);
		}
	}

	// Hair that may come later: its material is asked for a vector called
	// HairColor or Tint, whichever it has.
	void DyeHair(UMeshComponent* Part, const FLinearColor& Color)
	{
		for (int32 i = 0; i < Part->GetNumMaterials(); ++i)
		{
			UMaterialInterface* Orig = Part->GetMaterial(i);
			UMaterialInstanceDynamic* MID = Orig ? UMaterialInstanceDynamic::Create(Orig, Part) : nullptr;
			if (!MID) continue;
			MID->SetVectorParameterValue(TEXT("HairColor"), Color);
			MID->SetVectorParameterValue(TEXT("Tint"), Color);
			Part->SetMaterial(i, MID);
		}
	}

	USkeletalMeshComponent* AddFollower(AActor* Host, USkeletalMeshComponent* Leader,
		USkeletalMesh* Mesh)
	{
		USkeletalMeshComponent* Part = NewObject<USkeletalMeshComponent>(Host, NAME_None, RF_Transient);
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
		Part->SetOwnerNoSee(Leader->bOwnerNoSee);
		Part->RegisterComponent();
		Part->SetLeaderPoseComponent(Leader);
		return Part;
	}

	// The cap is only usable when it was exported in character space, at head height.
	bool CapSitsAtHead(const UStaticMesh* CapMesh)
	{
		const double Z = CapMesh ? CapMesh->GetBounds().Origin.Z : 0.0;
		return Z > 120.0 && Z < 220.0;
	}

	// ── What a player can wear ─────────────────────────────────
	const TCHAR* DirFor(bool bFem) { return bFem ? FemKitDir : MascKitDir; }

	FString NumberedPiece(bool bFem, const TCHAR* What, int32 Number)
	{
		return FString::Printf(TEXT("SKM_QR%s_%s_%02d"), bFem ? TEXT("F") : TEXT("M"), What, Number);
	}

	// How many of a numbered piece there are, counted from First up to Last.
	int32 CountOf(bool bFem, const TCHAR* What, int32 First, int32 Last)
	{
		int32 Found = 0;
		for (int32 N = First; N <= Last; ++N, ++Found)
		{
			if (!FPackageName::DoesPackageExist(DirFor(bFem) + NumberedPiece(bFem, What, N))) break;
		}
		return Found;
	}

	// Head first, then arms, shirt and trousers. Head 0 is the kit's own.
	TArray<FPiece> BaseClothes(bool bFem, int32 Head)
	{
		TArray<FPiece> Out;
		if (Head > 0 && FPackageName::DoesPackageExist(DirFor(bFem) + NumberedPiece(bFem, TEXT("Head"), Head + 1)))
		{
			Out.Add(FPiece{ DirFor(bFem), NumberedPiece(bFem, TEXT("Head"), Head + 1), true });
		}
		else
		{
			Out.Add(bFem ? FPiece{ FemKitDir, TEXT("SKM_QRF_Head"), true } : FPiece{ QCMod, TEXT("SKM_Head"), true });
		}
		if (bFem)
		{
			for (const TCHAR* Name : { TEXT("SKM_QRF_Arms"), TEXT("SKM_QRF_Shirt"), TEXT("SKM_QRF_Pants") })
				Out.Add(FPiece{ FemKitDir, Name, true });
			return Out;
		}
		for (const TCHAR* Name : { TEXT("SKM_Arms"), TEXT("SKM_Shirt_RolledUp_Blue"), TEXT("SKM_Jeans") })
			Out.Add(FPiece{ QCMod, Name, true });
		return Out;
	}

	// The vest is not offered: it is armour in this game, and nobody should look
	// protected who is not.
	struct FExtra { QRLook::Piece Bit; const TCHAR* Name; };
	const FExtra Extras[] = {
		{ QRLook::Pouches, TEXT("SKM_Drops_1_Bege") },
		{ QRLook::Holster, TEXT("SKM_Holster_Hard_Bege") },
		{ QRLook::Patch,   TEXT("SKM_Patch_Back") },
	};

	// Builds the pieces on a leader (a UE5 mannequin skeleton). False = nothing
	// built: a required piece is missing or the body is on another skeleton.
	bool Wear(AActor* Host, USkeletalMeshComponent* Leader, const TArray<FPiece>& Pieces, bool bCap,
		const FPaints& Paints, TArray<TObjectPtr<UPrimitiveComponent>>& OutParts)
	{
		USkeletalMesh* LeaderMesh = Leader ? Leader->GetSkeletalMeshAsset() : nullptr;
		const UWorld* World = Host ? Host->GetWorld() : nullptr;
		if (!LeaderMesh || !World) return false;

		const FReferenceSkeleton& LeaderRef = LeaderMesh->GetRefSkeleton();
		for (const TCHAR* Bone : RequiredBones)
		{
			if (LeaderRef.FindBoneIndex(FName(Bone)) == INDEX_NONE)
			{
				WarnOnce(World, FString::Printf(
					TEXT("%s's body %s has no '%s' bone -- not the UE5 mannequin skeleton, no outfit"),
					*Host->GetName(), *LeaderMesh->GetName(), Bone));
				return false;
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
			USkeletalMesh* Mesh = LoadCached<USkeletalMesh>(World, AssetPath(Piece.Dir, *Piece.Name));
			if (!Mesh)
			{
				if (Piece.bRequired)
				{
					WarnOnce(World, Piece.Dir == FemKitDir
						? FString::Printf(TEXT("no photoreal feminine kit yet (%s%s) -- feminine bodies stay on the Quinn mannequin"),
							Piece.Dir, *Piece.Name)
						: FString::Printf(TEXT("missing %s%s -- people stay on the mannequin"),
							Piece.Dir, *Piece.Name));
					Undo();
					return false;
				}
				WarnOnce(World, FString::Printf(TEXT("missing optional piece %s%s"), Piece.Dir, *Piece.Name));
				continue;
			}
			USkeletalMeshComponent* Part = AddFollower(Host, Leader, Mesh);
			if (!Part)
			{
				if (Piece.bRequired) { Undo(); return false; }
				continue;
			}
			if (Piece.bHair && Paints.Hair) DyeHair(Part, *Paints.Hair);
			else TintPart(Part, World, Paints);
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
				if (CapSitsAtHead(CapMesh))
				{
					const FTransform HeadRef =
						FAnimationRuntime::GetComponentSpaceTransformRefPose(LeaderRef, HeadIdx);
					UStaticMeshComponent* Cap = NewObject<UStaticMeshComponent>(Host, NAME_None, RF_Transient);
					Cap->SetupAttachment(Leader, TEXT("head"));
					Cap->SetStaticMesh(CapMesh);
					Cap->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					Cap->SetGenerateOverlapEvents(false);
					Cap->SetCanEverAffectNavigation(false);
					Cap->SetRelativeTransform(HeadRef.Inverse());
					Cap->SetOwnerNoSee(Leader->bOwnerNoSee);
					Cap->RegisterComponent();
					TintPart(Cap, World, Paints);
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


namespace QRAppearance
{
	using namespace QRWardrobe;

	EQRBodyType BodyTypeForName(const FString& Name)
	{
		static const TCHAR* const FeminineNames[] = {
			TEXT("Agnieszka Wrona"), TEXT("Wanjiru Kamau"), TEXT("Siobhan Keane"), TEXT("Rhiannon Pugh"),
			TEXT("Oksana Hrytsenko"), TEXT("Paulette Gagnon"), TEXT("Ingunn Strand"), TEXT("Nazli Erdem"),
			TEXT("Khadija Ouazzani"),
			// Saves from before 24 December 2026.
			TEXT("Asha"), TEXT("Cyra"), TEXT("Enna"), TEXT("Iona"),
		};
		static const TCHAR* const MasculineNames[] = {
			TEXT("Craig Stubbs"), TEXT("Bogdan Lupu"), TEXT("Hyun-woo Seo"), TEXT("Edson Pacheco"),
			TEXT("Pritam Gill"), TEXT("Ramon Quispe"), TEXT("Theo Beckford"), TEXT("Duc Truong"),
			TEXT("Farid Tannous"), TEXT("Gintaras Petkus"), TEXT("Desmond Tull"),
			// Saves from before 24 December 2026.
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
		if (!NPC) return false;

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

		FPaints Paints;
		Paints.Shirt = ShirtColor;
		Paints.Trousers = PantsColor;
		Paints.Gear = GearColor;
		return Wear(NPC, NPC->MeshComp, Pieces, bCap, Paints, OutParts);
	}

	// ── Players ────────────────────────────────────────────

	QRLook::Kit KitFor(EQRBodyType BodyType, const UWorld* World)
	{
		QRLook::Kit Kit;
		const bool bFem = BodyType == EQRBodyType::Feminine;
		const USkeletalMesh* Own = LoadLeaderBody(BodyType, World);
		const USkeletalMesh* Other = LoadLeaderBody(bFem ? EQRBodyType::Masculine : EQRBodyType::Feminine, World);
		Kit.Bodies = !Own ? 0 : Own == Other ? 1 : 2;   // each falls back to the other's mesh
		if (!Own) return Kit;

		USkeletalMesh* Head = nullptr;
		Kit.Dressed = true;
		for (const FPiece& Piece : BaseClothes(bFem, 0))
		{
			USkeletalMesh* Mesh = LoadCached<USkeletalMesh>(World, AssetPath(Piece.Dir, *Piece.Name));
			if (!Mesh) { Kit.Dressed = false; return Kit; }
			if (!Head) Head = Mesh;   // the head is the first of them
		}
		Kit.Heads = 1 + CountOf(bFem, TEXT("Head"), 2, QRLook::MostHeads);
		Kit.Hairs = CountOf(bFem, TEXT("Hair"), 1, QRLook::MostHairs);
		Kit.Beards = CountOf(bFem, TEXT("Beard"), 1, QRLook::MostBeards);

		const auto Dye = [World](const TCHAR* PackMaterial)
		{
			return LoadCached<UMaterialInterface>(World,
				AssetPath(TintMaterialDir, *(FString(TEXT("MI_QRChar_")) + PackMaterial))) != nullptr;
		};
		// The dyes are copies of the masculine pack's own materials; another kit
		// brings its colours along until it has its own.
		if (bFem) return Kit;
		Kit.Skin = Dye(TEXT("M_Head")) && Dye(TEXT("M_Arms"));
		Kit.ShirtDye = Dye(TEXT("M_Shirt_RolledUp_Blue"));
		Kit.TrousersDye = Dye(TEXT("M_Jeasn"));
		Kit.GearDye = Dye(TEXT("M_Cap_Bege")) || Dye(TEXT("M_Drops_Tactical_Bege")) || Dye(TEXT("M_Holster_Hard_Bege"));
		for (const FSkeletalMaterial& Slot : Head->GetMaterials())
		{
			FLinearColor Now;
			if (Slot.MaterialInterface && TintSlotForMaterial(Slot.MaterialInterface->GetName()) == ETintSlot::Eyes
				&& Slot.MaterialInterface->GetVectorParameterValue(FHashedMaterialParameterInfo(IrisParam), Now)) Kit.Eyes = true;
		}
		if (CapSitsAtHead(LoadCached<UStaticMesh>(World, AssetPath(QCMod, TEXT("SM_Cap_Bege"))))) Kit.Pieces |= QRLook::Cap;
		for (const FExtra& Extra : Extras)
		{
			if (LoadCached<USkeletalMesh>(World, AssetPath(QCMod, Extra.Name))) Kit.Pieces |= Extra.Bit;
		}
		return Kit;
	}

	QRLook::Choice ChoiceOf(const FQRCharacterAppearance& Look)
	{
		const auto Rgb = [](const FLinearColor& C) { return QRLook::Rgb{ C.R, C.G, C.B }; };
		QRLook::Choice Out;
		Out.Body = Look.Body.BodyType == EQRBodyType::Feminine ? 1 : 0;
		Out.HeightCm = FMath::RoundToInt32(Look.Body.HeightCm);
		Out.Head = Look.HeadIndex;
		Out.Skin = QRLook::Nearest(QRLook::Skins, Rgb(Look.SkinTone));
		Out.Eyes = QRLook::Nearest(QRLook::Eyes, Rgb(Look.EyeColor));
		Out.Hair = Look.HairStyleIndex;
		Out.HairColour = QRLook::Nearest(QRLook::Hairs, Rgb(Look.HairColor));
		Out.Beard = Look.FacialHairIndex;
		Out.Shirt = QRLook::Nearest(QRLook::Shirts, Rgb(Look.ShirtColor));
		Out.Trousers = QRLook::Nearest(QRLook::Trousers, Rgb(Look.TrousersColor));
		Out.Gear = QRLook::Nearest(QRLook::Gear, Rgb(Look.GearColor));
		Out.Pieces = Look.WornPieces;
		return QRLook::Sane(Out);
	}

	FQRCharacterAppearance LookOf(const QRLook::Choice& Choice)
	{
		const QRLook::Choice C = QRLook::Sane(Choice);
		const auto Color = [](const QRLook::Shade& S) { return FLinearColor(S.Colour.R, S.Colour.G, S.Colour.B); };
		FQRCharacterAppearance Out = UQRCharacterCustomizationLibrary::MakeDefaultAppearance(
			C.Body ? EQRBodyType::Feminine : EQRBodyType::Masculine);
		Out.Body.HeightCm = float(C.HeightCm);
		Out.HeadIndex = C.Head;
		Out.SkinTone = Color(QRLook::Skins[C.Skin]);
		Out.EyeColor = Color(QRLook::Eyes[C.Eyes]);
		Out.HairStyleIndex = C.Hair;
		Out.HairColor = Color(QRLook::Hairs[C.HairColour]);
		Out.FacialHairIndex = C.Beard;
		Out.ShirtColor = Color(QRLook::Shirts[C.Shirt]);
		Out.TrousersColor = Color(QRLook::Trousers[C.Trousers]);
		Out.GearColor = Color(QRLook::Gear[C.Gear]);
		Out.WornPieces = C.Pieces;
		return Out;
	}

	FWorn WearLook(AActor* Host, USkeletalMeshComponent* Leader, const FQRCharacterAppearance& Look,
		TArray<TObjectPtr<UPrimitiveComponent>>& Parts)
	{
		FWorn Out;
		for (UPrimitiveComponent* Part : Parts)
		{
			if (Part) Part->DestroyComponent();
		}
		Parts.Reset();
		const UWorld* World = Host ? Host->GetWorld() : nullptr;
		if (!World || !Leader) return Out;

		const QRLook::Choice Choice = ChoiceOf(Look);
		const bool bFem = Choice.Body == 1;
		USkeletalMesh* Have = Leader->GetSkeletalMeshAsset();
		if (!Have || IsFallbackMannequin(Have))
		{
			USkeletalMesh* Want = LoadLeaderBody(bFem ? EQRBodyType::Feminine : EQRBodyType::Masculine, World);
			// Another pack's mannequin copy can be its own skeleton, and the clips
			// chosen for it would not play on ours (as in AQRNPCActor).
			if (Want && Want != Have && (!Have || Have->GetSkeleton() == Want->GetSkeleton()))
			{
				Leader->SetSkeletalMesh(Want);
				Out.bNewBody = true;
			}
		}
		// The mesh origin is between the feet, so a taller person still stands on the ground.
		Leader->SetRelativeScale3D(FVector(double(Choice.HeightCm) / QRLook::BodyCm[Choice.Body]));

		if (IsFallbackMannequin(Leader->GetSkeletalMeshAsset()))
		{
			TArray<FPiece> Pieces = BaseClothes(bFem, Choice.Head);
			if (Choice.Hair) Pieces.Add(FPiece{ DirFor(bFem), NumberedPiece(bFem, TEXT("Hair"), Choice.Hair), false, true });
			if (Choice.Beard) Pieces.Add(FPiece{ DirFor(bFem), NumberedPiece(bFem, TEXT("Beard"), Choice.Beard), false, true });
			for (const FExtra& Extra : Extras)
			{
				if (!bFem && (Choice.Pieces & Extra.Bit)) Pieces.Add(FPiece{ QCMod, Extra.Name, false });
			}
			const auto Linear = [](const QRLook::Rgb& C)
			{
				return FLinearColor(FMath::Pow(C.R, 2.2f), FMath::Pow(C.G, 2.2f), FMath::Pow(C.B, 2.2f));
			};
			FPaints Paints;
			Paints.Shirt = Look.ShirtColor;
			Paints.Trousers = Look.TrousersColor;
			Paints.Gear = Look.GearColor;
			Paints.Hair = Linear(QRLook::Hairs[Choice.HairColour].Colour);
			// The scan as it is, or shifted from the scan's own tone to the chosen one.
			if (Choice.Skin != QRLook::ScannedSkin)
			{
				const FLinearColor Tone = Linear(QRLook::Skins[Choice.Skin].Colour);
				const FLinearColor Scan = Linear(QRLook::Skins[QRLook::ScannedSkin].Colour);
				Paints.Skin = FLinearColor(Tone.R / Scan.R, Tone.G / Scan.G, Tone.B / Scan.B);
			}
			if (Choice.Eyes) Paints.Eyes = Linear(QRLook::Eyes[Choice.Eyes].Colour);
			Out.bDressed = Wear(Host, Leader, Pieces, !bFem && (Choice.Pieces & QRLook::Cap) != 0, Paints, Parts);
		}

		// Dressed, the mannequin is only the invisible leader (see DressNPC's caller,
		// AQRNPCActor::RefreshOutfit); undressed it is the body again.
		Leader->SetVisibility(!Out.bDressed, /*bPropagateToChildren*/ false);
		Leader->SetForcedLOD(Out.bDressed ? 1 : 0);
		if (Out.bDressed)
		{
			Leader->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		}
		return Out;
	}
}
