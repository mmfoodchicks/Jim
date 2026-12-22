using UnrealBuildTool;

public class QRItems : ModuleRules
{
	public QRItems(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayTags",
			"QRCore"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"NetCore",
			"AssetRegistry"
		});

		// Plain text read at run time by FQRItemCatalog. Loose files are not
		// cooked, so a packaged build only has them if they are staged here.
		RuntimeDependencies.Add("$(ProjectDir)/Content/QuietRift/Data/DT_Items_Master.csv", StagedFileType.UFS);
		RuntimeDependencies.Add("$(ProjectDir)/Content/QuietRift/Data/DT_ItemStats.csv", StagedFileType.UFS);
	}
}
