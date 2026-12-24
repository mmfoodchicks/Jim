#include "QRDefenceDirector.h"
#include "QRFieldEffects.h"
#include "QRArmoryRackActor.h"
#include "QRCampEnvoy.h"
#include "QRCampPerson.h"
#include "QRCaptive.h"
#include "QRCampSimComponent.h"
#include "QRCharacter.h"
#include "QRCivilianReactionComponent.h"
#include "QRColonyActorIndex.h"
#include "QRColonyBoardComponent.h"
#include "QRColonyStateComponent.h"
#include "QRDefencePiece.h"
#include "QRDepotActor.h"
#include "QRFactionCamp.h"
#include "QRFramePiece.h"
#include "QRGameMode.h"
#include "QRInventoryComponent.h"
#include "QRItemCatalog.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMapRules.h"
#include "QRMissionDirector.h"
#include "QRNoise.h"
#include "QRNPCActor.h"
#include "QRNPCBrainComponent.h"
#include "QRNPCColonist.h"
#include "QRPeople.h"
#include "QRFeverRules.h"
#include "QRCampLife.h"
#include "QRStairs.h"
#include "QRStrainRules.h"
#include "QRPowerPiece.h"
#include "QRRaidPartyAI.h"
#include "QRSaveSnapshotLibrary.h"
#include "QRSurvivalComponent.h"
#include "QRUISound.h"
#include "QRWeatherComponent.h"
#include "QRSky.h"
#include "QRWorldClock.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

namespace QRWatchEyes
{
	// Some see farther than others (QRTraitRules.h).
	static float Of(const AQRDefencePiece* Post)
	{
		const AQRNPCColonist* Who = Cast<AQRNPCColonist>(Post->GetWatcher());
		return Who ? QRPeople::Of(*Who).Sight : 1.0f;
	}
}

namespace QRDefenceWork
{
	using QRDefence::Goal;
	using QRDefence::Good;
	using QRDefence::Place;
	using QRDefence::Tier;

	static bool Alive(const AActor* Who)
	{
		if (!IsValid(Who)) return false;
		const UQRSurvivalComponent* Life = Who->FindComponentByClass<UQRSurvivalComponent>();
		return Life && !Life->bIsDead;
	}

	static Good GoodFor(Goal What)
	{
		switch (What)
		{
		case Goal::Food:     return Good::Food;
		case Goal::Medicine: return Good::Medicine;
		case Goal::Ammo:     return Good::Rounds;
		case Goal::Armory:   return Good::Kit;
		case Goal::Remnant:  return Good::Remnant;
		default:             return Good::None;
		}
	}

	// "They are after ..."
	static const TCHAR* WordsFor(Goal What)
	{
		switch (What)
		{
		case Goal::Food:     return TEXT("the food stores");
		case Goal::Medicine: return TEXT("the medicine");
		case Goal::Ammo:     return TEXT("the ammunition");
		case Goal::Armory:   return TEXT("the weapon rack");
		case Goal::Remnant:  return TEXT("the remnant finds");
		default:             return TEXT("whoever stands in their way");
		}
	}

	static const TCHAR* AdviceText(QRDefence::Advice What)
	{
		using QRDefence::Advice;
		switch (What)
		{
		case Advice::MendWalls:    return TEXT("Mend worn walls and doors before the next raid. What they broke was worn already.");
		case Advice::WatchThere:   return TEXT("Give the side they broke through a stone wall or a watch post.");
		case Advice::LightThere:   return TEXT("Put a lamp or a floodlight where they came in. It was dark there.");
		case Advice::ShutTheWay:   return TEXT("They walked in. Hang doors in the open doorways and shut the gate at night.");
		case Advice::ArmoryInside: return TEXT("Move the weapon rack closer to the middle. It stands too far out.");
		case Advice::SpreadStores: return TEXT("Everything of value stood in one depot. Spread it over two, or keep a reserve in a safe room.");
		case Advice::Locker:       return TEXT("Fighters fired their last round. Build an ammunition locker near the walls.");
		case Advice::TendGuns:     return TEXT("A nest or turret had them in reach and could not fire. Give it rifle rounds, an ammunition locker within 10 m, a cleaning kit and, for a turret, power.");
		case Advice::MoreKits:     return TEXT("Somebody was ready to fight and found no weapon. Hang more militia kits on the rack.");
		case Advice::SafeRoom:     return TEXT("People were hurt while hiding. Build a safe room near the houses.");
		case Advice::StockPlaces:  return TEXT("Lockers and shelters ran bare. Keep rounds, food and medicine in depots within 60 m of them.");
		case Advice::RallyPoint:   return TEXT("Set a rally point away from the walls, so people know where to run.");
		case Advice::WatchPost:    return TEXT("Build a watch post. Nobody saw them until they were close.");
		case Advice::Guards:       return TEXT("Give somebody the guard's job. Two guards can share day and night.");
		default:                   return TEXT("");
		}
	}

	static FString Counted(const TMap<FName, int32>& Goods, int32 Most)
	{
		FString Out;
		int32 Number = 0;
		for (const TPair<FName, int32>& Pair : Goods)
		{
			if (Number == Most)
			{
				Out += FString::Printf(TEXT(" and %d more"), Goods.Num() - Most);
				break;
			}
			Out += FString::Printf(TEXT("%s%d %s"), Number ? TEXT(", ") : TEXT(""), Pair.Value,
				*FQRItemCatalog::DisplayNameOf(Pair.Key).ToString());
			++Number;
		}
		return Out;
	}

	static FString Joined(const TArray<FString>& Names)
	{
		return FString::Join(Names, TEXT(", "));
	}

	// Close enough to a store to have a hand in it.
	static constexpr double StoreRoomCm = 1000.0;
	static constexpr float LookSeconds = 10.0f;
}


UQRDefenceDirector::UQRDefenceDirector()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 1.0f;
}


UQRDefenceDirector* UQRDefenceDirector::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	AQRGameMode* Mode = World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!Mode) return nullptr;
	UQRDefenceDirector* Found = Mode->FindComponentByClass<UQRDefenceDirector>();
	if (!Found && !Mode->IsActorBeingDestroyed())
	{
		Found = NewObject<UQRDefenceDirector>(Mode, TEXT("DefenceDirector"));
		Found->RegisterComponent();
	}
	return Found;
}


void UQRDefenceDirector::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	++Beat;
	Pieces.RemoveAll([](const TWeakObjectPtr<AQRDefencePiece>& One) { return !One.IsValid() || One->IsActorBeingDestroyed(); });
	LookForRaiders();
	WatchAndWarn(DeltaTime);
	WorkGuns();
	if (DrillLeft > 0.0f)
	{
		DrillLeft -= DeltaTime;
		// Everybody has heard the bell after two seconds at the latest.
		const bool bAllThere = DrillGoing.IsEmpty() && DrillLeft < QRDefence::DrillSeconds - 3.0f;
		if (Raiders.Num() > 0 || bAllThere || DrillLeft <= 0.0f) EndDrill(Raiders.Num() > 0);
	}
	if (Beat % 3 == 0) ShareOutGuards();
	KeepStocked();

	// A party's last report closes its raid from inside (RaidOver), so walk
	// over a list of who they are, not over the raids themselves.
	TArray<TPair<FName, int32>> Open;
	for (const FRaid& Raid : Raids) Open.Emplace(Raid.CampId, Raid.Serial);
	for (const TPair<FName, int32>& One : Open)
		if (FRaid* Raid = RaidFor(One.Key, One.Value)) MindRaid(*Raid, DeltaTime);

	Publish();
}


bool UQRDefenceDirector::IsNight() const
{
	const AQRGameMode* Mode = Cast<AQRGameMode>(GetOwner());
	return Mode && Mode->IsCurrentlyNight();
}


void UQRDefenceDirector::Tell(const FString& Line) const
{
	const AQRGameMode* Mode = Cast<AQRGameMode>(GetOwner());
	if (Mode && Mode->MissionDirector && !Line.IsEmpty()) Mode->MissionDirector->TellAll(FText::FromString(Line));
}


FString UQRDefenceDirector::SideOf(const FVector& At) const
{
	const AQRGameMode* Mode = Cast<AQRGameMode>(GetOwner());
	FVector Anchor;
	if (!Mode || !Mode->GetColonyAnchor(Anchor)) return TEXT("far");
	const FVector Off = At - Anchor;
	if (Off.Size2D() < 600.0) return TEXT("middle");
	return FString(ANSI_TO_TCHAR(QRMap::Compass(QRMap::BearingDeg(QRMap::EastOf(Off.X), QRMap::NorthOf(Off.Y)))));
}


// ─── Places ───────────────────────────────────────────

void UQRDefenceDirector::Enter(AQRDefencePiece* Piece)
{
	if (Piece) Pieces.AddUnique(Piece);
}


AQRDefencePiece* UQRDefenceDirector::NearestPlace(QRDefence::Place What, const FVector& From, float WithinCm) const
{
	AQRDefencePiece* Best = nullptr;
	double Near = FMath::Square(double(WithinCm));
	for (const TWeakObjectPtr<AQRDefencePiece>& One : Pieces)
	{
		AQRDefencePiece* Piece = One.Get();
		if (!Piece || Piece->GetPlace() != What || (What == QRDefence::Place::SafeRoom && !Piece->HasRoom())) continue;
		const double Away = FVector::DistSquared2D(Piece->GetActorLocation(), From);
		if (Away >= Near) continue;
		Near = Away;
		Best = Piece;
	}
	return Best;
}


