#include "QRFramePiece.h"
#include "QRSky.h"
#include "QRWorkRules.h"
#include "QRGameMode.h"
#include "QRInventoryComponent.h"
#include "QRFrameRules.h"
#include "QRStairs.h"
#include "QRDefenceDirector.h"
#include "QRDefenceRules.h"
#include "QRColonyActorIndex.h"
#include "QRCivilianReactionComponent.h"
#include "QRNPCBrainComponent.h"
#include "QRNPCColonist.h"
#include "TimerManager.h"
#include "Components/PointLightComponent.h"
#include "ProceduralMeshComponent.h"
#include "QRBuildPieceTag.h"
#include "QRCrashClearing.h"
#include "QRWaterSource.h"
#include "QRWildlands.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInterface.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"

namespace QRDoors
{
	static constexpr float LookSeconds=.35f;
	static constexpr double GateOutCm=21., GateAsideCm=378.;
	// Raiders this close: doors standing open are shut, and nobody opens them.
	static constexpr float ShutCm=4000.f, BarCm=700.f;
	// What is left of a broken wall: low enough to step over.
	static constexpr float StumpShare=.12f, DownShare=.25f;

	// Asleep beside it, or cowering behind it: not on their way through.
	static bool StaysPut(const AQRNPCColonist& Person)
	{
		return (Person.Brain && Person.Brain->State==EQRNPCBrainState::Sleep && !Person.Brain->IsUnderway()) ||
			(Person.Reaction && Person.Reaction->Mode==EQRCivilianMode::Hide && !Person.Reaction->IsRunningForCover());
	}
}

namespace QRFrame
{
	struct Plan { FName Id; Kind Type; const TCHAR* Name; int Count; };
	static const TArray<Plan>& Definitions()
	{
		static const TArray<Plan> Data={
			{TEXT("BLD_FOUNDATION_SQUARE_WOOD"),Kind::Base,TEXT("Timber foundation"),4},
			{TEXT("BLD_FOUNDATION_SQUARE_STONE"),Kind::Base,TEXT("Stone foundation"),4},
			{TEXT("BLD_WALL_WOOD"),Kind::Wall,TEXT("Timber wall"),3},
			{TEXT("BLD_WALL_STONE"),Kind::Wall,TEXT("Stone wall"),3},
			{TEXT("BLD_WALL_STEEL"),Kind::Wall,TEXT("Steel wall"),4},
			{TEXT("BLD_WALL_COMPOSITE"),Kind::Wall,TEXT("Composite wall"),3},
			{TEXT("BLD_WALL_WINDOW"),Kind::Window,TEXT("Window wall"),3},
			{TEXT("BLD_WALL_WINDOW_STEEL"),Kind::Window,TEXT("Steel window wall"),4},
			{TEXT("BLD_WALL_DOORWAY"),Kind::Opening,TEXT("Doorway"),3},
			{TEXT("BLD_WALL_HALF"),Kind::Half,TEXT("Half wall"),2},
			{TEXT("BLD_WALL_HALF_STONE"),Kind::Half,TEXT("Stone half wall"),2},
			{TEXT("BLD_DOOR_WOOD"),Kind::Door,TEXT("Timber door"),2},
			{TEXT("BLD_DOOR_REINFORCED"),Kind::Door,TEXT("Reinforced door"),2},
			{TEXT("BLD_DOOR_STEEL"),Kind::Door,TEXT("Steel door"),4},
			{AQRFramePiece::GateId(),Kind::Gate,TEXT("Timber gate"),5},
			{TEXT("BLD_GATE_STEEL"),Kind::Gate,TEXT("Steel gate"),6},
			{TEXT("BLD_FLOOR_WOOD"),Kind::Floor,TEXT("Upper floor • Timber"),2},
			{TEXT("BLD_FLOOR_STONE"),Kind::Floor,TEXT("Upper floor • Stone"),2},
			{AQRFramePiece::StairsId(),Kind::Stairs,TEXT("Stairs"),5},
			{AQRFramePiece::LadderId(),Kind::Ladder,TEXT("Ladder"),6},
			{TEXT("BLD_ROOF_FLAT"),Kind::Flat,TEXT("Flat roof"),3},
			{TEXT("BLD_ROOF_PITCHED"),Kind::Pitch,TEXT("Pitched roof"),3},
			{AQRFramePiece::OfficeId(),Kind::Office,TEXT("Leader office"),4},
			{AQRFramePiece::SchoolId(),Kind::School,TEXT("Field School"),6},
			{AQRFramePiece::BunkId(),Kind::Bunk,TEXT("Crew bunk"),3},
			{AQRFramePiece::ProperBedId(),Kind::Bunk,TEXT("Proper bed"),4},
			{AQRFramePiece::LampId(),Kind::Lamp,TEXT("Cabin lamp"),2}
		};
		return Data;
	}

	// The way up, and what is made of something better. The same rows as in
	// GATE_PIECES of qr_seed_data_tables.py (test_progression.py compares them).
	struct Better { FName Id; const TCHAR* Node; const TCHAR* Shape; TArray<TPair<const TCHAR*,int32>> Cost; };
	static const Better* BetterOf(FName Id)
	{
		static const TArray<Better> Data={
			{TEXT("BLD_STAIRS"),TEXT(""),TEXT("/Game/Meshes/walls_structures/SM_BLD_STAIRS.SM_BLD_STAIRS"),
				{{TEXT("MAT_GLASSBARK_LOG"),5}}},
			{TEXT("BLD_LADDER"),TEXT("TN_PRIM_CORDAGE"),TEXT("/Game/WinterTown/Meshes/SM_Ladder01.SM_Ladder01"),
				{{TEXT("MAT_BRANCH"),6},{TEXT("MAT_BINDING_ROPE"),2}}},
			{TEXT("BLD_WALL_STEEL"),TEXT("TN_METALWORK_T1"),TEXT("/Game/Meshes/walls_structures/SM_BLD_WALL_WOOD.SM_BLD_WALL_WOOD"),
				{{TEXT("CMP_PLATE_PANEL"),4},{TEXT("CMP_RIVET_SET"),3}}},
			{TEXT("BLD_WALL_WINDOW_STEEL"),TEXT("TN_METALWORK_T1"),TEXT("/Game/Meshes/walls_structures/SM_BLD_WALL_WINDOW.SM_BLD_WALL_WINDOW"),
				{{TEXT("CMP_PLATE_PANEL"),4},{TEXT("CMP_RIVET_SET"),3}}},
			{TEXT("BLD_DOOR_STEEL"),TEXT("TN_METALWORK_T1"),TEXT("/Game/Meshes/walls_structures/SM_BLD_DOOR_REINFORCED.SM_BLD_DOOR_REINFORCED"),
				{{TEXT("CMP_PLATE_PANEL"),4},{TEXT("CMP_RIVET_SET"),3}}},
			{TEXT("BLD_GATE_STEEL"),TEXT("TN_METALWORK_T1"),TEXT("/Game/Meshes/walls_structures/SM_BLD_DOOR_WOOD.SM_BLD_DOOR_WOOD"),
				{{TEXT("CMP_PLATE_PANEL"),6},{TEXT("CMP_RIVET_SET"),4}}},
			{TEXT("BLD_WALL_COMPOSITE"),TEXT("TN_METALWORK_T2"),TEXT("/Game/Meshes/walls_structures/SM_BLD_WALL_STONE.SM_BLD_WALL_STONE"),
				{{TEXT("CMP_PLATE_PANEL"),3},{TEXT("CMP_RIVET_SET"),4},{TEXT("MAT_CERAMIC_PLATE"),4},{TEXT("MAT_POLYMER_SHEET"),3}}},
			{TEXT("BLD_WALL_HALF_STONE"),TEXT(""),TEXT("/Game/Meshes/walls_structures/SM_BLD_WALL_HALF.SM_BLD_WALL_HALF"),
				{{TEXT("MAT_STONE_BLOCK"),2}}},
		};
		return Data.FindByPredicate([Id](const Better& B) { return B.Id==Id; });
	}

