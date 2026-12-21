#pragma once
#include "QRHarvestableBase.h"
#include "QRGameplayTags.h"

// Shared by F gathering (QRCharacter.cpp) and tool swings
// (QRCharacterTools.cpp). Inline so a unity build sees one definition.

// Whole tags, never a substring: "Tool.Pickaxe" contains "axe", which made
// every rock count as a tree.
inline bool QRIsAxeTag(const FGameplayTag& ToolTag)
{
	return ToolTag == FGameplayTag(QRGameplayTags::Tool_Axe) ||
		ToolTag == FGameplayTag(QRGameplayTags::Tool_HeavyAxe);
}

// A tree: something on it needs an axe (logs).
inline bool QRIsTreeNode(const AQRHarvestableBase* Node)
{
	if (!Node) return false;
	for (const FQRHarvestYield& Y : Node->HarvestYields)
	{
		if (QRIsAxeTag(Y.RequiredToolTag)) return true;
	}
	return false;
}

// Bark, resin, flecks and long fiber come off a tree with a cutting edge
// (a knapped stone flake will do), not fingernails; logs take an axe.
// Only loose sticks stay bare-hand. Idempotent; runs on first touch.
inline void QRGateTreeYields(AQRHarvestableBase* Node)
{
	if (!Node) return;
	const FGameplayTag Knife(QRGameplayTags::Tool_Knife);
	for (FQRHarvestYield& Y : Node->HarvestYields)
	{
		if (Y.RequiredToolTag.IsValid()) continue;
		const FString Id = Y.ItemId.ToString();
		if (Id.Contains(TEXT("BRANCH")) || Id.Contains(TEXT("STICK"))) continue;
		Y.RequiredToolTag = Knife;
	}
}
