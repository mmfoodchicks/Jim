#include "QRNPCColonist.h"
#include "QRCivilianReactionComponent.h"
#include "QRColonyActorIndex.h"
#include "QRCropRules.h"
#include "QRNPCBrainComponent.h"
#include "QRHaulerComponent.h"
#include "QRMapDirector.h"
#include "QRMissionDirector.h"
#include "QRMoraleRules.h"
#include "QRFarmPlotActor.h"
#include "QRCraftingBench.h"
#include "QRBuildPieceTag.h"
#include "QRDepotActor.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRMountHusbandryComponent.h"
#include "QRPenPiece.h"
#include "QRWildlifeBase.h"
#include "QRSaveSnapshotLibrary.h"
#include "QRSurvivalComponent.h"
#include "QRRaidPartyAI.h"
#include "QRColonyStateComponent.h"
#include "QRCharacter.h"
#include "QRItemInstance.h"
#include "QRGameMode.h"
#include "QRCrashClearing.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Net/UnrealNetwork.h"
#include "QRResearchComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/World.h"
#include "EngineUtils.h"


AQRNPCColonist::AQRNPCColonist()
{
	DisplayName = FText::FromString(TEXT("Colonist"));

	// Job duties run on a slow heartbeat -- 5s is fast enough that farm
	// plots never sit ripe for long and slow enough to be free.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 5.0f;
}


void AQRNPCColonist::TryGuardAppearance()
{
	// Respect assigned bodies and animation sets. The base class owns
	// the mannequin fallback and the brain starts idle in Super::BeginPlay.
	if (!MeshComp || !Brain || MeshComp->GetSkeletalMeshAsset() || !DefaultSkeletalMesh.IsNull()
		|| !Brain->IdleAnim.IsNull() || !Brain->WalkAnim.IsNull() || !Brain->RunAnim.IsNull()
		|| !Brain->SleepAnim.IsNull() || !Brain->WorkAnim.IsNull() || !Brain->TalkAnim.IsNull()
		|| !Brain->AttackAnim.IsNull() || !Brain->DeathAnim.IsNull()) return;

	USkeletalMesh* Body = LoadObject<USkeletalMesh>(nullptr,
		TEXT("/Game/FuturisticWarrior/Mesh/SK_FuturisticWarrior.SK_FuturisticWarrior"),
		nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Body || !Body->GetSkeleton())
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRCast] Bram fallback, missing body or skeleton"));
		return;
	}
	auto LoadClip = [Body](const TCHAR* Path) -> UAnimSequence*
	{
		UAnimSequence* Clip = LoadObject<UAnimSequence>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (Clip && Clip->GetSkeleton() == Body->GetSkeleton() && Clip->GetPlayLength() > 0.f) return Clip;
		UE_LOG(LogTemp, Warning, TEXT("[QRCast] Bram fallback, missing or incompatible animation %s"), Path);
		return nullptr;
	};
	UAnimSequence* Idle = LoadClip(TEXT("/Game/FuturisticWarrior/Animation/Anim_FuturisticWarrior_Idle.Anim_FuturisticWarrior_Idle"));
	UAnimSequence* Walk = LoadClip(TEXT("/Game/FuturisticWarrior/Animation/Anim_FuturisticWarrior_walk.Anim_FuturisticWarrior_walk"));
	UAnimSequence* Run = LoadClip(TEXT("/Game/FuturisticWarrior/Animation/Anim_FuturisticWarrior_run.Anim_FuturisticWarrior_run"));
	if (!Idle || !Walk || !Run) return;

	MeshComp->SetSkeletalMesh(Body);
	Brain->IdleAnim = TSoftObjectPtr<UAnimSequence>(Idle);
	Brain->WalkAnim = TSoftObjectPtr<UAnimSequence>(Walk);
	Brain->RunAnim = TSoftObjectPtr<UAnimSequence>(Run);
	UE_LOG(LogTemp, Log, TEXT("[QRCast] Bram using FuturisticWarrior with matching idle, walk and run"));
}


void AQRNPCColonist::BeginPlay()
{
	UQRColonyActorIndex::Enter(this);
	if (HasAuthority() && GetClass() == AQRNPCColonist::StaticClass() && DisplayName.ToString() == TEXT("Bram"))
	{
		const AQRGameMode* Mode = GetWorld()->GetAuthGameMode<AQRGameMode>();
		const AQRCrashClearing* Clearing = Mode && Mode->bUseBramAppearance ? Mode->GetCrashClearing() : nullptr;
		bUseGuardAppearance = Clearing && Clearing->HasWildlands();
	}
	if (bUseGuardAppearance && GetNetMode() != NM_DedicatedServer) TryGuardAppearance();
	StartCareer();
	Super::BeginPlay();

	// Retain the physical pack across orders, job changes and saves.
	if (bRecruited) EnsureHaulerKit();

	// HomePosition stays at the spawn location (Brain::BeginPlay already
	// wrote it). Work post snaps to the nearest role fit so the daytime
	// loop is meaningful out of the box.
	RefreshWorkPost();

	// What a stranger is short of, stable per name so a reload asks for
	// the same thing.
	if (Need == EQRSurvivorNeed::Unset)
	{
		const uint32 H = GetTypeHash(DisplayName.ToString());
		static const EQRSurvivorNeed Needs[] = {
			EQRSurvivorNeed::Food, EQRSurvivorNeed::Water, EQRSurvivorNeed::Medicine,
			EQRSurvivorNeed::Tool, EQRSurvivorNeed::Food,  EQRSurvivorNeed::Weapon,
		};
		Need = Needs[H % static_cast<uint32>(UE_ARRAY_COUNT(Needs))];
	}

	// Colony registry: the colony report, morale aggregate and the
	// per-colonist morale the raid reaction reads (S4-G3 / P6). Only
	// colony members have a record.
	if (HasAuthority() && bRecruited)
	{
		RegisterInColony();
	}
}


