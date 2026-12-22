#pragma once
#include "CoreMinimal.h"
#include "Layout/SlateRect.h"
#include "Rendering/DrawElements.h"
#include "Engine/TextureDefines.h"
#include "RenderDeferredCleanup.h"
#include "Widgets/SWidget.h"
class FHittestGrid; class FPaintArgs; class FRenderTarget; class ISlate3DRenderer; class SVirtualWindow; class SWindow; class UTextureRenderTarget2D; struct FSlateInvalidationContext; class FSlateInvalidationRoot;
class FWidgetRenderer : public FDeferredCleanupInterface
{
public:
	FWidgetRenderer(bool bUseGammaCorrection = false, bool bInClearTarget = true); ~FWidgetRenderer();
	FVector2D ViewOffset;
	bool DrawInvalidationRoot(TSharedRef<SVirtualWindow>& VirtualWindow, UTextureRenderTarget2D* RenderTarget, FPaintArgs PaintArgs, float DrawScale, FVector2D DrawSize, bool bDeferRenderTargetUpdate = false);
	bool DrawInvalidationRoot(TSharedRef<SVirtualWindow>& VirtualWindow, UTextureRenderTarget2D* RenderTarget, FSlateInvalidationRoot& Root, const FSlateInvalidationContext& Context, bool bDeferRenderTargetUpdate = false); UTextureRenderTarget2D* DrawWidget(const TSharedRef<SWidget>& Widget, FVector2D DrawSize);
	void DrawWidget(UTextureRenderTarget2D* RenderTarget, const TSharedRef<SWidget>& Widget, float Scale, FVector2D DrawSize, float DeltaTime, bool bDeferRenderTargetUpdate = false); void DrawWidget(FRenderTarget* RenderTarget, const TSharedRef<SWidget>& Widget, float Scale, FVector2D DrawSize, float DeltaTime, bool bDeferRenderTargetUpdate = false);
	void DrawWidget(UTextureRenderTarget2D* RenderTarget, const TSharedRef<SWidget>& Widget, FVector2D DrawSize, float DeltaTime, bool bDeferRenderTargetUpdate = false); void DrawWidget(FRenderTarget* RenderTarget, const TSharedRef<SWidget>& Widget, FVector2D DrawSize, float DeltaTime, bool bDeferRenderTargetUpdate = false);
	void DrawWindow(UTextureRenderTarget2D* RenderTarget, FHittestGrid& HitTestGrid, TSharedRef<SWindow> Window, FGeometry WindowGeometry, FSlateRect WindowClipRect, float DeltaTime, bool bDeferRenderTargetUpdate = false);
	void DrawWindow(FRenderTarget* RenderTarget, FHittestGrid& HitTestGrid, TSharedRef<SWindow> Window, FGeometry WindowGeometry, FSlateRect WindowClipRect, float DeltaTime, bool bDeferRenderTargetUpdate = false); void DrawWindow(UTextureRenderTarget2D* RenderTarget, FHittestGrid& HitTestGrid, TSharedRef<SWindow> Window, float Scale, FVector2D DrawSize, float DeltaTime, bool bDeferRenderTargetUpdate = false);
	void DrawWindow(FRenderTarget* RenderTarget, FHittestGrid& HitTestGrid, TSharedRef<SWindow> Window, float Scale, FVector2D DrawSize, float DeltaTime, bool bDeferRenderTargetUpdate = false); void DrawWindow(const FPaintArgs& PaintArgs, UTextureRenderTarget2D* RenderTarget, TSharedRef<SWindow> Window, FGeometry WindowGeometry, FSlateRect WindowClipRect, float DeltaTime, bool bDeferRenderTargetUpdate = false);
	void DrawWindow(const FPaintArgs& PaintArgs, FRenderTarget* RenderTarget, TSharedRef<SWindow> Window, FGeometry WindowGeometry, FSlateRect WindowClipRect, float DeltaTime, bool bDeferRenderTargetUpdate = false); bool GetClearHitTestGrid() const; bool GetIsPrepassNeeded() const; ISlate3DRenderer* GetSlateRenderer(); bool GetUseGammaCorrection() const;
	void SetApplyColorDeficiencyCorrection(bool bInApplyColorCorrection); void SetClearHitTestGrid(bool bInClearHitTestGrid); void SetIsPrepassNeeded(bool bInPrepassNeeded); void SetShouldClearTarget(bool bShouldClear); void SetUseGammaCorrection(bool bInUseGammaSpace); static UTextureRenderTarget2D* CreateTargetFor(FVector2D DrawSize, TextureFilter InFilter, bool bUseGammaCorrection);
private:
	bool bClearHitTestGrid; bool bClearTarget; bool bPrepassNeeded; bool bUseGammaSpace; TSharedPtr<ISlate3DRenderer, ESPMode::ThreadSafe> Renderer;
};
