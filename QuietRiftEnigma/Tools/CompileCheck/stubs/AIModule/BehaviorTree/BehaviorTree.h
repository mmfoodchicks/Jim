#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "BehaviorTree/BlackboardAssetProvider.h"
class UBlackboardData; class UBTCompositeNode; class UBTDecorator; class UEdGraph; struct FBTDecoratorLogic; struct FEditedDocumentInfo;
class UBehaviorTree : public UObject, public IBlackboardAssetProvider
{
	UE_STUB_CLASS(UBehaviorTree, UObject)
	UBehaviorTree(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() TObjectPtr<UBlackboardData> BlackboardAsset; uint16 InstanceMemorySize; TArray<FBTDecoratorLogic> RootDecoratorOps; UPROPERTY() TArray<TObjectPtr<UBTDecorator>> RootDecorators; UPROPERTY() TObjectPtr<UBTCompositeNode> RootNode;
	virtual UBlackboardData* GetBlackboardAsset() const override;
#if WITH_EDITOR
	UPROPERTY() TObjectPtr<class UEdGraph> BTGraph; TArray<FEditedDocumentInfo> LastEditedDocuments;
#endif
};
