// The main questline's game side. Rules and words: QRStoryRules.h.
// This file reads the world into QRStory::Facts, pays what a mission
// pays, tells the players and keeps the journal's Places.
#include "QRStoryDirector.h"
#include "QRArmoryRackActor.h"
#include "QRBuildModeComponent.h"
#include "QRCaptiveDirector.h"
#include "QRCampFood.h"
#include "QRCapitalOutpost.h"
#include "QRCharacter.h"
#include "QRCodexSubsystem.h"
#include "QRColonyActorIndex.h"
#include "QRColonyBoardComponent.h"
#include "QRColonyStateComponent.h"
#include "QRCraftingBench.h"
#include "QRCraftingComponent.h"
#include "QRCrashSiteActor.h"
#include "QRDefenceDirector.h"
#include "QRDepotActor.h"
#include "QREscapeCraft.h"
#include "QRFactionCamp.h"
#include "QRGameMode.h"
#include "QRLegacyDirector.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMapDirector.h"
#include "QRMicroResearchRules.h"
#include "QRMinorPOIActor.h"
#include "QRMissionDirector.h"
#include "QRNeighbourDirector.h"
#include "QRNPCColonist.h"
#include "QRObscuraRules.h"
#include "QRPowerPiece.h"
#include "QRPowerRules.h"
#include "QRRemnantSite.h"
#include "QRResearchComponent.h"
#include "QRSurvivalComponent.h"
#include "Prologue/QRPrologueSubsystem.h"
#include "Prologue/QRSurfaceWake.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include <string_view>

static_assert(int32(EQRNPCRole::Guard)==QRStory::RoleGuard && int32(EQRNPCRole::Engineer)==QRStory::RoleEngineer,
	"QRStoryRules.h names two EQRNPCRole values by number");
static_assert(int32(EQREndingPath::PermanentFoothold)==int32(QRStory::Ending::Settlement) &&
	int32(EQREndingPath::RescueWindow)==int32(QRStory::Ending::Rescue) &&
	int32(EQREndingPath::EscapeHardware)==int32(QRStory::Ending::Escape) &&
	int32(EQREndingPath::RootCause)==int32(QRStory::Ending::RootCause), "QRStory::Ending follows EQREndingPath");

namespace QRStoryWorld
{
	// How near a player must come for a landmark to be written down.
	constexpr double LandmarkCm=6000.;
	// A camp is recorded from where it can be seen, not from inside it.
	constexpr double CampCm=25000.;
	const FName Places(TEXT("POI"));
	const TCHAR* CampPrefix=TEXT("PLACE_CAMP_");
	const TCHAR* PostPrefix=TEXT("PLACE_POST_");

	static FString Words(const char* Text)
	{
		return FString(UTF8_TO_TCHAR(Text));
	}

	static FName PlaceId(const TCHAR* Kind,const FVector& At)
	{
		return FName(*FString::Printf(TEXT("PLACE_%s_%d_%d"),Kind,FMath::RoundToInt(At.X/1000.),FMath::RoundToInt(At.Y/1000.)));
	}

	static bool Near(const TArray<AQRCharacter*>& Players,const FVector& At,double ReachCm)
	{
		for (const AQRCharacter* Player : Players)
			if (FVector::DistSquared2D(Player->GetActorLocation(),At)<=ReachCm*ReachCm) return true;
		return false;
	}

	static int32 CountIn(const UQRInventoryComponent* Pack,TFunctionRef<bool(const UQRItemInstance&)> Wanted)
	{
		int32 Total=0;
		if (!Pack) return 0;
		for (const auto& Entry : Pack->Items)
			if (Entry && Entry->IsValid() && Wanted(*Entry)) Total+=Entry->Quantity;
		for (const UQRItemInstance* Held : {Pack->HandSlot.Get(),Pack->OffhandSlot.Get()})
			if (Held && Held->IsValid() && Wanted(*Held)) Total+=Held->Quantity;
		return Total;
	}

	static bool Same(const FQRRootBoard& A,const FQRRootBoard& B)
	{
		if (A.Stage!=B.Stage || A.Way!=B.Way || A.Ready!=B.Ready || A.Need!=B.Need || A.Status!=B.Status || A.Wait!=B.Wait ||
			A.Shut!=B.Shut || A.Sites.Num()!=B.Sites.Num()) return false;
		for (int32 I=0; I<A.Sites.Num(); ++I)
			if (A.Sites[I].Number!=B.Sites[I].Number || A.Sites[I].Orders!=B.Sites[I].Orders || A.Sites[I].Name!=B.Sites[I].Name ||
				A.Sites[I].Words!=B.Sites[I].Words) return false;
		return true;
	}

	static FString Team(EQRNPCRole Job)
	{
		return AQRNPCColonist::RoleName(AQRNPCColonist::Department(Job));
	}
}

UQRStoryDirector::UQRStoryDirector()
{
	PrimaryComponentTick.bCanEverTick=false;
}

AQRGameMode* UQRStoryDirector::Game() const
{
	return Cast<AQRGameMode>(GetOwner());
}

QRStory::Mask UQRStoryDirector::FinishedMask(const AQRGameMode& Mode) const
{
	QRStory::Mask Bits=0;
	for (int32 I=0; I<QRStory::Count; ++I)
		if (Mode.IsMissionComplete(FName(ANSI_TO_TCHAR(QRStory::Table[I].Id)))) Bits|=QRStory::Bit(I);
	return Bits;
}

