#pragma once
#include "StubMath.h"
enum { DEFAULT_ALIGNMENT = 0 };
struct FMemory { static void* Memmove(void* Dest, const void* Src, SIZE_T Count); static int32 Memcmp(const void* Buf1, const void* Buf2, SIZE_T Count); static void* Memset(void* Dest, uint8 Char, SIZE_T Count); template<class T> static void Memset(T& Src, uint8 ValueToSet); static void* Memzero(void* Dest, SIZE_T Count); template<class T> static void Memzero(T& Src); static void* Memcpy(void* Dest, const void* Src, SIZE_T Count); template<class T> static void Memcpy(T& Dest, const T& Src); static void* Malloc(SIZE_T Count, uint32 Alignment = DEFAULT_ALIGNMENT); static void* Realloc(void* Original, SIZE_T Count, uint32 Alignment = DEFAULT_ALIGNMENT); static void Free(void* Original); };
