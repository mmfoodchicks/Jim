#include "QRMapDirector.h"
#include "QRMapComponent.h"
#include "QRMapPaint.h"
#include "QRMapText.h"
#include "QRMapWords.h"
#include "QRCartographyBoard.h"
#include "QRCaveEntrance.h"
#include "QRCharacter.h"
#include "QRColonyActorIndex.h"
#include "QRCrashSiteActor.h"
#include "QRFactionCamp.h"
#include "QRFaunaStreamer.h"
#include "Wildlife/QRHerdRules.h"
#include "QRGameMode.h"
#include "QRMinorPOIActor.h"
#include "QRNPCActor.h"
#include "QRNPCBrainComponent.h"
#include "QRNPCColonist.h"
#include "QRNPCMovement.h"
#include "QRRaidPartyAI.h"
#include "QRRemnantSite.h"
#include "QRResearchComponent.h"
#include "QRSky.h"
#include "QRSurvivalComponent.h"
#include "QRVanguardColony.h"
#include "QRWaterSource.h"
#include "QRWeatherComponent.h"
#include "QRWorkRules.h"
#include "QRWorldGenSubsystem.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

namespace QRMapWorld
{
	constexpr float BeatSeconds = 0.5f;
	constexpr double HomeSightM = 60.0;      // this near and the camp's place is on your sheet
	constexpr double HomeMovedM = 40.0;      // the camp has to move this far for its mark to follow
	constexpr double EdgeOfCampM = 40.0;     // a scout is out of sight from here
	constexpr double BackAtM = 30.0;         // and steps back into sight here
	constexpr double RestHours = 12.0;
	constexpr double HurtHours = 8.0;        // limping home takes longer
	constexpr double RumourReachM = 5000.0;

	// Marks with a fixed number. MarkId only gives odd ones, pins get even ones.
	constexpr int32 HomeId = 2, CradleId = 4;

	using QRMapText::Narrow;
	using QRMapText::Words;
	static uint32 HashOf(const FString& S)
	{
		uint32 H = 2166136261u;
		for (const char C : Narrow(S)) H = (H^uint8(C))*16777619u;
		return H;
	}

	static QRMap::EMark KindOf(const FQRMapMark& M)
	{
		return M.Kind<uint8(QRMap::EMark::Count) ? QRMap::EMark(M.Kind) : QRMap::EMark::Landmark;
	}
	static bool IsRumour(const FQRMapMark& M) { return (M.Flags&QRMap::Rumour)!=0; }
	static double GapM(const FQRMapMark& M, double X, double Y)
	{
		return FMath::Sqrt(FMath::Square(double(M.X)-X)+FMath::Square(double(M.Y)-Y));
	}

	// Is this found place on the sheet, under its own number or as the same
	// thing found from the other side? A ring somebody talked about doesn't count.
	static bool Has(const UQRMapDirector::FSheet& Sheet, const FQRMapMark& Mark)
	{
		return Sheet.Marks.ContainsByPredicate([&Mark](const FQRMapMark& M)
		{
			return !IsRumour(M) && (M.Id==Mark.Id || (M.Kind==Mark.Kind && !QRMap::IsPin(KindOf(M)) &&
				GapM(M,Mark.X,Mark.Y)<QRMap::SameSpotM));
		});
	}

	static QRMap::FSeen Seen(const FQRMapMark& M, double HomeX, double HomeY)
	{
		QRMap::FSeen Out;
		Out.Kind = KindOf(M);
		Out.Name = Narrow(M.Label);
		const double E = QRMap::EastOf(M.X)-QRMap::EastOf(HomeX), N = QRMap::NorthOf(M.Y)-QRMap::NorthOf(HomeY);
		Out.Metres = FMath::Sqrt(E*E+N*N);
		Out.Bearing = QRMap::BearingDeg(E,N);
		return Out;
	}

	// What a card tells, nearest first; water last, there is a lot of it.
	static void Tell(QRMap::FReport& Report, TArray<FQRMapMark> Marks, double HomeX, double HomeY)
	{
		Marks.Sort([HomeX,HomeY](const FQRMapMark& A, const FQRMapMark& B)
		{
			const bool bWetA = KindOf(A)==QRMap::EMark::Water, bWetB = KindOf(B)==QRMap::EMark::Water;
			return bWetA!=bWetB ? bWetB : GapM(A,HomeX,HomeY)<GapM(B,HomeX,HomeY);
		});
		for (const FQRMapMark& M : Marks) Report.Seen.push_back(Seen(M,HomeX,HomeY));
	}

	// The two kinds of ground there was most of.
	struct FGroundTally
	{
		int Count[QRMap::CountryCount] = {};
		void Add(int Country) { if (Country>0 && Country<QRMap::CountryCount) ++Count[Country]; }
		void Into(QRMap::FReport& Out) const
		{
			int First = 0, Second = 0, All = 0;
			for (int I=1; I<QRMap::CountryCount; ++I)
			{
				All += Count[I];
				if (!First || Count[I]>Count[First]) { Second = First; First = I; }
				else if (!Second || Count[I]>Count[Second]) Second = I;
			}
			if (First && Count[First]) Out.Country = QRMap::Countries[First].Name;
			if (Second && Count[Second]*5>=All) Out.Then = QRMap::Countries[Second].Name;
		}
	};

	static bool RaidersAbout(UWorld* World)
	{
		for (TActorIterator<AQRNPCActor> It(World); It; ++It)
			// The guards of a foreign post stay where they are.
			if (const auto* Raider = It->FindComponentByClass<UQRRaidPartyAI>();
				Raider && Raider->IsRaiding() && !(It->Survival && It->Survival->bIsDead)) return true;
		return false;
	}

	static FString NameOf(const AQRCharacter* Player)
	{
		const FString Given = Player ? Player->PlayerIdentity.DisplayName.TrimStartAndEnd() : FString();
		return Given.IsEmpty() ? FString(TEXT("Own walk")) : Given;
	}
}

UQRMapDirector* UQRMapDirector::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext,EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UQRMapDirector>() : nullptr;
}

bool UQRMapDirector::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType==EWorldType::Game || WorldType==EWorldType::PIE;
}

void UQRMapDirector::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.GetNetMode()==NM_Client) return;
	InWorld.GetTimerManager().SetTimer(BeatTimer,this,&UQRMapDirector::Beat,QRMapWorld::BeatSeconds,true);
}

AQRGameMode* UQRMapDirector::Game() const
{
	return GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
}

// ── Reading the world ───────────────────────────────────────────────────

double UQRMapDirector::PlayableRadiusM(const UObject* WorldContext)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext,EGetWorldErrorMode::ReturnNull) : nullptr;
	const UQRWorldGenSubsystem* Grid = World ? World->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
	if (!Grid || !Grid->bGenerated) return 0.0;
	const double Half = Grid->WorldMapSizeKm*500.0;
	return Half-FMath::Min(double(Grid->HazardBeltMeters),Half*0.15);   // as UQRWorldGenSubsystem::GenerateCellRows lays the belt
}

