#include "QRCampPiece.h"
#include "QRCampLife.h"
#include "QRCharacter.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMeshFit.h"
#include "QRSaveTypes.h"
#include "QRSurvivalComponent.h"
#include "QRUISound.h"
#include "QRWellRules.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Misc/Paths.h"
#include "Net/UnrealNetwork.h"

namespace QRCampKit
{
	// None of these has a model yet: parts of other packs, fitted to size.
	static const TCHAR* const Cask  = TEXT("/Game/WoodenProps/StaticMeshes/SingleParts/Barrel1");
	static const TCHAR* const Plank = TEXT("/Game/WoodenProps/StaticMeshes/SingleParts/Plank1");
	static const TCHAR* const Log   = TEXT("/Game/WoodenProps/StaticMeshes/SingleParts/SingleLog1");
	static const TCHAR* const Board = TEXT("/Game/Meshes/walls_structures/SM_BLD_WALL_WOOD");
	static const TCHAR* const Roof  = TEXT("/Game/Meshes/walls_structures/SM_BLD_ROOF_FLAT");
	static const TCHAR* const Table = TEXT("/Game/WinterTown/Meshes/FurnitureMeshes/SM_Table01");
	static const TCHAR* const Cot   = TEXT("/Game/WinterTown/Meshes/FurnitureMeshes/SM_Bed01");
	static const TCHAR* const Stone = TEXT("/Game/Meshes/walls_structures/SM_BLD_PILLAR");

	static const FName PelletId(TEXT("CON_FILTER_PELLETS_POUCH"));

	struct FCost { const TCHAR* Id; int32 Count; };
	static FQRBuildPieceRow Row(const TCHAR* Name, const TCHAR* Shape, const TCHAR* Node, std::initializer_list<FCost> Costs)
	{
		FQRBuildPieceRow Out;
		Out.DisplayName = FText::FromString(Name);
		Out.Category = EQRBuildCategory::Structural;
		const FString Path(Shape);
		Out.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(Path + TEXT(".") + FPaths::GetCleanFilename(Path)));
		Out.ActorClass = AQRCampPiece::StaticClass();
		Out.RequiredTechNodeId = FName(Node);
		for (const FCost& Cost : Costs) Out.MaterialCost.Add({ FName(Cost.Id), Cost.Count, false });
		return Out;
	}

	// Puts the parts on an actor: the real thing, or the ghost.
	struct FMaking
	{
		AActor& Host;
		void Put(const TCHAR* Path, const FVector& Middle, const FVector& Along, const FVector& Face, const FVector& Size) const
		{
			UStaticMesh* Shape = QRMeshFit::Mesh(Path);
			UStaticMeshComponent* Made = QRMeshFit::Bar(&Host, nullptr, Shape ? Shape : QRMeshFit::Cube(), Middle, Along, Face, Size);
			if (Made && !Shape) QRMeshFit::Paint(Made, FLinearColor(0.14f, 0.085f, 0.045f));
		}
		void Slab(const FVector& Middle, const FVector& Along, const FVector& Face, const FVector& Size, const FLinearColor& Tone) const
		{
			QRMeshFit::Paint(QRMeshFit::Bar(&Host, nullptr, QRMeshFit::Cube(), Middle, Along, Face, Size), Tone);
		}
	};

	static void Dress(const FMaking& Make, EQRCampThing What)
	{
		const FVector X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
		const FLinearColor Cloth(0.33f, 0.31f, 0.25f), Dark(0.02f, 0.015f, 0.01f);
		switch (What)
		{
		case EQRCampThing::Cask:
			for (const double S : { -1.0, 1.0 }) Make.Put(Log, FVector(0, S * 26, 9), X, Z, FVector(92, 18, 18));
			Make.Put(Cask, FVector(0, 0, 72), Z, X, FVector(108, 84, 84));
			Make.Slab(FVector(-46, 0, 40), X, Z, FVector(18, 5, 5), FLinearColor(0.32f, 0.24f, 0.10f));   // the tap
			break;
		case EQRCampThing::Catcher:
			for (const double SX : { -1.0, 1.0 })
				for (const double SY : { -1.0, 1.0 })
					Make.Put(Log, FVector(SX * 78, SY * 78, SX < 0 ? 62 : 84), Z, X, FVector(SX < 0 ? 124 : 168, 8, 8));
			// Two sheets that lean to the middle, and the barrel under it.
			for (const double S : { -1.0, 1.0 })
				Make.Slab(FVector(0, S * 40, 138), FVector(158, 0, 40), FVector(-0.24, S * -0.42, 1), FVector(166, 86, 2), Cloth);
			Make.Put(Cask, FVector(-44, 0, 36), Z, X, FVector(72, 56, 56));
			break;
		case EQRCampThing::Latrine:
			Make.Put(Board, FVector(56, 0, 98), Y, X, FVector(124, 196, 8));
			for (const double S : { -1.0, 1.0 }) Make.Put(Board, FVector(0, S * 58, 98), X, Y, FVector(116, 196, 8));
			Make.Slab(FVector(-57, 0, 104), Y, X, FVector(108, 172, 2), Cloth);                             // the curtain
			Make.Put(Roof, FVector(0, 0, 202), X, Z, FVector(134, 140, 10));
			Make.Put(Plank, FVector(26, 0, 44), Y, Z, FVector(108, 52, 6));
			Make.Slab(FVector(26, 0, 48), Y, Z, FVector(28, 28, 1), Dark);
			break;
		case EQRCampThing::Sickbed:
			Make.Put(Cot, FVector(0, 0, 30), X, Z, FVector(200, 92, 60));
			for (const double S : { -1.0, 1.0 }) Make.Put(Log, FVector(100, S * 44, 82), Z, X, FVector(164, 6, 6));
			Make.Slab(FVector(100, 0, 112), Y, X, FVector(88, 96, 1), FLinearColor(0.55f, 0.54f, 0.50f));  // a screen
			break;
		case EQRCampThing::Table:
			Make.Put(Table, FVector(0, 0, 38), Y, Z, FVector(206, 82, 76));
			for (const double S : { -1.0, 1.0 })
			{
				Make.Put(Plank, FVector(S * 72, 0, 44), Y, Z, FVector(196, 26, 5));
				for (const double E : { -1.0, 1.0 }) Make.Put(Log, FVector(S * 72, E * 78, 21), Z, X, FVector(42, 14, 14));
			}
			break;
		case EQRCampThing::Memorial:
			Make.Put(Stone, FVector(0, 0, 78), Z, X, FVector(156, 62, 22));
			Make.Slab(FVector(-13, 0, 92), Z, X, FVector(76, 44, 2), FLinearColor(0.10f, 0.09f, 0.08f));     // the names
			for (const double S : { -1.0, 1.0 }) Make.Put(Log, FVector(0, S * 30, 9), X, Z, FVector(66, 18, 18));
			break;
		default: break;
		}
	}
	static const UQRItemDefinition* Kind(const UQRItemInstance* Item) { return Item && Item->IsValid() ? Item->Definition.Get() : nullptr; }
	static UQRItemInstance* HeldBy(const AQRCharacter* By) { return By && By->Inventory ? By->Inventory->HandSlot.Get() : nullptr; }
	static bool IsVessel(const UQRItemInstance* Item) { return Kind(Item) && Kind(Item)->LiquidCapacityML > 0; }
}


