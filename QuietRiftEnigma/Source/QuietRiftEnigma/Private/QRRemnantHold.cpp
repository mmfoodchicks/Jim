#include "QRRemnantSite.h"
#include "QRCampRules.h"
#include "QRCampLife.h"
#include "QRCreedRules.h"
#include "QRCampSimComponent.h"
#include "QRCapitalOutpost.h"
#include "QRCharacter.h"
#include "QRCivilianReactionComponent.h"
#include "QRCodexSubsystem.h"
#include "QRColonyStateComponent.h"
#include "QRCaptiveDirector.h"
#include "QRCaptiveRules.h"
#include "QRFactionCamp.h"
#include "QRFactionComponent.h"
#include "QRGameMode.h"
#include "QRGameplayTags.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMapNote.h"
#include "QRMeshFit.h"
#include "QRMissionDirector.h"
#include "QRNPCActor.h"
#include "QRNPCAppearance.h"
#include "QRNPCMovement.h"
#include "QROutpostRules.h"
#include "QRRemnantLayout.h"
#include "QRResearchComponent.h"
#include "QRStoryDirector.h"
#include "QRSurvivalComponent.h"
#include "QRVanguardColony.h"
#include "NavigationInvokerComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include <vector>

// Who holds a Remnant site: a garrison, nobody, or a relay of ours, and what
// each of them does. The numbers are in QRRemnantRules.h ("Who holds it").

namespace QRRemnantHeld
{
	using namespace QRRemnant;

	static const TCHAR* CapitalCamp = TEXT("Camp_Concordat");   // AQRWorldGenSpawner names it
	constexpr double ThereCm = 2500.0;        // one of theirs this near to the middle stands in it
	constexpr double GuardsNearCm = 6000.0;
	constexpr double SitsCm = 230.0;          // how wide the one beside the chest walks
	constexpr double ListedM = 250.0;         // how rough the directions in their papers are

	static FString Said(const char* Ansi) { return FString(ANSI_TO_TCHAR(Ansi)); }
	static FName Named(const char* Ansi) { return FName(ANSI_TO_TCHAR(Ansi)); }

	static FString ItemName(const char* Id)
	{
		const UQRItemDefinition* Def = UQRItemDefinition::FindById(Named(Id));
		return Def && !Def->DisplayName.IsEmpty() ? Def->DisplayName.ToString() : Said(Id);
	}
	static FString Amount(const FCost& C)
	{
		return C.Count > 1 ? FString::Printf(TEXT("%d %s"), C.Count, *ItemName(C.Item)) : ItemName(C.Item);
	}

	static bool Alive(const AQRNPCActor* Guard)
	{
		return Guard && !Guard->IsActorBeingDestroyed() && !(Guard->Survival && Guard->Survival->bIsDead);
	}

	static const TCHAR* TheirDay()
	{
		return TEXT("Their people walk round it. By day one of them sits by a chest with their papers, beside the middle. At night they all walk. "
			"They see somebody who crouches only from half as far.");
	}

	// Inside a sentence: "the Concordat", "the raider hideout".
	static FString NameOf(const AQRFactionCamp& Camp)
	{
		if (Camp.Kind() == QRCamp::Kind::Concordat) return TEXT("the Concordat");
		const FString Name = Camp.DisplayName.ToString();
		return Name.IsEmpty() ? FString(TEXT("a raider camp")) : Name;
	}
	static FString Begins(FString Line)
	{
		if (!Line.IsEmpty()) Line[0] = FChar::ToUpper(Line[0]);
		return Line;
	}
	static const TCHAR* DirectionOf(const FVector& From, const FVector& To)
	{
		static const TCHAR* Words[] = { TEXT("north"), TEXT("north-east"), TEXT("east"), TEXT("south-east"),
			TEXT("south"), TEXT("south-west"), TEXT("west"), TEXT("north-west") };
		const double Deg = QRMap::BearingDeg(QRMap::EastOf(To.X) - QRMap::EastOf(From.X), QRMap::NorthOf(To.Y) - QRMap::NorthOf(From.Y));
		return Words[((FMath::RoundToInt32(Deg / 45.0) % 8) + 8) % 8];
	}

	// Stands a mesh of another pack on a point, its longest side as long as asked.
	static UStaticMeshComponent* Stand(AActor& Host, const TCHAR* Path, const FVector& Foot, double Yaw, double LongestCm, bool bSolid)
	{
		UStaticMesh* Shape = QRMeshFit::Mesh(Path);
		if (!Shape) return nullptr;
		const FBox Size = Shape->GetBoundingBox();
		const double Scale = LongestCm / FMath::Max(1.0, Size.GetSize().GetMax());
		const FRotator Facing(0.0, Yaw, 0.0);
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(&Host);
		Part->SetupAttachment(Host.GetRootComponent());
		Part->SetStaticMesh(Shape);
		Part->SetRelativeTransform(FTransform(Facing,
			Foot - Facing.RotateVector(FVector(Size.GetCenter().X, Size.GetCenter().Y, Size.Min.Z) * Scale), FVector(Scale)));
		if (bSolid) Part->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		else Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		Part->RegisterComponent();
		return Part;
	}
}

// ── What people read ─────────────────────────────────────────────

FString AQRRemnantSite::HoldWords() const
{
	using namespace QRRemnant;
	const FString Whose = HolderName.IsEmpty() ? FString(TEXT("strangers")) : HolderName;
	const EHold H = GetHold();
	FString Out = Garrisoned(H) ? TEXT("held by ") + Whose : H == EHold::Claimed ? FString(TEXT("your relay runs here")) :
		H == EHold::Burned ? FString(TEXT("burned out")) : FString();
	if (bPartyHere) Out += (Out.IsEmpty() ? FString() : FString(TEXT(", "))) + Whose + TEXT(" has come for it");
	if (GuardsUp > 0 && !Out.IsEmpty()) Out += FString::Printf(TEXT(", %d of them here"), int32(GuardsUp));
	return Out;
}

FString AQRRemnantSite::GetMapLabel() const
{
	using namespace QRRemnant;
	const EHold H = GetHold();
	const FString Name = GetSiteName();
	if (Garrisoned(H)) return Name + TEXT(", held by ") + (HolderName.IsEmpty() ? FString(TEXT("strangers")) : HolderName);
	if (H == EHold::Claimed) return Name + TEXT(", your relay: ") + QRRemnantHeld::Said(Of(GetWake()).Word);
	return H == EHold::Cleared ? Name + TEXT(", cleared") : H == EHold::Burned ? Name + TEXT(", burned out") : Name;
}

