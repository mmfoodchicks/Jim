#include "QRCheatManager.h"
#include "QRCharacter.h"
#include "QRGameMode.h"
#include "QRSurvivalComponent.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRColonyStateComponent.h"
#include "QRResearchComponent.h"
#include "QRFactionCamp.h"
#include "QRCampSimComponent.h"
#include "EngineUtils.h"
#include "QRPaperDirector.h"
#include "QRPredatorDirector.h"
#include "QRRemnantSite.h"
#include "QRStoryDirector.h"
#include "QRMissionDirector.h"
#include "QRWeatherComponent.h"
#include "QRWeaponComponent.h"
#include "QRWildlifeBase.h"
#include "CollisionQueryParams.h"
#include "Engine/Engine.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "UObject/UObjectHash.h"
#include "Engine/AssetManager.h"
#include "GameFramework/GameStateBase.h"
#include "Kismet/GameplayStatics.h"

// Helper: find the local player's pawn cast to AQRCharacter, or nullptr
static AQRCharacter* GetLocalCharacter(APlayerController* PC)
{
	return PC ? Cast<AQRCharacter>(PC->GetPawn()) : nullptr;
}

void UQRCheatManager::QRGiveItem(const FString& ItemId, int32 Quantity)
{
#if !UE_BUILD_SHIPPING
	APlayerController* PC  = GetPlayerController();
	AQRCharacter*      Chr = GetLocalCharacter(PC);
	if (!Chr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRCheat] QRGiveItem: no local character"));
		return;
	}

	UQRInventoryComponent* Inv = Chr->FindComponentByClass<UQRInventoryComponent>();
	if (!Inv)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRCheat] QRGiveItem: character has no UQRInventoryComponent"));
		return;
	}

	const int32 SafeQty = FMath::Clamp(Quantity, 1, 9999);

	// Resolve the item definition via the asset manager. The cheat manager only runs in
	// dev builds, so a synchronous load is acceptable if the asset isn't already in memory.
	UAssetManager& AM = UAssetManager::Get();
	const FPrimaryAssetId AssetId(TEXT("QRItem"), FName(*ItemId));
	const UQRItemDefinition* Def = Cast<UQRItemDefinition>(AM.GetPrimaryAssetObject(AssetId));
	if (!Def)
	{
		const FSoftObjectPath Path = AM.GetPrimaryAssetPath(AssetId);
		Def = Path.IsValid() ? Cast<UQRItemDefinition>(Path.TryLoad()) : nullptr;
	}
	if (!Def)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRCheat] QRGiveItem: item '%s' not found in QRItem primary assets"), *ItemId);
		return;
	}

	int32 Remainder = 0;
	EQRInventoryResult Result = Inv->TryAddByDefinition(Def, SafeQty, Remainder);
	UE_LOG(LogTemp, Log, TEXT("[QRCheat] GiveItem %s x%d → result %d remainder %d"), *ItemId, SafeQty, (int32)Result, Remainder);
#endif
}

void UQRCheatManager::QRSetMorale(float Value)
{
#if !UE_BUILD_SHIPPING
	if (AGameStateBase* GS = UGameplayStatics::GetGameState(GetPlayerController()))
	{
		if (UQRColonyStateComponent* Colony = GS->FindComponentByClass<UQRColonyStateComponent>())
		{
			// SetColonyMorale moves every colonist's record too; a bare
			// field write was averaged back on the next 60 s recalculation.
			Colony->SetColonyMorale(FMath::Clamp(Value, 0.0f, 100.0f));
			UE_LOG(LogTemp, Log, TEXT("[QRCheat] SetMorale → %.1f"), Colony->ColonyMorale);
		}
	}
#endif
}