QRStory::Mask UQRStoryDirector::SkippedMask() const
{
	QRStory::Mask Bits=0;
	for (const FName& Id : Record.Skipped)
	{
		const FTCHARToUTF8 Narrow(*Id.ToString());
		const int32 Index=QRStory::Find(std::string_view(Narrow.Get(),Narrow.Length()));
		if (Index>=0) Bits|=QRStory::Bit(Index);
	}
	return Bits;
}

void UQRStoryDirector::Loaded()
{
	// What the colony settled on is not in the colony's own part of the save.
	// A colony that nobody lives in has come to its own end (UQRLegacyDirector).
	const AQRGameMode* Saved=Game();
	const UQRLegacyDirector* Legacy=UQRLegacyDirector::Get(this);
	if (Saved && Saved->ColonyState)
		Saved->ColonyState->SetEndingPath(Legacy && Legacy->IsOver() ? EQREndingPath::Collapse : EQREndingPath(Record.Ending));
	Seen=QRStory::Facts{};
	Mission=-1;
	ReadyLooks=0;
	LastFinished=0;
	bPlaceKnown=false;
	bBeaconStands=bBeaconOnAir=false;
	bCraftReady=false;
	RaidersDrawn=-1;
	RootClock=-1.;
	RootEmptyLooks=0;
	RootSeen.Reset();
	LoadedAt=GetWorld()->GetTimeSeconds();
}

void UQRStoryDirector::HandleWorkbenchCraft(FName, const TArray<FName>& OutputItemIds)
{
	if (!OutputItemIds.IsEmpty()) ++Record.BenchCrafts;
}

// ── Reading the world ───────────────────────────────────────────────────

void UQRStoryDirector::RecordPlaces(const TArray<AQRCharacter*>& Players)
{
	using namespace QRStoryWorld;
	UWorld* Level=GetWorld();
	UQRCodexSubsystem* Journal=Level ? Level->GetSubsystem<UQRCodexSubsystem>() : nullptr;
	if (!Journal || Players.IsEmpty()) return;
	auto Note=[Journal](FName Id,const FText& Name,const TCHAR* Fallback)
	{
		if (!Journal->HasEntry(Id))
			Journal->Record(Id,Places,Name.IsEmpty() ? FText::FromString(Fallback) : Name,EQRCodexDiscoveryState::Observed);
	};
	for (TActorIterator<AQRCrashSiteActor> It(Level); It; ++It)
		if (Near(Players,It->GetActorLocation(),LandmarkCm))
			Note(PlaceId(TEXT("WRECK"),It->GetActorLocation()),It->DisplayName,TEXT("Wreck section"));
	for (TActorIterator<AQRMinorPOIActor> It(Level); It; ++It)
		if (Near(Players,It->GetActorLocation(),LandmarkCm))
			Note(PlaceId(TEXT("MARK"),It->GetActorLocation()),
				It->DisplayName.IsEmpty() ? AQRMinorPOIActor::ArchetypeDisplayName(It->ArchetypeId) : It->DisplayName,TEXT("Landmark"));
	for (TActorIterator<AQRRemnantSite> It(Level); It; ++It)
		if (Near(Players,It->GetActorLocation(),LandmarkCm))
			Note(PlaceId(TEXT("REMNANT"),It->GetActorLocation()),FText::FromString(It->GetSiteName()),TEXT("Remnant structure"));
	// The story counts strangers' camps by their id: one of our own people's
	// (UQRLegacyDirector) is another kind of place.
	for (TActorIterator<AQRFactionCamp> It(Level); It; ++It)
		if (Near(Players,It->GetActorLocation(),CampCm))
			Note(PlaceId(It->IsOurOwn() ? TEXT("OWN") : TEXT("CAMP"),It->GetActorLocation()),FText::FromString(It->Title()),
				It->IsOurOwn() ? TEXT("Made by people who left us") : TEXT("Another camp"));
	for (TActorIterator<AQRCapitalOutpost> It(Level); It; ++It)
		if (Near(Players,It->GetActorLocation(),LandmarkCm*2.))
			Note(PlaceId(TEXT("POST"),It->GetActorLocation()),
				FText::FromString(TEXT("The capital's ")+It->OutpostName.ToString().ToLower()),TEXT("One of the capital's posts"));
}

// Everybody hears when the beacon goes on the air, when it falls silent,
// and when somebody answers.
void UQRStoryDirector::NoteSignal(const AQRGameMode& Mode, bool bOnAir, float Sent)
{
	const TCHAR* Said=nullptr;
	const double Now=GetWorld()->GetTimeSeconds();
	if (!Record.bSignalHeard)
	{
		if (QRPower::Heard(Sent))
		{
			Record.bSignalHeard=true;
			Said=TEXT("A voice comes back through the static. Somebody beyond this moon has heard the camp.");
		}
		else if (bOnAir && !bBeaconOnAir && Sent<.15f) Said=TEXT("The beacon is on the air. Whoever listens can hear it, and raiders listen too.");
		else if (!bOnAir && bBeaconOnAir && Now-SilenceSaidAt>120.)
		{
			SilenceSaidAt=Now;
			Said=TEXT("The beacon has fallen silent. The hours it has sent run back until it gets its whole load again.");
		}
	}
	bBeaconOnAir=bOnAir;
	if (Said && Mode.MissionDirector) Mode.MissionDirector->TellAll(FText::FromString(Said));
}