bool UQRDefenceDirector::HasPlace(QRDefence::Place What) const
{
	return Pieces.ContainsByPredicate([What](const TWeakObjectPtr<AQRDefencePiece>& One) { return One.IsValid() && One->GetPlace() == What; });
}


bool UQRDefenceDirector::GunWithin(const FVector& At, float Cm) const
{
	return Pieces.ContainsByPredicate([&At, Cm](const TWeakObjectPtr<AQRDefencePiece>& One)
		{ return One.IsValid() && One->IsGun() && FVector::DistSquared(One->GetActorLocation(), At) <= FMath::Square(double(Cm)); });
}


TArray<AQRDefencePiece*> UQRDefenceDirector::PostsInOrder() const
{
	TArray<TPair<int32, AQRDefencePiece*>> Ranked;
	int32 Towers = 0, Nests = 0;
	for (const TWeakObjectPtr<AQRDefencePiece>& One : Pieces)
	{
		AQRDefencePiece* Piece = One.Get();
		if (!Piece || !Piece->IsPost()) continue;
		int32& Nth = Piece->GetPlace() == QRDefence::Place::GunNest ? Nests : Towers;
		Ranked.Emplace(QRDefence::PostRank(Piece->GetPlace(), Nth++), Piece);
	}
	Ranked.Sort([](const TPair<int32, AQRDefencePiece*>& A, const TPair<int32, AQRDefencePiece*>& B) { return A.Key < B.Key; });
	TArray<AQRDefencePiece*> Out;
	for (const TPair<int32, AQRDefencePiece*>& One : Ranked) Out.Add(One.Value);
	return Out;
}


AQRDefencePiece* UQRDefenceDirector::PostHeldBy(const AActor* Who) const
{
	for (const TWeakObjectPtr<AQRDefencePiece>& One : Pieces)
		if (One.IsValid() && Who && One->GetWatcher() == Who) return One.Get();
	return nullptr;
}


bool UQRDefenceDirector::IsLit(const FVector& At) const
{
	TakeALook();
	for (const FVector4& Lamp : Lamps)
		if (FVector::DistSquared2D(FVector(Lamp.X, Lamp.Y, Lamp.Z), At) <= FMath::Square(Lamp.W)) return true;
	return false;
}


bool UQRDefenceDirector::StandsNights(const AActor* Guard) const
{
	return NightGuards.Contains(TWeakObjectPtr<AActor>(const_cast<AActor*>(Guard)));
}


AQRDefencePiece* UQRDefenceDirector::PostOf(const AActor* Guard) const
{
	const TWeakObjectPtr<AQRDefencePiece>* Found = Posts.Find(TWeakObjectPtr<AActor>(const_cast<AActor*>(Guard)));
	return Found && OnShift(Guard) ? Found->Get() : nullptr;
}


bool UQRDefenceDirector::OnShift(const AActor* Guard) const
{
	const AQRGameMode* Mode = Cast<AQRGameMode>(GetOwner());
	if (!Mode) return false;
	const TWeakObjectPtr<AQRDefencePiece>* Found = Posts.Find(TWeakObjectPtr<AActor>(const_cast<AActor*>(Guard)));
	const AQRDefencePiece* Post = Found ? Found->Get() : nullptr;
	const bool bShared = Post && SharedPosts.Contains(*Found);
	const bool bNights = StandsNights(Guard);
	const float Progress = Mode->GetDayProgress();
	return QRDefence::OnShift(bNights, Progress, bShared)
		|| (bShared && Post->GetWatcher() == Guard && QRDefence::Holds(bNights, Progress));
}


bool UQRDefenceDirector::KeepsOwnHours(AQRNPCColonist& Guard, bool& bOutOnWatch, FVector& OutGo) const
{
	const AQRGameMode* Mode = Cast<AQRGameMode>(GetOwner());
	if (!Mode || Guard.ColonistRole != EQRNPCRole::Guard || !Guard.CanWorkJob() || Guard.IsSpent()) return false;
	const bool bNights = StandsNights(&Guard);
	bOutOnWatch = OnShift(&Guard);
	if (!bOutOnWatch) return QRDefence::SleepsNow(bNights, Mode->GetDayProgress());
	AQRDefencePiece* Post = PostOf(&Guard);
	if (!Post)
	{
		// No post for this one: the rounds of the walls, by night as well.
		OutGo = Guard.Brain->AssignedWorkPost;
		return bNights;
	}
	Guard.WorkReport = Post->GetWatcher() == &Guard ? TEXT("On watch") : TEXT("Going on watch");
	if (Post->GetWatcher() == &Guard)
	{
		OutGo = Guard.GetActorLocation();
		return true;
	}
	// A weapon from the rack first, then to the foot of the stairs.
	FVector Rack;
	OutGo = Guard.Reaction && !Guard.Reaction->ReadyForWatch(Rack) ? Rack : Post->FootAt();
	return true;
}


void UQRDefenceDirector::ShareOutGuards()
{
	TArray<AQRNPCColonist*> Guards;
	for (AQRNPCColonist* Person : UQRColonyActorIndex::Colonists(this))
	{
		// Not a head at the desk, nor somebody who follows a player.
		if (Person && Person->ColonistRole == EQRNPCRole::Guard && Person->CanWorkJob()) Guards.Add(Person);
	}
	Guards.Sort([](const AQRNPCColonist& A, const AQRNPCColonist& B) { return A.DisplayName.ToString() < B.DisplayName.ToString(); });
	const TArray<AQRDefencePiece*> Watch = PostsInOrder();

	NightGuards.Reset();
	Posts.Reset();
	int32 Shift[2] = {};
	for (int32 I = 0; I < Guards.Num(); ++I)
	{
		const bool bNights = QRDefence::StandsNights(I, Guards.Num());
		if (bNights) NightGuards.Add(Guards[I]);
		const int32 Post = QRDefence::PostFor(Shift[bNights ? 1 : 0]++, Watch.Num());
		if (Post >= 0) Posts.Add(Guards[I], Watch[Post]);
	}
	SharedPosts.Reset();
	for (int32 I = 0; I < FMath::Min3(Shift[0], Shift[1], Watch.Num()); ++I) SharedPosts.Add(Watch[I]);

	// Shift over: the kit goes back on the rack.
	for (AQRNPCColonist* Person : UQRColonyActorIndex::Colonists(this))
	{
		UQRCivilianReactionComponent* Nerve = Person ? Person->Reaction.Get() : nullptr;
		if (Nerve && Nerve->HasRackKit() && Nerve->Mode == EQRCivilianMode::Normal && !PostOf(Person)) Nerve->ReleaseArmoryKit();
	}

	// Off the post when the shift is over, up when they have come to its foot.
	for (AQRDefencePiece* Post : Watch)
	{
		AQRNPCColonist* Up = Cast<AQRNPCColonist>(Post->GetWatcher());
		if (Post->GetWatcher() && (!Up || Up->IsColonistDead() || Up->IsSpent() || PostOf(Up) != Post)) Post->StepDown();
		else if (Up && Post->Manned() && Post->WatchPassed(3.0f)) Up->CreditTask(EQRNPCRole::Guard, TEXT("Watch"));
	}
	for (AQRNPCColonist* Guard : Guards)
	{
		AQRDefencePiece* Post = PostOf(Guard);
		if (!Post || Guard->IsSpent() || Post->GetWatcher() == Guard) continue;
		// Somebody of the other shift is still up there: they come down when the
		// relief stands at the foot of the stairs.
		const AActor* Relieved = Post->GetWatcher();
		if (Relieved && StandsNights(Relieved) == StandsNights(Guard)) continue;
		// Not while they run or hide, or go for a weapon.
		const UQRCivilianReactionComponent* Nerve = Guard->Reaction.Get();
		if (Nerve && Nerve->Mode != EQRCivilianMode::Normal && Nerve->Mode != EQRCivilianMode::AlertCalm
			&& !(Nerve->Mode == EQRCivilianMode::Fight && Nerve->HasWeapon())) continue;
		const FVector At = Guard->GetActorLocation();
		const FVector Deck = Post->DeckAt();
		// A guard who was up there when the game was saved is still up there.
		const bool bUpThere = FVector::DistSquared2D(At, Deck) <= FMath::Square(Post->IsGun() ? 60.0 : 260.0) && FMath::Abs(At.Z - Deck.Z) < 80.0;
		if (!bUpThere && FVector::DistSquared2D(At, Post->FootAt()) > FMath::Square(300.0)) continue;
		if (Relieved) Post->StepDown();
		Post->StepUp(Guard, bUpThere);
	}
}


void UQRDefenceDirector::KeepStocked()
{
	if (IsAlarm()) return;
	auto SomebodyPasses = [this](const FVector& At)
	{
		for (const AQRNPCColonist* Person : UQRColonyActorIndex::Colonists(this))
		{
			if (Person && Person->bRecruited && !Person->IsColonistDead() && !Person->IsHidden()
				&& FVector::DistSquared2D(Person->GetActorLocation(), At) <= FMath::Square(double(QRDefence::PassingCm))) return true;
		}
		return false;
	};
	// One place a second: a colony has a handful.
	if (Pieces.Num() > 0)
	{
		AQRDefencePiece* Piece = Pieces[Beat % Pieces.Num()].Get();
		if (Piece && SomebodyPasses(Piece->GetActorLocation())) Piece->TopUp();
	}
	if (Beat % 15 != 0 || !GetWorld()) return;
	for (TActorIterator<AQRArmoryRackActor> It(GetWorld()); It; ++It)
		if (SomebodyPasses(It->GetActorLocation())) It->TopUpMagazines();
}


