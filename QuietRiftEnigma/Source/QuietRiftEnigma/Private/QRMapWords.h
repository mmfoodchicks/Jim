#pragma once

// What the map says in words: report cards, talk, distances. No engine
// headers; Tools/Tests/map_rules.cpp reads every kind of sentence.

#include "QRMapRules.h"
#include <cstdio>
#include <string>
#include <vector>

namespace QRMap
{
	// "350 m", "2.3 km".
	inline std::string Far(double Metres)
	{
		const int M = SpokenMetres(Metres);
		char Out[24];
		if (M<1000) std::snprintf(Out,sizeof(Out),"%d m",M);
		else if (M%1000==0) std::snprintf(Out,sizeof(Out),"%d km",M/1000);
		else std::snprintf(Out,sizeof(Out),"%d.%d km",M/1000,(M%1000)/100);
		return Out;
	}

	// Square kilometres somebody would say.
	inline std::string Area(double SquareKm)
	{
		char Out[24];
		std::snprintf(Out,sizeof(Out),SquareKm<10.0 ? "%.2f km\xc2\xb2" : "%.0f km\xc2\xb2",SquareKm);
		return Out;
	}

	inline std::string UpperFirst(std::string S)
	{
		if (!S.empty() && S[0]>='a' && S[0]<='z') S[0] = char(S[0]-'a'+'A');
		return S;
	}

	// A place as people speak of it: names keep their capitals, kinds get an article.
	struct FSeen
	{
		EMark       Kind = EMark::Landmark;
		std::string Name;            // its own name, or empty
		double      Metres = 0.0;    // from camp
		double      Bearing = 0.0;
	};

	inline std::string Spoken(const FSeen& Place)
	{
		if (!Place.Name.empty()) return Place.Name;
		switch (Place.Kind)
		{
		case EMark::Wreck:    return "a wreck";
		case EMark::Camp:     return "somebody's camp";
		case EMark::Remnant:  return "something built, not by us";
		case EMark::Cave:     return "a cave";
		case EMark::Water:    return "water";
		case EMark::Cradle:   return "the cradle";
		case EMark::Home:     return "our camp";
		default:              return "a landmark";
		}
	}

	// The label on a sheet: its own name, or what its kind is called.
	inline std::string TitleOf(EMark Kind, const std::string& Name)
	{
		return Name.empty() ? std::string(MarkName(Kind)) : UpperFirst(Name);
	}

	inline std::string Where(const FSeen& Place)
	{
		return Far(Place.Metres)+" "+Compass(Place.Bearing);
	}

	struct FReport
	{
		bool   bScout = true;        // false: a player's own walk
		double Bearing = 0.0;        // which way
		double OutM = 0.0;           // how far, scouts only
		double NewKm2 = 0.0;
		std::string Country, Then;   // the two kinds of ground there was most of
		std::vector<FSeen> Seen;
		bool   bHurt = false;
		bool   bLate = false;
	};

	inline std::string Say(const FReport& R)
	{
		std::string Out;
		if (R.bScout) Out = "Went "+std::string(Compass(R.Bearing))+", "+Far(R.OutM)+" out.";
		else Out = R.NewKm2>=0.01 ? "Walked "+Area(R.NewKm2)+" of new ground, mostly "+Compass(R.Bearing)+" of camp." : "A short walk.";
		if (!R.Country.empty())
			Out += " "+UpperFirst(R.Country)+(R.Then.empty() ? "" : ", then "+R.Then)+".";
		if (R.Seen.empty())
			Out += R.bScout ? " Nothing worth a mark." : "";
		else
		{
			constexpr std::size_t Most = 5;
			Out += " Found: ";
			for (std::size_t I=0; I<R.Seen.size() && I<Most; ++I)
				Out += (I ? "; " : "")+Spoken(R.Seen[I])+", "+Where(R.Seen[I]);
			if (R.Seen.size()>Most)
			{
				const std::size_t Rest = R.Seen.size()-Most;
				Out += "; "+std::to_string(Rest)+(Rest==1 ? " more place" : " more places");
			}
			Out += ".";
		}
		if (R.bHurt) Out += " Came back hurt.";
		else if (R.bLate) Out += " Waited out the weather on the way.";
		return Out;
	}

	// A survivor's tip: roughly where, never exactly.
	inline std::string Tip(const FSeen& Place, bool bMarked)
	{
		std::string Out = "There's "+Spoken(Place)+" out "+Compass(Place.Bearing)+" of here, "+Far(Place.Metres)+" or so.";
		return Out+(bMarked ? " Put a ring on your map." : " You'd want a proper map for that.");
	}

	// "tonight", "tomorrow morning", "in 3 days": when somebody is back.
	inline std::string BackWhen(double NowHour, double BackHour)
	{
		const double Day = std::floor(NowHour/24.0), BackDay = std::floor(BackHour/24.0);
		const double Part = BackHour-BackDay*24.0;   // hours since that dawn
		const char* When = Part<6.0 ? "morning" : Part<12.0 ? "afternoon" : "night";
		if (BackHour<=NowHour+0.5) return "any minute";
		if (BackDay==Day) return Part<6.0 ? "this morning" : Part<12.0 ? "this afternoon" : "tonight";
		if (BackDay==Day+1.0) return std::string("tomorrow ")+When;
		return "in "+std::to_string(int(BackDay-Day))+" days";
	}
}
