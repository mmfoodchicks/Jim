#pragma once
#include "CoreMinimal.h"
class UQRItemDefinition;
class UQRItemInstance;
class UTexture2D;

namespace QRFieldArt { enum class Mark; }

namespace QRItemPresentation
{
	UTexture2D* Icon(const UQRItemDefinition* Def, bool* OutGeneric = nullptr);
	UTexture2D* EmptyGear(int32 Kind);
	UTexture2D* Vital(QRFieldArt::Mark Mark);
	UTexture2D* PauseShade();
	UTexture2D* Suit(unsigned Mask);
	FString Tooltip(const UQRItemInstance* Item);
}
