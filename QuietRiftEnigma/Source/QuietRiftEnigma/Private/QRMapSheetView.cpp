#include "QRCharacter.h"
#include "QREyepieceRules.h"
#include "QRMapWidget.h"
#include "QRColonyBoardComponent.h"
#include "QRLandDangers.h"
#include "QRLandRules.h"
#include "QRMapComponent.h"
#include "QRMapDirector.h"
#include "QRMapPaint.h"
#include "QRMapText.h"
#include "QRMapWords.h"
#include "QRObscuraRules.h"
#include "QRWorldEdge.h"
#include "QRWorldGenSubsystem.h"
#include "Async/Async.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include <atomic>

// One picture on its way. The worker holds a share of this, so closing the
// map while it paints is harmless.
struct FQRMapPainting
{
	QRMap::FPainter Painter;
	QRMap::FGround Ground;
	QRMap::FView View;
	std::vector<std::uint8_t> Tone;      // the kind of country per cell
	int GridW = 0, GridH = 0;
	double CellM = 128.0;
	int Layers = QRMap::BothLayers;
	std::vector<std::uint32_t> Pixels;
	std::atomic<bool> bDone{false};

	void Run()
	{
		const QRMap::FCells Cells{Tone.empty() ? nullptr : Tone.data(),GridW,GridH,CellM};
		Painter.Paint(Ground,View,Cells,Pixels,Layers,false);
		bDone.store(true);
	}
};

namespace QRMapSheet
{
	constexpr double SecondsPerPicture = 0.05;   // while the sheet moves
	constexpr double SecondsPerGround = 0.5;     // while only the walk adds to it
	constexpr double ClosestMpu = 0.4;           // metres per unit of the screen
	constexpr double DragUnits = 5.0;            // less than this is a click
	constexpr double PickUnits = 15.0;

	static FLinearColor Colour(QRMap::FInkColour C, float Alpha)
	{
		FLinearColor Out = FLinearColor::FromSRGBColor(FColor(C.R,C.G,C.B));
		Out.A = Alpha;
		return Out;
	}
	constexpr QRMap::FInkColour PaperTone{203,191,164}, Halo{224,213,188}, Dark{44,37,32}, Pencil{146,44,30};

	static UTexture2D* Upload(UTexture2D* Into, int32 W, int32 H, const std::vector<std::uint32_t>& Pixels)
	{
		if (W<1 || H<1 || Pixels.size()!=std::size_t(W)*std::size_t(H)) return Into;
		if (!Into || Into->GetSizeX()!=W || Into->GetSizeY()!=H)
		{
			Into = UTexture2D::CreateTransient(W,H,PF_B8G8R8A8);
			if (!Into) return nullptr;
			Into->SRGB = true;
			Into->Filter = TF_Bilinear;
			Into->AddressX = TA_Clamp;
			Into->AddressY = TA_Clamp;
		}
		const int64 Bytes = int64(Pixels.size())*4;
		auto& Data = Into->GetPlatformData()->Mips[0].BulkData;
		Data.Lock(LOCK_READ_WRITE);
		FMemory::Memcpy(Data.Realloc(Bytes),Pixels.data(),Bytes);
		Data.Unlock();
		Into->UpdateResource();
		return Into;
	}

	static void Dress(FSlateBrush& Brush, UTexture2D* Texture)
	{
		Brush.DrawAs = ESlateBrushDrawType::Image;
		Brush.Tiling = ESlateBrushTileType::NoTile;
		Brush.SetResourceObject(Texture);
		if (Texture) Brush.ImageSize = FVector2D(Texture->GetSizeX(),Texture->GetSizeY());
	}

	static QRMap::FView ViewOf(double East, double North, double Mpp, int32 W, int32 H)
	{
		QRMap::FView Out;
		Out.East = East;
		Out.North = North;
		Out.MetresPerPixel = Mpp;
		Out.W = W;
		Out.H = H;
		return Out;
	}