FString AQRRemnantSite::GetPageText() const
{
	using namespace QRRemnant;
	const EHold H = GetHold();
	const FString Whose = QRRemnantHeld::Begins(HolderName.IsEmpty() ? FString(TEXT("another camp")) : HolderName);
	FString Out = QRRemnantHeld::Said(Of(GetDesign()).About) + TEXT("\n\n");
	switch (H)
	{
	case EHold::Occupied:
		Out += Whose + TEXT(" holds it. ") + QRRemnantHeld::TheirDay();
		break;
	case EHold::Reclaimed:
		Out += Whose + TEXT(" took it back and holds it again. ") + QRRemnantHeld::TheirDay();
		break;
	case EHold::Cleared:
		Out += Whose + TEXT(" was driven out of it and will want it back in a few days.");
		break;
	case EHold::Claimed:
	{
		Out += TEXT("Your relay runs here and reports: the site is ") + QRRemnantHeld::Said(Of(GetWake()).Word);
		if (Gauge > 0) Out += FString::Printf(TEXT(", stirred %d %%"), int32(Gauge) - 1);
		if (QRRoot::RelayShare(GetSettled()) <= 0.0f) Out += TEXT(". It has nothing left to listen to.");
		else Out += FString::Printf(TEXT(".\nIt sends %d Remnant research a day and leaves something in its tray once a day (%d of %d wait there)."),
			FMath::RoundToInt32(RelayPoints * QRRoot::RelayShare(GetSettled()) * (bRelayCore ? CoreShare : 1.0f)), int32(Tray), TrayHolds);
		if (bRelayCore) Out += TEXT("\nA power core doubles that, keeps the site warm and draws people sooner.");
		if (bRelayStabilizer) Out += TEXT("\nA stabilizer keeps the site from ever running away with itself.");
		Out += bPartyHere ? TEXT("\n") + Whose + TEXT(" is there now to take it. Stand by it.") :
			PartyIn > 0 ? FString::Printf(TEXT("\nPeople are on the way to take it. They will be there in about %d hours."), int32(PartyIn)) :
			QRRoot::NobodyComes(GetSettled()) ? FString() :
			FString(TEXT("\nOther camps want it. The relay hears them long before they come. If nobody stands by it then, it is lost."));
		break;
	}
	case EHold::Burned:
		Out += TEXT("Its heart was cut out. Nobody can use it again. The other sites have been less easy to calm since.");
		break;
	default:
		Out += TEXT("Nobody holds it.");
		break;
	}
	if (Settled != 0 && H != EHold::Burned) Out += TEXT("\n") + QRRemnantHeld::Said(QRRoot::Marks[Settled]);
	TArray<FString> Empty, Left;
	for (int32 I = 0; I < int32(ESpot::Count); ++I)
		if (Has(GetDesign(), ESpot(I))) (IsTaken(ESpot(I)) ? Empty : Left).Add(QRRemnantHeld::Said(SpotName[I]));
	if (!Empty.IsEmpty()) Out += TEXT("\n\nEmptied: ") + FString::Join(Empty, TEXT(", ")) + TEXT(".");
	if (!Left.IsEmpty() && GetWake() != EWake::Dead) Out += TEXT("\n\nNot searched yet: ") + FString::Join(Left, TEXT(", ")) + TEXT(".");
	if (H == EHold::Unoccupied || H == EHold::Cleared)
	{
		TArray<FString> Parts;
		for (const FCost& C : RelayCost) Parts.Add(QRRemnantHeld::Amount(C));
		Out += TEXT("\n\nYou can search it and leave it to others. You can set up a relay at the thing in the middle (") +
			FString::Join(Parts, TEXT(", ")) + TEXT(", and Remnant Site Analysis known). Or, with a cutting torch in hand, "
			"you can cut its heart out: then nobody has it, but the others wake more easily.");
	}
	return Out;
}

void AQRRemnantSite::TellAll(const FString& Line) const
{
	const AQRGameMode* Mode = Game();
	if (Mode && Mode->MissionDirector) Mode->MissionDirector->TellAll(FText::FromString(Line));
}

// Everybody who has the site on their map reads who holds it. A relay puts it
// on every map.
void AQRRemnantSite::NoteOnMaps(const AQRCharacter* Only) const
{
	UQRMapDirector* Maps = UQRMapDirector::Get(this);
	const AQRGameMode* Mode = Game();
	if (!Maps || !Mode || !HasActorBegunPlay()) return;
	const FVector At = GetActorLocation() / 100.0;
	FQRMapMark Fresh;
	Fresh.Id = QRMap::MarkId(QRMap::EMark::Remnant, At.X, At.Y);
	Fresh.Kind = static_cast<uint8>(QRMap::EMark::Remnant);
	Fresh.X = float(At.X);
	Fresh.Y = float(At.Y);
	Fresh.Day = Mode->DayNumber;
	Fresh.Label = GetMapLabel();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		const AQRCharacter* Person = PC ? Cast<AQRCharacter>(PC->GetPawn()) : nullptr;
		if (!Person || (Only && Person != Only)) continue;
		UQRMapDirector::FSheet& Sheet = Maps->SheetOf(Person);
		const bool bHasIt = Sheet.Marks.ContainsByPredicate([&Fresh](const FQRMapMark& M) { return M.Id == Fresh.Id && !(M.Flags & QRMap::Rumour); });
		if (!bHasIt && !Only && GetHold() != QRRemnant::EHold::Claimed) continue;
		if (QRMapNote::Put(Sheet, Fresh)) QRMapNote::Send(*Person, Sheet);
	}
}

// What other camps think of it, and the capital.
void AQRRemnantSite::WordGetsRound(QRRemnant::EDeed What) const
{
	using namespace QRRemnant;
	const AQRGameMode* Mode = Game();
	if (!Mode) return;
	if (UQRCampLife* Life = UQRCampLife::Get(this))
		Life->Deed(What == EDeed::DroveOut ? QRCreed::EDeed::DroveOut : What == EDeed::Burned ? QRCreed::EDeed::Burned : QRCreed::EDeed::Claimed);
	const int32 Deed = int32(What);
	if (AQRVanguardColony* Capital = Mode->VanguardConcordat) Capital->RaiseHostility(CapitalMinds[Deed]);
	TArray<FString> Glad, Cross;
	for (TActorIterator<AQRFactionCamp> It(GetWorld()); It; ++It)
	{
		AQRFactionCamp* Camp = *It;
		if (!Camp || Camp->HasFallen()) continue;
		if (QRCamp::Talks(Camp->Kind()))
		{
			const float Delta = TrustFor[Deed][FMath::Clamp(int32(Camp->Kind()), 0, TalkingKinds - 1)];
			Camp->ChangeTrust(Delta);
			// Of those nobody here has spoken with, nobody hears.
			if (Camp->HasMet() && Delta != 0.0f) (Delta > 0.0f ? Glad : Cross).Add(Camp->Title());
		}
		else if (Camp->Sim && (Camp->Sim->CampId == HolderCamp || Camp->Kind() == QRCamp::Kind::Concordat))
			Camp->Sim->ModifyHostility(CampMinds[Deed]);
	}
	FString Line;
	if (!Glad.IsEmpty()) Line += TEXT(" ") + FString::Join(Glad, TEXT(", ")) + (Glad.Num() > 1 ? TEXT(" think") : TEXT(" thinks")) + TEXT(" better of you for it.");
	if (!Cross.IsEmpty()) Line += TEXT(" ") + FString::Join(Cross, TEXT(", ")) + (Cross.Num() > 1 ? TEXT(" think") : TEXT(" thinks")) + TEXT(" worse of you for it.");
	if (!Line.IsEmpty()) TellAll(TEXT("Word gets round about ") + GetSiteName() + TEXT(".") + Line);
}

int32 AQRRemnantSite::HeldSites(const UWorld* World, FName CampId)
{
	TArray<AQRRemnantSite*> Sites;
	All(World, Sites);
	int32 Count = 0;
	for (const AQRRemnantSite* Site : Sites)
		if (QRRemnant::Garrisoned(Site->GetHold()) && Site->HolderCamp == CampId) ++Count;
	return Count;
}