void UQRCheatManager::QRForceRaid()
{
#if !UE_BUILD_SHIPPING
	// The nearest faction camp (the Concordat garrison included) launches
	// at the colony and skips the march: the party spawns at the staging
	// point on the next world tick. (The old AQRRaidScheduler path was
	// never placed in any level and is gone.)
	APlayerController* PC = GetPlayerController();
	UWorld* W = PC ? PC->GetWorld() : nullptr;
	if (!W) return;
	const FVector From = PC->GetPawn() ? PC->GetPawn()->GetActorLocation() : FVector::ZeroVector;

	AQRFactionCamp* Best = nullptr;
	float BestD2 = TNumericLimits<float>::Max();
	for (TActorIterator<AQRFactionCamp> It(W); It; ++It)
	{
		if (!It->Sim) continue;
		const float D2 = FVector::DistSquared2D(From, It->GetActorLocation());
		if (D2 < BestD2) { BestD2 = D2; Best = *It; }
	}
	if (!Best)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRCheat] ForceRaid: no faction camp in the world"));
		return;
	}
	const bool bOk = Best->Sim->ForceLaunchRaid(/*bSkipMarch*/ true);
	UE_LOG(LogTemp, Log, TEXT("[QRCheat] ForceRaid: %s %s"), *Best->Sim->CampId.ToString(),
		bOk ? TEXT("launched (arrives next tick)") : TEXT("found no target"));
#endif
}

void UQRCheatManager::QRUnlockTech(const FString& TechNodeId)
{
#if !UE_BUILD_SHIPPING
	if (AGameStateBase* GS = UGameplayStatics::GetGameState(GetPlayerController()))
	{
		if (UQRResearchComponent* Research = GS->FindComponentByClass<UQRResearchComponent>())
		{
			Research->ForceUnlockTechNode(FName(*TechNodeId));
			UE_LOG(LogTemp, Log, TEXT("[QRCheat] UnlockTech %s"), *TechNodeId);
		}
	}
#endif
}

void UQRCheatManager::QRSetHealth(float Value)
{
#if !UE_BUILD_SHIPPING
	AQRCharacter* Chr = GetLocalCharacter(GetPlayerController());
	if (!Chr) return;
	if (UQRSurvivalComponent* Surv = Chr->FindComponentByClass<UQRSurvivalComponent>())
	{
		const float Clamped = FMath::Clamp(Value, 0.0f, Surv->MaxHealth);
		Surv->Health = Clamped;
		// Tell the HUD / listeners -- a bare field write left the health
		// bar showing the old value until the next real damage event.
		Surv->OnHealthChanged.Broadcast(Surv->Health);
		UE_LOG(LogTemp, Log, TEXT("[QRCheat] SetHealth → %.1f"), Clamped);
	}
#endif
}

void UQRCheatManager::QRDamage(float Amount)
{
#if !UE_BUILD_SHIPPING
	AQRCharacter* Chr = GetLocalCharacter(GetPlayerController());
	if (!Chr || Amount <= 0.0f) return;
	if (UQRSurvivalComponent* Surv = Chr->FindComponentByClass<UQRSurvivalComponent>())
	{
		Surv->ApplyDamage(Amount, EQRInjuryType::None, /*DamageCauser*/ nullptr);
		UE_LOG(LogTemp, Log, TEXT("[QRCheat] Damage %.1f → HP %.1f"), Amount, Surv->Health);
	}
#endif
}

void UQRCheatManager::QRAdvanceTime(float GameHours)
{
#if !UE_BUILD_SHIPPING
	if (AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr)
	{
		GM->AdvanceWorldTime(GameHours);
		UE_LOG(LogTemp, Log, TEXT("[QRCheat] Advancing world clock %.1f game hours"), GameHours);
	}
#endif
}

void UQRCheatManager::QRKillAllInjuries()
{
#if !UE_BUILD_SHIPPING
	AQRCharacter* Chr = GetLocalCharacter(GetPlayerController());
	if (!Chr) return;
	if (UQRSurvivalComponent* Surv = Chr->FindComponentByClass<UQRSurvivalComponent>())
	{
		Surv->ActiveInjuries.Empty();
		UE_LOG(LogTemp, Log, TEXT("[QRCheat] All injuries cleared"));
	}
#endif
}

