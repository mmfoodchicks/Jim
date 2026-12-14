#include "../../Source/QuietRiftEnigma/Private/QRFieldArt.h"
#include <cassert>
#include <set>
using namespace QRFieldArt;
int main()
{
	std::set<std::vector<Color>> Suits;
	for(unsigned Mask=0;Mask<256;Mask+=2)
		assert(Suits.insert(Suit(Mask).Pixels).second);
	for(int I=0; I<int(Glyph::Count); ++I)
	{
		auto C=Icon(Glyph(I));
		const auto Filled=std::count_if(C.Pixels.begin(),C.Pixels.end(),[](Color P){return P!=0;});
		assert(Filled>250 && Filled<3200);
	}
}