bool AQRRemnantSite::HerdsKeepOff(const UWorld* World, const FVector& Where)
{
	TArray<AQRRemnantSite*> Sites;
	All(World, Sites);
	for (const AQRRemnantSite* Site : Sites)
		if (FVector::DistSquared2D(Site->GetActorLocation(), Where) < FMath::Square(double(QRRemnant::HerdsOff(Site->GetWake(), Site->GetHold())))) return true;
	return false;
}

// ── Whose it is ───────────────────────────────────────────────�

// A new world: one site has the capital's people in it.
void AQRRemnantSite::FirstHold(int32 WorldSeed, int32 Number)
{
	using namespace QRRemnant;
	if (Number != GarrisonSite(WorldSeed) || SiteId.IsNone()) return;
	HeldBy = static_cast<uint8>(EHold::Occupied);
	HolderCamp = FName(QRRemnantHeld::CapitalCamp);
	HolderName = TEXT("the Concordat");
	GuardsLeft = GuardsFull = LeastGuards + 1 + int32(Mix(Seed, 31u) % 2u);
	bPapers = true;
}

void AQRRemnantSite::SetHold(QRRemnant::EHold NewHold)
{
	using namespace QRRemnant;
	if (!HasAuthority() || GetHold() == NewHold) return;
	HeldBy = static_cast<uint8>(NewHold);
	if (NewHold != EHold::Claimed) DropRelay();
	if (Garrisoned(NewHold))
	{
		if (HolderCamp.IsNone()) { HolderCamp = FName(QRRemnantHeld::CapitalCamp); HolderName = TEXT("the Concordat"); }
		if (GuardsLeft <= 0) GuardsLeft = GuardsFull = LeastGuards + 1;
		bPapers = true;
		bBossGone = false;
	}
	else
	{
		GuardsLeft = GuardsFull = 0;
		// Whoever is left when it blows up fights on until nobody watches.
		if (NewHold != EHold::Burned) CallGuardsIn();
		if (NewHold == EHold::Unoccupied) { HolderCamp = NAME_None; HolderName.Reset(); }
		if (NewHold == EHold::Unoccupied || NewHold == EHold::Burned) bPapers = false;
	}
	Party = 0;
	bPartyHere = false;
	PartyFor = Taking = Relief = 0.0f;
	Wind(Clock, Seed, NewHold, bRelayCore);
	OnRep_Look();
	NoteOnMaps();
	ForceNetUpdate();
	UE_LOG(LogTemp, Log, TEXT("[QRRemnant] %s: %s (%s, next in %.0f h)"), *SiteId.ToString(),
		ANSI_TO_TCHAR(HoldId[int32(NewHold)]), *HolderCamp.ToString(), Clock.Hours);
}

void AQRRemnantSite::DropRelay()
{
	bRelayCore = bRelayStabilizer = false;
	RootPart = 0;
	Tray = 0;
	TrayInto = PointsOwed = 0.0f;
}

AQRFactionCamp* AQRRemnantSite::FindCamp(FName Id) const
{
	if (!Id.IsNone())
		for (TActorIterator<AQRFactionCamp> It(GetWorld()); It; ++It)
			if (It->Sim && It->Sim->CampId == Id) return *It;
	return nullptr;
}

// Only camps nobody can talk to hold sites: mostly the capital's, now and then
// raiders who live near. Null when nobody can spare the people.
AQRFactionCamp* AQRRemnantSite::WhoWants() const
{
	using namespace QRRemnant;
	AQRFactionCamp* Capital = nullptr;
	AQRFactionCamp* Best = nullptr;
	double BestAway = NeighbourCm;
	for (TActorIterator<AQRFactionCamp> It(GetWorld()); It; ++It)
	{
		AQRFactionCamp* Camp = *It;
		if (!Camp->Sim || QRCamp::Talks(Camp->Kind()) || Camp->HasFallen() || Camp->OnTerms() || Spare(Camp->Sim->State.Population) <= 0) continue;
		if (Camp->Kind() == QRCamp::Kind::Concordat) { Capital = Camp; continue; }
		const double Away = FVector::Dist2D(Camp->GetActorLocation(), GetActorLocation());
		if (Away < BestAway) { BestAway = Away; Best = Camp; }
	}
	if (!Capital || !Best) return Capital ? Capital : Best;
	return FRng(Mix(Seed, 1300u + uint32(Clock.Times))).Frac() < CapitalShare ? Capital : Best;
}

void AQRRemnantSite::TendHold(double NearCm, float Seconds)
{
	using namespace QRRemnant;
	const AQRGameMode* Mode = Game();
	if (!Mode || Mode->IsWorldBuildActive()) { HoldAt = -1.0; return; }
	const double Now = Mode->GetTotalGameHours();
	const float Hours = HoldAt < 0.0 ? 0.0f : static_cast<float>(FMath::Clamp(Now - HoldAt, 0.0, 72.0));
	HoldAt = Now;
	if (const UQRCodexSubsystem* Journal = GetWorld()->GetSubsystem<UQRCodexSubsystem>(); Journal && Journal->HasEntry(GetCodexId()))
		Visited = Journal->GetEntry(GetCodexId()).State >= EQRCodexDiscoveryState::Known ? 2 : 1;

	const EHold H = GetHold();
	if (Garrisoned(H)) TendGuards(Hours, NearCm);
	else if (Party > 0) TendParty(Hours, Seconds, NearCm);
	else
	{
		int32 Nobody = 0;
		CountGuards(Nobody);
		if (NearCm > QROutpost::LeaveCm) CallGuardsIn();
		if (QRRoot::NobodyComes(GetSettled())) Clock = FClock{0.0f, Clock.Times, false};
		FVector Home;
		const float Warning = Mode->GetColonyAnchor(Home) ? WarningFor(static_cast<float>(FVector::Dist2D(Home, GetActorLocation()))) : PartyWarning;
		switch (QRRemnant::Run(Clock, Hours, H == EHold::Claimed, Warning))
		{
		case ENews::Here: SomebodyComes(); break;
		case ENews::Coming:
			if (const AQRFactionCamp* Camp = WhoWants())
			{
				HolderCamp = Camp->Sim->CampId;
				HolderName = QRRemnantHeld::NameOf(*Camp);
				TellAll(FString::Printf(TEXT("The relay at %s hears people on the move: %s, from the %s. They will be there in about %d hours. If nobody stands by it, it is lost."),
					*GetSiteName(), *HolderName, QRRemnantHeld::DirectionOf(GetActorLocation(), Camp->GetActorLocation()), FMath::CeilToInt32(Clock.Hours)));
			}
			else Wind(Clock, Seed, H, bRelayCore);
			break;
		default: break;
		}
	}
	if (GetHold() == EHold::Claimed) TendRelay(Hours);

	int32 Up = 0;
	for (const TWeakObjectPtr<AQRNPCActor>& Entry : Guards)
		if (QRRemnantHeld::Alive(Entry.Get()) && FVector::Dist2D(Entry->GetActorLocation(), GetActorLocation()) < QRRemnantHeld::GuardsNearCm) ++Up;
	GuardsUp = static_cast<uint8>(Up);
	PartyIn = GetHold() == EHold::Claimed && Clock.bWarned && Party == 0 ? static_cast<uint8>(FMath::Clamp(FMath::CeilToInt32(Clock.Hours), 1, 255)) : 0;
}

// ── Their people ───────────────────────────────────────────────