void AQRNPCColonist::RegisterInColony()
{
	if (bInColonyRegistry) return;
	if (UQRColonyStateComponent* CS = FindColonyState())
	{
		FQRSurvivorRecord R;
		R.SurvivorId  = GetFName();
		R.DisplayName = DisplayName;
		R.CurrentRole = ColonistRole;
		R.Morale      = SavedMorale >= 0.0f ? FMath::Clamp(SavedMorale, 0.0f, 100.0f) : CS->ColonyMorale;
		CS->RegisterSurvivor(R);
		bInColonyRegistry = true;
		UpdateRegistry();
	}
}


float AQRNPCColonist::GetRegistryMorale() const
{
	if (!bInColonyRegistry) return -1.0f;
	const UQRColonyStateComponent* CS = FindColonyState();
	return CS ? CS->GetSurvivorBaseMorale(GetFName()) : -1.0f;
}


FQRNPCAppearance AQRNPCColonist::MakeDefaultAppearance() const
{
	const FString Name = DisplayName.ToString();
	FQRNPCAppearance Look;
	Look.Preset   = QRAppearance::SurvivorPreset();
	Look.BodyType = QRAppearance::BodyTypeForName(Name);
	Look.Seed     = QRAppearance::SeedForName(Name);
	return Look;
}


EQRNPCUniform AQRNPCColonist::ComputeUniform() const
{
	if (!bRecruited) return EQRNPCUniform::Civilian;
	// Department heads wear the veteran kit; a field veteran dresses for
	// the job like anyone else.
	if (Leads()) return EQRNPCUniform::Veteran;
	return QRAppearance::UniformForRole(ColonistRole);
}


void AQRNPCColonist::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AQRNPCColonist, bUseGuardAppearance, COND_InitialOnly);
	DOREPLIFETIME(AQRNPCColonist, ColonistRole);
	DOREPLIFETIME(AQRNPCColonist, Career);
	DOREPLIFETIME(AQRNPCColonist, WorkRate);
	DOREPLIFETIME(AQRNPCColonist, WorkReport);
	DOREPLIFETIME(AQRNPCColonist, bAway);
	DOREPLIFETIME(AQRNPCColonist, NetName);
	DOREPLIFETIME(AQRNPCColonist, OrderNote);
	DOREPLIFETIME(AQRNPCColonist, CropContam);
	DOREPLIFETIME(AQRNPCColonist, WashHoursLeft);
	DOREPLIFETIME(AQRNPCColonist, CargoStyle);
	DOREPLIFETIME(AQRNPCColonist, SkillRate);
	DOREPLIFETIME(AQRNPCColonist, TravelRate);
	DOREPLIFETIME(AQRNPCColonist, bRecruited);
	DOREPLIFETIME(AQRNPCColonist, Rapport);
	DOREPLIFETIME(AQRNPCColonist, Need);
	DOREPLIFETIME(AQRNPCColonist, bNeedMet);
}


bool AQRNPCColonist::IsColonistDead() const
{
	return Survival && Survival->bIsDead;
}


void AQRNPCColonist::SetRecruited(bool bInRecruited)
{
	bRecruited = bInRecruited;
	if (!HasAuthority()) return;

	if (bRecruited)
	{
		if (ColonistRole == EQRNPCRole::Unassigned) ColonistRole = EQRNPCRole::Gatherer;
		RegisterInColony();
		EnsureHaulerKit();
		RefreshWorkPost();
		RefreshUniform();
	}
	else if (bInColonyRegistry)
	{
		bInColonyRegistry = false;
		if (UQRColonyStateComponent* CS = FindColonyState())
		{
			CS->UnregisterSurvivor(GetFName());
		}
	}
}


int32 AQRNPCColonist::CurrentGameDay() const
{
	const UWorld* W = GetWorld();
	const AQRGameMode* GM = W ? W->GetAuthGameMode<AQRGameMode>() : nullptr;
	return GM ? GM->DayNumber : 0;
}


FText AQRNPCColonist::GetNeedLabel() const
{
	switch (Need)
	{
	case EQRSurvivorNeed::Food:     return NSLOCTEXT("QR", "NeedFood",   "something to eat");
	case EQRSurvivorNeed::Water:    return NSLOCTEXT("QR", "NeedWater",  "clean water (a canteen with 250 mL safe)");
	case EQRSurvivorNeed::Medicine: return NSLOCTEXT("QR", "NeedMed",    "medicine for a wound");
	case EQRSurvivorNeed::Tool:     return NSLOCTEXT("QR", "NeedTool",   "a tool to work with");
	case EQRSurvivorNeed::Weapon:   return NSLOCTEXT("QR", "NeedWeapon", "a weapon to defend themself");
	default:                        return FText::GetEmpty();
	}
}


FText AQRNPCColonist::GetRoleLabel() const
{
	if (const UEnum* E = StaticEnum<EQRNPCRole>())
	{
		return E->GetDisplayNameTextByValue(static_cast<int64>(ColonistRole));
	}
	return FText::GetEmpty();
}