int UQRMapDirector::CountryAt(const UObject* WorldContext, double Xm, double Ym)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext,EGetWorldErrorMode::ReturnNull) : nullptr;
	const UQRWorldGenSubsystem* Grid = World ? World->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
	if (!Grid || !Grid->bGenerated) return 0;
	return CountryOf(Grid->GetBiomeAt(FVector(Xm*100.0,Ym*100.0,0.0)));
}

FString UQRMapDirector::CountryNameAt(const UObject* WorldContext, const FVector& Where)
{
	const int Which = CountryAt(WorldContext,Where.X/100.0,Where.Y/100.0);
	return Which>0 ? FString(QRMap::Countries[Which].Name) : FString();
}

int UQRMapDirector::CountryOf(FName Biome)
{
	static const TMap<FName,int> Index = []
	{
		TMap<FName,int> Out;
		for (int I=1; I<QRMap::CountryCount; ++I) Out.Add(FName(ANSI_TO_TCHAR(QRMap::Countries[I].Id)),I);
		return Out;
	}();
	const int* Found = Index.Find(Biome);
	return Found ? *Found : 0;
}

void UQRMapDirector::CollectPlaces(TArray<FPlace>& Out) const
{
	using QRMap::EMark;
	Out.Reset();
	UWorld* World = GetWorld();
	if (!World) return;
	auto Add = [&Out](EMark Kind, const FVector& At, const FString& Name, double SightM = QRMap::PlaceSightM)
	{
		FPlace& P = Out.AddDefaulted_GetRef();
		P.Kind = Kind; P.X = At.X/100.0; P.Y = At.Y/100.0; P.Name = Name; P.SightM = SightM;
	};
	for (TActorIterator<AQRCrashSiteActor> It(World); It; ++It) Add(EMark::Wreck,It->GetActorLocation(),It->DisplayName.ToString());
	for (TActorIterator<AQRMinorPOIActor> It(World); It; ++It)
		Add(EMark::Landmark,It->GetActorLocation(),(It->DisplayName.IsEmpty() ?
			AQRMinorPOIActor::ArchetypeDisplayName(It->ArchetypeId) : It->DisplayName).ToString());
	for (TActorIterator<AQRRemnantSite> It(World); It; ++It) Add(EMark::Remnant,It->GetActorLocation(),It->GetSiteName());
	for (TActorIterator<AQRFactionCamp> It(World); It; ++It) Add(EMark::Camp,It->GetActorLocation(),It->Title(),QRMap::CampSightM);
	for (TActorIterator<AQRVanguardColony> It(World); It; ++It) Add(EMark::Camp,It->GetActorLocation(),It->ColonyName.ToString(),QRMap::CampSightM);
	for (TActorIterator<AQRCaveEntrance> It(World); It; ++It) Add(EMark::Cave,It->GetActorLocation(),It->DisplayName.ToString());
	for (TActorIterator<AQRWaterSource> It(World); It; ++It)
		Add(EMark::Water,It->GetActorLocation(),It->IsA<AQRWaterSource_Brine>() ? FString(TEXT("Salt water")) :
			It->IsA<AQRWaterSource_Runoff>() ? FString(TEXT("Runoff")) : FString(),40.0);
}

bool UQRMapDirector::HomeSpot(FPlace& Out) const
{
	const AQRGameMode* Mode = Game();
	FVector At;
	if (!Mode || !Mode->GetColonyAnchor(At)) return false;
	Out.Kind = QRMap::EMark::Home;
	Out.X = At.X/100.0;
	Out.Y = At.Y/100.0;
	Out.SightM = QRMapWorld::HomeSightM;
	Out.Name.Reset();
	return true;
}

// ── Sheets ──────────────────────────────────────────────────────────────

FString UQRMapDirector::KeyOf(const AQRCharacter* Player) const
{
	const APlayerController* PC = Player ? Cast<APlayerController>(Player->GetController()) : nullptr;
	if (!PC || PC->IsLocalController()) return FString();   // the host's own
	const AQRGameMode* Mode = Game();
	const FString Key = Mode ? Mode->GuestKeyFor(PC) : FString();
	// Nobody can tell this guest from the next one: a sheet for the visit, not saved.
	return Key.IsEmpty() ? TEXT("?")+PC->GetName() : Key;
}

UQRMapDirector::FSheet& UQRMapDirector::SheetOf(const AQRCharacter* Player)
{
	return People.FindOrAdd(KeyOf(Player));
}

void UQRMapDirector::Survey(const FVector& Middle, double RadiusM)
{
	const AQRGameMode* Mode = Game();
	if (!Mode) return;
	const FVector At = Middle/100.0;
	TArray<FPlace> All;
	CollectPlaces(All);
	const AActor* Capital = Mode->VanguardConcordat;
	All.RemoveAll([&](const FPlace& P)
	{
		// The capital has a trail of its own (QRObscuraRules.h).
		return P.Kind==QRMap::EMark::Water || FVector2D::DistSquared(FVector2D(P.X,P.Y),FVector2D(At))>RadiusM*RadiusM ||
			(Capital && FVector2D::Distance(FVector2D(P.X,P.Y)*100.0,FVector2D(Capital->GetActorLocation()))<15000.0);
	});
	const auto Learn = [&](FSheet& Sheet, std::vector<QRMap::FBlockKey>* Changed)
	{
		Sheet.Ground.Reveal(At.X,At.Y,RadiusM,true,Changed);
		for (const FPlace& P : All) AddMark(Sheet,MarkFor(P,Mode->DayNumber));
	};
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		AQRCharacter* Player = PC ? Cast<AQRCharacter>(PC->GetPawn()) : nullptr;
		UQRMapComponent* Link = Player ? LinkOf(Player) : nullptr;
		if (!Link) continue;
		std::vector<QRMap::FBlockKey> Changed;
		FSheet& Sheet = SheetOf(Player);
		Learn(Sheet,&Changed);
		Link->Owe(Changed);
		Link->SetMarks(Sheet.Marks);
		Player->NotifyHUD(FText::Format(NSLOCTEXT("QR","MapSurvey","The relay had a survey stored. The land {0} km around it is on your map now."),
			FText::AsNumber(FMath::RoundToInt32(RadiusM/1000.0))),EQRNote::Good);
	}
	// And those who are not here just now.
	for (auto& Pair : People) Learn(Pair.Value,nullptr);
	Learn(Board,nullptr);
	ShareBoard(nullptr);
}

UQRMapComponent* UQRMapDirector::LinkOf(AQRCharacter* Player)
{
	if (!Player) return nullptr;
	if (UQRMapComponent* Link = UQRMapComponent::For(Player)) return Link;
	UQRMapComponent* Link = NewObject<UQRMapComponent>(Player,TEXT("MapLink"));
	Link->RegisterComponent();
	Link->SetMarks(SheetOf(Player).Marks);
	Link->OweAll();
	return Link;
}

FQRMapMark UQRMapDirector::MarkFor(const FPlace& Place, int32 Day)
{
	FQRMapMark M;
	M.Id = Place.Kind==QRMap::EMark::Home ? QRMapWorld::HomeId : Place.Kind==QRMap::EMark::Cradle ? QRMapWorld::CradleId
		: QRMap::MarkId(Place.Kind,Place.X,Place.Y);
	M.Kind = uint8(Place.Kind);
	M.X = float(Place.X);
	M.Y = float(Place.Y);
	M.Day = Day;
	M.Label = Place.Name;
	return M;
}

