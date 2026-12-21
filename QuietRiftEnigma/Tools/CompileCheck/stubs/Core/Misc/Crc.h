#pragma once
#include "CoreMinimal.h"
struct FCrc { static uint32 MemCrc32(const void* Data, int32 Length, uint32 CRC = 0); template<typename T> static uint32 TypeCrc32(const T& Data, uint32 CRC = 0); template<typename CharType> static uint32 StrCrc32(const CharType* Data, uint32 CRC = 0); static uint32 Strihash_DEPRECATED(const TCHAR* Data); };