AActor* UQRDefenceDirector::RoundsNear(FName Rounds, const FVector& From, float WithinCm, bool bGoodOnly) const
{
	const auto Holds = [Rounds, bGoodOnly](const UQRInventoryComponent* Shelf)
	{
		return Shelf && (bGoodOnly ? Shelf->CountLoad(Rounds, NAME_None) : Shelf->CountItem(Rounds)) > 0;
	};
	AActor* Best = nullptr;
	double Near = FMath::Square(double(WithinCm));
	for (const TWeakObjectPtr<AQRDefencePiece>& One : Pieces)
	{
		AQRDefencePiece* Piece = One.Get();
		if (!Piece || Piece->GetPlace() != QRDefence::Place::Locker || !Holds(Piece->Stock)) continue;
		const double Away = FVector::DistSquared2D(Piece->GetActorLocation(), From);
		if (Away < Near) { Near = Away; Best = Piece; }
	}
	if (Best) return Best;
	for (AQRDepotActor* Depot : UQRColonyActorIndex::Depots(this))
	{
		if (!Depot || !Holds(Depot->Storage)) continue;
		const double Away = FVector::DistSquared2D(Depot->GetActorLocation(), From);
		if (Away < Near) { Near = Away; Best = Depot; }
	}
	return Best;
}


int32 UQRDefenceDirector::DrawRounds(AActor* Source, FName Rounds, int32 Count, FName* OutLoad) const
{
	if (AQRDefencePiece* Locker = Cast<AQRDefencePiece>(Source)) return Locker->TakeRounds(Rounds, Count, OutLoad);
	const AQRDepotActor* Depot = Cast<AQRDepotActor>(Source);
	if (!Depot || !Depot->Storage) return 0;
	return OutLoad ? Depot->Storage->TakeRounds(Rounds, Count, *OutLoad) : Depot->Storage->TakeLoad(Rounds, NAME_None, Count);
}


void UQRDefenceDirector::PutBackRounds(FName Rounds, int32 Count, const FVector& From, FName Load) const
{
	const UQRItemDefinition* Def = UQRItemDefinition::FindById(Rounds);
	AQRDefencePiece* Locker = NearestPlace(QRDefence::Place::Locker, From, QRDefence::PlaceReachCm);
	UQRInventoryComponent* Shelf = Locker ? Locker->Stock.Get() : nullptr;
	int32 Left = Count;
	if (Def && Shelf)
	{
		Left = Shelf->AddLoad(Def, Count, Load);
		Locker->NoteStock();
	}
	if (!Def || Left <= 0) return;
	const AQRDepotActor* Best = nullptr;
	double Near = TNumericLimits<double>::Max();
	for (const AQRDepotActor* Depot : UQRColonyActorIndex::Depots(this))
	{
		const double Away = Depot && Depot->Storage ? FVector::DistSquared2D(Depot->GetActorLocation(), From) : Near;
		if (Away < Near) { Near = Away; Best = Depot; }
	}
	if (Best) Best->Storage->AddLoad(Def, Left, Load);
}


// ─── Raiders ──────────────────────────────────────────

void UQRDefenceDirector::Enter(UQRRaidPartyAI* Raider)
{
	if (Raider) Raiders.AddUnique(Raider);
}


void UQRDefenceDirector::Leave(UQRRaidPartyAI* Raider)
{
	Raiders.RemoveAll([Raider](const TWeakObjectPtr<UQRRaidPartyAI>& One) { return !One.IsValid() || One.Get() == Raider; });
}


void UQRDefenceDirector::LookForRaiders()
{
	Raiders.RemoveAll([](const TWeakObjectPtr<UQRRaidPartyAI>& One)
		{ return !One.IsValid() || One->State == EQRRaidPartyState::Dead || !QRDefenceWork::Alive(One->GetOwner()); });
	Victims.Reset();
	UWorld* World = GetWorld();
	if (Raiders.Num() == 0 || !World) return;
	// One look round the world a second, for all of them together.
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* Player = It->Get();
		if (APawn* Pawn = Player ? Player->GetPawn() : nullptr) Victims.Add(Pawn);
	}
	for (TActorIterator<AQRNPCActor> It(World); It; ++It)
	{
		AQRNPCActor* Person = *It;
		if (!Person || Person->IsHidden() || (Person->Survival && Person->Survival->bIsDead)) continue;
		// People of other camps are nobody's prey: raiders come for the colony.
		if (Person->IsA<AQRCampPerson>() || Person->IsA<AQRCampEnvoy>() || Person->IsA<AQRCaptive>()) continue;
		if (!Person->FindComponentByClass<UQRRaidPartyAI>()) Victims.Add(Person);
	}
}


AActor* UQRDefenceDirector::NearestRaider(const FVector& From, float WithinCm) const
{
	AActor* Best = nullptr;
	double Near = FMath::Square(double(WithinCm));
	for (const TWeakObjectPtr<UQRRaidPartyAI>& One : Raiders)
	{
		const UQRRaidPartyAI* Raider = One.Get();
		AActor* Body = Raider ? Raider->GetOwner() : nullptr;
		if (!Body || Raider->State == EQRRaidPartyState::Dead || !Raider->IsRaiding()) continue;
		const double Away = FVector::DistSquared(Body->GetActorLocation(), From);
		if (Away >= Near || UQRFieldEffects::SmokeBetween(this, From, Body->GetActorLocation())) continue;
		Near = Away;
		Best = Body;
	}
	return Best;
}


AActor* UQRDefenceDirector::NearestVictim(const UQRRaidPartyAI& Raider, float WithinCm, const AActor* Not, bool bNotOnPosts) const
{
	const AActor* Me = Raider.GetOwner();
	if (!Me) return nullptr;
	const FVector Here = Me->GetActorLocation();
	const double Sight = FMath::Square(double(QRSky::SeenCm(this, WithinCm)));
	AActor* Best = nullptr;
	AActor* BestPlayer = nullptr;
	double Near = Sight, NearPlayer = TNumericLimits<double>::Max();
	for (const TWeakObjectPtr<AActor>& One : Victims)
	{
		AActor* Who = One.Get();
		if (!Who || Who == Me || Who == Not || Who->IsHidden() || !QRDefenceWork::Alive(Who)) continue;
		if (bNotOnPosts && PostHeldBy(Who)) continue;
		// Upstairs with no stairs up to them: somebody to shoot at, for who has a gun.
		if (!Raider.bMarksman && !PostHeldBy(Who) && !QRStairs::Reaches(GetWorld(), Here, Who->GetActorLocation())) continue;
		const double Away = FVector::DistSquared(Who->GetActorLocation(), Here);
		// Through smoke they only find somebody by ear.
		if (UQRFieldEffects::SmokeBetween(this, Here, Who->GetActorLocation()) &&
			Away > FMath::Square(double(QRNoise::HeardAtCm(Cast<APawn>(Who))))) continue;
		if (const APawn* Pawn = Cast<APawn>(Who); Pawn && Pawn->IsPlayerControlled())
		{
			// A crouch halves how far off they pick somebody out; a run is heard
			// half as far again.
			if (Away < NearPlayer && Away <= FMath::Square(double(QRNoise::NoticedAtCm(Pawn, WithinCm))))
			{
				NearPlayer = Away;
				BestPlayer = Who;
			}
		}
		else
		{
			// Somebody with camp fever coughs: found from twice as far.
			const UQRSurvivalComponent* Body = Who->FindComponentByClass<UQRSurvivalComponent>();
			const double Felt = Away * (Body && Body->HasInjury(EQRInjuryType::Fever) ? FMath::Square(QRFever::CoughDraw) : 1.0);
			if (Felt > Near) continue;
			Near = Felt;
			Best = Who;
		}
	}
	// A turret that fires is an enemy like any other, and a loud one. Whoever is
	// after goods walks past it, until it hits them (NoteHurtBy).
	for (const TWeakObjectPtr<AQRDefencePiece>& One : Pieces)
	{
		AQRDefencePiece* Gun = bNotOnPosts ? nullptr : One.Get();
		if (!Gun || Gun == Not || !Gun->CanBeHit() || Gun->GunNow() != QRDefence::GunState::Ready) continue;
		const double Away = FVector::DistSquared(Gun->GetActorLocation(), Here);
		const double Felt = Away * FMath::Square(double(QRDefence::GunDraw));
		if (Away > Sight || Felt > Near || UQRFieldEffects::SmokeBetween(this, Here, Gun->GetActorLocation())) continue;
		Near = Felt;
		Best = Gun;
	}
	// Players first, as ever.
	return BestPlayer ? BestPlayer : Best;
}


