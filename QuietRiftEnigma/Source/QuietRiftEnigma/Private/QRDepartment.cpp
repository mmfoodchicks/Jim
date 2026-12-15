#include "QRNPCColonist.h"
#include "QRCharacter.h"
#include "QRCraftingBench.h"
#include "QRCraftingComponent.h"
#include "QRColonyStateComponent.h"
#include "QRFramePiece.h"
#include "QRGameMode.h"
#include "QRLeaderComponent.h"
#include "QRMath.h"
#include "QRNPCBrainComponent.h"
#include "QRTeamRules.h"
#include "Engine/World.h"
#include "EngineUtils.h"

EQRNPCRole AQRNPCColonist::Department(EQRNPCRole CraftRole)
{
	// The ten department tracks in the Leadership Bible. Builders report to Engineering.
	return CraftRole==EQRNPCRole::Builder ? EQRNPCRole::Engineer : CraftRole;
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
		&& Brain && !Brain->IsFollowing() && !Brain->IsHolding();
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
			Career.Specialty=static_cast<EQRNPCRole>(1+GetTypeHash(DisplayName.ToString())%11);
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
	if (!bRecruited) return Result;
	Result+=FString::Printf(TEXT("    /    %s"),Career.Bunk.IsValid() ? TEXT("Housed") : TEXT("No bunk"));
	if (Leads())
	{
		const TCHAR* State=IsTraining() ? TEXT("In training") : AtDesk() ? TEXT("Office") :
			Career.Duty==EQRLeaderDuty::Escort ? TEXT("Field escort") : TEXT("Field work");
		Result+=FString::Printf(TEXT("\n%s lead    /    %s    /    %.1f XP%s"),*RoleName(Department(ColonistRole)),State,
			Career.XP,Aptitude()<3.f ? TEXT("    /    Inexperienced") : TEXT(""));
		if (Career.ShakenHours>0.f) Result+=FString::Printf(TEXT("\nShaken   -10%%   /   %.1f h left"),Career.ShakenHours);
	}
	if (!AtDesk() && !IsTraining())
		Result+=FString::Printf(TEXT("\n%s    /    Work rate %d%%"),Matches() ? TEXT("In specialty") : TEXT("Outside specialty"),
			FMath::RoundToInt(WorkRate*100.f));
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
	TArray<AQRNPCColonist*> Crew;
	TMap<EQRNPCRole,AQRNPCColonist*> Heads;
	TMap<EQRNPCRole,int32> Working;
	TMap<FGuid,AQRFramePiece*> Posts;
	for (TActorIterator<AQRFramePiece> It(World); It; ++It)
		if (It->IsTerminal()) Posts.Add(It->Guid(),*It);
	for (TActorIterator<AQRNPCColonist> It(World); It; ++It)
	{
		auto* C=*It;
		if (!C->bRecruited || C->IsColonistDead() || !C->Brain) continue;
		Crew.Add(C);
		auto& Job=C->Career;
		const auto Team=Department(C->ColonistRole);
		if (Job.Bunk.IsValid())
		{
			if (auto* Bed=Posts.FindRef(Job.Bunk))
				C->Brain->AssignedBed=Bed->GetActorLocation()+Bed->GetActorForwardVector()*94.;
		}
		Job.ShakenHours=FMath::Max(0.f,Job.ShakenHours-Hours);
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
		else if (C->CanWorkJob() && C->Brain->State==EQRNPCBrainState::Work) ++Working.FindOrAdd(Team);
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

	for (const auto& Pair : Heads)
	{
		auto* C=Pair.Value;
		auto& Job=C->Career;
		if (Job.Auras.Num()!=3) continue;
		const bool bField=Job.Duty==EQRLeaderDuty::FieldWork || Job.Duty==EQRLeaderDuty::Escort;
		const bool bOffice=C->AtDesk() && !Teaching.Contains(Job.Office);
		const bool bLeading=bOffice && C->Brain->State==EQRNPCBrainState::Work &&
			FVector::Dist2D(C->GetActorLocation(),C->Brain->AssignedWorkPost)<C->JobReachCm;
		Job.XP=FMath::Min(100000.f,Job.XP+QRTeam::Experience(Seconds,Working.FindRef(Pair.Key),bLeading));
		const float Base=UQRMath::LeaderBuffScalar(C->Aptitude(),C->FitsDepartment() ? Job.Skill : 2.f);
		Benefits.Add(Pair.Key,QRTeam::Effects(bOffice,bField,C->FitsDepartment(),Job.bVeteran,Base,
			Job.Auras[0].Value,Job.Auras[1].Value,Job.Auras[2].Value,Job.ShakenHours>0,
			(Job.Auras[0].bAlternative ? 1 : 0) | (Job.Auras[1].bAlternative ? 2 : 0) |
			(Job.Auras[2].bAlternative ? 4 : 0)));
	}

	for (auto* C : Crew)
	{
		const auto Mod=Benefits.FindRef(Department(C->ColonistRole));
		for (auto& Record : State->SurvivorRecords)
		{
			if (Record.SurvivorId!=C->GetFName()) continue;
			Record.FieldMorale=Mod.Morale;
			break;
		}
		const float Mood=State->GetSurvivorMorale(C->GetFName());
		const float Stability=1.f-.003f*State->LeadershipInstabilityScore;
		const float Personal=QRTeam::Worker(C->Matches(),C->FitsDepartment());
		C->WorkRate=Personal*Mod.Pace*Stability*(.50f+.007f*Mood)/.85f;
		C->SkillRate=Mod.Technique;
		C->TravelRate=FMath::Clamp(C->WorkRate*Mod.Travel,.4f,1.8f);
	}

	// One operator per station. Empty benches retain their original player rate.
	TSet<AQRNPCColonist*> Assigned;
	for (TActorIterator<AQRCraftingBench> It(World); It; ++It)
	{
		if (!It->Crafting) continue;
		It->Crafting->CrewRate=1.f;
		AQRNPCColonist* Operator=nullptr;
		float Best=0.f;
		for (auto* C : Crew)
		{
			if (Assigned.Contains(C) || !C->CanWorkJob() || C->ColonistRole!=It->CrewRole() ||
				C->Brain->State!=EQRNPCBrainState::Work || C->GetDistanceTo(*It)>C->JobReachCm) continue;
			const float Score=C->WorkRate*C->SkillRate;
			if (Score>Best) { Best=Score; Operator=C; }
		}
		if (Operator)
		{
			Assigned.Add(Operator);
			It->Crafting->CrewRate=FMath::Clamp(Best,.35f,2.f);
		}
	}
}
