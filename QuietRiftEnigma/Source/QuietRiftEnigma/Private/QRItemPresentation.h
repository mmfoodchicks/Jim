#pragma once
#include "CoreMinimal.h"
class UQRItemDefinition;
class UQRItemInstance;
class UTexture2D;

namespace QRItemPresentation
{
	UTexture2D* Icon(const UQRItemDefinition* Def);
	UTexture2D* Suit(unsigned Mask);
	FString Tooltip(const UQRItemInstance* Item);
}
