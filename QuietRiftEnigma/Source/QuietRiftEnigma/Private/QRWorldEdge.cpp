#include "QRWorldEdge.h"
#include "QRMapRules.h"
#include "QRWorldGenSubsystem.h"
#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

namespace QRWorldEdge
{
	QREdge::FRim RimOf(const UObject* Context)
	{
		const UWorld* World = Context ? Context->GetWorld() : nullptr;
		const UQRWorldGenSubsystem* Grid = World ? World->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
		return Grid && Grid->bGenerated ? QREdge::Rim(Grid->WorldMapSizeKm, Grid->HazardBeltMeters) : QREdge::FRim();
	}

	double Depth(const UObject* Context, const FVector& At) { return QREdge::Depth(RimOf(Context), OutM(At)); }
	float  Dust(const UObject* Context, const FVector& At)  { return float(QREdge::Dust(RimOf(Context), OutM(At))); }

	FVector Lean(const UObject* Context, const FVector& At, const FVector& Wish)
	{
		const double Deep = Depth(Context, At);
		if (Deep <= 0.0) return Wish;
		const QREdge::FStep Left = QREdge::Lean({Wish.X, Wish.Y}, At.X, At.Y, Deep);
		return FVector(Left.X, Left.Y, Wish.Z);
	}

	FString WayOut(const FVector& At)
	{
		return FString(ANSI_TO_TCHAR(QRMap::Compass(QRMap::BearingDeg(QRMap::EastOf(At.X), QRMap::NorthOf(At.Y)))));
	}

	bool GroundBelow(const AActor& Who, const FVector& From, double DownCm, FVector& Out)
	{
		const UWorld* World = Who.GetWorld();
		if (!World) return false;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(QREdgeGround), false, &Who);
		TArray<AActor*> Along;
		Who.GetAttachedActors(Along);
		Query.AddIgnoredActors(Along);
		FHitResult Hit;
		if (!World->LineTraceSingleByChannel(Hit, From, From - FVector(0.0, 0.0, DownCm), ECC_Pawn, Query)) return false;
		double Tall = 0.0;
		if (const ACharacter* Body = Cast<ACharacter>(&Who)) Tall = Body->GetDefaultHalfHeight();
		Out = Hit.ImpactPoint + FVector(0.0, 0.0, Tall + 50.0);
		return true;
	}

	bool KeepIn(AActor& Who)
	{
		const QREdge::FRim Rim = RimOf(&Who);
		const FVector At = Who.GetActorLocation();
		if (!Rim.Exists() || !Who.HasAuthority() || OutM(At) <= Rim.WallM + 3.0) return false;
		const FVector Spot = At.GetSafeNormal2D() * (Rim.WallM - 2.0) * 100.0;
		FVector Back;
		if (!GroundBelow(Who, FVector(Spot.X, Spot.Y, At.Z + 3000.0), 12000.0, Back)) Back = FVector(Spot.X, Spot.Y, At.Z);
		if (const ACharacter* Body = Cast<ACharacter>(&Who))
			if (UCharacterMovementComponent* Legs = Body->GetCharacterMovement()) Legs->StopMovementImmediately();
		return Who.TeleportTo(Back, Who.GetActorRotation(), false, true);
	}

	static void EdgeCommand(const TArray<FString>& Args, UWorld* World)
	{
		const APlayerController* First = World && World->GetAuthGameMode() ? World->GetFirstPlayerController() : nullptr;
		APawn* Me = First ? First->GetPawn() : nullptr;
		const QREdge::FRim Rim = RimOf(Me);
		if (!Me || !Rim.Exists())
		{
			UE_LOG(LogTemp, Log, TEXT("[QREdge] this world has no edge"));
			return;
		}
		if (Args.Num() > 0)
		{
			const FVector Way = Me->GetActorLocation().IsNearlyZero() ? FVector::ForwardVector : Me->GetActorLocation().GetSafeNormal2D();
			const FVector Spot = Way * (Rim.WallM - FCString::Atod(*Args[0])) * 100.0;
			FVector There;
			if (GroundBelow(*Me, FVector(Spot.X, Spot.Y, Me->GetActorLocation().Z + 30000.0), 100000.0, There))
				Me->SetActorLocation(There, false, nullptr, ETeleportType::TeleportPhysics);
		}
		const FVector Here = Me->GetActorLocation();
		UE_LOG(LogTemp, Log, TEXT("[QREdge] the belt begins %.0f m out, the wall stands at %.0f m. You are %.0f m out, depth %.2f, dust %.2f, the way out is %s"),
			Rim.InnerM, Rim.WallM, OutM(Here), Depth(Me, Here), Dust(Me, Here), *WayOut(Here));
	}
	static FAutoConsoleCommandWithWorldAndArgs EdgeConsoleCommand(
		TEXT("qr.Edge"),
		TEXT("qr.Edge: log where the world ends. qr.Edge 300: put you 300 m in front of the wall first (host only)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&EdgeCommand));
}
