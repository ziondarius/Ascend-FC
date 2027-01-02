using UnrealBuildTool;

public class ARIAL_FC : ModuleRules
{
    public ARIAL_FC(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "PhysicsCore" });
        PrivateDependencyModuleNames.AddRange(new[] { "AnimationCore", "ProceduralMeshComponent" });
    }
}
