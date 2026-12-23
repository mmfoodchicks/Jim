#pragma once
#include "QRWayRules.h"
#include <algorithm>
#include <cmath>
#include <vector>

// Somebody who walks into something looks for a way round it: 24 m to every
// side, metre by metre, and if there is none 96 m to every side, two metres at a
// time, which is enough for a whole camp behind a palisade. What can be walked
// is asked from outside, so the same code runs against the real world
// (QRWayfinder.cpp) and against a drawing of walls (Tools/Tests/detour_rules.cpp).
namespace QRDetour
{
	struct FScale
	{
		int    Across;       // squares, the middle one is theirs
		double SquareCm;
		double StageCm;      // goals beyond: this far at a time
		double HalfCm() const { return Across / 2 * SquareCm; }
	};
	constexpr FScale Close{49, 100.0, 2000.0}, Wide{97, 200.0, 8000.0};

	constexpr double OffCm      = 35.0;     // how far from the middle of a square still counts
	constexpr double StoreyCm   = 60.0;     // reached at another height: another floor
	constexpr double PassedCm   = 45.0;     // a point of the way is behind them
	constexpr double BodyCm     = 45.0;     // nobody walks nearer to the middle of a wall
	constexpr double SillCm     = 80.0;     // in front of a doorway, and behind it

	struct FPoint { double X = 0.0, Y = 0.0, Z = 0.0; };
	inline double Gap(const FPoint& A, const FPoint& B) { return std::hypot(A.X - B.X, A.Y - B.Y); }

	// How near two stretches come to each other, seen from above.
	inline double Apart(const FPoint& A, const FPoint& B, const FPoint& C, const FPoint& D)
	{
		const auto Turn = [](const FPoint& P, const FPoint& Q, const FPoint& R) { return (Q.X - P.X) * (R.Y - P.Y) - (Q.Y - P.Y) * (R.X - P.X); };
		const auto Off = [](const FPoint& P, const FPoint& From, const FPoint& To)
		{
			const double Dx = To.X - From.X, Dy = To.Y - From.Y, Long = Dx * Dx + Dy * Dy;
			const double T = Long > 0.0 ? std::clamp(((P.X - From.X) * Dx + (P.Y - From.Y) * Dy) / Long, 0.0, 1.0) : 0.0;
			return std::hypot(P.X - From.X - T * Dx, P.Y - From.Y - T * Dy);
		};
		if (Turn(A, B, C) * Turn(A, B, D) < 0.0 && Turn(C, D, A) * Turn(C, D, B) < 0.0) return 0.0;
		return std::min(std::min(Off(A, C, D), Off(B, C, D)), std::min(Off(C, A, B), Off(D, A, B)));
	}

	// ── The squares ──────────────────────────────────────────────
	// The tiles of a house are 4 m wide and its walls stand on their edges. Laid
	// through one of its pieces, the middle of every doorway is the middle of a
	// square, of one metre as of two.
	struct FGrid
	{
		double X = 0.0, Y = 0.0, Cos = 1.0, Sin = 0.0;
		int Across = Close.Across;
		double SquareCm = Close.SquareCm;

		static FGrid On(const FPoint& Me, const FPoint& Mark, double YawDeg, const FScale& Scale = Close)
		{
			FGrid G;
			const double SquareCm = G.SquareCm = Scale.SquareCm;
			G.Across = Scale.Across;
			G.Cos = std::cos(YawDeg * 0.017453292519943295);
			G.Sin = std::sin(YawDeg * 0.017453292519943295);
			const double Dx = Me.X - Mark.X, Dy = Me.Y - Mark.Y;
			const double Ax = std::round((Dx * G.Cos + Dy * G.Sin) / SquareCm) * SquareCm;
			const double Ay = std::round((-Dx * G.Sin + Dy * G.Cos) / SquareCm) * SquareCm;
			G.X = Mark.X + Ax * G.Cos - Ay * G.Sin;
			G.Y = Mark.Y + Ax * G.Sin + Ay * G.Cos;
			return G;
		}
		FPoint At(int Square) const
		{
			const double Ax = (Square % Across - Across / 2) * SquareCm, Ay = (Square / Across - Across / 2) * SquareCm;
			return {X + Ax * Cos - Ay * Sin, Y + Ax * Sin + Ay * Cos, 0.0};
		}
		// In squares, the middle of the first one being 0, 0.
		FPoint In(const FPoint& P) const
		{
			const double Dx = P.X - X, Dy = P.Y - Y;
			return {(Dx * Cos + Dy * Sin) / SquareCm + Across / 2, (-Dx * Sin + Dy * Cos) / SquareCm + Across / 2, 0.0};
		}
		int Of(const FPoint& P) const
		{
			const FPoint S = In(P);
			const int Sx = int(std::round(S.X)), Sy = int(std::round(S.Y));
			return Sx < 0 || Sy < 0 || Sx >= Across || Sy >= Across ? -1 : Sy * Across + Sx;
		}
	};