// Everybody hears it once when the ship parts begin to draw raiders.
void UQRStoryDirector::NoteShipParts(const AQRGameMode& Mode)
{
	const double Seconds=GetWorld()->GetTimeSeconds();
	if (Seconds<LoadedAt+6.) return;   // DrawsRaids may still answer for the world before the load
	const bool bNow=AQREscapeCraft::DrawsRaids(this);
	// Not after a load (-1), not for the night of the escape: the council's page says that.
	if (bNow && RaidersDrawn==0 && Record.Ending==0 && Seconds-DrawnSaidAt>600. && Mode.MissionDirector)
	{
		DrawnSaidAt=Seconds;
		Mode.MissionDirector->TellAll(FText::FromString(QRStoryWorld::Words(QREscape::Warning)));
	}
	RaidersDrawn=bNow ? 1 : 0;
}

bool UQRStoryDirector::IsFuelling() const
{
	return Record.Ending==uint8(QRStory::Ending::Escape) && !Record.bDawnHeld;
}

bool UQRStoryDirector::JudgeDawn(const AQRGameMode& Mode)
{
	if (Record.Ending==0 || Record.bDawnHeld) return Record.bDawnHeld;
	if (RootPending()) return false;   // its night comes after the last undertaking
	if (Mode.DayNumber<=FMath::Max(Record.CommitDay,Record.DawnJudged)) return false;
	Record.DawnJudged=Mode.DayNumber;
	const QRStory::Ending Path=QRStory::Ending(Record.Ending);
	Record.bDawnHeld=QRStory::DawnCounts(Path,Path==QRStory::Ending::Escape ? AQREscapeCraft::Watched(this) : bBeaconOnAir);
	if (!Record.bDawnHeld && Mode.MissionDirector)
		Mode.MissionDirector->TellAll(FText::FromString(QRStoryWorld::Words(QRStory::DawnMissed(Path))));
	return Record.bDawnHeld;
}