FString UQRMapDirector::TitleOf(const FQRMapMark& Mark)
{
	return QRMapWorld::Words(QRMap::TitleOf(QRMapWorld::KindOf(Mark),QRMapWorld::Narrow(Mark.Label)));
}

bool UQRMapDirector::AddMark(FSheet& Sheet, const FQRMapMark& Mark)
{
	using namespace QRMapWorld;
	if (Mark.Id==0 || Mark.Kind>=uint8(QRMap::EMark::Count)) return false;
	const bool bRumour = IsRumour(Mark);
	if (Sheet.Removed.Contains(bRumour ? -Mark.Id : Mark.Id)) return false;
	if (bRumour)
	{
		// Already ringed, or already found.
		if (Has(Sheet,Mark) || Sheet.Marks.ContainsByPredicate([&Mark](const FQRMapMark& M) { return M.Id==Mark.Id; })) return false;
	}
	else
	{
		// The real thing takes the ring's place.
		Sheet.Marks.RemoveAll([&Mark](const FQRMapMark& M) { return IsRumour(M) && M.Id==Mark.Id; });
		if (FQRMapMark* Old = Sheet.Marks.FindByPredicate([&Mark](const FQRMapMark& M) { return M.Id==Mark.Id; }))
		{
			// The camp moved, or somebody has learned the name since.
			const bool bMoved = GapM(*Old,Mark.X,Mark.Y)>HomeMovedM && Mark.Day>=Old->Day;
			const bool bNamed = !Mark.Label.IsEmpty() && Old->Label!=Mark.Label && Mark.Day>=Old->Day;
			if (bMoved) { Old->X = Mark.X; Old->Y = Mark.Y; Old->Day = Mark.Day; }
			if (bNamed) Old->Label = Mark.Label;
			return bMoved || bNamed;
		}
		if (Has(Sheet,Mark)) return false;
	}
	if (QRMap::IsPin(KindOf(Mark)))
	{
		int32 Pins = 0;
		for (const FQRMapMark& M : Sheet.Marks) Pins += QRMap::IsPin(KindOf(M)) && !(M.Flags&QRMap::FromScout);
		if (Pins>=QRMap::MaxPins) return false;
	}
	if (Sheet.Marks.Num()>=QRMap::MaxMarks)
	{
		// A full sheet lets go of its oldest water first.
		const int32 Wet = Sheet.Marks.IndexOfByPredicate([](const FQRMapMark& M) { return KindOf(M)==QRMap::EMark::Water; });
		if (Wet==INDEX_NONE) return false;
		Sheet.Marks.RemoveAt(Wet);
	}
	Sheet.Marks.Add(Mark);
	return true;
}

int32 UQRMapDirector::CountPins(int32 Kind) const
{
	TSet<int32> Seen;
	const auto Look = [&Seen,Kind](const FSheet& Sheet)
	{
		for (const FQRMapMark& M : Sheet.Marks)
			if (QRMap::IsPin(QRMap::EMark(M.Kind)) && (Kind==int32(QRMap::EMark::Count) || M.Kind==Kind)) Seen.Add(M.Id);
	};
	Look(Board);
	for (const TPair<FString, FSheet>& Each : People) Look(Each.Value);
	return Seen.Num();
}

FString UQRMapDirector::PlacePin(AQRCharacter* Player, uint8 Kind, float Xm, float Ym)
{
	using namespace QRMapWorld;
	UQRMapComponent* Link = LinkOf(Player);
	const UQRWorldGenSubsystem* Grid = GetWorld()->GetSubsystem<UQRWorldGenSubsystem>();
	if (!Link || !Grid || Kind>=uint8(QRMap::EMark::Count) || !QRMap::IsPin(QRMap::EMark(Kind))) return TEXT("That can't be marked.");
	const float Half = Grid->WorldMapSizeKm*500.0f;
	if (!FMath::IsFinite(Xm) || !FMath::IsFinite(Ym) || FMath::Abs(Xm)>Half || FMath::Abs(Ym)>Half) return TEXT("That's off the sheet.");
	FSheet& Sheet = SheetOf(Player);
	for (const FQRMapMark& M : Sheet.Marks)
		if (M.Kind==Kind && GapM(M,Xm,Ym)<QRMap::SameSpotM) return TEXT("It's marked there already.");
	const AQRGameMode* Mode = Game();
	FQRMapMark Pin;
	// A new number each time: rubbing one out must not forbid the next.
	Pin.Id = int32(QRMap::Hash(uint32(FMath::RoundToInt(Xm)),uint32(FMath::RoundToInt(Ym)),
		uint32(GetWorld()->GetTimeSeconds()*100.0)+Kind)&0x7ffffffeu)|8;
	Pin.Kind = Kind;
	Pin.X = Xm;
	Pin.Y = Ym;
	Pin.Day = Mode ? Mode->DayNumber : 0;
	if (!AddMark(Sheet,Pin)) return TEXT("The sheet is full of pins. Rub one out first.");
	Link->SetMarks(Sheet.Marks);
	if (Link->AtBoard() && AddMark(Board,Pin)) ShareBoard(Player);
	return FString();
}

void UQRMapDirector::Forget(FSheet& From, const TArray<int32>& Gone)
{
	for (const int32 Id : Gone)
	{
		if (From.Removed.Contains(Id)) continue;
		From.Marks.RemoveAll([Id](const FQRMapMark& M) { return M.Id==FMath::Abs(Id) && QRMapWorld::IsRumour(M)==(Id<0); });
		From.Removed.Add(Id);
		if (From.Removed.Num()>QRMap::MaxRemoved) From.Removed.RemoveAt(0);
	}
}

void UQRMapDirector::ShareBoard(const AQRCharacter* Except)
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		AQRCharacter* Other = PC ? Cast<AQRCharacter>(PC->GetPawn()) : nullptr;
		UQRMapComponent* Link = UQRMapComponent::For(Other);
		if (!Link || Other==Except || !Link->AtBoard()) continue;
		FSheet& Theirs = SheetOf(Other);
		std::vector<QRMap::FBlockKey> Changed;
		Theirs.Ground.Join(Board.Ground,&Changed);
		Link->Owe(Changed);
		Forget(Theirs,Board.Removed);
		for (const FQRMapMark& M : Board.Marks) AddMark(Theirs,M);
		Link->SetMarks(Theirs.Marks);
	}
}

