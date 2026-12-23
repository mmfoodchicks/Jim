#include "QRFactionCamp.h"
#include "QRArrowEffects.h"
#include "QRCampLife.h"
#include "QRCreedRules.h"
#include "QRCampEnvoy.h"
#include "QRCampHomeRules.h"
#include "QRCampPeople.h"
#include "QRCampSimComponent.h"
#include "QRCharacter.h"
#include "QRColonyStateComponent.h"
#include "QRDefenceDirector.h"
#include "QRDefencePiece.h"
#include "QRDifficultyRules.h"
#include "QRGameState.h"
#include "QRGameplayTags.h"
#include "QRInventoryComponent.h"
#include "QRLegacyDirector.h"
#include "QRLegacyRules.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMapRules.h"
#include "QRMissionDirector.h"
#include "QRNPCBrainComponent.h"
#include "QREscapeCraft.h"
#include "QRPowerPiece.h"
#include "QRSaveSnapshotLibrary.h"
#include "QRSaveTypes.h"
#include "QRSurvivalComponent.h"
#include "QRWorldGenSubsystem.h"
#include "QRLeaderComponent.h"
#include "QRFactionComponent.h"
#include "QRNPCActor.h"
#include "QRRaidPartyAI.h"
#include "QRRaidRules.h"
#include "QRRemnantSite.h"
#include "QRStoryDirector.h"
#include "QRCivilianReactionComponent.h"
#include "QRNPCMovement.h"
#include "QRGameMode.h"
#include "QRVanguardColony.h"
#include "NavigationInvokerComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"


namespace QRCampGate
{
	// Somebody walks out to the edge of the camp when a player comes this
	// close, and goes back in when everybody has left.
	constexpr double NearCm  = 30000.0;
	constexpr double LeaveCm = 40000.0;
	// Never in plain sight: a person the camp called in stays until then.
	constexpr double UnseenCm = 6000.0;
	// A site this close to the camp is the camp's own.
	constexpr double SiteCm  = 20000.0;

	constexpr int32 WhyBit(QRCamp::Why Reason) { return 1 << static_cast<int32>(Reason); }
}


AQRFactionCamp::AQRFactionCamp()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	AreaSphere = CreateDefaultSubobject<USphereComponent>(TEXT("AreaSphere"));
	SetRootComponent(AreaSphere);
	AreaSphere->InitSphereRadius(800.0f);
	AreaSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	AreaSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	AreaSphere->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	CampMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CampMesh"));
	CampMesh->SetupAttachment(AreaSphere);
	CampMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	// Visible default — camps rendered as nothing (invisible sphere with
	// a sim ticking inside it).
	static ConstructorHelpers::FObjectFinder<UStaticMesh> DefaultOutpost(
		TEXT("/Game/Meshes/Vanguard/SM_VAN_OUT_ForwardPost"));
	if (DefaultOutpost.Succeeded())
	{
		CampMesh->SetStaticMesh(DefaultOutpost.Object);
		const float MaxExtent = DefaultOutpost.Object->GetBounds().BoxExtent.GetMax();
		if (MaxExtent > 1.0f)
		{
			CampMesh->SetRelativeScale3D(FVector(800.0f / MaxExtent)); // ~16 m outpost
		}
	}

	Sim     = CreateDefaultSubobject<UQRCampSimComponent>(TEXT("Sim"));
	Folk    = CreateDefaultSubobject<UQRCampPeople>(TEXT("People"));
	Leader  = CreateDefaultSubobject<UQRLeaderComponent>(TEXT("Leader"));
	Faction = CreateDefaultSubobject<UQRFactionComponent>(TEXT("Faction"));

	// Their stall: no weight or room to speak of, and nothing goes off on it
	// (it is cleared every morning).
	Goods = CreateDefaultSubobject<UQRInventoryComponent>(TEXT("Goods"));
	Goods->MaxSlots = Goods->BaseSlots = 240;
	Goods->InventoryGridW = 12;
	Goods->InventoryGridH = 20;
	Goods->MaxCarryWeightKg = Goods->BaseCarryWeightKg = 100000.0f;
	Goods->MaxVolumeLiters  = Goods->BaseVolumeLiters  = 100000.0f;
	Goods->PrimaryComponentTick.bCanEverTick = false;

	RaiderClass = AQRNPCActor::StaticClass();
	DisplayName = FText::FromString(TEXT("Enemy Camp"));
}


void AQRFactionCamp::EndPlay(const EEndPlayReason::Type Reason)
{
	// A camp that is taken away (UQRLegacyDirector::Restore) leaves nobody at its gate.
	if (Reason == EEndPlayReason::Destroyed && HasAuthority() && IsValid(Envoy)) Envoy->Destroy();
	Envoy = nullptr;
	Super::EndPlay(Reason);
}


void AQRFactionCamp::BeginPlay()
{
	Super::BeginPlay();
	if (Sim)
	{
		Sim->OnRaidLaunched.AddDynamic(this, &AQRFactionCamp::HandleRaidLaunched);
		Sim->OnRaidArrived.AddDynamic(this, &AQRFactionCamp::HandleRaidArrived);
		Sim->OnRaidEnded.AddDynamic(this, &AQRFactionCamp::HandleRaidEnded);
	}
	if (HasAuthority())
	{
		SettleKind();
		if (Faction)
		{
			const float Start = RestingTrust();
			Faction->OnStanceChanged.AddDynamic(this, &AQRFactionCamp::HandleStance);
			Faction->InitRelation(QRGameplayTags::Faction_Player, UQRFactionComponent::StanceFor(Start), Start);
			LastStance = Stance();
		}
	}
	SettleName();
}


void AQRFactionCamp::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRFactionCamp, KindId);
	DOREPLIFETIME(AQRFactionCamp, Founder);
	DOREPLIFETIME(AQRFactionCamp, LeftOver);
	DOREPLIFETIME(AQRFactionCamp, Larder);
	DOREPLIFETIME(AQRFactionCamp, ImrieFate);
	DOREPLIFETIME(AQRFactionCamp, bStoodDown);
}


