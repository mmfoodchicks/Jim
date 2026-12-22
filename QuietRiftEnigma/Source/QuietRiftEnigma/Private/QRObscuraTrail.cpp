// The trail to the capital, for UQRStoryDirector. What counts, the words and
// the size of the search area are in QRObscuraRules.h.
#include "QRStoryDirector.h"
#include "QRColonyBoardComponent.h"
#include "QRColonyStateComponent.h"
#include "QRGameMode.h"
#include "QRMapNote.h"
#include "QRMissionDirector.h"
#include "QRObscuraRules.h"
#include "QRVanguardColony.h"
#include "QRWorldGenSubsystem.h"
#include "Engine/World.h"

namespace QRObscuraPath
{
	constexpr uint8 SeenIt=1, FoundIt=2;

	static FString Say(const char* Text) { return FString(UTF8_TO_TCHAR(Text)); }

	static FString Width(double RadiusM)
	{
		const double Across=RadiusM*2.;
		return Across>=1000. ? FString::Printf(TEXT("%.1f km"),Across/1000.) : FString::Printf(TEXT("%d m"),FMath::RoundToInt32(Across/10.)*10);
	}
	static QRObscura::FRing Ring(const UObject& Near,const AActor& Capital,int32 Leads,double LandM)
	{
		const UQRWorldGenSubsystem* Land=Near.GetWorld() ? Near.GetWorld()->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
		const FVector At=Capital.GetActorLocation()/100.;
		return QRObscura::RingAt(uint32(Land ? Land->WorldSeed : 0),QRObscura::RingOf(Leads),LandM,At.X,At.Y);
	}
}

