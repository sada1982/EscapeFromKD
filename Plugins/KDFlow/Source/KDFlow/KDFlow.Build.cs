using UnrealBuildTool;

public class KDFlow : ModuleRules
{
    public KDFlow(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "Slate", "SlateCore", "UMG", "Niagara" });
        RuntimeDependencies.Add("$(PluginDir)/Resources/Title.png", StagedFileType.UFS);
    }
}
