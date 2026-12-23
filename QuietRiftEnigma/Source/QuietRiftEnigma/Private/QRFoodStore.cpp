#include "QRFoodStore.h"
#include "QRCampFood.h"
#include "QRColonyActorIndex.h"
#include "QRCraftingBench.h"
#include "QRFarmPlotActor.h"
#include "QRGameMode.h"
#include "QRInventoryComponent.h"
#include "QRItemCatalog.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMeshFit.h"
#include "QRPowerPiece.h"
#include "QRSky.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

namespace QRFoodStoreLocal
{
	constexpr float  StepSeconds = 2.0f;
	constexpr double MaxHours    = 72.0;   // the longest jump of the clock that still counts
	constexpr int32  MaxStrips   = 12;

	struct FCost { const TCHAR* Id; int32 Count; };

	static const QRStore::FStore* PlanOf(FName Id)
	{
		return QRStore::Find(TCHAR_TO_ANSI(*Id.ToString()));
	}

	static FQRBuildPieceRow Row(const TCHAR* Id, const TCHAR* Node, std::initializer_list<FCost> Costs)
	{
		FQRBuildPieceRow Out;
		const QRStore::FStore* Plan = PlanOf(FName(Id));
		Out.DisplayName = FText::FromString(Plan ? FString(ANSI_TO_TCHAR(Plan->Name)) : FString(Id));
		Out.Category = EQRBuildCategory::Structural;
		Out.RequiredTechNodeId = FName(Node);
		Out.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube")));
		for (const FCost& Cost : Costs)
		{
			FQRRecipeIngredient& Entry = Out.MaterialCost.AddDefaulted_GetRef();
			Entry.ItemId = FName(Cost.Id);
			Entry.Quantity = Cost.Count;
		}
		return Out;
	}

	static FString NameOf(FName Id) { return FQRItemCatalog::DisplayNameOf(Id).ToString(); }

	static FString About(float Hours)
	{
		const int32 Whole = FMath::Max(1, FMath::CeilToInt(Hours));
		return FString::Printf(TEXT("about %d h"), Whole);
	}
}

AQRFoodStore::AQRFoodStore()
{
	// Food only, so porters bring food and nothing else. The kind is fixed
	// (QRColonyBoard.cpp refuses to change it) and sets neither name nor
	// freshness here: this class does.
	DepotKind = uint8(QRDepot::Kind::Pantry);
	InteractSphere->InitSphereRadius(40.0f);
	DepotMesh->SetStaticMesh(nullptr);
	DepotMesh->SetVisibility(false);
	DepotMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Body = CreateDefaultSubobject<UBoxComponent>(TEXT("Body"));
	Body->SetupAttachment(GetRootComponent());
	Body->InitBoxExtent(FVector(35.0, 50.0, 40.0));
	Body->SetRelativeLocation(FVector(0.0, 0.0, 40.0));
	Body->SetCollisionProfileName(TEXT("BlockAll"));
	Body->SetCollisionObjectType(ECC_WorldStatic);
	Body->SetGenerateOverlapEvents(false);
}

