#pragma once
#include "QRDepotRules.h"
#include <algorithm>
#include <cstdint>
#include <string_view>

// What the player wants kept in stock (CODE_BACKLOG 5, report 21). One wish per
// good; without one the crew keeps what it always kept. No engine types, so
// Tools/Tests/stock_rules.cpp can check it.
namespace QRStock
{
	enum class Good : std::uint8_t { Timber, Fiber, Stone, Scrap, Ore, Meat, Hides, Meals, Count };
	inline constexpr int GoodCount=int(Good::Count);

	struct FAbout
	{
		std::string_view Id;
		const char* Name;       // on the depot's list
		const char* Crew;       // who works towards it
		QRDepot::Kind Store;    // General: counted by itself, not by a store
	};
	inline constexpr FAbout Goods[GoodCount]={
		{"Timber","Timber",          "Woodcutters",QRDepot::Kind::Timber},
		{"Fiber", "Sticks and fiber","Woodcutters",QRDepot::Kind::Fiber},
		{"Stone", "Stone",           "Miners",     QRDepot::Kind::Stone},
		{"Scrap", "Scrap metal",     "Miners",     QRDepot::Kind::Scrap},
		{"Ore",   "Ore and crystals","Miners",     QRDepot::Kind::Ore},
		{"Meat",  "Raw meat",        "Hunters",    QRDepot::Kind::General},
		{"Hides", "Hides",           "Hunters",    QRDepot::Kind::General},
		{"Meals", "Meals (rations)", "Cooks",      QRDepot::Kind::General}};

	constexpr int Find(std::string_view Id)
	{
		for (int I=0; I<GoodCount; ++I) if (Goods[I].Id==Id) return I;
		return -1;
	}
	// The good a store of this kind is filled with; -1 = nobody gathers for it.
	constexpr int OfStore(QRDepot::Kind Store)
	{
		if (Store==QRDepot::Kind::General) return -1;
		for (int I=0; I<GoodCount; ++I) if (Goods[I].Store==Store) return I;
		return -1;
	}

	// The amounts on offer (ours). NoWish = the crew sees to it as before,
	// 0 = nobody brings any more of it.
	inline constexpr int NoWish=-1;
	inline constexpr int Amounts[]={0,10,25,50,100,200};
	constexpr bool Offered(int Wish)
	{
		if (Wish==NoWish) return true;
		for (const int Each : Amounts) if (Each==Wish) return true;
		return false;
	}
	constexpr int Want(int Wish,int Usual) { return Wish<0 ? Usual : Wish; }

	// "Timber 50" as the panel sends it. False when it is not on offer.
	constexpr bool Parse(std::string_view Text,int& OutGood,int& OutWish)
	{
		const std::size_t Gap=Text.find(' ');
		if (Gap==std::string_view::npos) return false;
		OutGood=Find(Text.substr(0,Gap));
		std::string_view Number=Text.substr(Gap+1);
		const bool bMinus=!Number.empty() && Number.front()=='-';
		if (bMinus) Number.remove_prefix(1);
		if (OutGood<0 || Number.empty() || Number.size()>4) return false;
		OutWish=0;
		for (const char C : Number)
		{
			if (C<'0' || C>'9') return false;
			OutWish=OutWish*10+(C-'0');
		}
		if (bMinus) OutWish=-OutWish;
		return Offered(OutWish);
	}

	// What one stand of trees or one vein is worth going to. Without a wish a
	// thing is brought until there are so many of itself; with one, until the
	// whole kind has reached the wish.
	struct FCall { int Wanted, Have; };
	constexpr FCall Call(int Wish,int Usual,int OfItself,int OfItsKind)
	{
		return Wish<0 ? FCall{Usual,OfItself} : FCall{Wish,OfItsKind};
	}
}