// ─── The camp as a neighbour ────────────────────────────────────────

void AQRFactionCamp::SettleKind()
{
	if (PlacedKind >= 0)
	{
		KindId = static_cast<uint8>(FMath::Min(PlacedKind, static_cast<int32>(QRCamp::Kind::Count) - 1));
		return;
	}
	// A camp put in a level by hand has no site: its name picks the place.
	int32 Place = static_cast<int32>(GetTypeHash(GetName()) % 8u);
	uint32 Seed = 0;
	const UWorld* W = GetWorld();
	if (const UQRWorldGenSubsystem* Grid = W ? W->GetSubsystem<UQRWorldGenSubsystem>() : nullptr)
	{
		Seed = static_cast<uint32>(Grid->WorldSeed);
		double Best = FMath::Square(QRCampGate::SiteCm);
		int32 Site = 0;
		for (const FQRPOIPlacement& P : Grid->GetPOIs())
		{
			const bool bCapital = P.ArchetypeId == TEXT("ConcordatCapital");
			if (!bCapital && P.ArchetypeId != TEXT("FactionSatellite")) continue;
			const double Far = FVector::DistSquared2D(P.WorldLocation, GetActorLocation());
			if (Far < Best)
			{
				if (bCapital)
				{
					KindId = static_cast<uint8>(QRCamp::Kind::Concordat);
					return;
				}
				Best  = Far;
				Place = Site;
			}
			if (!bCapital) ++Site;
		}
	}
	KindId = static_cast<uint8>(QRCamp::Deal(Place, Seed));
}


void AQRFactionCamp::SettleName()
{
	// Only over the working names; the garrison and a camp named in a level keep theirs.
	const FString Now = DisplayName.ToString();
	if (!Now.StartsWith(TEXT("Camp_")) && Now != TEXT("Enemy Camp")) return;
	if (Kind() == QRCamp::Kind::Concordat)
	{
		DisplayName = NSLOCTEXT("QR", "ConcordatGarrison", "the Concordat Garrison");
		return;
	}
	const FVector At = GetActorLocation();
	const FText Side = FText::FromString(ANSI_TO_TCHAR(QRMap::Compass(QRMap::BearingDeg(QRMap::EastOf(At.X), QRMap::NorthOf(At.Y)))));
	DisplayName = IsOurOwn()
		? FText::Format(NSLOCTEXT("QR", "OwnCampName", "{0}'s camp in the {1}"), FText::FromString(Founder), Side)
		: FText::Format(NSLOCTEXT("QR", "CampName", "the {0} in the {1}"), FText::FromString(ANSI_TO_TCHAR(QRCamp::Of(Kind()).Name)), Side);
}


FString AQRFactionCamp::Greeting() const
{
	const QRCamp::KindRow& Row = QRCamp::Of(Kind());
	const bool bSour = Stance() == EQRFactionStance::Hostile, bFriend = OnGoodTerms();
	if (!IsOurOwn()) return ANSI_TO_TCHAR(bSour ? Row.Sour : bFriend ? Row.Friend : Row.Hello);
	return ANSI_TO_TCHAR(bSour ? QRLegacy::GateSour : bFriend ? QRLegacy::GateFriend : QRLegacy::GateHello);
}


FString AQRFactionCamp::WhoTheyAre() const
{
	if (!IsOurOwn()) return ANSI_TO_TCHAR(QRCamp::Of(Kind()).Who);
	return FString::Printf(TEXT("You know who we are. We went because %s. Here we do it our own way. If you want us back, we would have to see %s."),
		ANSI_TO_TCHAR(QRLegacy::WasMatter(LeftOver)), ANSI_TO_TCHAR(QRLegacy::Wanted(LeftOver)));
}


float AQRFactionCamp::RestingTrust() const
{
	if (!IsOurOwn()) return QRCamp::Of(Kind()).Trust;
	const AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	return QRLegacy::RestingTrust(PartingTrust, GM ? (GM->GetTotalGameHours() - LeftAtHour) / 24.0 : 0.0);
}


void AQRFactionCamp::OnRep_KindId()
{
	// A guest worked the name out of the default kind if that came first.
	if (!HasAuthority()) DisplayName = FText::FromString(TEXT("Enemy Camp"));
	SettleName();
}


FString AQRFactionCamp::Title() const
{
	FString Name = DisplayName.ToString();
	Name.RemoveFromStart(TEXT("the "));
	if (!Name.IsEmpty()) Name[0] = FChar::ToUpper(Name[0]);
	return Name;
}


float AQRFactionCamp::Trust() const
{
	return Faction ? Faction->GetTrust(QRGameplayTags::Faction_Player) : 0.0f;
}

EQRFactionStance AQRFactionCamp::Stance() const
{
	return Faction ? Faction->GetStance(QRGameplayTags::Faction_Player) : EQRFactionStance::Unknown;
}

bool AQRFactionCamp::OnGoodTerms() const
{
	return Faction && Faction->HasTradeAccess(QRGameplayTags::Faction_Player);
}

bool AQRFactionCamp::MayRaidColony() const
{
	const bool bHostile = Faction && Faction->IsHostileTo(QRGameplayTags::Faction_Player);
	// People who once lived here come for us only as enemies.
	return !bFallen && !OnTerms() && (IsOurOwn() ? bHostile : QRCamp::MayRaid(Kind(), bHostile, OnGoodTerms()));
}


void AQRFactionCamp::ChangeTrust(float Delta)
{
	if (HasAuthority() && Faction && !FMath::IsNearlyZero(Delta))
	{
		Faction->ModifyTrust(QRGameplayTags::Faction_Player, Delta);
	}
}