FString UQRMapDirector::RubOut(AQRCharacter* Player, int32 Id)
{
	using namespace QRMapWorld;
	UQRMapComponent* Link = LinkOf(Player);
	if (!Link) return FString();
	auto Rub = [Id](FSheet& Sheet)
	{
		const int32 At = Sheet.Marks.IndexOfByPredicate([Id](const FQRMapMark& M) { return M.Id==Id; });
		if (At==INDEX_NONE) return false;
		const bool bRing = IsRumour(Sheet.Marks[At]);
		if (!bRing && (!QRMap::IsPin(KindOf(Sheet.Marks[At])) || (Sheet.Marks[At].Flags&QRMap::FromScout))) return false;
		Sheet.Marks.RemoveAt(At);
		// Remembered, so the other sheets forget it at the board as well. A
		// ring keeps a number of its own: the place itself may still be found.
		Sheet.Removed.AddUnique(bRing ? -Id : Id);
		if (Sheet.Removed.Num()>QRMap::MaxRemoved) Sheet.Removed.RemoveAt(0);
		return true;
	};
	FSheet& Sheet = SheetOf(Player);
	if (!Rub(Sheet)) return TEXT("That one stays: somebody saw it.");
	Link->SetMarks(Sheet.Marks);
	if (Link->AtBoard() && Rub(Board)) ShareBoard(Player);
	return FString();
}

FString UQRMapDirector::Rumour(AQRCharacter* Listener, const AQRNPCColonist* Teller)
{
	using namespace QRMapWorld;
	const AQRGameMode* Mode = Game();
	if (!Mode || !Listener || !Teller) return FString();
	FSheet& Sheet = SheetOf(Listener);
	TArray<FPlace> All;
	CollectPlaces(All);
	const FVector At = Teller->GetActorLocation()/100.0;
	const int32 Day = Mode->DayNumber;

	// The nearest places nobody here has written down. Each person heard of
	// a different one of the first four.
	const AActor* Capital = Mode->VanguardConcordat;
	TArray<FQRMapMark> Unknown;
	for (const FPlace& P : All)
	{
		if (P.Kind==QRMap::EMark::Water) continue;
		// The capital has a trail of its own (QRObscuraRules.h): nobody simply points at it.
		if (Capital && FVector2D::Distance(FVector2D(P.X,P.Y)*100.0,FVector2D(Capital->GetActorLocation()))<15000.0) continue;
		const FQRMapMark M = MarkFor(P,Day);
		if (GapM(M,At.X,At.Y)>RumourReachM || Has(Sheet,M) || Has(Board,M)) continue;
		if (Sheet.Marks.ContainsByPredicate([&M](const FQRMapMark& Known) { return Known.Id==M.Id; })) continue;   // told already
		if (Sheet.Removed.Contains(-M.Id)) continue;
		Unknown.Add(M);
	}
	if (Unknown.IsEmpty()) return FString();
	Unknown.Sort([&At](const FQRMapMark& A, const FQRMapMark& B) { return GapM(A,At.X,At.Y)<GapM(B,At.X,At.Y); });
	const uint32 Voice = HashOf(Teller->DisplayName.ToString());
	const FQRMapMark& Exact = Unknown[(Voice+uint32(Day))%uint32(FMath::Min(4,Unknown.Num()))];
	QRMap::FSeen Told = Seen(Exact,At.X,At.Y);
	if (Told.Kind==QRMap::EMark::Camp) Told.Name.clear();   // they saw smoke, not whose

	const AGameStateBase* State = GetWorld()->GetGameState();
	const UQRResearchComponent* Research = State ? State->FindComponentByClass<UQRResearchComponent>() : nullptr;
	const bool bCanDraw = Research && Research->IsTechUnlocked(AQRCartographyBoard::TechId());
	if (bCanDraw)
	{
		FQRMapMark Ring = Exact;
		Ring.Flags = QRMap::Rumour;
		Ring.Label = Words(Told.Name);
		const uint32 Seed = QRMap::Hash(Voice,uint32(Exact.Id));
		Ring.RadiusM = float(150.0+150.0*QRMap::Unit(Seed));
		const double Turn = QRMap::Unit(QRMap::Mix(Seed+1u))*2.0*PI, Off = 0.6*Ring.RadiusM*QRMap::Unit(QRMap::Mix(Seed+2u));
		Ring.X += float(FMath::Cos(Turn)*Off);
		Ring.Y += float(FMath::Sin(Turn)*Off);
		if (AddMark(Sheet,Ring))
			if (UQRMapComponent* Link = LinkOf(Listener)) Link->SetMarks(Sheet.Marks);
	}
	return Words(QRMap::Tip(Told,bCanDraw));
}

// ── The board ───────────────────────────────────────────────────────────

void UQRMapDirector::AddBoard(AQRCartographyBoard* Table)    { Boards.AddUnique(Table); }
void UQRMapDirector::RemoveBoard(AQRCartographyBoard* Table) { Boards.Remove(Table); }

AQRCartographyBoard* UQRMapDirector::FirstBoard() const
{
	for (const auto& B : Boards) if (AQRCartographyBoard* Table = B.Get()) return Table;
	return nullptr;
}

bool UQRMapDirector::UseBoard(AQRCharacter* Player, AQRCartographyBoard* Table)
{
	using namespace QRMapWorld;
	const AQRGameMode* Mode = Game();
	UQRMapComponent* Link = LinkOf(Player);
	if (!Mode || !Link || !Table || PlayableRadiusM(this)<=0.0) return false;
	FSheet& Mine = SheetOf(Player);
	const FVector Here = Table->GetActorLocation()/100.0;

	// What this walk brings home.
	QRMap::FReport Report;
	Report.bScout = false;
	int32 Fresh = 0;
	double East = 0.0, North = 0.0;
	FGroundTally Tally;
	QRMap::EachNew(Mine.Ground,Board.Ground,[&](double X, double Y)
	{
		++Fresh;
		East += QRMap::EastOf(X)-QRMap::EastOf(Here.X);
		North += QRMap::NorthOf(Y)-QRMap::NorthOf(Here.Y);
		Tally.Add(CountryAt(this,X,Y));
	});
	TArray<FQRMapMark> Found;
	bool bWorthACard = Fresh>=QRMap::ReportSquares;
	for (const FQRMapMark& M : Mine.Marks)
	{
		const QRMap::EMark Kind = KindOf(M);
		if (IsRumour(M) || QRMap::IsPin(Kind) || Kind==QRMap::EMark::Home || Kind==QRMap::EMark::Cradle || Has(Board,M)) continue;
		const bool bOnACard = Reports.ContainsByPredicate([&M](const FQRScoutReport& R)
		{
			return !R.bPinned && R.Seen.ContainsByPredicate([&M](const FQRMapMark& S) { return S.Id==M.Id; });
		});
		if (bOnACard) continue;
		Found.Add(M);
		bWorthACard |= Kind!=QRMap::EMark::Water;
	}

	// Both sheets learn the ground, both ways.
	std::vector<QRMap::FBlockKey> Changed;
	Board.Ground.Join(Mine.Ground);
	Mine.Ground.Join(Board.Ground,&Changed);
	Link->Owe(Changed);

	// What was rubbed out on one goes from the other.
	const TArray<int32> MyGone = Mine.Removed;
	Forget(Board,MyGone);
	Forget(Mine,TArray<int32>(Board.Removed));

	if (bWorthACard)
	{
		Report.NewKm2 = double(Fresh)*QRMap::SquareM*QRMap::SquareM/1.0e6;
		Report.Bearing = QRMap::BearingDeg(East,North);
		Tally.Into(Report);
		Tell(Report,Found,Here.X,Here.Y);
		FileReport(NameOf(Player),Words(QRMap::Say(Report)),MoveTemp(Found));
	}
	else for (const FQRMapMark& M : Found) AddMark(Board,M);   // a pool on the way isn't a story

	// Pins, rings, the camp and the cradle need no card.
	for (const FQRMapMark& M : TArray<FQRMapMark>(Mine.Marks))
	{
		const QRMap::EMark Kind = KindOf(M);
		if (IsRumour(M) || QRMap::IsPin(Kind) || Kind==QRMap::EMark::Home || Kind==QRMap::EMark::Cradle) AddMark(Board,M);
	}
	for (const FQRMapMark& M : TArray<FQRMapMark>(Board.Marks)) AddMark(Mine,M);

	Link->SetMarks(Mine.Marks);
	Link->OpenBoard = Table;
	ShareBoard(Player);   // Mine may have moved from here on
	PublishBoard();
	Link->Pump();
	Link->Client_ShowBoard(Table);
	return true;
}

