using UnrealBuildTool;
using System.Collections.Generic;

public class VelmaraTarget : TargetRules
{
	public VelmaraTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V4;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_3;
		ExtraModuleNames.Add("TesisUE");
	}
}
