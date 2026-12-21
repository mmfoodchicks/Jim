#pragma once
#include "CoreMinimal.h"
class IPlatformFile { public: virtual ~IPlatformFile(); virtual bool FileExists(const TCHAR* Filename) = 0; virtual int64 FileSize(const TCHAR* Filename) = 0; virtual bool DeleteFile(const TCHAR* Filename) = 0; virtual bool MoveFile(const TCHAR* To, const TCHAR* From) = 0; virtual bool DirectoryExists(const TCHAR* Directory) = 0; virtual bool CreateDirectory(const TCHAR* Directory) = 0; virtual bool CreateDirectoryTree(const TCHAR* Directory); virtual bool CopyFile(const TCHAR* To, const TCHAR* From); virtual bool DeleteDirectoryRecursively(const TCHAR* Directory); };
class FPlatformFileManager { public: static FPlatformFileManager& Get(); IPlatformFile& GetPlatformFile(); };