void UQRStoryDirector::ReadFacts(AQRGameMode& Mode, const TArray<AQRCharacter*>& Players)
{
	using namespace QRStory;
	using namespace QRStoryWorld;
	UWorld* Level=GetWorld();
	Facts Now{};
	bPlaceKnown=false;

	const UQRPrologueSubsystem* Wake=UQRPrologueSubsystem::Get(this);
	Now[F_OnSurface]=!AQRSurfaceWake::IsUnfinished(Level) && (!Wake || (!Wake->IsInputLocked() && !Wake->IsCardShowing())) ? 1 : 0;
	Now[F_Shelter]=Mode.IsMissionComplete(TEXT("FIELD_SHELTER"));
	Now[F_Fire]=Mode.IsMissionComplete(TEXT("FIELD_FIRE"));
	Now[F_Meal]=Mode.IsMissionComplete(TEXT("FIELD_MEAL"));
	Now[F_Water]=Mode.IsMissionComplete(TEXT("FIELD_WATER"));
	Now[F_Studied]=Mode.IsMissionComplete(TEXT("FIELD_FIRST_SPECIES"));
	Now[F_Day]=Mode.DayNumber;

	// People.
	TSet<EQRNPCRole> Jobs, Teams;
	const AQRNPCColonist* Calling=nullptr;
	double CallingD2=0.;
	const FVector Listener=Players.IsEmpty() ? FVector::ZeroVector : Players[0]->GetActorLocation();
	for (const AQRNPCColonist* It : UQRColonyActorIndex::Colonists(Level))
	{
		if (It->IsColonistDead()) continue;
		++Now[F_WorldSurvivors];
		if (!It->bRecruited)
		{
			const double D2=FVector::DistSquared2D(It->GetActorLocation(),Listener);
			if (!Calling || D2<CallingD2) { Calling=It; CallingD2=D2; }
			continue;
		}
		++Now[F_Recruits];
		if (It->ColonistRole!=EQRNPCRole::Unassigned) Jobs.Add(It->ColonistRole);
		if (It->ColonistRole==EQRNPCRole::Guard) ++Now[F_Guards];
		if (It->Leads()) Teams.Add(AQRNPCColonist::Department(It->ColonistRole));
	}
	Now[F_Jobs]=Jobs.Num();
	Now[F_Heads]=Teams.Num();

	// Packs.
	int32 Fragments=0, Cores=0;
	const auto IsCore=[](const UQRItemInstance& Item) { return Item.Definition->ItemId==TEXT("TEC_DATA_CORE"); };
	for (const AQRCharacter* Player : Players)
	{
		const UQRInventoryComponent* Pack=Player->Inventory.Get();
		Now[F_SafeCanteen]+=CountIn(Pack,[](const UQRItemInstance& Item) { return Item.LiquidML>0 && Item.bLiquidSafe; });
		Fragments+=CountIn(Pack,[](const UQRItemInstance& Item) { return Item.Definition->ItemId==TEXT("TEC_INTEL_FRAGMENT"); });
		Cores+=CountIn(Pack,IsCore);
	}

	// Depots.
	for (const AQRDepotActor* It : UQRColonyActorIndex::Depots(Level))
	{
		if (!It->Storage) continue;
		for (const auto& Entry : It->Storage->Items)
		{
			if (!Entry || !Entry->IsValid()) continue;
			const UQRItemDefinition* Def=Entry->Definition.Get();
			const FString Id=Def->ItemId.ToString();
			if (Id.StartsWith(TEXT("MAT_")) && Id.EndsWith(TEXT("_LOG"))) Now[F_DepotLogs]+=Entry->Quantity;
			else if (Id==TEXT("MAT_STONE_CHUNK")) Now[F_DepotStone]+=Entry->Quantity;
			else if (Id==TEXT("MAT_SCRAP_METAL")) Now[F_DepotScrap]+=Entry->Quantity;
			else if (Id==TEXT("TEC_INTEL_FRAGMENT")) Fragments+=Entry->Quantity;
			else if (IsCore(*Entry)) Cores+=Entry->Quantity;
			else if (Def->Category==EQRItemCategory::Food && QRCampFood::Usable(Entry->SpoilProgress)) Now[F_DepotFood]+=Entry->Quantity;
		}
	}

	// Benches. A Camp Workbench tells us when something is finished at it:
	// nothing in the world records that afterwards.
	for (AActor* It : UQRColonyActorIndex::Benches(Level))
	{
		const AQRCraftingBench* Bench=Cast<AQRCraftingBench>(It);
		if (!Bench) continue;
		UQRCraftingComponent* Works=Bench->Crafting.Get();
		if (Bench->StationPieceId==AQRCraftingBench::CampWorkbenchPieceId())
		{
			++Now[F_Workbench];
			if (Works && !Heard.Contains(Works))
			{
				Works->OnCompleted.AddUniqueDynamic(this,&UQRStoryDirector::HandleWorkbenchCraft);
				Heard.Add(Works);
			}
		}
		else if (Bench->StationPieceId==TEXT("BLD_STATION_ANVIL_FORGE")) ++Now[F_Forge];
		else if (Bench->StationPieceId==TEXT("BLD_STATION_KILN_FURNACE")) ++Now[F_Kiln];
		if (Works && Works->PowerNeed!=int32(QRPower::Need::None) && Works->PowerState==uint8(QRPower::State::Powered))
			++Now[F_PoweredBenches];
	}
	Now[F_BenchCrafts]=Record.BenchCrafts;

	for (TActorIterator<AQRArmoryRackActor> It(Level); It; ++It)
	{
		++Now[F_Rack];
		Now[F_RackKits]+=It->CaptureStock();
	}
	bool bOnAir=false;
	float Sent=0.f;
	for (TActorIterator<AQRPowerPiece> It(Level); It; ++It)
	{
		const QRPower::Kind Kind=It->GetKind();
		const bool bSource=Kind==QRPower::Kind::Generator || Kind==QRPower::Kind::Solar || Kind==QRPower::Kind::Wind;
		if (bSource) ++Now[F_PowerSources];
		if (Kind==QRPower::Kind::Battery) ++Now[F_Batteries];
		if (It->bLive && (bSource || Kind==QRPower::Kind::Battery)) ++Now[F_LiveGrid];
		if (Kind!=QRPower::Kind::Beacon) continue;
		++Now[F_Beacons];
		bOnAir|=It->bLive;
		Sent=FMath::Max(Sent,It->GetStored());
	}
	bBeaconStands=Now[F_Beacons]>0;
	NoteSignal(Mode,bOnAir,Sent);
	Now[F_SignalHours]=FMath::FloorToInt(Sent);
	if (Record.bSignalHeard)
	{
		Now[F_Beacons]=FMath::Max(1,Now[F_Beacons]);
		Now[F_SignalHours]=FMath::RoundToInt(QRPower::SignalHours);
	}

	bCraftReady=false;
	for (TActorIterator<AQREscapeCraft> It(Level); It; ++It)
	{
		++Now[F_Crafts];
		Now[F_PartsFitted]=FMath::Max(Now[F_PartsFitted],QREscape::Count(It->Stage().Fitted));
		bCraftReady|=It->IsFinished();
	}
	NoteShipParts(Mode);

	if (const UQRMapDirector* Map=UQRMapDirector::Get(this))
	{
		Now[F_MapBoards]=Map->BoardsStanding();
		Now[F_ReportsPinned]=Map->GetReportsPinned();
	}
	Now[F_WorldMap]=UQRMapDirector::PlayableRadiusM(this)>0. ? 1 : 0;

	// Research.
	int32 SitesStudied=0;
	if (const UQRResearchComponent* Research=Mode.Research.Get())
	{
		Now[F_TechFood]=Research->IsTechUnlocked(TEXT("TN_FOOD_BASICS"));
		Now[F_TechTooling]=Research->IsTechUnlocked(TEXT("TN_BASIC_TOOLING"));
		Now[F_RefJig]=Research->IsReferenceKnown(TEXT("REF_TOOLMAKING_JIG"));
		Now[F_RefPrinthead]=Research->IsReferenceKnown(TEXT("REF_REMNANT_PRINTHEAD"));
		Now[F_RefCapsule]=Research->IsReferenceKnown(TEXT("REF_ENCRYPTED_CORE_CAPSULE"));
		for (const QREscape::FPart& Part : QREscape::Parts)
			if (Research->IsReferenceKnown(FName(ANSI_TO_TCHAR(Part.Item.data())))) ++Now[F_ShipParts];
		TSet<FString> Fields;
		for (const FQRMicroResearchRuntime& Study : Research->MicroResearchStates)
		{
			if (Study.CompletedStacks<=0) continue;
			const FTCHARToUTF8 Narrow(*Study.MicroResearchId.ToString());
			if (const QRMicro::Def* Def=QRMicro::Find(std::string_view(Narrow.Get(),Narrow.Length())))
				Fields.Add(Words(Def->Family));
		}
		Now[F_StudyFamilies]=Fields.Num();
	}

	// The world beyond the camp. People who left us are not the neighbours the
	// story is about: a camp of theirs must not move a chapter on, or back.
	for (TActorIterator<AQRFactionCamp> It(Level); It; ++It)
	{
		if (It->IsOurOwn()) continue;
		++Now[F_WorldCamps];
		if (QRCamp::Talks(It->Kind()) && !It->HasFallen() && It->Stance()!=EQRFactionStance::AtWar) ++Now[F_WorldTalkers];
		if (It->HasMet()) ++Now[F_CampsMet];
		Now[F_CampDealings]+=It->DealingsSoFar();
		if (It->DealingsSoFar()>0 && It->OnGoodTerms()) ++Now[F_CampsWonOver];
	}
	UQRNeighbourDirector* Neighbours=UQRNeighbourDirector::Get(this);
	if (Neighbours)
	{
		Now[F_GroupsCame]=Neighbours->Record.Groups;
		Now[F_GroupsAnswered]=Neighbours->Record.Answered;
	}
	const AQRCapitalOutpost* Standing=nullptr;
	double StandingD2=0.;
	for (TActorIterator<AQRCapitalOutpost> It(Level); It; ++It)
	{
		// Nobody has to be driven out of a post that stands empty, and once
		// Imrie is out of the way the capital mans none again.
		if (!It->WasDown() && It->bEmpty) continue;
		++Now[F_WorldPosts];
		if (It->WasDown()) { ++Now[F_PostsDown]; continue; }
		const double D2=FVector::DistSquared2D(It->GetActorLocation(),Listener);
		if (!Standing || D2<StandingD2) { Standing=*It; StandingD2=D2; }
	}
	for (TActorIterator<AQRRemnantSite> It(Level); It; ++It)
	{
		++Now[F_WorldRemnants];
		if (It->LastStudyGameHour>=0.f) ++SitesStudied;
		if (QRRemnant::Garrisoned(It->GetHold())) ++Now[F_WorldHeld];
	}
	RecordPlaces(Players);
	PlaceNames.Reset();
	int32 PostsSeen=0;
	if (const UQRCodexSubsystem* Journal=Level->GetSubsystem<UQRCodexSubsystem>())
	{
		for (const FQRCodexEntry& Page : Journal->GetEntriesByCategory(Places))
		{
			++Now[F_Places];
			if (Page.Id.ToString().StartsWith(CampPrefix)) ++Now[F_CampsFound];
			if (Page.Id.ToString().StartsWith(PostPrefix)) ++PostsSeen;
			if (PlaceNames.Num()<PlacesSent) PlaceNames.Add(Page.DisplayName.ToString());
		}
		for (const FQRCodexEntry& Page : Journal->GetEntriesByCategory(TEXT("Remnant")))
			if (Page.Id.ToString().StartsWith(TEXT("REM_")) && Page.State>=EQRCodexDiscoveryState::Known) ++Now[F_RemnantsStudied];
	}
	Now[F_RemnantsStudied]=FMath::Max(Now[F_RemnantsStudied],SitesStudied);
	// A camp or site found in a part of the world not loaded now still exists.
	Now[F_WorldCamps]=FMath::Max(Now[F_WorldCamps],Now[F_CampsFound]);
	Now[F_WorldRemnants]=FMath::Max(Now[F_WorldRemnants],Now[F_RemnantsStudied]);
	using ETally=QRRemnant::ETally;
	const auto Tally=[Level](ETally What) { return AQRRemnantSite::TallyOf(Level,What); };
	Now[F_HeldSeen]=Tally(ETally::SeenHeld);
	Now[F_WorldHeld]=FMath::Max(Now[F_WorldHeld],Now[F_HeldSeen]);
	Now[F_HeldDealt]=Tally(ETally::Papers)+Tally(ETally::Cleared)+Tally(ETally::Burned);
	// What points to the capital. In the order of QRObscura::EClue.
	const TArray<int32> Held={Fragments,Cores,AQRRemnantSite::WordsKnown(Level),SitesStudied,Tally(ETally::Papers),
		Tally(ETally::Claimed),Now[F_CampsWonOver],PostsSeen,UQRCaptiveDirector::LeadsFrom(Level)};
	static_assert(QRObscura::Kinds==9 && int(QRObscura::EClue::Prisoners)==8);
	Now[F_Leads]=FollowTrail(Mode,Players,Held);
	const bool bWrecks=static_cast<bool>(TActorIterator<AQRCrashSiteActor>(Level));
	Now[F_WorldLeads]=LeadsInWorld(Now[F_Leads],bWrecks,Now[F_WorldPosts],Now[F_WorldTalkers],Now[F_WorldRemnants]);
	Now[F_Capital]=HasFoundCapital() ? 1 : 0;

	// The colony.
	Now[F_FoodDays]=FoodDays(Mode.GetColonyFoodDays(),Now[F_Recruits],Now[F_DepotFood]);
	Now[F_Morale]=Mode.ColonyState ? FMath::RoundToInt(Mode.ColonyState->ColonyMorale) : 0;
	Now[F_Committed]=Record.Ending!=0;
	Now[F_DawnsHeld]=JudgeDawn(Mode) ? 1 : 0;
	Now[F_Reported]=!Record.Report.IsEmpty();
	RootFacts(Mode,Now);

	Seen=Now;
	const Where Hint=Mission>=0 ? Table[Mission].Place : Where::Nowhere;
	if (Hint==Where::Survivor && Calling)
	{
		bPlaceKnown=true;
		Place=Calling->GetActorLocation();
	}
	else if (Hint==Where::Newcomers && Neighbours) bPlaceKnown=Neighbours->FindWaiting(Place);
	else if (Hint==Where::Post && Standing)
	{
		bPlaceKnown=true;
		Place=Standing->GetActorLocation();
	}
}

