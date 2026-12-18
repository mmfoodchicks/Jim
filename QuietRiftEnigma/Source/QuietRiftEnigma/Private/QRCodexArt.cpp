#include "QRCodexArt.h"
#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"
#include "Misc/PackageName.h"
#include "UObject/SoftObjectPath.h"

namespace
{
	TAutoConsoleVariable<int32> CVarCodexArt(
		TEXT("qr.CodexArt"), 1,
		TEXT("1 = use Codex's source art packs once imported (qr_import_art_packs.py): crash clearing, wrecks, biome dressing, harvestable bodies. 0 = the older meshes. Set before starting a game; keep host and clients the same."),
		ECVF_Default);
}

bool QRCodexArt::Enabled()
{
	return CVarCodexArt.GetValueOnGameThread() != 0;
}

UStaticMesh* QRCodexArt::Mesh(const TCHAR* Bucket, const TCHAR* Name, bool bIgnoreSwitch)
{
	if (!bIgnoreSwitch && !Enabled()) return nullptr;
	const FString Package = FString::Printf(TEXT("/Game/Meshes/%s/SM_QR_%s"), Bucket, Name);
	if (!FPackageName::DoesPackageExist(Package)) return nullptr;
	return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("%s.SM_QR_%s"), *Package, Name),
		nullptr, LOAD_NoWarn | LOAD_Quiet);
}

bool QRCodexArt::IsCodexAsset(const FSoftObjectPath& Path)
{
	return Path.GetAssetName().StartsWith(TEXT("SM_QR_"));
}
