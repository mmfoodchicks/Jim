#include "../../Source/QuietRiftEnigma/Private/QRFirstSteps.h"
#include "../../Source/QuietRiftEnigma/Private/QRFieldStudy.h"
#include <cassert>

int main()
{
    using namespace QRFirstSteps;
    const Cost pick{2,3,3,1}, axe{2,2,3,1};
    Supplies s{};
    assert(Next(s,pick)==Step::Sticks);
    s.Sticks=2;
    assert(Next(s,pick)==Step::Stones);
    s.Stones=3;
    assert(Next(s,pick)==Step::Sparkstone);
    s.Knapping=true;
    assert(Next(s,pick)==Step::Fiber);
    s.Fiber=3;
    s.Cordage=true;
    assert(Next(s,pick)==Step::Cordage);
    s.Fiber=0;
    s.Rope=1;
    assert(Next(s,pick)==Step::Pick);
    s={};
    s.PickMade=true;
    assert(Next(s,axe)==Step::Sticks);
    s={2,2,0,1,true,true,true,false,false};
    assert(Next(s,axe)==Step::Axe);
    s.HasAxe=true;
    assert(Next(s,axe)==Step::Wood);
    s={};
    s.HasAxe=s.WoodCollected=true;
    assert(Next(s,pick)==Step::Sticks);
    s.PickMade=true;
    s.HasAxe=false;
    assert(Next(s,axe)==Step::Done);
    using namespace QRFieldStudy;
    assert(Progress(-1)==0 && Progress(.6)==.5 && Progress(1.3)==1);
    double a=0,b=Range;
    assert(ClipAxis(0,1,100,200,a,b) && a==100 && b==200);
    assert(ClipAxis(1,0,0,1,a,b) && !ClipAxis(-1,0,0,1,a,b));
    a=0; b=99;
    assert(!ClipAxis(0,1,100,200,a,b)); // occluded
    a=0; b=Range;
    assert(ClipAxis(300,-1,100,200,a,b) && a==100 && b==200);
    a=0; b=Range;
    assert(!ClipAxis(0,1,Range+1,Range+100,a,b));
}