// Takes the fallen off the list and off Left.
void AQRRemnantSite::CountGuards(int32& Left)
{
	for (int32 I = Guards.Num() - 1; I >= 0; --I)
	{
		const AQRNPCActor* Guard = Guards[I].Get();
		if (QRRemnantHeld::Alive(Guard)) continue;
		// One that a load wiped out of the world is not dead.
		if (Guard && Guard->Survival && Guard->Survival->bIsDead)
		{
			Left = FMath::Max(0, Left - 1);
			const UQRPostGuardAI* AI = Guard->FindComponentByClass<UQRPostGuardAI>();
			bBossGone |= AI && AI->bCommands;
		}
		Guards.RemoveAtSwap(I);
	}
}

void AQRRemnantSite::CallGuardsIn()
{
	for (const TWeakObjectPtr<AQRNPCActor>& Entry : Guards)
	{
		AQRNPCActor* Guard = Entry.Get();
		if (QRRemnantHeld::Alive(Guard)) Guard->Destroy();
	}
	Guards.Reset();
}

void AQRRemnantSite::TendGuards(float Hours, double NearCm)
{
	CountGuards(GuardsLeft);
	const bool bNobodyNear = NearCm > QROutpost::LeaveCm;
	if (GuardsLeft <= 0) { DrivenOut(); return; }
	AQRFactionCamp* Camp = FindCamp(HolderCamp);
	if (bNobodyNear && Camp && Camp->HasFallen())
	{
		// Nobody feeds them any more.
		const FString Whose = HolderName;
		SetHold(QRRemnant::EHold::Unoccupied);
		if (Visited > 0) TellAll(FString::Printf(TEXT("The people of %s have left %s. They have no camp to go back to."), *Whose, *GetSiteName()));
		return;
	}
	if (bNobodyNear) CallGuardsIn();
	// One a beat: dressing somebody takes a while.
	else if (NearCm < QROutpost::SeeCm && Guards.Num() < GuardsLeft) PostGuard(Guards.Num(), FMath::Max(1, GuardsLeft), false);
	// Each on the round that is theirs at this hour.
	for (int32 I = 0; I < Guards.Num(); ++I)
		if (UQRPostGuardAI* AI = Guards[I].IsValid() ? Guards[I]->FindComponentByClass<UQRPostGuardAI>() : nullptr)
		{
			WalkOf(I, Guards.Num(), AI->Post, AI->RoundCm, AI->Number, AI->Many);
			AI->MarchSpeed = QROutpost::StrollCmS;
		}
	if (!bNobodyNear) return;

	// Whoever fell is replaced from the camp they came from, one a day.
	const int32 Before = GuardsLeft;
	QROutpost::Relieve(GuardsLeft, Relief, GuardsFull, Hours, true);
	if (GuardsLeft == Before) return;
	const bool bCan = Camp && Camp->Sim && !Camp->HasFallen() && Camp->Sim->State.Population > QRRemnant::KeepHome;
	if (bCan) Camp->Sim->State.Population -= GuardsLeft - Before;
	else GuardsLeft = Before;
}

// They walk round the outside. By day the first of them sits by the chest; at
// night nobody does, and then it can be had without a shot.
void AQRRemnantSite::WalkOf(int32 Number, int32 Many, FVector& OutPost, float& OutRound, int32& OutNth, int32& OutOf) const
{
	const AQRGameMode* Mode = Game();
	const bool bSits = Mode && !Mode->IsCurrentlyNight();
	FVector Relay;
	if (bSits && Number == 0 && RelaySpot(Relay))
	{
		OutPost = GetActorTransform().TransformPositionNoScale(Relay);
		OutRound = float(QRRemnantHeld::SitsCm);
		OutNth = 0;
		OutOf = 1;
		return;
	}
	const QRRemnant::FPlan* P = Plan.Get();
	OutPost = GetActorLocation();
	OutRound = (P ? P->Edge : 3050.0f) + 220.0f;
	OutNth = bSits ? FMath::Max(0, Number - 1) : Number;
	OutOf = FMath::Max(1, bSits ? Many - 1 : Many);
}

// Somebody of theirs, on their round or on the way in.
void AQRRemnantSite::PostGuard(int32 Number, int32 Many, bool bComing)
{
	using namespace QRRemnant;
	UWorld* World = GetWorld();
	const AQRFactionCamp* Camp = FindCamp(HolderCamp);
	const FVector Middle = GetActorLocation();
	float X = 0.0f, Y = 0.0f;
	FVector Post = Middle;
	float Round = 1100.0f;
	int32 Nth = Number, OutOf = Many;
	if (!bComing) WalkOf(Number, Many, Post, Round, Nth, OutOf);
	QROutpost::Beat(Nth, OutOf, 0, Round, X, Y);
	FVector At = Post + FVector(X, Y, 0.0f);
	if (bComing)
	{
		// From where they live, side by side, out of the way of whoever waits.
		FVector Out = Camp ? (Camp->GetActorLocation() - Middle).GetSafeNormal2D() : FVector::ForwardVector;
		if (Out.IsNearlyZero()) Out = FVector::ForwardVector;
		const FVector Side(-Out.Y, Out.X, 0.0);
		At = Middle + Out * double(PartyStageCm) + Side * (double(Number) - double(Many - 1) * 0.5) * 260.0;
	}
	double Z = At.Z;
	GroundUnder(At.X, At.Y, Z);
	At.Z = Z;

	const FRotator Facing(0.0, bComing ? (Middle - At).Rotation().Yaw : FVector(X, Y, 0.0f).Rotation().Yaw, 0.0);
	const FTransform Pose(Facing, At + FVector(0.0, 0.0, 100.0));
	AQRNPCActor* Guard = World->SpawnActorDeferred<AQRNPCActor>(AQRNPCActor::StaticClass(), Pose, this, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Guard) return;
	Guard->SetReplicateMovement(true);
	FQRNPCAppearance Look;
	Look.Preset   = QRAppearance::SurvivorPreset();
	Look.BodyType = EQRBodyType::Masculine;
	Look.Uniform  = EQRNPCUniform::Raider;
	Look.Seed     = QRAppearance::SeedForName(FString::Printf(TEXT("site-%s-%d-%d"), *SiteId.ToString(), Clock.Times, Number));
	Guard->SetAppearance(Look);
	Guard->DisplayName = FText::FromString(TEXT("Guard of ") + (HolderName.IsEmpty() ? FString(TEXT("the capital")) : HolderName));
	Guard->FinishSpawning(Pose);
	if (Guard->Faction) Guard->Faction->FactionTag = QRGameplayTags::Faction_Vanguard;
	FQRNPCMovement::SnapToGround(Guard);
	if (Guard->NavInvoker) Guard->NavInvoker->Deactivate();
	if (Guard->Reaction) Guard->Reaction->SetComponentTickEnabled(false);

	UQRPostGuardAI* AI = NewObject<UQRPostGuardAI>(Guard);
	AI->Post           = Post;
	AI->RoundCm        = Round;
	AI->Number         = Nth;
	AI->Many           = OutOf;
	AI->TargetLocation = bComing ? Middle + FVector(X, Y, 0.0f) : At;
	AI->CampOrigin     = Post;
	// Nobody's raid: their camp gave them up when they left, so it is not told
	// of losses.
	AI->SourceCampId   = FName(TEXT("RemnantSite"));
	AI->SourceCamp     = nullptr;
	AI->RegisterComponent();
	// They send better people the longer it goes on.
	AI->ApplyExperienceTier(Clock.Times >= 3 ? EQRRaidExperienceTier::Veteran : EQRRaidExperienceTier::Competent);
	AI->Serves = HolderCamp;
	bool bLed = bComing || bBossGone;
	for (const TWeakObjectPtr<AQRNPCActor>& One : Guards)
	{
		const UQRPostGuardAI* Other = One.IsValid() ? One->FindComponentByClass<UQRPostGuardAI>() : nullptr;
		bLed |= Other && Other->bCommands;
	}
	if (!bLed)
	{
		AI->TakeCommand();
		Guard->DisplayName = FText::FromString(FString(TEXT("Commander of ")) + (HolderName.IsEmpty() ? FString(TEXT("the capital")) : HolderName));
	}
	TWeakObjectPtr<AQRRemnantSite> WeakThis(this);
	const bool bCommands = AI->bCommands;
	AI->GaveUp = [WeakThis, bCommands, bComing]()
	{
		AQRRemnantSite* Self = WeakThis.Get();
		if (!Self) return;
		int32& Left = bComing ? Self->Party : Self->GuardsLeft;
		Left = FMath::Max(0, Left - 1);
		Self->bBossGone |= bCommands;
	};
	if (!bComing) AI->MarchSpeed = QROutpost::StrollCmS;
	AI->RetreatHealthFrac = 0.0f;
	// The capital's people keep the Director's word, until somebody shoots.
	AI->bPeaceful = HolderCamp == FName(QRRemnantHeld::CapitalCamp) && AQRFactionCamp::CapitalAtPeace(this);
	AI->Crossed = [](AActor* By)
	{
		AQRFactionCamp* Home = By && By->IsA<AQRCharacter>() ? AQRFactionCamp::Garrison(By) : nullptr;
		if (Home) Home->BreakTerms();
	};
	Guards.Add(Guard);
}

