#pragma once
#include <algorithm>
#include <cmath>
#include <string_view>

// The travois, the drag sled and the cart: what they hold, how much they slow the
// person on the rope, how they trail behind and how a load is stacked.
//
// The Master GDD names both and the ladder they belong to (carried by hand,
// sled, cart, rover) but gives no figures: every number here is ours. No
// engine types, so Tools/Tests/sled_rules.cpp tests it on its own.
namespace QRSled
{
	struct FKind
	{
		std::string_view Item;
		float CapacityKg;
		int Stacks;
		// Along the ground, cm, measured from the point that drags: back to the
		// last runner, forward to the first, forward to where the rope is tied.
		float RearCm, ForeCm, TowCm;
		// From the middle to one runner.
		float HalfWidthCm;
		// How high the front rides while it is pulled. The poles of a travois
		// are held at the hip; the sled's runners stay down.
		float CarryCm;
		// From the middle of the puller to the tow point when the line is taut.
		float RopeCm;
		// Walking pace empty and full. Wheels roll easier than runners drag.
		float Empty=.92f, Full=.5f;
		// A slope of 30 degrees takes this share of the pace.
		float Climb=0.f;
		// What feels for trees and walls. A cart needs a wider gap.
		float BallCm=24.f;
	};
	// Lengths follow the two models: SM_EQP_TRAVOIS 261 x 117 cm, SM_EQP_DRAG_SLED 161 x 67 cm.
	inline constexpr FKind Kinds[] = {
		{"EQP_TRAVOIS",   80.f, 32,  0.f, 228.f, 228.f, 46.f, 76.f,  60.f},
		{"EQP_DRAG_SLED", 130.f, 48, 43.f,  43.f, 112.f, 28.f,  0.f, 150.f},
		// Ours: the sled's bed a third larger, on two wheels, with shafts.
		{"EQP_HAND_CART", 260.f, 80,  0.f, 130.f, 150.f, 52.f, 40.f,  60.f, .95f, .62f, .5f, 44.f}};
	constexpr const FKind* Find(std::string_view Item)
	{
		for (const FKind& Entry : Kinds) if (Entry.Item==Item) return &Entry;
		return nullptr;
	}

	constexpr float ShareOf(float LoadKg, float CapacityKg)
	{
		return CapacityKg>0.f ? std::clamp(LoadKg/CapacityKg,0.f,1.f) : 0.f;
	}
	// Walking speed with the rope in hand: 92 % empty, half when full. The
	// puller's own pack counts as well, but the two together never stop them.
	constexpr float Drag(const FKind& Kind, float Share, float SlopeDeg=0.f)
	{
		const float Steep=std::clamp((SlopeDeg<0.f ? -SlopeDeg : SlopeDeg)/30.f,0.f,1.f);
		return (Kind.Empty-(Kind.Empty-Kind.Full)*std::clamp(Share,0.f,1.f))*(1.f-Kind.Climb*Steep);
	}
	constexpr float SlowestPace=.28f;
	constexpr float Pace(float PackPace, float Pull)
	{
		return std::max(std::min(PackPace,SlowestPace),PackPace*Pull);
	}
	// An animal in harness: what it pulls all day, by QRPen::Beasts (Courser,
	// Tetherback, Dray), and the pace it has left. Ours.
	constexpr float PullsKg(int Beast) { return Beast==2 ? 180.f : Beast==3 ? 280.f : Beast==4 ? 400.f : 0.f; }
	constexpr float TeamPace(const FKind& Kind, float LoadKg, float Strength, float SlopeDeg=0.f)
	{
		const float Share=Strength>0.f ? std::clamp(LoadKg/Strength,0.f,1.f) : 1.f;
		const float Steep=std::clamp((SlopeDeg<0.f ? -SlopeDeg : SlopeDeg)/30.f,0.f,1.f);
		return (1.f-.4f*Share)*(1.f-.5f*Kind.Climb*Steep);
	}