// ── The beat ────────────────────────────────────────────────────────────

void UQRStoryDirector::Look()
{
	using namespace QRStory;
	AQRGameMode* Mode=Game();
	if (!Mode || !GetWorld()) return;
	if (Mode->bCreativeMode) { Mission=-1; return; }
	// Nothing is read while the world is still being built or loaded.
	const AQRCharacter* Host=Mode->GetHostCharacter();
	if (!Host || Host->IsHeldForWorldBuild() || Mode->IsWorldBuildActive()) return;

	TArray<AQRCharacter*> Players;
	for (FConstPlayerControllerIterator It=GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC=It->Get();
		AQRCharacter* Player=PC ? Cast<AQRCharacter>(PC->GetPawn()) : nullptr;
		if (Player && !(Player->Survival && Player->Survival->bIsDead)) Players.Add(Player);
	}
	TickRoot(*Mode,Players);
	HoldTheNight(*Mode);
	ReadFacts(*Mode,Players);

	Mask Finished=FinishedMask(*Mode), Skipped=SkippedMask();
	// Finished missions never come back. If some did, a save was loaded
	// over this session without ApplyStory: start again from that world.
	if ((Finished & LastFinished)!=LastFinished)
	{
		Record=FQRStorySaveData();
		ReadyLooks=0;
		Skipped=0;
	}
	LastFinished=Finished;
	auto KeepSkipped=[this](Mask Bits)
	{
		for (int32 I=0; I<Count; ++I)
			if (Bits & Bit(I)) Record.Skipped.AddUnique(FName(ANSI_TO_TCHAR(Table[I].Id)));
	};

	// A save from before the story joins where its world already stands:
	// no toasts, no second payment. Three looks let a restored world settle.
	if (!Record.bJoined)
	{
		if (++ReadyLooks<3) return;
		const Mask Before=Finished;
		Mission=Join(Finished,Skipped,Seen);
		for (int32 I=0; I<Count; ++I)
			if ((Finished & ~Before) & Bit(I)) Finish(*Mode,I,true);
		KeepSkipped(Skipped);
		LastFinished=Finished;
		Record.bJoined=true;
		Record.LineMission=NAME_None;
		Record.LineBits=0;
		return;
	}

	// The record is written the moment the last chapter opens.
	if (Current(Finished,Skipped,Seen)==Find("MQ_029") && Record.Report.IsEmpty())
	{
		WriteReport(*Mode);
		Seen[F_Reported]=1;
	}

	const int32 Was=Current(Finished,Skipped,Seen);
	const FName WasId=Was>=0 ? FName(ANSI_TO_TCHAR(Table[Was].Id)) : NAME_None;
	const unsigned Remembered=Record.LineMission==WasId ? unsigned(Record.LineBits) : 0u;
	const Step Result=Advance(Finished,Skipped,Remembered,Seen);
	KeepSkipped(Skipped);
	if (Result.Completed>=0) Finish(*Mode,Result.Completed,false);
	Mission=Result.Mission;
	LastFinished=Finished;
	if (Mission>=0) Mode->ActivateMission(FName(ANSI_TO_TCHAR(Table[Mission].Id)));
	// The chapter about people on the run does not wait for a camp to fall.
	if (Mission==Find("MQ_022") && Seen[F_GroupsAnswered]==0)
		if (UQRNeighbourDirector* Neighbours=UQRNeighbourDirector::Get(this)) Neighbours->NoteStoryWaits();
	Record.LineMission=Mission>=0 ? FName(ANSI_TO_TCHAR(Table[Mission].Id)) : NAME_None;
	Record.LineBits=int32(Result.Lines);
}

