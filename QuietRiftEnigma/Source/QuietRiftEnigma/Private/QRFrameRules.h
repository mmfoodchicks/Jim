#pragma once
#include <cmath>

// Centres are at the bottom of the piece. All distances in cm, yaw in degrees.
namespace QRFrame
{
	enum class Kind { Other, Base, Floor, Wall, Window, Opening, Half, Door, Flat, Pitch, Office, School, Bunk, Lamp, Gate, Stairs, Ladder };
	constexpr bool Furniture(Kind K) { return K>=Kind::Office && K<=Kind::Lamp; }
	constexpr bool Deck(Kind K) { return K==Kind::Base || K==Kind::Floor; }
	// The landing of a flight of stairs is as high as the floor above: walls stand
	// on its edges and a roof spans it, like any other tile of that floor.
	constexpr bool Carries(Kind K) { return Deck(K) || K==Kind::Stairs; }
	constexpr bool Bearing(Kind K) { return K==Kind::Wall || K==Kind::Window || K==Kind::Opening; }
	// A gate fills a whole wall slot, but no roof may rest on it.
	constexpr bool Edge(Kind K) { return Bearing(K) || K==Kind::Half || K==Kind::Gate; }
	constexpr bool Swings(Kind K) { return K==Kind::Door || K==Kind::Gate; }
	constexpr bool Lid(Kind K) { return K==Kind::Floor || K==Kind::Flat || K==Kind::Pitch; }
	struct Size { double X,Y,Z; };
	constexpr Size Dimensions(Kind K)
	{
		switch (K)
		{
		case Kind::Office: return {90,155,85};
		case Kind::School: return {110,195,95};
		case Kind::Bunk: return {100,205,70};
		case Kind::Lamp: return {36,36,95};
		case Kind::Base: return {400,400,40};
		case Kind::Floor: return {400,400,20};
		case Kind::Door: return {6,118,218};
		case Kind::Flat: return {400,400,13};
		case Kind::Pitch: return {400,400,120};
		case Kind::Half: return {20,400,150};
		case Kind::Stairs: return {370,200,320};
		case Kind::Ladder: return {12,56,440};
		default: return {20,400,300};
		}
	}
	// Where the middle of the model stands, seen from the piece's own place.
	constexpr Size Shift(Kind K)
	{
		return K==Kind::Stairs ? Size{15,-100,0} : K==Kind::Ladder ? Size{0,0,-40} : Size{0,0,0};
	}
	// A ladder leans beside the wall, not in it.
	inline constexpr double LadderOutCm=22.;
	struct Pose { Kind K; double X,Y,Z,Yaw; };
	inline Pose Side(Pose DeckPose, int SideIndex, Kind K)
	{
		const double Yaw=DeckPose.Yaw+90*SideIndex;
		const double Radians=Yaw*0.017453292519943295;
		const double Offset=K==Kind::Base ? 400. : 200.;
		return {K,DeckPose.X+Offset*std::cos(Radians),DeckPose.Y+Offset*std::sin(Radians),
			DeckPose.Z+(K==Kind::Base ? 0. : Dimensions(DeckPose.K).Z),Yaw};
	}
	inline bool Coincident(Pose A, Pose B)
	{
		return std::abs(A.X-B.X)<1 && std::abs(A.Y-B.Y)<1 && std::abs(A.Z-B.Z)<1;
	}
	inline bool Supports(Pose Slot, Pose Candidate)
	{
		return Bearing(Candidate.K) && Coincident(Slot,Candidate) &&
			std::abs(std::remainder(Slot.Yaw-Candidate.Yaw,180.))<.1;
	}
	constexpr bool Spans(int Mask) { return (Mask&5)==5 || (Mask&10)==10; }
	// Sink posts 14 cm on level ground. Leave a walkable step even at the low corner.
	inline bool Footing(double Bottom, double Ground, double NormalZ)
	{
		return NormalZ>=.92 && Ground>=Bottom-1 && Ground<=Bottom+29;
	}
}