FText AQRNPCColonist::TakeFromPlayer(AQRCharacter* Player,
	TFunctionRef<bool(const UQRItemInstance*)> Pred)
{
	UQRInventoryComponent* Inv = Player ? Player->Inventory.Get() : nullptr;
	if (!Inv) return FText::GetEmpty();

	TArray<UQRItemInstance*> Pool;
	for (UQRItemInstance* It : Inv->Items) Pool.Add(It);
	if (Inv->HandSlot) Pool.Add(Inv->HandSlot);
	for (UQRItemInstance* It : Pool)
	{
		if (!It || !It->IsValid() || !Pred(It)) continue;
		const FText Name = It->Definition->DisplayName.IsEmpty()
			? FText::FromName(It->Definition->ItemId) : It->Definition->DisplayName;
		if (Inv->ConsumeInstance(It, 1)) return Name;
	}
	return FText::GetEmpty();
}


bool AQRNPCColonist::TakeWaterFromPlayer(AQRCharacter* Player)
{
	UQRInventoryComponent* Inv = Player ? Player->Inventory.Get() : nullptr;
	if (!Inv) return false;
	static constexpr int32 SipML = 250;

	TArray<UQRItemInstance*> Pool;
	for (UQRItemInstance* It : Inv->Items) Pool.Add(It);
	if (Inv->HandSlot) Pool.Add(Inv->HandSlot);
	for (UQRItemInstance* It : Pool)
	{
		if (It && It->IsValid() && It->bLiquidSafe && It->LiquidML >= SipML)
		{
			It->LiquidML -= SipML;
			if (It->LiquidML <= 0) It->bLiquidSafe = false;
			Inv->OnInventoryChanged.Broadcast();
			return true;
		}
	}
	return false;
}


FText AQRNPCColonist::HandleTalk(AQRCharacter* Player, EQRColonistTalkCmd Cmd)
{
	const FText Reply=TalkReply(Player,Cmd);
	PublishState();
	return Reply;
}