	static Kind TypeOf(FName Id)
	{
		for (const Plan& P : Definitions()) if (P.Id==Id) return P.Type;
		return Kind::Other;
	}

	static QRDefence::Grade GradeOf(FName Id)
	{
		const FString Name=Id.ToString();
		return Name.Contains(TEXT("COMPOSITE")) ? QRDefence::Grade::Composite : Name.Contains(TEXT("STEEL")) ? QRDefence::Grade::Steel :
			Name.Contains(TEXT("STONE")) ? QRDefence::Grade::Stone : Name.Contains(TEXT("REINFORCED")) ? QRDefence::Grade::Plated :
			QRDefence::Grade::Timber;
	}

	// New in place of Old: the same piece made of something better, or a window
	// where there was a wall and the other way round.
	static bool MayReplace(FName New, FName Old)
	{
		const Kind A=TypeOf(New), B=TypeOf(Old);
		if (New==Old || Furniture(A)) return false;
		if (A==B) return QRDefence::Times(GradeOf(New))>QRDefence::Times(GradeOf(Old));
		return (A==Kind::Wall && B==Kind::Window) || (A==Kind::Window && B==Kind::Wall);
	}

	// No models of their own yet: the timber ones in steel, or in stone.
	static void Dress(UStaticMeshComponent* View, FName Id)
	{
		const QRDefence::Grade G=GradeOf(Id);
		const bool bHalf=TypeOf(Id)==Kind::Half && G==QRDefence::Grade::Stone;
		if (G!=QRDefence::Grade::Steel && G!=QRDefence::Grade::Composite && !bHalf) return;
		auto* Skin=LoadObject<UMaterialInterface>(nullptr,bHalf ? TEXT("/Game/Meshes/walls_structures/Stone.Stone") :
			G==QRDefence::Grade::Composite ? TEXT("/Game/Meshes/walls_structures/DarkSteel.DarkSteel") :
			TEXT("/Game/Meshes/walls_structures/Steel.Steel"));
		if (Skin) for (int32 I=0; I<View->GetNumMaterials(); ++I) View->SetMaterial(I,Skin);
	}

	static UStaticMesh* LandingMesh()
	{
		return LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Meshes/walls_structures/SM_BLD_FLOOR_WOOD.SM_BLD_FLOOR_WOOD"));
	}

	static FVector Position(Pose P) { return FVector(P.X,P.Y,P.Z); }
	static FVector Extent(Kind K)
	{
		const Size D=Dimensions(K);
		return FVector(D.X,D.Y,D.Z)*.5;
	}

	// The pitch asset contains the sloping panels but leaves both ends open.
	// Close those gaps in roof-local space, including in the placement preview.
	static void Gables(AActor* Host, UStaticMesh* Mesh)
	{
		if (Host->FindComponentByClass<UProceduralMeshComponent>()) return;
		auto* Ends=NewObject<UProceduralMeshComponent>(Host);
		Ends->SetupAttachment(Host->GetRootComponent());
		Ends->SetCanEverAffectNavigation(false);
		Ends->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		const bool bPreview=!Host->IsA<AQRFramePiece>();
		Ends->SetCastShadow(!bPreview);
		TArray<FVector> V,N;
		TArray<int32> Indices;
		TArray<FVector2D> UV;
		for (double X : {-198.,198.})
		for (double Facing : {-1.,1.})
		{
			const int32 Start=V.Num();
			V.Add(FVector(X,-200,-1));
			V.Add(FVector(X,200,-1));
			V.Add(FVector(X,0,108));
			for (int I=0; I<3; ++I) N.Add(FVector(Facing,0,0));
			UV.Add(FVector2D(0,1));
			UV.Add(FVector2D(4,1));
			UV.Add(FVector2D(2,0));
			Indices.Add(Start);
			Indices.Add(Start+(Facing>0 ? 2 : 1));
			Indices.Add(Start+(Facing>0 ? 1 : 2));
		}
		Ends->CreateMeshSection_LinearColor(0,V,Indices,N,UV,TArray<FLinearColor>(),TArray<FProcMeshTangent>(),false,false);
		Ends->SetMaterial(0,Mesh->GetMaterial(Mesh->GetStaticMaterials().Num()>1 ? 1 : 0));
		Ends->RegisterComponent();
	}

	// Match imported corner and centre pivots, including FBX axis conversion.
	static FTransform Fit(UStaticMesh* Mesh, Kind K)
	{
		const FBox Box=Mesh->GetBoundingBox();
		const FVector Source=Box.GetSize().ComponentMax(FVector(.01));
		FVector Target=Extent(K)*2;
		const bool bSwap=Target.Y>Target.X && Source.X>Source.Y;
		if (bSwap) Swap(Target.X,Target.Y);
		const FQuat Align=FRotator(0,bSwap ? 90 : 0,0).Quaternion();
		const FVector Scale=Target/Source;
		const Size Aside=Shift(K);
		return FTransform(Align,FVector(Aside.X,Aside.Y,Aside.Z+Target.Z*.5)-Align.RotateVector(Box.GetCenter()*Scale),Scale);
	}

	// Half a tile of upper floor beside the flight.
	static FTransform FitLanding(UStaticMesh* Mesh)
	{
		const FBox Box=Mesh->GetBoundingBox();
		const FVector Scale=FVector(400,200,20)/Box.GetSize().ComponentMax(FVector(.01));
		return FTransform(FQuat::Identity,FVector(0,100,QRStairs::Rise-10)-Box.GetCenter()*Scale,Scale);
	}
}