void UQRStoryDirector::Finish(AQRGameMode& Mode, int32 Index, bool bQuietly)
{
	using namespace QRStory;
	const Row& Chapter=Table[Index];
	const FName Id(ANSI_TO_TCHAR(Chapter.Id));
	Mode.CompleteMission(Id);
	if (!Record.DoneIds.Contains(Id))
	{
		Record.DoneIds.Add(Id);
		Record.DoneDays.Add(bQuietly ? 0 : Mode.DayNumber);
	}
	if (bQuietly) return;

	// What it pays: morale and trust. Never an item.
	if (UQRColonyStateComponent* Colony=Mode.ColonyState.Get())
	{
		if (Chapter.Morale!=0.f) Colony->ApplyColonyMoraleEvent(Chapter.Morale);
		if (Chapter.DeskMorale!=0.f)
		{
			for (FQRSurvivorRecord& Person : Colony->SurvivorRecords)
				if (Person.bIsAlive && int32(AQRNPCColonist::Department(Person.CurrentRole))==Chapter.Desk)
					Person.Morale=FMath::Clamp(Person.Morale+Chapter.DeskMorale,0.f,100.f);
		}
	}
	if (Chapter.Rapport!=0.f)
	{
		for (AQRNPCColonist* It : UQRColonyActorIndex::Colonists(GetWorld()))
			if (!It->bRecruited && !It->IsColonistDead()) It->Rapport=FMath::Clamp(It->Rapport+Chapter.Rapport,0.f,100.f);
	}
	if (Chapter.Quiet) return;

	const FString Toast=QRStoryWorld::Words(Chapter.Title)+TEXT("    /    Done    /    ")+QRStoryWorld::Words(Chapter.Changed);
	for (FConstPlayerControllerIterator It=GetWorld()->GetPlayerControllerIterator(); It; ++It)
		if (const APlayerController* PC=It->Get())
			if (AQRCharacter* Player=Cast<AQRCharacter>(PC->GetPawn()))
				Player->NotifyHUD(FText::FromString(Toast),EQRNote::Good);
	UE_LOG(LogTemp,Log,TEXT("[QRStory] %s complete on day %d"),*Id.ToString(),Mode.DayNumber);
}

