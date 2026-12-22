#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Class.h"
#include "Templates/SubclassOf.h"
#include "InputCoreTypes.h"
#include "Layout/ArrangedWidget.h"
#include "Layout/Visibility.h"
#include "Widgets/SWidget.h"
#include "Components/MeshComponent.h"
#include "Blueprint/UserWidget.h"
class FHittestGrid; class FWidget3DHitTester; class FWidgetRenderer; class SViewport; class SVirtualWindow; class SWindow; class UBodySetup; class ULocalPlayer; class UMaterialInstanceDynamic; class UMaterialInterface; class UTextureRenderTarget2D; class UUserWidget; struct FWidgetAndPointer;
enum class EWidgetSpace : uint8 { World, Screen };
enum class EWidgetTimingPolicy : uint8 { RealTime, GameTime };
enum class EWidgetBlendMode : uint8 { Opaque, Masked, Transparent };
enum class EWidgetGeometryMode : uint8 { Plane, Cylinder };
enum class EWindowVisibility : uint8 { Visible, SelfHitTestInvisible };
enum class ETickMode : uint8 { Disabled, Enabled, Automatic };
class UWidgetComponent : public UMeshComponent
{
	public:
		DECLARE_MULTICAST_DELEGATE_OneParam(FOnMaterialInstanceUpdated, UMaterialInstanceDynamic*); // argument list from memory
	UE_STUB_CLASS(UWidgetComponent, UMeshComponent)
	UWidgetComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	FOnMaterialInstanceUpdated OnMaterialInstanceUpdated;
	EWidgetBlendMode GetBlendMode() const; UFUNCTION() FVector2D GetCurrentDrawSize() const; UFUNCTION() double GetCylinderArcAngle() const; TTuple<FVector, FVector2D> GetCylinderHitLocation(FVector WorldHitLocation, FVector WorldHitDirection) const; UFUNCTION() bool GetDrawAtDesiredSize() const; UFUNCTION() FVector2D GetDrawSize() const; bool GetEditTimeUsable() const;
	UFUNCTION() EWidgetGeometryMode GetGeometryMode() const; FVector2D GetLastLocalHitLocation() const; virtual void GetLocalHitLocation(FVector WorldHitLocation, FVector2D& OutLocalHitLocation) const; UFUNCTION() bool GetManuallyRedraw() const; UFUNCTION() UMaterialInstanceDynamic* GetMaterialInstance() const; UFUNCTION() ULocalPlayer* GetOwnerPlayer() const; UFUNCTION() FVector2D GetPivot() const;
	bool GetReceiveHardwareInput() const; UFUNCTION() float GetRedrawTime() const; UFUNCTION() UTextureRenderTarget2D* GetRenderTarget() const; const TSharedPtr<SWidget>& GetSlateWidget() const; TSharedPtr<SWindow> GetSlateWindow() const; UFUNCTION() bool GetTickWhenOffscreen() const; UFUNCTION() bool GetTwoSided() const; UFUNCTION() UUserWidget* GetUserWidgetObject() const; TSharedPtr<SWindow> GetVirtualWindow() const;
	UFUNCTION() virtual UUserWidget* GetWidget() const; TSubclassOf<UUserWidget> GetWidgetClass() const; UFUNCTION() EWidgetSpace GetWidgetSpace() const; UFUNCTION() bool GetWindowFocusable() const; UFUNCTION() EWindowVisibility GetWindowVisiblility() const; virtual void InitWidget(); UFUNCTION() bool IsWidgetVisible() const;
	virtual FVector2D ModifyProjectedLocalPosition(const FGeometry& ViewportGeometry, const FVector2D& LocalPosition); void OnWorldUserEntered(int32 SlateUserIndex); virtual void ReleaseResources(); UFUNCTION() virtual void RequestRedraw(); UFUNCTION() virtual void RequestRenderUpdate(); UFUNCTION() void SetBackgroundColor(const FLinearColor NewBackgroundColor); void SetBlendMode(const EWidgetBlendMode NewBlendMode);
	UFUNCTION() void SetCylinderArcAngle(const double InCylinderArcAngle); UFUNCTION() void SetDrawAtDesiredSize(bool bInDrawAtDesiredSize); UFUNCTION() void SetDrawSize(FVector2D Size); void SetEditTimeUsable(bool Value); UFUNCTION() void SetGeometryMode(EWidgetGeometryMode InGeometryMode); void SetInitialLayerZOrder(int32 NewLayerZOrder); void SetInitialSharedLayerName(FName NewSharedLayerName);
	UFUNCTION() void SetManuallyRedraw(bool bUseManualRedraw); void SetOpacityFromTexture(const float NewOpacityFromTexture); UFUNCTION() void SetOwnerPlayer(ULocalPlayer* LocalPlayer); UFUNCTION() void SetPivot(const FVector2D& InPivot); UFUNCTION() void SetRedrawTime(float InRedrawTime); virtual void SetSlateWidget(const TSharedPtr<SWidget>& InSlateWidget); UFUNCTION() void SetTickMode(ETickMode InTickMode);
	UFUNCTION() void SetTickWhenOffscreen(const bool bWantTickWhenOffscreen); UFUNCTION() void SetTintColorAndOpacity(const FLinearColor NewTintColorAndOpacity); UFUNCTION() void SetTwoSided(const bool bWantTwoSided); UFUNCTION() virtual void SetWidget(UUserWidget* Widget); void SetWidgetClass(TSubclassOf<UUserWidget> InWidgetClass); UFUNCTION() void SetWidgetSpace(EWidgetSpace NewSpace);
	UFUNCTION() void SetWindowFocusable(bool bInWindowFocusable); UFUNCTION() void SetWindowVisibility(EWindowVisibility InVisibility); void UpdateBodySetup(bool bDrawSizeChanged); void UpdateMaterialInstanceParameters(); virtual void UpdateRenderTarget(FIntPoint DesiredRenderTargetSize); virtual void UpdateWidget(); virtual FPrimitiveSceneProxy* CreateSceneProxy() override;
	virtual FCollisionShape GetCollisionShape(float Inflation) const override; virtual UMaterialInterface* GetMaterial(int32 MaterialIndex) const override; virtual int32 GetNumMaterials() const override; virtual void GetUsedMaterials(TArray<UMaterialInterface*>& OutMaterials, bool bGetDebugMaterials) const override; virtual void SetMaterial(int32 ElementIndex, UMaterialInterface* Material) override;
	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override; virtual void BeginPlay() override; virtual void DestroyComponent(bool bPromoteChildren) override; virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override; virtual void OnRegister() override; virtual void OnUnregister() override;
	virtual void TickComponent(float DeltaTime, enum ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override; virtual void PostLoad() override; virtual void Serialize(FArchive& Ar) override; static EVisibility ConvertWindowVisibilityToVisibility(EWindowVisibility visibility); TArray<FWidgetAndPointer> GetHitWidgetPath(FVector WorldHitLocation, bool bIgnoreEnabledStatus, float CursorRadius = 0.0f);
	TArray<FWidgetAndPointer> GetHitWidgetPath(FVector2D WidgetSpaceHitCoordinate, bool bIgnoreEnabledStatus, float CursorRadius = 0.0f);
#if WITH_EDITOR
	virtual bool CanEditChange(const FProperty* InProperty) const override; virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
protected:
	TWeakPtr<SWidget> CurrentSlateWidget; TSharedPtr<SWidget> SlateWidget; UPROPERTY() TObjectPtr<UUserWidget> Widget;
	bool CanReceiveHardwareInput() const; double ComputeComponentWidth() const; virtual void DrawWidgetToRenderTarget(float DeltaTime); double GetCurrentTime() const; void OnLevelRemovedFromWorld(ULevel* InLevel, UWorld* InWorld); void RegisterHitTesterWithViewport(TSharedPtr<SViewport> ViewportWidget); void RegisterWindow(); void RemoveWidgetFromScreen(); virtual bool ShouldDrawWidget() const;
	void UnregisterHitTesterWithViewport(TSharedPtr<SViewport> ViewportWidget); void UnregisterWindow(); void UpdateMaterialInstance(); virtual void OnHiddenInGameChanged() override; UPROPERTY() EWidgetSpace Space; UPROPERTY() EWidgetTimingPolicy TimingPolicy; UPROPERTY() TSubclassOf<UUserWidget> WidgetClass; UPROPERTY() FIntPoint DrawSize; UPROPERTY() FIntPoint CurrentDrawSize; UPROPERTY() bool bManuallyRedraw;
	UPROPERTY() bool bRedrawRequested; UPROPERTY() bool bUseInvalidationInWorldSpace; UPROPERTY() bool bDrawAtDesiredSize; UPROPERTY() bool bReceiveHardwareInput; UPROPERTY() bool bWindowFocusable; UPROPERTY() bool bApplyGammaCorrection; UPROPERTY() bool bIsTwoSided; UPROPERTY() bool TickWhenOffscreen; UPROPERTY() bool bAddedToScreen; UPROPERTY() bool bEditTimeUsable; UPROPERTY() float RedrawTime;
	UPROPERTY() float OpacityFromTexture; UPROPERTY() float CylinderArcAngle; UPROPERTY() FVector2D Pivot; UPROPERTY() EWindowVisibility WindowVisibility; UPROPERTY() TObjectPtr<ULocalPlayer> OwnerPlayer; UPROPERTY() FLinearColor BackgroundColor; UPROPERTY() FLinearColor TintColorAndOpacity; UPROPERTY() EWidgetBlendMode BlendMode; UPROPERTY() TObjectPtr<UBodySetup> BodySetup;
	UPROPERTY() TObjectPtr<UMaterialInterface> TranslucentMaterial; UPROPERTY() TObjectPtr<UMaterialInterface> TranslucentMaterial_OneSided; UPROPERTY() TObjectPtr<UMaterialInterface> OpaqueMaterial; UPROPERTY() TObjectPtr<UMaterialInterface> OpaqueMaterial_OneSided; UPROPERTY() TObjectPtr<UMaterialInterface> MaskedMaterial; UPROPERTY() TObjectPtr<UMaterialInterface> MaskedMaterial_OneSided;
	UPROPERTY() TObjectPtr<UTextureRenderTarget2D> RenderTarget; UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MaterialInstance; UPROPERTY() FName SharedLayerName; UPROPERTY() int32 LayerZOrder; UPROPERTY() EWidgetGeometryMode GeometryMode; UPROPERTY() ETickMode TickMode; double LastWidgetRenderTime; TSharedPtr<SVirtualWindow> SlateWindow; FVector2D LastLocalHitLocation;
	static TSharedPtr<FWidget3DHitTester> WidgetHitTester; FWidgetRenderer* WidgetRenderer;
private:
	bool bOnWidgetVisibilityChangedRegistered; bool bRenderCleared; TSet<int32> UsersEnteredWorldWidget;
};