// Leads are read off the world once a second. What was held once stays known: a
// fragment may be sold, a relay lost. Returns how many leads there are.
int32 UQRStoryDirector::FollowTrail(AQRGameMode& Mode, const TArray<AQRCharacter*>& Players, const TArray<int32>& Now)
{
	using namespace QRObscura;
	using namespace QRObscuraPath;
	Record.Trail.SetNumZeroed(Kinds);
	const int32 Before=Leads(Record.Trail);
	int32 Newest=INDEX_NONE;
	for (int32 K=0; K<Kinds; ++K)
	{
		const int32 Held=FMath::Min(Now[K],Clues[K].Most);
		if (Held<=Record.Trail[K]) continue;
		Record.Trail[K]=Held;
		Newest=K;
	}
	const int32 After=Leads(Record.Trail);
	AQRVanguardColony* Capital=Mode.VanguardConcordat;
	const double LandM=UQRMapDirector::PlayableRadiusM(this);
	TrailM=0;
	if (!Capital) return After;

	const auto Tell=[&Mode](const FString& Line) { if (Mode.MissionDirector) Mode.MissionDirector->TellAll(FText::FromString(Line)); };
	const bool bRing=RingOf(After)>=0 && LandM>0.;
	const FRing Area=bRing ? Ring(*this,*Capital,After,LandM) : FRing();
	const bool bNewRing=bRing && RingOf(After)!=RingOf(Before);
	const bool bKnown=(Record.Obscura & FoundIt)!=0;
	if (Newest!=INDEX_NONE && Record.bJoined)
	{
		FString Line=Say(Clues[Newest].Learned[Record.Trail[Newest]-1]);
		if (After-Before>1) Line+=FString::Printf(TEXT(" The journal has %d new leads."),After-Before);
		if (bKnown) Line+=TEXT(" It fits what you know of Obscura.");
		else if (!bRing) Line+=FString::Printf(TEXT(" That is lead %d of the %d it takes to draw a search area."),FMath::Min(After,FirstRing),FirstRing);
		Tell(Line);
	}
	if (bNewRing && Record.bJoined && !bKnown)
	{
		if (RingOf(Before)<0)
			Tell(FString::Printf(TEXT("Side by side, the leads draw a search area on your map, %s wide. The capital has heard of your questions too: its posts keep one guard more."),*Width(Area.R)));
		else Tell(FString::Printf(TEXT("The search area on your map shrinks to %s.%s"),*Width(Area.R),
			RingOf(After)==Rings-1 ? TEXT(" It cannot get any smaller. Somebody has to go and look.") : TEXT("")));
	}

	// Somebody stands before it, or has it on their sheet because a scout did.
	UQRMapDirector* Maps=LandM>0. ? UQRMapDirector::Get(this) : nullptr;
	const FVector Seat=Capital->GetActorLocation()/100.;
	const int32 SeatId=QRMap::MarkId(QRMap::EMark::Camp,Seat.X,Seat.Y);
	bool bThere=false;
	for (const AQRCharacter* Person : Players)
	{
		bThere=bThere || FVector::Dist2D(Person->GetActorLocation(),Capital->GetActorLocation())<FoundM*100.;
		if (Maps && !bThere)
			bThere=Maps->SheetOf(Person).Marks.ContainsByPredicate([SeatId](const FQRMapMark& M) { return M.Id==SeatId && !(M.Flags & QRMap::Rumour); });
	}
	if (bThere && !(Record.Obscura & SeenIt))
	{
		Record.Obscura|=SeenIt;
		if (After<FirstRing) Tell(TEXT("So this is where the raids come from. Nobody in your camp can say yet what the place is called or what it is for. Leads would."));
	}
	if ((Record.Obscura & SeenIt) && After>=FirstRing && !bKnown)
	{
		Record.Obscura|=FoundIt;
		Record.ObscuraDay=Mode.DayNumber;
		Tell(TEXT("You have found Obscura. The raids start here, and so do the walks to the old sites. It is on every map now. They will have seen you too."));
		if (Mode.ColonyState) Mode.ColonyState->ApplyColonyMoraleEvent(5.f);
		Capital->RaiseHostility(5.f);
	}
	const bool bFound=(Record.Obscura & FoundIt)!=0;
	// Once it has a name, everything that reads the capital's name reads that.
	const FText Name=FText::FromString(TEXT("Obscura, the capital"));
	if (bFound && !Capital->ColonyName.EqualTo(Name)) Capital->ColonyName=Name;
	if (bRing && !bFound) TrailM=FMath::RoundToInt32(Area.R*2.);

	// Everybody's sheet shows the same, unless they rubbed the ring out. The
	// next lead draws it again.
	if (!Maps) return After;
	FQRMapMark Mark;
	Mark.Day=Mode.DayNumber;
	Mark.Kind=static_cast<uint8>(QRMap::EMark::Camp);
	if (bFound)
	{
		Mark.Id=SeatId;
		Mark.X=float(Seat.X);
		Mark.Y=float(Seat.Y);
		Mark.Label=Name.ToString();
	}
	else if (bRing)
	{
		Mark.Id=MarkId;
		Mark.Flags=QRMap::Rumour;
		Mark.X=float(Area.X);
		Mark.Y=float(Area.Y);
		Mark.RadiusM=float(Area.R);
		Mark.Label=NameKnown(Record.Trail) ? TEXT("Obscura") : TEXT("The capital");
	}
	for (const AQRCharacter* Person : Players)
	{
		UQRMapDirector::FSheet& Sheet=Maps->SheetOf(Person);
		bool bChanged=false;
		if (bNewRing) Sheet.Removed.Remove(-MarkId);
		if (bFound || !bRing) bChanged=Sheet.Marks.RemoveAll([](const FQRMapMark& M) { return M.Id==MarkId; })>0;
		if (Mark.Id!=0) bChanged=QRMapNote::Put(Sheet,Mark) || bChanged;
		if (bChanged) QRMapNote::Send(*Person,Sheet);
	}
	return After;
}

bool UQRStoryDirector::HasFoundCapital() const { return (Record.Obscura & QRObscuraPath::FoundIt)!=0; }

