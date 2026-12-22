#pragma once
#include "CoreMinimal.h"
class FSlateShaderResourceProxy; class FSlateSharedHandleData;
class FSlateResourceHandle { public: FSlateResourceHandle(); bool IsValid() const; const FSlateShaderResourceProxy* GetResourceProxy() const; private: TSharedPtr<FSlateSharedHandleData> Data; };