void UQRCheatManager::QRSetWeather(const FString& WeatherType, float Intensity, float DurationHours)
{
#if !UE_BUILD_SHIPPING
	// Find the weather component anywhere in the world (lives on GameState or a world actor)
	TArray<AActor*> Actors;
	UGameplayStatics::GetAllActorsOfClass(GetPlayerController(), AActor::StaticClass(), Actors);
	for (AActor* A : Actors)
	{
		UQRWeatherComponent* W = A->FindComponentByClass<UQRWeatherComponent>();
		if (!W) continue;

		static const TMap<FString, EQRWeatherEvent> EventMap =
		{
			{ TEXT("DustStorm"),     EQRWeatherEvent::DustStorm     },
			{ TEXT("AcidRain"),      EQRWeatherEvent::AcidRain      },
			{ TEXT("VentEruption"),  EQRWeatherEvent::VentEruption  },
			{ TEXT("HeatWave"),      EQRWeatherEvent::HeatWave      },
			{ TEXT("IceFog"),        EQRWeatherEvent::IceFog        },
			{ TEXT("MagneticStorm"), EQRWeatherEvent::MagneticStorm },
		};

		const EQRWeatherEvent* Found = EventMap.Find(WeatherType);
		if (!Found)
		{
			UE_LOG(LogTemp, Warning, TEXT("[QRCheat] Unknown weather type '%s'. Valid: DustStorm AcidRain VentEruption HeatWave IceFog MagneticStorm"), *WeatherType);
			return;
		}

		W->TriggerWeatherEvent(*Found, FMath::Clamp(Intensity, 0.0f, 1.0f), FMath::Max(DurationHours, 0.1f));
		UE_LOG(LogTemp, Log, TEXT("[QRCheat] SetWeather %s intensity=%.2f duration=%.1fh"), *WeatherType, Intensity, DurationHours);
		return;
	}
	UE_LOG(LogTemp, Warning, TEXT("[QRCheat] No UQRWeatherComponent found in world"));
#endif
}

void UQRCheatManager::QRPredators(float Pressure)
{
#if !UE_BUILD_SHIPPING
	UQRPredatorDirector* Hunters = UQRPredatorDirector::Get(GetPlayerController());
	const FString Said = Hunters ? Hunters->Force(Pressure, false) : FString(TEXT("no director in this world"));
	UE_LOG(LogTemp, Log, TEXT("[QRCheat] Predators: %s"), *Said);
	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 12.0f, FColor::White, Said);
#endif
}

void UQRCheatManager::QRPredatorVisit()
{
#if !UE_BUILD_SHIPPING
	UQRPredatorDirector* Hunters = UQRPredatorDirector::Get(GetPlayerController());
	const FString Said = Hunters ? Hunters->Force(-1.0f, true) : FString(TEXT("no director in this world"));
	UE_LOG(LogTemp, Log, TEXT("[QRCheat] Predators: %s"), *Said);
	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 12.0f, FColor::White, Said);
#endif
}

void UQRCheatManager::QRRemnantGo(int32 Site)
{
#if !UE_BUILD_SHIPPING
	APlayerController* PC = GetPlayerController();
	AQRCharacter* Chr = GetLocalCharacter(PC);
	if (!Chr) return;
	for (TActorIterator<AQRRemnantSite> It(Chr->GetWorld()); It; ++It)
	{
		if (int32(It->GetDesign()) != Site - 1) continue;
		const FVector At = It->WayIn() + FVector(0.0, 0.0, 120.0);
		const FRotator Facing(0.0, (It->GetActorLocation() - At).Rotation().Yaw, 0.0);
		Chr->TeleportTo(At, Facing, /*bIsATest*/ false, /*bNoCheck*/ true);
		PC->SetControlRotation(Facing);
		UE_LOG(LogTemp, Log, TEXT("[QRCheat] Before %s (%s)"), *It->GetSiteName(), *It->SiteId.ToString());
		return;
	}
	UE_LOG(LogTemp, Warning, TEXT("[QRCheat] This world has no Remnant site %d"), Site);
#endif
}