	// ── Ink ─────────────────────────────────────────────────────
	using FPath = TArray<FVector2f>;

	static FPath Circle(FVector2f Middle, float Radius, int32 Corners)
	{
		FPath Out;
		Out.Reserve(Corners+1);
		for (int32 I=0; I<=Corners; ++I)
		{
			const float A = float(I)*2.f*UE_PI/float(Corners);
			Out.Add(Middle+FVector2f(FMath::Cos(A),FMath::Sin(A))*Radius);
		}
		return Out;
	}

	// The strokes of a sign, joined where one ends on the next.
	static const TArray<FPath>& PathsOf(uint8 Kind)
	{
		static const TArray<TArray<FPath>> All = []
		{
			TArray<TArray<FPath>> Out;
			Out.SetNum(QRMap::MarkCount+1);
			for (int32 K=0; K<QRMap::MarkCount; ++K)
			{
				const QRMap::FInk Ink = QRMap::MarkInk(QRMap::EMark(K));
				TArray<FPath>& Paths = Out[K];
				for (int I=0; I<Ink.Num; ++I)
				{
					const FVector2f A(Ink.Lines[I].Ax,Ink.Lines[I].Ay), B(Ink.Lines[I].Bx,Ink.Lines[I].By);
					if (Paths.IsEmpty() || !Paths.Last().Last().Equals(A,0.001f)) Paths.AddDefaulted_GetRef().Add(A);
					Paths.Last().Add(B);
				}
				if (Ink.bRing) Paths.Add(Circle(FVector2f(0.f,0.f),1.f,18));
			}
			return Out;
		}();
		return All[FMath::Min<int32>(Kind,QRMap::MarkCount)];
	}

	struct FPen
	{
		FSlateWindowElementList& Elements;
		FPaintGeometry Sheet;
		FLinearColor Tint;

		void Line(int32 Layer, FPath Points, FLinearColor Color, float Width) const
		{
			FSlateDrawElement::MakeLines(Elements,Layer,Sheet,MoveTemp(Points),ESlateDrawEffect::None,Color*Tint,true,Width);
		}
		// Paper shows through round the ink, on the layer below it.
		void Sign(int32 Layer, uint8 Kind, FVector2f At, float Size, FLinearColor Ink) const
		{
			for (const FPath& Path : PathsOf(Kind))
			{
				FPath Points;
				Points.Reserve(Path.Num());
				for (const FVector2f& P : Path) Points.Add(At+P*Size);
				Line(Layer,Points,Colour(Halo,.62f*Ink.A),4.6f);
				Line(Layer+1,MoveTemp(Points),Ink,1.6f);
			}
		}
	};

	static FSlateFontInfo Font(int32 Size, bool bBold)
	{
		FSlateFontInfo Out = FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular",Size);
		Out.OutlineSettings = FFontOutlineSettings(2,Colour(Halo,.8f));
		return Out;
	}
}

UQRMapSheetView::UQRMapSheetView(const FObjectInitializer& OI) : Super(OI)
{
	SetVisibility(ESlateVisibility::Visible);
	SetClipping(EWidgetClipping::ClipToBounds);
}

void UQRMapSheetView::LookAt(double Xm, double Ym)
{
	View.East = QRMap::EastOf(Xm);
	View.North = QRMap::NorthOf(Ym);
	WantZoom = View.MetresPerUnit;
	bStale = true;
}

void UQRMapSheetView::InCorner(double MetresPerUnit)
{
	bCorner = true;
	SetVisibility(ESlateVisibility::HitTestInvisible);
	View.MetresPerUnit = WantZoom = MetresPerUnit;
	bStale = true;
}

const UQRMapComponent* UQRMapSheetView::Source() const
{
	if (bCorner) return UQRMapComponent::For(Cast<AQRCharacter>(GetOwningPlayerPawn()));
	return Map.IsValid() ? Map->Link() : nullptr;
}