void UQRMapDirector::FileReport(const FString& Who, const FString& Text, TArray<FQRMapMark>&& Seen)
{
	const AQRGameMode* Mode = Game();
	FQRScoutReport Card;
	Card.Id = ++LastReport;
	Card.Who = Who;
	Card.Day = Mode ? Mode->DayNumber : 0;
	Card.Text = Text;
	Card.Seen = MoveTemp(Seen);
	Reports.Add(MoveTemp(Card));
	while (Reports.Num()>QRMap::MaxReports)
	{
		// Pinned cards have done their work. Else the oldest goes.
		const int32 Done = Reports.IndexOfByPredicate([](const FQRScoutReport& R) { return R.bPinned; });
		Reports.RemoveAt(FMath::Max(0,Done));
	}
}

FString UQRMapDirector::PinReport(AQRCharacter* Player, int32 ReportId)
{
	UQRMapComponent* Link = LinkOf(Player);
	if (!Link || !Link->AtBoard()) return TEXT("Step up to the board first.");
	FQRScoutReport* Card = Reports.FindByPredicate([ReportId](const FQRScoutReport& R) { return R.Id==ReportId; });
	if (!Card || Card->bPinned) return TEXT("That report is on the map already.");
	Card->bPinned = true;
	++ReportsPinned;
	for (const FQRMapMark& M : Card->Seen) AddMark(Board,M);
	ShareBoard(nullptr);
	PublishBoard();
	return FString();
}

void UQRMapDirector::SetScoutsGoOut(AQRCharacter* Player, bool bGo)
{
	const UQRMapComponent* Link = LinkOf(Player);
	if (!Link || !Link->AtBoard()) return;
	bScoutsGoOut = bGo;
	PublishBoard();
}

void UQRMapDirector::PublishBoard()
{
	const AQRGameMode* Mode = Game();
	if (!Mode) return;
	FQRBoardPage Page;
	bool bReady = false;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		UQRMapComponent* Link = UQRMapComponent::For(PC ? Cast<AQRCharacter>(PC->GetPawn()) : nullptr);
		if (!Link || !Link->OpenBoard.IsValid()) continue;
		if (!bReady)
		{
			for (int32 I=Reports.Num()-1; I>=0; --I) Page.Reports.Add(Reports[I]);
			// The screen needs the words, not the marks behind them.
			for (FQRScoutReport& R : Page.Reports) R.Seen.Reset();
			Page.Trips = Trips;
			Page.bScoutsGoOut = bScoutsGoOut;
			Page.Note = WhyNoTrips(*Mode);
			bReady = true;
		}
		Link->SetPage(Page);
	}
}

// ── Scouts ──────────────────────────────────────────────────────────────

AQRNPCColonist* UQRMapDirector::FindScout(const FString& Name) const
{
	for (AQRNPCColonist* C : UQRColonyActorIndex::Colonists(this))
		if (!C->IsColonistDead() && C->DisplayName.ToString()==Name) return C;
	return nullptr;
}

void UQRMapDirector::TellEveryone(const FString& Line, bool bGood) const
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		if (AQRCharacter* Player = PC ? Cast<AQRCharacter>(PC->GetPawn()) : nullptr)
			Player->NotifyHUD(FText::FromString(Line),bGood ? EQRNote::Good : EQRNote::Plain);
	}
}

FString UQRMapDirector::WhyNoTrips(const AQRGameMode& Mode) const
{
	int32 Scouts = 0, Fit = 0, Out = 0;
	for (const AQRNPCColonist* C : UQRColonyActorIndex::Colonists(this))
	{
		if (!C->bRecruited || C->IsColonistDead() || C->ColonistRole!=EQRNPCRole::Scout) continue;
		++Scouts;
		Out += C->IsOnTrip();
		Fit += !C->IsOnTrip() && C->Survival && C->Survival->GetHealthPercent()>=0.6f && C->Survival->ActiveInjuries.IsEmpty();
	}
	if (!Scouts) return TEXT("Nobody has the scout's job. Give it to somebody who likes long walks.");
	if (Out==Scouts) return FString();
	if (!Fit) return Out ? TEXT("The other scouts are hurt or resting.") : TEXT("The scouts are hurt. They go again once they've healed.");
	if (!bScoutsGoOut) return TEXT("Scouts stay in camp until you send one.");
	if (bNothingLeft) return TEXT("Everything within a scout's reach is on the map. Practice takes them further.");
	if (Mode.Weather && Mode.Weather->KeepsPeopleIn()) return TEXT("Nobody sets out in this weather, or with a storm on the way.");
	if (QRMapWorld::RaidersAbout(GetWorld())) return TEXT("Nobody leaves while there are raiders about.");
	return QRMap::CanLeave(Mode.GetDayProgress()) ? FString() : FString(TEXT("Scouts leave in the morning."));
}

void UQRMapDirector::SetOut(AQRNPCColonist& Scout, QRMap::EReach Reach, double Sector, double ReachM)
{
	using namespace QRMapWorld;
	const AQRGameMode* Mode = Game();
	const AQRCartographyBoard* Table = FirstBoard();
	if (!Mode || !Table) return;
	FQRScoutTrip Trip;
	Trip.Who       = Scout.DisplayName.ToString();
	Trip.Reach     = uint8(Reach);
	Trip.Sector    = float(Sector);
	Trip.ReachM    = float(ReachM);
	Trip.HomeX     = float(Table->GetActorLocation().X/100.0);
	Trip.HomeY     = float(Table->GetActorLocation().Y/100.0);
	Trip.LeaveHour = float(Mode->GetTotalGameHours());
	Trip.BackHour  = Trip.LeaveHour+float(QRMap::ReachHours(Reach)+(GetsHurt(Trip,Scout) ? HurtHours : 0.0));
	Trips.Add(Trip);

	const FString Back = Words(QRMap::BackWhen(Trip.LeaveHour,Trip.BackHour));
	const QRMap::FSpot Dir = QRMap::SectorDir(Sector);
	Scout.PackDressing();
	Scout.SetOut(Scout.GetActorLocation()+FVector(Dir.X,Dir.Y,0.0)*EdgeOfCampM*100.0,TEXT("Setting out to scout"));
	TellEveryone(FString::Printf(TEXT("%s is off scouting, %s. Back %s."),*Trip.Who,
		ANSI_TO_TCHAR(QRMap::Compass(Sector*360.0/QRMap::Sectors)),*Back),false);
	PublishBoard();
}