const TMap<FName, FQRBuildPieceRow>& AQRFoodStore::Plans()
{
	// Research nodes that exist; costs are ours. The rack is camp work, the
	// crate needs sawn planks and resin, the cold store electric parts.
	static const TMap<FName, FQRBuildPieceRow> Made = []()
	{
		using namespace QRFoodStoreLocal;
		TMap<FName, FQRBuildPieceRow> Out;
		Out.Add(FName(TEXT("PL_DRYING_RACK_T0")), Row(TEXT("PL_DRYING_RACK_T0"), TEXT("TN_FOOD_BASICS"),
			{{TEXT("MAT_BRANCH"), 8}, {TEXT("MAT_BINDING_ROPE"), 2}}));
		Out.Add(FName(TEXT("PL_SEALED_CRATE_T0")), Row(TEXT("PL_SEALED_CRATE_T0"), TEXT("TN_AGRICULTURE_T1"),
			{{TEXT("MAT_GLASSBARK_PLANK"), 6}, {TEXT("MAT_SMOKEBARK_RESIN"), 2}, {TEXT("CMP_CLOTH_BOLT"), 1}}));
		Out.Add(FName(TEXT("PL_COLD_STORE_T1")), Row(TEXT("PL_COLD_STORE_T1"), TEXT("TN_POWER_T2"),
			{{TEXT("MAT_SCRAP_METAL"), 6}, {TEXT("CMP_PLATE_PANEL"), 4}, {TEXT("MAT_POLYMER_SHEET"), 4}, {TEXT("CMP_WIRE_COIL"), 2},
			 {TEXT("CMP_CIRCUIT_BOARD"), 1}, {TEXT("CMP_FASTENER_SET"), 2}}));
		Out.Add(FName(TEXT("PL_SEED_VAULT_T1")), Row(TEXT("PL_SEED_VAULT_T1"), TEXT("TN_AGRICULTURE_T1"),
			{{TEXT("MAT_SCRAP_METAL"), 6}, {TEXT("CMP_PLATE_PANEL"), 4}, {TEXT("MAT_SMOKEBARK_RESIN"), 2}, {TEXT("CMP_FASTENER_SET"), 1}}));
		return Out;
	}();
	return Made;
}

bool AQRFoodStore::IsFoodPiece(FName Id)
{
	return QRFoodStoreLocal::PlanOf(Id) != nullptr;
}

FBox AQRFoodStore::Footprint(FName Id)
{
	const QRStore::FStore* Plan = QRFoodStoreLocal::PlanOf(Id);
	if (!Plan) return FBox(FVector(-40.0, -40.0, 0.0), FVector(40.0, 40.0, 80.0));
	return FBox(FVector(-0.5 * Plan->Deep, -0.5 * Plan->Broad, 0.0), FVector(0.5 * Plan->Deep, 0.5 * Plan->Broad, Plan->Tall));
}

FString AQRFoodStore::Hint(FName Id)
{
	const QRStore::FStore* Plan = QRFoodStoreLocal::PlanOf(Id);
	if (!Plan) return FString();
	switch (Plan->Kind)
	{
	case QRStore::EKind::Rack:
		return TEXT("Dries meat, mushrooms and tubers within a day; dry, they keep for weeks   /   Rain stops it, a roof helps   /   A fire close by speeds it up");
	case QRStore::EKind::Crate:
		return FString::Printf(TEXT("Food keeps three times as long   /   %d stacks, %.0f kg"), Plan->Wide * Plan->High, Plan->MaxKg);
	case QRStore::EKind::Vault:
		return FString::Printf(TEXT("Seed keeps for a year   /   The crew neither eats nor cooks from it   /   %d pieces of a crop are enough to start again"), QRStore::VaultStart);
	default:
		return FString::Printf(TEXT("Food keeps eight times as long   /   Needs %.2f kW from a power piece within %.0f m   /   Stays cold %.0f h without"),
			QRStore::ColdKW, QRPower::PlugMeters, QRStore::FullColdHours);
	}
}

