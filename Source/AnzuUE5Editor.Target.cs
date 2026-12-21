using UnrealBuildTool;

public class AnzuUE5EditorTarget : TargetRules
{
    public AnzuUE5EditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("AnzuUE5");
    }
}
