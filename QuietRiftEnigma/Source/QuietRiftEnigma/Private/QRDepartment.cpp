#include "QRNPCColonist.h"
#include "QRCampLife.h"
#include "QRPeople.h"
#include "QRStrainRules.h"
#include "QRHomeRules.h"
#include "QRColonyActorIndex.h"
#include "QRCharacter.h"
#include "QRCraftingBench.h"
#include "QRCraftingComponent.h"
#include "QRColonyStateComponent.h"
#include "QRFramePiece.h"
#include "QRGameMode.h"
#include "QRLeaderComponent.h"
#include "QRMath.h"
#include "QRMissionDirector.h"
#include "QRMissionQuests.h"
#include "QRNPCBrainComponent.h"
#include "QRTeamRules.h"
#include "QRWorkRules.h"
#include "QRWorkdayRules.h"
#include "QRCropRules.h"
#include "QRHaulerComponent.h"
#include "QRResearchComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

EQRNPCRole AQRNPCColonist::Department(EQRNPCRole CraftRole)
{
	// The ten department tracks in the Leadership Bible. Builders report to
	// Engineering; hunters and scouts share one head ("Hunter / Scout Leader").
	return CraftRole==EQRNPCRole::Builder ? EQRNPCRole::Engineer :
		CraftRole==EQRNPCRole::Hunter ? EQRNPCRole::Scout : CraftRole;
}

FString AQRNPCColonist::RoleName(EQRNPCRole CraftRole)
{
	return StaticEnum<EQRNPCRole>()->GetDisplayNameTextByValue(int64(CraftRole)).ToString();
}

bool AQRNPCColonist::FitsDepartment() const
{
	return Department(Career.Specialty)==Department(ColonistRole);
}

bool AQRNPCColonist::CanWorkJob() const
{
	return bRecruited && !IsColonistDead() && (!Leads() || Career.Duty==EQRLeaderDuty::FieldWork)
		&& Brain && !Brain->IsFollowing() && !Brain->IsHolding() && !IsOnTrip();
}

float AQRNPCColonist::Aptitude() const
{
	return FMath::Clamp(1.f+Career.XP/5.f,1.f,10.f);
}

int32 AQRNPCColonist::LeaderLevel() const
{
	return UQRMath::ComputeLeaderLevel(Aptitude(),Career.Skill);
}

float AQRNPCColonist::CommandRate() const
{
	const float Base=UQRMath::LeaderBuffScalar(Aptitude(),FitsDepartment() ? Career.Skill : 2.f);
	const float Doctrine=Career.Auras.IsValidIndex(0) && !Career.Auras[0].bAlternative ? Career.Auras[0].Value : 0.f;
	return QRTeam::Command(FitsDepartment(),Career.bVeteran,Base,Doctrine);
}

void AQRNPCColonist::RollAura(int32 Slot, bool bTier)
{
	if (!HasAuthority() || !Career.Auras.IsValidIndex(Slot)) return;
	auto& Aura=Career.Auras[Slot];
	if (bTier)
	{
		Aura.Tier=QRTeam::Tier(LeaderLevel(),FMath::RandRange(0,99));
		Aura.bAlternative=FMath::RandBool();
	}
	const float Quality=(.6f*Aptitude()+.4f*Career.Skill)*.1f;
	Aura.Value=QRTeam::Magnitude(Aura.Tier,Slot==2,Quality,FMath::FRand(),FMath::FRand());
}

void AQRNPCColonist::StartCareer()
{
	if (!HasAuthority()) return;
	if (Career.Specialty==EQRNPCRole::Unassigned)
	{
		// Preserve the pre-recruitment craft. Only old saves need to infer one.
		Career.Specialty=ColonistRole;
		if (Career.Specialty==EQRNPCRole::Unassigned || Career.Specialty==EQRNPCRole::Leader)
		{
			// Twelve crafts. The twelfth number is Leader, which is no craft: Hunter.
			Career.Specialty=static_cast<EQRNPCRole>(1+GetTypeHash(DisplayName.ToString())%12);
			if (Career.Specialty==EQRNPCRole::Leader) Career.Specialty=EQRNPCRole::Hunter;
		}
	}
	if (Career.Skill<=0.f)
	{
		Career.Skill=Career.bVeteran ? FMath::FRandRange(7.f,10.f) : FMath::FRandRange(3.f,7.f);
		Career.Composure=FMath::FRandRange(2.f,9.f);
		if (Career.bVeteran) Career.XP=FMath::FRandRange(25.f,45.f);
	}
	if (Career.Auras.Num()!=3)
	{
		Career.Auras.SetNum(3);
		for (int I=0; I<3; ++I) RollAura(I,true);
	}
}

