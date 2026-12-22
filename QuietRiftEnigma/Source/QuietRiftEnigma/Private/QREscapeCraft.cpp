#include "QREscapeCraft.h"
#include "QRBuildTypes.h"
#include "QRCharacter.h"
#include "QRColonyActorIndex.h"
#include "QRDepotActor.h"
#include "QRDragSled.h"
#include "QRGameMode.h"
#include "QRInventoryComponent.h"
#include "QRMeshFit.h"
#include "QRMissionDirector.h"
#include "QRNPCColonist.h"
#include "QRSaveTypes.h"
#include "QRStoryDirector.h"
#include "QRSurvivalComponent.h"
#include "QRWorldItem.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"

// The look below knows the parts by number.
static_assert(QREscape::Find("REF_LAUNCH_DRIVE") == 0 && QREscape::Find("REF_GUIDANCE_CORE") == 1 &&
	QREscape::Find("REF_CRYO_CRADLE") == 2 && QREscape::PartCount == 3, "QREscapeCraft.cpp follows QREscape::Parts");

namespace QREscapeYard
{
	static FName ItemOf(int32 Part)
	{
		return FName(ANSI_TO_TCHAR(QREscape::Parts[Part].Item.data()));   // a literal, so it ends with a zero
	}

	static FText NameOf(int32 Part)
	{
		return FText::FromString(ANSI_TO_TCHAR(QREscape::Parts[Part].Name));
	}

	// "Launch Drive, Cryo Cradle"; with the wreck each one lies in on request.
	static FText ListOf(unsigned Bits, bool bWhere)
	{
		TArray<FString> Names;
		for (int32 I = 0; I < QREscape::PartCount; ++I)
		{
			if (!QREscape::Has(Bits, I)) continue;
			const FString Name = ANSI_TO_TCHAR(QREscape::Parts[I].Name);
			Names.Add(bWhere ? Name + TEXT(" (") + ANSI_TO_TCHAR(QREscape::Parts[I].From) + TEXT(")") : Name);
		}
		return FText::FromString(FString::Join(Names, TEXT(", ")));
	}

	static bool Near(const AActor& A, const FVector& Site, double ReachCm)
	{
		return FVector::DistSquared2D(A.GetActorLocation(), Site) <= FMath::Square(ReachCm);
	}

	static bool Alive(const AQRCharacter* Player)
	{
		return Player && !(Player->Survival && Player->Survival->bIsDead);
	}

	// Takes one of a part out of whatever holds it beside the craft: the pack
	// first, then the depots in reach, a sled, the ground.
	static bool Take(UWorld& World, const FVector& Site, const AQRCharacter& By, FName Part)
	{
		TArray<UQRInventoryComponent*> Stores;
		AQRDepotActor::StoragesServing(&World, Site, Stores);
		Stores.Insert(By.Inventory.Get(), 0);
		for (TActorIterator<AQRDragSled> It(&World); It; ++It)
			if (Near(**It, Site, QREscape::HandReachCm)) Stores.Add(It->Storage.Get());
		for (UQRInventoryComponent* Store : Stores)
			if (Store && Store->CountItem(Part) > 0 && Store->TryRemoveItem(Part, 1)) return true;
		for (TActorIterator<AQRWorldItem> It(&World); It; ++It)
		{
			if (It->ItemId != Part || !Near(**It, Site, QREscape::HandReachCm)) continue;
			It->Destroy();   // ship parts lie singly
			return true;
		}
		return false;
	}

	static bool HoldsPart(const UQRInventoryComponent* Store)
	{
		for (int32 I = 0; Store && I < QREscape::PartCount; ++I)
			if (Store->CountItem(ItemOf(I)) > 0) return true;
		return false;
	}

	static bool PartInCamp(const UWorld* World)
	{
		TArray<FVector> Yards;
		for (const AQRDepotActor* Depot : UQRColonyActorIndex::Depots(World))
		{
			if (HoldsPart(Depot->Storage)) return true;
			Yards.Add(Depot->GetActorLocation());
		}
		const auto InCamp = [&Yards](const AActor& What)
		{
			for (const FVector& Yard : Yards) if (Near(What, Yard, QREscape::CampCm)) return true;
			return false;
		};
		for (TActorIterator<AQRDragSled> It(World); It; ++It)
			if (HoldsPart(It->Storage) && InCamp(**It)) return true;
		for (TActorIterator<AQRWorldItem> It(World); It; ++It)
		{
			for (int32 I = 0; I < QREscape::PartCount; ++I)
				if (It->ItemId == ItemOf(I) && InCamp(**It)) return true;
		}
		return false;
	}