AQRCampPiece::AQRCampPiece()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(false);
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Ground")));
}


void AQRCampPiece::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRCampPiece, PieceId);
	DOREPLIFETIME(AQRCampPiece, CleanShown);
	DOREPLIFETIME(AQRCampPiece, RawShown);
	DOREPLIFETIME(AQRCampPiece, Sign);
}


const TMap<FName, FQRBuildPieceRow>& AQRCampPiece::Plans()
{
	// Mirrored by CAMP_PIECES in Tools/EditorScripts/qr_seed_data_tables.py
	// (Tools/Tests/test_progression.py compares the two). Costs are ours.
	static const TMap<FName, FQRBuildPieceRow> Made = []()
	{
		using namespace QRCampKit;
		TMap<FName, FQRBuildPieceRow> Out;
		Out.Add(TEXT("BLD_WATER_CASK"), Row(TEXT("Water Cask"), Cask, TEXT("RS_CAMP_T0"),
			{{TEXT("MAT_GLASSBARK_PLANK"), 8}, {TEXT("MAT_BINDING_ROPE"), 2}}));
		Out.Add(TEXT("BLD_RAIN_CATCHER"), Row(TEXT("Rain Catcher"), Cask, TEXT("RS_CAMP_T0"),
			{{TEXT("MAT_BRANCH"), 4}, {TEXT("MAT_FIBER_BUNDLE"), 6}, {TEXT("MAT_GLASSBARK_PLANK"), 2}, {TEXT("MAT_BINDING_ROPE"), 1}}));
		Out.Add(TEXT("BLD_LATRINE"), Row(TEXT("Latrine"), Board, TEXT("RS_CAMP_T0"),
			{{TEXT("MAT_GLASSBARK_PLANK"), 6}, {TEXT("MAT_BRANCH"), 4}, {TEXT("MAT_BINDING_ROPE"), 1}}));
		Out.Add(TEXT("BLD_SICKBED"), Row(TEXT("Sickbed"), Cot, TEXT("RS_CAMP_T0"),
			{{TEXT("MAT_GLASSBARK_PLANK"), 4}, {TEXT("MAT_FIBER_BUNDLE"), 4}, {TEXT("MAT_BINDING_ROPE"), 1}}));
		Out.Add(TEXT("BLD_MESS_TABLE"), Row(TEXT("Mess Table"), Table, TEXT("RS_WOODWORK_T0"),
			{{TEXT("MAT_GLASSBARK_PLANK"), 8}, {TEXT("MAT_GLASSBARK_LOG"), 1}}));
		Out.Add(TEXT("BLD_MEMORIAL"), Row(TEXT("Memorial"), Stone, TEXT("RS_CAMP_T0"),
			{{TEXT("MAT_STONE_CHUNK"), 8}, {TEXT("MAT_GLASSBARK_PLANK"), 1}, {TEXT("MAT_BRANCH"), 2}}));
		return Out;
	}();
	return Made;
}