void UQRCheatManager::QRRemnantWake(int32 State)
{
#if !UE_BUILD_SHIPPING
	const AQRCharacter* Chr = GetLocalCharacter(GetPlayerController());
	AQRRemnantSite* Site = Chr ? AQRRemnantSite::Nearest(Chr->GetWorld(), Chr->GetActorLocation()) : nullptr;
	if (!Site) { UE_LOG(LogTemp, Warning, TEXT("[QRCheat] No Remnant site in this world")); return; }
	const QRRemnant::EWake Wake = QRRemnant::EWake(FMath::Clamp(State, 0, 4));
	Site->SetWakeState(EQRRemnantWakeState(QRRemnant::SavedOf(Wake)));
	UE_LOG(LogTemp, Log, TEXT("[QRCheat] %s: %s"), *Site->GetSiteName(), ANSI_TO_TCHAR(QRRemnant::Of(Wake).Word));
#endif
}

void UQRCheatManager::QRRemnantHold(int32 Hold)
{
#if !UE_BUILD_SHIPPING
	const AQRCharacter* Chr = GetLocalCharacter(GetPlayerController());
	AQRRemnantSite* Site = Chr ? AQRRemnantSite::Nearest(Chr->GetWorld(), Chr->GetActorLocation()) : nullptr;
	if (!Site) { UE_LOG(LogTemp, Warning, TEXT("[QRCheat] No Remnant site in this world")); return; }
	Site->SetHold(QRRemnant::EHold(FMath::Clamp(Hold, 0, int32(QRRemnant::EHold::Count) - 1)));
	UE_LOG(LogTemp, Log, TEXT("[QRCheat] %s"), *Site->GetMapLabel());
#endif
}

void UQRCheatManager::QRObscura(int32 Leads)
{
#if !UE_BUILD_SHIPPING
	const AQRGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (UQRStoryDirector* Story = Mode && Mode->MissionDirector ? Mode->MissionDirector->GetStory() : nullptr) Story->GiveLeads(Leads);
#endif
}

void UQRCheatManager::QRPapers(int32 Row)
{
#if !UE_BUILD_SHIPPING
	UQRPaperDirector* Keeper = GetWorld() ? GetWorld()->GetSubsystem<UQRPaperDirector>() : nullptr;
	if (!Keeper) return;
	UE_LOG(LogTemp, Warning, TEXT("[QRCheat] Notes\n%s"), *Keeper->Report());
	AQRCharacter* Chr = GetLocalCharacter(GetPlayerController());
	FVector Where;
	if (Row >= 0 && Chr && Keeper->PlaceOf(Row, Where)) Chr->TeleportTo(Where + FVector(0.0, 0.0, 200.0), Chr->GetActorRotation());
#endif
}

void UQRCheatManager::QRRootCause(int32 Way)
{
#if !UE_BUILD_SHIPPING
	const AQRGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (UQRStoryDirector* Story = Mode && Mode->MissionDirector ? Mode->MissionDirector->GetStory() : nullptr)
		UE_LOG(LogTemp, Warning, TEXT("[QRCheat] Root Cause: %s"), *Story->SkipToRoot(uint8(FMath::Clamp(Way, 1, 3))));
#endif
}

void UQRCheatManager::QRRemnantParty()
{
#if !UE_BUILD_SHIPPING
	const AQRCharacter* Chr = GetLocalCharacter(GetPlayerController());
	if (AQRRemnantSite* Site = Chr ? AQRRemnantSite::Nearest(Chr->GetWorld(), Chr->GetActorLocation()) : nullptr) Site->SendParty();
#endif
}

