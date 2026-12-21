#pragma once
#include "CoreMinimal.h"
struct FPackagePath;
class FPackageName
{
public:
	static FString LongPackageNameToFilename(const FString& InLongPackageName, const FString& InExtension = TEXT("")); static FString FilenameToLongPackageName(const FString& InFilename); static bool TryConvertFilenameToLongPackageName(const FString& InFilename, FString& OutPackageName, FString* OutFailureReason = nullptr); static FString GetLongPackagePath(const FString& InLongPackageName); static bool IsValidLongPackageName(FStringView InLongPackageName, bool bIncludeReadOnlyRoots = false, FText* OutReason = nullptr); static bool IsShortPackageName(FStringView PossiblyLongName); static FString GetShortName(const FString& LongName); static FString GetShortName(const FName& LongName); static bool IsValidObjectPath(FStringView InObjectPath, FText* OutReason = nullptr);
	static bool DoesPackageExist(const FString& LongPackageName, FString* OutFilename = nullptr, bool InAllowTextFormats = true); static bool DoesPackageExist(const FPackagePath& PackagePath, FPackagePath* OutPackagePath = nullptr); static bool SearchForPackageOnDisk(const FString& PackageName, FString* OutLongPackageName = nullptr, FString* OutFilename = nullptr); static const FString& GetAssetPackageExtension(); static const FString& GetMapPackageExtension(); static FString ObjectPathToPackageName(const FString& InObjectPath); static FString ObjectPathToObjectName(const FString& InObjectPath); static FString ExportTextPathToObjectPath(const FString& InExportTextPath); static void RegisterMountPoint(const FString& RootPath, const FString& ContentPath); static bool FindPackagesInDirectory(TArray<FString>& OutPackages, const FString& RootDir);
};
