#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Templates/SubclassOf.h"
#include "Engine/TextureRenderTarget2D.h"
class UCanvas; class UCanvasRenderTarget2D;
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnCanvasRenderTargetUpdate, UCanvas*, Canvas, int32, Width, int32, Height);
class UCanvasRenderTarget2D : public UTextureRenderTarget2D
{
	UE_STUB_CLASS(UCanvasRenderTarget2D, UTextureRenderTarget2D)
	UCanvasRenderTarget2D(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() FOnCanvasRenderTargetUpdate OnCanvasRenderTargetUpdate;
	UFUNCTION() static UCanvasRenderTarget2D* CreateCanvasRenderTarget2D(UObject* WorldContextObject, TSubclassOf<UCanvasRenderTarget2D> CanvasRenderTarget2DClass, int32 Width = 1024, int32 Height = 1024);
	void FastUpdateResource(); UFUNCTION() void GetSize(int32& Width, int32& Height); virtual UWorld* GetWorld() const; UFUNCTION(BlueprintImplementableEvent) void ReceiveUpdate(UCanvas* Canvas, int32 Width, int32 Height);
	UFUNCTION() void SetSampleCount(ETextureRenderTargetSampleCount InSampleCount); void SetShouldClearRenderTargetOnReceiveUpdate(bool bInShouldClearRenderTargetOnReceiveUpdate); bool ShouldClearRenderTargetOnReceiveUpdate() const;
	UFUNCTION() virtual ETextureRenderTargetSampleCount GetSampleCount() const; UFUNCTION() virtual void UpdateResource();
protected:
	void OnSampleCountChanged(); void RepaintCanvas();
};