void UQRCheatManager::QRSpawnAnimal(const FString& SpeciesId, int32 Count)
{
#if !UE_BUILD_SHIPPING
	APlayerController* PC = GetPlayerController();
	APawn* Me = PC ? PC->GetPawn() : nullptr;
	UWorld* W = Me ? Me->GetWorld() : nullptr;
	if (!W || !Me->HasAuthority()) return;
	TArray<UClass*> Kinds;
	GetDerivedClasses(AQRWildlifeBase::StaticClass(), Kinds, true);
	UClass* Wanted = nullptr;
	FString Known;
	for (UClass* Kind : Kinds)
	{
		const FName Id = GetDefault<AQRWildlifeBase>(Kind)->SpeciesId;
		if (Id.IsNone() || Kind->HasAnyClassFlags(CLASS_Abstract)) continue;
		if (Id.ToString().Equals(SpeciesId, ESearchCase::IgnoreCase)) Wanted = Kind;
		Known += TEXT(" ") + Id.ToString();
	}
	if (!Wanted)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRCheat] No animal '%s'. Known:%s"), *SpeciesId, *Known);
		return;
	}
	const int32 Many = FMath::Clamp(Count, 1, 20);
	const FVector Ahead = Me->GetActorForwardVector().GetSafeNormal2D();
	const FVector Across(-Ahead.Y, Ahead.X, 0.0);
	const int32 Herd = Many > 1 ? FMath::RandRange(1, 1000000) : 0;
	int32 Made = 0;
	for (int32 I = 0; I < Many; ++I)
	{
		const FVector At = Me->GetActorLocation() + Ahead * (2000.0 + (I / 4) * 500.0) + Across * ((I % 4) - 1.5) * 500.0;
		FHitResult Ground;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(QRSpawnAnimal), false, Me);
		if (!W->LineTraceSingleByChannel(Ground, At + FVector(0, 0, 3000), At - FVector(0, 0, 6000), ECC_WorldStatic, Query)) continue;
		FActorSpawnParameters How;
		How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		const FVector Up(0, 0, GetDefault<AQRWildlifeBase>(Wanted)->BodyHeightMeters * 60.0);
		if (AQRWildlifeBase* Animal = W->SpawnActor<AQRWildlifeBase>(Wanted, Ground.ImpactPoint + Up, (-Ahead).Rotation(), How))
		{
			if (Herd) Animal->JoinHerd(Herd, I);
			++Made;
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[QRCheat] SpawnAnimal %s: %d of %d"), *SpeciesId, Made, Many);
#endif
}

void UQRCheatManager::QRClearWeather()
{
#if !UE_BUILD_SHIPPING
	TArray<AActor*> Actors;
	UGameplayStatics::GetAllActorsOfClass(GetPlayerController(), AActor::StaticClass(), Actors);
	for (AActor* A : Actors)
	{
		if (UQRWeatherComponent* W = A->FindComponentByClass<UQRWeatherComponent>())
		{
			W->EndWeatherEvent();
			UE_LOG(LogTemp, Log, TEXT("[QRCheat] Weather cleared"));
			return;
		}
	}
#endif
}

void UQRCheatManager::QRPrintVitals()
{
#if !UE_BUILD_SHIPPING
	AQRCharacter* Chr = GetLocalCharacter(GetPlayerController());
	if (!Chr) { UE_LOG(LogTemp, Warning, TEXT("[QRCheat] No character")); return; }

	if (UQRSurvivalComponent* Surv = Chr->FindComponentByClass<UQRSurvivalComponent>())
	{
		const FString Msg = FString::Printf(
			TEXT("[QRVitals] HP=%.1f/%.1f  Hunger=%.1f  Thirst=%.1f  Fatigue=%.1f  Temp=%.1fC  Dead=%d  Injuries=%d"),
			Surv->Health, Surv->MaxHealth, Surv->Hunger, Surv->Thirst, Surv->Fatigue,
			Surv->CoreTemperature, Surv->bIsDead ? 1 : 0, Surv->ActiveInjuries.Num()
		);
		UE_LOG(LogTemp, Log, TEXT("%s"), *Msg);
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 8.0f, FColor::Cyan, Msg);
	}
#endif
}