EQRCampThing AQRCampPiece::KindOf(FName Id)
{
	static const TMap<FName, EQRCampThing> Known = {
		{ TEXT("BLD_WATER_CASK"), EQRCampThing::Cask }, { TEXT("BLD_RAIN_CATCHER"), EQRCampThing::Catcher },
		{ TEXT("BLD_LATRINE"), EQRCampThing::Latrine }, { TEXT("BLD_SICKBED"), EQRCampThing::Sickbed },
		{ TEXT("BLD_MESS_TABLE"), EQRCampThing::Table }, { TEXT("BLD_MEMORIAL"), EQRCampThing::Memorial } };
	const EQRCampThing* Found = Known.Find(Id);
	return Found ? *Found : EQRCampThing::None;
}


FString AQRCampPiece::Hint(FName Id)
{
	switch (KindOf(Id))
	{
	case EQRCampThing::Cask:     return FString::Printf(TEXT("Holds %d L   /   Porters fill it from a creek or pool within 200 m, a cook boils it at a fire"), FMath::RoundToInt32(QRWell::CaskLitres));
	case EQRCampThing::Catcher:  return FString::Printf(TEXT("%d L a day of clean dew under open sky   /   Acid rain fills it faster, but that has to be boiled"), FMath::RoundToInt32(QRWell::DewPerHour * 24.0));
	case EQRCampThing::Latrine:  return TEXT("One for eight people keeps the camp fever down   /   Not beside the beds");
	case EQRCampThing::Sickbed:  return TEXT("The sick lie here and stop spreading it   /   They heal faster, best under a roof");
	case EQRCampThing::Table:    return TEXT("Eight seats   /   Hot meals eaten together lift the camp more");
	case EQRCampThing::Memorial: return TEXT("Keeps the names of the dead   /   F holds a service, by day");
	default: return FString();
	}
}


FBox AQRCampPiece::Footprint(FName Id)
{
	const auto Room = [](double X, double Y, double High) { return FBox(FVector(-X, -Y, 8.0), FVector(X, Y, High)); };
	switch (KindOf(Id))
	{
	case EQRCampThing::Cask:     return Room(48, 46, 126);
	case EQRCampThing::Catcher:  return Room(86, 86, 172);
	case EQRCampThing::Latrine:  return Room(64, 66, 208);
	case EQRCampThing::Sickbed:  return Room(106, 50, 164);
	case EQRCampThing::Table:    return Room(88, 106, 80);
	case EQRCampThing::Memorial: return Room(36, 42, 158);
	default: return FBox(FVector::ZeroVector, FVector::ZeroVector);
	}
}


void AQRCampPiece::Preview(AActor& Ghost, FName Id)
{
	QRCampKit::Dress({ Ghost }, KindOf(Id));
}


FText AQRCampPiece::PrettyName() const
{
	const FQRBuildPieceRow* Row = Plans().Find(PieceId);
	return Row ? Row->DisplayName : FText::FromString(TEXT("Camp piece"));
}


void AQRCampPiece::BeginPlay()
{
	Super::BeginPlay();
	ApplyLook();
	if (HasAuthority())
		if (UQRCampLife* Life = UQRCampLife::Get(this)) Life->Enter(this);
}


void AQRCampPiece::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority())
		if (UQRCampLife* Life = UQRCampLife::Get(this)) Life->Leave(this);
	Super::EndPlay(EndPlayReason);
}


void AQRCampPiece::OnRep_PieceId() { ApplyLook(); }


