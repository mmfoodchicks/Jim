#include "QRFootRules.h"
#include <cstdio>

using namespace QRFootRules;
using S = ESurface;

static constexpr bool Near(float A, float B, float Eps = 1e-3f) { return (A > B ? A - B : B - A) < Eps; }

int main()
{
	// Names the game really uses.
	static_assert(FromName("MI_QR_Ground_Basalt") == S::Gravel);
	static_assert(FromName("MI_QR_Ground_WetSilt") == S::Slush);
	static_assert(FromName("MI_QR_Ground_MossMat") == S::Leaves);
	static_assert(FromName("MI_QR_Scan_GroundForest_x1p0") == S::Leaves);
	static_assert(FromName("MI_Soil_Jungle") == S::Dirt && FromName("SM_Rock_Boulder_1") == S::Gravel);
	static_assert(FromName("SM_floor_400x400_01") == S::Metal && FromName("SM_Ground_Glass") == S::Glass);
	// The all-biome ground says nothing: the biome decides.
	static_assert(FromName("M_QR_Wildlands_Detail") == S::None && FromName("") == S::None);
	// Local timber is wood, whatever its name starts with.
	static_assert(FromName("MAT_GLASSBARK_PLANK") == S::Wood && FromName("SM_QR_GlassbarkTrunk") == S::Wood);
	static_assert(FromName("SM_SandstoneShelf") == S::Gravel && FromName("SM_SandDrift") == S::Sand);
	// Words, not letters inside other words.
	static_assert(FromName("SM_QR_LatticeLow") == S::None && FromName("SM_FLR_LATTICE_BULB") == S::None);
	static_assert(FromName("SM_Device01") == S::None && FromName("SM_IceSheet") == S::Snow && FromName("ice_cave") == S::Snow);
	static_assert(FromName("BP_Template") == S::None && FromName("SM_ArmourPlate") == S::Metal);

	static_assert(FromBiome("GlassDunes") == S::Sand && FromBiome("ShallowFens") == S::Slush);
	static_assert(FromBiome("BasaltShelf") == S::Gravel && FromBiome("MossFields") == S::Leaves);
	static_assert(FromBiome("RemnantSite") == S::Concrete && FromBiome("IceCaves") == S::Snow);
	static_assert(FromBiome("") == S::Dirt && FromBiome("SomewhereNew") == S::Dirt);

	// Cadence: 0.45 s walking at 350, 0.30 s running at 600, slow and steady
	// in a crouch, never faster than a run.
	constexpr float WalkStride = 350.0f * 0.45f, RunStride = 600.0f * 0.30f;
	static_assert(Near(StepSeconds(350.0f, 350.0f, 600.0f, WalkStride, RunStride), 0.45f));
	static_assert(Near(StepSeconds(600.0f, 350.0f, 600.0f, WalkStride, RunStride), 0.30f));
	static_assert(StepSeconds(150.0f, 350.0f, 600.0f, WalkStride, RunStride) > 0.6f);
	static_assert(StepSeconds(0.0f, 350.0f, 600.0f, WalkStride, RunStride) == 1.0f);
	float Last = 10.0f;
	for (float V = 60.0f; V <= 700.0f; V += 10.0f)
	{
		const float T = StepSeconds(V, 350.0f, 600.0f, WalkStride, RunStride);
		if (T > Last + 1e-4f || T < 0.2f || T > 1.5f) { std::printf("cadence at %.0f: %.3f\n", V, T); return 1; }
		Last = T;
	}

	static_assert(Heard(0.0f) == 1.0f && Heard(2500.0f) == 0.0f && Heard(9000.0f) == 0.0f);
	static_assert(Near(Heard(1250.0f), 0.25f));

	std::puts("foot_rules ok");
	return 0;
}