const TMap<FName,FQRBuildPieceRow>& AQRFramePiece::Plans()
{
	using namespace QRFrame;
	static const auto Rows=[]()
	{
		TMap<FName,FQRBuildPieceRow> Result;
		for (const Plan& P : Definitions())
		{
			auto& Row=Result.Add(P.Id);
			Row.DisplayName=FText::FromString(P.Name);
			Row.Category=Edge(P.Type) ? EQRBuildCategory::Wall : Carries(P.Type) || P.Type==Kind::Ladder ? EQRBuildCategory::Floor :
				P.Type==Kind::Door ? EQRBuildCategory::Door : EQRBuildCategory::Roof;
			if (P.Type==Kind::Gate) Row.Category=EQRBuildCategory::Door;
			const FString Id=P.Id.ToString();
			Row.Mesh=TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(FString::Printf(
				TEXT("/Game/Meshes/walls_structures/SM_%s.SM_%s"),*Id,*Id)));
			if (P.Type==Kind::Gate)
			{
				// No gate model yet: the planked door, made four metres wide.
				Row.Mesh=TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(
					TEXT("/Game/Meshes/walls_structures/SM_BLD_DOOR_WOOD.SM_BLD_DOOR_WOOD")));
				Row.MaterialCost.Add({FName(TEXT("MAT_BINDING_ROPE")),2,false});
				Row.RequiredTechNodeId=TEXT("RS_WOODWORK_T0");
			}
			if (const Better* B=BetterOf(P.Id))
			{
				Row.Mesh=TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(B->Shape));
				Row.RequiredTechNodeId=B->Node;
				Row.MaterialCost.Reset();
				for (const auto& Part : B->Cost) Row.MaterialCost.Add({FName(Part.Key),Part.Value,false});
				continue;
			}
			if (Furniture(P.Type))
			{
				Row.Category=EQRBuildCategory::Structural;
				const TCHAR* Path=P.Type==Kind::Office ? TEXT("/Game/WinterTown/Meshes/FurnitureMeshes/SM_Table01.SM_Table01") :
					P.Type==Kind::School ? TEXT("/Game/DeepWaterStation/Meshes/SM_LabTable01.SM_LabTable01") :
					P.Type==Kind::Bunk ? TEXT("/Game/WinterTown/Meshes/FurnitureMeshes/SM_Bed01.SM_Bed01") :
					TEXT("/Game/DeepWaterStation/Meshes/SM_Lamp01.SM_Lamp01");
				Row.Mesh=TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(Path));
				Row.MaterialCost.Add({FName(P.Type==Kind::Lamp ? TEXT("MAT_SCRAP_METAL") : TEXT("MAT_GLASSBARK_LOG")),P.Count,false});
				if (P.Type==Kind::Bunk) Row.MaterialCost.Add({FName(TEXT("MAT_FIBER_BUNDLE")),4,false});
				if (P.Id==AQRFramePiece::ProperBedId())
				{
					Row.MaterialCost.Add({FName(TEXT("MAT_CLOTH_PATCH")),6,false});
					Row.RequiredTechNodeId=TEXT("RS_WOODWORK_T0");
				}
				if (P.Type==Kind::School) Row.MaterialCost.Add({FName(TEXT("MAT_SCRAP_METAL")),6,false});
				continue;
			}
			if (Id.Contains(TEXT("REINFORCED")))
			{
				Row.MaterialCost.Add({FName(TEXT("CMP_PLATE_PANEL")),P.Count,false});
				Row.MaterialCost.Add({FName(TEXT("CMP_RIVET_SET")),P.Count,false});
			}
			else Row.MaterialCost.Add({FName(Id.Contains(TEXT("STONE")) ? TEXT("MAT_STONE_BLOCK") :
				TEXT("MAT_GLASSBARK_LOG")),P.Count,false});
		}
		return Result;
	}();
	return Rows;
}

UStaticMesh* AQRFramePiece::MeshFor(FName Id, const FQRBuildPieceRow* Row)
{
	if (Row) if (auto* Mesh=Row->Mesh.LoadSynchronous()) return Mesh;
	if (const auto* Default=Plans().Find(Id))
	{
		if (auto* Mesh=Default->Mesh.LoadSynchronous()) return Mesh;
		if (QRFrame::Furniture(QRFrame::TypeOf(Id))) return LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
		const FString Name=Id.ToString();
		return LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Meshes/Building/SM_%s.SM_%s"),*Name,*Name));
	}
	return nullptr;
}

int32 AQRFramePiece::BuildOrder(FName Id)
{
	using namespace QRFrame;
	const Kind K=TypeOf(Id);
	if (K==Kind::Base) return 0;
	if (Edge(K)) return 1;
	if (K==Kind::Door) return 2;
	return Lid(K) || K==Kind::Stairs || K==Kind::Ladder ? 3 : 4;
}

FString AQRFramePiece::Hint(FName Id)
{
	using namespace QRFrame;
	const Kind K=TypeOf(Id);
	if (K==Kind::Office) return TEXT("One leader per desk   /   F to manage the team");
	if (K==Kind::School) return TEXT("One mentorship trial at a time   /   Requires an instructor");
	if (Id==AQRFramePiece::ProperBedId()) return TEXT("One resident   /   F to assign   /   Under a warm, lit roof it is a better home than a bunk");
	if (K==Kind::Bunk) return TEXT("One resident   /   F to assign");
	if (K==Kind::Lamp) return TEXT("Warm light   /   F to switch");
	if (K==Kind::Base) return TEXT("4 × 4 m   /   Level ground or adjoining foundation");
	if (K==Kind::Door) return TEXT("Aim through a doorway   /   F to open and close");
	if (K==Kind::Stairs) return TEXT("4 × 4 m, one floor up   /   Aim at a floor tile with nothing above it");
	if (K==Kind::Ladder) return TEXT("One floor up   /   Aim at the foot of a wall   /   F to climb   /   Colonists use stairs");
	if ((Edge(K) || Swings(K)) && GradeOf(Id)!=QRDefence::Grade::Timber)
		return FString(TEXT("Aim at a weaker one to swap it, half of that comes back   /   ")) +
			(K==Kind::Door ? TEXT("Or at a doorway") : TEXT("Or at a floor edge"));
	if (K==Kind::Half) return TEXT("1.5 m railing   /   Cannot support a roof");
	if (K==Kind::Gate) return TEXT("4 m wide, slides aside   /   Opens for your people   /   No roof on top");
	if (Edge(K)) return TEXT("3 m high   /   Aim at a foundation or floor edge");
	if (Lid(K)) return TEXT("4 × 4 m   /   Needs two opposite full walls");
	return {};
}

AQRFramePiece::AQRFramePiece()
{
	bReplicates=true;
	PrimaryActorTick.bCanEverTick=true;
	PrimaryActorTick.bStartWithTickEnabled=false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Anchor")));
	Tag=CreateDefaultSubobject<UQRBuildPieceTag>(TEXT("BuildTag"));
	Hinge=CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetupAttachment(GetRootComponent());
	Surface=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Surface"));
	Surface->SetupAttachment(Hinge);
	Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Surface->SetCanEverAffectNavigation(false);
	for (int32 I=0; I<3; ++I)
	{
		auto* Box=CreateDefaultSubobject<UBoxComponent>(*FString::Printf(TEXT("Solid%d"),I));
		Box->SetupAttachment(Hinge);
		Box->SetCollisionProfileName(TEXT("BlockAll"));
		Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Box->SetGenerateOverlapEvents(false);
		Blocks.Add(Box);
	}
}

void AQRFramePiece::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRFramePiece,FrameId);
	DOREPLIFETIME(AQRFramePiece,WallProgress);
	DOREPLIFETIME(AQRFramePiece,Condition);
	DOREPLIFETIME(AQRFramePiece,SurfaceMesh);
	DOREPLIFETIME(AQRFramePiece,bDoorOpen);
	DOREPLIFETIME(AQRFramePiece,bLampOff);
}

AQRFramePiece* AQRFramePiece::Place(UWorld* World, UStaticMesh* Mesh, FName Id,
	const FTransform& Pose, FGuid Guid, bool bOpen)
{
	if (!World || !Mesh || !Plans().Contains(Id)) return nullptr;
	auto* Piece=World->SpawnActorDeferred<AQRFramePiece>(StaticClass(),Pose,nullptr,nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Piece) return nullptr;
	Piece->FrameId=Id;
	Piece->SurfaceMesh=Mesh;
	Piece->Tag->PieceId=Id;
	Piece->Tag->PieceGuid=Guid;
	Piece->bDoorOpen=bOpen && Piece->IsDoor();
	Piece->Refresh();
	Piece->FinishSpawning(Pose);
	return Piece;
}