void AQRFactionCamp::HandleStance(FGameplayTag Other, EQRFactionStance NewStance)
{
	if (Other != QRGameplayTags::Faction_Player) return;
	const EQRFactionStance Was = LastStance;
	LastStance = NewStance;
	if (bRestoring || !QRCamp::Talks(Kind())) return;

	FText Line;
	switch (NewStance)
	{
	case EQRFactionStance::Allied:
		Line = NSLOCTEXT("QR", "CampAllied", "{0} counts you as friends now. They will not raid you, and you get their best price.");
		break;
	case EQRFactionStance::Friendly:
		Line = Was == EQRFactionStance::Allied
			? NSLOCTEXT("QR", "CampLessClose", "{0} is a little less glad of you than before. They still trade.")
			: NSLOCTEXT("QR", "CampFriendly", "{0} trusts you now. They will trade with you, and they will not raid you.");
		break;
	case EQRFactionStance::Neutral:
		Line = Was == EQRFactionStance::Hostile || Was == EQRFactionStance::AtWar
			? NSLOCTEXT("QR", "CampListens", "{0} is ready to listen to you again.")
			: NSLOCTEXT("QR", "CampCooled", "{0} has cooled towards you. No more trade until they trust you again.");
		break;
	case EQRFactionStance::Hostile:
		Line = Was == EQRFactionStance::AtWar
			? NSLOCTEXT("QR", "CampGateAgain", "{0} has somebody at the gate again. They do not trust you.")
			: NSLOCTEXT("QR", "CampHostile", "{0} no longer trusts you. They may come for you.");
		break;
	case EQRFactionStance::AtWar:
		Line = NSLOCTEXT("QR", "CampWar", "{0} is at war with you. Nobody will talk to you at their gate.");
		break;
	default: return;
	}
	TellPlayers(FText::Format(Line, FText::FromString(Title())));
}


void AQRFactionCamp::TellPlayers(const FText& Line) const
{
	const UWorld* W = GetWorld();
	const AQRGameMode* GM = W ? W->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (GM && GM->MissionDirector) GM->MissionDirector->TellAll(Line);
}


void AQRFactionCamp::PassHours(float Hours)
{
	if (!HasAuthority() || Hours <= 0.0f) return;
	// The spawner writes its working name after BeginPlay.
	SettleName();
	if (Folk) Folk->PassHours(Hours);
	// Too few left to hold the place; in a fight their nerve decides that
	// (QRCampHome::Breaks). The capital's garrison never gives up.
	if (Sim && !bFallen && Kind() != QRCamp::Kind::Concordat && Sim->State.DeployedMilitary <= 0 &&
		Sim->State.Population <= QRCamp::FallenAt && !(Folk && Folk->OnAlarm())) Fall(/*bDriven*/ false);
	// How soon and how strong this camp raids again. The capital as well as
	// its posts let it (QROutpostRules.h), and everybody sooner while a
	// beacon tells the whole moon where the colony is (QRPowerRules.h) or it
	// holds ship parts worth taking (QREscapeRules.h). Once, not for each.
	if (Sim)
	{
		float Gap = 1.0f, Strength = 1.0f;
		if (Kind() == QRCamp::Kind::Concordat)
		{
			const AQRGameMode* Mode = GetWorld()->GetAuthGameMode<AQRGameMode>();
			const AQRVanguardColony* Capital = Mode ? Mode->VanguardConcordat.Get() : nullptr;
			if (Capital) Capital->GetRaidToll(Gap, Strength);
		}
		// Remnant sites its people hold make it stronger.
		Strength *= QRRemnant::RaidSizeWith(AQRRemnantSite::HeldSites(GetWorld(), Sim->CampId));
		// The beacon, ship parts in the yard, and what goes on at the Remnant
		// sites before the Root Cause ending: anybody can tell from afar.
		if (AQRPowerPiece::BeaconOnAir(this) || AQREscapeCraft::DrawsRaids(this) || UQRStoryDirector::SitesDrawOthers(this)) Gap *= QRPower::BeaconRaidGap;
		const int32 Level = AQRGameState::DifficultyOf(this);
		Gap      *= QRDifficulty::RaidGap(Level);
		Strength *= QRDifficulty::Threat(Level);
		Sim->RaidGapScale  = Gap;
		Sim->RaidSizeScale = Strength;
	}
	GateShutHours   = FMath::Max(0.0f, GateShutHours - Hours);
	WoundQuietHours = FMath::Max(0.0f, WoundQuietHours - Hours);
	QuietFor += Hours;
	if (QuietFor > QRCamp::QuietHours)
	{
		// Once a game hour is often enough, and spares the network.
		DriftOwed += Hours;
		if (DriftOwed >= 1.0f)
		{
			const float Now = Trust();
			ChangeTrust(QRCamp::Drift(Now, RestingTrust(), DriftOwed / 24.0f) - Now);
			DriftOwed = 0.0f;
		}
	}
	TendGate();
	if (Envoy) KeepShelf();
	NoteStores();
}


// ─── At home ─────────────────────────────────────────────────────────

void AQRFactionCamp::Fall(bool bDriven)
{
	bFallen = true;
	// Whoever starved comes to ask for a place. Whoever we drove out does not.
	if (Sim->State.Population > 0 && !bDriven) Leaving |= QRCampGate::WhyBit(QRCamp::Why::Fallen);
	// What they took from us lies about where they lived.
	ClearShelf();
	Spoils.Reset();
	AQRDefencePiece::Scatter(Goods, GetActorLocation() + FVector(0.0, 0.0, 60.0));
	UE_LOG(LogTemp, Log, TEXT("[QRCamp %s] given up with %d left"), *Sim->CampId.ToString(), Sim->State.Population);
}


void AQRFactionCamp::Empty()
{
	if (!HasAuthority() || bFallen || !Sim) return;
	Sim->State.Population = Sim->State.MilitaryStrength = 0;
	Sim->State.HungerLeft = 0;
	Leaving = 0;
	if (Folk) Folk->PutAway();
	Fall(/*bDriven*/ true);
	NoteStores();
}


