#pragma once

#include "QRFieldArt.h"

// The little figure beside the noise meter: how the player is moving. White
// masks like the other vitals' signs (QRFieldArt::Vital), tinted by the HUD.
// Tested by Tools/Tests/noise_rules.cpp.
namespace QRStanceArt
{
	enum class Pose { Standing, Crouched, Prone, Riding, Hauling, Count };

	inline QRFieldArt::Canvas Figure(Pose Which)
	{
		using namespace QRFieldArt;
		Canvas A(48,48);
		constexpr Color White=0xffffffff;
		switch (Which)
		{
		case Pose::Standing:
			A.Oval(24,8,5,5,White);
			A.Line(24,17,24,28,4,White);
			A.Line(20,17,15,28,2,White);
			A.Line(28,17,33,28,2,White);
			A.Line(22,29,19,44,2,White);
			A.Line(26,29,29,44,2,White);
			break;
		case Pose::Crouched:
			A.Oval(31,17,5,5,White);
			A.Line(27,24,18,32,4,White);
			A.Line(28,25,36,32,2,White);
			A.Line(18,34,30,36,3,White);
			A.Line(30,36,27,44,2,White);
			A.Line(17,34,13,44,2,White);
			break;
		case Pose::Prone:
			A.Oval(39,27,5,5,White);
			A.Line(33,31,17,35,4,White);
			A.Line(33,33,38,40,2,White);
			A.Line(16,35,4,38,3,White);
			A.Line(3,43,44,43,1,White);
			break;
		case Pose::Riding:
			A.Oval(22,6,4,4,White);
			A.Line(22,13,22,20,3,White);
			A.Line(23,14,31,18,1,White);
			A.Oval(22,29,13,6,White);
			A.Line(33,27,39,16,3,White);
			A.Line(39,15,44,18,2,White);
			A.Line(12,32,10,44,2,White);
			A.Line(17,34,17,44,1,White);
			A.Line(28,34,28,44,1,White);
			A.Line(33,32,35,44,2,White);
			break;
		case Pose::Hauling:
			A.Oval(34,9,5,5,White);
			A.Line(31,17,27,27,4,White);
			A.Line(27,29,31,43,2,White);
			A.Line(26,29,20,43,2,White);
			A.Line(29,19,4,41,1,White);
			A.Line(3,43,17,43,1,White);
			A.Box(3,34,11,40,White);
			break;
		default: break;
		}
		return A;
	}
}
