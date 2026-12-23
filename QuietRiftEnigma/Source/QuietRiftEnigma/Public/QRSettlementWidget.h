#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "QRSettlementWidget.generated.h"

class AQRNPCColonist;
class UVerticalBox;
class UTextBlock;
class UScrollBox;

UCLASS()
class QUIETRIFTENIGMA_API UQRSettlementAction : public UButton
{
	GENERATED_BODY()
public:
	TWeakObjectPtr<class UQRSettlementWidget> Panel;
	TWeakObjectPtr<UObject> Subject;
	int32 Action=0;
	FString Offer;
	// For actions on a record with no UObject of its own (a mission id).
	FName RecordId;
	UFUNCTION() void Press();
};

// Opened at a physical station by any player. Every order goes to the
// server through the player's colony relay; this only shows the answer.
UCLASS()
class QUIETRIFTENIGMA_API UQRSettlementWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	UQRSettlementWidget(const FObjectInitializer& Init);
	void OpenAt(AActor* InSite);
	void Execute(int32 Action,UObject* Subject,const FString& Offer);
	UFUNCTION() void Close();
	// The record id of the button being pressed; set by the button itself.
	FName PressedRecord;
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& Geometry,float DeltaTime) override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry,const FKeyEvent& Key) override;
	virtual FReply NativeOnMouseWheel(const FGeometry&,const FPointerEvent&) override { return FReply::Handled(); }
	virtual FReply NativeOnMouseButtonDown(const FGeometry&,const FPointerEvent&) override { return FReply::Handled(); }
private:
	UPROPERTY() TObjectPtr<UVerticalBox> Rows;
	UPROPERTY() TObjectPtr<UScrollBox> Scroll;
	UPROPERTY() TObjectPtr<UTextBlock> Heading;
	UPROPERTY() TObjectPtr<UTextBlock> Feedback;
	UPROPERTY() TObjectPtr<UTextBlock> CrewStatus;
	float StatusTimer=0.f;
	void UpdateCrewStatus();
	TWeakObjectPtr<AActor> Site;
	TWeakObjectPtr<AQRNPCColonist> Selected;
	FString Pending;
	// The depot panel shows the ten kinds of store to choose from.
	bool bChoosingUse=false;
	// The list of goods to keep in stock, and the good whose amounts are shown.
	bool bStockList=false;
	FName OpenGood;
	void StockList();
	void SowList(const class UQRColonyBoardComponent* Board,const TArray<class AQRFarmPlotActor*>& Farm,TConstArrayView<int32> Stock);
	// Rounds from this depot, and the one that is being put together.
	void RouteList(const class UQRColonyBoardComponent& Board,const class AQRDepotActor& Depot);
	void TurnRoute(FName Part);
	TArray<struct FQRStoreNote> RouteEnds(const UQRColonyBoardComponent& Board,const AQRDepotActor& Depot) const;
	FString RouteSpec() const;
	bool bNewRoute=false;
	FVector RouteTo=FVector::ZeroVector;
	int32 RouteTakes=255, RouteBrings=255, RouteWith=0;
	FString RouteWho;
	bool Accessible() const;
	// The player's line to the server, bound on first use.
	TWeakObjectPtr<class UQRColonyRelayComponent> Relay;
	FDelegateHandle AnswerHandle;
	float RedrawIn=0.f;
	class UQRColonyRelayComponent* Link();
	void HandleAnswer(const FString& Message,bool bDone);
	void Refresh();
	void Option(const FString& Label,int32 Action,UObject* Subject=nullptr,FName RecordId=NAME_None);
};