void UQRMapSheetView::FollowWearer()
{
	const APawn* Me = GetOwningPlayerPawn();
	if (!Me) return;
	View.East = QRMap::EastOf(Me->GetActorLocation().X/100.0);
	View.North = QRMap::NorthOf(Me->GetActorLocation().Y/100.0);
	const double Paper = View.MetresPerUnit*0.5, Paint = Painted.MetresPerUnit*0.5;
	// While one is being painted there is nothing to ask for: it is meant for here.
	if (!bPainting && (Painted.W<1 || QREyepiece::Outgrown(View.East-Painted.East,View.North-Painted.North,
		View.W*Paper,View.H*Paper,Painted.W*Paint,Painted.H*Paint))) bStale = true;
}

void UQRMapSheetView::ShowLayers(int32 Which)
{
	Layers = FMath::Clamp(Which,int32(QRMap::WalkedLayer),int32(QRMap::BothLayers));
	bStale = true;
}

// ── The ground, painted elsewhere ───────────────────────────────────────

const UQRWorldGenSubsystem* UQRMapSheetView::ReadyGrid() const
{
	const UQRWorldGenSubsystem* Grid = GetWorld() ? GetWorld()->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
	return Grid && Grid->bGenerated && Grid->GridW>0 && Grid->GridH>0 && Grid->Cells.Num()==Grid->GridW*Grid->GridH ? Grid : nullptr;
}

void UQRMapSheetView::ReadGrid()
{
	Job = MakeShared<FQRMapPainting,ESPMode::ThreadSafe>();
	bPainting = false;
	bStale = true;
	const UQRWorldGenSubsystem* Grid = ReadyGrid();
	if (!Grid) return;
	HalfWorldM = Grid->WorldMapSizeKm*500.0;
	Job->GridW = Grid->GridW;
	Job->GridH = Grid->GridH;
	Job->CellM = Grid->CellSizeMeters;
	Job->Tone.assign(std::size_t(Grid->Cells.Num()),0);
	// Neighbours are mostly the same country; look a name up once per run.
	FName Last;
	std::uint8_t Country = 0;
	for (const FQRWorldCell& Cell : Grid->Cells)
	{
		if (Cell.X<0 || Cell.Y<0 || Cell.X>=Grid->GridW || Cell.Y>=Grid->GridH) continue;
		if (Cell.MacroBiome!=Last)
		{
			Last = Cell.MacroBiome;
			Country = std::uint8_t(UQRMapDirector::CountryOf(Last));
		}
		Job->Tone[std::size_t(Cell.Y)*std::size_t(Grid->GridW)+std::size_t(Cell.X)] = Country;
	}
}

void UQRMapSheetView::StartPainting(const UQRMapComponent* Link, float PixelsPerUnit)
{
	const double Wider = bCorner ? 1.0+2.0*QREyepiece::Spare : 1.0;
	if (Link && (bCorner || SeenLink.Get()!=Link || SeenGround!=Link->GroundRev || Job->Ground.IsEmpty()))
	{
		// The small sheet is painted all the time, so it takes only what lies in it.
		const double Half = View.MetresPerUnit*Wider*0.5;
		Job->Ground = bCorner ? QREyepiece::Cut(Link->GetGround(),View.East,View.North,View.W*Half,View.H*Half) : Link->GetGround();
		SeenLink = Link;
		SeenGround = Link->GroundRev;
	}
	// As sharp as the screen, but never more than about a megapixel.
	double Sharp = FMath::Clamp(double(PixelsPerUnit),0.5,2.0);
	const double Pixels = double(View.W)*View.H*Sharp*Sharp;
	if (Pixels>1.0e6) Sharp *= FMath::Sqrt(1.0e6/Pixels);
	Job->View = QRMapSheet::ViewOf(View.East,View.North,View.MetresPerUnit/Sharp,
		FMath::Max(8,FMath::RoundToInt32(View.W*Sharp*Wider)),FMath::Max(8,FMath::RoundToInt32(View.H*Sharp*Wider)));
	Job->Layers = Layers;
	Job->bDone.store(false);
	bPainting = true;
	bStale = false;
	const TSharedPtr<FQRMapPainting,ESPMode::ThreadSafe> Held = Job;
	AsyncTask(ENamedThreads::AnyBackgroundThreadNormalTask,[Held]() { Held->Run(); });
}