// The last of a garrison has fallen.
void AQRRemnantSite::DrivenOut()
{
	const FString Whose = HolderName;
	Note(QRRemnant::ETally::Cleared);
	SetHold(QRRemnant::EHold::Cleared);
	TellAll(FString::Printf(TEXT("%s: %s is driven out. Search it and leave, set up a relay in the middle, or cut its heart out with a torch. They will want it back in a few days."),
		*GetSiteName(), Whose.IsEmpty() ? TEXT("whoever held it") : *Whose));
	const AQRGameMode* Mode = Game();
	if (Mode && Mode->ColonyState) Mode->ColonyState->ApplyColonyMoraleEvent(4.0f);
	WordGetsRound(QRRemnant::EDeed::DroveOut);
	const uint32 Dice = QRRemnant::Mix(Seed, 977u);
	if (UQRCaptiveDirector* Captives = QRCaptive::SiteHasOne(Dice) ? UQRCaptiveDirector::Get(this) : nullptr)
		Captives->SetFree(GetActorLocation() + FVector(0.0, 700.0, 0.0), 1, Dice);
}

// The clock ran out: people of a camp are at the site.
void AQRRemnantSite::SomebodyComes()
{
	using namespace QRRemnant;
	AQRFactionCamp* Camp = FindCamp(HolderCamp);
	if (!Camp || !Camp->Sim || Camp->HasFallen() || Camp->OnTerms() || Spare(Camp->Sim->State.Population) <= 0) Camp = WhoWants();
	if (!Camp) { Wind(Clock, Seed, GetHold(), bRelayCore); return; }
	const int32 People = Spare(Camp->Sim->State.Population);
	Camp->Sim->State.Population -= People;
	Camp->Sim->State.MilitaryStrength = FMath::Max(0, Camp->Sim->State.MilitaryStrength - People);
	HolderCamp = Camp->Sim->CampId;
	HolderName = QRRemnantHeld::NameOf(*Camp);
	if (GetHold() != EHold::Claimed && NearestCm() > QROutpost::LeaveCm) { SettleIn(People); return; }
	Party = People;
	PartyFor = Taking = 0.0f;
	bPartyHere = true;
	const FString Line = FString::Printf(TEXT("%s has come for %s, %d of them, from the %s."), *QRRemnantHeld::Begins(HolderName),
		*GetSiteName(), People, QRRemnantHeld::DirectionOf(GetActorLocation(), Camp->GetActorLocation()));
	if (GetHold() == EHold::Claimed) TellAll(Line + TEXT(" Stand by the relay, or it is lost."));
	else TellNear(Line);
	ForceNetUpdate();
}

void AQRRemnantSite::TendParty(float Hours, float Seconds, double NearCm)
{
	using namespace QRRemnant;
	PartyFor += Hours;
	CountGuards(Party);
	if (Party <= 0) { PartyOver(true); return; }
	if (NearCm > QROutpost::LeaveCm) CallGuardsIn();
	else if (NearCm < QROutpost::SeeCm && Guards.Num() < Party) PostGuard(Guards.Num(), Party, true);

	TArray<AQRCharacter*> Ours;
	PlayersWithin(HoldOutCm, Ours);
	bool bTheirs = Guards.IsEmpty();   // nobody watches: they simply walk in
	for (const TWeakObjectPtr<AQRNPCActor>& Entry : Guards)
		bTheirs = bTheirs || (Entry.IsValid() && FVector::Dist2D(Entry->GetActorLocation(), GetActorLocation()) < QRRemnantHeld::ThereCm + 700.0);
	// Whoever we posted there keeps the door (UQRStoryDirector::TickRoot).
	Taking = !Ours.IsEmpty() || Kept > 0 ? 0.0f : bTheirs ? Taking + Seconds : Taking;
	if (Taking >= HoldOutSeconds) SettleIn(Party);
	else if (PartyFor > PartyGivesUp) PartyOver(false);
}

void AQRRemnantSite::SettleIn(int32 People)
{
	using namespace QRRemnant;
	const EHold Was = GetHold();
	GuardsLeft = GuardsFull = FMath::Clamp(People, 1, MostGuards);
	const bool bParts = bRelayCore || bRelayStabilizer;
	SetHold(Was == EHold::Unoccupied ? EHold::Occupied : EHold::Reclaimed);
	const FString Whose = QRRemnantHeld::Begins(HolderName);
	if (Was == EHold::Claimed) TellAll(FString::Printf(TEXT("%s has taken %s. Your relay there is gone%s. While they hold it their raids are bigger."),
		*Whose, *GetSiteName(), bParts ? TEXT(", with what you had set into it") : TEXT("")));
	else if (Visited > 0) TellAll(FString::Printf(TEXT("Smoke stands over %s: %s has moved in%s."), *GetSiteName(), *HolderName,
		Was == EHold::Cleared ? TEXT(" again") : TEXT("")));
	const AQRGameMode* Mode = Game();
	if (Was == EHold::Claimed && Mode && Mode->ColonyState) Mode->ColonyState->ApplyColonyMoraleEvent(-4.0f);
}

void AQRRemnantSite::PartyOver(bool bBeaten)
{
	using namespace QRRemnant;
	const AQRGameMode* Mode = Game();
	AQRFactionCamp* Camp = FindCamp(HolderCamp);
	if (!bBeaten)
	{
		if (Camp && Camp->Sim)
		{
			Camp->Sim->State.Population += Party;
			Camp->Sim->State.MilitaryStrength += Party;
		}
		CallGuardsIn();
	}
	else if (Camp && Camp->Sim) Camp->Sim->ModifyHostility(CampMinds[int32(EDeed::DroveOut)] * 0.5f);
	const bool bRelay = GetHold() == EHold::Claimed;
	const FString Whose = QRRemnantHeld::Begins(HolderName);
	TellAll(bBeaten ? FString::Printf(TEXT("%s lost the fight for %s.%s"), *Whose, *GetSiteName(), bRelay ? TEXT(" Your relay runs on.") : TEXT(""))
		: FString::Printf(TEXT("%s has turned back from %s."), *Whose, *GetSiteName()));
	if (bBeaten && Mode && Mode->ColonyState) Mode->ColonyState->ApplyColonyMoraleEvent(3.0f);
	Party = 0;
	bPartyHere = false;
	PartyFor = Taking = 0.0f;
	Wind(Clock, Seed, GetHold(), bRelayCore);
	ForceNetUpdate();
}