// ── The council and the record ──────────────────────────────────────────

FString UQRStoryDirector::Commit(uint8 Course, bool& bOutDone)
{
	using namespace QRStory;
	bOutDone=false;
	AQRGameMode* Mode=Game();
	if (!Mode || Mode->bCreativeMode) return TEXT("There is no council to hold.");
	if (Course>=uint8(EOrder::Choose)) return OrderRoot(*Mode,Course,bOutDone);
	if (Record.Ending!=0) return TEXT("The colony has already chosen its course.");
	if (Mission!=Find("MQ_027")) return TEXT("The camp is not ready to decide this yet.");
	const Ending Path=Course<uint8(Ending::Count) ? Ending(Course) : Ending::None;
	if (const char* Why=EndingBlock(Path,FinishedMask(*Mode))) return QRStoryWorld::Words(Why);
	if (Path==Ending::Rescue && !bBeaconStands) return TEXT("The beacon is gone. Put up another first: they will find the camp by its signal.");
	if (Path==Ending::Escape && !bCraftReady) return TEXT("There is no finished Escape Craft in the yard. The council will not choose a way off that nobody can see.");
	if (Path==Ending::RootCause && Seen[F_WorldRoot]==0) return TEXT("Every site on this moon is burned out. There is nothing left to go to the root of.");
	Record.Ending=uint8(Path);
	Record.CommitDay=Mode->DayNumber;
	Record.DawnJudged=Mode->DayNumber;
	Record.bDawnHeld=false;
	if (Mode->ColonyState) Mode->ColonyState->SetEndingPath(EQREndingPath(Record.Ending));
	bOutDone=true;
	return QRStoryWorld::Words(EndingDecided(Path));
}

void UQRStoryDirector::WriteReport(AQRGameMode& Mode)
{
	using namespace QRStory;
	UWorld* Level=GetWorld();
	Outcome Told;
	Told.Path=Ending(Record.Ending);
	Told.Day=Mode.DayNumber;
	Told.Way=Record.Root.bNothingLeft ? 0 : int32(Record.Root.Way);
	Told.Tries=Record.Root.Tries;
	auto Narrow=[](const FString& Text) { return std::string(TCHAR_TO_UTF8(*Text)); };
	for (const AQRNPCColonist* It : UQRColonyActorIndex::Colonists(Level))
	{
		if (!It->bRecruited || It->IsColonistDead()) continue;
		const FString Name=It->DisplayName.ToString();
		Told.Living.push_back(Narrow(Name));
		if (It->Leads()) Told.Leaders.push_back(Narrow(Name+TEXT(", ")+QRStoryWorld::Team(It->ColonistRole)));
	}
	if (const UQRColonyStateComponent* Colony=Mode.ColonyState.Get())
		for (const FQRSurvivorRecord& Person : Colony->SurvivorRecords)
			if (!Person.bIsAlive) Told.Lost.push_back(Narrow(Person.DisplayName.ToString()));
	for (TActorIterator<AQRFactionCamp> It(Level); It; ++It)
	{
		if (It->IsOurOwn()) continue;
		++Told.CampsInWorld;
		if (!It->IsLeaderAlive()) ++Told.CampsLeaderless;
	}
	Told.CampsFound=Seen[F_CampsFound];
	Told.CampsInWorld=FMath::Max(Told.CampsInWorld,Told.CampsFound);
	Told.Places=Seen[F_Places];
	Told.Remnants=Seen[F_RemnantsStudied];
	Told.CapitalDay=HasFoundCapital() ? FMath::Max(Record.ObscuraDay,1) : 0;
	if (const AQRFactionCamp* Home=AQRFactionCamp::Garrison(Level)) { Told.Imrie=Home->ImrieFate; Told.ImrieDay=Home->ImrieDay; }
	for (TActorIterator<AQRRemnantSite> It(Level); It; ++It)
	{
		if (It->GetHold()==QRRemnant::EHold::Claimed) ++Told.Relays;
		if (It->GetHold()==QRRemnant::EHold::Burned) ++Told.SitesBurned;
	}
	if (const UQRCodexSubsystem* Journal=Level->GetSubsystem<UQRCodexSubsystem>())
		Told.Species=Journal->GetEntriesByCategory(TEXT("Fauna")).Num()+Journal->GetEntriesByCategory(TEXT("Flora")).Num();
	if (const UQRResearchComponent* Research=Mode.Research.Get())
	{
		for (const FQRTechNodeRuntime& Node : Research->TechNodeStates)
			if (Node.State==EQRTechNodeState::Unlocked) ++Told.Projects;
		Told.Parts=Research->KnownReferenceIds.Num();
	}
	const Mask Finished=FinishedMask(Mode);
	Told.Chapters=SheetRows;
	for (int32 I=0; I<Count; ++I)
	{
		if (!(Finished & Bit(I))) continue;
		++Told.MissionsDone;
		if (Table[I].State==Status::Added) ++Told.Chapters;   // only some stories have them
	}
	++Told.MissionsDone;   // this chapter, which the record closes

	Record.Report.Reset();
	for (const std::string& Sentence : Report(Told)) Record.Report.Add(FString(UTF8_TO_TCHAR(Sentence.c_str())));
}

// ── What the players read ───────────────────────────────────────────────