FString AQRNPCColonist::Profile() const
{
	const FString Craft=RoleName(Career.Specialty);
	FString Result=FString::Printf(TEXT("Specialty   %s"),*Craft);
	if (Career.bVeteran) Result+=TEXT("    /    Veteran");
	Result+=FString::Printf(TEXT("\n%s    /    Once a %s"),*QRPeople::Names(*this),*QRPeople::Wide(QRPeople::TradeOf(*this).Was));
	if (!bRecruited) return Result;
	Result+=FString::Printf(TEXT("    /    %s"),Career.Bunk.IsValid() ?
		*QRPeople::Wide(QRHome::Name(QRHome::Grade(FMath::Min<uint8>(Career.HomeGrade,3)))) : TEXT("No bunk"));
	if (GaveNotice()) Result+=TEXT("\nWANTS TO LEAVE    /    \"")+LeaveReason()+TEXT("\"");
	if (Leads())
	{
		const TCHAR* State=IsTraining() ? TEXT("In training") : AtDesk() ? TEXT("Office") :
			Career.Duty==EQRLeaderDuty::Escort ? TEXT("Field escort") : TEXT("Field work");
		Result+=FString::Printf(TEXT("\n%s lead    /    %s    /    %.1f XP%s"),*RoleName(Department(ColonistRole)),State,
			Career.XP,Aptitude()<3.f ? TEXT("    /    Inexperienced") : TEXT(""));
		// The concern this head is waiting to raise as a directive.
		if (const AQRGameMode* GM=GetWorld()->GetAuthGameMode<AQRGameMode>())
			if (GM->MissionDirector)
			{
				const FString Note=GM->MissionDirector->DeskSummary(Department(ColonistRole),false);
				if (!Note.IsEmpty()) Result+=FString(TEXT("\n"))+Note;
			}
	}
	if (const auto* Life=UQRCampLife::Get(this))
		if (const FString Weighs=Life->StrainLine(*this); !Weighs.IsEmpty()) Result+=FString(TEXT("\n"))+Weighs;
	if (Leads() && !Career.Bottleneck.IsNone())
		Result+=FString::Printf(TEXT("\n%s   /   %.1f h   /   %s"),
			Career.bRecoveryGoal ? TEXT("Restore service") : TEXT("Reported"),Career.BlockedHours,*Guidance(Career.Bottleneck));
	if (!AtDesk() && !IsTraining())
		Result+=FString::Printf(TEXT("\n%s    /    Work rate %d%%"),Matches() ? TEXT("In specialty") :
			QRPeople::Knows(*this,ColonistRole) ? TEXT("Knows it from before") : TEXT("Outside specialty"),
			FMath::RoundToInt(WorkRate*100.f));
	if (!WorkReport.IsEmpty()) Result+=FString::Printf(TEXT("\nTrade %d   /   %s"),QRWork::Level(TradeXP()),*WorkReport);
	Result+=FString(TEXT("\n"))+ShiftLine();
	return Result;
}

void AQRNPCColonist::UpdateRegistry()
{
	if (auto* State=FindColonyState())
		for (auto& Record : State->SurvivorRecords)
		{
			if (Record.SurvivorId!=GetFName()) continue;
			Record.CurrentRole=ColonistRole;
			Record.bIsLeader=Leads();
			Record.LeaderType=Leads() ? UQRLeaderComponent::GetNaturalLeaderTypeForRole(ColonistRole) : EQRLeaderType::None;
			Record.FieldMorale=0.f;
			break;
		}
}

void AQRNPCColonist::SetDuty(EQRLeaderDuty Duty, AQRCharacter* Player)
{
	if (!HasAuthority()) return;
	Career.Duty=Duty;
	if (!Leads())
	{
		Career.Focus=0;
		Career.Bottleneck=NAME_None;
		Career.BlockedHours=0;
		Career.bRecoveryGoal=false;
	}
	if (Brain)
	{
		Brain->ClearOrders();
		if (Duty==EQRLeaderDuty::Escort && Player) Brain->OrderFollow(Player);
	}
	EnsureHaulerKit();
	RefreshWorkPost();
	UpdateRegistry();
	ForceNetUpdate();
}