// The papers name the other sites, roughly: a ring on the reader's map for
// each that is not on it yet. Returns how many.
int32 AQRRemnantSite::RingOthers(const AQRCharacter& Reader) const
{
	UQRMapDirector* Maps = UQRMapDirector::Get(this);
	const AQRGameMode* Mode = Game();
	if (!Maps || !Mode || UQRMapDirector::PlayableRadiusM(this) <= 0.0) return 0;
	UQRMapDirector::FSheet& Sheet = Maps->SheetOf(&Reader);
	TArray<AQRRemnantSite*> Sites;
	All(GetWorld(), Sites);
	int32 Rings = 0;
	for (const AQRRemnantSite* Site : Sites)
	{
		const FVector At = Site->GetActorLocation() / 100.0;
		FQRMapMark Ring;
		Ring.Id = QRMap::MarkId(QRMap::EMark::Remnant, At.X, At.Y);
		if (Sheet.Marks.ContainsByPredicate([&Ring](const FQRMapMark& M) { return M.Id == Ring.Id; })) continue;
		QRRemnant::FRng Dice(QRRemnant::Mix(Site->GetSeed(), 77u));
		const double Turn = double(Dice.Range(0.0f, 6.2831853f)), Off = double(Dice.Range(0.2f, 0.7f)) * QRRemnantHeld::ListedM;
		Ring.Kind = static_cast<uint8>(QRMap::EMark::Remnant);
		Ring.Flags = QRMap::Rumour;
		Ring.X = float(At.X + FMath::Cos(Turn) * Off);
		Ring.Y = float(At.Y + FMath::Sin(Turn) * Off);
		Ring.RadiusM = float(QRRemnantHeld::ListedM);
		Ring.Day = Mode->DayNumber;
		if (QRMapNote::Put(Sheet, Ring)) ++Rings;
	}
	if (Rings > 0) QRMapNote::Send(Reader, Sheet);
	return Rings;
}

// ── The relay ───────────────────────────────────────────────────

bool AQRRemnantSite::RelaySpot(FVector& OutLocal) const
{
	const QRRemnant::FPlan* P = Plan.Get();
	if (!P || Ground.Num() <= P->FootCount) return false;
	const double Away = P->BodyReach + QRRemnant::RelayOut;
	OutLocal = FVector(Away * QRRemnant::Cos(QRRemnant::RelayTurn), Away * QRRemnant::Sin(QRRemnant::RelayTurn), GroundAt(P->FootCount));
	return true;
}

bool AQRRemnantSite::NearRelay(const AQRCharacter& By) const
{
	FVector At;
	return (bPapers || GetHold() == QRRemnant::EHold::Claimed) && RelaySpot(At)
		&& FVector::Dist(Local(By.GetPawnViewLocation()), At + FVector(0.0, 0.0, 60.0)) <= QRRemnant::ReachCm;
}

AQRRemnantSite::FOffer AQRRemnantSite::RelayOffer(const AQRCharacter& By) const
{
	using namespace QRRemnant;
	const FString Gap = TEXT("   /   ");
	const auto Offer = [](EJob What, const FString& Text) { FOffer Mine; Mine.Job = What; Mine.Text = Text; return Mine; };
	const auto Carries = [&By](const char* Id) { return By.Inventory && By.Inventory->CountItem(QRRemnantHeld::Named(Id)) > 0; };
	if (bPapers) return Offer(EJob::Papers, TEXT("Go through the chest") + Gap + TEXT("papers of ") + (HolderName.IsEmpty() ? FString(TEXT("the garrison")) : HolderName));
	if (Tray > 0) return Offer(EJob::Tray, FString::Printf(TEXT("Empty the relay's tray%s%d waiting"), *Gap, int32(Tray)));
	if (By.bIsCrouched && bRelayCore) return Offer(EJob::Core, TEXT("Take the power core out of the relay"));
	if (By.bIsCrouched && bRelayStabilizer) return Offer(EJob::Steady, TEXT("Take the stabilizer out of the relay"));
	FOffer Wanted;
	if (PartOffer(By, Wanted)) return Wanted;
	// What would work against the part in it is not offered.
	if (!By.bIsCrouched && !bRelayCore && Carries(CoreItem) && GetRootPart() != QRRoot::EWay::Quiet)
		return Offer(EJob::Core, TEXT("Set the power core into the relay") + Gap + TEXT("twice as much, but the site stays warm and people come sooner"));
	if (!By.bIsCrouched && !bRelayStabilizer && Carries(SteadyItem) && GetRootPart() != QRRoot::EWay::Provoke)
		return Offer(EJob::Steady, TEXT("Set the stabilizer into the relay") + Gap + TEXT("the site can no longer run away with itself"));
	FOffer Out;
	const float Share = QRRoot::RelayShare(GetSettled());
	Out.Text = Share <= 0.0f ? FString(TEXT("Relay: nothing left to listen to"))
		: FString::Printf(TEXT("Relay: %d Remnant research a day, the tray is empty"), FMath::RoundToInt32(RelayPoints * Share * (bRelayCore ? CoreShare : 1.0f)));
	if (!Wanted.Text.IsEmpty()) Out.Text += Gap + Wanted.Text;
	if (PartyIn > 0) Out.Text += Gap + FString::Printf(TEXT("they come in about %d h"), int32(PartyIn));
	if (bRelayCore || bRelayStabilizer) Out.Text += Gap + TEXT("crouch to take out what is in it");
	return Out;
}

// At the thing in the middle. False when there is nothing to say about it.
bool AQRRemnantSite::HoldOffer(const AQRCharacter& By, FOffer& Out) const
{
	using namespace QRRemnant;
	const EWake W = GetWake();
	const EHold H = GetHold();
	if (W == EWake::Dead || bBurning) return false;
	const FString Gap = TEXT("   /   ");
	const UQRItemInstance* Held = By.Inventory ? By.Inventory->HandSlot.Get() : nullptr;
	if (Held && Held->Definition && Held->Definition->ItemId == QRRemnantHeld::Named(BurnTool))
	{
		Out.Job = EJob::Burn;
		Out.Text = TEXT("Cut the heart out of the") + GetSiteName().Mid(3) + Gap + TEXT("it will blow up, and nobody can use it again");
		return true;
	}
	if (H == EHold::Claimed || W == EWake::Overclock) return false;
	if (Garrisoned(H) || bPartyHere) { Out.Text = TEXT("no relay here while they hold it"); return true; }
	if (QRRoot::RelayShare(GetSettled()) <= 0.0f) { Out.Text = TEXT("a relay would have nothing to listen to"); return true; }
	if (Gauge == 0) { Out.Text = TEXT("Remnant Site Analysis would show how to listen in on it"); return true; }
	TArray<FString> Missing;
	for (const FCost& C : RelayCost)
		if (!By.Inventory || By.Inventory->CountItem(QRRemnantHeld::Named(C.Item)) < C.Count) Missing.Add(QRRemnantHeld::Amount(C));
	if (Missing.IsEmpty())
	{
		Out.Job = EJob::Relay;
		Out.Text = FString::Printf(TEXT("Set up a relay here%s%d Remnant research a day, and other camps will want it"), *Gap, FMath::RoundToInt32(RelayPoints));
	}
	else Out.Text = TEXT("a relay here still needs ") + FString::Join(Missing, TEXT(", "));
	return true;
}

