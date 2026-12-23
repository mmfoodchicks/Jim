#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "QRSaveTypes.h"
#include "QRLegacyDirector.generated.h"

class AQRFactionCamp;
class AQRGameMode;
class AQRNPCColonist;
class UQRNeighbourDirector;
struct FQRLegacyBoard;
struct FQRNPCAppearance;

/**
 * People who leave the colony together, the camp they make, and what becomes
 * of the colony when nobody is left. Rules and numbers: QRLegacyRules.h.
 *
 *  - A few people who share a grievance while morale is at the bottom say that
 *    they will go together, days before they do. Who belongs to the group is in
 *    each one's Career.LeaveWith, so every machine can read it. One who goes
 *    alone is QRMorale.cpp's.
 *  - They make a camp of their own: an AQRFactionCamp with a founder. This keeps
 *    who lives there, and sends them home again when things are better.
 *  - A colony that nobody lives in has ended. That is a page in the journal, not
 *    the end of the game: after some days somebody comes and begins again.
 *
 * Host only, on the game mode, made on first use and looked at once a second by
 * UQRNeighbourDirector, which also walks the people in.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRLegacyDirector : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRLegacyDirector();

	UPROPERTY() FQRLegacySaveData Record;

	// The host's own, null on a guest's machine.
	static UQRLegacyDirector* Get(const UObject* WorldContext);

	void Look(double Now, float Hours, UQRNeighbourDirector& Neighbours);
	void Publish(FQRLegacyBoard& Out) const;
	// A save is being applied. Call it before the camps' own numbers are put
	// back (AQRGameMode::RestoreCamps): the camps our people made stand again.
	void Restore(const FQRLegacySaveData& Saved);

	// ── Losing people (QRMorale.cpp) ─────────────────────────────
	// In the camp and nothing going on: somebody who could walk out now.
	static bool IsAtHome(const AQRNPCColonist& Person);
	// The line everybody sees while a group means to go; empty = there is none.
	FString Notice() const;
	// The one who spoke for them still means to go.
	bool SpeakerGoes() const;
	// People already talk of going together, or have said that they will:
	// nobody packs alone meanwhile, they wait for each other.
	bool HoldsTheRest() const { return Record.Told > 0 || Record.GoAtHour > 0.0; }
	// A player asked one of them to stay.
	void NoteTalk() { ++Record.Asked; }
	// Somebody walks out for good. Of a group each is remembered, and Way
	// becomes the way they all take. True = one of a group.
	bool NoteLeft(const AQRNPCColonist& Person, FVector& Way);

	// ── The camps they made ──────────────────────────────────────
	// The face at the gate. False = nobody we knew lives there any more.
	bool Resemble(const AQRFactionCamp& Camp, FQRNPCAppearance& Look) const;
	// The one at the gate was killed. Their name, empty = nobody we knew.
	FString LostAt(const AQRFactionCamp& Camp);
	// Some of a camp leave it for good: those we know come off its list.
	TArray<FQRNPCSaveData> TakeFrom(FName CampId, int32 Many);
	// They asked to come back. Refused: turned away by a player, or not answered at all.
	void NoteRefused(FName CampId, bool bTold);
	void NoteHome(FName CampId, const FString& Name);
	// One of those we knew died. CampId = the camp they still belonged to, None = no camp.
	void NoteDead(FName CampId, const FString& Name);
	// The camp stands empty: nobody lives here (QRLegacy::FLife).
	bool IsOver() const { return Record.bOver; }

	// Names and looks for the ones who once lived here.
	static void Dress(const FQRNPCSaveData& Person, FQRNPCAppearance& Look);

	// For play tests (qr.Breakaway).
	FString Force(const FString& What);

private:
	AQRGameMode* Game() const;
	TArray<AQRNPCColonist*> Crew() const;        // recruited, alive and not on the way out
	void TellAll(const FString& Line) const;

	void NoteTheDead();
	void WatchRaids(double Now, const TArray<AQRNPCColonist*>& People);
	void TendGroup(double Now, float Hours, const TArray<AQRNPCColonist*>& People);
	void Depart(double Now, uint8 Over, const TArray<AQRNPCColonist*>& People);
	void TendCamps(double Now, float Hours, const TArray<AQRNPCColonist*>& People, UQRNeighbourDirector& Neighbours);
	void TendLife(float Hours, const TArray<AQRNPCColonist*>& People, UQRNeighbourDirector& Neighbours);
	void WritePage();

	bool FindGround(const FVector& Colony, FVector& Out) const;
public:
	// Level ground for a camp, clear of every other place, in the first ring round
	// Middle (metres) that has some.
	static bool FreeGround(UWorld* World, const FVector& Middle, TConstArrayView<FVector2D> Rings, uint32 Seed, FVector& Out);
private:
	// "Tumelo's camp in the north", or what there is to say without the camp.
	FString NameOf(const FQRBreakawaySaveData& Row) const;
	AQRFactionCamp* Raise(FQRBreakawaySaveData& Row);
	AQRFactionCamp* CampOf(FName Id) const;
	FQRBreakawaySaveData* RowOf(FName Id);

	// The camp the group that is leaving right now goes to: an index into Record.Camps.
	int32 Setting = INDEX_NONE;
	double NextLook = 0.0;              // world seconds
	float Owed = 0.0f;                  // game hours since the last full look
	// This raid: who ran, and who sat it out or fought.
	TSet<FName> Fled, Faced;
	bool bRaid = false;
	bool bSeenEmpty = false;            // at the look before this one: a load brings people back a little later
};
