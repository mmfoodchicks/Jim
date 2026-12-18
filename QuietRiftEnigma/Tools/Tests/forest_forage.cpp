#include "../../Source/QuietRiftEnigma/Private/QRForestForage.h"
#include "../../Source/QuietRiftEnigma/Private/QRWoodland.h"
#include <cassert>
#include <cstdio>
#include <set>

int main()
{
    using namespace QRForestForage;
    assert(Classify("SM_Jungle_FernBush1",110)==Kind::Fiber);
    assert(Classify("SM_Jungle_BroadLeaf1",90)==Kind::Fiber);
    assert(Classify("SM_Jungle_PolypeGrass1",42)==Kind::Fiber);
    assert(Classify("SM_FLR_FERRIC_BLOOM",76)==Kind::Bloom);
    assert(Classify("SM_Shroom_Plate1",27)==Kind::Fungi);
    assert(Classify("SM_TreeOld02Branches",47)==Kind::Branch);
    assert(Classify("SM_Debris_Dry_Rocks1",22)==Kind::Gravel);
    assert(Classify("SM_Rock_Boulder_1",32)==Kind::Gravel);
    assert(Classify("SM_NAT_BOULDER_BASALT",135)==Kind::Boulder);
    assert(Classify("SM_Jungle_Waterlily1",43)==Kind::Ignore);
    assert(Classify("SM_MWAM_GrassA",33)==Kind::Ignore);
    assert(Classify("SM_Jungle_Pine1",1535)==Kind::Ignore);
    // Codex clearing swaps keep the gather role of the mesh they replace.
    assert(Classify("SM_QR_OpalFern",95)==Kind::Fiber);
    assert(Classify("SM_QR_TideFern",80)==Kind::Fiber);
    assert(Classify("SM_QR_CanalRosette",60)==Kind::Fiber);
    assert(Classify("SM_QR_GlassbarkWhip",240)==Kind::Fiber);
    assert(Classify("SM_QR_AmberShelf",30)==Kind::Fungi);
    assert(Classify("SM_QR_NurseLog",60)==Kind::Branch);
    assert(Classify("SM_QR_Deadfall",40)==Kind::Branch);
    assert(Classify("SM_QR_ShoreGravel",15)==Kind::Gravel);
    assert(Classify("SM_QR_ShelfBoulder",100)==Kind::Boulder);
    assert(Classify("SM_QR_PebblePair",23)==Kind::Gravel);
    // Decor only: trees, snags, deadwood, moss, grass, litter.
    assert(Classify("SM_QR_GlassbarkMature",800)==Kind::Ignore);
    assert(Classify("SM_QR_GlassbarkYoung",600)==Kind::Ignore);
    assert(Classify("SM_QR_GlassbarkSnag",200)==Kind::Ignore);
    assert(Classify("SM_QR_GlassbarkFall",60)==Kind::Ignore);
    assert(Classify("SM_NAT_DEADFALL_GLASSBARK",60)==Kind::Ignore);
    assert(Classify("SM_QR_MossCushionDark",14)==Kind::Ignore);
    assert(Classify("SM_QR_WindTuft",40)==Kind::Ignore);
    assert(Classify("SM_QR_LeafDrift",8)==Kind::Ignore);
    assert(Classify("SM_QR_AmberCups",15)==Kind::Ignore);
    assert(Slot(2,-5,Kind::Fiber)!=Slot(2,-5,Kind::Gravel));
    assert(Slot(2,-5,Kind::Fiber)!=Slot(-2,5,Kind::Fiber));

    int blocks=0;
    for (unsigned seed=0; seed<128; ++seed)
    {
        std::set<int> slots;
        for (int y=-10; y<=10; ++y)
        for (int x=-10; x<=10; ++x)
        {
            int count=0;
            for (int j=3*y; j<3*y+3; ++j)
            for (int i=3*x; i<3*x+3; ++i)
            {
                if (!QRWoodland::LooseStone(seed,i,j)) continue;
                ++count;
                const int key=Slot(i*400,j*400,Kind::Gravel);
                assert(key<0 && slots.insert(key).second);
            }
            assert(count==1);
            ++blocks;
        }
    }
    std::printf("%d signed 12 m stone cells across 128 seeds before terrain exclusions\n",blocks);
}