FText AQRNPCColonist::TalkReply(AQRCharacter* Player, EQRColonistTalkCmd Cmd)
{
	if (!HasAuthority() || !Player || IsColonistDead()) return FText::GetEmpty();

	const FText Me = DisplayName;
	const int32 Day = CurrentGameDay();
	auto Say = [](const TCHAR* Fmt, const FText& A = FText::GetEmpty(), const FText& B = FText::GetEmpty())
	{
		return FText::Format(FText::FromString(Fmt), A, B);
	};
	auto Bump = [this](float Delta) { Rapport = FMath::Clamp(Rapport + Delta, 0.0f, 100.0f); };

	if (IsLeaving()) return Say(TEXT("No. I'm done here. Look after each other."));
	// A head may have asked the player to talk to people (QRDirective "Talked").
	if (bRecruited && Cmd==EQRColonistTalkCmd::Chat)
		if (const auto* GM=GetWorld()->GetAuthGameMode<AQRGameMode>(); GM && GM->MissionDirector)
			GM->MissionDirector->NoteTalk(Me.ToString());
	if (Leads() && (Cmd==EQRColonistTalkCmd::Follow || Cmd==EQRColonistTalkCmd::Wait ||
		Cmd==EQRColonistTalkCmd::Resume || Cmd==EQRColonistTalkCmd::NextRole || Cmd==EQRColonistTalkCmd::KeepJob))
		return Say(TEXT("Change my assignment at the leader office."));
	switch (Cmd)
	{
	case EQRColonistTalkCmd::Chat:
	{
		const bool bFirstToday = LastChatDay != Day;
		LastChatDay = Day;
		// People have seen things on their way here. In camp somebody
		// remembers one every few days; a stranger tells who helped them.
		FText Tip;
		if (bFirstToday && (bRecruited ? (GetTypeHash(Me.ToString())+uint32(Day))%3u==0u : bNeedMet))
			if (UQRMapDirector* Maps = UQRMapDirector::Get(this)) Tip = FText::FromString(Maps->Rumour(Player,this));
		if (bRecruited)
		{
			if (GaveNotice()) return Say(TEXT("My things are packed. It's simple: {0}. {1}, and I would think again."), FText::FromString(LeaveReason()),
				FText::FromString(UTF8_TO_TCHAR(QRMorale::Remedy(Career.LeaveCause))));
			if (!Tip.IsEmpty()) return Say(TEXT("I've been meaning to tell you. {0}"), Tip);
			return Say(TEXT("I'm {0}. {1} for the colony. We'll get through this."), Me, GetRoleLabel());
		}
		if (bFirstToday) Bump(5.0f);
		if (bNeedMet)
		{
			if (!Tip.IsEmpty()) return Say(TEXT("{0}. You helped me, so listen. {1}"), Me, Tip);
			return Say(TEXT("{0}. You helped me when you didn't have to. I haven't forgotten."), Me);
		}
		return Say(TEXT("{0}. I came down with the wreck like everyone else. Truth is, I need {1}."),
			Me, GetNeedLabel());
	}
	case EQRColonistTalkCmd::GiveFood:
	{
		if (GiftDay != Day) { GiftDay = Day; GiftsToday = 0; }
		if (GiftsToday >= 2)
		{
			return Say(TEXT("Keep it. You'll need it more than I do today."));
		}
		const FText Given = TakeFromPlayer(Player, [](const UQRItemInstance* I)
			{ return I->Definition->Category == EQRItemCategory::Food; });
		if (Given.IsEmpty())
		{
			return Say(TEXT("(You have nothing to eat to give.)"));
		}
		++GiftsToday;
		const bool bWasNeed = !bNeedMet && Need == EQRSurvivorNeed::Food;
		Bump(bWasNeed ? 30.0f : 10.0f);
		if (bWasNeed) bNeedMet = true;
		return Say(bWasNeed ? TEXT("{0}... I haven't eaten in days. Thank you.") : TEXT("{0}. Thanks."), Given);
	}
	case EQRColonistTalkCmd::GiveNeed:
	{
		if (bNeedMet) return Say(TEXT("You already helped me. I'm all right."));
		FText Given;
		switch (Need)
		{
		case EQRSurvivorNeed::Water:
			if (TakeWaterFromPlayer(Player)) Given = NSLOCTEXT("QR", "GiftWater", "Water");
			break;
		case EQRSurvivorNeed::Food:
			Given = TakeFromPlayer(Player, [](const UQRItemInstance* I)
				{ return I->Definition->Category == EQRItemCategory::Food; });
			break;
		case EQRSurvivorNeed::Medicine:
			Given = TakeFromPlayer(Player, [](const UQRItemInstance* I)
				{ return I->Definition->Category == EQRItemCategory::Medicine; });
			break;
		case EQRSurvivorNeed::Tool:
			Given = TakeFromPlayer(Player, [](const UQRItemInstance* I)
				{ return I->Definition->Category == EQRItemCategory::Tool; });
			break;
		case EQRSurvivorNeed::Weapon:
			Given = TakeFromPlayer(Player, [](const UQRItemInstance* I)
				{ return I->Definition->Category == EQRItemCategory::Weapon; });
			break;
		default: break;
		}
		if (Given.IsEmpty())
		{
			return Say(TEXT("(You don't have {0} to give.)"), GetNeedLabel());
		}
		bNeedMet = true;
		Bump(30.0f);
		return Say(TEXT("{0}. You don't know what this means. If you've got a camp... I'd work for it."), Given);
	}
	case EQRColonistTalkCmd::Join:
	{
		if (bRecruited) return Say(TEXT("I'm already with you."));
		if (Rapport < RecruitRapportNeeded)
		{
			return bNeedMet
				? Say(TEXT("Give me a little more time. I want to know who I'm throwing in with."))
				: Say(TEXT("I don't know you yet. Help me out first -- I need {0}."), GetNeedLabel());
		}
		SetRecruited(true);
		Bump(10.0f);
		// They walk back with the player (GDD MQ_002: escort survivors home).
		if (Brain) Brain->OrderFollow(Player);
		return Say(TEXT("All right. I'm with you. I'll work as a {0} -- lead the way."), GetRoleLabel());
	}
	case EQRColonistTalkCmd::Follow:
		if (!bRecruited && Rapport < RecruitRapportNeeded * 0.6f)
		{
			return Say(TEXT("Follow you where? I don't know you."));
		}
		if (RefusesTrip()) return Say(TEXT("Out there? No. Not today."));
		if (Brain) Brain->OrderFollow(Player);
		return Say(TEXT("Right behind you."));
	case EQRColonistTalkCmd::Wait:
		if (Brain) Brain->OrderHold(GetActorLocation());
		return Say(TEXT("I'll wait here."));
	case EQRColonistTalkCmd::Resume:
		if (Brain) Brain->ClearOrders();
		if (bRecruited)
		{
			// Home is wherever they were sent off from: a survivor escorted
			// to camp settles there.
			if (Brain) Brain->HomePosition = GetActorLocation();
			RefreshWorkPost();
		}
		return Say(bRecruited ? TEXT("Back to work, then.") : TEXT("I'll be around."));
	case EQRColonistTalkCmd::Stay:
		return bRecruited ? AskToStay() : FText::GetEmpty();
	case EQRColonistTalkCmd::KeepJob:
		if (!bRecruited) return FText::GetEmpty();
		Career.bJobFixed = !Career.bJobFixed;
		return Say(Career.bJobFixed ? TEXT("{0} it is, whatever the heads say.") :
			TEXT("Then I go where the heads need me."), GetRoleLabel());
	case EQRColonistTalkCmd::NextRole:
	{
		if (!bRecruited) return FText::GetEmpty();
		static const EQRNPCRole Cycle[] = {
			EQRNPCRole::Gatherer, EQRNPCRole::Farmer, EQRNPCRole::Hauler,
			EQRNPCRole::Builder,  EQRNPCRole::Cook,   EQRNPCRole::Guard,
			EQRNPCRole::Medic,    EQRNPCRole::Researcher, EQRNPCRole::Scout,
			EQRNPCRole::Miner, EQRNPCRole::Engineer, EQRNPCRole::Hunter,
		};
		const int32 NumRoles = static_cast<int32>(UE_ARRAY_COUNT(Cycle));
		int32 Next = 0;
		for (int32 i = 0; i < NumRoles; ++i)
		{
			if (Cycle[i] == ColonistRole) { Next = (i + 1) % NumRoles; break; }
		}
		// A player's word: no head of department moves them from here on.
		Career.bJobFixed = true;
		Career.PlacedHour = 0.;
		SetJob(Cycle[Next]);
		AdvanceTeams(GetWorld(),0.f,0.f);
		return Say(Matches() ? TEXT("{0} is my specialty. Count me in.") :
			TEXT("I can work as a {0}, but I will be slower."), GetRoleLabel());
	}
	}
	return FText::GetEmpty();
}