bool AQRFactionCamp::IsLeaderHome() const
{
	return bLeaderAlive && !bLeaderInField && !bFallen && ImrieFate != static_cast<uint8>(QRCampHome::Fate::Held);
}


bool AQRFactionCamp::HasGateKeeper() const { return IsValid(Envoy); }


bool AQRFactionCamp::OnTerms() const
{
	return Kind() == QRCamp::Kind::Concordat && (bStoodDown || ImrieFate == static_cast<uint8>(QRCampHome::Fate::Terms));
}


AQRFactionCamp* AQRFactionCamp::Garrison(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World) return nullptr;
	for (TActorIterator<AQRFactionCamp> It(World); It; ++It)
	{
		if (It->Kind() == QRCamp::Kind::Concordat) return *It;
	}
	return nullptr;
}


bool AQRFactionCamp::CapitalAtPeace(const UObject* WorldContext)
{
	const AQRFactionCamp* Home = Garrison(WorldContext);
	return Home && Home->OnTerms();
}


void AQRFactionCamp::BreakTerms()
{
	if (!HasAuthority() || ImrieFate != static_cast<uint8>(QRCampHome::Fate::Terms)) return;
	SettleImrie(static_cast<uint8>(QRCampHome::Fate::InOffice));
	if (Sim) Sim->ModifyHostility(QRCampHome::BrokenWordHeat);
	const AQRGameMode* Mode = GetWorld()->GetAuthGameMode<AQRGameMode>();
	if (Mode && Mode->VanguardConcordat) Mode->VanguardConcordat->RaiseHostility(QRCampHome::BrokenWordAnger);
}


void AQRFactionCamp::SettleImrie(uint8 Fate)
{
	if (!HasAuthority() || ImrieFate == Fate) return;
	ImrieFate = Fate;
	AQRGameMode* Mode = GetWorld()->GetAuthGameMode<AQRGameMode>();
	ImrieDay = Mode ? Mode->DayNumber : 0;
	const FText Line = FText::FromString(ANSI_TO_TCHAR(QRCampHome::Decided(static_cast<QRCampHome::Fate>(Fate))));
	if (Mode) Mode->BroadcastColonyAlert(Line);
	UE_LOG(LogTemp, Log, TEXT("[QRImrie] fate %d on day %d"), int32(Fate), ImrieDay);
}


void AQRFactionCamp::DrivenOut(AQRCharacter* By)
{
	if (!HasAuthority() || !Sim || bFallen || bStoodDown) return;
	AQRGameMode* Mode = GetWorld()->GetAuthGameMode<AQRGameMode>();
	const FVector Here = GetActorLocation();
	const uint32 Seed = Sim->CampSeed();
	int32 Row = 0;
	for (const QRCampHome::Find& Thing : QRCampHome::Loot)
	{
		const int32 Many = QRCampHome::Share(Thing, QRCamp::Roll(Seed + static_cast<uint32>(++Row) * 131u));
		const FVector Out = FRotator(0.0f, 47.0f * Row, 0.0f).Vector() * (900.0 + 60.0 * Row);
		if (Many > 0) UQRArrowEffects::DropOnGround(GetWorld(), FName(ANSI_TO_TCHAR(Thing.Id)), Many, GroundAt(Here + Out, Here.Z) + FVector(0.0, 0.0, 40.0), this);
	}
	if (Kind() == QRCamp::Kind::Concordat)
	{
		bStoodDown = true;
		if (Mode) Mode->BroadcastColonyAlert(FText::FromString(ANSI_TO_TCHAR(QRCampHome::StoodDown)));
		return;
	}
	const bool bRaiders = !QRCamp::Talks(Kind());
	Fall(/*bDriven*/ true);
	TellPlayers(FText::Format(bRaiders
		? NSLOCTEXT("QR", "CampBeaten", "{0} is beaten, and whoever could still walk has run. No more raids will come from there.")
		: NSLOCTEXT("QR", "CampDriven", "{0} is empty. You drove its people out, and the other camps trust you less."), FText::FromString(Title())));
	if (!By) return;
	if (Mode && Mode->ColonyState) Mode->ColonyState->ApplyColonyMoraleEvent(bRaiders ? QRCampHome::RaidersOutMorale : QRCampHome::PeopleOutMorale);
	for (TActorIterator<AQRFactionCamp> It(GetWorld()); It; ++It)
	{
		if (*It != this && !It->HasFallen() && QRCamp::Talks(It->Kind()))
			It->ChangeTrust(bRaiders ? QRCampHome::RaidersOutTrust : QRCampHome::PeopleOutTrust);
	}
}


double AQRFactionCamp::NearestPlayerCm() const
{
	double Best = 1.0e12;
	const UWorld* W = GetWorld();
	if (!W) return Best;
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		const AQRCharacter* Player = PC ? Cast<AQRCharacter>(PC->GetPawn()) : nullptr;
		if (!Player || (Player->Survival && Player->Survival->bIsDead)) continue;
		Best = FMath::Min(Best, FVector::Dist2D(Player->GetActorLocation(), GetActorLocation()));
	}
	return Best;
}


void AQRFactionCamp::TendGate()
{
	// Nobody stands there while their own raid is out: the raiders would not
	// know a friend from the colony's people.
	const bool bWanted = Sim && Sim->State.DeployedMilitary <= 0 && !(Folk && Folk->IsProvoked()) &&
		QRCamp::KeepsGate(Kind(), Stance() == EQRFactionStance::AtWar, GateShutHours, Sim->State.Population);
	if (!bWanted && !Envoy) return;
	const double Near = NearestPlayerCm();
	if (IsValid(Envoy))
	{
		// A dead one is no longer ours; the body lies for its usual while.
		if (Envoy->Survival && Envoy->Survival->bIsDead) Envoy = nullptr;
		else if (Near > (bWanted ? QRCampGate::LeaveCm : QRCampGate::UnseenCm))
		{
			Envoy->Destroy();
			Envoy = nullptr;
		}
		return;
	}
	Envoy = nullptr;
	if (bWanted && Near < QRCampGate::NearCm) SpawnEnvoy();
}