void UQRMapSheetView::TakePicture()
{
	bPainting = false;
	const QRMap::FView& Done = Job->View;
	Picture = QRMapSheet::Upload(Picture,Done.W,Done.H,Job->Pixels);
	QRMapSheet::Dress(PictureBrush,Picture);
	Painted.East = Done.East;
	Painted.North = Done.North;
	Painted.MetresPerUnit = Done.MetresPerPixel;
	Painted.W = Done.W;
	Painted.H = Done.H;
}

void UQRMapSheetView::ReadMarks(const UQRMapComponent* Link)
{
	Shown.Reset();
	if (!Link) return;
	for (const FQRMapMark& M : Link->Marks)
	{
		if (M.Kind>=QRMap::MarkCount) continue;
		FShown& S = Shown.AddDefaulted_GetRef();
		S.Id = M.Id;
		S.Kind = M.Kind;
		S.Flags = M.Flags;
		S.X = M.X;
		S.Y = M.Y;
		S.RadiusM = M.RadiusM;
		S.Title = UQRMapDirector::TitleOf(M)+((M.Flags&QRMap::Rumour) ? TEXT("?") : TEXT(""));
	}
	Shown.StableSort([](const FShown& A, const FShown& B)
	{
		return QRMap::MarkWeight(QRMap::EMark(A.Kind))>QRMap::MarkWeight(QRMap::EMark(B.Kind));
	});
}

void UQRMapSheetView::NativeTick(const FGeometry& Geometry, float Dt)
{
	Super::NativeTick(Geometry,Dt);
	const FVector2D Size = Geometry.GetLocalSize();
	if (Size.X<32.0 || Size.Y<32.0) return;
	// The small sheet can be up before the world is made on a guest's machine.
	if (!Job || (bCorner && !bPainting && Job->Tone.empty() && ReadyGrid())) ReadGrid();

	const int32 W = FMath::RoundToInt32(Size.X), H = FMath::RoundToInt32(Size.Y);
	if (W!=View.W || H!=View.H)
	{
		View.W = W;
		View.H = H;
		bStale = true;
		if (!bCorner)   // paper has folds, a lens has none
		{
			std::vector<std::uint32_t> Folds;
			QRMap::FPainter::Wear(W,H,Folds);
			Creases = QRMapSheet::Upload(Creases,W,H,Folds);
			QRMapSheet::Dress(CreaseBrush,Creases);
		}
	}
	if (bCorner) FollowWearer();

	// The wheel glides instead of jumping.
	if (FMath::Abs(FMath::Loge(View.MetresPerUnit/WantZoom))>0.002)
	{
		QRMap::FView Look = QRMapSheet::ViewOf(View.East,View.North,View.MetresPerUnit,View.W,View.H);
		const double Widest = FMath::Max(QRMapSheet::ClosestMpu,2.1*HalfWorldM/FMath::Min(W,H));
		Look.Zoom(ZoomSpot.X,ZoomSpot.Y,FMath::Pow(WantZoom/View.MetresPerUnit,1.0-FMath::Exp(-double(Dt)*16.0)),
			QRMapSheet::ClosestMpu,Widest);
		Look.Keep(HalfWorldM);
		View.East = Look.East;
		View.North = Look.North;
		View.MetresPerUnit = Look.MetresPerPixel;
		bStale = true;
	}

	const UQRMapComponent* Link = Source();
	if (Link && (SeenLink.Get()!=Link || SeenMarks!=Link->MarksRev))
	{
		SeenMarks = Link->MarksRev;
		ReadMarks(Link);
	}

	const double Now = FPlatformTime::Seconds();
	if (bPainting && Job->bDone.load()) TakePicture();
	const bool bNewGround = Link && (SeenLink.Get()!=Link || SeenGround!=Link->GroundRev);
	if (!bPainting && Now>=NextPaint && (bStale || bNewGround))
	{
		NextPaint = Now+(bCorner ? (bStale ? QREyepiece::SecondsPerPicture : QREyepiece::SecondsPerGround)
			: bStale ? QRMapSheet::SecondsPerPicture : QRMapSheet::SecondsPerGround);
		StartPainting(Link,Geometry.GetAccumulatedLayoutTransform().GetScale());
	}
}