	// The squares round a point, the nearest first.
	inline std::vector<int> Around(const FGrid& Grid, const FPoint& P, double WithinCm)
	{
		std::vector<int> Out;
		const int Across = Grid.Across, Steps = int(std::ceil(WithinCm / Grid.SquareCm));
		const int Middle = Grid.Of(P);
		if (Middle < 0) return Out;
		for (int Dy = -Steps; Dy <= Steps; ++Dy)
			for (int Dx = -Steps; Dx <= Steps; ++Dx)
			{
				const int Sx = Middle % Across + Dx, Sy = Middle / Across + Dy;
				if (Sx < 0 || Sy < 0 || Sx >= Across || Sy >= Across) continue;
				const int Square = Sy * Across + Sx;
				if (Gap(Grid.At(Square), P) <= WithinCm) Out.push_back(Square);
			}
		std::sort(Out.begin(), Out.end(), [&](int A, int B) { return Gap(Grid.At(A), P) < Gap(Grid.At(B), P); });
		return Out;
	}

	// ── One search ───────────────────────────────────────────────
	// Step(from, to, out): somebody at from walks a square on towards to; where
	// do they end up? False: nowhere one can stand. Both are the walker's own
	// point, whatever that is (in the game the middle of the capsule).
	class FLook
	{
	public:
		FLook(const FGrid& InGrid, const FPoint& InMe, int InGoal)
			: Grid(InGrid), Me(InMe), Goal(InGoal), Search(InGrid.Across, InGrid.Across),
			Where(size_t(InGrid.Across) * InGrid.Across), Known(size_t(InGrid.Across) * InGrid.Across, 0)
		{
			Spot.reserve(Where.size());
			for (int I = 0; I < InGrid.Across * InGrid.Across; ++I) Spot.push_back(InGrid.At(I));
			Moved.assign(Where.size(), 0);
		}

		int Asked() const { return Search.Asked; }
		int Blocked() const { return Search.Blocked; }

		// A wall that nobody has to walk into first. It is only tried when the
		// way round is much longer.
		void Wall(const FPoint& From, const FPoint& To)
		{
			const FPoint A = Grid.In(From), B = Grid.In(To);
			const int Last = Grid.Across - 1;
			const int X0 = std::max(0, int(std::floor(std::min(A.X, B.X))) - 1), X1 = std::min(Last, int(std::ceil(std::max(A.X, B.X))) + 1);
			const int Y0 = std::max(0, int(std::floor(std::min(A.Y, B.Y))) - 1), Y1 = std::min(Last, int(std::ceil(std::max(A.Y, B.Y))) + 1);
			for (int Y = Y0; Y <= Y1; ++Y)
				for (int X = X0; X <= X1; ++X)
				{
					const FPoint Here{double(X), double(Y), 0.0};
					const int Cell = Y * Grid.Across + X;
					if (X < Last && Apart(Here, {X + 1.0, double(Y), 0.0}, A, B) * Grid.SquareCm < BodyCm) Search.Suspect(Cell, Cell + 1);
					if (Y < Last && Apart(Here, {double(X), Y + 1.0, 0.0}, A, B) * Grid.SquareCm < BodyCm) Search.Suspect(Cell, Cell + Grid.Across);
				}
		}