	// ── Trailing ─────────────────────────────────────────────────
	struct FPoint { double X=0., Y=0.; };
	// Where the runners drag, and which way the front points, radians.
	struct FTrail { FPoint At; double Yaw=0.; };
	inline FPoint Ahead(const FTrail& Trail, double Cm)
	{
		return {Trail.At.X+std::cos(Trail.Yaw)*Cm,Trail.At.Y+std::sin(Trail.Yaw)*Cm};
	}
	inline double Between(FPoint A, FPoint B) { return std::hypot(B.X-A.X,B.Y-A.Y); }
	constexpr double Pi=3.14159265358979323846;
	inline double Wrap(double Angle) { return std::remainder(Angle,2.*Pi); }
	// How far the line is stretched past its length. Not above 0 = slack.
	inline double Strain(const FTrail& Trail, FPoint Puller, const FKind& Kind)
	{
		return Between(Ahead(Trail,Kind.TowCm),Puller)-Kind.RopeCm;
	}

	// One frame behind the puller. The line only pulls: someone who comes
	// closer leaves it slack and the sled where it stands. Pulled ahead it
	// slides, pulled to a side it swings round, pulled backwards it turns on
	// the spot first, no faster than about half a turn a second. Held back by
	// a tree and freed, it catches up at a run, not in one jump.
	constexpr double TurnPerSecond=3.;
	constexpr double CatchUpPerSecond=700.;
	inline FTrail Follow(FTrail Trail, FPoint Puller, const FKind& Kind, double Seconds)
	{
		double TurnLeft=TurnPerSecond*std::clamp(Seconds,0.,.25);
		double SlideLeft=CatchUpPerSecond*std::max(Seconds,0.);
		for (int Step=0; Step<64; ++Step)
		{
			const double Slack=Strain(Trail,Puller,Kind);
			if (Slack<=.05) break;
			const FPoint Tow=Ahead(Trail,Kind.TowCm);
			const double Pull=std::min({Slack,8.,SlideLeft});
			const double Off=Wrap(std::atan2(Puller.Y-Tow.Y,Puller.X-Tow.X)-Trail.Yaw);
			const bool bAhead=std::fabs(Off)<Pi/2.;
			const double Swing=bAhead ? std::sin(Off) : Off<0. ? -1. : 1.;
			const double Turn=std::clamp(Pull*Swing/Kind.TowCm,-TurnLeft,TurnLeft);
			const double Slide=bAhead ? Pull*std::cos(Off) : 0.;
			if (std::fabs(Turn)<1e-7 && Slide<1e-3) break;
			TurnLeft-=std::fabs(Turn);
			SlideLeft-=Slide;
			Trail.At.X+=std::cos(Trail.Yaw)*Slide;
			Trail.At.Y+=std::sin(Trail.Yaw)*Slide;
			Trail.Yaw=Wrap(Trail.Yaw+Turn);
		}
		return Trail;
	}

	// Caught on a tree the sled holds back this far, then it is dragged
	// through: it must never stop the one who pulls it.
	constexpr double SnagCm=120.;
	// Further off than this the rope is not in anyone's hand any more (a
	// fall, a rescue, a teleport).
	constexpr double LostCm=700.;
	inline bool Lost(const FTrail& Trail, FPoint Puller, const FKind& Kind) { return Strain(Trail,Puller,Kind)>LostCm; }

	// Setting one down: turns away from straight ahead to try, degrees, until
	// one has the room.
	inline constexpr float Turns[]={0.f,35.f,-35.f,70.f,-70.f,110.f,-110.f,180.f};

	// ── The load you can see ─────────────────────────────────────
	constexpr int Pieces=6;
	constexpr int Shown(float Share)
	{
		return Share<=0.f ? 0 : std::min(Pieces,1+int(Share*float(Pieces)));
	}
	// Three on the bed, two on those, one on top. Side in thirds of the bed.
	struct FSpot { float Side; int Layer; };
	constexpr FSpot SpotOf(int Index)
	{
		constexpr FSpot Heap[Pieces]={{0.f,0},{-1.f,0},{1.f,0},{-.5f,1},{.5f,1},{0.f,2}};
		return Heap[std::clamp(Index,0,Pieces-1)];
	}
}