void AQRNPCColonist::AdvanceTeams(UWorld* World,float Hours,float Seconds)
{
	auto* GM=World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!GM || !GM->ColonyState) return;
	auto* State=GM->ColonyState.Get();
	GM->WorkOrders.TimberFocusHours=FMath::Max(0.f,GM->WorkOrders.TimberFocusHours-Hours);
	TArray<AQRNPCColonist*> Crew;
	TMap<EQRNPCRole,AQRNPCColonist*> Heads;
	TMap<EQRNPCRole,int32> Working;
	TMap<FGuid,AQRFramePiece*> Posts;
	for (TActorIterator<AQRFramePiece> It(World); It; ++It)
		{
			if (It->IsTerminal()) Posts.Add(It->Guid(),*It);
			else if (!GM->bCreativeMode) It->WeatherWall(Hours);
		}
	for (AQRNPCColonist* It : UQRColonyActorIndex::Colonists(World))
	{
		auto* C=It;
		if (!C->bRecruited || C->IsColonistDead() || !C->Brain) continue;
		Crew.Add(C);
		C->TeamFocus=0;
		auto& Job=C->Career;
		const auto Team=Department(C->ColonistRole);
		if (Job.Bunk.IsValid())
		{
			if (auto* Bed=Posts.FindRef(Job.Bunk))
				C->Brain->AssignedBed=Bed->GetActorLocation()+Bed->GetActorForwardVector()*94.;
		}
		C->CropContam=QRCrop::HandsDecay(C->CropContam,Hours);
		C->WashHoursLeft=FMath::Max(0.f,C->WashHoursLeft-Hours);
		Job.ShakenHours=FMath::Max(0.f,Job.ShakenHours-Hours);
		if (Job.ShakenHours<=0.f && Job.StrainKind>0) { Job.StrainKind=0; Job.StrainAbout.Reset(); }
		Job.CooldownHours=FMath::Max(0.f,Job.CooldownHours-Hours);
		if (C->Leads())
		{
			if (!Posts.Contains(Job.Office) || Heads.Contains(Team)) continue;
			Heads.Add(Team,C);
			if (C->AtDesk() || C->IsTraining())
			{
				auto* Site=Posts.FindRef(C->IsTraining() ? Job.School : Job.Office);
				if (Site) C->Brain->AssignedWorkPost=Site->GetActorLocation()+Site->GetActorForwardVector()*105.;
			}
			if (Job.Duty==EQRLeaderDuty::Escort && !C->Brain->IsFollowing() && GM->GetHostCharacter())
				C->Brain->OrderFollow(GM->GetHostCharacter());
		}
		else if (C->CanWorkJob() && C->Brain->State==EQRNPCBrainState::Work)
		{
			const auto* Route=C->FindComponentByClass<UQRHaulerComponent>();
			const bool OnRoute=Route && Route->State!=EQRHaulerState::Idle;
			const bool AtPost=FVector::Dist2D(C->GetActorLocation(),C->Brain->AssignedWorkPost)<C->JobReachCm;
			if (OnRoute || C->IsHunting() || (AtPost && C->IsBusy())) ++Working.FindOrAdd(Team);
		}
	}

	TMap<EQRNPCRole,QRTeam::Modifiers> Benefits;
	TSet<FGuid> Teaching;
	for (const auto& Pair : Heads)
	{
		auto* C=Pair.Value;
		auto& Job=C->Career;
		if (!C->IsTraining() || !Posts.Contains(Job.School)) continue;
		// An absent instructor pauses the course. Another available leader can take over.
		auto Available=[&](const AQRNPCColonist* Mentor)
		{
			return Mentor->AtDesk() && Posts.Contains(Mentor->Career.Office) && !Teaching.Contains(Mentor->Career.Office);
		};
		AQRNPCColonist* Instructor=nullptr;
		for (auto* Mentor : Crew)
		{
			if (!Available(Mentor)) continue;
			if (!Instructor) Instructor=Mentor;
			if (Mentor->Career.Office==Job.InstructorOffice) { Instructor=Mentor; break; }
		}
		Job.InstructorOffice=Instructor ? Instructor->Career.Office : FGuid();
		if (Instructor)
		{
			Teaching.Add(Job.InstructorOffice);
			Instructor->Brain->AssignedWorkPost=Posts.FindRef(Job.School)->GetActorLocation()+
				Posts.FindRef(Job.School)->GetActorRightVector()*145.;
		}
		if (!Job.InstructorOffice.IsValid()) continue;
		Job.TrainingHours-=Hours;
		if (Job.TrainingHours<=0.f)
		{
			C->RollAura(Job.TrainingSlot,Job.bRollTier);
			Job.CooldownHours=FMath::Max(0.f,14.f*24.f+Job.TrainingHours);
			Job.TrainingHours=0;
			Job.TrainingSlot=INDEX_NONE;
			Teaching.Remove(Job.InstructorOffice);
			Job.InstructorOffice.Invalidate();
			Job.School.Invalidate();
			C->SetDuty(EQRLeaderDuty::Office);
		}
	}

	if (GM->MissionDirector)
	{
		TArray<EQRNPCRole> Staffed;
		for (const auto& Pair : Heads)
			if (Pair.Value->Career.Auras.Num()==3) Staffed.Add(Pair.Key);
		GM->MissionDirector->ReleaseHeadlessDesks(Staffed,Hours);
	}

	TArray<AQRNPCColonist*> AtDesks;
	for (const auto& Pair : Heads)
	{
		auto* C=Pair.Value;
		auto& Job=C->Career;
		if (Job.Auras.Num()!=3) continue;
		const bool bField=Job.Duty==EQRLeaderDuty::FieldWork || Job.Duty==EQRLeaderDuty::Escort;
		const bool bOffice=C->AtDesk() && !Teaching.Contains(Job.Office);
		// Every desk may have directives (DT_LeaderDirectives), not only timber and stone.
		GM->CheckWorkOrder(C,Posts.FindRef(Job.Office)->GetActorLocation(),Hours,
			bOffice && Seconds<=2.f && C->Brain->State==EQRNPCBrainState::Work);
		if (bOffice)
		{
			FName Issue;
			bool bObserved=false;
			for (auto* Member : Crew)
			{
				if (Member->Leads() || Department(Member->ColonistRole)!=Pair.Key) continue;
				if (C->FitsDepartment()) Member->TeamFocus=Job.Focus;
				if (!Member->CanWorkJob() || Member->Brain->State!=EQRNPCBrainState::Work) continue;
				bObserved=true;
				if (Issue.IsNone() || Member->WorkBlocker==Job.Bottleneck) Issue=Member->WorkBlocker;
			}
			if (bObserved && !Job.bRecoveryGoal && Hours>0 && Seconds<=2.f)
			{
				// Ignore the brief planning delay when a new shift begins.
				if (Issue.IsNone() && !Job.Bottleneck.IsNone())
				{
					bool bPlanning=false;
					for (auto* Member : Crew)
						if (!Member->Leads() && Department(Member->ColonistRole)==Pair.Key &&
							Member->CanWorkJob() && Member->WorkReport.IsEmpty()) bPlanning=true;
					if (bPlanning) Issue=Job.Bottleneck;
				}
				if (Issue!=Job.Bottleneck) { Job.Bottleneck=Issue; Job.BlockedHours=0; }
				if (!Issue.IsNone())
				{
					Job.BlockedHours+=Hours;
					Job.bRecoveryGoal=QRWork::Escalation(12.f,Job.BlockedHours,.8f+.04f*C->Aptitude())>=100.f;
				}
			}
		}
		const bool bLeading=bOffice && C->Brain->State==EQRNPCBrainState::Work &&
			FVector::Dist2D(C->GetActorLocation(),C->Brain->AssignedWorkPost)<C->JobReachCm;
		if (bLeading) AtDesks.Add(C);
		Job.XP=FMath::Min(100000.f,Job.XP+QRTeam::Experience(Seconds,Working.FindRef(Pair.Key),bLeading));
		const float Base=UQRMath::LeaderBuffScalar(C->Aptitude(),C->FitsDepartment() ? Job.Skill : 2.f);
		auto& Gives=Benefits.Add(Pair.Key,QRTeam::Effects(bOffice,bField,C->FitsDepartment(),Job.bVeteran,Base,
			Job.Auras[0].Value,Job.Auras[1].Value,Job.Auras[2].Value,false,
			(Job.Auras[0].bAlternative ? 1 : 0) | (Job.Auras[1].bAlternative ? 2 : 0) |
			(Job.Auras[2].bAlternative ? 4 : 0)));
		// What weighs on them, and the requests nobody answered (QRStrainRules.h).
		if (const auto* Row=bOffice ? UQRCampLife::StrainOf(*C) : nullptr) { Gives.Pace*=Row->Pace; Gives.Travel*=Row->Travel; }
		if (const auto* Camp=UQRCampLife::Get(World)) Gives.Pace*=1.f-Camp->Unanswered(Pair.Key);
	}

	// A bought labour study lifts everyone's pace; 1.0 until one is.
	const float Labor=UQRResearchComponent::ColonyBonus(World, FName(TEXT("NPCWorkRateBonus")));
	const auto* Life=UQRCampLife::Get(World);
	for (auto* C : Crew)
	{
		const QRTrait::FRow Like=QRPeople::Of(*C);
		const auto Mod=Benefits.FindRef(Department(C->ColonistRole));
		for (auto& Record : State->SurvivorRecords)
		{
			if (Record.SurvivorId!=C->GetFName()) continue;
			Record.FieldMorale=Mod.Morale+(Life ? Life->MoodOf(*C) : 0.f);
			break;
		}
		const float Mood=State->GetSurvivorMorale(C->GetFName());
		const float Stability=1.f-.003f*State->LeadershipInstabilityScore;
		const float Personal=QRTeam::Worker(C->Matches(),C->FitsDepartment() || QRPeople::Knows(*C,C->ColonistRole))*
			QRTrait::Pace(Like,GM->GetDayProgress(),Mood,AtDesks.ContainsByPredicate([C](const AQRNPCColonist* Head)
				{ return Department(Head->ColonistRole)==Department(C->ColonistRole); }));
		const QRStrain::FRow* Weighs=C->Leads() ? nullptr : UQRCampLife::StrainOf(*C);
		// Their day goes on first, so a tired body works slower from this second.
		C->PassHours(Hours,Seconds,Mood,Mod.Pace);
		C->WorkRate=Personal*(Weighs ? Weighs->Pace : 1.f)*Mod.Pace*Stability*(.50f+.007f*Mood)/.85f*Labor*C->ShiftRate();
		C->SkillRate=Mod.Technique;
		// 12 % faster along a way with a light and a bunk half way (QRMissionTaskRules.h).
		C->TravelRate=FMath::Clamp(C->WorkRate*Mod.Travel*Like.Travel*UQRMissionQuests::WayPace(C),.4f,1.8f);
	}

	// One operator per station. Empty benches retain their original player rate.
	TSet<AQRNPCColonist*> Assigned;
	for (auto* C : Crew) C->Station=nullptr;
	for (TActorIterator<AQRCraftingBench> It(World); It; ++It)
	{
		if (!It->Crafting) continue;
		It->Crafting->CrewRate=1.f;
		It->LabRate=0.f;
		AQRNPCColonist* Operator=nullptr;
		float Best=0.f;
		for (auto* C : Crew)
		{
			if (Assigned.Contains(C) || !C->CanWorkJob() || C->IsClearingUp() || C->ColonistRole!=It->CrewRole() ||
				C->Brain->State!=EQRNPCBrainState::Work || C->GetDistanceTo(*It)>C->JobReachCm) continue;
			const float Score=C->WorkRate*C->SkillRate;
			if (Score>Best) { Best=Score; Operator=C; }
		}
		if (Operator)
		{
			Assigned.Add(Operator);
			Operator->Station=*It;
			// A good operator speeds the bench; a poor one must never make it
			// slower than the same bench with nobody at it.
			It->Crafting->CrewRate=FMath::Clamp(Best,1.f,2.f);
			// A researcher adds points of their own to the project instead
			// (AQRCraftingBench::Tick).
			if (It->IsResearchBench())
				It->LabRate=QRWorkday::LabPoints(QRWork::Rate(Operator->WorkRate,Operator->SkillRate,Operator->TradeXP()));
		}
	}
	CheckLeavers(World);
	if (Seconds<=2.f && Hours>0.f) PlaceIdleHands(World,Crew,Heads,AtDesks,Hours);
}

