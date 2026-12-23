#include "QRPlayerLook.h"
#include "QRCharacter.h"
#include "QRCreatorWidget.h"
#include "QRLoadingScreenSubsystem.h"
#include "QRLookRules.h"
#include "QRNPCAppearance.h"
#include "QRSurvivalComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Misc/ConfigCacheIni.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

namespace QRPlayerLookLocal
{
	// The section the join panel keeps its address and name in.
	const TCHAR* const Section = TEXT("/Script/QuietRiftEnigma.UserSettings");
	const TCHAR* const LookKey = TEXT("PlayerLook");
	const TCHAR* const NameKey = TEXT("PlayerLookName");
	const TCHAR* const PronounKey = TEXT("PlayerPronouns");
}

// ── The last look on this computer ────────────────────────────────

UQRLookMemory* UQRLookMemory::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* Game = World ? World->GetGameInstance() : nullptr;
	return Game ? Game->GetSubsystem<UQRLookMemory>() : nullptr;
}

void UQRLookMemory::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Last = QRAppearance::LookOf(QRLook::Choice());
	if (!GConfig) return;
	FString Line, Name;
	QRLook::Choice Choice;
	if (GConfig->GetString(QRPlayerLookLocal::Section, QRPlayerLookLocal::LookKey, Line, GGameUserSettingsIni)
		&& QRLook::Read(TCHAR_TO_UTF8(*Line), Choice))
	{
		Last = QRAppearance::LookOf(Choice);
		bKnown = true;
	}
	if (GConfig->GetString(QRPlayerLookLocal::Section, QRPlayerLookLocal::NameKey, Name, GGameUserSettingsIni))
	{
		Who.DisplayName = UQRLookComponent::CleanName(Name);
	}
	int32 Pronouns = int32(EQRPronouns::They);
	GConfig->GetInt(QRPlayerLookLocal::Section, QRPlayerLookLocal::PronounKey, Pronouns, GGameUserSettingsIni);
	Who.Pronouns = EQRPronouns(FMath::Clamp(Pronouns, 0, int32(EQRPronouns::They)));
}

void UQRLookMemory::Keep(const FQRCharacterAppearance& Look, const FQRPlayerIdentity& Identity)
{
	Last = Look;
	Who = Identity;
	Who.DisplayName = UQRLookComponent::CleanName(Identity.DisplayName);
	bKnown = true;
	if (!GConfig) return;
	const std::string Line = QRLook::Write(QRAppearance::ChoiceOf(Look));
	GConfig->SetString(QRPlayerLookLocal::Section, QRPlayerLookLocal::LookKey, UTF8_TO_TCHAR(Line.c_str()), GGameUserSettingsIni);
	GConfig->SetString(QRPlayerLookLocal::Section, QRPlayerLookLocal::NameKey, *Who.DisplayName, GGameUserSettingsIni);
	GConfig->SetInt(QRPlayerLookLocal::Section, QRPlayerLookLocal::PronounKey, int32(Who.Pronouns), GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

// ── The person ──────────────────────────────────────

UQRLookComponent::UQRLookComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UQRLookComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UQRLookComponent, Shown);
	DOREPLIFETIME(UQRLookComponent, bChosen);
}

FString UQRLookComponent::CleanName(const FString& Typed)
{
	FString Out;
	for (const TCHAR C : Typed)
	{
		if (C >= 32 && C != 127) Out.AppendChar(C);
	}
	return Out.TrimStartAndEnd().Left(QRLook::LongestName).TrimEnd();
}