AActor* UQRDefenceDirector::RaiderFor(const AQRDefencePiece& Gun, const FVector& Muzzle) const
{
	const UWorld* World = GetWorld();
	if (!World || Raiders.Num() == 0) return nullptr;
	const QRDefence::Gun Kind = QRDefence::GunOf(Gun.GetPlace());
	const bool bNight = IsNight();
	const bool bLitHere = IsLit(Gun.GetActorLocation());
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRMountedGun), false, &Gun);
	if (Gun.GetWatcher()) Query.AddIgnoredActor(Gun.GetWatcher());
	AActor* Best = nullptr;
	double Near = TNumericLimits<double>::Max();
	for (const TWeakObjectPtr<UQRRaidPartyAI>& One : Raiders)
	{
		const UQRRaidPartyAI* Raider = One.Get();
		AActor* Body = Raider ? Raider->GetOwner() : nullptr;
		if (!Body || Raider->State == EQRRaidPartyState::Dead || !Raider->IsRaiding()) continue;
		const FVector At = Body->GetActorLocation() + FVector(0, 0, 40);
		const double Away = FVector::DistSquared(At, Muzzle);
		const double Reach = QRSky::SeenCm(this, QRDefence::GunReach(Kind, bNight, bLitHere || IsLit(At)));
		if (Away >= Near || Away > FMath::Square(Reach)) continue;
		const double Aside = FMath::FindDeltaAngleDegrees(Gun.GetActorRotation().Yaw, (At - Muzzle).Rotation().Yaw);
		if (FMath::Abs(Aside) > Kind.HalfArc || UQRFieldEffects::SmokeBetween(this, Muzzle, At)) continue;
		// A wall or one of our own in the way: it holds its fire.
		FHitResult Hit;
		if (World->LineTraceSingleByChannel(Hit, Muzzle, At, ECC_Visibility, Query) && Hit.GetActor() != Body) continue;
		Near = Away;
		Best = Body;
	}
	return Best;
}


void UQRDefenceDirector::WorkGuns()
{
	const AQRGameMode* Mode = Cast<AQRGameMode>(GetOwner());
	if (!Mode) return;
	const double Now = Mode->GetTotalGameHours();
	for (const TWeakObjectPtr<AQRDefencePiece>& One : Pieces)
	{
		AQRDefencePiece* Gun = One.Get();
		if (!Gun || !Gun->IsGun()) continue;
		bool bWanted = false;
		const int32 Shots = Gun->WorkGun(*this, Now, bWanted);
		const bool bSilent = bWanted && QRDefence::Neglected(Gun->GunNow());
		bool bTold = false;
		for (FRaid& Raid : Raids)
		{
			Raid.GunShots += Shots;
			if (!bSilent || Raid.Silent.Contains(Gun)) continue;
			Raid.Silent.Add(Gun);
			Raid.Facts.bGunSilent = true;
			if (!bTold) Tell(FString::Printf(TEXT("The %s on the %s side does not fire: %s."),
				*Gun->PrettyName().ToString().ToLower(), *SideOf(Gun->GetActorLocation()), ANSI_TO_TCHAR(QRDefence::GunWord(Gun->GunNow()))));
			bTold = true;
		}
	}
}


void UQRDefenceDirector::NoteWrecked(const AQRDefencePiece& Gun, const AActor* By)
{
	const UQRRaidPartyAI* Raider = By ? By->FindComponentByClass<UQRRaidPartyAI>() : nullptr;
	const FString Name = Gun.PrettyName().ToString();
	const FString Side = SideOf(Gun.GetActorLocation());
	if (FRaid* Raid = Raider ? RaidOf(*Raider) : nullptr) Raid->Broken.Add(FString::Printf(TEXT("%s (%s)"), *Name, *Side));
	Tell(FString::Printf(TEXT("They have wrecked the %s, %s side."), *Name.ToLower(), *Side));
}


const AQRDefencePiece* UQRDefenceDirector::PostThatSees(const FVector& At) const
{
	const bool bNight = IsNight();
	const bool bLit = IsLit(At);
	for (const TWeakObjectPtr<AQRDefencePiece>& One : Pieces)
	{
		const AQRDefencePiece* Post = One.Get();
		if (!Post || !Post->Manned()) continue;
		const FVector From = Post->GetActorLocation();
		if (FVector::DistSquared2D(From, At) <= FMath::Square(double(QRSky::SeenCm(this, QRDefence::SightCm(Post->GetPlace(), bNight, bLit || IsLit(From)) * QRWatchEyes::Of(Post))))) return Post;
	}
	return nullptr;
}


bool UQRDefenceDirector::CallDrill(FString& Out)
{
	const AQRGameMode* Mode = Cast<AQRGameMode>(GetOwner());
	FVector Anchor;
	if (!Mode || !Mode->GetColonyAnchor(Anchor)) { Out = TEXT("There is no camp to run a drill in yet."); return false; }
	if (Raiders.Num() > 0 || Raids.Num() > 0) { Out = TEXT("This is no time for a drill."); return false; }
	if (IsDrill()) { Out = TEXT("The drill is still running."); return false; }
	const double Now = Mode->GetTotalGameHours();
	if (Now - LastDrill < QRDefence::DrillGapHours)
	{
		Out = FString::Printf(TEXT("They have only just run one. Again in %d h."), FMath::CeilToInt32(QRDefence::DrillGapHours - (Now - LastDrill)));
		return false;
	}
	if (!NearestPlace(QRDefence::Place::SafeRoom, Anchor, QRDefence::PlaceReachCm) && !NearestPlace(QRDefence::Place::RallyPoint, Anchor, QRDefence::PlaceReachCm))
	{
		Out = TEXT("There is nowhere to run to. Build a safe room or a rally point first.");
		return false;
	}
	LastDrill = Now;
	DrillLeft = QRDefence::DrillSeconds;
	DrillGoing.Reset();
	DrillThere.Reset();
	DrillNowhere.Reset();
	UQRColonyBoardComponent::Noise(this, Anchor, QRDefence::Sound::Alarm);
	Tell(TEXT("A drill. Everybody but the watch goes where they would go in a raid."));
	Out = TEXT("The bell rings for a drill.");
	return true;
}

void UQRDefenceDirector::NoteDrill(const AActor& Who, bool bHasPlace, bool bThere)
{
	if (!IsDrill()) return;
	const AQRNPCActor* Person = Cast<AQRNPCActor>(&Who);
	const FString Name = Person ? Person->DisplayName.ToString() : Who.GetName();
	DrillGoing.Remove(Name);
	if (bThere) DrillThere.AddUnique(Name);
	else (bHasPlace ? DrillGoing : DrillNowhere).AddUnique(Name);
}

void UQRDefenceDirector::EndDrill(bool bBroken)
{
	const int32 Took = FMath::RoundToInt(QRDefence::DrillSeconds - FMath::Max(DrillLeft, 0.0f));
	DrillLeft = 0.0f;
	if (bBroken) { Tell(TEXT("The drill is over. This is real!")); return; }
	const int32 Safe = DrillThere.Num(), Called = Safe + DrillGoing.Num() + DrillNowhere.Num();
	if (Called == 0) { Tell(TEXT("The drill is over. Nobody was in the camp to run it.")); return; }
	FString Line = FString::Printf(TEXT("The drill is over: %d of %d were safe after %d seconds."), Safe, Called, Took);
	if (DrillNowhere.Num() > 0) Line += FString::Printf(TEXT(" No place to go to: %s."), *FString::Join(DrillNowhere, TEXT(", ")));
	if (DrillGoing.Num() > 0) Line += FString::Printf(TEXT(" Still on the way: %s."), *FString::Join(DrillGoing, TEXT(", ")));
	Tell(Line);
	if (!QRDefence::DrillWentWell(Called, Safe)) return;
	UQRMissionDirector::Note(this, "Drills");
	if (UQRCampLife* Life = UQRCampLife::Get(this)) Life->Relieve(QRStrain::DrillDone);
}


void UQRDefenceDirector::WatchAndWarn(float Seconds)
{
	AlarmLeft = FMath::Max(0.0f, AlarmLeft - Seconds);
	if (Raiders.Num() == 0) return;
	const bool bNight = IsNight();
	const AQRDefencePiece* SeenFrom = nullptr;
	AActor* Spotted = nullptr;
	for (const TWeakObjectPtr<AQRDefencePiece>& One : Pieces)
	{
		const AQRDefencePiece* Post = One.Get();
		if (!Post || !Post->Manned()) continue;
		const FVector At = Post->GetActorLocation();
		if (AActor* Near = NearestRaider(At, QRSky::SeenCm(this, QRDefence::SightCm(Post->GetPlace(), bNight, IsLit(At)) * QRWatchEyes::Of(Post))))
		{
			SeenFrom = Post;
			Spotted = Near;
			break;
		}
	}
	if (!Spotted)
	{
		const AQRGameMode* Mode = Cast<AQRGameMode>(GetOwner());
		FVector Anchor;
		if (Mode && Mode->GetColonyAnchor(Anchor)) Spotted = NearestRaider(Anchor, QRSky::SeenCm(this, QRDefence::CallCm));
	}
	if (!Spotted) return;
	if (AlarmLeft <= 0.0f) Rings = 4;
	AlarmLeft = 15.0f;
	if (Rings > 0 && SeenFrom)
	{
		--Rings;
		UQRColonyBoardComponent::Noise(this, SeenFrom->DeckAt(), QRDefence::Sound::Alarm);
	}

	const UQRRaidPartyAI* First = Spotted->FindComponentByClass<UQRRaidPartyAI>();
	FRaid* Raid = First ? RaidOf(*First) : nullptr;
	if (!Raid || Raid->bToldComing) return;
	Raid->bToldComing = true;
	int32 Many = 0;
	for (const TWeakObjectPtr<UQRRaidPartyAI>& One : Raid->Party)
		if (One.IsValid() && One->State != EQRRaidPartyState::Dead) ++Many;
	const FString Side = SideOf(Spotted->GetActorLocation());
	const FText Whose = Raid->Camp.IsValid() ? Raid->Camp->DisplayName : FText::FromString(TEXT("another camp"));
	if (SeenFrom && SeenFrom->GetWatcher())
	{
		// From up there one can see where they are heading as well.
		Tell(FString::Printf(TEXT("%s %s: %d raiders from %s, coming from the %s. They are after %s!"),
			*SeenFrom->GetWatcher()->DisplayName.ToString(), SeenFrom->IsGun() ? TEXT("in the gun nest") : TEXT("on the watch post"), Many, *Whose.ToString(), *Side, QRDefenceWork::WordsFor(Raid->Goal)));
	}
	else
	{
		Tell(FString::Printf(TEXT("Raid! %d raiders from %s are at the houses, on the %s side."), Many, *Whose.ToString(), *Side));
	}
}