void AQRFactionCamp::SpawnEnvoy()
{
	UWorld* W = GetWorld();
	if (!W) return;
	float Edge = 800.0f;
	if (CampMesh && CampMesh->GetStaticMesh()) Edge = FMath::Max(Edge, static_cast<float>(CampMesh->Bounds.BoxExtent.Size2D()));

	// On the side the colony lies, on ground about as high as the camp's.
	const FVector Home = GetActorLocation();
	FVector Colony = FVector::ZeroVector;
	if (const AQRGameMode* GM = W->GetAuthGameMode<AQRGameMode>()) GM->GetColonyAnchor(Colony);
	const float Towards = (Colony - Home).IsNearlyZero() ? 0.0f : static_cast<float>((Colony - Home).Rotation().Yaw);
	FVector Spot = Home;
	float Facing = Towards;
	for (const float Turn : { 0.0f, 35.0f, -35.0f, 70.0f, -70.0f, 110.0f, -110.0f, 180.0f })
	{
		const FVector Out = FRotator(0.0f, Towards + Turn, 0.0f).Vector();
		const FVector Try = GroundAt(Home + Out * (Edge + 260.0f), Home.Z);
		if (Turn == 0.0f || FMath::Abs(Try.Z - Home.Z) < 350.0)
		{
			Spot   = Try;
			Facing = Towards + Turn;
			if (FMath::Abs(Try.Z - Home.Z) < 350.0) break;
		}
	}

	const FTransform At(FRotator(0.0f, Facing, 0.0f), Spot + FVector(0.0f, 0.0f, 95.0f));
	AQRCampEnvoy* Person = W->SpawnActorDeferred<AQRCampEnvoy>(AQRCampEnvoy::StaticClass(), At, this, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Person) return;
	Person->Camp = this;
	Person->DisplayName = FText::FromString(Title());
	// The same face every visit, and another one after somebody died here.
	const FString Who = FString::Printf(TEXT("gate-%s-%d"), Sim ? *Sim->CampId.ToString() : *GetName(), GateKeeper);
	FQRNPCAppearance Look;
	Look.Preset   = QRAppearance::SurvivorPreset();
	Look.BodyType = QRAppearance::BodyTypeForName(Who);
	Look.Seed     = QRAppearance::SeedForName(Who);
	// At a camp of our own people, a face that everybody at home knows.
	const UQRLegacyDirector* Legacy = IsOurOwn() ? UQRLegacyDirector::Get(this) : nullptr;
	if (Legacy) Legacy->Resemble(*this, Look);
	Person->SetAppearance(Look);
	Person->FinishSpawning(At);
	FQRNPCMovement::SnapToGround(Person, this);
	Envoy = Person;
}


void AQRFactionCamp::EnvoyHurt(AQRCharacter* By)
{
	if (!HasAuthority() || !By || WoundQuietHours > 0.0f) return;
	WoundQuietHours = 1.0f;
	NoteContact();
	By->NotifyHUD(FText::Format(NSLOCTEXT("QR", "CampWounded", "You hurt somebody from {0}. The whole camp saw it."), DisplayName));
	ChangeTrust(QRCamp::WoundTrust);
}


void AQRFactionCamp::EnvoyDied(AQRCharacter* By)
{
	if (!HasAuthority()) return;
	Envoy = nullptr;
	++GateKeeper;
	GateShutHours = QRCamp::GateShutHours;
	if (Sim) Sim->State.Population = FMath::Max(0, Sim->State.Population - 1);
	UQRLegacyDirector* Legacy = IsOurOwn() ? UQRLegacyDirector::Get(this) : nullptr;
	const FString Known = Legacy ? Legacy->LostAt(*this) : FString();
	if (!By) return;
	if (UQRCampLife* Life = UQRCampLife::Get(this)) Life->Deed(QRCreed::EDeed::KilledGuest);
	if (!Known.IsEmpty())
	{
		// Everybody at home knew that face.
		const AQRGameMode* GM = GetWorld()->GetAuthGameMode<AQRGameMode>();
		if (GM && GM->ColonyState) GM->ColonyState->ApplyColonyMoraleEvent(QRCamp::KilledMorale);
		TellPlayers(FText::Format(NSLOCTEXT("QR", "OwnKilled", "{0} is dead. They used to live in your camp, and everybody there has heard who did it."), FText::FromString(Known)));
	}
	NoteContact();
	ChangeTrust(QRCamp::KillTrust);
}


QRCamp::Why AQRFactionCamp::WantsOut() const
{
	auto Owed = [this](QRCamp::Why Reason) { return (Leaving & QRCampGate::WhyBit(Reason)) != 0; };
	if (!Sim || Kind() == QRCamp::Kind::Concordat) return QRCamp::Why::Count;
	if (Owed(QRCamp::Why::Fallen)) return QRCamp::Why::Fallen;
	if (bFallen) return QRCamp::Why::Count;
	if (Owed(QRCamp::Why::Leader) && Sim->State.Population - Sim->State.DeployedMilitary > QRCamp::FallenAt) return QRCamp::Why::Leader;
	return Sim->State.HungerLeft >= QRCamp::HungryLeavers ? QRCamp::Why::Hunger : QRCamp::Why::Count;
}