void AQRNPCColonist::SetJob(EQRNPCRole Job)
{
	if (!HasAuthority() || ColonistRole == Job) return;
	ColonistRole = Job;
	WorkBlocker = NAME_None;
	WorkReport.Reset();
	UpdateRegistry();
	EnsureHaulerKit();
	RefreshWorkPost();
	RefreshUniform();
}


void AQRNPCColonist::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UQRColonyActorIndex::Leave(this);
	// Despawned alive (a load wiping the village before respawning it):
	// drop the record so the registry doesn't keep a phantom colonist.
	if (bInColonyRegistry)
	{
		bInColonyRegistry = false;
		if (UQRColonyStateComponent* CS = FindColonyState())
		{
			CS->UnregisterSurvivor(GetFName());
		}
	}
	Super::EndPlay(EndPlayReason);
}


void AQRNPCColonist::OnNPCDied()
{
	if (bInColonyRegistry && !Leads())
	{
		for (AQRNPCColonist* It : UQRColonyActorIndex::Colonists(this))
		{
			if (!It->Leads() || It->IsColonistDead() || Department(It->ColonistRole)!=Department(ColonistRole)) continue;
			const float Chance=FMath::Clamp(.55f-.03f*It->Career.Composure-.02f*It->Aptitude(),.05f,.55f);
			if (FMath::FRand()<Chance) It->Career.ShakenHours=24.f*FMath::Max(.5f,.9f-.05f*It->Aptitude());
		}
	}
	if (bInColonyRegistry)
	{
		bInColonyRegistry = false;
		if (UQRColonyStateComponent* CS = FindColonyState())
		{
			CS->MarkSurvivorDead(GetFName());
		}
	}
}


UQRColonyStateComponent* AQRNPCColonist::FindColonyState() const
{
	const UWorld* W = GetWorld();
	const AGameStateBase* GS = W ? W->GetGameState() : nullptr;
	return GS ? GS->FindComponentByClass<UQRColonyStateComponent>() : nullptr;
}


void AQRNPCColonist::EnsureHaulerKit()
{
	if (!bRecruited || !HasAuthority()) return;
	if (!FindComponentByClass<UQRInventoryComponent>())
	{
		UQRInventoryComponent* Pack = NewObject<UQRInventoryComponent>(this, TEXT("HaulerPack_RT"));
		Pack->RegisterComponent();
		Pack->MaxSlots=Pack->BaseSlots=8;
	}
	if (auto* WorkPack=FindComponentByClass<UQRInventoryComponent>())
	{
		WorkPack->OnInventoryChanged.AddUniqueDynamic(this,&AQRNPCColonist::InspectPack);
		InspectPack();
	}
	if (!FindComponentByClass<UQRHaulerComponent>())
	{
		UQRHaulerComponent* Hauler = NewObject<UQRHaulerComponent>(this, TEXT("Hauler_RT"));
		Hauler->RegisterComponent();
	}
}


void AQRNPCColonist::RefreshWorkPost()
{
	if (!Brain) return;
	const FVector Post = ResolveWorkPostForRole();
	if (!Post.IsZero())
	{
		Brain->AssignedWorkPost = Post;
	}
}


void AQRNPCColonist::PublishState()
{
	if (!HasAuthority()) return;
	// Assigning an unchanged value costs nothing on the wire.
	const FString Name=DisplayName.ToString();
	if (NetName!=Name) NetName=Name;
	OrderNote=Brain && Brain->IsFollowing() ? 1 : Brain && Brain->IsHolding() ? 2 : 0;
}


void AQRNPCColonist::OnRep_NetName()
{
	if (!NetName.IsEmpty()) DisplayName=FText::FromString(NetName);
}


void AQRNPCColonist::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!HasAuthority() || !Brain) return;
	PublishState();
	if (IsLeaving()) { TickLeaving(); return; }

	// Offices, promotions and job changes made anywhere (settlement
	// screen, departments) reach the clothes within one heartbeat.
	RefreshUniform();

	// A role switched to Hauler after BeginPlay (designer, cheat) still
	// gets its pack + FSM.
	if (bRecruited && !FindComponentByClass<UQRHaulerComponent>())
	{
		EnsureHaulerKit();
	}

	bAtTask = false;
	const bool bOnShift = CanWorkJob() && Brain->State == EQRNPCBrainState::Work;
	// Night, an alarm, an order or a new job ends a hunt near the camp. One
	// that has left (IsOnTrip) comes home by itself.
	if (IsHunting() && !IsOnTrip() && (!bOnShift || ColonistRole != EQRNPCRole::Hunter)) EndHunt(FString());
	if (!bOnShift) return;

	// Work pace drives scheduling. Per-action quality is separate so the
	// same role penalty is not applied twice to a medic's healing.
	SetActorTickInterval(5.f/FMath::Clamp(WorkRate,.35f,2.f));
	if (IsClearingUp())
	{
		WorkReport = TEXT("Clearing up after a mishap");
		return;
	}
	const bool bAtPost =
		FVector::Dist2D(GetActorLocation(), Brain->AssignedWorkPost) <= JobReachCm;

	switch (ColonistRole)
	{
	case EQRNPCRole::Cook:
		if (bAtPost) TickCookJob();
		break;
	case EQRNPCRole::Researcher:
		if (bAtPost) TickResearcherJob();
		break;
	case EQRNPCRole::Hunter:
		TickHunterJob();
		// A stalk is a matter of moments, not of five-second beats.
		if (IsHunting()) SetActorTickInterval(.5f);
		break;
	case EQRNPCRole::Farmer:
		if (!TickAnimalChores() && bAtPost) TickFarmerJob();
		break;
	case EQRNPCRole::Scout:
	case EQRNPCRole::Guard:
	{
		// A waypoint the brain gave up on (wall between two posts) used
		// to stall the patrol for good: the cursor only advanced AT the
		// post (M8). Skip to the next one instead.
		const int32 Blocked = Brain->GetBlockedLegCount();
		if (bAtPost || Blocked != LastSeenBlockedLegs)
		{
			LastSeenBlockedLegs = Blocked;
			TickGuardJob();
		}
		break;
	}
	case EQRNPCRole::Medic:
		// Medics roam to their patients; gating on the post would strand
		// them the moment they left it to treat someone.
		TickMedicJob();
		break;
	default:
		break;
	}
}


