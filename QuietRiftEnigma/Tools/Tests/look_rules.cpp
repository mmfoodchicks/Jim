// clang++ -std=c++20 -Wall -Wextra -ISource/QuietRiftEnigma/Public Tools/Tests/look_rules.cpp -o /tmp/look && /tmp/look
// What can be chosen in the character creator (QRLookRules.h).
#include "QRLookRules.h"
#include <cstring>
#include <iostream>
#include <set>

static int Failed = 0;
#define CHECK(X) do { if (!(X)) { std::cerr << "FAIL " << __LINE__ << ": " #X "\n"; ++Failed; } } while (0)

using namespace QRLook;

template<int N> static void List(const Shade (&S)[N], bool bDisplay)
{
	std::set<std::string> Seen;
	for (int I = 0; I < N; ++I)
	{
		CHECK(Seen.insert(S[I].Name).second);
		CHECK(Nearest(S, S[I].Colour) == I);
		for (float V : { S[I].Colour.R, S[I].Colour.G, S[I].Colour.B }) CHECK(V > 0.f && V < (bDisplay ? 1.f : .6f));
	}
}

int main()
{
	List(Shirts, false); List(Trousers, false); List(Gear, false);
	List(Skins, true); List(Hairs, true); List(Eyes, true);
	// The limits of UQRCharacterCustomizationLibrary: a colour outside them would be changed by the clamp.
	for (const Shade& S : Skins)
		CHECK(S.Colour.R >= .30f && S.Colour.R <= .95f && S.Colour.G >= .20f && S.Colour.G <= .85f && S.Colour.B >= .15f && S.Colour.B <= .80f);
	for (const Shade& S : Hairs)
		CHECK(S.Colour.R >= .04f && S.Colour.R <= .95f && S.Colour.G >= .04f && S.Colour.G <= .85f && S.Colour.B >= .04f && S.Colour.B <= .75f);
	for (const Shade& S : Eyes)
		CHECK(S.Colour.R >= .10f && S.Colour.R <= .65f && S.Colour.G >= .15f && S.Colour.G <= .70f && S.Colour.B >= .10f && S.Colour.B <= .85f);
	// The struct's own default colours are the first look: nobody changes by opening the screen.
	CHECK(Nearest(Skins, { .78f, .62f, .50f }) == ScannedSkin);
	CHECK(Nearest(Hairs, { .20f, .10f, .05f }) == Choice().HairColour);
	CHECK(Nearest(Eyes, { .30f, .40f, .50f }) == Choice().Eyes);

	const Choice First;
	CHECK(Sane(First) == First);

	// Nothing in the project: no row at all, and nothing breaks.
	const Kit None;
	for (int I = 0; I < Rows; ++I) CHECK(!Shown(Row(I), None));
	Choice Same = First;
	Roll(Same, None, 77);
	CHECK(Same == First);
	Step(Same, Row::Shirt, 1, None);
	CHECK(Same == First);

	// The project today: one head, no hair, dyed cloth.
	Kit Now;
	Now.Bodies = 2; Now.Dressed = true; Now.Heads = 1; Now.Skin = Now.Eyes = true;
	Now.ShirtDye = Now.TrousersDye = Now.GearDye = true; Now.Pieces = EveryPiece;
	CHECK(!Shown(Row::Head, Now) && !Shown(Row::Hair, Now) && !Shown(Row::HairColour, Now) && !Shown(Row::Beard, Now));
	CHECK(Shown(Row::Body, Now) && Shown(Row::Height, Now) && Shown(Row::Skin, Now) && Shown(Row::Cap, Now) && Shown(Row::Gear, Now));
	Kit Patchy = Now;
	Patchy.Pieces = Patch;   // the patch is not dyed, so the colour row would do nothing
	CHECK(!Shown(Row::Gear, Patchy));

	// Later: more heads and hair turn up as files.
	Kit Full = Now;
	Full.Heads = 3; Full.Hairs = 4; Full.Beards = 2;

	for (const Kit& K : { Now, Full })
		for (int I = 0; I < Rows; ++I)
		{
			const Row R = Row(I);
			CHECK(std::strlen(Caption(R)) > 2);
			if (!Shown(R, K)) continue;
			// Right through the list and home again, both ways, and only this row moves.
			Choice C = First;
			std::set<std::string> Seen;
			for (int N = 0; N < Options(R, K); ++N)
			{
				CHECK(Seen.insert(Answer(C, R, K)).second);
				CHECK(Sane(C) == C);
				Step(C, R, 1, K);
			}
			CHECK(C == First);
			Step(C, R, -1, K);
			CHECK(Get(C, R) != Get(First, R));
			for (int O = 0; O < Rows; ++O) if (O != I) CHECK(Get(C, Row(O)) == Get(First, Row(O)));
			Step(C, R, 1, K);
			CHECK(C == First);
		}

	// Random: always inside the lists, and it gets everywhere.
	std::set<int> Heads, Skin, Shirt, Height, Worn;
	int Repeats = 0;
	Choice Before = First;
	for (std::uint32_t Seed = 1; Seed <= 4000; ++Seed)
	{
		Choice C = First;
		Roll(C, Full, Seed);
		CHECK(Sane(C) == C);
		for (int I = 0; I < Rows; ++I) CHECK(Get(C, Row(I)) >= 0 && Get(C, Row(I)) < Options(Row(I), Full));
		Repeats += C == Before;
		Before = C;
		Heads.insert(C.Head); Skin.insert(C.Skin); Shirt.insert(C.Shirt); Height.insert(C.HeightCm); Worn.insert(C.Pieces);
	}
	CHECK(Repeats == 0);
	CHECK(Heads.size() == 3 && Skin.size() == 8 && Shirt.size() == 9 && Height.size() == 8 && Worn.size() == 16);

	// A line in the settings file comes back as it was, and rubbish does no harm.
	for (std::uint32_t Seed = 1; Seed <= 200; ++Seed)
	{
		Choice C = First, Back;
		Roll(C, Full, Seed);
		CHECK(Read(Write(C).c_str(), Back) && Back == C);
	}
	Choice Kept = First;
	for (const char* Bad : { "", "1", "hello", "2 0 175 0 0 0 0 0 0 0 0 0 0", "1 0 175 0 0 0" }) CHECK(!Read(Bad, Kept));
	CHECK(!Read(nullptr, Kept) && Kept == First);
	CHECK(Read("1 9 999 99 99 99 99 99 99 99 99 99 -1", Kept));
	CHECK(Sane(Kept) == Kept && Kept.Body == 1 && Kept.HeightCm == MaxHeightCm && Kept.Pieces == EveryPiece);
	CHECK(Read("1 -9 1 -9 -9 -9 -9 -9 -9 -9 -9 -9 0", Kept) && Kept.HeightCm == MinHeightCm && Kept.Skin == 0);
	Choice Between;
	Between.HeightCm = 173;
	CHECK(Sane(Between).HeightCm == 175);

	// A person fits the capsule (176 cm) and the door: never more than a hand above it.
	for (int Body = 0; Body < 2; ++Body)
	{
		CHECK(MinHeightCm / BodyCm[Body] > .85f && MaxHeightCm / BodyCm[Body] < 1.16f);
	}
	for (const char* N : Names) CHECK(std::strlen(N) <= size_t(LongestName));

	if (Failed) { std::cerr << Failed << " failed\n"; return 1; }
	std::cout << "look rules ok\n";
	return 0;
}
