using UnrealBuildTool;

public class AIBlueprintMCP : ModuleRules
{
	public AIBlueprintMCP(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"AnimGraph",
			"ApplicationCore",
			"AssetRegistry",
			"AnimationBlueprintLibrary",
			"BlueprintGraph",
			"HTTPServer",
			"Json",
			"JsonUtilities",
			"Kismet",
			"KismetCompiler",
			"Projects",
			"Slate",
			"SlateCore",
			"Sockets",
			"UnrealEd"
		});
	}
}