// ─── What the camps see ───────────────────────────────

void UQRDefenceDirector::TakeALook() const
{
	using namespace QRDefenceWork;
	UWorld* World = GetWorld();
	const AQRGameMode* Mode = Cast<AQRGameMode>(GetOwner());
	if (!World || !Mode) return;
	const double Now = World->GetTimeSeconds();
	if (Now - SeenAt < LookSeconds && Now >= SeenAt) return;
	SeenAt = Now;
	Seen = QRDefence::Look();
	Lamps.Reset();

	auto CountIn = [this](const UQRInventoryComponent* Store)
	{
		if (!Store) return;
		for (const UQRItemInstance* Item : Store->Items)
		{
			if (!Item || !Item->IsValid()) continue;
			switch (AQRDefencePiece::GoodOf(Item->Definition))
			{
			case Good::Food:     Seen.Food += Item->Quantity; break;
			case Good::Medicine: Seen.Medicine += Item->Quantity; break;
			case Good::Rounds:   Seen.Rounds += Item->Quantity; break;
			case Good::Remnant:  Seen.Remnant += Item->Quantity; break;
			default: break;
			}
		}
	};
	for (const AQRDepotActor* Depot : UQRColonyActorIndex::Depots(this)) if (Depot) CountIn(Depot->Storage);
	for (const TWeakObjectPtr<AQRDefencePiece>& One : Pieces)
	{
		if (One.IsValid() && One->GetPlace() == Place::Locker) CountIn(One->Stock);
		if (One.IsValid() && One->IsGun() && One->GunNow() == QRDefence::GunState::Ready) ++Seen.Guns;
	}
	for (TActorIterator<AQRArmoryRackActor> It(World); It; ++It) Seen.Kits += It->GetKitsAvailable();

	TArray<FVector> Doorways, Doors;
	for (TActorIterator<AQRFramePiece> It(World); It; ++It)
	{
		const FVector At = It->GetActorLocation();
		if (It->PlanId() == AQRFramePiece::LampId() && !It->LampOff()) Lamps.Add(FVector4(At.X, At.Y, At.Z, 900.0));
		if (It->NeedsRepair()) ++Seen.Weak;
		if (It->LetsThrough() && !It->Broken()) ++Seen.Open;
		if (It->IsDoorway()) Doorways.Add(At);
		else if (It->IsDoor()) Doors.Add(At);
	}
	for (const FVector& Way : Doorways)
		if (!Doors.ContainsByPredicate([&Way](const FVector& Door) { return FVector::DistSquared(Way, Door) < 100.0; })) ++Seen.Open;
	if (const UQRPowerGridSubsystem* Grid = UQRPowerGridSubsystem::Get(this))
	{
		for (const TWeakObjectPtr<AQRPowerPiece>& One : Grid->GetPieces())
		{
			const AQRPowerPiece* Piece = One.Get();
			if (!Piece) continue;
			const FVector At = Piece->GetActorLocation();
			if (Piece->GetKind() == QRPower::Kind::Floodlight && Piece->bLive) Lamps.Add(FVector4(At.X, At.Y, At.Z, 2200.0));
			const QRPower::State State = QRPower::State(Piece->GridState);
			Seen.bPowerFailing |= State == QRPower::State::NoPower || State == QRPower::State::Brownout;
		}
	}
	Seen.Lights = Lamps.Num();
	const bool bNight = IsNight();
	for (const AQRNPCColonist* Person : UQRColonyActorIndex::Colonists(this))
	{
		if (Person && Person->ColonistRole == EQRNPCRole::Guard && Person->CanWorkJob() && !Person->IsSpent() && OnShift(Person)) ++Seen.Guards;
	}
	Seen.bNight = bNight;
	Seen.bStorm = Mode->Weather && Mode->Weather->HasActiveEvent();
}


const QRDefence::Look& UQRDefenceDirector::ColonyLook() const
{
	TakeALook();
	return Seen;
}


float UQRDefenceDirector::Temptation(EQRRaidExperienceTier Tier) const
{
	return QRDefence::Temptation(ColonyLook(), UQRRaidPartyAI::TierOf(Tier));
}


// ─── A party in the field ─────────────────────────────

UQRDefenceDirector::FRaid* UQRDefenceDirector::RaidFor(const FName& CampId, int32 Serial)
{
	return Raids.FindByPredicate([&CampId, Serial](const FRaid& One) { return One.Serial == Serial && One.CampId == CampId; });
}


UQRDefenceDirector::FRaid* UQRDefenceDirector::RaidOf(const UQRRaidPartyAI& Raider)
{
	return Raider.IsRaiding() ? RaidFor(Raider.SourceCampId, Raider.RaidSerial) : nullptr;
}


int32 UQRDefenceDirector::HeldBy(const AActor* Store, QRDefence::Goal Goal)
{
	using namespace QRDefenceWork;
	if (!IsValid(Store)) return 0;
	if (const AQRArmoryRackActor* Rack = Cast<AQRArmoryRackActor>(Store)) return Goal == QRDefence::Goal::Armory ? Rack->GetKitsAvailable() : 0;
	const Good What = GoodFor(Goal);
	const UQRInventoryComponent* Shelf = nullptr;
	if (const AQRDefencePiece* Locker = Cast<AQRDefencePiece>(Store)) Shelf = Locker->Stock;
	else if (const AQRDepotActor* Depot = Cast<AQRDepotActor>(Store)) Shelf = Depot->Storage;
	int32 Total = 0;
	if (Shelf)
		for (const UQRItemInstance* Item : Shelf->Items)
			if (Item && Item->IsValid() && AQRDefencePiece::GoodOf(Item->Definition) == What) Total += Item->Quantity;
	return Total;
}


AActor* UQRDefenceDirector::StoreFor(const FRaid& Raid, QRDefence::Goal Goal, const FVector& From, const AActor* Not) const
{
	using namespace QRDefenceWork;
	TArray<AActor*> Known;
	if (Goal == QRDefence::Goal::None) return nullptr;
	if (Goal == QRDefence::Goal::Armory)
	{
		for (TActorIterator<AQRArmoryRackActor> It(GetWorld()); It; ++It) Known.Add(*It);
	}
	else for (AQRDepotActor* Depot : UQRColonyActorIndex::Depots(this)) Known.Add(Depot);
	if (Goal == QRDefence::Goal::Ammo)
	{
		for (const TWeakObjectPtr<AQRDefencePiece>& One : Pieces)
			if (One.IsValid() && One->GetPlace() == Place::Locker) Known.Add(One.Get());
	}
	AActor* Best = nullptr;
	double Most = -1.0e9;
	for (AActor* Store : Known)
	{
		const int32 Held = Store == Not ? 0 : HeldBy(Store, Goal);
		// Only what belongs to this colony, not a depot across the map.
		if (Held <= 0 || FVector::DistSquared2D(Store->GetActorLocation(), Raid.Anchor) > FMath::Square(25000.0)) continue;
		const double Metres = FVector::Dist2D(Store->GetActorLocation(), From) * 0.01;
		// Beginners take the first shelf they come to; others the best one.
		const double Score = Raid.Tier == Tier::Inexperienced ? -Metres
			: 100.0 * FMath::Min(1.5, double(Held) / QRDefence::Plenty(Goal)) - 0.5 * Metres;
		if (Score <= Most) continue;
		Most = Score;
		Best = Store;
	}
	return Best;
}