	static int32 Engineers(const UWorld* World)
	{
		int32 Count = 0;
		for (const AQRNPCColonist* It : UQRColonyActorIndex::Colonists(World))
			if (It->bRecruited && !It->IsColonistDead() && It->ColonistRole == EQRNPCRole::Engineer) ++Count;
		return Count;
	}

	// The craft as it stands at a stage. Stand-ins from other packs; what the
	// project has no shape for is an engine shape.
	static void Build(AActor* Host, const QREscape::State& At, TArray<TObjectPtr<UStaticMeshComponent>>* Keep)
	{
		if (!Host || !Host->GetRootComponent()) return;
		const FVector Up = FVector::UpVector, Side = FVector::RightVector, Front = -FVector::ForwardVector;
		const FLinearColor Dark(0.055f, 0.06f, 0.065f), Skin(0.42f, 0.44f, 0.46f);
		const auto Bar = [Host, Keep](const TCHAR* Path, const FVector& Middle, const FVector& Along, const FVector& Face, const FVector& Size)
		{
			UStaticMesh* Shape = QRMeshFit::Mesh(Path);
			UStaticMeshComponent* Part = QRMeshFit::Bar(Host, nullptr, Shape ? Shape : QRMeshFit::Cube(), Middle, Along, Face, Size);
			if (Part && Keep) Keep->Add(Part);
			return Part;
		};
		const TCHAR* Truss = TEXT("/Game/ModularSciFiStation/Environment/Scaffold/SM_scaffold_400_01");
		const TCHAR* Strut = TEXT("/Game/ModularSciFiStation/Environment/Scaffold/SM_hydraulic_pillar_200_01");
		const TCHAR* Bottle = TEXT("/Game/DeepWaterStation/Meshes/SM_GasCylinderA01");

		// The frame: a square of beams, four legs, the hull and its tanks.
		for (const double S : {-1.0, 1.0})
		{
			Bar(Truss, FVector(S * 185.0, 0.0, 16.0), Side, Up, FVector(370.0, 24.0, 24.0));
			Bar(Truss, FVector(0.0, S * 185.0, 16.0), FVector::ForwardVector, Up, FVector(370.0, 24.0, 24.0));
			for (const double T : {-1.0, 1.0})
			{
				const FVector Foot(S * 180.0, T * 180.0, 6.0), Hip(S * 92.0, T * 92.0, 200.0);
				const FVector Leg = Hip - Foot;
				Bar(Strut, (Foot + Hip) * 0.5, Leg, FVector::CrossProduct(Leg, Up).GetSafeNormal(), FVector(Leg.Size(), 22.0, 22.0));
				QRMeshFit::Paint(Bar(TEXT("/Engine/BasicShapes/Cube"), Foot, Side, Up, FVector(62.0, 62.0, 10.0)), Dark);
			}
			Bar(Bottle, FVector(40.0, S * 128.0, 245.0), Up, Side * S, FVector(190.0, 44.0, 44.0));
		}
		Bar(TEXT("/Game/Polar/Meshes/Props/SM_Tank"), FVector(0.0, 0.0, 285.0), Up, Front, FVector(330.0, 218.0, 218.0));
		QRMeshFit::Paint(Bar(TEXT("/Engine/BasicShapes/Sphere"), FVector(0.0, 0.0, 445.0), Side, Up, FVector(206.0, 206.0, 150.0)), Skin);
		Bar(TEXT("/Game/DeepWaterStation/Meshes/SM_Hatch01"), FVector(-113.0, 0.0, 300.0), Up, Front, FVector(112.0, 112.0, 16.0));
		Bar(TEXT("/Game/ModularSciFiStation/Environment/Ladders/SM_ladder_200_01"), FVector(-124.0, 0.0, 124.0), Up, Front,
			FVector(236.0, 48.0, 10.0));

		// The parts, from the moment they hang in the frame.
		const unsigned In = QREscape::AllParts & ~QREscape::Missing(At);
		if (QREscape::Has(In, 0))
			QRMeshFit::Paint(Bar(TEXT("/Engine/BasicShapes/Cone"), FVector(0.0, 0.0, 74.0), Side, Up, FVector(136.0, 136.0, 104.0)), Dark);
		if (QREscape::Has(In, 1))
		{
			Bar(TEXT("/Game/DeepWaterStation/Meshes/SM_Device01"), FVector(-30.0, 118.0, 384.0), Up, Side, FVector(72.0, 52.0, 26.0));
			Bar(TEXT("/Game/ModularSciFiStation/Environment/Props/Radar/SM_antenna_02"), FVector(0.0, 0.0, 575.0), Up, Front, FVector(120.0, 30.0, 30.0));
		}
		if (QREscape::Has(In, 2))
			Bar(TEXT("/Game/DeepWaterStation/Meshes/SM_OxygenCylinder01"), FVector(128.0, 0.0, 285.0), Up, FVector::ForwardVector, FVector(206.0, 80.0, 66.0));

		// A stage of poles and planks to work from, until the last bolt.
		if (QREscape::Finished(At)) return;
		for (const double S : {-1.0, 1.0})
		{
			for (const double T : {-1.0, 1.0})
				Bar(TEXT("/Game/WoodenProps/StaticMeshes/SingleParts/SingleLog1"), FVector(S * 196.0, T * 196.0, 250.0), Up, Front, FVector(500.0, 10.0, 10.0));
			for (int32 I = 0; I < 3; ++I)
				Bar(I % 2 ? TEXT("/Game/WoodenProps/StaticMeshes/SingleParts/Plank1") : TEXT("/Game/WoodenProps/StaticMeshes/SingleParts/Plank2"),
					FVector(0.0, S * (152.0 + 22.0 * I), 236.0), FVector::ForwardVector, Up, FVector(410.0, 21.0, 4.0));
		}
	}
}