void AQRNPCColonist::TickFarmerJob()
{
	UWorld* W = GetWorld();
	if (!W) return;

	const FVector MyLoc = GetActorLocation();
	const float Reach2 = JobReachCm * JobReachCm * 4.0f;  // whole plot cluster
	WorkReport = TEXT("No beds in reach");

	for (TActorIterator<AQRFarmPlotActor> It(W); It; ++It)
	{
		AQRFarmPlotActor* Plot = *It;
		if (!Plot) continue;
		if (FVector::DistSquared(MyLoc, Plot->GetActorLocation()) > Reach2) continue;
		bAtTask = true;
		WorkReport = TEXT("Tending the beds");

		// Tending: a growing Earth crop remembers the hands that worked it.
		if (!Plot->bHarvestable && !Plot->PlantedSeedId.IsNone() && Plot->IsVulnerable())
			Plot->NoteCareVisit(CropContam);

		if (Plot->bHarvestable)
		{
			auto* Pack=FindComponentByClass<UQRInventoryComponent>();
			if (!Pack || !Pack->Items.IsEmpty()) break;
			if (GetDistanceTo(Plot)>225.f)
			{
				Brain->AssignedWorkPost=Plot->GetActorLocation();
				break;
			}
			const auto* Def=FQRSaveSnapshot::ResolveItemDefinition(Plot->CurrentYieldItemId);
			if (!Def) continue;
			const float Total=CropFraction+Plot->YieldShare()*HarvestYieldPerPlot*WorkRate*SkillRate*UQRResearchComponent::ColonyBonus(this, FName(TEXT("CropYieldBonus")));
			const int32 Amount=FMath::FloorToInt(Total);
			if (Amount<1) { CropFraction=Total; continue; }
			if (Amount>Pack->MaxSlots*FMath::Max(Def->MaxStackSize,1) ||
				Amount*Def->MassKg>Pack->MaxCarryWeightKg || Amount*Def->VolumeLiters>Pack->MaxVolumeLiters) continue;
			int32 Left=Amount;
			Pack->TryAddByDefinition(Def,Amount,Left);
			if (Left==Amount) continue;
			Career.DeliveryProduct=Plot->CurrentYieldItemId;
			// Native crops and tainted rows dirty the hands (GDD: "separate
			// native and EarthCrop handling").
			CropContam=QRCrop::HandsAfterHarvest(CropContam,!Plot->IsVulnerable(),Plot->AtRisk(),WashHoursLeft);
			Plot->Harvest();
			CropFraction=Total-Amount;
			Career.DeliveryCredit=EQRNPCRole::Farmer;
			break;
		}
		else if (Plot->PlantedSeedId.IsNone())
		{
			// Nobody in the codebase calls Plant() but the player --
			// without this replant, every plot sits fallow forever.
			Plot->Plant(!Plot->DefaultYieldItemId.IsNone()
				? Plot->DefaultYieldItemId : FallbackSeedId);
		}
	}

	// Animal care doubles as the farmer duty: FeedOrPet advances taming
	// and defuses stress bucking on every mount in reach.
	// Those in pens have their own chores (TickAnimalChores), and a wild one
	// that only grazes by is nobody's.
	for (TActorIterator<AQRWildlifeBase> It(W); It; ++It)
	{
		AQRWildlifeBase* A = *It;
		if (A->IsDead() || FVector::DistSquared(MyLoc, A->GetActorLocation()) > Reach2) continue;
		if (UQRMountHusbandryComponent* H = A->FindComponentByClass<UQRMountHusbandryComponent>())
		{
			if (!H->IsKept() || H->bPenned) continue;
			// FeedOrPet has no internal cooldown and one call = one day of
			// taming progress -- gate on the care clock or a farmer ticking
			// every 5s would insta-tame every wild animal in reach.
			if (H->HoursSinceLastCare >= H->FeedIntervalHours)
			{
				H->FeedOrPet();
				bAtTask = true;
				WorkReport = TEXT("Feeding the animals");
			}
		}
	}
}


