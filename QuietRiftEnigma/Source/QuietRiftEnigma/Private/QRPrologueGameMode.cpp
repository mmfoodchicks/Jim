#include "Prologue/QRPrologueGameMode.h"
#include "Prologue/QRPrologueDirector.h"
#include "Prologue/QRPrologueSubsystem.h"
#include "Prologue/QRPrologueRules.h"
#include "QRCharacter.h"
#include "QRGameState.h"
#include "QRHUD.h"
#include "QRLoadingScreenSubsystem.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

AQRPrologueGameMode::AQRPrologueGameMode()
{
	// The same pawn the surface uses, found the same way.
	static ConstructorHelpers::FClassFinder<APawn> BPCharacter(TEXT("/Game/QuietRift/Characters/BP_QRCharacter"));
	if (BPCharacter.Class)
	{
		DefaultPawnClass = BPCharacter.Class;
	}
	else
	{
		DefaultPawnClass = AQRCharacter::StaticClass();
	}
	GameStateClass = AQRGameState::StaticClass();
	HUDClass = AQRHUD::StaticClass();
	SurfaceMap = QRPrologue::DefaultSurfaceMap;
}

void AQRPrologueGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	const FString Next = UGameplayStatics::ParseOption(Options, TEXT("Next"));
	if (!Next.IsEmpty()) SurfaceMap = Next;
	bWantCreative = UGameplayStatics::ParseOption(Options, TEXT("Mode")).Equals(TEXT("Creative"), ESearchCase::IgnoreCase);
	// The ship is played alone (a joining guest is refused in PreLogin); the
	// host's co-op choice is carried to the surface map instead.
	bWantListen = UGameplayStatics::ParseOption(Options, TEXT("Coop")) == TEXT("1");

	const FString Level = UGameplayStatics::ParseOption(Options, TEXT("Difficulty"));
	WantDifficulty = Level.IsEmpty() ? FString() : TEXT("?Difficulty=") + Level;

	const FString Jump = UGameplayStatics::ParseOption(Options, TEXT("Jump"));
	if (!Jump.IsEmpty())
	{
		const int64 Value = StaticEnum<EQRPrologueState>()->GetValueByNameString(Jump);
		if (Value != INDEX_NONE) JumpState = static_cast<EQRPrologueState>(Value);
	}
}

void AQRPrologueGameMode::InitGameState()
{
	Super::InitGameState();
	// Creative means free ammunition, which would empty the range station of its point.
	if (AQRGameState* ShipState = GetGameState<AQRGameState>()) ShipState->bCreativeMode = false;
}

void AQRPrologueGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
	// Only remote players come through here; the host does not.
	if (ErrorMessage.IsEmpty()) ErrorMessage = TEXT("The host is in the prologue. Join after landing.");
}

void AQRPrologueGameMode::StartPlay()
{
	Super::StartPlay();

	if (UWorld* World = GetWorld())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Director = World->SpawnActor<AQRPrologueDirector>(AQRPrologueDirector::StaticClass(), FTransform::Identity, Params);
	}

	// The menu travelled here behind the loading screen; without this call it
	// would wait out its "nobody claimed me" timer over the title card.
	if (UQRLoadingScreenSubsystem* Loading = UQRLoadingScreenSubsystem::Get(this))
	{
		Loading->RequestReveal();
	}

	if (!Director)
	{
		UE_LOG(LogTemp, Error, TEXT("[Prologue] no director: going straight to the surface"));
		// The same options the director would have sent, so a creative or hosted game stays one.
		const FString Options(UTF8_TO_TCHAR(QRPrologueRules::HandoffOptions(bWantCreative, false, bWantListen).c_str()) + WantDifficulty);
		UGameplayStatics::OpenLevel(this, FName(*SurfaceMap), true, Options);
	}
}

void AQRPrologueGameMode::QRPro_Jump(const FString& StateName)
{
	const int64 Value = StaticEnum<EQRPrologueState>()->GetValueByNameString(StateName);
	if (Value == INDEX_NONE || !Director)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Prologue] QRPro_Jump: unknown state '%s'"), *StateName);
		return;
	}
	Director->JumpToState(static_cast<EQRPrologueState>(Value));
}

void AQRPrologueGameMode::QRPro_PassAll()
{
	if (Director) Director->PassAllStations();
}

void AQRPrologueGameMode::QRPro_Cue(FName CueId)
{
	if (UQRPrologueSubsystem* Hub = UQRPrologueSubsystem::Get(this))
	{
		const float Seconds = Hub->PlayCue(CueId);
		UE_LOG(LogTemp, Log, TEXT("[Prologue] cue %s: %.2f s"), *CueId.ToString(), Seconds);
	}
}

void AQRPrologueGameMode::QRPro_Lights(const FString& LightsName)
{
	const int64 Value = StaticEnum<EQRShipLightState>()->GetValueByNameString(LightsName);
	UQRPrologueSubsystem* Hub = UQRPrologueSubsystem::Get(this);
	if (Value != INDEX_NONE && Hub) Hub->SetShipLights(static_cast<EQRShipLightState>(Value));
}

void AQRPrologueGameMode::QRPro_Handoff()
{
	if (Director) Director->BeginHandoff(false);
}
