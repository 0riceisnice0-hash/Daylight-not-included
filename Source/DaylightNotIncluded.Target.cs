using UnrealBuildTool;

public class DaylightNotIncludedTarget : TargetRules
{
	public DaylightNotIncludedTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("DNI");
	}
}
