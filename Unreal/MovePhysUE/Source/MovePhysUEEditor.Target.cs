using UnrealBuildTool;

public class MovePhysUEEditorTarget : TargetRules
{
	public MovePhysUEEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("MovePhysUE");
	}
}