void AQRFramePiece::Preview(AActor* Ghost, UStaticMesh* Mesh, FName Id)
{
	auto* View=NewObject<UStaticMeshComponent>(Ghost);
	View->SetupAttachment(Ghost->GetRootComponent());
	View->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	View->SetCanEverAffectNavigation(false);
	View->SetCastShadow(false);
	View->SetStaticMesh(Mesh);
	View->SetRelativeTransform(QRFrame::Fit(Mesh,QRFrame::TypeOf(Id)));
	View->RegisterComponent();
	if (Id==StairsId())
		if (auto* Boards=QRFrame::LandingMesh())
		{
			auto* Flat=NewObject<UStaticMeshComponent>(Ghost);
			Flat->SetupAttachment(Ghost->GetRootComponent());
			Flat->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Flat->SetCanEverAffectNavigation(false);
			Flat->SetCastShadow(false);
			Flat->SetStaticMesh(Boards);
			Flat->SetRelativeTransform(QRFrame::FitLanding(Boards));
			Flat->RegisterComponent();
		}
	if (QRFrame::TypeOf(Id)==QRFrame::Kind::Pitch) QRFrame::Gables(Ghost,Mesh);
}

bool AQRFramePiece::IsDoor() const { return QRFrame::Swings(QRFrame::TypeOf(FrameId)); }
bool AQRFramePiece::IsGate() const { return QRFrame::TypeOf(FrameId)==QRFrame::Kind::Gate; }
bool AQRFramePiece::IsFloor() const { return QRFrame::Carries(QRFrame::TypeOf(FrameId)); }
bool AQRFramePiece::ProvidesCover() const { return QRFrame::Lid(QRFrame::TypeOf(FrameId)) || FrameId==StairsId(); }

void AQRFramePiece::Refresh()
{
	using namespace QRFrame;
	if (!SurfaceMesh || FrameId.IsNone()) return;
	const Kind K=TypeOf(FrameId);
	const FVector Half=Extent(K);
	if (K==Kind::Lamp)
	{
		if (!Light)
		{
			Light=NewObject<UPointLightComponent>(this);
			Light->SetupAttachment(GetRootComponent());
			Light->SetMobility(EComponentMobility::Movable);
			Light->SetRelativeLocation(FVector(0,0,102));
			Light->SetLightColor(FLinearColor(1.f,.67f,.39f));
			Light->SetAttenuationRadius(480.f);
			Light->SetIntensity(1150.f);
			Light->SetCastShadows(false);
			Light->RegisterComponent();
		}
		Light->SetVisibility(!bLampOff);
	}
	const bool bGone=Broken();
	const FVector Pivot(0,K==Kind::Door ? -Half.Y : 0.,0);
	// A gate slides along the outside of the next wall. A door that was kicked
	// in hangs open and crooked.
	if (K==Kind::Gate) Hinge->SetRelativeLocationAndRotation(bDoorOpen && !bGone ? FVector(QRDoors::GateOutCm,QRDoors::GateAsideCm,0) : FVector::ZeroVector,FRotator::ZeroRotator);
	else Hinge->SetRelativeLocationAndRotation(Pivot,FRotator(0,bDoorOpen || (bGone && K==Kind::Door) ? -90 : 0,bGone && K==Kind::Door ? 9 : 0));
	Surface->SetStaticMesh(SurfaceMesh);
	Dress(Surface,FrameId);
	if (K==Kind::Pitch) Gables(this,SurfaceMesh);
	FTransform Local=Fit(SurfaceMesh,K);
	Local.AddToTranslation(-Pivot);
	const float Height=bGone && K!=Kind::Door ? QRDoors::StumpShare : .45f+.55f*WallProgress;
	if (Unfinished() || Height<.45f)
	{
		Local.SetScale3D(Local.GetScale3D()*FVector(1,1,Height));
		Local.SetTranslation(Local.GetTranslation()*FVector(1,1,Height));
	}
	Surface->SetRelativeTransform(Local);
	auto Solid=[&](int32 Index, FVector Center, FVector Radius, FRotator Tilt=FRotator::ZeroRotator)
	{
		auto* Box=Blocks[Index].Get();
		Box->SetRelativeRotation(Tilt);
		Box->SetRelativeLocation(Center-Pivot);
		Box->SetBoxExtent(Radius);
		Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	};
	if (K==Kind::Opening)
	{
		Solid(0,FVector(0,-130,150),FVector(10,70,150));
		Solid(1,FVector(0,130,150),FVector(10,70,150));
		Solid(2,FVector(0,0,260),FVector(10,60,40));
	}
	else if (K==Kind::Stairs)
	{
		const QRStairs::FAt Middle=QRStairs::Middle();
		Solid(0,FVector(Middle.X,Middle.Y,Middle.Z),FVector(QRStairs::Length()*.5,97,QRStairs::Thick*.5),FRotator(QRStairs::PitchDegrees(),0,0));
		Solid(1,FVector(0,100,QRStairs::Rise-10),FVector(200,100,10));
		// The last hand's breadth, level with the floor beyond.
		Solid(2,FVector(188,-100,QRStairs::Rise-10),FVector(12,100,10));
		if (!Landing)
			if (auto* Boards=LandingMesh())
			{
				Landing=NewObject<UStaticMeshComponent>(this);
				Landing->SetupAttachment(GetRootComponent());
				Landing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Landing->SetCanEverAffectNavigation(false);
				Landing->SetStaticMesh(Boards);
				Landing->SetRelativeTransform(FitLanding(Boards));
				Landing->RegisterComponent();
			}
	}
	else if (K==Kind::Ladder) Solid(0,FVector(0,0,Shift(K).Z+Half.Z),Half);
	else Solid(0,FVector(0,0,Half.Z*Height),Half*FVector(1,1,Height));
}

bool AQRFramePiece::ToggleDoor()
{
	if (!HasAuthority() || !IsDoor()) return false;
	if (Broken()) return true;   // nothing left to swing; the mending says what it needs
	bOpenedForSomebody=false;
	return Swing(!bDoorOpen);
}

bool AQRFramePiece::Swing(bool bOpen)
{
	if (bOpen==bDoorOpen) return true;
	const bool bGate=QRFrame::TypeOf(FrameId)==QRFrame::Kind::Gate;
	// Keep the leaf from materialising inside a pawn or furniture at the destination.
	FVector Local=bDoorOpen ? FVector(0,0,109) : FVector(65,-59,109);
	FVector Radius=bDoorOpen ? FVector(3,58,107) : FVector(52,3,107);
	if (bGate)
	{
		Local=bDoorOpen ? FVector(0,0,150) : FVector(QRDoors::GateOutCm,QRDoors::GateAsideCm,150);
		Radius=FVector(8,188,140);
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(QRDoor),false,this);
	// The first 10 cm of the swing are beside the jamb, inside the opening.
	if (GetWorld()->OverlapBlockingTestByChannel(GetActorTransform().TransformPosition(Local),
		GetActorQuat(),ECC_Pawn,FCollisionShape::MakeBox(Radius),Params)) return false;
	bDoorOpen=bOpen;
	Refresh();
	ForceNetUpdate();
	return true;
}

void AQRFramePiece::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority() && FrameId==StairsId()) QRStairs::Built(*this);
	if (!HasAuthority() || !IsDoor()) return;
	// Each door in its own beat, so a row of them never looks at once.
	GetWorldTimerManager().SetTimer(DoorTimer,this,&AQRFramePiece::MindTheDoor,QRDoors::LookSeconds,true,
		QRDoors::LookSeconds*(1.f+FMath::FRand()));
}

void AQRFramePiece::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(DoorTimer);
	if (FrameId==StairsId()) QRStairs::Gone(*this);
	Super::EndPlay(Reason);
}

