#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
class AActor; class FTimerManager; class FViewport; class UActorComponent; class UModel; class UPrimitiveComponent; class USelection; class UTransactor;
// Only the calls an editor tool is likely to make are declared; the page lists many more.
class UEditorEngine : public UEngine
{
	UE_STUB_CLASS(UEditorEngine, UEngine)
	UEditorEngine(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	uint32 bIsSimulatingInEditor:1; UPROPERTY() TObjectPtr<class UWorld> EditorWorld; UPROPERTY() TObjectPtr<class UWorld> PlayWorld; int32 PlayWorldDestination; UPROPERTY() TObjectPtr<class UModel> TempModel; UPROPERTY() TObjectPtr<class UTransactor> Trans; FString UserEditedPlayWorldURL; FString UserOpenedFile;
	virtual AActor* AddActor(ULevel* InLevel, UClass* Class, const FTransform& Transform, bool bSilent = false, EObjectFlags ObjectFlags = RF_Transactional, bool bSelectActor = true); int32 BeginTransaction(const FText& Description); void CancelRequestPlaySession(); void CreateNewMapForEditing(bool bPromptUserToSave, bool bIsPartitionedWorld); void EditObject(UObject* ObjectToEdit); void EditorUpdateComponents();
	virtual void EndPlayMap(); FViewport* GetActiveViewport() const; FWorldContext& GetEditorWorldContext(bool bEnsureIsGWorld = false); FViewport* GetPIEViewport(); FWorldContext* GetPIEWorldContext(int32 WorldPIEInstance = 0); virtual FVector GetPivotLocation(); int32 GetSelectedActorCount() const; USelection* GetSelectedActors() const; USelection* GetSelectedComponents() const; USelection* GetSelectedObjects() const;
	TSharedRef<class FTimerManager> GetTimerManager(); virtual bool IsPackageOKToSave(UPackage* InPackage, const FString& InFilename, FOutputDevice* Error); bool IsPlayingSessionInEditor() const; bool IsPlaySessionInProgress() const; bool IsPlaySessionRequestQueued() const; bool IsSimulateInEditorInProgress() const; bool IsSimulatingInEditor() const; bool IsTransactionActive() const;
	void MoveViewportCamerasToActor(const TArray<AActor*>& Actors, const TArray<UPrimitiveComponent*>& Components, bool bActiveViewportOnly); void MoveViewportCamerasToActor(AActor& Actor, bool bActiveViewportOnly); void MoveViewportCamerasToActor(const TArray<AActor*>& Actors, bool bActiveViewportOnly); virtual void NoteSelectionChange(bool bNotify = true); bool RedoTransaction();
	void RedrawAllViewports(bool bInvalidateHitProxies = true); virtual void RedrawLevelEditingViewports(bool bInvalidateHitProxies = true); void RequestEndPlayMap(); void ResetTransaction(const FText& Reason); virtual void SelectActor(AActor* Actor, bool bInSelected, bool bNotify, bool bSelectEvenIfHidden = false, bool bForceRefresh = false);
	virtual void SelectComponent(UActorComponent* Component, bool bInSelected, bool bNotify, bool bSelectEvenIfHidden = false); virtual void SelectNone(bool bNoteSelectionChange, bool bDeselectBSPSurfs, bool WarnAboutManyActors = true); virtual void SetPivot(FVector NewPivot, bool bSnapPivotToGrid, bool bIgnoreAxis, bool bAssignPivot); bool ShouldEndPlayMap();
	void SyncBrowserToObjects(const TArray<struct FAssetData>& InAssetsToSync, bool bFocusContentBrowser); void SyncBrowserToObjects(const TArray<UObject*>& InObjectsToSync, bool bFocusContentBrowser); bool UndoTransaction(bool bCanRedo = true);
};
