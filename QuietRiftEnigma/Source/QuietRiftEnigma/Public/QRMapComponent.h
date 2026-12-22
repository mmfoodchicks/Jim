#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/TimerHandle.h"
#include "QRMapSave.h"
#include "QRMapRules.h"
#include "QRMapComponent.generated.h"

class AQRCartographyBoard;
class AQRCharacter;
class AQRNPCColonist;

// What the cartography board shows besides the sheet.
USTRUCT()
struct FQRBoardPage
{
	GENERATED_BODY()

	UPROPERTY() TArray<FQRScoutReport> Reports;   // newest first, words only
	UPROPERTY() TArray<FQRScoutTrip> Trips;
	UPROPERTY() bool bScoutsGoOut = true;
	UPROPERTY() FString Note;                     // why nobody is going out, when nobody is
};

/**
 * One player's line to the map keeper (UQRMapDirector), added to each pawn
 * by the host. The host's own screen reads the sheet itself; a guest gets
 * the ground in small parts and the marks by replication, and keeps a copy.
 * Only the owner receives anything.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRMapComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRMapComponent();

	static UQRMapComponent* For(const AQRCharacter* Whose);

	// Read by the screen, on every machine. The counters go up when
	// something changed.
	const QRMap::FGround& GetGround() const;
	uint32 GroundRev = 0;
	uint32 MarksRev = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Marks) TArray<FQRMapMark> Marks;
	UPROPERTY(ReplicatedUsing = OnRep_Marks) FQRBoardPage Page;

	// ── Host ─────────────────────────────────────────────────────
	void Owe(const std::vector<QRMap::FBlockKey>& Changed);
	void OweAll();
	void Pump();   // sends a little of what is owed
	void SetMarks(const TArray<FQRMapMark>& Now);
	void SetPage(const FQRBoardPage& Now);
	bool AtBoard() const;               // still standing at the one they used
	TWeakObjectPtr<AQRCartographyBoard> OpenBoard;

	// ── Asked by the screen ──────────────────────────────────────
	UFUNCTION(Server, Reliable) void Server_Pin(uint8 Kind, float Xm, float Ym);
	UFUNCTION(Server, Reliable) void Server_RubOut(int32 Id);
	UFUNCTION(Server, Reliable) void Server_PinReport(int32 ReportId);
	UFUNCTION(Server, Reliable) void Server_ScoutsGoOut(bool bGo);
	UFUNCTION(Server, Reliable) void Server_SendScout(AQRNPCColonist* Who, int32 PinId);
	UFUNCTION(Server, Reliable) void Server_LeaveBoard();

	// The answer to any of those, for the open screen.
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnMapAnswer, const FString&);
	FOnMapAnswer OnAnswer;

	UFUNCTION(Client, Reliable) void Client_ShowBoard(AQRCartographyBoard* Table);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

	UFUNCTION() void OnRep_Marks();
	UFUNCTION(Server, Reliable) void Server_Hello();
	UFUNCTION(Client, Reliable) void Client_Ground(bool bFresh, const TArray<uint8>& Packed);
	UFUNCTION(Client, Reliable) void Client_Answer(const FString& Said);

private:
	AQRCharacter* Player() const;
	bool IsRemote() const;                     // host: this pawn's player sits elsewhere
	void SayHello();

	QRMap::FGround Copy;                       // a guest's own
	std::vector<QRMap::FBlockKey> Pending;     // host: blocks this guest lacks
	bool bGuestReady = false;                  // host: the guest's end exists
	bool bStartFresh = false;                  // host: the next part starts the copy anew
	bool bHeard = false;                       // guest: the first part arrived
	FTimerHandle HelloTimer;
};