int32 AQRFactionCamp::LetGo(QRCamp::Why Reason, uint32 Seed, int32 Many)
{
	if (!HasAuthority() || !Sim) return 0;
	Leaving &= ~QRCampGate::WhyBit(Reason);
	FQRCampState& Now = Sim->State;
	if (Reason == QRCamp::Why::Hunger)
	{
		// They are already off the camp's list. Without any, some go now.
		const int32 Gone = QRCamp::GroupSize(Seed, Now.HungerLeft);
		Now.HungerLeft = 0;
		if (Gone > 0) return Gone;
	}
	const int32 AtHome = FMath::Max(0, Now.Population - Now.DeployedMilitary);
	const int32 Gone = Many > 0 ? FMath::Min(Many, AtHome) : QRCamp::GroupSize(Seed, AtHome);
	Now.Population = bFallen ? 0 : Now.Population - Gone;
	Now.MilitaryStrength = FMath::Clamp(Now.MilitaryStrength, 0, FMath::Max(0, Now.Population - Now.DeployedMilitary));
	return Gone;
}


void AQRFactionCamp::TakeInto(int32 People)
{
	if (!HasAuthority() || !Sim || bFallen || People <= 0) return;
	const int32 In = FMath::Clamp(Sim->PopulationCap - Sim->State.Population, 0, People);
	Sim->State.Population       += In;
	Sim->State.MilitaryStrength += In;
}


void AQRFactionCamp::CaptureNeighbour(FQRCampSaveData& Out) const
{
	Out.bNeighbour    = true;
	Out.Trust         = Trust();
	Out.QuietHours    = QuietFor;
	Out.GateShutHours = GateShutHours;
	Out.GateKeeper    = GateKeeper;
	if (Sim)
	{
		Out.Food     = Sim->State.Stock[QRCamp::Food];
		Out.Water    = Sim->State.Stock[QRCamp::Water];
		Out.Medicine = Sim->State.Stock[QRCamp::Medicine];
		Out.HungerLeft = Sim->State.HungerLeft;
	}
	Out.bFallen    = bFallen;
	Out.Leaving    = Leaving;
	Out.ShelfDay   = ShelfDay;
	Out.Spoils     = Spoils;
	Out.AidToday   = AidToday;
	Out.TradeToday = TradeToday;
	Out.bMet       = bMet;
	Out.Dealings   = Dealings;
	Out.ImrieFate   = ImrieFate;
	Out.ImrieDay    = ImrieDay;
	Out.bStoodDown = bStoodDown;
	if (Sim) Out.TrainPause = Sim->TrainPauseHours;
	if (Folk) Folk->Capture(Out);
	FQRInventorySaveData Stall;
	FQRSaveSnapshot::CaptureInventory(Goods, Stall);
	Out.Goods = Stall.Items;
}


void AQRFactionCamp::RestoreNeighbour(const FQRCampSaveData& Data)
{
	// An older save knows no trust: the camp stays where its kind starts.
	if (!Data.bNeighbour) return;
	bRestoring = true;
	ChangeTrust(Data.Trust - Trust());
	LastStance = Stance();
	bRestoring = false;
	QuietFor      = Data.QuietHours;
	GateShutHours = Data.GateShutHours;
	GateKeeper    = Data.GateKeeper;
	if (Sim)
	{
		Sim->State.Stock[QRCamp::Food]     = Data.Food;
		Sim->State.Stock[QRCamp::Water]    = Data.Water;
		Sim->State.Stock[QRCamp::Medicine] = Data.Medicine;
		Sim->State.HungerLeft = Data.HungerLeft;
	}
	bFallen    = Data.bFallen;
	Leaving    = Data.Leaving;
	ShelfDay   = Data.ShelfDay;
	Spoils     = Data.Spoils;
	AidToday   = Data.AidToday;
	TradeToday = Data.TradeToday;
	bMet       = Data.bMet;
	Dealings   = Data.Dealings;
	ImrieFate   = Data.ImrieFate;
	ImrieDay    = Data.ImrieDay;
	bStoodDown = Data.bStoodDown;
	if (Sim) Sim->TrainPauseHours = Data.TrainPause;
	if (Folk) Folk->Restore(Data);
	FQRInventorySaveData Stall;
	Stall.Items = Data.Goods;
	FQRSaveSnapshot::ApplyInventory(Goods, Stall);
	NoteStores();
	// Whoever stood here belonged to the session before the load.
	if (IsValid(Envoy)) Envoy->Destroy();
	Envoy = nullptr;
}


void AQRFactionCamp::HandleRaidLaunched(FQRRaidPlan Plan)
{
	if (!HasAuthority()) return;
	// A zero-length march (the QRForceRaid cheat) arrives next tick and
	// gets the arrival alert instead.
	if (Plan.TravelHours < 0.05f) return;

	AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	FVector Anchor;
	if (!GM || !GM->GetColonyAnchor(Anchor)) return;
	// Only raids aimed at the colony are the player's business (inter-
	// camp raids are off by default but stay a designer option).
	if (FVector::DistSquared2D(Anchor, Plan.TargetLocation) > FMath::Square(50000.0f)) return;

	GM->BroadcastColonyAlert(FText::Format(
		NSLOCTEXT("QR", "RaidLaunched", "Scouts: {0} raiders left {1}. They could reach the colony in about {2} hour(s)."),
		FText::AsNumber(Plan.PartySize), DisplayName,
		FText::AsNumber(FMath::Max(1, FMath::RoundToInt(Plan.TravelHours)))));
}


FVector AQRFactionCamp::GroundAt(const FVector& XY, float FallbackZ) const
{
	FVector P(XY.X, XY.Y, FallbackZ);
	UWorld* W = GetWorld();
	if (!W) return P;
	FHitResult Hit;
	FCollisionQueryParams QP(SCENE_QUERY_STAT(QRRaidStageGround), false, this);
	if (W->LineTraceSingleByObjectType(Hit, FVector(XY.X, XY.Y, FallbackZ + 200000.0f),
		FVector(XY.X, XY.Y, FallbackZ - 200000.0f), FCollisionObjectQueryParams(ECC_WorldStatic), QP))
	{
		P.Z = Hit.ImpactPoint.Z;
	}
	return P;
}