void AQRFoodStore::Dress(AActor* Host, FName Id)
{
	const QRStore::FStore* Plan = QRFoodStoreLocal::PlanOf(Id);
	if (!Plan || !Host || !Host->GetRootComponent()) return;
	const FVector Up = FVector::UpVector, Across = FVector::RightVector, Front = -FVector::ForwardVector;
	const auto Bar = [Host](UStaticMesh* Shape, const FVector& Middle, const FVector& Along, const FVector& Face, const FVector& Size)
	{
		return QRMeshFit::Bar(Host, nullptr, Shape, Middle, Along, Face, Size);
	};
	switch (Plan->Kind)
	{
	case QRStore::EKind::Rack:
	{
		// Two pairs of crossed poles and three rails.
		UStaticMesh* Pole = QRMeshFit::Mesh(TEXT("/Game/WoodenProps/StaticMeshes/SingleParts/SingleLog1"));
		if (!Pole) Pole = QRMeshFit::Cube();
		for (const double Y : {-85.0, 85.0})
			for (const double Lean : {-1.0, 1.0})
			{
				const FVector Along = FVector(-0.19 * Lean, 0.0, 1.0).GetSafeNormal();
				Bar(Pole, FVector(15.0 * Lean, Y, 80.0), Along, Across, FVector(168.0, 6.0, 6.0));
			}
		Bar(Pole, FVector(0.0, 0.0, 150.0), Across, Up, FVector(190.0, 5.0, 5.0));
		for (const double X : {-11.0, 11.0}) Bar(Pole, FVector(X, 0.0, 95.0), Across, Up, FVector(186.0, 4.5, 4.5));
		break;
	}
	case QRStore::EKind::Crate:
	{
		UStaticMesh* Crate = QRMeshFit::Mesh(TEXT("/Game/Construction_VOL1/Meshes/SM_Crate_01a"));
		Bar(Crate ? Crate : QRMeshFit::Cube(), FVector(0.0, 0.0, 0.5 * Plan->Tall), Across, Up, FVector(Plan->Broad, Plan->Deep, Plan->Tall));
		break;
	}
	case QRStore::EKind::Vault:
	{
		// A steel chest on two runners: a lid with a rim, two clasps, a strip of
		// yellow so nobody takes it for a food box.
		UStaticMesh* Cube = QRMeshFit::Cube();
		const FLinearColor Steel(0.17f, 0.19f, 0.20f), Lid(0.24f, 0.27f, 0.28f), Dark(0.05f, 0.05f, 0.06f), Sign(0.62f, 0.45f, 0.06f);
		const double Skin = -0.5 * Plan->Deep;
		for (const double Y : {-28.0, 28.0})
			QRMeshFit::Paint(Bar(Cube, FVector(0.0, Y, 3.0), -Front, Up, FVector(Plan->Deep - 6.0, 8.0, 6.0)), Dark);
		QRMeshFit::Paint(Bar(Cube, FVector(0.0, 0.0, 29.0), Across, Up, FVector(Plan->Broad - 4.0, Plan->Deep - 4.0, 46.0)), Steel);
		QRMeshFit::Paint(Bar(Cube, FVector(0.0, 0.0, 61.0), Across, Up, FVector(Plan->Broad, Plan->Deep, 18.0)), Lid);
		QRMeshFit::Paint(Bar(Cube, FVector(Skin + 1.0, 0.0, 34.0), Across, Front, FVector(Plan->Broad - 24.0, 7.0, 3.0)), Sign);
		for (const double Y : {-26.0, 26.0})
			QRMeshFit::Paint(Bar(Cube, FVector(Skin - 0.5, Y, 52.0), Up, Front, FVector(14.0, 6.0, 3.0)), Dark);
		break;
	}
	default:
	{
		// A pale cabinet with one door, a handle and a vent.
		UStaticMesh* Cube = QRMeshFit::Cube();
		const FLinearColor Pale(0.62f, 0.66f, 0.68f), Door(0.74f, 0.78f, 0.80f), Dark(0.06f, 0.07f, 0.08f);
		const double Skin = -0.5 * Plan->Deep;
		QRMeshFit::Paint(Bar(Cube, FVector(0.0, 0.0, 0.5 * Plan->Tall + 3.0), Up, Front, FVector(Plan->Tall - 6.0, Plan->Broad, Plan->Deep - 4.0)), Pale);
		QRMeshFit::Paint(Bar(Cube, FVector(0.0, 0.0, 3.0), Across, Up, FVector(Plan->Broad - 6.0, Plan->Deep - 10.0, 6.0)), Dark);
		QRMeshFit::Paint(Bar(Cube, FVector(Skin + 1.0, 0.0, 104.0), Up, Front, FVector(130.0, Plan->Broad - 6.0, 3.0)), Door);
		QRMeshFit::Paint(Bar(Cube, FVector(Skin - 2.0, 28.0, 104.0), Up, Front, FVector(46.0, 4.0, 3.5)), Dark);
		QRMeshFit::Paint(Bar(Cube, FVector(Skin + 1.5, 0.0, 21.0), Across, Front, FVector(Plan->Broad - 16.0, 16.0, 2.0)), Dark);
		break;
	}
	}
}