// ── What is drawn on it ─────────────────────────────────────────────────

int32 UQRMapSheetView::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
	FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	using namespace QRMapSheet;
	Layer = Super::NativePaint(Args,Geometry,Cull,Elements,Layer,Style,bEnabled);
	if (View.W<1 || View.H<1) return Layer;
	const FLinearColor Tint = Style.GetColorAndOpacityTint();
	const QRMap::FView Look = ViewOf(View.East,View.North,View.MetresPerUnit,View.W,View.H);
	const auto Box = [&](int32 On, const FSlateBrush* Brush, double X, double Y, double W, double H, FLinearColor Color)
	{
		FSlateDrawElement::MakeBox(Elements,On,Geometry.ToPaintGeometry(FVector2f(float(W),float(H)),
			FSlateLayoutTransform(FVector2f(float(X),float(Y)))),Brush,ESlateDrawEffect::None,Color*Tint);
	};

	Box(Layer+1,FCoreStyle::Get().GetBrush("WhiteBrush"),0,0,View.W,View.H,Colour(PaperTone,1.f));
	if (Picture && Painted.W>0)
	{
		const QRMap::FView Pic = ViewOf(Painted.East,Painted.North,Painted.MetresPerUnit,Painted.W,Painted.H);
		const double L = Look.PxOf(Pic.EastAt(0)), R = Look.PxOf(Pic.EastAt(Pic.W));
		const double T = Look.PyOf(Pic.NorthAt(0)), B = Look.PyOf(Pic.NorthAt(Pic.H));
		Box(Layer+2,&PictureBrush,L,T,R-L,B-T,FLinearColor::White);
	}
	if (Creases) Box(Layer+3,&CreaseBrush,0,0,View.W,View.H,FLinearColor::White);

	const int32 Rings = Layer+4, Signs = Layer+5, Names = Layer+7, Top = Layer+8;
	const FPen Pen{Elements,Geometry.ToPaintGeometry(),Tint};
	const FSlateFontInfo Small = Font(10,false), Strong = Font(11,true);
	const int32 Chosen = Map.IsValid() ? Map->GetSelected() : 0;
	const int32 Under = bPointerIn && !bPressed ? MarkAt(Pointer) : 0;

	// Heaviest first: the first names down keep their place.
	TArray<FBox2f> Taken;
	for (const FShown& S : Shown)
	{
		const QRMap::EMark Kind = QRMap::EMark(S.Kind);
		const FVector2f At(float(Look.PxOf(QRMap::EastOf(S.X))),float(Look.PyOf(QRMap::NorthOf(S.Y))));
		const float Reach = FMath::Max(20.f,float(S.RadiusM/Look.MetresPerPixel));
		if (At.X<-Reach || At.Y<-Reach || At.X>View.W+Reach || At.Y>View.H+Reach) continue;
		const bool bPointed = S.Id==Chosen || S.Id==Under;
		if (!bPointed && Look.MetresPerPixel>QRMap::LabelFrom(Kind)*5.0) continue;   // too small to matter from here
		const bool bRumour = (S.Flags&QRMap::Rumour)!=0;
		const FLinearColor Ink = Colour(QRMap::MarkColour(Kind,S.Flags),bRumour ? .55f : .95f);
		if (bRumour)
		{
			// Somewhere in here: dashes, like a pencil lifted on the way round.
			const float Radius = float(S.RadiusM/Look.MetresPerPixel);
			const FPath Round = Circle(At,FMath::Max(10.f,Radius),FMath::Clamp(int32(Radius*.5f),24,96)&~1);
			for (int32 I=0; I+1<Round.Num(); I+=2) Pen.Line(Rings,{Round[I],Round[I+1]},Ink,1.3f);
		}
		if (S.Id==Chosen) Pen.Line(Rings,Circle(At,16.f,28),Colour(Pencil,.9f),2.f);
		// The search area for the capital has no sign in its middle: it does not lie there.
		if (S.Id!=QRObscura::MarkId) Pen.Sign(Signs,S.Kind,At,bCorner || Look.MetresPerPixel>12.0 ? 6.5f : 8.5f,Ink);

		if (bCorner || (!bPointed && Look.MetresPerPixel>QRMap::LabelFrom(Kind))) continue;
		const FVector2f Spot(At.X+13.f,At.Y-8.f);
		const FBox2f Area(Spot,Spot+FVector2f(6.2f*S.Title.Len()+4.f,16.f));
		if (!bPointed && Taken.ContainsByPredicate([&Area](const FBox2f& Other) { return Other.Intersect(Area); })) continue;
		Taken.Add(Area);
		FSlateDrawElement::MakeText(Elements,Names,Geometry.ToPaintGeometry(FVector2f(400.f,20.f),FSlateLayoutTransform(Spot)),
			S.Title,bPointed || QRMap::MarkWeight(Kind)>=3 ? Strong : Small,ESlateDrawEffect::None,Colour(QRMap::MarkColour(Kind,S.Flags),1.f)*Tint);
	}

	// Where the open missions lead: a diamond in pencil, its name below it, so
	// it can stand on a mark that is there already.
	if (const UQRColonyBoardComponent* Board = UQRColonyBoardComponent::Get(this))
		for (const FQRBoardLine& Step : Board->Lines)
		{
			if (!Step.bHasLocation) continue;
			const FVector2f At(float(Look.PxOf(QRMap::EastOf(Step.Location.X/100.0))),float(Look.PyOf(QRMap::NorthOf(Step.Location.Y/100.0))));
			if (At.X<-20.f || At.Y<-20.f || At.X>View.W+20.f || At.Y>View.H+20.f) continue;
			const FPath Diamond = {At+FVector2f(0.f,-9.f),At+FVector2f(9.f,0.f),At+FVector2f(0.f,9.f),At+FVector2f(-9.f,0.f),At+FVector2f(0.f,-9.f)};
			Pen.Line(Signs,Diamond,Colour(Halo,.8f),5.f);
			Pen.Line(Signs+1,Diamond,Colour(Pencil,1.f),2.f);
			if (bCorner) continue;
			FSlateDrawElement::MakeText(Elements,Names,Geometry.ToPaintGeometry(FVector2f(400.f,20.f),FSlateLayoutTransform(FVector2f(At.X+9.f,At.Y+5.f))),
				Step.Title,Strong,ESlateDrawEffect::None,Colour(Pencil,1.f)*Tint);
		}

	const APawn* Me = GetOwningPlayerPawn();
	if (Me && QREdge::Lost(QRWorldEdge::RimOf(Me),QRWorldEdge::OutM(Me->GetActorLocation())))
	{
		// No mark: with nothing but dust to see there is no telling where they are.
		if (!bCorner) FSlateDrawElement::MakeText(Elements,Names,Geometry.ToPaintGeometry(FVector2f(420.f,20.f),
			FSlateLayoutTransform(FVector2f(24.f,14.f))),
			FString::Printf(TEXT("You are somewhere in the dust to the %s."),*QRWorldEdge::WayOut(Me->GetActorLocation())),
			Strong,ESlateDrawEffect::None,Colour(Pencil,1.f)*Tint);
	}
	else if (const QRLand::EPull Pull = Me ? UQRLandDangers::Pull(Me,Me->GetActorLocation()) : QRLand::EPull::None; Pull==QRLand::EPull::Full)
	{
		if (!bCorner) FSlateDrawElement::MakeText(Elements,Names,Geometry.ToPaintGeometry(FVector2f(420.f,20.f),
			FSlateLayoutTransform(FVector2f(24.f,14.f))),
			TEXT("Iron in the ground. The needle spins, and there is no telling where you are."),
			Strong,ESlateDrawEffect::None,Colour(Pencil,1.f)*Tint);
	}
	else if (Me)
	{
		const FVector Here = Me->GetActorLocation()/100.0;
		// Where the needle and the stars say you are, which is not always so.
		double OffE = 0.0, OffN = 0.0;
		if (Pull==QRLand::EPull::Some) QRLand::Drift(GetWorld()->GetTimeSeconds(),OffE,OffN);
		const FVector2f At(float(Look.PxOf(QRMap::EastOf(Here.X)+OffE)),float(Look.PyOf(QRMap::NorthOf(Here.Y)+OffN)));
		Pen.Line(Signs,Circle(At,7.f,20),Colour(Halo,.8f),5.f);
		Pen.Line(Signs+1,Circle(At,7.f,20),Colour(Pencil,1.f),2.f);
		Pen.Line(Signs+1,Circle(At,1.2f,8),Colour(Pencil,1.f),2.4f);
		if (bCorner)
		{
			// The eyepiece knows which way you look; paper does not.
			const double Yaw = FMath::DegreesToRadians(double(Me->GetControlRotation().Yaw));
			const FVector2f Ahead(float(QRMap::EastOf(FMath::Cos(Yaw))),float(-QRMap::NorthOf(FMath::Sin(Yaw))));
			const FPath Way = {At+Ahead*7.f,At+Ahead*15.f};
			Pen.Line(Signs,Way,Colour(Halo,.8f),5.f);
			Pen.Line(Signs+1,Way,Colour(Pencil,1.f),2.4f);
		}
	}
	if (bCorner) return Top+1;

	// Which way is north, and how far is far.
	const float Right = float(View.W)-30.f;
	Pen.Line(Signs,{FVector2f(Right,66.f),FVector2f(Right,30.f)},Colour(Dark,.8f),1.8f);
	Pen.Line(Signs,{FVector2f(Right-6.f,41.f),FVector2f(Right,30.f),FVector2f(Right+6.f,41.f)},Colour(Dark,.8f),1.8f);
	FSlateDrawElement::MakeText(Elements,Names,Geometry.ToPaintGeometry(FVector2f(20.f,18.f),FSlateLayoutTransform(FVector2f(Right-5.f,12.f))),
		FString(TEXT("N")),Strong,ESlateDrawEffect::None,Colour(Dark,.9f)*Tint);
	const double Step = QRMap::RoundStep(Look.MetresPerPixel*70.0);
	const float Bar = float(Step/Look.MetresPerPixel), Foot = float(View.H)-22.f;
	Pen.Line(Signs,{FVector2f(24.f,Foot-6.f),FVector2f(24.f,Foot),FVector2f(24.f+Bar,Foot),FVector2f(24.f+Bar,Foot-6.f)},Colour(Dark,.8f),1.8f);
	FSlateDrawElement::MakeText(Elements,Names,Geometry.ToPaintGeometry(FVector2f(80.f,18.f),FSlateLayoutTransform(FVector2f(30.f,Foot-19.f))),
		QRMapText::Words(QRMap::Far(Step)),Small,ESlateDrawEffect::None,Colour(Dark,.9f)*Tint);

	// The pin in the hand.
	const uint8 Held = Map.IsValid() ? Map->GetArmed() : 0;
	if (Held && bPointerIn && !bDragged)
		Pen.Sign(Top,Held,FVector2f(float(Pointer.X),float(Pointer.Y)),9.f,Colour(Pencil,.85f));
	return Top+1;
}