void AQRFramePiece::MindTheDoor()
{
	if (Unfinished() || Broken()) return;
	const FVector Here=GetActorLocation();
	const UQRDefenceDirector* Watch=UQRDefenceDirector::Get(this);
	const bool bRaiders=Watch && Watch->NearestRaider(Here,QRDoors::ShutCm)!=nullptr;
	// With a raider at the door it opens for nobody, and it shuts although
	// somebody stands beside it (not on them: Swing looks first).
	const bool bBar=bRaiders && Watch->NearestRaider(Here,QRDoors::BarCm)!=nullptr;
	const double Near=IsGate() ? 430. : 260.;
	bool bSomebody=false;
	for (const AQRNPCColonist* Person : UQRColonyActorIndex::Colonists(this))
	{
		if (bBar) break;
		if (!Person || Person->IsColonistDead() || Person->IsHidden()) continue;
		const FVector At=Person->GetActorLocation();
		if (FVector::DistSquared2D(At,Here)>Near*Near || FMath::Abs(At.Z-Here.Z-90.)>150.) continue;
		if (QRDoors::StaysPut(*Person)) continue;
		bSomebody=true;
		break;
	}
	if (bSomebody)
	{
		QuietLooks=0;
		if (!bDoorOpen && Swing(true)) bOpenedForSomebody=true;
	}
	else if (bDoorOpen && (bOpenedForSomebody || bRaiders) && ++QuietLooks>=3)
	{
		if (Swing(false)) bOpenedForSomebody=false;
		QuietLooks=0;
	}
}

bool AQRFramePiece::Breakable() const
{
	const auto K=QRFrame::TypeOf(FrameId);
	return CrewBuildable(FrameId) || QRFrame::Swings(K);
}

bool AQRFramePiece::LetsThrough() const
{
	return Broken() || (IsDoor() && bDoorOpen);
}

AQRFramePiece::FGroundPlan AQRFramePiece::GroundPlan(const UWorld* World, const FVector& At, double WithinCm, bool bOpensForThem)
{
	using namespace QRFrame;
	FGroundPlan Plan;
	TArray<const AQRFramePiece*> Upright, Doors, Flights;
	TArray<FVector> Decks;
	double Best=FMath::Square(WithinCm);
	for (TActorIterator<AQRFramePiece> It(World); It; ++It)
	{
		const double Away=FVector::DistSquared2D(It->GetActorLocation(),At);
		const Kind K=TypeOf(It->FrameId);
		if (Away>FMath::Square(WithinCm) || K==Kind::Other || Furniture(K)) continue;
		if (Away<Best)
		{
			Best=Away;
			Plan.Nearest=*It;
		}
		if (K==Kind::Floor || K==Kind::Stairs) Decks.Add(It->GetActorLocation()+FVector(0,0,Dimensions(K).Z));
		if (K==Kind::Stairs) Flights.Add(*It);
		if (It->LetsThrough()) continue;
		if (Swings(K) && bOpensForThem) Doors.Add(*It);
		else if (Edge(K) || Swings(K)) Upright.Add(*It);
	}
	// At is the middle of somebody who walks. Upstairs only the walls up there
	// count, and the hole the stairs come up through; on the ground only those below.
	const double Sole=At.Z-92.5;
	const bool bUpstairs=Decks.ContainsByPredicate([&](const FVector& Deck)
		{ return FMath::Abs(Deck.Z-Sole)<60. && FVector::DistSquared2D(Deck,At)<FMath::Square(290.); });
	const auto Elsewhere=[&](const FVector& Foot)
	{
		if (bUpstairs) return FMath::Abs(Foot.Z-Sole)>80.;
		return Decks.ContainsByPredicate([&Foot](const FVector& Deck)
			{ return FMath::Abs(Deck.Z-Foot.Z)<5. && FVector::DistSquared2D(Deck,Foot)<FMath::Square(205.); });
	};
	for (const AQRFramePiece* Door : Doors) if (!Elsewhere(Door->GetActorLocation())) Plan.Shut.Add(Door);
	if (bUpstairs)
		for (const AQRFramePiece* Flight : Flights)
			if (!Elsewhere(Flight->GetActorLocation()+FVector(0,0,QRStairs::Rise)))
				for (const QRStairs::FAt& Corner : QRStairs::Hole)
					Plan.Walls.Add(Flight->GetActorTransform().TransformPosition(FVector(Corner.X,Corner.Y,Corner.Z)));
	for (const AQRFramePiece* Piece : Upright)
	{
		const FVector Foot=Piece->GetActorLocation();
		if (Elsewhere(Foot)) continue;
		const double End=Extent(TypeOf(Piece->FrameId)).Y;
		const auto Stretch=[&](double A, double B)
		{
			Plan.Walls.Add(Piece->GetActorTransform().TransformPosition(FVector(0,A,0)));
			Plan.Walls.Add(Piece->GetActorTransform().TransformPosition(FVector(0,B,0)));
		};
		if (Piece->IsDoorway())
		{
			Stretch(-End,-60);
			Stretch(60,End);
			Plan.Doorways.Add(Foot);
			Plan.Doorways.Add(Piece->GetActorForwardVector());
		}
		else Stretch(-End,End);
	}
	return Plan;
}

bool AQRFramePiece::IsDoorway() const
{
	return QRFrame::TypeOf(FrameId)==QRFrame::Kind::Opening;
}

float AQRFramePiece::HpWhole() const
{
	using namespace QRFrame;
	const Kind K=TypeOf(FrameId);
	const QRDefence::Piece What=K==Kind::Gate ? QRDefence::Piece::Gate : K==Kind::Door ? QRDefence::Piece::Door :
		K==Kind::Half ? QRDefence::Piece::Half : K==Kind::Window ? QRDefence::Piece::Frame : QRDefence::Piece::Wall;
	return QRDefence::Strength(What,GradeOf(FrameId))*FMath::Max(.2f,WallProgress);
}

float AQRFramePiece::HpLeft() const
{
	return !Breakable() || LetsThrough() ? 0.f : HpWhole()*Condition;
}

bool AQRFramePiece::TakeBlow(float Damage)
{
	if (!HasAuthority() || !Breakable() || Broken() || Damage<=0.f) return false;
	Condition=QRDefence::Battered(Condition,HpWhole(),Damage);
	if (Condition<=.001f && Unfinished()) WallProgress=1.f;   // a half-built wall is a broken one now
	const bool bNow=Broken();
	if (bNow) Refresh();
	ForceNetUpdate();
	return bNow;
}