void AQRFoodStore::Configure(FName InPieceId)
{
	PieceId = InPieceId;
	ReadPlan();
}

void AQRFoodStore::ReadPlan()
{
	Def = QRFoodStoreLocal::PlanOf(PieceId);
	if (!Def || !Storage) return;
	DisplayName = FText::FromString(ANSI_TO_TCHAR(Def->Name));
	Storage->MaxSlots = Storage->BaseSlots = Def->Wide * Def->High;
	Storage->InventoryGridW = Def->Wide;
	Storage->InventoryGridH = Def->High;
	Storage->MaxCarryWeightKg = Storage->BaseCarryWeightKg = Def->MaxKg;
	Storage->MaxVolumeLiters = Storage->BaseVolumeLiters = Def->MaxLitres;
	const QRStore::EKind Kind = Def->Kind;
	Storage->Accepts = [Kind](const UQRItemDefinition& Item)
	{
		if (Kind == QRStore::EKind::Vault) return AQRFarmPlotActor::CanSow(Item.ItemId);
		return (Item.Category == EQRItemCategory::Food || AQRDepotActor::HomeOf(&Item) == QRDepot::Kind::Pantry)
			&& QRStore::TakesFood(Kind, TCHAR_TO_ANSI(*Item.ItemId.ToString()));
	};
	if (Kind == QRStore::EKind::Rack) PullRadiusCm = 0.0f;   // no bench cooks what hangs here
	if (Kind == QRStore::EKind::Vault)
	{
		PullRadiusCm = 0.0f;
		Storage->SpoilScale = QRStore::VaultSpoil;
	}
	if (Kind == QRStore::EKind::Crate) Storage->SpoilScale = QRStore::CrateSpoil;
}

void AQRFoodStore::OnRep_PieceId()
{
	if (HasActorBegunPlay()) Shape();
}

void AQRFoodStore::BeginPlay()
{
	Super::BeginPlay();
	Shape();
	if (!HasAuthority()) return;
	// The depot list is what porters, cooks and benches go through.
	if (GetStoreKind() == QRStore::EKind::Rack || IsVault()) UQRColonyActorIndex::Leave(this);
	GetWorldTimerManager().SetTimer(StepTimer, this, &AQRFoodStore::Step, QRFoodStoreLocal::StepSeconds, true, FMath::FRandRange(0.5f, 2.0f));
}

void AQRFoodStore::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(StepTimer);
	Super::EndPlay(EndPlayReason);
}

void AQRFoodStore::Shape()
{
	if (bShaped || PieceId.IsNone()) return;
	if (!Def) ReadPlan();
	if (!Def) return;
	bShaped = true;
	Body->SetBoxExtent(FVector(0.5 * Def->Deep, 0.5 * Def->Broad, 0.5 * Def->Tall));
	Body->SetRelativeLocation(FVector(0.0, 0.0, 0.5 * Def->Tall));
	Dress(this, PieceId);
	if (Def->Kind == QRStore::EKind::Rack)
		for (int32 Index = 0; Index < QRFoodStoreLocal::MaxStrips; ++Index)
		{
			// Six on the top rail, three on each of the lower ones.
			const bool bTop = Index < 6;
			const double Y = bTop ? -65.0 + 26.0 * Index : -52.0 + 52.0 * ((Index - 6) / 2) + 9.0 * (Index % 2);
			const FVector Middle(bTop ? 0.0 : Index % 2 ? 11.0 : -11.0, Y, bTop ? 129.0 : 74.0);
			UStaticMeshComponent* Strip = QRMeshFit::Bar(this, nullptr, QRMeshFit::Cube(), Middle, FVector::UpVector, FVector::ForwardVector,
				FVector(38.0, 9.0 + 2.0 * (Index % 3), 1.2));
			QRMeshFit::Paint(Strip, FLinearColor(0.20f + 0.03f * (Index % 4), 0.07f, 0.045f));
			StripParts.Add(Strip);
		}
	OnRep_Strips();
}