bool UQRDefenceDirector::WayIn(const FRaid& Raid, const FVector& From, const AActor& Store, FVector& OutBefore, FVector& OutBehind, bool& bOutOpen) const
{
	using namespace QRDefenceWork;
	UWorld* World = GetWorld();
	FVector Goal = Store.GetActorLocation();
	const FVector Out = (From - Goal).GetSafeNormal2D();
	if (!World || Out.IsNearlyZero()) return false;
	// The doors of a house are on its lowest floor, wherever the store is.
	Goal.Z = QRStairs::Street(*World, Goal);
	// Is there a wall in the way at all?
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRRaidWayIn), false, &Store);
	const FVector Chest(0, 0, 90);
	if (!World->LineTraceSingleByChannel(Hit, Goal + Out * StoreRoomCm + Chest, Goal + Chest, ECC_WorldStatic, Query)
		|| !Cast<AQRFramePiece>(Hit.GetActor())) return false;

	TArray<AQRFramePiece*> Round;
	for (TActorIterator<AQRFramePiece> It(World); It; ++It)
		if (FVector::DistSquared2D(It->GetActorLocation(), Goal) <= FMath::Square(StoreRoomCm)
			&& FMath::Abs(It->GetActorLocation().Z - Goal.Z) < 200.0) Round.Add(*It);
	const AQRFramePiece* Best = nullptr;
	double Least = TNumericLimits<double>::Max();
	for (const AQRFramePiece* Piece : Round)
	{
		const FVector At = Piece->GetActorLocation();
		double Effort = 0.0;
		if (Piece->IsDoorway())
		{
			const bool bHung = Round.ContainsByPredicate([&At](const AQRFramePiece* Other)
				{ return Other->IsDoor() && FVector::DistSquared(Other->GetActorLocation(), At) < 100.0; });
			if (bHung) continue;   // its door is looked at by itself
		}
		else if (Piece->Breakable()) Effort = Piece->HpLeft();
		else continue;
		// The far side of the house is a longer walk under fire.
		Effort += 0.15 * FVector::Dist2D(At, From);
		if (Effort >= Least) continue;
		Least = Effort;
		Best = Piece;
	}
	if (!Best) return false;
	FVector Outward = Best->GetActorForwardVector().GetSafeNormal2D();
	const FVector Gap = Best->GetActorLocation();
	if (FVector::DotProduct(Outward, Goal - Gap) > 0.0) Outward = -Outward;
	OutBefore = Gap + Outward * 190.0;
	OutBehind = Gap - Outward * 130.0;
	bOutOpen = Best->IsDoorway() || Best->LetsThrough();
	return true;
}


void UQRDefenceDirector::PlanWay(const FRaid& Raid, UQRRaidPartyAI& Raider) const
{
	using QRDefence::Part;
	const AActor* Store = Raider.Store.Get();
	const FVector Goal = Store ? Store->GetActorLocation() : Raid.Anchor;
	const AActor* Body = Raider.GetOwner();
	FVector From = Body ? Body->GetActorLocation() : Raid.Stage;
	const FVector In = (Goal - Raid.Stage).GetSafeNormal2D();
	const FVector Side = FVector(-In.Y, In.X, 0.0) * ((Raid.Serial & 2) ? 1.0 : -1.0);
	Raider.Route.Reset();
	// Out of the first house before going to the next.
	if (Raider.bInside) Raider.Route.Append(Raider.WayOut);
	Raider.WayOut.Reset();
	Raider.bInside = false;
	Raider.bClimbed = false;
	Raider.bByOpenWay = false;
	const bool bFresh = FVector::DistSquared2D(From, Goal) > FMath::Square(10000.0);
	if (Raider.Part == Part::Decoy)
	{
		// Round to one side of the camp, while the flank comes in from the other.
		Raider.Route.Add(Raid.Anchor - In * 4000.0 - Side * 6500.0);
		Raider.Route.Add(Raid.Anchor - Side * 3500.0);
		return;
	}
	if (Raider.Part == Part::Flank && bFresh)
	{
		Raider.Route.Add(Goal - In * 3500.0 + Side * 6000.0);
		From = Raider.Route.Last();
	}
	FVector Before, Behind;
	bool bOpen = false;
	if (Store && Raid.Tier != QRDefence::Tier::Inexperienced && WayIn(Raid, From, *Store, Before, Behind, bOpen))
	{
		Raider.Route.Add(Before);
		Raider.Route.Add(Behind);
		Raider.WayOut = { Behind, Before };
		Raider.bByOpenWay = bOpen;
	}
	Raider.Route.Add(Goal);
}


void UQRDefenceDirector::RaidFielded(AQRFactionCamp& Camp, const FQRRaidPlan& Plan, const TArray<UQRRaidPartyAI*>& Party)
{
	const AQRGameMode* Mode = Cast<AQRGameMode>(GetOwner());
	if (!Mode || Party.Num() == 0) return;
	FRaid& Raid = Raids.AddDefaulted_GetRef();
	Raid.Serial = Plan.RaidSerial;
	Raid.Camp = &Camp;
	Raid.CampId = Plan.SourceCampId;
	Raid.Tier = UQRRaidPartyAI::TierOf(Plan.Experience);
	Raid.Size = Party.Num();
	Raid.Stage = Party[0]->CampOrigin;
	if (!Mode->GetColonyAnchor(Raid.Anchor)) Raid.Anchor = Plan.TargetLocation;
	Raid.bNight = IsNight();
	// Less than a day's food in their own stores.
	Raid.bHungry = Camp.Sim && Camp.Sim->StoredDays(QRCamp::Food) < 1.0f;
	Raid.Morale = Mode->ColonyState ? Mode->ColonyState->ColonyMorale : 50.0f;

	SeenAt = -1.0e9;   // as it is now, not as it was
	const QRDefence::Look& Now = ColonyLook();
	for (const QRDefence::Goal What : QRDefence::Goals) Raid.Had[static_cast<int32>(What)] = Now.Have(What);
	Raid.Goal = QRDefence::PickGoal(Now, Raid.Tier, Raid.bHungry);
	if (!StoreFor(Raid, Raid.Goal, Raid.Stage, nullptr)) Raid.Goal = QRDefence::Goal::None;
	Raid.Facts.bPost = HasPlace(QRDefence::Place::WatchPost);
	Raid.Facts.bPostManned = Pieces.ContainsByPredicate([](const TWeakObjectPtr<AQRDefencePiece>& One) { return One.IsValid() && One->Manned(); });
	Raid.Facts.bSafeRoom = HasPlace(QRDefence::Place::SafeRoom);
	Raid.Facts.bRallyPoint = HasPlace(QRDefence::Place::RallyPoint);
	Raid.Facts.bLocker = HasPlace(QRDefence::Place::Locker);
	Raid.Facts.bAllInOneStore = UQRColonyActorIndex::Depots(this).Num() == 1;

	const bool bLed = Party[0]->bCampLeader;
	for (int32 I = 0; I < Party.Num(); ++I)
	{
		UQRRaidPartyAI* Raider = Party[I];
		Raid.Party.Add(Raider);
		// With nothing worth taking there are no parts to play: they come to hurt.
		Raider->Part = Raid.Goal == QRDefence::Goal::None ? QRDefence::Part::Take
			: QRDefence::PartOf(I, Party.Num(), Raid.Tier, (Raid.Serial & 1) != 0, bLed);
		Raider->Goal = Raid.Goal;
		Raider->Store = Raider->Part == QRDefence::Part::Decoy ? nullptr : StoreFor(Raid, Raid.Goal, Raid.Stage, nullptr);
		PlanWay(Raid, *Raider);
		Raider->StartRoute();
	}

	for (AQRNPCColonist* Person : UQRColonyActorIndex::Colonists(this))
	{
		if (!Person || !Person->bRecruited || Person->IsColonistDead()) continue;
		if (Person->ColonistRole == EQRNPCRole::Guard && Person->CanWorkJob()) ++Raid.Facts.Guards;   // on shift or not
		if (!Person->Survival || Person->IsOnTrip()) continue;
		FBody& Body = Raid.People.AddDefaulted_GetRef();
		Body.Actor = Person;
		Body.Name = Person->DisplayName.ToString();
		Body.Health = Person->Survival->Health;
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* Player = It->Get();
		APawn* Pawn = Player ? Player->GetPawn() : nullptr;
		const UQRSurvivalComponent* Life = Pawn ? Pawn->FindComponentByClass<UQRSurvivalComponent>() : nullptr;
		if (!Life || Life->bIsDead) continue;
		FBody& Body = Raid.People.AddDefaulted_GetRef();
		Body.Actor = Pawn;
		Body.Name = Player->PlayerState ? Player->PlayerState->GetPlayerName() : FString(TEXT("You"));
		Body.Health = Life->Health;
	}
	UE_LOG(LogTemp, Log, TEXT("[QRDefence] raid %d from %s: %d raiders after %s"), Raid.Serial,
		*Raid.CampId.ToString(), Raid.Size, QRDefenceWork::WordsFor(Raid.Goal));
}


void UQRDefenceDirector::CallOff(FRaid& Raid, bool bNow)
{
	Raid.bLeaving = true;
	// Taking somebody off the field may close the raid: work from a copy.
	const TArray<TWeakObjectPtr<UQRRaidPartyAI>> Party = Raid.Party;
	for (const TWeakObjectPtr<UQRRaidPartyAI>& One : Party)
	{
		UQRRaidPartyAI* Raider = One.Get();
		if (!Raider || Raider->State == EQRRaidPartyState::Dead) continue;
		if (bNow) Raider->TakeOffField();
		else Raider->SendHome();
	}
}


void UQRDefenceDirector::CallOffAll()
{
	// By number: taking the last of them off the field closes a raid.
	for (int32 I = Raids.Num() - 1; I >= 0; --I) if (Raids.IsValidIndex(I)) CallOff(Raids[I], /*bNow*/ true);
}

