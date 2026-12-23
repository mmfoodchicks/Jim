#include "QRPaperDirector.h"
#include "QRCapitalOutpost.h"
#include "QRCave.h"
#include "QRCharacter.h"
#include "QRCodexSubsystem.h"
#include "QRColonyBoardComponent.h"
#include "QRCrashSiteActor.h"
#include "QRGameMode.h"
#include "QRMeshFit.h"
#include "QRMinorPOIActor.h"
#include "QRMissionErrand.h"
#include "QRPaperRules.h"
#include "QRRemnantSite.h"
#include "QRWaterSource.h"
#include "QRWorldGenSubsystem.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "QRPaper"

const FName UQRPaperDirector::Section(TEXT("Notes"));

namespace QRPaperParts
{
	static constexpr float  EverySeconds = 2.0f;
	static constexpr int32  SurveyEvery  = 15;     // beats: places may still be on their way
	static constexpr double SheetCm      = 24.0;

	// The places one kind of paper can lie at, nearest to the start first.
	struct FPlace
	{
		TWeakObjectPtr<AActor> Host;
		FVector Middle = FVector::ZeroVector;
		double FromCm = 0.0, ToCm = 0.0;
		FString Name;
	};

	static const TCHAR* WreckOf(QRPaper::EPlace Place)
	{
		switch (Place)
		{
		case QRPaper::EPlace::Bridge:  return TEXT("MajorCrash_CommandBridge");
		case QRPaper::EPlace::Core:    return TEXT("MajorCrash_EngineeringCore");
		case QRPaper::EPlace::Luggage: return TEXT("MinorCrash_Luggage");
		case QRPaper::EPlace::Galley:  return TEXT("MinorCrash_Galley");
		case QRPaper::EPlace::MedBay:  return TEXT("MinorCrash_MedBay");
		case QRPaper::EPlace::Mast:    return TEXT("MinorCrash_Avionics");
		case QRPaper::EPlace::Power:   return TEXT("MinorCrash_PowerCore");
		case QRPaper::EPlace::Armory:  return TEXT("MinorCrash_Armory");
		default:                       return TEXT("");
		}
	}

	static void Gather(UWorld& World, QRPaper::EPlace Kind, TArray<FPlace>& Out)
	{
		const auto Add = [&Out](AActor* Host, double FromCm, double ToCm, const FString& Name)
		{
			FPlace& One = Out.AddDefaulted_GetRef();
			One.Host = Host;
			One.Middle = Host->GetActorLocation();
			One.FromCm = FromCm;
			One.ToCm = ToCm;
			One.Name = Name;
		};
		if (QRPaper::IsWreck(Kind))
		{
			const FName Wanted(WreckOf(Kind));
			for (TActorIterator<AQRCrashSiteActor> It(&World); It; ++It)
				if (Kind == QRPaper::EPlace::AnyWreck || It->ArchetypeId == Wanted)
				{
					const double Hull = FMath::Max(150.0, It->HullCm());
					Add(*It, Hull + 150.0, Hull + 900.0, It->GetSiteName().ToString());
				}
			return;
		}
		switch (Kind)
		{
		case QRPaper::EPlace::Cave:
		{
			TArray<AQRCave*> Caves;
			AQRCave::All(&World, Caves);
			for (AQRCave* Cave : Caves) Add(Cave, 170.0, 420.0, Cave->DisplayName.ToString());
			return;
		}
		case QRPaper::EPlace::Post:
			for (TActorIterator<AQRCapitalOutpost> It(&World); It; ++It) Add(*It, 350.0, 1100.0, It->OutpostName.ToString());
			return;
		case QRPaper::EPlace::Remnant:
		{
			TArray<AQRRemnantSite*> Sites;
			AQRRemnantSite::All(&World, Sites);
			for (AQRRemnantSite* Site : Sites) Add(Site, 450.0, 1300.0, Site->GetSiteName());
			return;
		}
		default: break;
		}
		for (TActorIterator<AQRMinorPOIActor> It(&World); It; ++It)
		{
			const FString Type = It->ArchetypeId.ToString();
			const bool bFits = Kind == QRPaper::EPlace::Impact ? Type == TEXT("MeteorImpactField")
				: Kind == QRPaper::EPlace::Vents ? Type == TEXT("ThermalVentField")
				: Kind == QRPaper::EPlace::Water ? (Type == TEXT("FloodedSinkhole") || Type == TEXT("IceTunnel"))
				: Kind == QRPaper::EPlace::Ridge && Type == TEXT("RazorstoneRidge") && It->HoldsBore();
			if (bFits) Add(*It, 500.0, 4500.0, AQRMinorPOIActor::ArchetypeDisplayName(It->ArchetypeId).ToString());
		}
		// No bore in this world: any ridge will do.
		if (Kind == QRPaper::EPlace::Ridge && Out.IsEmpty())
			for (TActorIterator<AQRMinorPOIActor> It(&World); It; ++It)
				if (It->ArchetypeId == FName(TEXT("RazorstoneRidge")))
					Add(*It, 500.0, 4500.0, AQRMinorPOIActor::ArchetypeDisplayName(It->ArchetypeId).ToString());
	}