AQREscapeCraft::AQREscapeCraft()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;   // only while somebody works on it
	PrimaryActorTick.TickInterval = 0.25f;
	bReplicates = true;
	SetReplicatingMovement(false);
	SetNetUpdateFrequency(4.0f);
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Ground")));

	Shell = CreateDefaultSubobject<UBoxComponent>(TEXT("Shell"));
	Shell->SetupAttachment(GetRootComponent());
	Shell->InitBoxExtent(FVector(118.0, 118.0, 230.0));
	Shell->SetRelativeLocation(FVector(0.0, 0.0, 230.0));
	Shell->SetCollisionProfileName(TEXT("BlockAll"));
	Shell->SetCollisionObjectType(ECC_WorldStatic);
	Shell->SetGenerateOverlapEvents(false);

	ReadyLamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("ReadyLamp"));
	ReadyLamp->SetupAttachment(GetRootComponent());
	ReadyLamp->SetRelativeLocation(FVector(-170.0, 0.0, 330.0));
	ReadyLamp->SetLightColor(FLinearColor(0.72f, 0.90f, 1.0f));
	ReadyLamp->SetIntensity(900.0f);
	ReadyLamp->SetAttenuationRadius(900.0f);
	ReadyLamp->SetCastShadows(false);
	ReadyLamp->SetVisibility(false);
}

const FQRBuildPieceRow& AQREscapeCraft::Plan()
{
	static const FQRBuildPieceRow Row = []
	{
		FQRBuildPieceRow Out;
		Out.DisplayName = FText::FromString(TEXT("Escape Craft"));
		Out.Category = EQRBuildCategory::Structural;
		Out.RequiredTechNodeId = TechId();
		Out.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube")));
		Out.MaterialCost.Add({FName(TEXT("MAT_SCRAP_METAL")),40,false});
		Out.MaterialCost.Add({FName(TEXT("CMP_PLATE_PANEL")),16,false});
		Out.MaterialCost.Add({FName(TEXT("CMP_FASTENER_SET")),10,false});
		Out.MaterialCost.Add({FName(TEXT("MAT_POLYMER_SHEET")),8,false});
		Out.MaterialCost.Add({FName(TEXT("CMP_WIRE_COIL")),10,false});
		Out.MaterialCost.Add({FName(TEXT("CMP_CIRCUIT_BOARD")),6,false});
		Out.MaterialCost.Add({FName(TEXT("CMP_CAPACITOR_BANK")),4,false});
		Out.MaterialCost.Add({FName(TEXT("MAT_SUNWIRE_INGOT")),6,false});
		return Out;
	}();
	return Row;
}

FString AQREscapeCraft::Hint()
{
	return TEXT("4 × 4 m under open sky   /   Then fit the three ship parts with F   /   With a part in, it stays where it stands");
}

