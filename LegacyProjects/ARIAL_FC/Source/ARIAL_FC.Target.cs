using UnrealBuildTool;

public class ARIAL_FCTarget : TargetRules
{
    public ARIAL_FCTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("ARIAL_FC");
    }
}