void AQRFoodStore::OnRep_Strips()
{
	for (int32 Index = 0; Index < StripParts.Num(); ++Index)
		if (StripParts[Index]) StripParts[Index]->SetVisibility(Index < Strips);
}

bool AQRFoodStore::IsHanging(const UQRItemInstance* Item) const
{
	return GetStoreKind() == QRStore::EKind::Rack && Item && Item->IsValid() && QRCampFood::Usable(Item->SpoilProgress)
		&& !QRStore::DryingOf(TCHAR_TO_ANSI(*Item->Definition->ItemId.ToString())).Dried.empty();
}

int32 AQRFoodStore::WouldHang(const UQRItemInstance* Item, float StoreSpoil, int32 OtherFood, int32 Heads) const
{
	if (!Storage || GetStoreKind() != QRStore::EKind::Rack || !Item || !Item->IsValid() || !HasRoomFor(Item->Definition)) return 0;
	float Strength = 0.0f;
	const QRWeather::ESky Sky = QRSky::Now(this, Strength);
	return QRStore::HangsUp(TCHAR_TO_ANSI(*Item->Definition->ItemId.ToString()), Item->SpoilProgress, Item->Definition->FoodStats.SpoilRatePerHour, StoreSpoil,
		AirNow(uint8(Sky), Strength).Wet, Item->Quantity, OtherFood, Heads);
}

FString AQRFoodStore::TakesWhat() const
{
	return UTF8_TO_TCHAR(QRStore::TakesWhat(GetStoreKind()));
}

AQRPowerPiece* AQRFoodStore::GetPlug() const
{
	const UQRPowerGridSubsystem* Grid = GetStoreKind() == QRStore::EKind::Cold ? UQRPowerGridSubsystem::Get(this) : nullptr;
	return Grid ? Grid->PlugFor(GetActorLocation()) : nullptr;
}

float AQRFoodStore::GetLoadKW() const
{
	return GetStoreKind() == QRStore::EKind::Cold ? QRStore::ColdKW : 0.0f;
}

bool AQRFoodStore::HasPower() const
{
	return UQRPowerGridSubsystem::Feeds(GetPlug());
}

AQRFoodStore::FAir AQRFoodStore::AirNow(uint8 Sky, float Strength) const
{
	const QRWeather::ESky Kind = QRWeather::ESky(Sky);
	FAir Out;
	Out.Heat = Kind == QRWeather::ESky::HeatWave ? Strength : 0.0f;
	Out.Wet = Kind == QRWeather::ESky::AcidRain ? Strength : Kind == QRWeather::ESky::IceFog ? 0.5f * Strength : 0.0f;
	if (Out.Wet > 0.0f) Out.Wet *= 1.0f - QRSky::Cover(GetWorld(), GetActorLocation() + FVector(0.0, 0.0, 120.0), this);
	return Out;
}