void UQRDefenceDirector::MindRaid(FRaid& Raid, float Seconds)
{
	using QRDefence::Leave;
	Raid.Seconds += Seconds;

	// Who was hurt, and what they were doing at the time.
	for (FBody& Body : Raid.People)
	{
		AActor* Who = Body.Actor.Get();
		const UQRSurvivalComponent* Life = Who ? Who->FindComponentByClass<UQRSurvivalComponent>() : nullptr;
		if (!Life || Body.bDead) continue;
		if (Life->bIsDead) Body.bDead = true;
		if (!Body.bDead && (Body.bCounted || Life->Health > Body.Health - 8.0f)) continue;
		if (Body.bCounted) continue;
		Body.bCounted = true;
		const UQRCivilianReactionComponent* Nerve = Who->FindComponentByClass<UQRCivilianReactionComponent>();
		if (Nerve && (Nerve->Mode == EQRCivilianMode::Hide || Nerve->Mode == EQRCivilianMode::Flee)) ++Raid.Facts.HurtHiding;
	}

	QRDefence::Party Count;
	Count.Size = Raid.Size;
	Count.Lost = Raid.Lost;
	Count.Seconds = Raid.Seconds;
	Count.bLeaderDown = Raid.bLeaderDown;
	Count.bNothingLeft = Raid.bNothingLeft;
	bool bAnybody = false;
	for (const TWeakObjectPtr<UQRRaidPartyAI>& One : Raid.Party)
	{
		const UQRRaidPartyAI* Raider = One.Get();
		if (!Raider || Raider->State == EQRRaidPartyState::Dead) continue;
		bAnybody = true;
		if (Raider->IsLaden()) ++Count.Laden;
		if (Raider->WantsGoods()) ++Count.Takers;
	}
	// Nobody left to carry anything: the others have nothing to wait for.
	if (Raid.Goal != QRDefence::Goal::None && Count.Takers == 0 && Count.Laden == 0) Count.bNothingLeft = true;
	if (!bAnybody)
	{
		// Pulled without a word (a load, a level change): nothing to report.
		const int32 Serial = Raid.Serial;
		const FName CampId = Raid.CampId;
		Raids.RemoveAll([Serial, &CampId](const FRaid& One) { return One.Serial == Serial && One.CampId == CampId; });
		return;
	}
	const AQRFactionCamp* Camp = Raid.Camp.Get();
	if (!Raid.bLeaving && Camp && !Camp->MayRaidColony())
	{
		Raid.bTurnedBack = true;
		Tell(FString::Printf(TEXT("The raiders from %s break off. Their camp has no quarrel with you any more."), *Camp->DisplayName.ToString()));
		CallOff(Raid, false);
		return;
	}
	const Leave What = QRDefence::ShouldLeave(Count, Raid.Tier, Raid.bHungry);
	if (What == Leave::Gone) CallOff(Raid, true);
	else if (What != Leave::Stay && !Raid.bLeaving)
	{
		if (What == Leave::Beaten || What == Leave::LeaderDown) Tell(TEXT("The raiders have had enough. They are running."));
		CallOff(Raid, false);
	}
}


bool UQRDefenceDirector::Loot(UQRRaidPartyAI& Raider)
{
	using namespace QRDefenceWork;
	FRaid* Raid = RaidOf(Raider);
	AActor* Store = Raider.Store.Get();
	UQRInventoryComponent* Sack = Raider.OpenSack();
	if (!Raid || !IsValid(Store) || !Sack || Raider.Goal == Goal::None) return false;
	const int32 Row = static_cast<int32>(Raider.Goal);
	const Tier Skill = Raid->Tier;
	int32 Allowed = QRDefence::MayTake(FMath::Max(Raid->Had[Row], HeldBy(Store, Raider.Goal) + Raid->Taken[Row]), Raid->Taken[Row], Skill);
	int32 Got = 0;
	if (AQRArmoryRackActor* Rack = Cast<AQRArmoryRackActor>(Store))
	{
		const UQRItemDefinition* Kit = UQRItemDefinition::FindById(AQRArmoryRackActor::KitItemId());
		const float Each = Kit ? FMath::Max(0.1f, Kit->MassKg) : 3.0f;
		const int32 Hands = FMath::Max(1, FMath::FloorToInt((QRDefence::CarryKg(Skill) - Raider.SackKg()) / Each));
		Got = Kit ? Rack->StealKits(FMath::Min(Allowed, Hands)) : 0;
		int32 Left = 0;
		if (Got > 0) Sack->TryAddByDefinition(Kit, Got, Left);
		if (Got > 0)
		{
			Raid->Facts.bArmoryRobbed = true;
			Raid->Facts.bArmoryFarOut = FVector::Dist2D(Store->GetActorLocation(), Raid->Anchor) > 3500.0;
		}
	}
	else
	{
		AQRDefencePiece* Locker = Cast<AQRDefencePiece>(Store);
		const AQRDepotActor* Depot = Cast<AQRDepotActor>(Store);
		UQRInventoryComponent* Shelf = Locker ? Locker->Stock.Get() : Depot ? Depot->Storage.Get() : nullptr;
		if (!Shelf) return false;
		const Good What = GoodFor(Raider.Goal);
		const TArray<TObjectPtr<UQRItemInstance>> Stacks = Shelf->Items;
		for (UQRItemInstance* Item : Stacks)
		{
			if (Allowed <= 0) break;
			if (!Item || !Item->IsValid() || AQRDefencePiece::GoodOf(Item->Definition) != What) continue;
			const float Each = FMath::Max(0.001f, Item->Definition->MassKg);
			const float Room = QRDefence::CarryKg(Skill) - Raider.SackKg();
			int32 Count = FMath::Min3(Item->Quantity, Allowed, FMath::FloorToInt(Room / Each));
			// One big thing on its own, by those who know what it is worth.
			if (Count <= 0 && !Raider.IsLaden() && Each <= QRDefence::HeavyKg(Skill)) Count = 1;
			if (Count <= 0) continue;
			const int32 Moved = Shelf->TransferStackTo(Sack, Item, Count);
			Got += Moved;
			Allowed -= Moved;
		}
		if (Locker) Locker->NoteStock();
	}
	if (Got <= 0) return false;
	Raid->Taken[Row] += Got;
	if (Raid->bNight && !IsLit(Store->GetActorLocation())) Raid->Facts.bDarkThere = true;
	if (Raider.bByOpenWay) Raid->Facts.bCameByOpenWay = true;
	return true;
}


bool UQRDefenceDirector::NextStore(UQRRaidPartyAI& Raider)
{
	using namespace QRDefenceWork;
	FRaid* Raid = RaidOf(Raider);
	const AActor* Body = Raider.GetOwner();
	if (!Raid || Raid->bLeaving || !Body || !Raider.WantsGoods()) return false;
	const FVector Here = Body->GetActorLocation();
	const int32 Row = static_cast<int32>(Raider.Goal);
	AActor* Store = nullptr;
	if (Raider.StoresTried < 3 && QRDefence::MayTake(Raid->Had[Row], Raid->Taken[Row], Raid->Tier) > 0)
		Store = StoreFor(*Raid, Raider.Goal, Here, Raider.Store.Get());
	if (!Store && Raider.StoresTried < 3)
	{
		// Something else, then: once, and only what is really there now.
		Raider.StoresTried = 3;
		SeenAt = -1.0e9;
		QRDefence::Look Rest = ColonyLook();
		switch (Raider.Goal)
		{
		case Goal::Food:     Rest.Food = 0; break;
		case Goal::Medicine: Rest.Medicine = 0; break;
		case Goal::Ammo:     Rest.Rounds = 0; break;
		case Goal::Armory:   Rest.Kits = 0; break;
		case Goal::Remnant:  Rest.Remnant = 0; break;
		default: break;
		}
		const Goal Other = QRDefence::PickGoal(Rest, Raid->Tier, Raid->bHungry);
		Store = StoreFor(*Raid, Other, Here, nullptr);
		if (Store) Raider.Goal = Other;
	}
	if (!Store)
	{
		Raid->bNothingLeft = true;
		return false;
	}
	++Raider.StoresTried;
	Raider.Store = Store;
	PlanWay(*Raid, Raider);
	return true;
}


void UQRDefenceDirector::NoteHammering(const UQRRaidPartyAI& Raider, const AQRFramePiece& Piece)
{
	FRaid* Raid = RaidOf(Raider);
	if (Raid && !Raid->WasWorn.Contains(&Piece)) Raid->WasWorn.Add(&Piece, Piece.NeedsRepair());
}


void UQRDefenceDirector::NoteBroken(const UQRRaidPartyAI& Raider, const AQRFramePiece& Piece)
{
	FRaid* Raid = RaidOf(Raider);
	if (!Raid) return;
	const bool* Worn = Raid->WasWorn.Find(&Piece);
	const FQRBuildPieceRow* Plan = AQRFramePiece::Plans().Find(Piece.PlanId());
	const FString Name = Plan ? Plan->DisplayName.ToString() : FString(TEXT("Wall"));
	const FString Side = SideOf(Piece.GetActorLocation());
	Raid->Broken.Add(FString::Printf(TEXT("%s (%s)"), *Name, *Side));
	++Raid->Facts.Broken;
	Raid->Facts.bWasWorn |= Worn && *Worn;
	if (Raid->bNight && !IsLit(Piece.GetActorLocation())) Raid->Facts.bDarkThere = true;
	if (!Raid->bToldBreach)
	{
		Raid->bToldBreach = true;
		Tell(FString::Printf(TEXT("They have broken through: %s, %s side."), *Name.ToLower(), *Side));
	}
}


