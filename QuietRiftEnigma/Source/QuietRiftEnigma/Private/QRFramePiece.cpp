#include "QRFramePiece.h"
#include "QRFrameRules.h"
#include "ProceduralMeshComponent.h"
#include "QRBuildPieceTag.h"
#include "QRCrashClearing.h"
#include "QRWaterSource.h"
#include "QRWildlands.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"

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
			{TEXT("BLD_WALL_WINDOW"),Kind::Window,TEXT("Window wall"),3},
			{TEXT("BLD_WALL_DOORWAY"),Kind::Opening,TEXT("Doorway"),3},
			{TEXT("BLD_WALL_HALF"),Kind::Half,TEXT("Half wall"),2},
			{TEXT("BLD_DOOR_WOOD"),Kind::Door,TEXT("Timber door"),2},
			{TEXT("BLD_DOOR_REINFORCED"),Kind::Door,TEXT("Reinforced door"),2},
			{TEXT("BLD_FLOOR_WOOD"),Kind::Floor,TEXT("Upper floor • Timber"),2},
			{TEXT("BLD_FLOOR_STONE"),Kind::Floor,TEXT("Upper floor • Stone"),2},
			{TEXT("BLD_ROOF_FLAT"),Kind::Flat,TEXT("Flat roof"),3},
			{TEXT("BLD_ROOF_PITCHED"),Kind::Pitch,TEXT("Pitched roof"),3}
		};
		return Data;
	}

	static Kind TypeOf(FName Id)
	{
		for (const Plan& P : Definitions()) if (P.Id==Id) return P.Type;
		return Kind::Other;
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
		return FTransform(Align,FVector(0,0,Target.Z*.5)-Align.RotateVector(Box.GetCenter()*Scale),Scale);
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
			Row.Category=Edge(P.Type) ? EQRBuildCategory::Wall : Deck(P.Type) ? EQRBuildCategory::Floor :
				P.Type==Kind::Door ? EQRBuildCategory::Door : EQRBuildCategory::Roof;
			const FString Id=P.Id.ToString();
			Row.Mesh=TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(FString::Printf(
				TEXT("/Game/Meshes/walls_structures/SM_%s.SM_%s"),*Id,*Id)));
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
	return Lid(K) ? 3 : 4;
}

FString AQRFramePiece::Hint(FName Id)
{
	using namespace QRFrame;
	const Kind K=TypeOf(Id);
	if (K==Kind::Base) return TEXT("4 × 4 m   /   Level ground or adjoining foundation");
	if (K==Kind::Door) return TEXT("Aim through a doorway   /   F to open and close");
	if (K==Kind::Half) return TEXT("1.5 m railing   /   Cannot support a roof");
	if (Edge(K)) return TEXT("3 m high   /   Aim at a foundation or floor edge");
	if (Lid(K)) return TEXT("4 × 4 m   /   Needs two opposite full walls");
	return {};
}

AQRFramePiece::AQRFramePiece()
{
	bReplicates=true;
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
	DOREPLIFETIME(AQRFramePiece,SurfaceMesh);
	DOREPLIFETIME(AQRFramePiece,bDoorOpen);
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
	if (QRFrame::TypeOf(Id)==QRFrame::Kind::Pitch) QRFrame::Gables(Ghost,Mesh);
}

bool AQRFramePiece::IsDoor() const { return QRFrame::TypeOf(FrameId)==QRFrame::Kind::Door; }
bool AQRFramePiece::ProvidesCover() const { return QRFrame::Lid(QRFrame::TypeOf(FrameId)); }

void AQRFramePiece::Refresh()
{
	using namespace QRFrame;
	if (!SurfaceMesh || FrameId.IsNone()) return;
	const Kind K=TypeOf(FrameId);
	const FVector Half=Extent(K);
	const FVector Pivot(0,IsDoor() ? -Half.Y : 0.,0);
	Hinge->SetRelativeLocationAndRotation(Pivot,FRotator(0,bDoorOpen ? -90 : 0,0));
	Surface->SetStaticMesh(SurfaceMesh);
	if (K==Kind::Pitch) Gables(this,SurfaceMesh);
	FTransform Local=Fit(SurfaceMesh,K);
	Local.AddToTranslation(-Pivot);
	Surface->SetRelativeTransform(Local);
	auto Solid=[&](int32 Index, FVector Center, FVector Radius)
	{
		auto* Box=Blocks[Index].Get();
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
	else Solid(0,FVector(0,0,Half.Z),Half);
}

bool AQRFramePiece::ToggleDoor()
{
	if (!HasAuthority() || !IsDoor()) return false;
	// Keep the leaf from materialising inside a pawn or furniture at the destination.
	const FVector Local=bDoorOpen ? FVector(0,0,109) : FVector(65,-59,109);
	const FVector Radius=bDoorOpen ? FVector(3,58,107) : FVector(52,3,107);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(QRDoor),false,this);
	// The first 10 cm of the swing are beside the jamb, inside the opening.
	if (GetWorld()->OverlapBlockingTestByChannel(GetActorTransform().TransformPosition(Local),
		GetActorQuat(),ECC_Pawn,FCollisionShape::MakeBox(Radius),Params)) return false;
	bDoorOpen=!bDoorOpen;
	Refresh();
	ForceNetUpdate();
	return true;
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
	TArray<Pose,TInlineAllocator<32>> Nearby;
	for (TActorIterator<AQRFramePiece> It(World); It; ++It)
	{
		const FVector P=It->GetActorLocation();
		if (FVector::DistSquared(P,Eye)>FMath::Square(1450.)) continue;
		Nearby.Add(Pose{TypeOf(It->FrameId),P.X,P.Y,P.Z,It->GetActorRotation().Yaw});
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
		if (!bContact || !Deck(P.K) || (K==Kind::Base && P.K!=Kind::Base)) continue;
		if (Lid(K))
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
	if (Best==TNumericLimits<double>::Max())
	{
		if (K==Kind::Door) return Reject(TEXT("Aim at the centre of a doorway."));
		if (Lid(K)) return Reject(TEXT("Aim at the floor below the span."));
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
		if (!Spans(Mask)) return Reject(TEXT("Add full walls on two opposite edges."));
	}
	for (const Pose& Other : Nearby)
	{
		if (!Coincident(Chosen,Other)) continue;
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
	else if (Blocked(Centre,Half)) return Reject(TEXT("Space blocked. Step back or clear the site."));
	return true;
}