void AQRFoodStore::PassHours(double GameHour, float Hours, EQRWeatherEvent Event, float Strength)
{
	if (!HasAuthority() || !Def || !Storage || Hours <= 0.0f) return;
	float Scale = IsVault() ? QRStore::VaultSpoil : QRStore::CrateSpoil;
	if (Def->Kind == QRStore::EKind::Cold)
	{
		bPowered = HasPower();
		Cold = QRStore::ColdAfter(Cold, bPowered, Hours);
		Scale = QRStore::ColdSpoil(Cold);
	}
	else if (Def->Kind == QRStore::EKind::Rack)
	{
		const FAir Air = AirNow(uint8(Event), Strength);
		Scale = QRStore::RackSpoil(Air.Wet);
		SleptDry += Hours * QRStore::DryRate(FMath::Fmod(GameHour, 24.0) >= 12.0, Air.Wet, Air.Heat, FireNear());
	}
	SleptHours += Hours;
	SleptAge += Hours * Scale;
	// AQRGameMode ages all food by those hours next, in one go.
	Storage->SpoilScale = SleptAge / SleptHours;
	// They are done here: the next step counts from behind them.
	if (LastHours < 0.0) LastHours = GameHour - 0.5 * Hours;
	LastHours += Hours;
}

bool AQRFoodStore::FireNear() const
{
	const FVector Here = GetActorLocation();
	const float Reach = 100.0f * QRStore::FireMeters;
	for (const AActor* Near : UQRColonyActorIndex::Benches(this))
	{
		const AQRCraftingBench* Bench = Cast<AQRCraftingBench>(Near);
		if (Bench && FVector::DistSquared(Bench->GetActorLocation(), Here) <= FMath::Square(static_cast<double>(Reach)) && Bench->HasOpenFire()) return true;
	}
	return AQRPowerPiece::HeaterNear(this, Here, Reach);
}

void AQRFoodStore::Step()
{
	const AQRGameMode* Game = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!Game || !Def || !Storage) return;
	const double Now = Game->GetTotalGameHours();
	const double From = LastHours < 0.0 || LastHours > Now ? Now : FMath::Max(LastHours, Now - QRFoodStoreLocal::MaxHours);
	LastHours = Now;
	SleptHours = SleptAge = 0.0f;

	FString Line;
	int32 Bad = 0;
	switch (Def->Kind)
	{
	case QRStore::EKind::Rack: Line = StepRack(From, Now); break;
	case QRStore::EKind::Cold: Line = StepCold(static_cast<float>(Now - From)); break;
	case QRStore::EKind::Vault: Line = StepVault(); break;
	default:
		Storage->SpoilScale = QRStore::CrateSpoil;
		Line = FString::Printf(TEXT("Food keeps three times as long   /   %d of %d places used"), Storage->Items.Num(), Storage->MaxSlots);
		break;
	}
	for (const auto& Item : Storage->Items)
		if (Item && Item->IsValid() && !QRCampFood::Usable(Item->SpoilProgress)) Bad += Item->Quantity;
	if (Bad > 0) Line += FString::Printf(TEXT("   /   %d gone off: take it out"), Bad);
	if (Line == State) return;
	State = MoveTemp(Line);
	ForceNetUpdate();
}

