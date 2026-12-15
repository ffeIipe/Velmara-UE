using UnrealBuildTool;
using System.Collections.Generic;

public class VelmaraEditorTarget : TargetRules
{
	public VelmaraEditorTarget( TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V4;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_3;
		ExtraModuleNames.Add("TesisUE");
	}
}