int32 UQRMapSheetView::MarkAt(const FVector2D& Spot) const
{
	const QRMap::FView Look = QRMapSheet::ViewOf(View.East,View.North,View.MetresPerUnit,View.W,View.H);
	int32 Best = 0;
	double BestGap = FMath::Square(QRMapSheet::PickUnits);
	for (const FShown& S : Shown)
	{
		if (Look.MetresPerPixel>QRMap::LabelFrom(QRMap::EMark(S.Kind))*5.0) continue;
		const double Gap = FMath::Square(Look.PxOf(QRMap::EastOf(S.X))-Spot.X)+FMath::Square(Look.PyOf(QRMap::NorthOf(S.Y))-Spot.Y);
		if (Gap<BestGap) { Best = S.Id; BestGap = Gap; }
	}
	return Best;
}

// ── The hand on it ──────────────────────────────────────────────────────

FReply UQRMapSheetView::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	Pointer = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
	if (Event.GetEffectingButton()==EKeys::RightMouseButton)
	{
		if (Map.IsValid()) Map->SheetRightClicked(MarkAt(Pointer));
		return FReply::Handled();
	}
	if (Event.GetEffectingButton()!=EKeys::LeftMouseButton) return FReply::Handled();
	bPressed = true;
	bDragged = false;
	PressedAt = Pointer;
	return FReply::Handled().CaptureMouse(TakeWidget());
}

