using UnrealBuildTool;

public class QRTerrainEditor : ModuleRules
{
	public QRTerrainEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "Landscape", "UnrealEd"
		});
	}
}
