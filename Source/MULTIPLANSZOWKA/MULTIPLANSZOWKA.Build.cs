using UnrealBuildTool;

public class MULTIPLANSZOWKA : ModuleRules
{
	public MULTIPLANSZOWKA(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Allows includes like "Gameplay/ArenaPlayerState.h" and "Network/JumperGameInstance.h" from any folder.
		PublicIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"UMG",
			"Slate",
			"SlateCore",
			"NetCore",
			"OnlineSubsystem",
			"OnlineSubsystemUtils"
		});
	}
}
