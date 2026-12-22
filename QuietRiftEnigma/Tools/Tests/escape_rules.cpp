// g++ -std=c++20 -Wall -Wextra -Werror -I ../../Source/QuietRiftEnigma/Public escape_rules.cpp -o /tmp/escape_rules && /tmp/escape_rules ../../Content/QuietRift/Data/DT_TechNodes.csv ../../Content/QuietRift/Data/DT_ItemStats.csv ../../Content/QuietRift/Data/DT_ReferenceComponents.csv
#include "QREscapeRules.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace QREscape;

static std::vector<std::string> Cells(const std::string& Line)
{
	std::vector<std::string> Out(1);
	bool bQuoted = false;
	for (char C : Line)
	{
		if (C == '"') bQuoted = !bQuoted;
		else if (C == ',' && !bQuoted) Out.emplace_back();
		else if (C != '\r') Out.back() += C;
	}
	return Out;
}

static std::vector<std::string> Row(const char* File, std::string_view Id)
{
	std::ifstream In(File);
	assert(In && "table not found");
	for (std::string Line; std::getline(In, Line);)
	{
		std::vector<std::string> Row = Cells(Line);
		if (Row[0] == Id) return Row;
	}
	return {};
}

int main(int Argc, char** Argv)
{
	// Fitting one part after another, in any order.
	State S;
	assert(!Finished(S) && InFrame(S) == 0 && Missing(S) == AllParts);
	assert(Next(S, 0) == -1);
	assert(Next(S, 0b110) == 1);
	assert(!Worked(S, 1000.f, 0));              // nothing hangs in the frame
	S.Now = 2;
	assert(InFrame(S) == 1 && Missing(S) == 0b101u && Next(S, 0b111) == -1);
	assert(!Worked(S, FitSeconds * .5f, 0) && std::fabs(S.Work - .5f) < 1e-4f);
	assert(SecondsLeft(S, 0) == 50 && SecondsLeft(S, 2) == 25);
	assert(!Worked(S, 0.f, 0) && !Worked(S, -5.f, 0));
	assert(Worked(S, FitSeconds * .5f + .1f, 0));
	assert(S.Fitted == 0b010u && S.Now == 0 && S.Work == 0.f && InFrame(S) == 1);
	assert(Next(S, 0b010) == -1);               // a second one of the same is no use
	assert(Next(S, 0b111) == 0);
	S.Now = 1;
	assert(Worked(S, FitSeconds, 0) && !Finished(S));
	S.Now = 3;
	assert(Worked(S, FitSeconds, 0) && Finished(S) && Missing(S) == 0 && Next(S, AllParts) == -1);

	// Helpers: two at most, and never slower than alone.
	assert(Pace(0) == 1.f && Pace(-3) == 1.f && Pace(2) == 2.f && Pace(9) == 2.f);

	// Whatever a save holds comes out usable.
	for (unsigned Bits = 0; Bits < 16; ++Bits)
		for (int Now = -2; Now < 7; ++Now)
			for (float Work : {-1.f, 0.f, .4f, 7.f, std::nanf("")})
			{
				State In;
				In.Fitted = Bits; In.Now = Now; In.Work = Work;
				const State Out = Clean(In);
				assert((Out.Fitted & ~AllParts) == 0);
				assert(Out.Now >= 0 && Out.Now <= PartCount && !Has(Out.Fitted, Out.Now - 1));
				assert(Out.Work >= 0.f && Out.Work <= 1.f && (Out.Now > 0 || Out.Work == 0.f));
				assert(InFrame(Out) <= PartCount && (!Finished(Out) || Out.Now == 0));
				const State Twice = Clean(Out);
				assert(Twice.Fitted == Out.Fitted && Twice.Now == Out.Now && Twice.Work == Out.Work);
			}

	// Raids: any one reason, and none once it is finished and quiet.
	assert(!DrawsRaids(false, false, false));
	assert(DrawsRaids(true, false, false) && DrawsRaids(false, true, false) && DrawsRaids(false, false, true));

	for (int I = 0; I < PartCount; ++I) assert(Find(Parts[I].Item) == I);
	assert(Find("REF_TOOLMAKING_JIG") == -1);
	assert(std::string_view(Left(2)) != Left(1) && std::string_view(Left(1)) != Left(0));

	if (Argc < 4) { std::puts("ok   (tables not checked)"); return 0; }

	// The research asks for exactly these three.
	std::string Wanted;
	for (const FPart& Part : Parts) Wanted += (Wanted.empty() ? "" : "+") + std::string(Part.Item);
	const std::vector<std::string> Node = Row(Argv[1], "TN_FLIGHT_T3");
	assert(Node.size() > 7 && "TN_FLIGHT_T3 has no row");
	assert(Node[6] == Wanted);

	// Each part can be lifted by somebody who carries nothing else (38 kg,
	// 60 L), all three go on one travois (80 kg), and no two in one pack.
	float Together = 0.f, Lightest = 1e9f, Second = 1e9f;
	for (const FPart& Part : Parts)
	{
		const std::vector<std::string> Stats = Row(Argv[2], Part.Item);
		assert(Stats.size() > 5 && "a part has no stats row");
		const float Kg = std::stof(Stats[1]), Litres = std::stof(Stats[2]);
		assert(Kg >= 12.f && Kg <= 36.f && Litres <= 58.f && Stats[3] == "1");
		Together += Kg;
		if (Kg < Lightest) { Second = Lightest; Lightest = Kg; }
		else Second = std::min(Second, Kg);
		const std::vector<std::string> Name = Row(Argv[3], Part.Item);
		assert(Name.size() > 1 && Name[1] == Part.Name);
	}
	assert(Together <= 80.f && Lightest + Second > 38.f);
	std::puts("ok");
	return 0;
}
