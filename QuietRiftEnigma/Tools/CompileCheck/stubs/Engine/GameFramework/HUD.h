#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/UObjectGlobals.h"
#include "InputCoreTypes.h"
#include "Templates/SubclassOf.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/EngineTypes.h"
#include "GameFramework/Actor.h"
#include "GameFramework/HUDHitBox.h"
#include "GameFramework/DebugTextInfo.h"
class AHUD; class APawn; class APlayerController; class FCanvas; class FDebugDisplayInfo; class UCanvas; class UFont; class UMaterialInterface; class UTexture;
DECLARE_MULTICAST_DELEGATE_FiveParams(FOnShowDebugInfo, AHUD*, UCanvas*, const FDebugDisplayInfo&, float&, float&) DECLARE_MULTICAST_DELEGATE_TwoParams(FOnHUDPostRender, AHUD*, UCanvas*)
class AHUD : public AActor
{
	UE_STUB_CLASS(AHUD, AActor) AHUD(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); static FOnShowDebugInfo OnShowDebugInfo; static FOnHUDPostRender OnHUDPostRender;
	UPROPERTY() uint8 bEnableDebugTextShadow:1; UPROPERTY() uint8 bLostFocusPaused:1; UPROPERTY() uint8 bShowDebugInfo:1; UPROPERTY() uint8 bShowHitBoxDebugInfo:1; UPROPERTY() uint8 bShowHUD:1; UPROPERTY() uint8 bShowOverlays:1; UPROPERTY() int32 CurrentTargetIndex; UPROPERTY() TArray<FName> DebugDisplay; TSet<FName> HitBoxesOver; TArray<FHUDHitBox*> HitBoxHits; TArray<FHUDHitBox> HitBoxMap; float LastHUDRenderTime;
	UPROPERTY() TObjectPtr<APlayerController> PlayerOwner; TArray<TObjectPtr<AActor>> PostRenderedActors; float RenderDelta; UPROPERTY() TArray<FName> ToggledDebugCategories;
private:
	uint8 bShowDebugForReticleTarget:1;
protected:
	UPROPERTY() TObjectPtr<UCanvas> Canvas; UPROPERTY() TObjectPtr<UCanvas> DebugCanvas; UPROPERTY() TArray<struct FDebugTextInfo> DebugTextList; UPROPERTY() TSubclassOf<AActor> ShowDebugTargetDesiredClass; UPROPERTY() TObjectPtr<AActor> ShowDebugTargetActor;
public:
	template<typename ClassFilter> bool GetActorsInSelectionRectangle(const FVector2D& FirstPoint, const FVector2D& SecondPoint, TArray<ClassFilter*>& OutActors, bool bIncludeNonCollidingComponents = true, bool bActorMustBeFullyEnclosed = false);
	static void AddActorToDebugList(AActor* InActor, TArray<AActor*>& InOutList, UWorld* InWorld); static void AddComponentOwnerToDebugList(UActorComponent* InComponent, TArray<AActor*>& InOutList, UWorld* InWorld);
	UFUNCTION() void AddDebugText(const FString& DebugText, AActor* SrcActor = nullptr, float Duration = 0, FVector Offset = FVector(ForceInit), FVector DesiredOffset = FVector(ForceInit), FColor TextColor = FColor(ForceInit), bool bSkipOverwriteCheck = false, bool bAbsoluteLocation = false, bool bKeepAttachedToActor = false, UFont* InFont = nullptr, float FontScale = 1.0, bool bDrawShadow = false);
	UFUNCTION() void AddHitBox(FVector2D Position, FVector2D Size, FName InName, bool bConsumesInput, int32 Priority = 0); virtual void AddPostRenderedActor(AActor* A); bool AnyCurrentHitBoxHits() const; UFUNCTION() void Deproject(float ScreenX, float ScreenY, FVector& WorldPosition, FVector& WorldDirection) const; void Draw2DLine(int32 X1, int32 Y1, int32 X2, int32 Y2, FColor LineColor);
	void Draw3DLine(FVector Start, FVector End, FColor LineColor); virtual void DrawActorOverlays(FVector Viewpoint, FRotator ViewRotation); void DrawDebugTextList(); virtual void DrawHUD(); UFUNCTION() void DrawLine(float StartScreenX, float StartScreenY, float EndScreenX, float EndScreenY, FLinearColor LineColor, float LineThickness = 0.f);
	UFUNCTION() void DrawMaterial(UMaterialInterface* Material, float ScreenX, float ScreenY, float ScreenW, float ScreenH, float MaterialU, float MaterialV, float MaterialUWidth, float MaterialVHeight, float Scale = 1.f, bool bScalePosition = false, float Rotation = 0.f, FVector2D RotPivot = FVector2D::ZeroVector);
	UFUNCTION() void DrawMaterialSimple(UMaterialInterface* Material, float ScreenX, float ScreenY, float ScreenW, float ScreenH, float Scale = 1.f, bool bScalePosition = false);
	UFUNCTION() void DrawMaterialTriangle(UMaterialInterface* Material, FVector2D V0_Pos, FVector2D V1_Pos, FVector2D V2_Pos, FVector2D V0_UV, FVector2D V1_UV, FVector2D V2_UV, FLinearColor V0_Color = FLinearColor::White, FLinearColor V1_Color = FLinearColor::White, FLinearColor V2_Color = FLinearColor::White); UFUNCTION() void DrawRect(FLinearColor RectColor, float ScreenX, float ScreenY, float ScreenW, float ScreenH);
	virtual void DrawSafeZoneOverlay(); UFUNCTION() void DrawText(const FString& Text, FLinearColor TextColor, float ScreenX, float ScreenY, UFont* Font = nullptr, float Scale = 1.f, bool bScalePosition = false);
	UFUNCTION() void DrawTexture(UTexture* Texture, float ScreenX, float ScreenY, float ScreenW, float ScreenH, float TextureU, float TextureV, float TextureUWidth, float TextureVHeight, FLinearColor TintColor = FLinearColor::White, EBlendMode BlendMode = BLEND_Translucent, float Scale = 1.f, bool bScalePosition = false, float Rotation = 0.f, FVector2D RotPivot = FVector2D::ZeroVector);
	UFUNCTION() void DrawTextureSimple(UTexture* Texture, float ScreenX, float ScreenY, float Scale = 1.f, bool bScalePosition = false); UFUNCTION() void GetActorsInSelectionRectangle(TSubclassOf<AActor> ClassFilter, const FVector2D& FirstPoint, const FVector2D& SecondPoint, TArray<AActor*>& OutActors, bool bIncludeNonCollidingComponents = true, bool bActorMustBeFullyEnclosed = false);
	virtual AActor* GetCurrentDebugTargetActor(); virtual void GetDebugActorList(TArray<AActor*>& InOutList); virtual UFont* GetFontFromSizeIndex(int32 FontSizeIndex) const; const FHUDHitBox* GetHitBoxAtCoordinates(FVector2D InHitLocation, bool bConsumingInput = false) const; void GetHitBoxesAtCoordinates(FVector2D InHitLocation, TArray<const FHUDHitBox*>& OutHitBoxes) const;
	const FHUDHitBox* GetHitBoxWithName(const FName InName) const; UFUNCTION() APawn* GetOwningPawn() const; UFUNCTION() APlayerController* GetOwningPlayerController() const; UFUNCTION() void GetTextSize(const FString& Text, float& OutWidth, float& OutHeight, UFont* Font = nullptr, float Scale = 1.f) const; virtual void HandleBugScreenShot(); UFUNCTION() virtual void NextDebugTarget();
	virtual void NotifyBindPostProcessEffects(); virtual void NotifyHitBoxBeginCursorOver(FName BoxName); virtual void NotifyHitBoxClick(FName BoxName); virtual void NotifyHitBoxEndCursorOver(FName BoxName); virtual void NotifyHitBoxRelease(FName BoxName); virtual void OnLostFocusPause(bool bEnable); virtual void PostRender(); UFUNCTION() virtual void PreviousDebugTarget();
	UFUNCTION() FVector Project(FVector Location, bool bClampToZeroPlane = true) const; UFUNCTION(BlueprintImplementableEvent) void ReceiveDrawHUD(int32 SizeX, int32 SizeY); UFUNCTION(BlueprintImplementableEvent) void ReceiveHitBoxBeginCursorOver(const FName BoxName); UFUNCTION(BlueprintImplementableEvent) void ReceiveHitBoxClick(const FName BoxName);
	UFUNCTION(BlueprintImplementableEvent) void ReceiveHitBoxEndCursorOver(const FName BoxName); UFUNCTION(BlueprintImplementableEvent) void ReceiveHitBoxRelease(const FName BoxName); UFUNCTION() void RemoveAllDebugStrings(); UFUNCTION() void RemoveDebugText(AActor* SrcActor, bool bLeaveDurationText = false); virtual void RemovePostRenderedActor(AActor* A); void RenderHitBoxes(FCanvas* InCanvas);
	void SetCanvas(UCanvas* InCanvas, UCanvas* InDebugCanvas); virtual bool ShouldDisplayDebug(const FName& DebugType) const; UFUNCTION() virtual void ShowDebug(FName DebugType = NAME_None); UFUNCTION() void ShowDebugForReticleTargetToggle(TSubclassOf<AActor> DesiredClass); virtual void ShowDebugInfo(float& YL, float& YPos); UFUNCTION() void ShowDebugToggleSubCategory(FName Category); UFUNCTION() virtual void ShowHUD();
	bool UpdateAndDispatchHitBoxClickEvents(const FVector2D ClickLocation, const EInputEvent InEventType); void UpdateHitBoxCandidates(TArray<FVector2D> InContactPoints); virtual void PostInitializeComponents() override;
protected:
	bool IsCanvasValid_WarnIfNot() const;
};