int32 AQRNPCColonist::TradeXP() const
{
	const int32 Index=int32(ColonistRole);
	return Career.JobXP.IsValidIndex(Index) ? Career.JobXP[Index] : 0;
}

void AQRNPCColonist::CreditTask(EQRNPCRole Job,FName Evidence)
{
	if (!HasAuthority() || Job<=EQRNPCRole::Unassigned || Job==EQRNPCRole::Leader) return;
	const int32 Index=int32(Job);
	if (Career.JobXP.Num()<=Index) Career.JobXP.SetNumZeroed(Index+1);
	Career.JobXP[Index]=FMath::Min(Career.JobXP[Index],99999)+1;
	ReportService(GetWorld(),Job,Evidence);
}

void AQRNPCColonist::ReportService(UWorld* World,EQRNPCRole Job,FName Evidence)
{
	if (!World || !World->GetAuthGameMode<AQRGameMode>()) return;
	for (AQRNPCColonist* It : UQRColonyActorIndex::Colonists(World))
	{
		if (!It->Leads() || It->IsColonistDead() || Department(It->ColonistRole)!=Department(Job)) continue;
		auto& Head=It->Career;
		if (!Head.bRecoveryGoal) continue;
		const FName Issue=Head.Bottleneck;
		if (Issue==TEXT("Axe") && Evidence!=TEXT("MAT_GLASSBARK_LOG")) continue;
		if (Issue==TEXT("Pick") && Evidence!=TEXT("MAT_STONE_CHUNK")) continue;
		if ((Issue==TEXT("Logs") || Issue==TEXT("Stone") || Issue==TEXT("Scrap") || Issue==TEXT("Inputs")) && Evidence!=Issue) continue;
		if (auto* State=It->FindColonyState())
			for (auto& R : State->SurvivorRecords)
				if (Department(R.CurrentRole)==Department(Job)) R.Morale=FMath::Min(100.f,R.Morale+4.f);
		Head.bRecoveryGoal=false;
		Head.Bottleneck=NAME_None;
		Head.BlockedHours=0.f;
		break;
	}
}