void AQRRemnantSite::SetUpRelay(AQRCharacter& By)
{
	using namespace QRRemnant;
	if (Garrisoned(GetHold()) || GetHold() == EHold::Claimed || bPartyHere || Machine.State == EWake::Dead || Machine.State == EWake::Overclock) return;
	for (const FCost& C : RelayCost)
		if (By.Inventory->CountItem(QRRemnantHeld::Named(C.Item)) < C.Count)
		{
			By.NotifyHUD(NSLOCTEXT("QR", "RemnantRelayParts", "You no longer have all the parts for it."), EQRNote::Refused);
			return;
		}
	for (const FCost& C : RelayCost) By.Inventory->TryRemoveItem(QRRemnantHeld::Named(C.Item), C.Count);
	if (bPapers) FinishHold(By, EJob::Papers);   // the relay goes where the chest stood
	Note(ETally::Claimed);
	SetHold(EHold::Claimed);
	TellAll(FString::Printf(TEXT("Your relay runs at %s. It sends %d Remnant research a day, leaves something in its tray, and tells you how the site is. Other camps will come for it."),
		*GetSiteName(), FMath::RoundToInt32(RelayPoints)));
	WordGetsRound(EDeed::Claimed);
	// The ground round it is on everybody's map now.
	UQRMapDirector* Maps = UQRMapDirector::Get(this);
	if (!Maps) return;
	const FVector At = GetActorLocation() / 100.0;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		const AQRCharacter* Person = PC ? Cast<AQRCharacter>(PC->GetPawn()) : nullptr;
		if (!Person) continue;
		std::vector<QRMap::FBlockKey> Touched;
		Maps->SheetOf(Person).Ground.Reveal(At.X, At.Y, double(RelayMapM), false, &Touched);
		if (UQRMapComponent* Link = UQRMapComponent::For(Person)) Link->Owe(Touched);
	}
}

void AQRRemnantSite::TendRelay(float Hours)
{
	using namespace QRRemnant;
	Hours *= QRRoot::RelayShare(GetSettled());
	if (Hours <= 0.0f) return;
	int Waiting = Tray;
	FillTray(Waiting, TrayInto, Hours);
	if (Waiting != Tray) { Tray = static_cast<uint8>(Waiting); OnRep_Look(); }
	const AQRGameMode* Mode = Game();
	PointsOwed += RelayPoints * (bRelayCore ? CoreShare : 1.0f) * Hours / 24.0f;
	if (PointsOwed < 1.0f || !Mode || !Mode->Research) return;
	const float Whole = FMath::FloorToFloat(PointsOwed);
	PointsOwed -= Whole;
	Mode->Research->AddResearchPoints(Whole, EQRResearchFamily::Remnant);
}

void AQRRemnantSite::FinishHold(AQRCharacter& By, QRRemnant::EJob What)
{
	using namespace QRRemnant;
	const bool bOurs = GetHold() == EHold::Claimed;
	const auto Fit = [&](bool& bIn, const char* Id, const TCHAR* Now, const TCHAR* Out)
	{
		if (!bOurs) return;
		if (bIn) Give(By, QRRemnantHeld::Named(Id), 1);
		else if (!By.Inventory->TryRemoveItem(QRRemnantHeld::Named(Id), 1)) return;
		bIn = !bIn;
		By.NotifyHUD(FText::FromString(bIn ? Now : Out), EQRNote::Good);
		OnRep_Look();
		ForceNetUpdate();
	};
	switch (What)
	{
	case EJob::Relay: SetUpRelay(By); break;
	case EJob::Burn: CutHeart(By); break;
	case EJob::Part: FitPart(By); break;
	case EJob::Start: if (UQRStoryDirector* Told = Story()) Told->BeginRoot(*this, By); break;
	case EJob::Answer: if (UQRStoryDirector* Told = Story()) Told->AnswerRoot(*this, By); break;
	case EJob::Core:
		Fit(bRelayCore, CoreItem, TEXT("The core hums. The relay gives twice as much now, and the site under it is warm."), TEXT("The core is out. The relay runs on its cells again."));
		break;
	case EJob::Steady:
		Fit(bRelayStabilizer, SteadyItem, TEXT("The stabilizer holds. This site will not run away with itself."), TEXT("The stabilizer is out. The site is left to itself again."));
		if (bOurs && bRelayStabilizer)
		{
			// Once a site: it comes out again for nothing.
			if (!Tally.IsValidIndex(int32(ETally::Steadied)) || Tally[int32(ETally::Steadied)] == 0)
			{
				Note(ETally::Steadied);
				Note(ETally::Quieted);
			}
			if (Settle(Machine, Of(GetDesign()))) Changed(ECause::Itself);
		}
		break;
	case EJob::Tray:
	{
		if (!bOurs || Tray == 0) break;
		const FCost& C = TrayGives[int32(GetDesign())];
		const int32 Count = C.Count * int32(Tray) * (bRelayCore ? int32(CoreShare) : 1);
		if (!Give(By, QRRemnantHeld::Named(C.Item), Count)) break;
		Tray = 0;
		TrayInto = 0.0f;
		OnRep_Look();
		ForceNetUpdate();
		By.NotifyHUD(FText::FromString(FString::Printf(TEXT("Taken from the relay's tray: %d %s."), Count, *QRRemnantHeld::ItemName(C.Item))), EQRNote::Good);
		break;
	}
	case EJob::Papers:
	{
		if (!bPapers) break;
		bPapers = false;
		Note(ETally::Papers);
		TArray<FString> Got;
		for (const FCost& C : PapersGive)
			if (Give(By, QRRemnantHeld::Named(C.Item), C.Count)) Got.Add(QRRemnantHeld::Amount(C));
		OnRep_Look();
		ForceNetUpdate();
		const int32 Rings = RingOthers(By);
		By.NotifyHUD(FText::FromString(FString(Rings > 0 ? TEXT("Orders, and a list of the other sites with rough directions: they are ringed on your map. Taken: ")
			: TEXT("Orders, and a list of sites you know already. Taken: ")) + FString::Join(Got, TEXT(", ")) + TEXT(".")), EQRNote::Good);
		break;
	}
	default: break;
	}
}

// ── Its heart cut out ──────────────────────────────────────────────

void AQRRemnantSite::CutHeart(AQRCharacter& By)
{
	using namespace QRRemnant;
	if (Machine.State == EWake::Dead || bBurning) return;
	LetGo(false);
	const AQRGameMode* Mode = Game();
	if (Mode && Mode->Research) Mode->Research->AddResearchPoints(BurnPoints, EQRResearchFamily::Remnant);
	bBurning = true;
	Machine.State = EWake::Overclock;
	Machine.Level = 100.0f;
	Machine.OverLeft = BurnRun;
	Changed(ECause::Burned);
	By.NotifyHUD(FText::FromString(FString::Printf(TEXT("The heart is cut, and for a moment you saw how it hangs together (+%d Remnant research). Now run."),
		FMath::RoundToInt32(BurnPoints))), EQRNote::Good);
	TellNear(FString::Printf(TEXT("%s will blow up in %d seconds. Get at least %d m away."), *GetSiteName(), FMath::RoundToInt32(BurnRun), FMath::CeilToInt32(BlastCm / 100.0f)));
}

