#include "QRNightDirector.h"
#include "QRCharacter.h"
#include "QRColonyBoardComponent.h"
#include "QRFieldShelter.h"
#include "QRFirstNight.h"
#include "QRGameMode.h"
#include "QRMissionDirector.h"
#include "QRNightRules.h"
#include "QRSurvivalComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

namespace QRNightHost
{
	static FString NameOf(const AQRCharacter& Who)
	{
		const APlayerState* Player = Who.GetPlayerState();
		return Player ? Player->GetPlayerName() : FString(TEXT("Somebody"));
	}
	static std::string Plain(const FString& Text) { return std::string(TCHAR_TO_UTF8(*Text)); }
	static bool IsNight(const AQRGameMode& Mode) { return Mode.GetDayProgress() >= 0.5f; }
}

UQRNightDirector::UQRNightDirector()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;   // only while somebody lies down
	PrimaryComponentTick.TickInterval = 0.25f;
}

UQRNightDirector* UQRNightDirector::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	AQRGameMode* Mode = World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!Mode) return nullptr;
	UQRNightDirector* Found = Mode->FindComponentByClass<UQRNightDirector>();
	if (!Found && !Mode->IsActorBeingDestroyed())
	{
		Found = NewObject<UQRNightDirector>(Mode, TEXT("NightDirector"));
		Found->RegisterComponent();
	}
	return Found;
}

UQRNightDirector::FIn* UQRNightDirector::Find(const AQRCharacter* Who)
{
	return In.FindByPredicate([Who](const FIn& One) { return One.Body.Get() == Who; });
}

void UQRNightDirector::Enter(AQRCharacter& Who, AQRFieldShelter* Where)
{
	const AQRGameMode* Mode = Cast<AQRGameMode>(GetOwner());
	if (!Mode || !GetWorld()) return;
	if (In.IsEmpty()) bNight = QRNightHost::IsNight(*Mode);
	FIn* Mine = Find(&Who);
	if (!Mine) Mine = &In.AddDefaulted_GetRef();
	Mine->Body  = &Who;
	Mine->Where = Where;
	Mine->At    = Who.GetActorLocation();
	Mine->Since = GetWorld()->GetTimeSeconds();
	Mine->bLies = Where != nullptr;
	Who.SetNightPart(Mine->bLies, !Mine->bLies);
	SetComponentTickEnabled(true);
	Step();
}

void UQRNightDirector::Leave(AQRCharacter* Who)
{
	In.RemoveAll([Who](const FIn& One) { return One.Body.Get() == Who; });
	if (Who) Who->SetNightPart(false, false);
}

void UQRNightDirector::LieDown(AQRCharacter* Who, AQRFieldShelter* Where)
{
	if (Who && Where) Enter(*Who, Where);
}

void UQRNightDirector::Answer(AQRCharacter* Who, bool bYes)
{
	if (!Who || In.IsEmpty()) return;   // nobody asks
	if (!bYes)
	{
		Leave(Who);
		Step();
		return;
	}
	if (Find(Who)) return;
	AQRCharacter::FNightCost Cost;
	const FString Why = Who->WhyNotRest(nullptr, Cost);
	if (Why.IsEmpty()) Enter(*Who, nullptr);
	else Who->NotifyHUD(FText::FromString(Why), EQRNote::Refused);
}

void UQRNightDirector::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	Step();
}

