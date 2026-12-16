#pragma once
#include "QRGameplayTags.h"
#include "QRItemDefinition.h"

// Tool tags the held item provides. Authored Tool.* item tags first, then
// a name fallback (the item seeder doesn't author Tool.* tags yet): a
// heavy axe also counts as an axe, a machete as a knife, etc.
inline void QRHeldToolTags(const UQRItemDefinition* Def, TArray<FGameplayTag>& Out)
{
	if (!Def) return;
	for (const FGameplayTag& T : Def->ItemTags)
	{
		if (T.ToString().StartsWith(TEXT("Tool."))) Out.AddUnique(T);
	}
	const FString S = Def->ItemId.ToString().ToUpper();
	if (S.Contains(TEXT("AXE")) && !S.Contains(TEXT("PICK")))
	{
		if (S.Contains(TEXT("HEAVY")) || S.Contains(TEXT("GREAT")) || S.Contains(TEXT("FELL")))
		{
			Out.AddUnique(FGameplayTag(QRGameplayTags::Tool_HeavyAxe));
		}
		Out.AddUnique(FGameplayTag(QRGameplayTags::Tool_Axe));
	}
	if (S.Contains(TEXT("HATCHET")))
		Out.AddUnique(FGameplayTag(QRGameplayTags::Tool_Axe));
	if (S.Contains(TEXT("KNIFE")) || S.Contains(TEXT("DAGGER")) || S.Contains(TEXT("MACHETE"))
		|| S.Contains(TEXT("FLAKE")) || S.Contains(TEXT("BLADE")))
		Out.AddUnique(FGameplayTag(QRGameplayTags::Tool_Knife));
	if (S.Contains(TEXT("PICK")))
		Out.AddUnique(FGameplayTag(QRGameplayTags::Tool_Pickaxe));
	if (S.Contains(TEXT("SICKLE")) || S.Contains(TEXT("SCYTHE")))
		Out.AddUnique(FGameplayTag(QRGameplayTags::Tool_Sickle));
	if (S.Contains(TEXT("GLOVE")))
		Out.AddUnique(FGameplayTag(QRGameplayTags::Tool_Gloves));
}