	static bool Wet(UWorld& World, const FVector& At)
	{
		for (TActorIterator<AQRWaterSource> It(&World); It; ++It)
		{
			const FBox Pool = It->GetComponentsBoundingBox(true);
			if (Pool.IsValid && Pool.ExpandBy(FVector(60.0, 60.0, 0.0)).IsInsideXY(At) && At.Z < Pool.Max.Z + 30.0) return true;
		}
		return false;
	}
}

// ── A sheet ────────────────────────────────────────────────────

AQRPaper::AQRPaper()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(false);
	SetNetUpdateFrequency(1.0f);
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Ground")));

	Sheet = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Sheet"));
	Sheet->SetupAttachment(GetRootComponent());
	Sheet->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sheet->SetGenerateOverlapEvents(false);
	Sheet->SetCanEverAffectNavigation(false);

	Reach = CreateDefaultSubobject<USphereComponent>(TEXT("Reach"));
	Reach->SetupAttachment(GetRootComponent());
	Reach->SetRelativeLocation(FVector(0.0, 0.0, 16.0));
	Reach->SetSphereRadius(42.0f);
	Reach->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Reach->SetCollisionResponseToAllChannels(ECR_Ignore);
	Reach->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Reach->SetGenerateOverlapEvents(false);
	Reach->SetCanEverAffectNavigation(false);

	Glint = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glint"));
	Glint->SetupAttachment(GetRootComponent());
	Glint->SetRelativeLocation(FVector(0.0, 0.0, 45.0));
	Glint->SetIntensityUnits(ELightUnits::Lumens);
	Glint->SetIntensity(60.0f);
	Glint->SetAttenuationRadius(260.0f);
	Glint->SetLightColor(FLinearColor(1.0f, 0.82f, 0.55f));
	Glint->SetCastShadows(false);
}

void AQRPaper::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRPaper, RowPlusOne);
}

void AQRPaper::BeginPlay()
{
	Super::BeginPlay();
	UStaticMesh* Shape = QRMeshFit::Mesh(TEXT("/Game/Meshes/Handheld/SM_TEC_INTEL_FRAGMENT"));
	if (!Shape) return;
	const FBox Bounds = Shape->GetBoundingBox();
	const double Factor = QRPaperParts::SheetCm / FMath::Max(1.0, Bounds.GetSize().GetMax());
	Sheet->SetStaticMesh(Shape);
	Sheet->SetRelativeScale3D(FVector(Factor));
	Sheet->SetRelativeLocation(FVector(-Bounds.GetCenter().X * Factor, -Bounds.GetCenter().Y * Factor, 0.5 - Bounds.Min.Z * Factor));
}

bool AQRPaper::CanInteract_Implementation(AQRCharacter* By) const
{
	return By && GetRow() >= 0 && GetRow() < QRPaper::Count;
}

FText AQRPaper::GetInteractPrompt_Implementation(AQRCharacter* /*By*/) const
{
	if (GetRow() < 0 || GetRow() >= QRPaper::Count) return FText::GetEmpty();
	return FText::Format(LOCTEXT("ReadIt", "Read: {0}"), FText::FromString(UTF8_TO_TCHAR(QRPaper::Table[GetRow()].Title)));
}

void AQRPaper::Interact_Implementation(AQRCharacter* By)
{
	UQRPaperDirector* Keeper = HasAuthority() && By ? UQRPaperDirector::Get(this) : nullptr;
	if (Keeper && CanInteract_Implementation(By)) Keeper->Read(*this, *By, Where);
}

// ── The keeper ─────────────────────────────────────────────────

