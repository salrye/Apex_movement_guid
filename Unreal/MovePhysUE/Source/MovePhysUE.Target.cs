using UnrealBuildTool;

public class MovePhysUETarget : TargetRules
{
	public MovePhysUETarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("MovePhysUE");
	}
}