void AQRNPCColonist::TickGuardJob()
{
	UWorld* W = GetWorld();
	if (!W || !Brain) return;

	// Collect fortification waypoints around home, name-sorted so the
	// patrol traces the same loop every day instead of jittering.
	TArray<AActor*> Posts;
	const float MaxR2 = MaxClaimRangeCm * MaxClaimRangeCm;
	for (TActorIterator<AActor> It(W); It; ++It)
	{
		AActor* A = *It;
		if (!A || !A->FindComponentByClass<UQRBuildPieceTag>()) continue;
		if (FVector::DistSquared(Brain->HomePosition, A->GetActorLocation()) > MaxR2) continue;
		Posts.Add(A);
	}
	if (Posts.Num() == 0) return;
	Posts.Sort([](const AActor& A, const AActor& B) { return A.GetName() < B.GetName(); });

	// This only fires while standing at the current post (bAtPost gate),
	// so each 5s tick at a waypoint advances to the next -- a patrol.
	PatrolCursor = (PatrolCursor + 1) % Posts.Num();
	Brain->AssignedWorkPost = Posts[PatrolCursor]->GetActorLocation();
	Brain->CurrentTarget    = Brain->AssignedWorkPost;
	if (ColonistRole != EQRNPCRole::Guard) return;
	WorkReport = TEXT("On patrol");
	// A full round of the walls earns a guard one credit.
	if (PatrolCursor == 0) CreditTask(EQRNPCRole::Guard, TEXT("Patrol"));
}


void AQRNPCColonist::TickMedicJob()
{
	UWorld* W = GetWorld();
	if (!W || !Brain) return;

	const FVector MyLoc  = GetActorLocation();
	const float   Range2 = MaxClaimRangeCm * MaxClaimRangeCm;

	// Triage: the lowest health fraction in claim range wins.
	UQRSurvivalComponent* Worst = nullptr;
	AActor* WorstActor = nullptr;
	float WorstPct = 2.0f;
	for (TActorIterator<AActor> It(W); It; ++It)
	{
		AActor* A = *It;
		if (!A || A == this) continue;
		UQRSurvivalComponent* S = A->FindComponentByClass<UQRSurvivalComponent>();
		if (!S) continue;
		// Never the dead (ApplyHealing no-ops on them, so the medic stood
		// over a corpse for its whole despawn window) and never raiders.
		if (S->bIsDead) continue;
		if (A->FindComponentByClass<UQRRaidPartyAI>()) continue;
		if (A->IsHidden()) continue;   // away scouting
		if (FVector::DistSquared(MyLoc, A->GetActorLocation()) > Range2) continue;

		const float Pct = S->GetHealthPercent();
		if (Pct >= 0.999f && S->ActiveInjuries.Num() == 0) continue;  // healthy
		if (Pct < WorstPct)
		{
			WorstPct   = Pct;
			Worst      = S;
			WorstActor = A;
		}
	}

	if (!Worst || !WorstActor)
	{
		// Ward is empty -- return to the home post so the brain doesn't
		// hold station at the last patient's location.
		Brain->AssignedWorkPost = Brain->HomePosition;
		WorkReport = TEXT("Nobody is hurt");
		return;
	}
	bAtTask = true;
	const AQRNPCActor* Patient = Cast<AQRNPCActor>(WorstActor);
	WorkReport = TEXT("Tending ") + (Patient ? Patient->DisplayName.ToString() : FString(TEXT("a wounded person")));

	// Walk to the patient; treat once within arm's reach. Think() re-reads
	// AssignedWorkPost every planner tick, so moving the post moves the NPC.
	Brain->AssignedWorkPost = WorstActor->GetActorLocation();
	if (FVector::Dist2D(MyLoc, WorstActor->GetActorLocation()) > 250.0f) return;

	Worst->ApplyHealing(MedicHealPerTick*SkillRate*UQRResearchComponent::ColonyBonus(this, FName(TEXT("MedicineEffectivenessBonus"))));
	if (Worst->ActiveInjuries.Num() > 0)
	{
		Worst->TreatInjury(Worst->ActiveInjuries[0].Type, 0.5f);
	}
	if (Worst->GetHealthPercent() >= 0.999f && Worst->ActiveInjuries.IsEmpty())
	{
		CreditTask(EQRNPCRole::Medic, TEXT("Patient"));
	}
}


FVector AQRNPCColonist::ResolveWorkPostForRole() const
{
	UWorld* W = GetWorld();
	if (!W) return GetActorLocation();
	const FVector MyLoc = GetActorLocation();
	const float MaxR2 = MaxClaimRangeCm * MaxClaimRangeCm;

	auto NearestOfClass = [&MyLoc, MaxR2](UWorld* World,
		TFunctionRef<bool(AActor*)> Filter) -> FVector
	{
		AActor* Best = nullptr;
		float BestD2 = MaxR2;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			AActor* A = *It;
			if (!A || !Filter(A)) continue;
			const float D2 = FVector::DistSquared(MyLoc, A->GetActorLocation());
			if (D2 < BestD2)
			{
				BestD2 = D2;
				Best = A;
			}
		}
		return Best ? Best->GetActorLocation() : MyLoc;
	};

	switch (ColonistRole)
	{
	case EQRNPCRole::Farmer:
	{
		const FVector Bed = NearestOfClass(W, [](AActor* A) { return A->IsA(AQRFarmPlotActor::StaticClass()); });
		// Without a bed to tend they stay with the animals.
		return Bed != MyLoc ? Bed : NearestOfClass(W, [](AActor* A) { return A->IsA(AQRPenPiece::StaticClass()); });
	}
	case EQRNPCRole::Scout:
		return Brain ? Brain->HomePosition+FVector(1500,0,0) : MyLoc;
	case EQRNPCRole::Hunter:
		// By the stores, where the weapons and arrows are.
		return NearestOfClass(W, [](AActor* A) { return A->IsA(AQRDepotActor::StaticClass()); });
	case EQRNPCRole::Gatherer:
	case EQRNPCRole::Miner:
	case EQRNPCRole::Builder:
	case EQRNPCRole::Researcher:
	case EQRNPCRole::Engineer:
	case EQRNPCRole::Cook:
		return NearestOfClass(W, [this](AActor* A)
		{
			const auto* Bench=Cast<AQRCraftingBench>(A);
			return Bench && Bench->CrewRole()==ColonistRole;
		});
	case EQRNPCRole::Guard:
		// Guards patrol around the nearest built fortification piece.
		return NearestOfClass(W, [](AActor* A)
		{
			return A->FindComponentByClass<UQRBuildPieceTag>() != nullptr;
		});
	default:
		// Unassigned / Medic etc.: hold at spawn location so
		// the brain still walks a daytime loop instead of standing still.
		return MyLoc;
	}
}