UQRPaperDirector* UQRPaperDirector::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UQRPaperDirector>() : nullptr;
}

bool UQRPaperDirector::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UQRPaperDirector::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.GetNetMode() == NM_Client) return;
	InWorld.GetTimerManager().SetTimer(Beat, this, &UQRPaperDirector::Look, QRPaperParts::EverySeconds, /*bLoop*/ true);
}

bool UQRPaperDirector::WasRead(int32 Row) const
{
	const UQRCodexSubsystem* Journal = GetWorld() ? GetWorld()->GetSubsystem<UQRCodexSubsystem>() : nullptr;
	return Journal && Row >= 0 && Row < QRPaper::Count && Journal->HasEntry(FName(QRPaper::Table[Row].Id));
}

void UQRPaperDirector::Look()
{
	UWorld* World = GetWorld();
	const AQRGameMode* Mode = World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!Mode || Mode->IsWorldBuildActive()) return;
	TellBoard();
	if (Beats++ % QRPaperParts::SurveyEvery == 0) Survey();
	if (Spots.Num() != QRPaper::Count) return;

	for (int32 Row = 0; Row < Spots.Num(); ++Row)
	{
		FSpot& Spot = Spots[Row];
		if (!Spot.bKnown) continue;
		double Away = 0.0;
		QRMissionErrand::NearestPlayer(World, Spot.Middle, Away);
		if (AQRPaper* There = Spot.Lying.Get())
		{
			// Read by a journal that was loaded after it was laid out, or nobody left near.
			if (WasRead(Row) || Away > QRPaper::TakenInBeyondCm) There->Destroy();
			continue;
		}
		if (Away > QRPaper::LaidWithinCm || WasRead(Row) || Spot.Misses > 40) continue;
		if (!Lay(Row)) ++Spot.Misses;
	}
}

// Which paper lies at which place. Places come up one after another while the
// world is built and stay where they are; asked again now and then until each
// paper has one.
void UQRPaperDirector::Survey()
{
	UWorld* World = GetWorld();
	const UQRWorldGenSubsystem* Grid = World ? World->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
	if (!Grid) return;
	if (Spots.Num() != QRPaper::Count) Spots.SetNum(QRPaper::Count);
	if (!Spots.ContainsByPredicate([](const FSpot& Spot) { return !Spot.bKnown; })) return;

	const FVector Start = Grid->GetSurfaceStartXY();
	TMap<uint8, TArray<QRPaperParts::FPlace>> Kinds;
	for (int32 Row = 0; Row < QRPaper::Count; ++Row)
	{
		if (Spots[Row].bKnown) continue;
		const QRPaper::EPlace Kind = QRPaper::Table[Row].Place;
		TArray<QRPaperParts::FPlace>* Places = Kinds.Find(uint8(Kind));
		if (!Places)
		{
			Places = &Kinds.Add(uint8(Kind));
			QRPaperParts::Gather(*World, Kind, *Places);
			Places->Sort([&Start](const QRPaperParts::FPlace& A, const QRPaperParts::FPlace& B)
				{ return FVector::DistSquared2D(A.Middle, Start) < FVector::DistSquared2D(B.Middle, Start); });
		}
		const int32 At = QRPaper::DealtTo(Row, Places->Num());
		if (At == INDEX_NONE) continue;
		const QRPaperParts::FPlace& Place = (*Places)[At];
		FSpot& Spot = Spots[Row];
		Spot.Middle = Place.Middle;
		Spot.FromCm = Place.FromCm;
		Spot.ToCm = Place.ToCm;
		Spot.Name = Place.Name;
		Spot.Host = Place.Host;
		Spot.bKnown = true;
	}
}