FString AQRFoodStore::StepRack(double From, double Now)
{
	float Strength = 0.0f;
	const QRWeather::ESky Sky = QRSky::Now(this, Strength);
	const FAir Air = AirNow(uint8(Sky), Strength);
	const float Wet = Air.Wet, Heat = Air.Heat;
	const bool bFire = FireNear();
	Storage->SpoilScale = QRStore::RackSpoil(Wet);

	// Hour 0 is dawn, so the second half of every 24 is dark. A night slept
	// through has been gone through already (PassHours).
	const auto Rate = [Wet, Heat, bFire](double Hour)
	{
		return QRStore::DryRate(FMath::Fmod(Hour, 24.0) >= 12.0, Wet, Heat, bFire);
	};
	float Dried = SleptDry;
	SleptDry = 0.0f;
	for (double At = From; At < Now; At += 1.0) Dried += Rate(At) * static_cast<float>(FMath::Min(Now - At, 1.0));

	TMap<FName, int32> Hanging;
	for (const auto& Item : Storage->Items)
		if (IsHanging(Item)) Hanging.FindOrAdd(Item->Definition->ItemId) += Item->Quantity;
	for (auto It = Batches.CreateIterator(); It; ++It)
		if (!Hanging.Contains(It.Key())) It.RemoveCurrent();

	TArray<FString> Lines;
	for (const TPair<FName, int32>& Food : Hanging)
	{
		const QRStore::FDrying Drying = QRStore::DryingOf(TCHAR_TO_ANSI(*Food.Key.ToString()));
		FBatch& Batch = Batches.FindOrAdd(Food.Key);
		const float Hours = QRStore::BatchHours(Batch.Hours, Batch.Count < 0 ? Food.Value : Batch.Count, Food.Value);
		Batch.Hours = FMath::Min(Hours + Dried, Drying.Hours);
		Batch.Count = Food.Value;
		if (Batch.Hours >= Drying.Hours) Batch.Count -= Finish(Food.Key, Drying, Batch.Count);
		if (Batch.Count <= 0) continue;
		const float Pace = Rate(Now);
		Lines.Add(FString::Printf(TEXT("%s %d: %s"), *QRFoodStoreLocal::NameOf(Food.Key), Batch.Count,
			Batch.Count < Drying.Count ? *FString::Printf(TEXT("%d more make a portion"), Drying.Count - Batch.Count) :
			Pace < 0.25f ? TEXT("too wet to dry") :
			*FString::Printf(TEXT("dry in %s"), *QRFoodStoreLocal::About((Drying.Hours - Batch.Hours) / Pace))));
	}
	int32 Ready = 0, All = 0;
	for (const auto& Item : Storage->Items)
	{
		if (!Item || !Item->IsValid()) continue;
		All += Item->Quantity;
		if (!IsHanging(Item) && QRCampFood::Usable(Item->SpoilProgress)) Ready += Item->Quantity;
	}
	const uint8 Show = static_cast<uint8>(FMath::Min(All, QRFoodStoreLocal::MaxStrips));
	if (Show != Strips)
	{
		Strips = Show;
		OnRep_Strips();
		ForceNetUpdate();
	}

	if (All == 0) return TEXT("Empty   /   Hang raw meat, mushrooms or tubers here");
	const int32 More = Lines.Num() - 2;
	if (More > 0) { Lines.SetNum(2); Lines.Add(FString::Printf(TEXT("and %d more kinds"), More)); }
	if (Ready > 0) Lines.Insert(FString::Printf(TEXT("%d dry and ready"), Ready), 0);
	if (Wet > 0.2f && !Hanging.IsEmpty()) Lines.Add(TEXT("a roof would keep the rain off"));
	return FString::Join(Lines, TEXT("   /   "));
}

int32 AQRFoodStore::Finish(FName Food, const QRStore::FDrying& Drying, int32 Count)
{
	const int32 Sets = Count / FMath::Max(Drying.Count, 1);
	const UQRItemDefinition* Product = Sets > 0 ? UQRItemDefinition::FindById(FName(ANSI_TO_TCHAR(Drying.Dried.data()))) : nullptr;
	if (!Product) return 0;
	int32 Left = Sets * Drying.Count;
	const int32 Used = Left;
	float Rot = 0.0f;
	const TArray<TObjectPtr<UQRItemInstance>> Stacks = Storage->Items;   // a copy: taking changes the list
	for (UQRItemInstance* Stack : Stacks)
	{
		if (Left <= 0) break;
		if (!IsHanging(Stack) || Stack->Definition->ItemId != Food) continue;
		const int32 Take = FMath::Min(Left, Stack->Quantity);
		const float Age = Stack->SpoilProgress;
		if (!Storage->ConsumeInstance(Stack, Take)) continue;
		Rot += Age * static_cast<float>(Take);
		Left -= Take;
	}

	// It remembers what it is made of: drying leaves poison in (QRFoodRules.h).
	UQRItemInstance* Made = NewObject<UQRItemInstance>(Storage);
	Made->Initialize(Product, Sets * Drying.Makes);
	Made->RememberIngredients({Food});
	Made->SpoilProgress = QRStore::DriedSpoil(Rot / static_cast<float>(Used));
	int32 Over = 0;
	Storage->TryAddItem(Made, Over);
	if (Over > 0)
		if (UQRItemInstance* Rest = Storage->ForceAddByDefinition(Product, Over)) Rest->CopyStateFrom(Made);
	return Used;
}