// ── Scouting trips ───────────────────────────────────────────────────

bool AQRNPCColonist::CanScout(double NowHour) const
{
	return ColonistRole==EQRNPCRole::Scout && !Leads() && CanWorkJob() && NowHour>=RestedAtHour && !RefusesTrip() &&
		Brain->State==EQRNPCBrainState::Work && Survival && Survival->GetHealthPercent()>=.6f &&
		Survival->ActiveInjuries.IsEmpty();
}

void AQRNPCColonist::SetOut(const FVector& EdgeOfCamp,const FString& Report)
{
	if (!HasAuthority() || !Brain || !GetWorld()) return;
	SetOutAt=FMath::Max(GetWorld()->GetTimeSeconds(),.01);
	Brain->AssignedWorkPost=EdgeOfCamp;
	Brain->CurrentTarget=EdgeOfCamp;
	WorkReport=Report;
}

bool AQRNPCColonist::HasLeftCamp() const
{
	if (bAway) return true;
	if (SetOutAt<=0. || !Brain || !GetWorld()) return false;
	return FVector::DistSquared2D(GetActorLocation(),Brain->AssignedWorkPost)<400.*400. ||
		GetWorld()->GetTimeSeconds()-SetOutAt>60.;
}

void AQRNPCColonist::SetAway(bool bNow,const FString& Report)
{
	if (!HasAuthority()) return;
	SetOutAt=0.;
	bAway=bNow;
	WorkReport=Report;
	SetActorHiddenInGame(bNow);
	SetActorEnableCollision(!bNow);
	if (Brain) Brain->SetComponentTickEnabled(!bNow);
	if (Reaction) Reaction->SetComponentTickEnabled(!bNow);
	if (!bNow) RefreshWorkPost();
	ForceNetUpdate();
}

void AQRNPCColonist::OnRep_Away()
{
	// The hidden flag replicates by itself; collision doesn't.
	SetActorEnableCollision(!bAway);
}

void AQRNPCColonist::InspectPack()
{
	if (!HasAuthority()) return;
	uint8 Style=0;
	if (auto* Pack=FindComponentByClass<UQRInventoryComponent>())
		for (const auto& Item : Pack->Items)
		{
			if (!Item || !Item->IsValid()) continue;
			Style=1;
			if (Item->Definition->ItemId.ToString().EndsWith(TEXT("_LOG"))) { Style=2; break; }
		}
	if (Style==CargoStyle) return;
	CargoStyle=Style;
	RefreshCargo();
	ForceNetUpdate();
}

void AQRNPCColonist::RefreshCargo()
{
	if (GetNetMode()==NM_DedicatedServer) return;
	if (CargoMesh) CargoMesh->SetVisibility(false);
	if (!CargoStyle || !GetRootComponent()) return;
	const bool bLog=CargoStyle==2;
	auto* Asset=LoadObject<UStaticMesh>(nullptr,bLog ?
		TEXT("/Game/WoodenProps/StaticMeshes/SingleParts/SingleLog1.SingleLog1") :
		TEXT("/Game/Meshes/RigsPacks/SM_PACK_FIELD_SATCHEL.SM_PACK_FIELD_SATCHEL"));
	if (!Asset) return;
	if (!CargoMesh)
	{
		CargoMesh=NewObject<UStaticMeshComponent>(this);
		CargoMesh->SetupAttachment(GetRootComponent());
		CargoMesh->SetMobility(EComponentMobility::Movable);
		CargoMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		CargoMesh->SetCanEverAffectNavigation(false);
		CargoMesh->RegisterComponent();
	}
	CargoMesh->SetStaticMesh(Asset);
	const auto Bounds=Asset->GetBounds();
	const auto E=Bounds.BoxExtent;
	const double S=(bLog ? 77. : 18.)/FMath::Max(1.,double(E.GetMax()));
	const FVector LongAxis=E.Z>E.X && E.Z>E.Y ? FVector::UpVector :
		E.Y>E.X ? FVector::RightVector : FVector::ForwardVector;
	const auto Align=bLog ? FQuat::FindBetweenNormals(LongAxis,FVector(1.,0.,.1).GetSafeNormal()) : FQuat::Identity;
	const FVector Centre=bLog ? FVector(0,28,62) : FVector(-26,0,28);
	const FTransform Pose(Align,Centre-Align.RotateVector(Bounds.Origin*S),FVector(S));
	CargoMesh->AttachToComponent(GetRootComponent(),FAttachmentTransformRules::KeepRelativeTransform);
	CargoMesh->SetRelativeTransform(Pose);
	// Keep a usable capsule-relative placement on rigs without mannequin bones.
	const FName Spine(TEXT("spine_03"));
	if (MeshComp && MeshComp->DoesSocketExist(Spine))
		CargoMesh->AttachToComponent(MeshComp,FAttachmentTransformRules::KeepWorldTransform,Spine);
	CargoMesh->SetVisibility(true);
}