// Settled by the trip itself, so loading an older save doesn't roll again.
bool UQRMapDirector::GetsHurt(const FQRScoutTrip& Trip, const AQRNPCColonist& Scout) const
{
	using namespace QRMapWorld;
	const UQRWorldGenSubsystem* Grid = GetWorld()->GetSubsystem<UQRWorldGenSubsystem>();
	const double Playable = PlayableRadiusM(this);
	bool bStrangers = false;
	for (TActorIterator<AQRFactionCamp> It(GetWorld()); It && !bStrangers; ++It)
	{
		if (It->OnGoodTerms()) continue;
		for (int I=0; I<=16 && !bStrangers; ++I)
		{
			const QRMap::FSpot P = QRMap::TripPoint(Trip.HomeX,Trip.HomeY,Trip.Sector,Trip.ReachM,I/16.0,Playable);
			bStrangers = FVector::DistSquared2D(It->GetActorLocation(),FVector(P.X*100.0,P.Y*100.0,0.0))<FMath::Square(40000.0);
		}
	}
	const uint32 Roll = QRMap::Hash(uint32(Grid ? Grid->WorldSeed : 0),HashOf(Trip.Who),uint32(Trip.LeaveHour*4.f));
	return QRMap::Unit(Roll)<QRMap::HurtChance(QRMap::EReach(FMath::Min<uint8>(Trip.Reach,uint8(QRMap::EReach::Distant))),
		QRWork::Level(Scout.TradeXP()),bStrangers,QRWeather::StormRisk(Trip.StormHours));
}

FString UQRMapDirector::SendScout(AQRCharacter* Player, AQRNPCColonist* Who, int32 PinId)
{
	using namespace QRMapWorld;
	const AQRGameMode* Mode = Game();
	const UQRMapComponent* Link = LinkOf(Player);
	const AQRCartographyBoard* Table = FirstBoard();
	if (!Mode || !Link || !Table || !Link->AtBoard()) return TEXT("Step up to the board first.");
	if (!Who || Who->ColonistRole!=EQRNPCRole::Scout) return TEXT("Only a scout knows the ground well enough.");
	const FString Name = Who->DisplayName.ToString();
	if (Who->IsOnTrip()) return Name+TEXT(" is out already.");
	if (Mode->GetTotalGameHours()<Who->RestedAtHour) return Name+TEXT(" needs a night's rest first.");
	if (!QRMap::CanLeave(Mode->GetDayProgress())) return TEXT("Too late to set out today. Scouts leave in the morning.");
	if (Mode->Weather && Mode->Weather->KeepsPeopleIn()) return TEXT("Not in this weather, or with a storm on the way.");
	if (RaidersAbout(GetWorld())) return TEXT("Not while there are raiders about.");
	if (!Who->CanScout(Mode->GetTotalGameHours())) return Name+TEXT(" isn't fit to go, or is busy with something else.");

	const FVector Home = Table->GetActorLocation()/100.0;
	const QRMap::EReach Longest = QRMap::MaxReach(QRWork::Level(Who->TradeXP()));
	if (PinId!=0)
	{
		const FQRMapMark* Pin = SheetOf(Player).Marks.FindByPredicate([PinId](const FQRMapMark& M) { return M.Id==PinId; });
		if (!Pin) return TEXT("That pin is gone.");
		const double Gap = GapM(*Pin,Home.X,Home.Y);
		if (Gap>QRMap::ReachM(Longest))
			return FString::Printf(TEXT("%s won't go further than %s yet."),*Name,*Words(QRMap::Far(QRMap::ReachM(Longest))));
		SetOut(*Who,QRMap::ReachFor(Gap),QRMap::SectorTo(Home.X,Home.Y,Pin->X,Pin->Y),FMath::Max(300.0,Gap));
		return FString();
	}
	return SendBlankest(*Who,Longest) ? FString() : FString(TEXT("Everything that far out is on the map already."));
}

bool UQRMapDirector::SendBlankest(AQRNPCColonist& Scout, QRMap::EReach Longest)
{
	const AQRCartographyBoard* Table = FirstBoard();
	const AQRGameMode* Mode = Game();
	if (!Table || !Mode) return false;
	const FVector Home = Table->GetActorLocation()/100.0;
	std::uint32_t Busy = 0;
	for (const FQRScoutTrip& T : Trips) Busy |= 1u<<(((FMath::RoundToInt(T.Sector)%QRMap::Sectors)+QRMap::Sectors)%QRMap::Sectors);
	for (int R=0; R<=int(Longest); ++R)
	{
		const QRMap::EReach Reach = QRMap::EReach(R);
		const int Way = QRMap::PickSector(Board.Ground,Home.X,Home.Y,QRMap::ReachM(Reach),PlayableRadiusM(this),Busy,
			QRMap::Hash(uint32(Mode->DayNumber),QRMapWorld::HashOf(Scout.DisplayName.ToString())));
		if (Way<0) continue;
		SetOut(Scout,Reach,Way,QRMap::ReachM(Reach));
		return true;
	}
	return false;
}

void UQRMapDirector::TickScouts(AQRGameMode& Mode)
{
	const double Now = Mode.GetTotalGameHours();
	bool bChanged = false;
	const bool bAnyLeaving = Trips.ContainsByPredicate([this](const FQRScoutTrip& T)
	{
		const AQRNPCColonist* C = FindScout(T.Who);
		return C && !C->bAway;
	});
	const bool bRaid = bAnyLeaving && QRMapWorld::RaidersAbout(GetWorld());
	// Caught by a storm out there they crawl under some rock until it is over.
	float Strength = 0.f;
	const QRWeather::ESky Sky = QRSky::Now(this,Strength);
	const bool bHeld = QRWeather::HoldsUp(Sky,Strength);
	const float Held = bHeld && LastScoutHour>0.0 ? float(FMath::Clamp(Now-LastScoutHour,0.0,3.0)) : 0.f;
	LastScoutHour = Now;
	for (int32 I=Trips.Num()-1; I>=0; --I)
	{
		if (const AQRNPCColonist* Out = Held>0.f ? FindScout(Trips[I].Who) : nullptr; Out && Out->bAway)
		{
			Trips[I].StormHours += Held;
			Trips[I].BackHour += Held;
		}
		const FQRScoutTrip Trip = Trips[I];
		AQRNPCColonist* Scout = FindScout(Trip.Who);
		if (!Scout || !Scout->bRecruited)
		{
			if (Scout && Scout->IsOnTrip()) Scout->SetAway(false);
			Trips.RemoveAt(I);
			bChanged = true;
			continue;
		}
		const UQRNPCBrainComponent* Brain = Scout->Brain;
		if (!Scout->bAway && (bRaid || Scout->ColonistRole!=EQRNPCRole::Scout || (Brain && (Brain->IsFollowing() || Brain->IsHolding()))))
		{
			// Not out of camp yet, and needed here: raiders, another job, or
			// somebody asked them along.
			Scout->SetAway(false);
			Trips.RemoveAt(I);
			bChanged = true;
			continue;
		}
		if (!Scout->bAway && Scout->HasLeftCamp())
		{
			Scout->SetAway(true,TEXT("Out scouting, back ")+QRMapWorld::Words(QRMap::BackWhen(Now,Trip.BackHour)));
		}
		if (Now>=Trip.BackHour)
		{
			Trips.RemoveAt(I);
			ComeHome(Trip,*Scout);
			bChanged = true;
		}
		else if (Scout->bAway && Beats%64==0)
		{
			Scout->WorkReport = bHeld ? FString::Printf(TEXT("Out scouting, held up by the %s"),ANSI_TO_TCHAR(QRWeather::Name(Sky)))
				: TEXT("Out scouting, back ")+QRMapWorld::Words(QRMap::BackWhen(Now,Trip.BackHour));
		}
	}

	if (bScoutsGoOut && FirstBoard() && QRMap::CanLeave(Mode.GetDayProgress()) &&
		!(Mode.Weather && Mode.Weather->KeepsPeopleIn()))
	{
		for (AQRNPCColonist* C : UQRColonyActorIndex::Colonists(this))
		{
			if (!C->CanScout(Now) || QRMapWorld::RaidersAbout(GetWorld())) continue;
			bNothingLeft = !SendBlankest(*C,QRMap::MaxReach(QRWork::Level(C->TradeXP())));
			// Asked again after the rest, not every two seconds.
			if (bNothingLeft) C->RestedAtHour = Now+QRMapWorld::RestHours;
			break;   // one at a time: they don't all walk out of the gate together
		}
	}
	if (bChanged) PublishBoard();
}

