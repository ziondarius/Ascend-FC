using UnrealBuildTool;

public class ARIAL_FCEditorTarget : TargetRules
{
    public ARIAL_FCEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("ARIAL_FC");
    }
}
