#pragma once
#include "CoreMinimal.h"
#include "Layout/Clipping.h"
#include "Rendering/DrawElementCoreTypes.h"
#include "Rendering/DrawElementTypes.h"
#include "Rendering/RenderingCommon.h"
#include "Widgets/WidgetPixelSnapping.h"
class FReferenceCollector; class FSlateBatchData; class FSlateCachedElementData; class FSlateCachedElementList; struct FSlateCachedElementsHandle; class FSlateDrawElementMap; class SWidget; class SWindow; class FSlateRect;
class FSlateWindowElementList : public FNoncopyable
{
	public:
		struct FDeferredPaint; struct FWidgetDrawElementState;
public:
	explicit FSlateWindowElementList(const TSharedPtr<SWindow>& InPaintWindow); ~FSlateWindowElementList();
	void AddReferencedObjects(FReferenceCollector& Collector); FSlateDrawElement& AddUninitializedLookup(EElementType InElementType); void BeginDeferredGroup(); void EndDeferredGroup(); FSlateBatchData& GetBatchData(); FSlateBatchData& GetBatchDataHDR(); int32 GetClippingIndex() const; FSlateClippingManager& GetClippingManager(); const FSlateClippingManager& GetClippingManager() const; int32 GetClippingStackDepth() const;
	TOptional<FSlateClippingState> GetClippingState() const; TArrayView<FSlateCachedElementList* const> GetCurrentCachedElementWithNewData() const; TArray<TSharedPtr<FDeferredPaint>> GetDeferredPaintList() const; bool GetIsInGameLayer() const; SWindow* GetPaintWindow() const; EWidgetPixelSnapping GetPixelSnappingMethod() const; SWindow* GetRenderWindow() const; const FSlateDrawElementMap& GetUncachedDrawElements() const;
	UE::Slate::FDeprecateVector2DResult GetWindowSize() const; int32 PaintDeferred(int32 LayerId, const FSlateRect& MyCullingRect); void PopCachedElementData(); void PopClip(); void PopClipToStackIndex(int32 Index); FSlateCachedElementsHandle PopPaintingWidget(const SWidget& CurrentWidget); void PopPixelSnappingMethod(); void PushCachedElementData(FSlateCachedElementData& CachedElementData);
	int32 PushClip(const FSlateClippingZone& InClipZone); void PushPaintingWidget(const SWidget& CurrentWidget, int32 StartingLayerId, FSlateCachedElementsHandle& CurrentCacheHandle); int32 PushPixelSnappingMethod(EWidgetPixelSnapping InPixelSnappingMethod); void QueueDeferredPainting(const FDeferredPaint& InDeferredPaint); void ResetElementList(); void SetIsInGameLayer(bool bInGameLayer);
	void SetRenderTargetWindow(SWindow* InRenderTargetWindow); bool ShouldResolveDeferred() const;
private:
	bool bIsInGameLayer; bool bNeedsDeferredResolve; TArray<FSlateCachedElementData*, TInlineAllocator<4>> CachedElementDataList; TArray<int32, TInlineAllocator<4>> CachedElementDataListStack; TArray<TSharedPtr<FDeferredPaint>> DeferredPaintList; TArray<EWidgetPixelSnapping, TInlineAllocator<4>> PixelSnappingMethodStack; SWindow* RawPaintWindow; SWindow* RenderTargetWindow; TArray<int32> ResolveToDeferredIndex;
	TWeakPtr<SWindow> WeakPaintWindow; FVector2f WindowSize;
};
