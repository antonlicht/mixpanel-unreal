using UnrealBuildTool;

public class Mixpanel : ModuleRules
{
	public Mixpanel(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"Json",
			"DeveloperSettings"
		});

		PrivateDependencyModuleNames.AddRange(new[]
		{
			"EngineSettings",
			"HTTP",
			"Projects"
		});
	}
}