FReply UQRMapSheetView::NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (Event.GetEffectingButton()!=EKeys::LeftMouseButton || !bPressed) return FReply::Handled();
	bPressed = false;
	const bool bClick = !bDragged;
	bDragged = false;
	Pointer = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
	if (bClick && Map.IsValid())
	{
		const QRMap::FView Look = QRMapSheet::ViewOf(View.East,View.North,View.MetresPerUnit,View.W,View.H);
		Map->SheetClicked(QRMap::WorldXOf(Look.EastAt(Pointer.X)),QRMap::WorldYOf(Look.NorthAt(Pointer.Y)),MarkAt(Pointer));
	}
	return FReply::Handled().ReleaseMouseCapture();
}

FReply UQRMapSheetView::NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	const FVector2D Now = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
	const FVector2D Step = Now-Pointer;
	Pointer = Now;
	bPointerIn = true;
	if (!bPressed) return FReply::Unhandled();
	if (!bDragged && FVector2D::Distance(Now,PressedAt)<QRMapSheet::DragUnits) return FReply::Handled();
	QRMap::FView Look = QRMapSheet::ViewOf(View.East,View.North,View.MetresPerUnit,View.W,View.H);
	// The first step past the threshold brings the few units before it along.
	const FVector2D Way = bDragged ? Step : Now-PressedAt;
	bDragged = true;
	Look.Pan(Way.X,Way.Y);
	Look.Keep(HalfWorldM);
	View.East = Look.East;
	View.North = Look.North;
	bStale = true;
	return FReply::Handled();
}

FReply UQRMapSheetView::NativeOnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event)
{
	ZoomSpot = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
	const double Widest = View.W>0 && View.H>0 ? FMath::Max(QRMapSheet::ClosestMpu,2.1*HalfWorldM/FMath::Min(View.W,View.H)) : WantZoom;
	WantZoom = FMath::Clamp(WantZoom*FMath::Pow(0.78,double(Event.GetWheelDelta())),QRMapSheet::ClosestMpu,Widest);
	return FReply::Handled();
}

void UQRMapSheetView::NativeOnMouseLeave(const FPointerEvent& Event)
{
	Super::NativeOnMouseLeave(Event);
	bPointerIn = false;
}

void UQRMapSheetView::NativeOnMouseCaptureLost(const FCaptureLostEvent& Event)
{
	Super::NativeOnMouseCaptureLost(Event);
	bPressed = false;
	bDragged = false;
}
