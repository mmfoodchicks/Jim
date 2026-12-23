using UnrealBuildTool;

public class QuietRiftEnigma : ModuleRules
{
	public QuietRiftEnigma(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"UMG",
			"AIModule",
			"NavigationSystem",
			"Niagara",
			"GameplayTags",
			"GameplayTasks",
			"QRCore",
			"QRItems",
			"QRSurvival",
			"QRLogistics",
			"QRCraftingResearch",
			"QRColonyAI",
			"QRCombatThreat",
			"QRSaveNet",
			"QRUI",
			"NetCore"
		});

		// Read with the platform file API, including inside packaged games.
		RuntimeDependencies.Add("$(ProjectDir)/Resources/UI/JovianDawn.jpg", StagedFileType.UFS);

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Slate",
			"SlateCore",
			"ImageCore",
			"ImageWrapper",
			"PhysicsCore",
			"CoreOnline",   // FUniqueNetIdWrapper::ToString (AQRGameMode::GuestKeyFor)
			"ProceduralMeshComponent",
			// Loading screen: threaded screen during the synchronous LoadMap
			// in standalone / packaged builds (never used in PIE / editor).
			"MoviePlayer"
		});
	}
}