void AQRCampPiece::ApplyLook()
{
	if (bLooked || PieceId.IsNone()) return;
	bLooked = true;
	QRCampKit::Dress({ *this }, GetKind());
	const FBox Room = Footprint(PieceId);
	const auto Solid = [this](const FVector& Middle, const FVector& Size)
	{
		UBoxComponent* Box = NewObject<UBoxComponent>(this);
		Box->SetupAttachment(GetRootComponent());
		Box->SetCollisionProfileName(TEXT("BlockAll"));
		Box->SetCollisionObjectType(ECC_WorldStatic);
		Box->SetGenerateOverlapEvents(false);
		Box->SetBoxExtent(Size * 0.5);
		Box->SetRelativeLocation(Middle);
		Box->RegisterComponent();
	};
	if (GetKind() == EQRCampThing::Sickbed) Solid(FVector(0, 0, 26), FVector(204, 92, 52));   // somebody lies on it
	else Solid(FVector(0, 0, Room.Max.Z * 0.5), FVector(Room.GetSize().X, Room.GetSize().Y, Room.Max.Z));
}


FVector AQRCampPiece::StandAt(const FVector& From) const
{
	const FBox Room = Footprint(PieceId);
	const FVector Local = GetActorTransform().InverseTransformPosition(From);
	// In front of it, or at the nearer long side of a bed or table.
	const EQRCampThing What = GetKind();
	const FVector Out = What == EQRCampThing::Sickbed ? FVector(0.0, (Local.Y < 0.0 ? -1.0 : 1.0) * (Room.Max.Y + 55.0), 0.0)
		: FVector(-(Room.Max.X + 60.0), 0.0, 0.0);
	return GetActorTransform().TransformPosition(Out);
}


FVector AQRCampPiece::LieAt() const { return GetActorTransform().TransformPosition(FVector(0.0, 0.0, 60.0)); }


// ── Water ────────────────────────────────────────────────────────────

double AQRCampPiece::Capacity() const
{
	const EQRCampThing What = GetKind();
	return What == EQRCampThing::Cask ? QRWell::CaskLitres : What == EQRCampThing::Catcher ? QRWell::CatcherLitres : 0.0;
}

double AQRCampPiece::Pour(double Litres, bool bBoiled)
{
	const double Went = FMath::Clamp(Litres, 0.0, GetRoom());
	(bBoiled ? Clean : Raw) += Went;
	NoteWater();
	return Went;
}

double AQRCampPiece::Draw(double Litres, bool bBoiled)
{
	double& Of = bBoiled ? Clean : Raw;
	const double Went = FMath::Clamp(Litres, 0.0, Of);
	Of -= Went;
	NoteWater();
	return Went;
}

double AQRCampPiece::MakeSafe(double Litres)
{
	const double Went = FMath::Clamp(Litres, 0.0, Raw);
	Raw -= Went;
	Clean += Went;
	NoteWater();
	return Went;
}

void AQRCampPiece::NoteWater()
{
	const auto Whole = [](double Litres) { return uint8(FMath::Clamp(FMath::CeilToInt32(Litres - 0.05), 0, 250)); };
	CleanShown = Whole(Clean);
	RawShown = Whole(Raw);
}


FString AQRCampPiece::RemovalWarning() const
{
	if (Clean + Raw >= 1.0) return FString::Printf(TEXT("%d L of water run into the ground"), FMath::RoundToInt32(Clean + Raw));
	return Patient.IsValid() ? FString(TEXT("Somebody lies in it")) : FString();
}

void AQRCampPiece::Capture(FQRCampPieceSaveData& Out) const
{
	Out.Clean = float(Clean);
	Out.Raw = float(Raw);
}

void AQRCampPiece::Restore(const FQRCampPieceSaveData& In)
{
	Clean = FMath::Clamp(double(In.Clean), 0.0, Capacity());
	Raw = FMath::Clamp(double(In.Raw), 0.0, Capacity() - Clean);
	NoteWater();
}


// ── F ────────────────────────────────────────────────────────────────

bool AQRCampPiece::CanInteract_Implementation(AQRCharacter* By) const
{
	return By && (HoldsWater() || GetKind() == EQRCampThing::Memorial);
}


