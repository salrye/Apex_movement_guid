using System.IO;
using UnrealBuildTool;

public class MovePhys : ModuleRules
{
	public MovePhys(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		// 엔진 .cpp 들을 각각 따로 컴파일한다 (익명 namespace 이름이 겹치지 않도록)
		bUseUnity = false;

		// 저장소의 Engine/ 폴더: 코드를 복사하지 않고 그대로 가져다 쓴다
		string RepoEngine = Path.GetFullPath(Path.Combine(ModuleDirectory, "..", "..", "..", "..", "..", "..", "Engine"));
		PublicIncludePaths.Add(Path.Combine(RepoEngine, "include"));
		PrivateIncludePaths.Add(Path.Combine(RepoEngine, "src"));

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine" });
	}
}