void UQRLookComponent::Settle(const FQRCharacterAppearance& NewLook, const FQRPlayerIdentity& NewIdentity)
{
	AQRCharacter* Me = Cast<AQRCharacter>(GetOwner());
	if (!Me || !Me->HasAuthority()) return;
	// Only what is on the lists, whoever sent it.
	Shown = QRAppearance::LookOf(QRAppearance::ChoiceOf(NewLook));
	bChosen = true;

	FQRPlayerIdentity Identity = NewIdentity;
	Identity.DisplayName = CleanName(NewIdentity.DisplayName);
	if (Identity.DisplayName.IsEmpty()) Identity.DisplayName = Me->PlayerIdentity.DisplayName;
	Me->PlayerIdentity = Identity;
	// A guest's player name stays what they joined as: the host's save files
	// them under it (AQRGameMode::GuestKeyFor).
	APlayerState* State = Me->GetPlayerState();
	if (State && Me->IsLocallyControlled() && !Identity.DisplayName.IsEmpty()) State->SetPlayerName(Identity.DisplayName);
	Dress();
}

void UQRLookComponent::SettleFromMemory()
{
	const UQRLookMemory* Memory = UQRLookMemory::Get(this);
	if (Memory && Memory->HasLook()) Settle(Memory->Look(), Memory->Identity());
}

void UQRLookComponent::BodyReady()
{
	if (!bChosen && GetOwner() && GetOwner()->GetNetMode() == NM_Standalone) SettleFromMemory();
	Dress();
}

void UQRLookComponent::Choose(const FQRCharacterAppearance& NewLook, const FQRPlayerIdentity& NewIdentity)
{
	if (UQRLookMemory* Memory = UQRLookMemory::Get(this)) Memory->Keep(NewLook, NewIdentity);
	if (GetOwner() && GetOwner()->HasAuthority()) Settle(NewLook, NewIdentity);
	else Server_Choose(NewLook, NewIdentity);
}

void UQRLookComponent::Server_Choose_Implementation(const FQRCharacterAppearance& NewLook, const FQRPlayerIdentity& NewIdentity)
{
	Settle(NewLook, NewIdentity);
}

void UQRLookComponent::OnRep_Shown()
{
	// The first one arrives before BeginPlay, which dresses.
	if (GetOwner() && GetOwner()->HasActorBegunPlay()) Dress();
}

void UQRLookComponent::Dress()
{
	AQRCharacter* Me = Cast<AQRCharacter>(GetOwner());
	USkeletalMeshComponent* Body = Me ? Me->GetMesh() : nullptr;
	if (!Body || Me->GetNetMode() == NM_Standalone || Me->GetNetMode() == NM_DedicatedServer) return;
	// Nobody sees their own body: the kit is only loaded where it is looked at.
	if (Me->IsLocallyControlled() || Me->GetLocalRole() == ROLE_AutonomousProxy) return;
	if (Me->Survival && Me->Survival->bIsDead) return;   // a body on the ground keeps its clothes
	if (QRAppearance::WearLook(Me, Body, Shown, Parts).bNewBody) Me->RestartBodyClip();
}

// ── A guest nobody knows ────────────────────────────────────

void UQRLookComponent::Client_WhoAreYou_Implementation()
{
	const AQRCharacter* Me = Cast<AQRCharacter>(GetOwner());
	UWorld* World = GetWorld();
	if (!Me || !World) return;
	// The look from last time at once, so nobody meets a stranger in grey
	// while the screen is open.
	if (const UQRLookMemory* Memory = UQRLookMemory::Get(this); Memory && Memory->HasLook())
	{
		Server_Choose(Memory->Look(), Memory->Identity());
	}
	World->GetTimerManager().SetTimer(AskTimer, this, &UQRLookComponent::AskWhenReady, 0.5f, /*bLoop*/ true);
}

void UQRLookComponent::AskWhenReady()
{
	AQRCharacter* Me = Cast<AQRCharacter>(GetOwner());
	if (!Me || !Me->IsLocallyControlled() || Me->IsHeldForWorldBuild() || Me->GetTopOpenModal()) return;
	if (Me->Survival && Me->Survival->bIsDead) return;
	const UQRLoadingScreenSubsystem* Loading = UQRLoadingScreenSubsystem::Get(this);
	if (Loading && (Loading->IsLoading() || Loading->IsRevealing())) return;
	GetWorld()->GetTimerManager().ClearTimer(AskTimer);
	UQRCreatorWidget::OpenInWorld(Me, /*bFirstTime*/ true);
}
