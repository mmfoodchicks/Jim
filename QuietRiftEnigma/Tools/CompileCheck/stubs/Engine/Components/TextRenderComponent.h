#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Components/PrimitiveComponent.h"
class FPrimitiveSceneProxy; class UFont; class UMaterialInterface;
enum EHorizTextAligment : int { EHTA_Left, EHTA_Center, EHTA_Right };
enum EVerticalTextAligment : int { EVRTA_TextTop, EVRTA_TextCenter, EVRTA_TextBottom, EVRTA_QuadTop };
class UTextRenderComponent : public UPrimitiveComponent
{
	UE_STUB_CLASS(UTextRenderComponent, UPrimitiveComponent) UTextRenderComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() uint32 bAlwaysRenderAsText:1; UPROPERTY() TObjectPtr<UFont> Font; UPROPERTY() TEnumAsByte<EHorizTextAligment> HorizontalAlignment; UPROPERTY() float HorizSpacingAdjust; float InvDefaultSize; UPROPERTY() FText Text; UPROPERTY() TObjectPtr<UMaterialInterface> TextMaterial; UPROPERTY() FColor TextRenderColor;
	UPROPERTY() TEnumAsByte<EVerticalTextAligment> VerticalAlignment; UPROPERTY() float VertSpacingAdjust; UPROPERTY() float WorldSize; UPROPERTY() float XScale; UPROPERTY() float YScale;
public:
	static void InitializeMIDCache(); static void ShutdownMIDCache(); UFUNCTION() FVector GetTextLocalSize() const; UFUNCTION() FVector GetTextWorldSize() const; UFUNCTION() void K2_SetText(const FText& Value); UFUNCTION() void SetFont(UFont* Value); UFUNCTION() void SetHorizontalAlignment(EHorizTextAligment Value); UFUNCTION() void SetHorizSpacingAdjust(float Value); void SetText(const FText& Value);
	UFUNCTION() void SetTextMaterial(UMaterialInterface* Material); UFUNCTION() void SetTextRenderColor(FColor Value); UFUNCTION() void SetVerticalAlignment(EVerticalTextAligment Value); UFUNCTION() void SetVertSpacingAdjust(float Value); UFUNCTION() void SetWorldSize(float Value); UFUNCTION() void SetXScale(float Value); UFUNCTION() void SetYScale(float Value); virtual FPrimitiveSceneProxy* CreateSceneProxy() override;
	virtual UMaterialInterface* GetMaterial(int32 ElementIndex) const override; virtual int32 GetNumMaterials() const override; virtual FMatrix GetRenderMatrix() const override; virtual void GetUsedMaterials(TArray<UMaterialInterface*>& OutMaterials, bool bGetDebugMaterials = false) const override; virtual void SetMaterial(int32 ElementIndex, UMaterialInterface* Material) override;
	virtual bool ShouldRecreateProxyOnUpdateTransform() const override; virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override; virtual void UpdateBounds() override; virtual void PrecachePSOs() override; virtual bool RequiresGameThreadEndOfFrameUpdates() const override; virtual void PostLoad() override;
#if WITH_EDITOR
	virtual bool GetMaterialPropertyPath(int32 ElementIndex, UObject*& OutOwner, FString& OutPropertyPath, FProperty*& OutProperty) override;
#endif
};