void UQRStoryDirector::Publish(FQRStoryBoard& Out) const
{
	using namespace QRStory;
	const AQRGameMode* Mode=Game();
	FQRStoryBoard Fresh;
	Fresh.bOn=Mode && !Mode->bCreativeMode && Record.bJoined;
	if (Fresh.bOn)
	{
		Fresh.Mission=int8(Mission);
		Fresh.Finished=int64(FinishedMask(*Mode));
		Fresh.LineBits=Record.LineBits;
		Fresh.Ending=Record.Ending;
		Fresh.Report=Record.Report;
		Fresh.Places=PlaceNames;
		Fresh.Trail=Record.Trail;
		Fresh.Obscura=Record.Obscura;
		Fresh.ObscuraDay=Record.ObscuraDay;
		Fresh.TrailM=TrailM;
		TellRoot(*Mode,Fresh.Root);
		Fresh.DoneDays.Init(0,Count);
		for (int32 I=0; I<Record.DoneIds.Num() && I<Record.DoneDays.Num(); ++I)
		{
			const FTCHARToUTF8 Narrow(*Record.DoneIds[I].ToString());
			const int32 Index=Find(std::string_view(Narrow.Get(),Narrow.Length()));
			if (Index>=0) Fresh.DoneDays[Index]=Record.DoneDays[I];
		}
		if (Mission>=0)
		{
			const Row& Chapter=Table[Mission];
			for (int32 I=0; I<LineCount(Chapter); ++I)
			{
				const int32 Want=Target(Chapter.Lines[I],Seen);
				Fresh.Want.Add(Want);
				Fresh.Have.Add(FMath::Clamp(Seen[Chapter.Lines[I].What],0,FMath::Max(Want,0)));
			}
			// The ways to the council that are open, shown or not.
			const Mask Finished=Mask(Fresh.Finished), Skipped=SkippedMask();
			for (int32 Way=FirstWay; Way<=LastWay; ++Way)
			{
				if (!WayOpen(Way,Mission,Finished,Skipped,Seen)) continue;
				Fresh.Ways|=uint8(1<<(Way-FirstWay));
				if (Fresh.WayWant.IsEmpty())
				{
					Fresh.WayWant.Init(0,WayCount*MaxLines);
					Fresh.WayHave.Init(0,WayCount*MaxLines);
				}
				for (int32 I=0; I<LineCount(Table[Way]); ++I)
				{
					const Line& Asked=Table[Way].Lines[I];
					const int32 At=(Way-FirstWay)*MaxLines+I;
					Fresh.WayWant[At]=Target(Asked,Seen);
					Fresh.WayHave[At]=FMath::Clamp(Seen[Asked.What],0,FMath::Max(Fresh.WayWant[At],0));
					if (LineMet(Asked,Seen)) Fresh.WayBits|=1<<At;
				}
			}
			Fresh.bHasPlace=Chapter.Place!=Where::Nowhere && bPlaceKnown;
			Fresh.Place=Fresh.bHasPlace ? Place : FVector::ZeroVector;
		}
	}
	// Unchanged numbers are not sent again.
	if (Out.bOn!=Fresh.bOn || Out.Mission!=Fresh.Mission || Out.Finished!=Fresh.Finished || Out.LineBits!=Fresh.LineBits ||
		Out.Ending!=Fresh.Ending || Out.Have!=Fresh.Have || Out.Want!=Fresh.Want || Out.DoneDays!=Fresh.DoneDays ||
		Out.WayHave!=Fresh.WayHave || Out.WayWant!=Fresh.WayWant || Out.WayBits!=Fresh.WayBits || Out.Ways!=Fresh.Ways ||
		!QRStoryWorld::Same(Out.Root,Fresh.Root) ||
		Out.Trail!=Fresh.Trail || Out.Obscura!=Fresh.Obscura || Out.TrailM!=Fresh.TrailM ||
		Out.Report!=Fresh.Report || Out.Places!=Fresh.Places || Out.bHasPlace!=Fresh.bHasPlace || !Out.Place.Equals(Fresh.Place,200.))
		Out=MoveTemp(Fresh);
}

// ── The mission director's side ─────────────────────────────────────────

UQRStoryDirector* UQRMissionDirector::GetStory()
{
	if (!Story && GetOwner() && GetOwner()->HasAuthority() && GetOwner()->IsA<AQRGameMode>())
	{
		Story=NewObject<UQRStoryDirector>(GetOwner(),TEXT("StoryDirector"));
		Story->RegisterComponent();
	}
	return Story;
}

void UQRMissionDirector::CaptureStory(FQRGameSaveData& Out)
{
	if (const UQRStoryDirector* Main=GetStory()) Out.Story=Main->Record;
	if (const UQRNeighbourDirector* Neighbours=UQRNeighbourDirector::Get(this)) Neighbours->Capture(Out.Neighbours);
	if (const UQRDefenceDirector* Defence=UQRDefenceDirector::Get(this)) Defence->Capture(Out.Defence);
	// Its camps are put back in AQRGameMode::RestoreSavedWorldState, before the camps' numbers are.
	if (const UQRLegacyDirector* Legacy=UQRLegacyDirector::Get(this)) Out.Legacy=Legacy->Record;
}

void UQRMissionDirector::ApplyStory(const FQRGameSaveData& Data)
{
	if (UQRStoryDirector* Main=GetStory())
	{
		Main->Record=Data.Story;
		Main->Loaded();
	}
	if (UQRNeighbourDirector* Neighbours=UQRNeighbourDirector::Get(this))
	{
		Neighbours->Record=Data.Neighbours;
		Neighbours->Loaded();
	}
	if (UQRDefenceDirector* Defence=UQRDefenceDirector::Get(this)) Defence->Restore(Data.Defence);
}
