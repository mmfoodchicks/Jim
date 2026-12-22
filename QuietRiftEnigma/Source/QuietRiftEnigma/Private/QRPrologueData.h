#pragma once
#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Misc/PackageName.h"

// A prologue table, or null when it has not been seeded. Asking the package
// first keeps a missing table from logging a load error on every start.
namespace QRPrologueData
{
	inline UDataTable* LoadTable(const TCHAR* ObjectPath)
	{
		const FString Package = FPackageName::ObjectPathToPackageName(FString(ObjectPath));
		if (!FPackageName::DoesPackageExist(Package)) return nullptr;
		return LoadObject<UDataTable>(nullptr, ObjectPath);
	}
}