bool UQRStoryDirector::CapitalIsWary(const UObject* Near)
{
	const UWorld* Level=Near ? Near->GetWorld() : nullptr;
	const AQRGameMode* Mode=Level ? Level->GetAuthGameMode<AQRGameMode>() : nullptr;
	UQRStoryDirector* Main=Mode && !Mode->bCreativeMode && Mode->MissionDirector ? Mode->MissionDirector->GetStory() : nullptr;
	return Main && Main->Record.Trail.Num()==QRObscura::Kinds && QRObscura::RingOf(QRObscura::Leads(Main->Record.Trail))>=0;
}

// For play tests: so many leads, from every kind in turn.
void UQRStoryDirector::GiveLeads(int32 Many)
{
	using namespace QRObscura;
	Record.Trail.SetNumZeroed(Kinds);
	for (int32 K=0; Many>Leads(Record.Trail) && Leads(Record.Trail)<AllOfThem(); K=(K+1)%Kinds)
		if (Record.Trail[K]<Clues[K].Most) ++Record.Trail[K];
}

// ── The page in the journal, the same on every machine ─────────────────

FString UQRStoryDirector::TrailTitle(const FQRStoryBoard& Board)
{
	if (Board.Trail.Num()!=QRObscura::Kinds || QRObscura::Leads(Board.Trail)==0) return FString();
	return (Board.Obscura & QRObscuraPath::FoundIt) ? TEXT("Obscura, the capital") :
		QRObscura::NameKnown(Board.Trail) ? TEXT("Where is Obscura?") : TEXT("Where is the capital?");
}

FString UQRStoryDirector::TrailText(const FQRStoryBoard& Board)
{
	using namespace QRObscura;
	using namespace QRObscuraPath;
	if (Board.Trail.Num()!=Kinds) return FString();
	const int32 Held=Leads(Board.Trail);
	const bool bFound=(Board.Obscura & FoundIt)!=0;
	FString Out;
	if (bFound) Out=FString::Printf(TEXT("Found on day %d. It is marked on every map. The people the camps call the Concordat live there, and the raids start there."),FMath::Max(Board.ObscuraDay,1));
	else if (Board.TrailM>0) Out=FString::Printf(TEXT("%d leads. The search area on your map is %s wide, and the capital lies somewhere in it, not in the middle. %s"),
		Held,*Width(Board.TrailM*.5),RingOf(Held)==Rings-1 ? TEXT("It cannot get any smaller. Somebody has to go and look.") : TEXT("Every new lead makes it smaller."));
	else if (Held<FirstRing) Out=FString::Printf(TEXT("%d of the %d leads it takes to draw a search area on the map. Everybody out here knows a little about the capital, and nobody knows it all."),Held,FirstRing);
	else Out=FString::Printf(TEXT("%d leads."),Held);
	if ((Board.Obscura & SeenIt) && !bFound) Out+=TEXT("\n\nYou have stood before a place that raids come from. A few leads would tell you whether it is the one.");
	Out+=TEXT("\n\nWHAT YOU KNOW");
	for (int32 K=0; K<Kinds; ++K)
		for (int32 I=0; I<FMath::Min(Board.Trail[K],Clues[K].Most); ++I)
			Out+=TEXT("\n")+Say(Clues[K].Thing)+TEXT(": ")+Say(Clues[K].Learned[I]);
	FString Left;
	for (int32 K=0; K<Kinds; ++K)
		if (Board.Trail[K]<Clues[K].Most) Left+=FString::Printf(TEXT("\n%s (%d of %d)"),*Say(Clues[K].Where),Board.Trail[K],Clues[K].Most);
	if (!Left.IsEmpty()) Out+=(bFound ? TEXT("\n\nWHAT ELSE COULD BE LEARNED") : TEXT("\n\nWHAT WOULD HELP"))+Left;
	if (bFound) Out+=TEXT("\n\nWhat they want with the old sites is written nowhere. Perhaps the sites themselves say more than their papers do.");
	return Out;
}
