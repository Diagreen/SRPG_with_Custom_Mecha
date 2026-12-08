using UnrealBuildTool;
using System.Collections.Generic;

public class MechaSRPGEditorTarget : TargetRules
{
	public MechaSRPGEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("MechaSRPG");
	}
}
