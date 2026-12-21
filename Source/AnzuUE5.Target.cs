using UnrealBuildTool;

public class AnzuUE5Target : TargetRules
{
    public AnzuUE5Target(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("AnzuUE5");
    }
}
