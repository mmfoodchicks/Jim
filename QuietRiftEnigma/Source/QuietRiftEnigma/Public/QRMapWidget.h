#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Styling/SlateBrush.h"
#include "QRMapWidget.generated.h"

class AQRCartographyBoard;
class AQRNPCColonist;
class UHorizontalBox;
class UQRMapComponent;
class UQRMapWidget;
class UQRWorldGenSubsystem;
class UScrollBox;
class UTextBlock;
class UTexture2D;
class UVerticalBox;
struct FQRMapPainting;

/**
 * The paper sheet on the map screen: painted ground, marks in ink, where
 * you stand. Drag to move it, wheel to zoom, click to pick a mark or to
 * put a pin down, right click to rub a pin out.
 *
 * A worker thread paints the ground (QRMapPaint.h). The last picture
 * slides and scales with the hand until the next one is ready.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRMapSheetView : public UUserWidget
{
	GENERATED_BODY()

public:
	UQRMapSheetView(const FObjectInitializer& OI);

	void Attach(UQRMapWidget* InMap) { Map = InMap; }
	void LookAt(double Xm, double Ym);
	// QRMap::ELayer: own walks, scouts' ground or both.
	void ShowLayers(int32 Which);
	int32 GetLayers() const { return Layers; }
	// The small sheet of the map eyepiece (UQRMapCornerWidget): it stays on the
	// wearer, takes no mouse and writes no names. Its picture is wider than the
	// sheet and slides along until the next one is painted.
	void InCorner(double MetresPerUnit);

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
	virtual void NativeTick(const FGeometry& Geometry, float Dt) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual void NativeOnMouseLeave(const FPointerEvent& Event) override;
	virtual void NativeOnMouseCaptureLost(const FCaptureLostEvent& Event) override;

private:
	// A piece of ground on W by H units of paper.
	struct FLook
	{
		double East = 0.0, North = 0.0, MetresPerUnit = 2.5;
		int32 W = 0, H = 0;
	};
	struct FShown
	{
		int32 Id = 0;
		uint8 Kind = 0;
		uint8 Flags = 0;
		double X = 0.0, Y = 0.0;   // world metres
		double RadiusM = 0.0;
		FString Title;
	};

	const UQRWorldGenSubsystem* ReadyGrid() const;   // null until the world is made
	void ReadGrid();
	void ReadMarks(const UQRMapComponent* Link);
	void StartPainting(const UQRMapComponent* Link, float PixelsPerUnit);
	void TakePicture();
	int32 MarkAt(const FVector2D& Spot) const;   // 0 = none
	const UQRMapComponent* Source() const;       // the map screen's, or the wearer's own
	void FollowWearer();

	TWeakObjectPtr<UQRMapWidget> Map;
	TSharedPtr<FQRMapPainting, ESPMode::ThreadSafe> Job;
	bool bPainting = false;
	bool bStale = true;          // the picture no longer shows what it should
	double NextPaint = 0.0;

	UPROPERTY() TObjectPtr<UTexture2D> Picture = nullptr;
	UPROPERTY() TObjectPtr<UTexture2D> Creases = nullptr;
	UPROPERTY() FSlateBrush PictureBrush;
	UPROPERTY() FSlateBrush CreaseBrush;

	FLook View;                  // what the hand holds, in this widget's units
	FLook Painted;               // what the picture shows, in its own pixels
	double WantZoom = 2.5;       // the wheel's target; the view glides there
	FVector2D ZoomSpot = FVector2D::ZeroVector;
	double HalfWorldM = 0.0;
	int32 Layers = 3;
	bool bCorner = false;

	TArray<FShown> Shown;        // heaviest first
	TWeakObjectPtr<const UQRMapComponent> SeenLink;
	uint32 SeenGround = 0;
	uint32 SeenMarks = 0;

	FVector2D Pointer = FVector2D(-1.0,-1.0);
	FVector2D PressedAt = FVector2D::ZeroVector;
	bool bPressed = false;
	bool bDragged = false;
	bool bPointerIn = false;
};

UENUM()
enum class EQRMapPress : uint8
{
	Close, Tab, Arm, RubOut, Select, Layer, FindMe, FindHome,
	ScoutsGoOut, SendBlank, SendToPin, PinReport
};

/**
 * M: the player's own map, unfolded in both hands; the world goes on
 * around it. At the cartography board the same sheet comes with two more
 * pages: the scouts, and the report cards to pin to the map.
 *
 * Reads UQRMapComponent and asks through it, so it works the same for the
 * host and for a guest.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRMapWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UQRMapWidget(const FObjectInitializer& OI);

	// Null: the map in your hands.
	void Open(AQRCartographyBoard* InTable);
	void Close();

	UQRMapComponent* Link() const;
	void Press(EQRMapPress What, int32 Id, AQRNPCColonist* Who);

	// From the sheet.
	void SheetClicked(double Xm, double Ym, int32 MarkId);
	void SheetRightClicked(int32 MarkId);
	int32 GetSelected() const { return Selected; }
	uint8 GetArmed() const { return Armed; }   // a pin in the hand, 0 = none

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float Dt) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseWheel(const FGeometry&, const FPointerEvent&) override { return FReply::Handled(); }

private:
	void Listen();
	void HandleAnswer(const FString& Said);
	void Refresh();
	void MapPage(UVerticalBox* Body, const UQRMapComponent& Sheet);
	void ScoutPage(UVerticalBox* Body, const UQRMapComponent& Sheet);
	void ReportPage(UVerticalBox* Body, const UQRMapComponent& Sheet);
	class UQRMapButton* AddButton(UHorizontalBox* Row, const FString& Copy, EQRMapPress What, int32 Id,
		bool bLit = false, AQRNPCColonist* Who = nullptr);
	UHorizontalBox* AddRow(UVerticalBox* Body, float Below = 6.f);
	FString WayTo(double Xm, double Ym) const;
	bool Allowed() const;        // still standing at the board

	UPROPERTY() TObjectPtr<UQRMapSheetView> Paper = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> Heading = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> Notice = nullptr;
	UPROPERTY() TObjectPtr<UVerticalBox> TabStrip = nullptr;
	UPROPERTY() TObjectPtr<UScrollBox> Pages = nullptr;

	TWeakObjectPtr<AQRCartographyBoard> Table;
	TWeakObjectPtr<UQRMapComponent> Heard;
	FDelegateHandle AnswerHandle;
	int32 PageShown = 0;         // 0 map, 1 scouts, 2 reports
	int32 Selected = 0;
	uint8 Armed = 0;
	bool bJustOpened = false;    // new cards bring their page up once
	bool bDirty = true;
	uint32 SeenMarks = 0;
	double NoticeUntil = 0.0;
	double NextLook = 0.0;
	FVector BuiltAt = FVector::ZeroVector;
};

UCLASS()
class QUIETRIFTENIGMA_API UQRMapButton : public UButton
{
	GENERATED_BODY()

public:
	UQRMapButton();

	EQRMapPress What = EQRMapPress::Close;
	int32 Id = 0;
	TWeakObjectPtr<AQRNPCColonist> Who;
	TWeakObjectPtr<UQRMapWidget> Screen;

	UFUNCTION() void HandleClicked();
};
