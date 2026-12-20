using UnrealBuildTool;

public class DNI : ModuleRules
{
	public DNI(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		// 14 agents add files all day: unity files would glue their anonymous helpers together (BagOf, PilePlace, ...) and turn
		// shadowing into errors. Each .cpp compiles on its own, so a file only breaks itself. (INTEGRATOR, 15 Dec)
		bUseUnity = false;
		PublicIncludePaths.Add(ModuleDirectory);
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput" });
		PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore", "RenderCore", "RHI", "Json", "JsonUtilities", "ImageWrapper", "EngineSettings", "Landscape" });
	}
}