void AQRRemnantSite::BlowUp()
{
	using namespace QRRemnant;
	bBurning = false;
	const FVector Middle = GetActorLocation();
	Machine = FMachine();
	Machine.State = EWake::Dead;
	const FString Whose = HolderName;
	const bool bTheirs = Garrisoned(GetHold());
	Note(ETally::Burned);
	SetHold(EHold::Burned);
	Changed(ECause::Burned);

	// People and animals near it, whoever they are.
	TArray<FOverlapResult> Near;
	FCollisionObjectQueryParams Kinds;
	Kinds.AddObjectTypesToQuery(ECC_Pawn);
	Kinds.AddObjectTypesToQuery(ECC_WorldDynamic);
	GetWorld()->OverlapMultiByObjectType(Near, Middle, FQuat::Identity, Kinds, FCollisionShape::MakeSphere(BlastCm),
		FCollisionQueryParams(SCENE_QUERY_STAT(QRRemnantBlast), false, this));
	TSet<AActor*> Struck;
	for (const FOverlapResult& Hit : Near)
	{
		AActor* Who = Hit.GetActor();
		if (!Who || Who == this || Struck.Contains(Who)) continue;
		Struck.Add(Who);
		const float Harm = BlastAt(float(FVector::Dist(Who->GetActorLocation(), Middle)));
		if (Harm <= 0.0f) continue;
		if (UQRSurvivalComponent* Life = Who->FindComponentByClass<UQRSurvivalComponent>()) Life->ApplyDamage(Harm, EQRInjuryType::Burn, this);
		else if (Who->IsA<APawn>()) Who->TakeDamage(Harm, FDamageEvent(), nullptr, this);
	}
	TellAll(FString::Printf(TEXT("A light, then the ground shakes: %s is gone.%s Nobody can use it any more. The other sites have grown restless."), *GetSiteName(),
		bTheirs ? *(TEXT(" ") + QRRemnantHeld::Begins(Whose) + TEXT(" has nothing left to hold there.")) : TEXT("")));
	WordGetsRound(EDeed::Burned);
}

// ── What stands there ──────────────────────────────────────────────

void AQRRemnantSite::ShowHold()
{
	using namespace QRRemnant;
	const FPlan* P = Plan.Get();
	FVector Relay;
	if (!bStanding || !P || Raised < P->StoneCount || !RelaySpot(Relay)) return;
	const EHold H = GetHold();
	const int32 Now = int32(H) | (bPapers ? 16 : 0) | (bRelayCore ? 32 : 0) | (bRelayStabilizer ? 64 : 0) | (Tray > 0 ? 128 : 0)
		| (int32(RootPart) << 8);
	if (Now == HoldShown) return;
	HoldShown = Now;
	for (const TObjectPtr<UStaticMeshComponent>& Part : HoldParts) if (Part) Part->DestroyComponent();
	HoldParts.Reset();
	if (HoldLight) HoldLight->DestroyComponent();
	HoldLight = nullptr;

	const auto Put = [this](const TCHAR* Path, const FVector& Foot, double Yaw, double LongestCm, bool bSolid)
	{
		if (UStaticMeshComponent* Part = QRRemnantHeld::Stand(*this, Path, Foot, Yaw, LongestCm, bSolid)) HoldParts.Add(Part);
	};
	const auto OnGround = [this](double X, double Y)
	{
		const FVector At = GetActorTransform().TransformPositionNoScale(FVector(X, Y, 0.0));
		double Z = At.Z;
		GroundUnder(At.X, At.Y, Z);
		return Local(FVector(At.X, At.Y, Z));
	};
	const double Turned = RelayTurn;
	if (bPapers) Put(TEXT("/Game/Construction_VOL1/Meshes/SM_Crate_01a"), Relay, Turned, 78.0, true);
	if (Garrisoned(H))
	{
		// Their flag on both sides of the way in, and something to stand behind.
		const double Gate = P->Edge + 160.0;
		Put(TEXT("/Game/Meshes/Vanguard/SM_VAN_PRP_Banner"), OnGround(Gate, 330.0), 0.0, 320.0, false);
		Put(TEXT("/Game/Meshes/Vanguard/SM_VAN_PRP_Banner"), OnGround(Gate, -330.0), 0.0, 320.0, false);
		Put(TEXT("/Game/Meshes/Vanguard/SM_VAN_PRP_Barricade"), OnGround(Gate + 90.0, 620.0), 90.0, 220.0, true);
		Put(TEXT("/Game/Meshes/Vanguard/SM_VAN_PRP_Barricade"), OnGround(Gate + 90.0, -620.0), 90.0, 220.0, true);
	}
	else if (H == EHold::Claimed)
	{
		// A box, a screen on it, a mast beside it. What is in it lies on top.
		const FVector Back = FRotator(0.0, Turned, 0.0).Vector(), Side(-Back.Y, Back.X, 0.0);
		Put(TEXT("/Game/DeepWaterStation/Meshes/SM_Container02"), Relay, Turned + 90.0, 105.0, true);
		Put(TEXT("/Game/DeepWaterStation/Meshes/SM_Terminal01"), Relay + Side * 88.0, Turned + 180.0, 120.0, true);
		Put(TEXT("/Game/ModularSciFiStation/Environment/Props/Radar/SM_antenna_01"), Relay + Back * 65.0 - Side * 60.0, 0.0, 430.0, false);
		if (bRelayCore) Put(TEXT("/Game/Meshes/Remnant/SM_REM_ART_PowerCell"), Relay - Side * 85.0, Turned, 44.0, false);
		if (bRelayStabilizer) Put(TEXT("/Game/Meshes/Handheld/SM_TEC_REMNANT_MODULE"), Relay - Side * 85.0 - Back * 50.0, Turned, 38.0, false);
		// The part for the last undertaking: a Data Core, or its mesh for the others.
		if (RootPart != 0) Put(TEXT("/Game/Meshes/Handheld/SM_TEC_DATA_CORE"), Relay - Side * 85.0 + Back * 48.0, Turned, 36.0, false);
		if (Tray > 0) Put(TEXT("/Game/Meshes/Remnant/SM_REM_ART_DataShard"), Relay - Back * 78.0, Turned, 26.0, false);
		if (GetNetMode() == NM_DedicatedServer) return;
		HoldLight = NewObject<UPointLightComponent>(this);
		HoldLight->SetupAttachment(GetRootComponent());
		HoldLight->SetRelativeLocation(Relay + FVector(0.0, 0.0, 190.0));
		HoldLight->SetIntensity(bRelayCore ? 2600.0f : 1300.0f);
		HoldLight->SetAttenuationRadius(900.0f);
		HoldLight->SetLightColor(Tray > 0 ? FLinearColor(0.45f, 1.0f, 0.5f) : FLinearColor(1.0f, 0.78f, 0.45f));
		HoldLight->SetCastShadows(false);
		HoldLight->RegisterComponent();
	}
}

// For play tests: whoever would come for it comes now.
void AQRRemnantSite::SendParty()
{
	if (HasAuthority() && Party == 0 && !QRRemnant::Garrisoned(GetHold()) && GetHold() != QRRemnant::EHold::Burned) SomebodyComes();
}