bool AQRFramePiece::Solve(UWorld* World, FName Id, const FVector& Eye, const FHitResult& Hit,
	FVector& Point, FRotator& Rotation, FText& Reason)
{
	using namespace QRFrame;
	const Kind K=TypeOf(Id);
	const auto Reject=[&](const TCHAR* Why) { Reason=FText::FromString(Why); return false; };
	const bool bContact=Hit.bBlockingHit;
	const FVector Aim=Point;
	const FVector Ray=(Aim-Eye).GetSafeNormal();
	const double Reach=FVector::Distance(Eye,Aim);
	const double Twist=Rotation.Yaw;
	// Aimed at one it may replace: into the same slot, whatever stands around it.
	const auto Swap=[&](const AQRFramePiece* Old)
	{
		if (!Old || Old->Unfinished() || !MayReplace(Id,Old->FrameId)) return false;
		Point=Old->GetActorLocation();
		Rotation=FRotator(0,Old->GetActorRotation().Yaw,0);
		return true;
	};
	const auto* Aimed=Cast<AQRFramePiece>(Hit.GetActor());
	if (K!=Kind::Floor && Aimed && (K!=Kind::Base || FVector::DistSquared2D(Aim,Aimed->GetActorLocation())<FMath::Square(150.)) && Swap(Aimed)) return true;
	TArray<Pose,TInlineAllocator<32>> Nearby;
	for (TActorIterator<AQRFramePiece> It(World); It; ++It)
	{
		const FVector P=It->GetActorLocation();
		if (FVector::DistSquared(P,Eye)>FMath::Square(1450.)) continue;
		Nearby.Add(Pose{It->Unfinished() ? Kind::Half : TypeOf(It->FrameId),P.X,P.Y,P.Z,It->GetActorRotation().Yaw});
	}

	double Best=TNumericLimits<double>::Max();
	Pose Chosen{K,Aim.X,Aim.Y,Aim.Z,Twist};
	Pose Support{};
	for (const Pose& P : Nearby)
	{
		if (K==Kind::Door && P.K==Kind::Opening)
		{
			// A ray through the empty opening usually hits scenery beyond it.
			const FVector Centre=Position(P)+FVector(0,0,110);
			const double Along=FVector::DotProduct(Centre-Eye,Ray);
			if (Along<0 || Along>Reach+30) continue;
			const double Score=FVector::Distance(Eye+Ray*Along,Centre);
			if (Score<115 && Score<Best)
			{
				Best=Score;
				Chosen={K,P.X,P.Y,P.Z,P.Yaw+180*FMath::Fmod(Twist/90.,2.)};
			}
			continue;
		}
		if (K==Kind::Ladder ? !bContact || !Deck(P.K) : !bContact || !Carries(P.K) || (K==Kind::Base && P.K!=Kind::Base)) continue;
		if (K==Kind::Stairs)
		{
			const FVector Local=FRotator(0,P.Yaw,0).UnrotateVector(Aim-Position(P));
			if (!Deck(P.K) || FMath::Abs(Local.X)>205 || FMath::Abs(Local.Y)>205 || FMath::Abs(Local.Z-Dimensions(P.K).Z)>30) continue;
			if (Local.Size2D()>=Best) continue;
			Best=Local.Size2D();
			Support=P;
			Chosen={K,P.X,P.Y,P.Z+Dimensions(P.K).Z,P.Yaw+90*FMath::RoundToDouble(Twist/90.)};
		}
		else if (K==Kind::Ladder)
		{
			for (int I=0; I<4; ++I)
			{
				Pose Slot=Side(P,I,Kind::Wall);
				const FVector Delta=Aim-Position(Slot);
				if (Delta.Z<-90 || Delta.Z>260) continue;
				const double Score=Delta.Size2D()+FMath::Max(0.,Delta.Z)*.1;
				if (Score>150 || Score>=Best) continue;
				Best=Score;
				// On the side the builder stands on, or the other with R.
				const FVector Face=FRotator(0,Slot.Yaw,0).Vector();
				const bool bFar=(FVector::DotProduct(Eye-Position(Slot),Face)<0)!=(FMath::Fmod(FMath::Abs(Twist),180.)>45.);
				if (bFar) Slot.Yaw+=180;
				const FVector At=Position(Slot)+FRotator(0,Slot.Yaw,0).Vector()*LadderOutCm;
				Chosen={K,At.X,At.Y,At.Z,Slot.Yaw};
			}
		}
		else if (Lid(K))
		{
			const FVector Local=FRotator(0,P.Yaw,0).UnrotateVector(Aim-Position(P));
			const double H=Local.Z-Dimensions(P.K).Z;
			if (FMath::Abs(Local.X)>225 || FMath::Abs(Local.Y)>225 || H < -8 || H>308) continue;
			const double Score=Local.Size2D()+FMath::Abs(H)*.1;
			if (Score<Best)
			{
				Best=Score;
				Support=P;
				Chosen={K,P.X,P.Y,P.Z+Dimensions(P.K).Z+300,P.Yaw+Twist};
			}
		}
		else if (Edge(K) || K==Kind::Base)
		{
			for (int I=0; I<4; ++I)
			{
				const Pose Slot=Side(P,I,Kind::Wall);
				const FVector Delta=Aim-Position(Slot);
				if (FMath::Abs(Delta.Z)>60) continue;
				const double Score=Delta.Size2D()+FMath::Abs(Delta.Z)*.25;
				if (Score>235 || Score>=Best) continue;
				Best=Score;
				Chosen=Side(P,I,K);
				Chosen.Yaw=K==Kind::Base ? P.Yaw+Twist : Slot.Yaw+180*FMath::Fmod(Twist/90.,2.);
			}
		}
	}
	if (Furniture(K))
	{
		const auto* Below=Cast<AQRFramePiece>(Hit.GetActor());
		if (!bContact || !Below || !Deck(TypeOf(Below->FrameId)) || Hit.ImpactNormal.Z<.98)
			return Reject(TEXT("Aim at a cabin floor or foundation."));
		const FVector Pad=Extent(K);
		for (int X : {-1,1})
		for (int Y : {-1,1})
		{
			const FVector Corner=Aim+Rotation.RotateVector(FVector(Pad.X*X,Pad.Y*Y,0));
			const FVector Local=Below->GetActorTransform().InverseTransformPosition(Corner);
			if (FMath::Max(FMath::Abs(Local.X),FMath::Abs(Local.Y))>199.)
				return Reject(TEXT("Keep the whole piece on one floor tile."));
		}
		FHitResult Ceiling;
		World->LineTraceSingleByObjectType(Ceiling,Aim+FVector(0,0,150),Aim+FVector(0,0,320),
			FCollisionObjectQueryParams(ECC_WorldStatic));
		const auto* Cover=Cast<AQRFramePiece>(Ceiling.GetActor());
		if (!Cover || !Cover->ProvidesCover()) return Reject(TEXT("Build a roof above this space first."));
	}
	else if (Best==TNumericLimits<double>::Max())
	{
		if (K==Kind::Door) return Reject(TEXT("Aim at the centre of a doorway."));
		if (Lid(K) || K==Kind::Stairs) return Reject(K==Kind::Stairs ? TEXT("Aim at a floor tile or foundation.") : TEXT("Aim at the floor below the span."));
		if (K==Kind::Ladder) return Reject(TEXT("Aim at the foot of a wall or the edge of a floor."));
		if (Edge(K)) return Reject(TEXT("Aim at the edge of a foundation or floor."));
		if (!bContact || Hit.ImpactNormal.Z<.92) return Reject(TEXT("Aim at level ground."));
		Chosen.Z-=14;
	}
	Point=Position(Chosen);
	Rotation=FRotator(0,Chosen.Yaw,0);
	if (Lid(K))
	{
		int Mask=0;
		for (int I=0; I<4; ++I)
			for (const Pose& Other : Nearby)
				if (Supports(Side(Support,I,Kind::Wall),Other)) Mask|=1<<I;
		if (!Spans(Mask)) return K==Kind::Floor && Swap(Aimed) ? true : Reject(TEXT("Add full walls on two opposite edges."));
	}
	const double Upstairs=K==Kind::Stairs ? Chosen.Z+300 : Lid(K) ? Chosen.Z-300 : 0.;
	if (Upstairs!=0.)
		for (const Pose& Other : Nearby)
		{
			if (K==Kind::Stairs ? !Lid(Other.K) : Other.K!=Kind::Stairs) continue;
			if (FMath::Abs(Other.X-Chosen.X)<1 && FMath::Abs(Other.Y-Chosen.Y)<1 && FMath::Abs(Other.Z-Upstairs)<2)
				return Reject(K==Kind::Stairs ? TEXT("Take out the floor above first.") : TEXT("The stairs come up here."));
		}
	for (const Pose& Other : Nearby)
	{
		if (!Coincident(Chosen,Other)) continue;
		if (Swap(Replaced(World,Id,Position(Chosen)))) return true;
		if (K==Kind::Ladder && Other.K!=Kind::Ladder) continue;
		if (K==Kind::Door && Other.K==Kind::Door) return Reject(TEXT("Door already fitted."));
		if (K!=Kind::Door && Other.K!=Kind::Door) return Reject(TEXT("That slot is occupied."));
	}

	if (K==Kind::Base)
	{
		for (int X=-1; X<=1; ++X)
		for (int Y=-1; Y<=1; ++Y)
		{
			const FVector Foot=Point+Rotation.RotateVector(FVector(X*192,Y*192,0));
			FHitResult Ground;
			if (!World->LineTraceSingleByObjectType(Ground,Foot+FVector(0,0,75),Foot-FVector(0,0,30),
					FCollisionObjectQueryParams(ECC_WorldStatic)) ||
				!Footing(Point.Z,Ground.ImpactPoint.Z,Ground.ImpactNormal.Z) ||
				!Ground.GetActor() || Ground.GetActor()->FindComponentByClass<UQRBuildPieceTag>() ||
				Ground.GetActor()->IsA<AQRWaterSource>())
				return Reject(TEXT("All nine footings need level, solid ground."));
			if (auto* Site=Cast<AQRCrashClearing>(Ground.GetActor()))
			{
				const FVector Local=(Foot-Site->GetActorLocation())*.01;
				if (!Site->IsTerrain(Ground.GetComponent()) ||
					(Site->HasWildlands() && QRWildlands::Bank(Site->LayoutSeed,Local.X,Local.Y)<.5))
					return Reject(TEXT("Move clear of the creek and wreckage."));
			}
		}
	}

	// Check the occupied volume, leaving space for mating faces and wall corners.
	FCollisionObjectQueryParams Types;
	for (auto Channel : {ECC_WorldStatic,ECC_WorldDynamic,ECC_Pawn}) Types.AddObjectTypesToQuery(Channel);
	auto Blocked=[&](FVector Centre, FVector Half)
	{
		TArray<FOverlapResult> Hits;
		World->OverlapMultiByObjectType(Hits,Point+Rotation.RotateVector(Centre),Rotation.Quaternion(),
			Types,FCollisionShape::MakeBox(Half));
		for (const auto& Overlap : Hits)
		{
			auto* Other=Overlap.GetActor();
			auto* Part=Overlap.GetComponent();
			if (!Other || !Part) continue;
			if (Other->IsA<AQRWaterSource>() || Other->FindComponentByClass<UQRBuildPieceTag>() ||
				Part->GetCollisionObjectType()==ECC_Pawn ||
				Part->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block) return true;
		}
		return false;
	};
	FVector Half=Extent(K);
	const FVector Centre(0,0,Half.Z);
	Half-=FVector(1,Edge(K) ? 12 : 1,1);
	if (K==Kind::Opening)
	{
		if (Blocked(FVector(0,-124,150),FVector(9,63,149)) ||
			Blocked(FVector(0,124,150),FVector(9,63,149)) ||
			Blocked(FVector(0,0,260),FVector(9,60,39)))
			return Reject(TEXT("Clear the doorway frame."));
	}
	else if (K==Kind::Base)
	{
		// The lower part of the footings is buried. Check above it for obstructions.
		if (Blocked(FVector(0,0,35),FVector(198,198,4))) return Reject(TEXT("Clear the foundation footprint."));
	}
	else if (K==Kind::Stairs)
	{
		// The tile up to the landing, and head room over it; walls beside it may stand.
		if (Blocked(FVector(0,-100,170),FVector(186,86,148)) || Blocked(FVector(0,100,330),FVector(186,86,28)))
			return Reject(TEXT("Clear this tile first. Step back."));
	}
	else if (K==Kind::Ladder)
	{
		if (Blocked(FVector(0,0,190),FVector(5,26,140))) return Reject(TEXT("Something is in the way of the ladder."));
		// A place to stand at its foot.
		FHitResult Ground;
		const FVector Foot=Point+Rotation.RotateVector(FVector(QRStairs::StandOffCm,0,0));
		if (!World->LineTraceSingleByObjectType(Ground,Foot+FVector(0,0,120),Foot-FVector(0,0,110),FCollisionObjectQueryParams(ECC_WorldStatic)))
			return Reject(TEXT("No ground at the foot of it."));
	}
	else if (Blocked(Centre,Half)) return Reject(TEXT("Space blocked. Step back or clear the site."));
	return true;
}

