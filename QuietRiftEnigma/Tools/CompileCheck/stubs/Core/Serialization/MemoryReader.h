#pragma once
#include "Serialization/Archive.h"
class FMemoryReader : public FArchive { public: explicit FMemoryReader(const TArray<uint8>& InBytes, bool bIsPersistent = false); };