FString AQRFoodStore::StepCold(float Passed)
{
	const AQRPowerPiece* Plug = GetPlug();
	bPowered = HasPower();
	Cold = QRStore::ColdAfter(Cold, bPowered, Passed);
	Storage->SpoilScale = QRStore::ColdSpoil(Cold);
	const bool bCold = Cold >= QRStore::WarmsUpHours;
	if (bPowered) return bCold ? TEXT("Cold: food keeps eight times as long") : TEXT("Cooling down");
	const FString Why = Plug ? FString(TEXT("No power"))
		: FString::Printf(TEXT("Not plugged in: put a power piece within %.0f m"), QRPower::PlugMeters);
	return Why + (Cold > 0.0f ? FString::Printf(TEXT("   /   warm in %s"), *QRFoodStoreLocal::About(Cold)) : FString(TEXT("   /   warm: food ages as anywhere")));
}

FString AQRFoodStore::StepVault()
{
	Storage->SpoilScale = QRStore::VaultSpoil;
	TMap<FName, int32> Crops;
	CountSeed(Crops);
	if (Crops.IsEmpty()) return TEXT("Empty   /   Put in what can be sown in a bed");
	int32 Enough = 0;
	for (const TPair<FName, int32>& Crop : Crops) Enough += Crop.Value >= QRStore::VaultStart;
	return FString::Printf(TEXT("Enough to start %d %s again   /   %d of %d places used"), Enough, Enough == 1 ? TEXT("crop") : TEXT("crops"),
		Storage->Items.Num(), Storage->MaxSlots);
}

void AQRFoodStore::CountSeed(TMap<FName, int32>& Crops) const
{
	if (!IsVault() || !Storage) return;
	for (const auto& Item : Storage->Items)
		if (Item && Item->IsValid() && QRCampFood::Usable(Item->SpoilProgress) && AQRFarmPlotActor::CanSow(Item->Definition->ItemId))
			Crops.FindOrAdd(Item->Definition->ItemId) += Item->Quantity;
}

void AQRFoodStore::CaptureState(TMap<FName, float>& OutDrying, float& OutCold) const
{
	OutDrying.Reset();
	for (const TPair<FName, FBatch>& Batch : Batches) OutDrying.Add(Batch.Key, Batch.Value.Hours);
	OutCold = Cold;
}

void AQRFoodStore::RestoreState(const TMap<FName, float>& InDrying, float InCold)
{
	Batches.Reset();
	for (const TPair<FName, float>& Batch : InDrying) Batches.Add(Batch.Key, FBatch{FMath::Max(Batch.Value, 0.0f), -1});
	Cold = FMath::Clamp(InCold, 0.0f, QRStore::FullColdHours);
	LastHours = -1.0;   // the clock jumps to the saved hour as well
	if (GetStoreKind() == QRStore::EKind::Cold && Storage) Storage->SpoilScale = QRStore::ColdSpoil(Cold);
}

bool AQRFoodStore::CanInteract_Implementation(AQRCharacter* By) const
{
	return By != nullptr;
}

FText AQRFoodStore::GetInteractPrompt_Implementation(AQRCharacter* By) const
{
	return FText::FromString(FString::Printf(TEXT("Open %s%s%s"), *DisplayName.ToString(), State.IsEmpty() ? TEXT("") : TEXT("   /   "), *State));
}

void AQRFoodStore::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRFoodStore, PieceId);
	DOREPLIFETIME(AQRFoodStore, State);
	DOREPLIFETIME(AQRFoodStore, Strips);
}