void AQREscapeCraft::Dress(AActor* Host)
{
	QREscapeYard::Build(Host, QREscape::State{}, nullptr);
}

// ── For the camps and the story ─────────────────────────────────────────

bool AQREscapeCraft::DrawsRaids(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const AQRGameMode* Mode = World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!Mode) return false;
	// Every camp asks once a second, and this walks over what lies about.
	static TWeakObjectPtr<const UWorld> LookedAt;
	static double LookedWhen = 0.0;
	static bool bAnswer = false;
	const double Seconds = World->GetTimeSeconds();
	if (LookedAt.Get() == World && Seconds >= LookedWhen && Seconds < LookedWhen + 5.0) return bAnswer;
	LookedAt = World;
	LookedWhen = Seconds;

	bool bUnfinished = false;
	for (TActorIterator<AQREscapeCraft> It(World); It; ++It) bUnfinished |= !It->IsFinished();
	const UQRStoryDirector* Story = Mode->MissionDirector ? Mode->MissionDirector->GetStory() : nullptr;
	bAnswer = QREscape::DrawsRaids(!bUnfinished && QREscapeYard::PartInCamp(World), bUnfinished, Story && Story->IsFuelling());
	return bAnswer;
}

bool AQREscapeCraft::Watched(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World) return false;
	for (TActorIterator<AQREscapeCraft> It(World); It; ++It)
	{
		if (!It->IsFinished()) continue;
		for (FConstPlayerControllerIterator PC = World->GetPlayerControllerIterator(); PC; ++PC)
		{
			const AQRCharacter* Player = PC->IsValid() ? Cast<AQRCharacter>((*PC)->GetPawn()) : nullptr;
			if (QREscapeYard::Alive(Player) && QREscapeYard::Near(*Player, It->GetActorLocation(), QREscape::WatchCm)) return true;
		}
	}
	return false;
}

// ── The stage ───────────────────────────────────────────────────────────

QREscape::State AQREscapeCraft::Stage() const
{
	if (HasAuthority()) return Job;
	QREscape::State Out;
	Out.Fitted = FittedBits;
	Out.Now    = HangingPart;
	Out.Work   = WorkPercent * 0.01f;
	return QREscape::Clean(Out);
}

void AQREscapeCraft::Tell()
{
	FittedBits  = static_cast<uint8>(Job.Fitted);
	HangingPart = static_cast<uint8>(Job.Now);
	WorkPercent = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Job.Work * 100.0f), 0, 100));
	bWorking    = Worker.IsValid();
	Show();
}

void AQREscapeCraft::Show()
{
	const QREscape::State At = Stage();
	const int32 Look = static_cast<int32>(QREscape::Missing(At)) * 2 + (QREscape::Finished(At) ? 1 : 0);
	if (Look == Shown || !bStanding) return;
	Shown = Look;
	for (UStaticMeshComponent* Part : Pieces) if (Part) Part->DestroyComponent();
	Pieces.Reset();
	QREscapeYard::Build(this, At, &Pieces);
	ReadyLamp->SetVisibility(QREscape::Finished(At));
}

void AQREscapeCraft::OnRep_Stage()
{
	Show();
}

void AQREscapeCraft::BeginPlay()
{
	Super::BeginPlay();
	bStanding = true;
	Show();
}

void AQREscapeCraft::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQREscapeCraft, FittedBits);
	DOREPLIFETIME(AQREscapeCraft, HangingPart);
	DOREPLIFETIME(AQREscapeCraft, WorkPercent);
	DOREPLIFETIME(AQREscapeCraft, bWorking);
}

FString AQREscapeCraft::RemovalBlocker() const
{
	return PartsIn() > 0 ? TEXT("A ship part is in it. The Escape Craft stays where it stands.") : FString();
}

void AQREscapeCraft::Capture(FQRBuildableSaveData& Out) const
{
	Out.ShipPartsIn   = static_cast<uint8>(Job.Fitted);
	Out.ShipPartHangs = static_cast<uint8>(Job.Now);
	Out.ShipPartWork  = Job.Work;
}

void AQREscapeCraft::Restore(const FQRBuildableSaveData& In)
{
	StopWork();
	Job.Fitted = In.ShipPartsIn;
	Job.Now    = In.ShipPartHangs;
	Job.Work   = In.ShipPartWork;
	Job = QREscape::Clean(Job);
	Tell();
}