void UQRNightDirector::Step()
{
	const AQRGameMode* Mode = Cast<AQRGameMode>(GetOwner());
	const UWorld* World = GetWorld();
	if (!Mode || !World) return;
	const double Now = World->GetTimeSeconds();
	In.RemoveAll([](const FIn& One) { return !One.Body.IsValid(); });   // left the game
	if (In.IsEmpty())
	{
		EverybodyUp();
		return;
	}
	if (bNight != QRNightHost::IsNight(*Mode))
	{
		EverybodyUp(bNight ? TEXT("It is light. Everybody is up.") : TEXT("It gets dark. Everybody is up."));
		return;
	}

	TArray<AQRCharacter*> Alive, Out;
	std::vector<QRNight::FPerson> People;
	std::vector<std::string> Lying, Awaited;
	FString Hurt;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		AQRCharacter* Body = It->Get() ? Cast<AQRCharacter>(It->Get()->GetPawn()) : nullptr;
		if (!Body || !Body->Survival || Body->IsHeldForWorldBuild()) continue;
		const FIn* Mine = Find(Body);
		const bool bDead = Body->Survival->bIsDead;
		if (bDead && !Mine) continue;   // the dead are not waited for

		QRNight::FPerson One;
		if (Mine)
		{
			One.bLies = Mine->bLies;
			One.bAgrees = !Mine->bLies;
			One.SinceIn = FMath::Max(Now - Mine->Since, 0.001);
			One.SinceHurt = bDead ? 0.0 : Body->SecondsSinceHurt();
			One.SinceFight = Body->SecondsSinceFight();
			One.MovedCm = FVector::Dist2D(Body->GetActorLocation(), Mine->At);
			if (Mine->bLies && !Mine->Where.IsValid()) One.MovedCm = 1.0e6;   // taken from over their head
		}
		People.push_back(One);
		Alive.Add(Body);
		if (One.WasHurt()) Hurt = QRNightHost::NameOf(*Body);
		if (One.IsOut())
		{
			Out.Add(Body);
			if (One.SinceFight <= 0.0)
				Body->NotifyHUD(NSLOCTEXT("QR", "NightHunted", "Something is after you. You are up."), EQRNote::Refused);
		}
		const bool bIn = One.IsIn() && !One.IsOut();
		if (!bIn) Awaited.push_back(QRNightHost::Plain(QRNightHost::NameOf(*Body)));
		else if (One.bLies) Lying.push_back(QRNightHost::Plain(QRNightHost::NameOf(*Body)));
	}

	const QRNight::EStep What = QRNight::Judge(People);
	if (What == QRNight::EStep::Hurt)
	{
		EverybodyUp(FString::Printf(TEXT("%s was hurt. Everybody is up."), *Hurt));
		return;
	}
	for (AQRCharacter* Body : Out) Leave(Body);
	if (What == QRNight::EStep::Nobody)
	{
		EverybodyUp();
		return;
	}
	if (UQRColonyBoardComponent* Board = UQRColonyBoardComponent::Get(this))
		Board->Night = UTF8_TO_TCHAR(QRNight::Line(Lying, Awaited, bNight).c_str());
	if (What == QRNight::EStep::Waits)
	{
		GoDark(false);
		return;
	}
	if (DarkAt < 0.0)
	{
		// The wait may have been long. Can everybody still take these hours?
		bool bAll = true;
		for (AQRCharacter* Body : Alive)
		{
			const FIn* Mine = Find(Body);
			AQRCharacter::FNightCost Cost;
			const FString Why = Body->WhyNotRest(Mine ? Mine->Where.Get() : nullptr, Cost);
			if (Why.IsEmpty()) continue;
			Body->NotifyHUD(FText::FromString(Why), EQRNote::Refused);
			Leave(Body);
			bAll = false;
		}
		if (bAll) GoDark(true);
		return;
	}
	if (Now - DarkAt >= QRNight::DarkSeconds) Pass(Alive);
}

void UQRNightDirector::Pass(const TArray<AQRCharacter*>& Alive)
{
	AQRGameMode* Mode = Cast<AQRGameMode>(GetOwner());
	if (!Mode) return;
	const float Hours = float(QRFirstNight::SleepHours(Mode->GetDayProgress()));
	for (AQRCharacter* Body : Alive)
	{
		const FIn* Mine = Find(Body);
		const bool bSlept = Mine && Mine->bLies;
		AQRCharacter::FNightCost Cost;
		Body->WhyNotRest(Mine ? Mine->Where.Get() : nullptr, Cost);   // the price as of now
		Body->SpendRest(Cost, bSlept);
		Body->NotifyHUD(FText::FromString(bNight
			? bSlept ? TEXT("Daybreak. You rested under cover.") : TEXT("Daybreak. You were up all night.")
			: bSlept ? TEXT("You rested under cover.") : TEXT("The others have rested.")));
	}
	// Cross sunrise even when the hours left were rounded down.
	Mode->AdvanceWorldTime(Hours + (bNight ? 0.001f : 0.0f));
	EverybodyUp();
}

void UQRNightDirector::GoDark(bool bDark)
{
	if (bDark == (DarkAt >= 0.0) || !GetWorld()) return;
	DarkAt = bDark ? GetWorld()->GetTimeSeconds() : -1.0;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* Player = It->Get())
			Player->ClientSetCameraFade(true, FColor::Black, bDark ? FVector2D(0.0, 1.0) : FVector2D(1.0, 0.0),
				bDark ? float(QRNight::DarkSeconds) * 0.8f : 1.2f, /*bFadeAudio*/ false, /*bHoldWhenFinished*/ bDark);
	}
}

void UQRNightDirector::EverybodyUp(const FString& Why)
{
	for (const FIn& One : In)
		if (AQRCharacter* Body = One.Body.Get()) Body->SetNightPart(false, false);
	In.Reset();
	GoDark(false);
	SetComponentTickEnabled(false);
	if (UQRColonyBoardComponent* Board = UQRColonyBoardComponent::Get(this)) Board->Night.Reset();
	const AQRGameMode* Mode = Cast<AQRGameMode>(GetOwner());
	if (!Why.IsEmpty() && Mode && Mode->MissionDirector) Mode->MissionDirector->TellAll(FText::FromString(Why));
}
