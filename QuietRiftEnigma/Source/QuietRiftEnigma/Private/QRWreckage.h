#pragma once

#include "CoreMinimal.h"
#include "Prologue/QRPrologueSceneRules.h"
#include "Prologue/QRPrologueTypes.h"

class AActor;
class UDataTable;
class UMaterialInstanceDynamic;
class USceneComponent;

// DT_PrologueDebris in flight: panels, bodies, pods, halves of a ship, shooting
// stars and what burns up. Everything is built while the title card is up and
// waits out of sight; a group begins when the beat table calls it. Where a
// piece is follows from its age alone (QRPrologueSceneRules.h).
//
// The parts belong to the host actor, which keeps them alive.
class FQRWreckage
{
public:
	void Load(AActor* InHost, const UDataTable* Table);
	// A group begins now, from this place in the outside's frame. Begins again when called again.
	void Start(FName Group, double Clock, const FVector& From, bool bNoGraphic);
	void StopAll();
	void Tick(double Clock, const FTransform& Outside, const FVector& Eye);

private:
	enum class EFlight : uint8 { Solid, Forward, Leak, Star, Fireball };
	struct FPiece
	{
		int32 Group = 0;
		EFlight Flight = EFlight::Solid;
		USceneComponent* Part = nullptr;             // null = nothing could be built; it still counts time
		USceneComponent* Smoke = nullptr;            // the long tail of what burns
		UMaterialInstanceDynamic* Dye = nullptr;
		QRPrologueScene::FVec From, Velocity, InCluster;
		FQuat Turn = FQuat::Identity;
		FVector Axis = FVector::UpVector;
		double Spin = 0.0;                           // radians per second
		double Speed = 0.0;
		float SpawnAt = 0.f, Life = 0.f;
		int32 Index = 0, Count = 1;
		uint32 Seed = 0;
		bool bGraphic = false, bShown = false;
	};
	struct FFlock { FName Name; double Began = -1.0; FVector Base = FVector::ZeroVector; bool bNoGraphic = false; };

	AActor* Host = nullptr;
	TArray<FFlock> Groups;
	TArray<FPiece> Pieces;

	USceneComponent* Pivot() const;
	void Make(FPiece& Piece, const FQRCineDebrisRow& Row) const;
	USceneComponent* Streak(const FLinearColor& Nits, UMaterialInstanceDynamic*& OutDye) const;
	static void Show(FPiece& Piece, bool bShown);
};