// ── The work ────────────────────────────────────────────────────────────

void AQREscapeCraft::StopWork()
{
	Worker = nullptr;
	bWorking = false;
	SetActorTickEnabled(false);
}

void AQREscapeCraft::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority()) return;
	AQRCharacter* Player = Worker.Get();
	const bool bAble = QREscapeYard::Alive(Player);
	if (!bAble || FVector::Dist2D(Player->GetActorLocation(), WorkFrom) > QREscape::WorkReachCm)
	{
		StopWork();
		if (bAble) Player->NotifyHUD(NSLOCTEXT("QR", "CraftStopped", "You stopped. What you have done so far still counts."));
		Tell();
		return;
	}
	const int32 Part = Job.Now - 1;
	if (QREscape::Worked(Job, DeltaSeconds, QREscapeYard::Engineers(GetWorld())))
	{
		StopWork();
		const AQRGameMode* Mode = GetWorld()->GetAuthGameMode<AQRGameMode>();
		if (Mode && Mode->MissionDirector)
		{
			Mode->MissionDirector->TellAll(FText::Format(NSLOCTEXT("QR", "CraftPartIn", "{0} fitted.  {1}"), QREscapeYard::NameOf(Part),
				FText::FromString(ANSI_TO_TCHAR(QREscape::Left(QREscape::PartCount - QREscape::Count(Job.Fitted))))));
		}
		UE_LOG(LogTemp, Log, TEXT("[QREscape] %s fitted, %d of %d"), *QREscapeYard::ItemOf(Part).ToString(),
			QREscape::Count(Job.Fitted), QREscape::PartCount);
	}
	Tell();
}

bool AQREscapeCraft::CanInteract_Implementation(AQRCharacter* By) const
{
	return By && !bWorking && !IsFinished();
}

FText AQREscapeCraft::GetInteractPrompt_Implementation(AQRCharacter* /*By*/) const
{
	const QREscape::State At = Stage();
	if (QREscape::Finished(At))
		return NSLOCTEXT("QR", "CraftReady", "Escape Craft    /    Ready    /    The council chooses the course in the journal (K)");
	if (At.Now > 0)
	{
		const FText Part = QREscapeYard::NameOf(At.Now - 1);
		const FText Done = FText::AsNumber(static_cast<int32>(WorkPercent));
		return bWorking
			? FText::Format(NSLOCTEXT("QR", "CraftWorking", "Fitting the {0}    /    {1} %    /    Stay close"), Part, Done)
			: FText::Format(NSLOCTEXT("QR", "CraftResume", "Go on fitting the {0}    /    {1} % done    /    Stay close while you work"), Part, Done);
	}
	return FText::Format(NSLOCTEXT("QR", "CraftStart", "Fit a ship part    /    Still missing: {0}"),
		QREscapeYard::ListOf(QREscape::Missing(At), false));
}

void AQREscapeCraft::Interact_Implementation(AQRCharacter* By)
{
	UWorld* World = GetWorld();
	if (!HasAuthority() || !World || !By || Worker.IsValid() || IsFinished()) return;
	if (!QREscapeYard::Near(*By, GetActorLocation(), QREscape::HalfWidthCm + QREscape::WorkReachCm)) return;
	if (Job.Now == 0)
	{
		for (int32 I = 0; I < QREscape::PartCount && Job.Now == 0; ++I)
		{
			if (!QREscape::Has(QREscape::Missing(Job), I) || !QREscapeYard::Take(*World, GetActorLocation(), *By, QREscapeYard::ItemOf(I))) continue;
			Job.Now  = I + 1;
			Job.Work = 0.0f;
		}
		if (Job.Now == 0)
		{
			By->NotifyHUD(FText::Format(NSLOCTEXT("QR", "CraftNoPart",
				"Bring a part here: in your pack, on a sled or into a depot close by. Still missing: {0}."),
				QREscapeYard::ListOf(QREscape::Missing(Job), true)));
			return;
		}
		By->NotifyHUD(FText::Format(NSLOCTEXT("QR", "CraftPartHangs", "The {0} hangs in the frame. About {1} seconds to bolt it in, stay close."),
			QREscapeYard::NameOf(Job.Now - 1), FText::AsNumber(QREscape::SecondsLeft(Job, QREscapeYard::Engineers(World)))));
	}
	Worker   = By;
	WorkFrom = By->GetActorLocation();
	SetActorTickEnabled(true);
	Tell();
}