namespace QRMapWorld
{
	// A scout sees a herd from much further off than a pond or a path.
	constexpr double HerdSightCm = 30000.0;

	// " A herd of 9 Shardback Grazers feeds 900 m north-east of camp and should
	// stay two days.": the two nearest to camp, or nothing.
	static FString HerdWords(UWorld* World, const std::vector<QRMap::FSpot>& Way, double HomeX, double HomeY)
	{
		AQRFaunaStreamer* Fauna = AQRFaunaStreamer::Find(World);
		if (!Fauna) return FString();
		TArray<FVector> Steps;
		Steps.Reserve(int32(Way.size()));
		for (const QRMap::FSpot& P : Way) Steps.Add(FVector(P.X,P.Y,0.0)*100.0);
		TArray<AQRFaunaStreamer::FHerdNote> Herds;
		Fauna->HerdsAlong(Steps,HerdSightCm,Herds);
		const FVector Home(HomeX*100.0,HomeY*100.0,0.0);
		Herds.Sort([&Home](const AQRFaunaStreamer::FHerdNote& A, const AQRFaunaStreamer::FHerdNote& B)
			{ return FVector::DistSquared2D(A.At,Home)<FVector::DistSquared2D(B.At,Home); });
		const auto Way2 = [](const FVector& Off) { return QRMap::Compass(QRMap::BearingDeg(QRMap::EastOf(Off.X),QRMap::NorthOf(Off.Y))); };
		FString Out;
		for (int32 I=0; I<Herds.Num() && I<2; ++I)
		{
			const AQRFaunaStreamer::FHerdNote& N = Herds[I];
			const FVector Off = N.At-Home;
			const FString Who = N.Heads==1 ? FString::Printf(TEXT("A lone %s"),*N.Name.ToString())
				: FString::Printf(TEXT("A herd of %d %ss"),N.Heads,*N.Name.ToString());
			Out += FString::Printf(TEXT(" %s %s %d m %s of camp"),*Who,N.bWalking ? TEXT("is on the move") : TEXT("feeds"),
				QRMap::SpokenMetres(Off.Size2D()/100.0),ANSI_TO_TCHAR(Way2(Off)));
			Out += N.bWalking ? FString::Printf(TEXT(", heading %s."),ANSI_TO_TCHAR(Way2(N.Next-N.At)))
				: FString::Printf(TEXT(" and should stay %s."),ANSI_TO_TCHAR(QRHerd::Until(N.DaysLeft)));
		}
		return Out;
	}
}

void UQRMapDirector::ComeHome(const FQRScoutTrip& Trip, AQRNPCColonist& Scout)
{
	using namespace QRMapWorld;
	const AQRGameMode* Mode = Game();
	if (!Mode) return;
	const double Playable = PlayableRadiusM(this);
	const int32 Before = Board.Ground.Squares();
	std::vector<QRMap::FSpot> Way;
	QRMap::WalkTrip(Board.Ground,Trip.HomeX,Trip.HomeY,Trip.Sector,Trip.ReachM,Playable,&Way);

	QRMap::FReport Report;
	Report.Bearing = Trip.Sector*360.0/QRMap::Sectors;
	Report.OutM    = Trip.ReachM;
	Report.NewKm2  = double(Board.Ground.Squares()-Before)*QRMap::SquareM*QRMap::SquareM/1.0e6;
	Report.bHurt   = GetsHurt(Trip,Scout);
	Report.bLate   = Trip.StormHours>1.f;
	FGroundTally Tally;
	for (const QRMap::FSpot& P : Way) Tally.Add(CountryAt(this,P.X,P.Y));
	Tally.Into(Report);

	TArray<FPlace> All;
	CollectPlaces(All);
	TArray<FQRMapMark> Found;
	for (const FPlace& P : All)
	{
		if (QRMap::DistanceTo(Way,P.X,P.Y)>(P.Kind==QRMap::EMark::Camp ? QRMap::CampSightM : QRMap::ScoutSightM)) continue;
		FQRMapMark M = MarkFor(P,Mode->DayNumber);
		M.Flags = QRMap::FromScout;
		if (Has(Board,M) || Found.ContainsByPredicate([&M](const FQRMapMark& F) { return F.Kind==M.Kind && GapM(F,M.X,M.Y)<QRMap::SameSpotM; })) continue;
		const bool bOnACard = Reports.ContainsByPredicate([&M](const FQRScoutReport& R)
		{
			return !R.bPinned && R.Seen.ContainsByPredicate([&M](const FQRMapMark& S) { return S.Id==M.Id; });
		});
		if (!bOnACard) Found.Add(M);
	}
	Tell(Report,Found,Trip.HomeX,Trip.HomeY);
	FileReport(Trip.Who,Words(QRMap::Say(Report))+HerdWords(GetWorld(),Way,Trip.HomeX,Trip.HomeY),MoveTemp(Found));

	// Back at the edge of camp, on the side they went out.
	const QRMap::FSpot Dir = QRMap::SectorDir(Trip.Sector);
	const FVector At((Trip.HomeX+Dir.X*BackAtM)*100.0,(Trip.HomeY+Dir.Y*BackAtM)*100.0,Scout.GetActorLocation().Z);
	Scout.SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
	FQRNPCMovement::SnapToGround(&Scout);
	Scout.SetAway(false);
	Scout.RestedAtHour = Mode->GetTotalGameHours()+RestHours;
	for (int I=0; I<=int(Trip.Reach); ++I) Scout.CreditTask(EQRNPCRole::Scout,TEXT("Scouting"));
	if (Report.bHurt && Scout.Survival)
	{
		// Hurt, never dead: at least two fifths of their health gets home, and
		// more with a dressing in the pack (QRWorkMedicine.cpp).
		const float Keep = Scout.Survival->MaxHealth*(Scout.UseDressing() ? 0.7f : 0.45f);
		if (Scout.Survival->Health>Keep) Scout.Survival->ApplyDamage(Scout.Survival->Health-Keep,EQRInjuryType::Fracture);
	}
	// Whoever stands at the board watches the new ground being drawn.
	ShareBoard(nullptr);
	TellEveryone(FString::Printf(TEXT("%s is back from the %s%s. The report is on the map board."),*Trip.Who,
		ANSI_TO_TCHAR(QRMap::Compass(Report.Bearing)),Report.bHurt ? TEXT(", hurt") : TEXT("")),!Report.bHurt);
}