AQRFramePiece* AQRFramePiece::Replaced(const UWorld* World, FName Id, const FVector& At)
{
	if (!World || !Plans().Contains(Id)) return nullptr;
	for (TActorIterator<AQRFramePiece> It(World); It; ++It)
		if (FVector::DistSquared(It->GetActorLocation(),At)<4. && !It->Unfinished() && QRFrame::MayReplace(Id,It->FrameId)) return *It;
	return nullptr;
}

bool AQRFramePiece::LeadsUp(const APawn& Who) const
{
	double Half=90.;
	if (const auto* Body=Cast<UCapsuleComponent>(Who.GetRootComponent())) Half=Body->GetScaledCapsuleHalfHeight();
	return QRStairs::ClimbsUp(Who.GetActorLocation().Z-Half-GetActorLocation().Z);
}

bool AQRFramePiece::LadderEnd(const APawn& Who, FVector& OutAt, FText& OutReason) const
{
	const UWorld* World=GetWorld();
	const auto Reject=[&](const TCHAR* Why) { OutReason=FText::FromString(Why); return false; };
	if (!World || !IsLadder()) return false;
	const FVector Local=GetActorTransform().InverseTransformPosition(Who.GetActorLocation());
	if (Local.Size2D()>QRStairs::ClimbReachCm) return Reject(TEXT("Step up to the ladder."));
	float Radius=34.f, Half=90.f;
	if (const auto* Body=Cast<UCapsuleComponent>(Who.GetRootComponent())) { Radius=Body->GetScaledCapsuleRadius(); Half=Body->GetScaledCapsuleHalfHeight(); }
	const bool bUp=LeadsUp(Who);
	// Up there one gets off on the far side of the wall it leans on.
	const FVector There=GetActorTransform().TransformPosition(FVector(bUp ? -QRStairs::StandOffCm-QRFrame::LadderOutCm : QRStairs::StandOffCm,0,0));
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRLadder),false,&Who);
	Query.AddIgnoredActor(this);
	const FVector Over=GetActorTransform().TransformPosition(FVector(8,0,QRStairs::Rise+QRStairs::OverRailCm));
	const FVector Top(There.X,There.Y,Over.Z);
	FHitResult Hit;
	if (World->LineTraceSingleByChannel(Hit,Over,Top,ECC_Pawn,Query)) return Reject(bUp ? TEXT("There is a wall up there.") : TEXT("Something is in the way."));
	if (bUp)
	{
		const FVector Beside=GetActorTransform().TransformPosition(FVector(32,0,120));
		if (World->LineTraceSingleByChannel(Hit,Beside,FVector(Beside.X,Beside.Y,Over.Z),ECC_Pawn,Query)) return Reject(TEXT("There is a ceiling over the ladder."));
	}
	const double From=bUp ? Top.Z : GetActorLocation().Z+120., To=bUp ? GetActorLocation().Z+QRStairs::Rise-70. : GetActorLocation().Z-150.;
	if (!World->LineTraceSingleByChannel(Hit,FVector(There.X,There.Y,From),FVector(There.X,There.Y,To),ECC_Pawn,Query) || Hit.ImpactNormal.Z<.7)
		return Reject(bUp ? TEXT("There is nothing to stand on up there.") : TEXT("There is no ground below."));
	OutAt=Hit.ImpactPoint+FVector(0,0,Half+3.);
	if (World->OverlapBlockingTestByChannel(OutAt,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(Radius-2.f,Half-2.f),Query))
		return Reject(TEXT("There is no room at the other end."));
	return true;
}