bool UQRPaperDirector::Lay(int32 Row)
{
	UWorld* World = GetWorld();
	FSpot& Spot = Spots[Row];
	const UQRWorldGenSubsystem* Grid = World ? World->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
	const int32 Seed = Grid ? Grid->WorldSeed : 0;
	const double First = double(HashCombineFast(uint32(Seed), uint32(Row + 1) * 2654435761u) % 3600u) * 0.1;
	for (double Far = Spot.FromCm; Far <= Spot.ToCm; Far += FMath::Max(120.0, Spot.FromCm * 0.3))
	{
		for (int32 Turn = 0; Turn < 12; ++Turn)
		{
			const double Angle = FMath::DegreesToRadians(First + Turn * 150.0);
			FVector At;
			if (!QRMissionErrand::Ground(World, Spot.Middle + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * Far, At, Spot.Host.Get())) continue;
			// On the ground of the place, not on a ledge above it or a hole beside it.
			if (FMath::Abs(At.Z - Spot.Middle.Z) > 250.0 + Far * 0.5 || QRPaperParts::Wet(*World, At)) continue;
			const FTransform Pose(FRotator(0.0, First + Turn * 77.0, 0.0), At);
			AQRPaper* Paper = World->SpawnActorDeferred<AQRPaper>(AQRPaper::StaticClass(), Pose, nullptr, nullptr,
				ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (!Paper) return false;
			Paper->Setup(Row, QRMissionErrand::The(Spot.Name));
			Paper->FinishSpawning(Pose);
			Spot.Lying = Paper;
			return true;
		}
	}
	return false;
}

void UQRPaperDirector::Read(AQRPaper& Paper, AQRCharacter& By, const FString& Where)
{
	UWorld* World = GetWorld();
	UQRCodexSubsystem* Journal = World ? World->GetSubsystem<UQRCodexSubsystem>() : nullptr;
	const int32 Row = Paper.GetRow();
	if (!Journal || Row < 0 || Row >= QRPaper::Count) return;
	const AQRGameMode* Mode = World->GetAuthGameMode<AQRGameMode>();
	const FName Id(QRPaper::Table[Row].Id);
	Journal->RecordPaper(Id, FText::FromString(UTF8_TO_TCHAR(QRPaper::Table[Row].Title)),
		FText::FromString(FString::Printf(TEXT("Found at %s on day %d."), *Where, Mode ? Mode->DayNumber : 1)));
	TellBoard();
	const APlayerState* Player = By.GetPlayerState();
	const FString Reader = Player ? Player->GetPlayerName() : FString(TEXT("Somebody"));
	const FString Line = FString::Printf(TEXT("%s found a note: %s    /    K"), *Reader, UTF8_TO_TCHAR(QRPaper::Table[Row].Title));
	for (AQRCharacter* Person : QRMissionErrand::Players(World))
		if (Person && Person != &By) Person->NotifyHUD(FText::FromString(Line), EQRNote::Plain);
	By.ShowPage(Id);
	Paper.Destroy();
}

// What was read, for guests, and after a load for everybody.
void UQRPaperDirector::TellBoard()
{
	UQRColonyBoardComponent* Board = UQRColonyBoardComponent::Get(GetWorld());
	const UQRCodexSubsystem* Journal = GetWorld() ? GetWorld()->GetSubsystem<UQRCodexSubsystem>() : nullptr;
	if (!Board || !Journal) return;
	int32 Known = 0;
	for (int32 Row = 0; Row < QRPaper::Count; ++Row) Known += WasRead(Row) ? 1 : 0;
	if (Known == Board->Papers.Num()) return;
	Board->Papers.Reset();
	for (int32 Row = 0; Row < QRPaper::Count; ++Row)
	{
		if (!WasRead(Row)) continue;
		FQRPaperNote& Note = Board->Papers.AddDefaulted_GetRef();
		Note.Id = FName(QRPaper::Table[Row].Id);
		Note.Where = Journal->GetEntry(Note.Id).Description.ToString();
	}
}

bool UQRPaperDirector::PlaceOf(int32 Row, FVector& Out) const
{
	if (!Spots.IsValidIndex(Row) || !Spots[Row].bKnown) return false;
	const AQRPaper* There = Spots[Row].Lying.Get();
	// Beside the place, not in the middle of its hull.
	Out = There ? There->GetActorLocation() : Spots[Row].Middle + FVector(Spots[Row].FromCm, 0.0, 0.0);
	return There || QRMissionErrand::Ground(GetWorld(), Out, Out, nullptr);
}

FString UQRPaperDirector::Report()
{
	Survey();
	FString Out;
	for (int32 Row = 0; Row < Spots.Num(); ++Row)
		Out += FString::Printf(TEXT("%-22s %-9s %s  %s\n"), UTF8_TO_TCHAR(QRPaper::Table[Row].Id),
			WasRead(Row) ? TEXT("read") : Spots[Row].Lying.IsValid() ? TEXT("lying") : Spots[Row].bKnown ? TEXT("placed") : TEXT("no place"),
			*Spots[Row].Middle.ToCompactString(), *Spots[Row].Name);
	return Out;
}

#undef LOCTEXT_NAMESPACE