FText AQRCampPiece::GetInteractPrompt_Implementation(AQRCharacter* By) const
{
	const FString Name = PrettyName().ToString();
	if (HoldsWater())
	{
		FString State = FString::Printf(TEXT("%s %d of %d L"), *Name, CleanShown + RawShown, FMath::RoundToInt32(Capacity()));
		if (RawShown > 0) State += FString::Printf(TEXT(", %d not boiled"), RawShown);
		const UQRItemInstance* Held = QRCampKit::HeldBy(By);
		const UQRItemDefinition* Def = QRCampKit::Kind(Held);
		const TCHAR* Verb = CleanShown > 0 ? TEXT("Drink") : TEXT("Drink raw water");
		if (Def && Def->ItemId == QRCampKit::PelletId && RawShown > 0) Verb = TEXT("Put filter pellets in");
		else if (By && By->bIsCrouched && Def && Def->LiquidCapacityML > 0 && Held->LiquidML > 0) Verb = TEXT("Pour your water in");
		else if (CleanShown + RawShown <= 0) return FText::FromString(State);
		else if (Def && Def->LiquidCapacityML > 0 && Held->LiquidML < Def->LiquidCapacityML)
			Verb = CleanShown > 0 ? TEXT("Fill your vessel") : TEXT("Fill your vessel with raw water");
		return FText::FromString(FString::Printf(TEXT("%s  (%s)"), Verb, *State));
	}
	if (GetKind() == EQRCampThing::Memorial)
		return FText::FromString(Sign.IsEmpty() ? TEXT("Stand at the memorial  (no names yet)") : TEXT("Hold a service  (") + Sign + TEXT(")"));
	return FText::FromString(Sign.IsEmpty() ? Name : Name + TEXT(": ") + Sign);
}


void AQRCampPiece::Interact_Implementation(AQRCharacter* By)
{
	if (!HasAuthority() || !By || !By->Inventory || !CanInteract_Implementation(By)) return;
	if (FVector::DistSquared(By->GetActorLocation(), GetActorLocation()) > FMath::Square(600.0)) return;
	if (HoldsWater()) { UseWater(*By); return; }
	if (UQRCampLife* Life = UQRCampLife::Get(this)) Life->HoldService(*By);
}


void AQRCampPiece::UseWater(AQRCharacter& By)
{
	const auto Say = [&By](const FString& Line, EQRNote Note) { By.NotifyHUD(FText::FromString(Line), Note); };
	UQRItemInstance* Held = QRCampKit::HeldBy(&By);
	const UQRItemDefinition* Def = QRCampKit::Kind(Held);
	if (Def && Def->ItemId == QRCampKit::PelletId && Raw > 0.0)
	{
		if (!By.Inventory->ConsumeInstance(Held, 1)) return;
		Say(FString::Printf(TEXT("%.0f L are safe to drink now."), MakeSafe(QRWell::PouchLitres)), EQRNote::Good);
		return;
	}
	const bool bVessel = QRCampKit::IsVessel(Held);
	if (bVessel && By.bIsCrouched && Held->LiquidML > 0)
	{
		const double Went = Pour(Held->LiquidML * 0.001, Held->bLiquidSafe);
		if (Went < 0.001) { Say(TEXT("It is full."), EQRNote::Refused); return; }
		Held->LiquidML = FMath::Max(0, Held->LiquidML - FMath::CeilToInt32(Went * 1000.0));
		if (Held->LiquidML <= 0) Held->bLiquidSafe = false;
		By.Inventory->OnInventoryChanged.Broadcast();
		Say(FString::Printf(TEXT("Poured in %.1f L."), Went), EQRNote::Good);
		return;
	}
	if (Clean + Raw < 0.05) { Say(TEXT("There is no water in it."), EQRNote::Refused); return; }
	const bool bSafe = Clean >= 0.05;
	if (bVessel && Held->LiquidML < Def->LiquidCapacityML)
	{
		const double Went = Draw((Def->LiquidCapacityML - Held->LiquidML) * 0.001, bSafe);
		// Topping up safe water with unsafe water spoils the lot.
		Held->bLiquidSafe = Held->LiquidML <= 0 ? bSafe : Held->bLiquidSafe && bSafe;
		Held->LiquidML = FMath::Min(Def->LiquidCapacityML, Held->LiquidML + FMath::FloorToInt32(Went * 1000.0 + 0.5));
		By.Inventory->OnInventoryChanged.Broadcast();
		Say(Held->bLiquidSafe ? FString::Printf(TEXT("%d mL of clean water."), Held->LiquidML)
			: FString::Printf(TEXT("%d mL of raw water: boil it or use pellets."), Held->LiquidML), EQRNote::Good);
		return;
	}
	if (!By.Survival) return;
	if (By.Survival->Thirst >= By.Survival->MaxThirst - 1.0f) { Say(TEXT("You're not thirsty."), EQRNote::Plain); return; }
	By.Survival->DrinkWater(float(Draw(QRWell::SipLitres, bSafe) * 1000.0), bSafe);
	Say(bSafe ? TEXT("You drink.") : TEXT("You drink. It was not boiled."), EQRNote::Good);
}