void AQRFactionCamp::HandleRaidArrived(FQRRaidPlan Plan)
{
	if (!HasAuthority()) return;
	UWorld* W = GetWorld();
	// The two may have made friends while the party was on its way.
	const bool bCalledOff = !MayRaidColony();
	if (!W || !RaiderClass || bCalledOff)
	{
		// The sim already moved the party into DeployedMilitary; soldiers
		// that never spawn must come straight back or they leak for good.
		if (Sim)
		{
			for (int32 i = 0; i < Plan.PartySize; ++i) Sim->ReturnUnreportedRaider();
		}
		AQRGameMode* Mode = W && bCalledOff ? W->GetAuthGameMode<AQRGameMode>() : nullptr;
		if (Mode) Mode->BroadcastColonyAlert(FText::Format(NSLOCTEXT("QR", "RaidCalledOff",
			"The raiders from {0} have turned back. Their camp has no quarrel with you any more."), DisplayName));
		return;
	}

	// Ring radius around the camp mesh (M6): the old 250 cm ring sat
	// inside the ~16 m outpost, so raiders spawned on its roof.
	float MeshRadius = 250.0f;
	if (CampMesh && CampMesh->GetStaticMesh())
	{
		MeshRadius = FMath::Max(MeshRadius, CampMesh->Bounds.BoxExtent.Size2D());
	}

	// Staging point (S4-P4): the march is abstract, so the party appears
	// RaidStagingDistanceCm out from the target on the camp's side and
	// walks the last stretch. Raiders retreat to it and report home from
	// there. A camp nearer than that uses its own door.
	const FVector Origin = Plan.OriginLocation;
	FVector Dir = (Origin - Plan.TargetLocation).GetSafeNormal2D();
	if (Dir.IsNearlyZero()) Dir = FVector::ForwardVector;
	const bool bFromDoor =
		FVector::Dist2D(Origin, Plan.TargetLocation) <= RaidStagingDistanceCm + MeshRadius;
	const FVector Stage = bFromDoor
		? Origin
		: GroundAt(Plan.TargetLocation + Dir * RaidStagingDistanceCm, Plan.TargetLocation.Z);
	const float RingRadius = bFromDoor ? MeshRadius + 150.0f : 300.0f;

	int32 Spawned = 0;
	TArray<UQRRaidPartyAI*> Party;
	for (int32 i = 0; i < Plan.PartySize; ++i)
	{
		const float Angle = (i / static_cast<float>(FMath::Max(1, Plan.PartySize))) * 2.0f * PI;
		const FVector Offset(FMath::Cos(Angle) * RingRadius, FMath::Sin(Angle) * RingRadius, 0.0f);
		// Each ring point finds its own ground: 300 m from the colony the
		// terrain can sit far above or below the target's height.
		const FVector At = GroundAt(Stage + Offset, Stage.Z) + FVector(0.0f, 0.0f, 120.0f);

		// Deferred so the raider kit is set before BeginPlay dresses it.
		const FTransform SpawnXf(FRotator(0.0f, (-Dir).Rotation().Yaw, 0.0f), At);
		AQRNPCActor* Raider = W->SpawnActorDeferred<AQRNPCActor>(RaiderClass, SpawnXf, this, nullptr,
			ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!Raider)
		{
			if (Sim) Sim->ReturnUnreportedRaider();
			continue;
		}
		// The hostile tell (2026-12-18): the full dark kit -- vest,
		// pouches, holster, cap -- where villagers wear shirts and jeans.
		// Still on the mannequin, it falls back to the red tint.
		FQRNPCAppearance Look;
		Look.Preset   = QRAppearance::SurvivorPreset();
		Look.BodyType = EQRBodyType::Masculine;
		Look.Uniform  = EQRNPCUniform::Raider;
		Look.Seed     = QRAppearance::SeedForName(FString::Printf(TEXT("raider-%d-%d-%s"),
			Plan.RaidSerial, i, *Plan.SourceCampId.ToString()));
		Raider->SetAppearance(Look);
		Raider->FinishSpawning(SpawnXf);
		++Spawned;

		FQRNPCMovement::SnapToGround(Raider, this);

		// A marching party dragged three 50/65 m nav-generation bubbles
		// across kilometres of terrain it never paths on (the raid FSM
		// moves without nav) -- the invoker load slice 3 tied to freezes.
		if (Raider->NavInvoker) Raider->NavInvoker->Deactivate();
		// Raiders don't run the villager reaction (S4-P10).
		if (Raider->Reaction) Raider->Reaction->SetComponentTickEnabled(false);

		// Attach raid AI dynamically.
		UQRRaidPartyAI* AI = NewObject<UQRRaidPartyAI>(Raider);
		AI->TargetLocation     = Plan.TargetLocation;
		AI->CampOrigin         = Stage;
		AI->SourceCampId       = Plan.SourceCampId;
		AI->SourceCamp         = this;
		AI->RaidSerial         = Plan.RaidSerial;
		// The first raider of a big enough party is the camp's leader. The
		// Director sends others.
		if (!bLeaderInField && Kind() != QRCamp::Kind::Concordat && QRRaidRules::LeaderMarches(bLeaderAlive, Plan.PartySize, LeaderMarchPartySize))
		{
			bLeaderInField  = true;
			AI->bCampLeader = true;
			Raider->DisplayName = FText::Format(
				NSLOCTEXT("QR", "CampLeaderName", "Leader of {0}"), DisplayName);
		}
		AI->HomeArriveRadiusCm = RingRadius + 200.0f;
		AI->RegisterComponent();
		AI->ApplyExperienceTier(Plan.Experience);
		Party.Add(AI);
	}

	// Open the party's tally before anyone can report: its last raider's
	// death or return is what ends the raid (HandleRaidEnded).
	if (Sim) Sim->NoteRaidFielded(Plan.RaidSerial, Spawned);

	// What they are after, who does what and which way in. Nobody is told they
	// have come: a watch post is there to see them (UQRDefenceDirector).
	UQRDefenceDirector* Defence = Spawned > 0 ? UQRDefenceDirector::Get(this) : nullptr;
	if (Defence) Defence->RaidFielded(*this, Plan, Party);
}


