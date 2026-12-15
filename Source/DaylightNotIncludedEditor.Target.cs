using UnrealBuildTool;

public class DaylightNotIncludedEditorTarget : TargetRules
{
	public DaylightNotIncludedEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("DNI");
	}
}