FString AQRNPCColonist::Guidance(FName Issue)
{
	if (Issue==TEXT("Depot")) return TEXT("Build a depot near the crew");
	if (Issue==TEXT("Space")) return TEXT("Make room in local storage");
	if (Issue==TEXT("Pick")) return TEXT("Stock a pick for a stone delivery");
	if (Issue==TEXT("Axe")) return TEXT("Stock an axe for a Glassbark delivery");
	if (Issue==TEXT("Nodes")) return TEXT("Move storage closer to live resources");
	if (Issue==TEXT("Path")) return TEXT("Open the route to the work site");
	if (Issue==TEXT("Logs")) return TEXT("Stock a Glassbark log near the damaged wall");
	if (Issue==TEXT("Stone")) return TEXT("Stock stone near the damaged wall");
	if (Issue==TEXT("Scrap")) return TEXT("Stock scrap metal near the damaged wall");
	if (Issue==TEXT("Inputs")) return TEXT("Supply the stalled bench from a nearby depot");
	if (Issue==TEXT("Station")) return TEXT("Build the station this job is done at");
	if (Issue==TEXT("Food")) return TEXT("Stock raw meat or tubers near the Cookfire");
	if (Issue==TEXT("Fire")) return TEXT("Stock branches or logs, the fire is out");
	if (Issue==TEXT("Spares")) return TEXT("Stock fastener sets and fuse links, a machine needs work");
	if (Issue==TEXT("Project")) return TEXT("Choose a project or a study at the Research Bench");
	if (Issue==TEXT("Parts")) return TEXT("The project waits for a reference part");
	if (Issue==TEXT("Weapon")) return TEXT("Stock a bow, a spear or a gun for the hunter");
	if (Issue==TEXT("Heart")) return TEXT("Raise the mood, they will not work far from the stores");
	if (Issue==TEXT("Medicine")) return TEXT("Stock bandages, splints and medicine, care by hand takes long");
	if (Issue==TEXT("Rounds")) return TEXT("Stock arrows or rounds for the hunter's weapon");
	return TEXT("Check the crew at the office");
}