FGuid AQRFramePiece::Guid() const { return Tag->PieceGuid; }

void AQRFramePiece::SetLampOff(bool bOff)
{
	if (!HasAuthority() || FrameId!=LampId()) return;
	bLampOff=bOff;
	Refresh();
	ForceNetUpdate();
}

void AQRFramePiece::Assemble()
{
	// Settle the visual only. The supporting surface and the save anchor never move.
	if (IsDoor() || GetNetMode()==NM_DedicatedServer) return;
	FinishAt=Surface->GetRelativeLocation();
	AssemblyAge=0.f;
	Surface->SetRelativeLocation(FinishAt+FVector(0,0,12));
	SetActorTickEnabled(true);
}

void AQRFramePiece::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AssemblyAge+=DeltaSeconds;
	const float T=FMath::Clamp(AssemblyAge/.32f,0.f,1.f);
	Surface->SetRelativeLocation(FinishAt+FVector(0,0,12*(1-T)*(1-T)*FMath::Cos(5.f*T)));
	if (T>=1.f) SetActorTickEnabled(false);
}

FString AQRFramePiece::RemovalBlocker() const
{
	using namespace QRFrame;
	const Kind K=TypeOf(FrameId);
	if (IsTerminal())
	{
		for (TActorIterator<AQRNPCColonist> It(GetWorld()); It; ++It)
		{
			if (It->IsColonistDead()) continue;
			const auto& C=It->Career;
			if (C.Bunk==Guid() || C.Office==Guid() || C.School==Guid() || C.InstructorOffice==Guid())
				return TEXT("Release the assignment or finish training first.");
		}
	}
	if (Furniture(K) || K==Kind::Door) return {};
	for (TActorIterator<AQRFramePiece> It(GetWorld()); It; ++It)
	{
		if (*It==this) continue;
		const FVector Local=GetActorTransform().InverseTransformPosition(It->GetActorLocation());
		const Kind Other=TypeOf(It->FrameId);
		const bool bInside=FMath::Max(FMath::Abs(Local.X),FMath::Abs(Local.Y))<=201.;
		if (K==Kind::Opening && Other==Kind::Door && Local.Size()<2)
			return TEXT("Take the door off its hinges first.");
		if (Bearing(K) && Lid(Other) && bInside && FMath::Abs(Local.Z-300)<2)
			return TEXT("Remove the ceiling above this wall first.");
		// The ladder stands a hand's breadth beside the edge it belongs to.
		if (Deck(K) && Other==Kind::Ladder && FMath::Max(FMath::Abs(Local.X),FMath::Abs(Local.Y))<=225. && FMath::Abs(Local.Z-Dimensions(K).Z)<2)
			return TEXT("Take the ladder away first.");
		if (Carries(K) && bInside && FMath::Abs(Local.Z-Dimensions(K).Z)<2)
			return TEXT("Clear the floor and its edges first.");
		if (Lid(K) && bInside && Furniture(Other) && FMath::Abs(Local.Z+300)<2)
			return TEXT("Remove the furnishings underneath first.");
	}
	if (Carries(K) || Lid(K))
	{
		// Tagged camp equipment and stations use their own collision and pivots.
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			if (It->IsA<AQRFramePiece>() || !It->FindComponentByClass<UQRBuildPieceTag>()) continue;
			const FVector Local=GetActorTransform().InverseTransformPosition(It->GetActorLocation());
			if (FMath::Max(FMath::Abs(Local.X),FMath::Abs(Local.Y))<205. &&
				((Carries(K) && FMath::Abs(Local.Z-Dimensions(K).Z)<25.) ||
				(Lid(K) && FMath::Abs(Local.Z+300)<25.))) return TEXT("Move the equipment first.");
		}
	}
	return {};
}

bool AQRFramePiece::CrewBuildable(FName Id)
{
	const auto K=QRFrame::TypeOf(Id);
	return K==QRFrame::Kind::Wall || K==QRFrame::Kind::Window || K==QRFrame::Kind::Half;
}

FName AQRFramePiece::RepairPart() const
{
	const QRDefence::Grade Made=QRFrame::GradeOf(FrameId);
	return Made==QRDefence::Grade::Stone ? FName(TEXT("MAT_STONE_CHUNK")) : Made==QRDefence::Grade::Timber ? FName(TEXT("MAT_GLASSBARK_LOG")) :
		FName(TEXT("MAT_SCRAP_METAL"));
}

FName AQRFramePiece::RepairIssue() const
{
	const FName Part=RepairPart();
	return Part==TEXT("MAT_STONE_CHUNK") ? FName(TEXT("Stone")) : Part==TEXT("MAT_SCRAP_METAL") ? FName(TEXT("Scrap")) : FName(TEXT("Logs"));
}

void AQRFramePiece::RestoreWall(float Progress,float Health,float Age)
{
	if (!HasAuthority() || !Breakable()) return;
	Condition=FMath::Clamp(Health,0.f,1.f);
	if (CrewBuildable(FrameId))
	{
		WallProgress=FMath::Clamp(Progress,0.f,1.f);
		ExposureHours=FMath::Max(0.f,Age);
	}
	Refresh();
	ForceNetUpdate();
}

void AQRFramePiece::WeatherWall(float Hours)
{
	if (!HasAuthority() || !CrewBuildable(FrameId) || Unfinished() || Hours<=0) return;
	// Weather never takes a wall below half; one that raiders battered further
	// than that stays as they left it.
	if (Condition<.5f) return;
	const QRDefence::Grade Made=QRFrame::GradeOf(FrameId);
	if (Made==QRDefence::Grade::Steel) Hours*=.5f;
	else if (Made==QRDefence::Grade::Composite) Hours*=.2f;
	// Acid and blown dust eat at it. A night slept through counts one bad hour.
	Hours+=FMath::Min(Hours,1.f)*(QRSky::WallWear(this)-1.f);
	Condition=QRWork::Wear(ExposureHours,Hours,Condition);
	ExposureHours+=Hours;
}

void AQRFramePiece::BuildWall(float Delta,float Speed)
{
	if (!HasAuthority() || !Unfinished()) return;
	WallProgress=QRWork::Progress(WallProgress,Delta,Speed);
	Refresh();
	if (!Unfinished())
	{
		Assemble();
		if (auto* GM=GetWorld()->GetAuthGameMode<AQRGameMode>()) GM->RecordWall(Guid());
	}
}

bool AQRFramePiece::RepairWall(UQRInventoryComponent* From)
{
	if (!HasAuthority() || !NeedsRepair() || !From || !From->TryRemoveItem(RepairPart(),1)) return false;
	// One that is down is stood up first, and made good with the next load.
	RestoreWall(1.f,Condition<QRDoors::DownShare ? .6f : 1.f,0.f);
	if (NeedsRepair()) return true;
	if (auto* GM=GetWorld()->GetAuthGameMode<AQRGameMode>()) GM->RecordWall(Guid());
	return true;
}