// ── The beat ────────────────────────────────────────────────────────────

void UQRMapDirector::Beat()
{
	using namespace QRMapWorld;
	UWorld* World = GetWorld();
	AQRGameMode* Mode = Game();
	if (!World || !Mode || Mode->IsWorldBuildActive()) return;
	const UQRWorldGenSubsystem* Grid = World->GetSubsystem<UQRWorldGenSubsystem>();
	if (!Grid || !Grid->bGenerated) return;

	++Beats;
	const bool bLook = Beats%4==0;   // places every two seconds, ground every half
	if (bLook)
	{
		CollectPlaces(Places);
		FPlace Fixed;
		if (HomeSpot(Fixed)) Places.Add(Fixed);
		if (!Mode->bCreativeMode && Mode->HasCrashClearing())
		{
			Fixed.Kind = QRMap::EMark::Cradle;
			Fixed.X = Mode->GetRespawnLocation().X/100.0;
			Fixed.Y = Mode->GetRespawnLocation().Y/100.0;
			Fixed.SightM = QRMap::PlaceSightM;
			Places.Add(Fixed);
		}
		Boards.RemoveAll([](const TWeakObjectPtr<AQRCartographyBoard>& B) { return !B.IsValid(); });
	}

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		AQRCharacter* Player = PC ? Cast<AQRCharacter>(PC->GetPawn()) : nullptr;
		UQRMapComponent* Link = Player ? LinkOf(Player) : nullptr;
		if (!Link) continue;
		if (!(Player->Survival && Player->Survival->bIsDead))
		{
			FSheet& Sheet = SheetOf(Player);
			const FVector At = Player->GetActorLocation()/100.0;
			std::vector<QRMap::FBlockKey> Changed;
			Sheet.Ground.Reveal(At.X,At.Y,QRMap::WalkRevealM,false,&Changed);
			Link->Owe(Changed);
			if (bLook)
			{
				bool bNew = false;
				FString Named;
				const bool bFirst = !Sheet.Marks.ContainsByPredicate([](const FQRMapMark& M)
					{ return KindOf(M)!=QRMap::EMark::Home && KindOf(M)!=QRMap::EMark::Cradle && KindOf(M)!=QRMap::EMark::Water; });
				for (const FPlace& P : Places)
				{
					if (FMath::Square(P.X-At.X)+FMath::Square(P.Y-At.Y)>P.SightM*P.SightM) continue;
					const FQRMapMark M = MarkFor(P,Mode->DayNumber);
					const bool bKnown = Has(Sheet,M);
					if (!AddMark(Sheet,M)) continue;
					bNew = true;
					if (bKnown || P.Kind==QRMap::EMark::Water || P.Kind==QRMap::EMark::Home || P.Kind==QRMap::EMark::Cradle) continue;
					Named += (Named.IsEmpty() ? TEXT("") : TEXT(", "))+TitleOf(M);
				}
				if (bNew) Link->SetMarks(Sheet.Marks);
				if (!Named.IsEmpty())
					Player->NotifyHUD(FText::FromString((bFirst ? TEXT("Marked on your map (M): ") : TEXT("Marked on your map: "))+Named),EQRNote::Good);
			}
		}
		Link->Pump();
	}
	if (bLook) TickScouts(*Mode);
}

// ── Saves (v16) ─────────────────────────────────────────────────────────

void UQRMapDirector::Capture(FQRMapSaveData& Out) const
{
	auto Write = [](const FSheet& From, const FString& Owner, FQRMapSheetSave& To)
	{
		std::vector<std::uint8_t> Bytes;
		From.Ground.Pack(From.Ground.Keys(),Bytes);
		To.Owner = Owner;
		To.Ground.Reset(int32(Bytes.size()));
		To.Ground.Append(Bytes.data(),int32(Bytes.size()));
		To.Marks = From.Marks;
		To.Removed = From.Removed;
	};
	Out = FQRMapSaveData();
	Write(Board,FString(),Out.Board);
	for (const auto& Pair : People)
	{
		if (Pair.Key.IsEmpty()) Write(Pair.Value,FString(),Out.Host);
		else if (!Pair.Key.StartsWith(TEXT("?"))) Write(Pair.Value,Pair.Key,Out.Guests.AddDefaulted_GetRef());
	}
	Out.Trips = Trips;
	Out.Reports = Reports;
	Out.LastReport = LastReport;
	Out.ReportsPinned = ReportsPinned;
	Out.bScoutsGoOut = bScoutsGoOut;
}

void UQRMapDirector::Apply(const FQRMapSaveData& In)
{
	auto Read = [](const FQRMapSheetSave& From, FSheet& To)
	{
		To = FSheet();
		if (!To.Ground.Unpack(From.Ground.GetData(),std::size_t(From.Ground.Num())))
			UE_LOG(LogTemp,Warning,TEXT("[QR] A map sheet in this save is cut short; kept what could be read"));
		To.Marks = From.Marks;
		To.Removed = From.Removed;
	};
	People.Reset();
	Read(In.Board,Board);
	Read(In.Host,People.Add(FString()));
	for (const FQRMapSheetSave& Guest : In.Guests)
		if (!Guest.Owner.IsEmpty()) Read(Guest,People.Add(Guest.Owner));
	Trips = In.Trips;
	Reports = In.Reports;
	LastReport = In.LastReport;
	ReportsPinned = In.ReportsPinned;
	bScoutsGoOut = In.bScoutsGoOut;
	bNothingLeft = false;

	// Whoever is out stays out.
	const AQRGameMode* Mode = Game();
	const double Now = Mode ? Mode->GetTotalGameHours() : 0.0;
	for (const FQRScoutTrip& Trip : Trips)
		if (AQRNPCColonist* Scout = FindScout(Trip.Who))
			Scout->SetAway(true,TEXT("Out scouting, back ")+QRMapWorld::Words(QRMap::BackWhen(Now,Trip.BackHour)));

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		AQRCharacter* Player = PC ? Cast<AQRCharacter>(PC->GetPawn()) : nullptr;
		if (UQRMapComponent* Link = UQRMapComponent::For(Player))
		{
			Link->SetMarks(SheetOf(Player).Marks);
			Link->OweAll();
		}
	}
	UE_LOG(LogTemp,Log,TEXT("[QR] Map restored: %.2f km2 on the board, %d marks, %d scouts out"),
		Board.Ground.SquareKm(),Board.Marks.Num(),Trips.Num());
}
