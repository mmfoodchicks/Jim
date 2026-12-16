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
	UFUNCTION() void Press();
};

// Only opened at a physical station on the authority's local controller.
UCLASS()
class QUIETRIFTENIGMA_API UQRSettlementWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	UQRSettlementWidget(const FObjectInitializer& Init);
	void OpenAt(AActor* InSite);
	void Execute(int32 Action,UObject* Subject,const FString& Offer);
	UFUNCTION() void Close();
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& Geometry,float DeltaTime) override;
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
	bool Accessible() const;
	void Refresh();
	void Option(const FString& Label,int32 Action,UObject* Subject=nullptr);
};