void AQRFactionCamp::TakeIn(UQRInventoryComponent& Sack)
{
	if (!HasAuthority()) return;
	const TArray<TObjectPtr<UQRItemInstance>> Haul = Sack.Items;
	for (UQRItemInstance* Item : Haul)
	{
		if (!Item || !Item->IsValid()) continue;
		// Food, drink and medicine go into the stores they live on; the rest
		// lies on the shelf, where it can be bought back, and makes them stronger.
		float PersonDays = 0.0f;
		const int32 To = HelpFrom(Item, Item->Quantity, PersonDays);
		if (Sim && To < QRCamp::Stores) Sim->AddToStore(To, PersonDays);
		else
		{
			if (Sim) Sim->State.Resources += QRDefence::HaulPerKg * Item->Definition->MassKg * static_cast<float>(Item->Quantity);
			const FName Id = Item->Definition->ItemId;
			const bool bKeeps = Goods && Item->Definition->Category != EQRItemCategory::Food;   // only what has gone off comes here
			const int32 Moved = bKeeps ? Sack.TransferStackTo(Goods, Item) : 0;
			if (Moved > 0) Spoils.FindOrAdd(Id) += Moved;
		}
		if (Item->IsValid() && Sack.Items.Contains(Item)) Sack.ConsumeInstance(Item, Item->Quantity);
	}
	NoteStores();
}


void AQRFactionCamp::OnLeaderDied()
{
	if (!bLeaderAlive) return;
	LoseLeader();
	Leaving |= QRCampGate::WhyBit(QRCamp::Why::Leader);
	// Knock hostility down — leaderless camps fragment internally
	// before resuming aggression.
	if (Sim) Sim->ModifyHostility(-0.20f);
	UE_LOG(LogTemp, Log, TEXT("[AQRFactionCamp %s] leader died — camp regresses"),
		*GetName());
	if (Kind() == QRCamp::Kind::Concordat)
	{
		SettleImrie(static_cast<uint8>(QRCampHome::Fate::Dead));
		return;
	}
	if (AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr)
	{
		GM->BroadcastColonyAlert(FText::Format(
			NSLOCTEXT("QR", "CampLeaderDead", "The leader of {0} is dead. Their raids will be rash from now on."),
			DisplayName));
	}
}


void AQRFactionCamp::OnLeaderTaken()
{
	if (!bLeaderAlive) return;
	bLeaderInField = false;
	LoseLeader();
	Leaving |= QRCampGate::WhyBit(QRCamp::Why::Leader);
	if (Kind() == QRCamp::Kind::Concordat)
	{
		SettleImrie(static_cast<uint8>(QRCampHome::Fate::Held));
		if (Folk) Folk->HoldFire(300.0f);   // while he is led out past them
		return;
	}
	if (AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr)
		GM->BroadcastColonyAlert(FText::Format(NSLOCTEXT("QR", "CampLeaderTaken", "The leader of {0} is your prisoner. Their raids will be badly planned until they get their leader back."), DisplayName));
}


void AQRFactionCamp::OnLeaderBack()
{
	if (bLeaderAlive || bFallen)
	{
		bLeaderInField = false;
		return;
	}
	RestoreLeader(true);
	AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (Kind() == QRCamp::Kind::Concordat)
	{
		ImrieFate = static_cast<uint8>(QRCampHome::Fate::InOffice);
		ImrieDay  = GM ? GM->DayNumber : 0;
		if (GM) GM->BroadcastColonyAlert(FText::FromString(TEXT(QR_DIRECTOR " is back in the capital.")));
		return;
	}
	if (GM) GM->BroadcastColonyAlert(FText::Format(NSLOCTEXT("QR", "CampLeaderBack", "The leader of {0} is home again."), DisplayName));
}


void AQRFactionCamp::LoseLeader()
{
	bLeaderAlive = false;
	// Without leadership the raids that follow are reckless. What it was
	// stays here, for a save from before the death.
	if (Sim)    { SimLeadership = Sim->FallbackLeadership;     Sim->FallbackLeadership = 0.0f; }
	if (Leader) { LeaderAptitude = Leader->LeadershipAptitude; Leader->LeadershipAptitude = 0.0f; }
}


void AQRFactionCamp::RestoreLeader(bool bAlive)
{
	bLeaderInField = false;
	if (bAlive == bLeaderAlive) return;
	if (!bAlive)
	{
		LoseLeader();
		return;
	}
	bLeaderAlive = true;
	if (Sim)    Sim->FallbackLeadership = SimLeadership;
	if (Leader) Leader->LeadershipAptitude = LeaderAptitude;
}


void AQRFactionCamp::HandleRaidEnded(int32 RaidSerial, bool bDefeated, int32 Survivors)
{
	if (!HasAuthority()) return;
	// The colony's own report says what it cost (UQRDefenceDirector).
	UQRDefenceDirector* Defence = UQRDefenceDirector::Get(this);
	if (Defence && Defence->RaidOver(RaidSerial, *this, bDefeated, Survivors)) return;
	AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!GM) return;
	GM->BroadcastColonyAlert(bDefeated
		? FText::Format(NSLOCTEXT("QR", "RaidWiped", "The raid from {0} is wiped out. They will think twice before the next."),
			DisplayName)
		: FText::Format(NSLOCTEXT("QR", "RaidWithdrew", "The raid is over: {0} raider(s) made it back to {1}."),
			FText::AsNumber(Survivors), DisplayName));
}