void UQRDefenceDirector::NoteDropped(const UQRRaidPartyAI& Raider, FName Item, int32 Count)
{
	if (FRaid* Raid = RaidOf(Raider)) Raid->Dropped.FindOrAdd(Item) += Count;
}


void UQRDefenceDirector::NoteTakenHome(const UQRRaidPartyAI& Raider, FName Item, int32 Count)
{
	if (FRaid* Raid = RaidOf(Raider)) Raid->TakenHome.FindOrAdd(Item) += Count;
}


void UQRDefenceDirector::NoteLost(const UQRRaidPartyAI& Raider)
{
	FRaid* Raid = RaidOf(Raider);
	if (!Raid) return;
	++Raid->Lost;
	if (Raider.bCampLeader) Raid->bLeaderDown = true;
}


void UQRDefenceDirector::NoteRanDry(const AActor& Fighter)
{
	for (FRaid& Raid : Raids) ++Raid.Facts.RanDry;
}


void UQRDefenceDirector::NoteNoKit(const AActor& Fighter)
{
	for (FRaid& Raid : Raids) ++Raid.Facts.NoKit;
}


void UQRDefenceDirector::NoteBareShelter()
{
	for (FRaid& Raid : Raids) ++Raid.Facts.BareShelter;
}


// ─── The report ───────────────────────────────────────

bool UQRDefenceDirector::RaidOver(int32 Serial, const AQRFactionCamp& Camp, bool bDefeated, int32 Survivors)
{
	const int32 At = Raids.IndexOfByPredicate([Serial, &Camp](const FRaid& One) { return One.Serial == Serial && One.Camp.Get() == &Camp; });
	if (At == INDEX_NONE) return false;
	const FRaid Done = Raids[At];
	Raids.RemoveAt(At);
	WriteReport(Done, Camp, bDefeated, Survivors);
	return true;
}


void UQRDefenceDirector::WriteReport(const FRaid& Raid, const AQRFactionCamp& Camp, bool bDefeated, int32 Survivors)
{
	using namespace QRDefenceWork;
	const AQRGameMode* Mode = Cast<AQRGameMode>(GetOwner());
	if (!Mode) return;
	TArray<FString> Dead, Hurt;
	for (const FBody& Body : Raid.People)
	{
		if (Body.bDead) Dead.Add(Body.Name);
		else if (Body.bCounted) Hurt.Add(Body.Name);
	}
	QRDefence::Facts Facts = Raid.Facts;
	Facts.Stolen = Raid.TakenHome.Num();
	Facts.HurtOrDead = Dead.Num() + Hurt.Num();
	if (Facts.Broken > 0) Facts.bCameByOpenWay = false;

	FQRRaidReport Report;
	Report.Day = Mode->DayNumber;
	Report.Hour = QRWorldClock::HourOfDay(Mode->GetDayProgress());
	const FString Whose = Camp.DisplayName.ToString();
	Report.Title = FString::Printf(TEXT("Raid from %s"), *Whose);
	Report.bLoss = Facts.Stolen > 0 || Dead.Num() > 0;

	Report.Lines.Add(FString::Printf(TEXT("%d came from the %s for %s. %d fell, %d got away."), Raid.Size, *SideOf(Raid.Stage),
		WordsFor(Raid.Goal), Raid.Lost, FMath::Max(0, Survivors)));
	if (Raid.bTurnedBack) Report.Lines.Add(TEXT("They broke off when their camp made its peace with you."));
	Report.Lines.Add(Facts.Stolen > 0
		? FString::Printf(TEXT("Stolen: %s. It is at %s now."), *Counted(Raid.TakenHome, 6), *Whose)
		: FString(TEXT("Nothing was stolen.")));
	if (Raid.Dropped.Num() > 0)
		Report.Lines.Add(FString::Printf(TEXT("Dropped by those who fell, still on the ground: %s."), *Counted(Raid.Dropped, 6)));
	if (Raid.Broken.Num() > 0) Report.Lines.Add(FString::Printf(TEXT("Broken: %s."), *Joined(Raid.Broken)));
	if (Raid.GunShots > 0) Report.Lines.Add(FString::Printf(TEXT("The mounted guns fired %d rounds."), Raid.GunShots));
	if (Dead.Num() > 0) Report.Lines.Add(FString::Printf(TEXT("Dead: %s."), *Joined(Dead)));
	if (Hurt.Num() > 0) Report.Lines.Add(FString::Printf(TEXT("Hurt: %s."), *Joined(Hurt)));
	if (Dead.Num() + Hurt.Num() == 0) Report.Lines.Add(TEXT("Nobody was hurt."));

	if (UQRColonyStateComponent* Colony = Mode->ColonyState)
	{
		Colony->ApplyColonyMoraleEvent(QRDefence::OutcomeMorale(bDefeated, Facts.Stolen, Facts.Broken, Facts.HurtOrDead));
		const int32 Was = FMath::RoundToInt(Raid.Morale), Is = FMath::RoundToInt(Colony->ColonyMorale);
		Report.Lines.Add(Was == Is ? FString::Printf(TEXT("Morale stays at %d."), Is)
			: FString::Printf(TEXT("Morale: %d, it was %d."), Is, Was));
	}
	if (UQRCampLife* Life = UQRCampLife::Get(this)) Life->RaidEnded(Report.bLoss);
	QRDefence::Advice Told[2];
	const int32 Many = QRDefence::Advise(Facts, Told);
	for (int32 I = 0; I < Many; ++I) Report.Advice.Add(AdviceText(Told[I]));

	// One line for everybody's screen; the rest is in the journal.
	FString Line = bDefeated ? FString::Printf(TEXT("The raid from %s is wiped out."), *Whose) : FString(TEXT("The raid is over."));
	if (Facts.Stolen > 0) Line += FString::Printf(TEXT(" Stolen: %s."), *Counted(Raid.TakenHome, 2));
	else Line += TEXT(" Nothing was stolen.");
	if (Raid.Broken.Num() > 0) Line += FString::Printf(TEXT(" Broken: %s."), Raid.Broken.Num() == 1 ? *Raid.Broken[0] : *FString::Printf(TEXT("%d pieces"), Raid.Broken.Num()));
	if (Dead.Num() > 0) Line += FString::Printf(TEXT(" Dead: %s."), *Joined(Dead));
	else if (Hurt.Num() > 0) Line += FString::Printf(TEXT(" %d hurt."), Hurt.Num());
	Tell(Line + TEXT(" The journal has the whole report."));

	Reports.Insert(Report, 0);
	if (Reports.Num() > QRDefence::ReportsKept) Reports.SetNum(QRDefence::ReportsKept);
	bPublished = false;
	Publish();
}


void UQRDefenceDirector::Publish() const
{
	if (bPublished) return;
	UQRColonyBoardComponent* Board = UQRColonyBoardComponent::Get(this);
	if (!Board) return;
	Board->Raids = Reports;
	bPublished = true;
}


void UQRDefenceDirector::Capture(FQRDefenceSaveData& Out) const
{
	Out.Reports = Reports;
}


void UQRDefenceDirector::CaptureSacks(TArray<FQRWorldItemSaveData>& Out) const
{
	for (const TWeakObjectPtr<UQRRaidPartyAI>& One : Raiders)
	{
		const UQRRaidPartyAI* Raider = One.Get();
		const AActor* Body = Raider ? Raider->GetOwner() : nullptr;
		if (!Body || !Raider->GetSack()) continue;
		FQRInventorySaveData Sack;
		FQRSaveSnapshot::CaptureInventory(Raider->GetSack(), Sack);
		for (const FQRItemSaveData& Item : Sack.Items)
		{
			FQRWorldItemSaveData& Drop = Out.AddDefaulted_GetRef();
			Drop.Item = Item;
			Drop.bHasInstanceState = true;
			Drop.Location = Body->GetActorLocation();
		}
	}
}


void UQRDefenceDirector::Restore(const FQRDefenceSaveData& In)
{
	Reports = In.Reports;
	if (Reports.Num() > QRDefence::ReportsKept) Reports.SetNum(QRDefence::ReportsKept);
	// Raiders are not saved: a load takes them off the field.
	Raids.Reset();
	AlarmLeft = 0.0f;
	bPublished = false;
	SeenAt = -1.0e9;
}


// ─── What everybody hears ─────────────────────────────

void UQRColonyBoardComponent::Noise(const UObject* WorldContext, const FVector& At, QRDefence::Sound What)
{
	UQRColonyBoardComponent* Board = Get(WorldContext);
	if (Board && Board->GetOwner() && Board->GetOwner()->HasAuthority()) Board->Multicast_Noise(At, static_cast<uint8>(What));
}


void UQRColonyBoardComponent::Multicast_Noise_Implementation(FVector At, uint8 What)
{
	switch (static_cast<QRDefence::Sound>(What))
	{
	case QRDefence::Sound::Shot:   QRUISound::PlayWeaponFire(this, At, 0.8f); break;
	case QRDefence::Sound::Blow:   QRUISound::PlayGather(this, At, EQRFootSurface::Wood, true); break;
	case QRDefence::Sound::Breach: QRUISound::PlayCue(this, At, TEXT("Wood_Move_2-1"), 1.3f, 0.6f); break;
	// No bell yet: somebody beats on a piece of plate.
	case QRDefence::Sound::Alarm:  QRUISound::PlayCue(this, At, TEXT("Shield_Metal_Impact_1-3"), 1.6f, 1.2f); break;
	default: break;
	}
}
