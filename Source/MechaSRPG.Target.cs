using UnrealBuildTool;
using System.Collections.Generic;

public class MechaSRPGTarget : TargetRules
{
	public MechaSRPGTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("MechaSRPG");
	}
}
