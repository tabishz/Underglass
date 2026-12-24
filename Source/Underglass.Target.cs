using UnrealBuildTool;
public class UnderglassTarget : TargetRules
{
	public UnderglassTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		bUseConsoleInShipping = true; // keep the ~ console (stat fps etc.) in Shipping builds
		BuildEnvironment = TargetBuildEnvironment.Unique; // required when flipping bUseConsoleInShipping
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("Underglass");
	}
}