		// A doorway, told after all the walls: Through points out of it. The
		// squares lie on one house's lattice; where another stands at its own
		// angle, its doorway falls anywhere between them. The two neighbours that
		// lie best for it are moved in front of it and behind it.
		void Doorway(const FPoint& Middle, const FPoint& Through)
		{
			const double Long = std::hypot(Through.X, Through.Y);
			const int Square = Grid.Of(Middle);
			if (Square < 0 || Long < 1.0e-6) return;
			const FPoint Way{Through.X / Long * SillCm, Through.Y / Long * SillCm, 0.0};
			const FPoint Front{Middle.X + Way.X, Middle.Y + Way.Y, 0.0}, Back{Middle.X - Way.X, Middle.Y - Way.Y, 0.0};
			const int Across = Grid.Across, X = Square % Across, Y = Square / Across;
			int A = -1, B = -1;
			double Best = Grid.SquareCm * 1.1;
			for (int Sy = std::max(0, Y - 2); Sy <= std::min(Across - 1, Y + 2); ++Sy)
				for (int Sx = std::max(0, X - 2); Sx <= std::min(Across - 1, X + 2); ++Sx)
				{
					const int One = Sy * Across + Sx;
					if (Moved[size_t(One)]) continue;
					for (const int Two : {Sx + 1 < Across ? One + 1 : -1, Sx > 0 ? One - 1 : -1, Sy + 1 < Across ? One + Across : -1, Sy > 0 ? One - Across : -1})
					{
						if (Two < 0 || Moved[size_t(Two)]) continue;
						const double Far = std::max(Gap(Spot[size_t(One)], Front), Gap(Spot[size_t(Two)], Back));
						if (Far < Best) { Best = Far; A = One; B = Two; }
					}
				}
			if (A < 0) return;
			Spot[size_t(A)] = Front;
			Spot[size_t(B)] = Back;
			Moved[size_t(A)] = Moved[size_t(B)] = 1;
			Search.Trust(A, B);
		}

		template<class StepT, class StopT>
		QRWays::EFound Find(StepT&& Step, StopT&& Stop, std::vector<FPoint>& Way)
		{
			Way.clear();
			if (Start < 0)
			{
				// Onto the squares first: one of those they stand between.
				const std::vector<int> Beside = Around(Grid, Me, Grid.SquareCm);
				for (size_t I = 0; I < Beside.size() && I < 5 && Start < 0; ++I)
					if (Walk(Me, Beside[I], Step)) Start = Beside[I];
				if (Start < 0) return QRWays::EFound::No;
			}
			const auto Anywhere = [](int) { return true; };
			const auto Walks = [&](int A, int B) { return Walk(Where[size_t(A)], B, Step); };
			std::vector<int> Squares;
			const QRWays::EFound Found = Search.Find(Start, Goal, Anywhere, Walks, Stop, Squares);
			if (Found == QRWays::EFound::Yes) for (const int S : Squares) Way.push_back(Where[size_t(S)]);
			return Found;
		}

	private:
		FGrid Grid;
		FPoint Me;
		int Goal, Start = -1;
		QRWays::FSearch Search;
		std::vector<FPoint> Spot;           // where to stand in a square: its middle, or before a doorway
		std::vector<unsigned char> Moved;
		std::vector<FPoint> Where;          // where one really stands in a square
		std::vector<unsigned char> Known;

		template<class StepT>
		bool Walk(const FPoint& From, int Square, StepT&& Step)
		{
			FPoint End;
			const FPoint To = Spot[size_t(Square)];
			if (!Step(From, To, End) || Gap(End, To) > OffCm) return false;
			FPoint& There = Where[size_t(Square)];
			if (Known[size_t(Square)]) return std::abs(There.Z - End.Z) <= StoreyCm;
			There = End;
			Known[size_t(Square)] = 1;
			return true;
		}
	};

	// ── Getting anywhere ─────────────────────────────────────────
	// Looked at every .8 s of walking: less than a quarter of the way they
	// should have made is standing in front of something.
	constexpr double LookSeconds = 0.8, Least = 0.25;
	struct FHeadway
	{
		FPoint From;
		double Since = -1.0, Last = -1.0;

		bool Stuck(double Now, const FPoint& Me, double Speed)
		{
			// Standing about in between is not being stuck.
			if (Since < 0.0 || Now - Last > 0.5) { Since = Last = Now; From = Me; return false; }
			Last = Now;
			if (Now - Since < LookSeconds) return false;
			const bool bStuck = Gap(Me, From) < Least * Speed * (Now - Since);
			Since = Now;
			From = Me;
			return bStuck;
		}
	};
}
