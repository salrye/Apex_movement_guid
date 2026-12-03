using System.IO;
using UnrealBuildTool;

public class MovePhysUE : ModuleRules
{
	public MovePhysUE(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bUseUnity = false;

		// raylib 샌드박스의 테스트 맵(Engine/game/map.cpp)을 그대로 재사용한다
		string RepoEngine = Path.GetFullPath(Path.Combine(ModuleDirectory, "..", "..", "..", "..", "Engine"));
		PrivateIncludePaths.Add(Path.Combine(RepoEngine, "game"));

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "MovePhys" });
	}
}
