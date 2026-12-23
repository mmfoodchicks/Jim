#pragma once
#include "CoreMinimal.h"
#include "QRDepotRules.h"
#include "QRStockRules.h"
#include <string_view>

class AQRNPCColonist;

// Readings of the colony that the heads of department act on (QRHeads.cpp) and
// that their requests are measured by (QRLeaderDirectives.cpp). Server only.
namespace QRCampCount
{
	// Goods in all the stores, by the store each belongs in. Tools are left out:
	// the crew takes those along.
	struct FGoods
	{
		int32 All[QRDepot::KindCount]={};
		int32 Kept[QRDepot::KindCount]={};    // of these, in a store of that kind
		int32 Stray[QRDepot::KindCount]={};   // of these, in a store kept for something else
		// Not where they belong: strays, and what lies in a general store.
		int32 Loose(int32 Kind) const { return All[Kind]-Kept[Kind]; }
	};
	FGoods Goods(const UObject* World);
	// What the player asked for (QRStockRules.h): QRStock::NoWish when nothing.
	// The host's own record; a panel reads the colony board instead.
	int32 Wish(const UObject* World,QRStock::Good Of);
	// Pieces wanted in stores of this kind: the player's wish, or the usual.
	int32 Want(const UObject* World,QRDepot::Kind Kind,int32 Heads);
	// Kinds of goods the camp has enough of, for so many people.
	int32 Filled(const UObject* World,const FGoods& Have,int32 Heads);

	int32 Stores(const UObject* World,QRDepot::Kind Kind);
	// Stores well out of the camp, where loads are dropped halfway.
	inline constexpr double RelayFromCm=4000.;
	int32 Relays(const UObject* World,const FVector& Camp);
	// Stores that take everything: a food crate or a cold store is none.
	int32 Depots(const UObject* World);

	int32 Sleds(UWorld* World);              // set down, in a store or in somebody's pack
	int32 WornTools(const UObject* World);   // in the stores and on the crew
	inline constexpr float WornBelow=.3f;

	// Benches whose next job lacks goods. Ids: a,b and * wildcards, empty = any.
	int32 Waiting(const UObject* World,std::string_view Ids);
	// Benches that a store can supply, and those that none can.
	void Served(const UObject* World,int32& Out,int32& Without);
	int32 ShortOfPower(const UObject* World);
	int32 StuckProjects(const UObject* World);   // research that waits for a reference part

	int32 SpoiledFood(const UObject* World);
	// Different raw foods in the stores that nobody has tested yet.
	int32 Untested(const UObject* World,bool bMeat,bool bPlants);

	bool IsWounded(const AQRNPCColonist& Person);
	bool IsTired(const AQRNPCColonist& Person);  // very tired, or worn out
	int32 HungryMounts(UWorld* World);
}
