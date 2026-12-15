#include "../../Source/QuietRiftEnigma/Private/QRCarrion.h"
#include <cassert>
#include <iostream>

int main()
{
    using namespace QRCarrion;
    static_assert(AgeAt(60,400)==60 && AgeAt(120,800)==60);
    static_assert(AgeAt(-1,400)==0 && AgeAt(800,400)==Gone);
    static_assert(AgeAt(0,0)==0 && AgeAt(2,0)==Gone);
    static_assert(Yield(8,59)==8 && Yield(8,60)==6 && Yield(8,120)==4);
    static_assert(Yield(8,180)==2 && Yield(8,240)==0);
    static_assert(Yield(1,239)==1 && Yield(1,240)==0);
    static_assert(Remaining(8,3,59,60)==1); // five already taken
    static_assert(Remaining(8,1,59,60)==0);
    static_assert(Remaining(8,4,0,200)==0); // time skip with a partial stack
    static_assert(Remaining(8,1,60,60)==1);
    static_assert(Remaining(8,0,0,0)==0);
    static_assert(ScentRange(true,4,34)==0 && ScentRange(false,2,10)>0);
    static_assert(ScentRange(true,3,35)>ScentRange(true,2,35));
    static_assert(ScentRange(false,4,Rot)==0 && ScentRange(true,4,Rot)==0);

    int checked=0;
    for (int n=1; n<=32; ++n)
    {
        int left=n;
        for (int age=1; age<=Gone; ++age)
        {
            left=Remaining(n,left,age-1,age);
            assert(left==Yield(n,age));
            for (int current=0; current<=left; ++current)
            {
                for (int jump=age; jump<=Gone; jump+=29)
                {
                    const int middle=(age+jump)/2;
                    const int end=Remaining(n,current,age,jump);
                    assert(end>=0 && end<=current && end<=Yield(n,jump));
                    assert(end==Remaining(n,Remaining(n,current,age,middle),middle,jump));
                    if (jump>=Rot) assert(end==0);
                    ++checked;
                }
            }
        }
    }
    std::cout << checked << " decay, partial pickup and time skip combinations passed\n";
}
