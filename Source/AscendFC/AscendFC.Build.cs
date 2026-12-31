// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.

using UnrealBuildTool;
using System.IO;

public class AscendFC : ModuleRules
{
	public AscendFC(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput" });

		PrivateDependencyModuleNames.AddRange(new string[] { "ProceduralMeshComponent", "AnimationCore", "Json" });
		RuntimeDependencies.Add("$(ProjectDir)/Controller-Mappings.json", StagedFileType.UFS);
		string versionFile = Path.GetFullPath(Path.Combine(ModuleDirectory, "../../Config/AscendVersion.txt"));
		ExternalDependencies.Add(versionFile);
		string version = File.ReadAllText(versionFile).Trim();
		if (!System.Text.RegularExpressions.Regex.IsMatch(version, @"^0\.1\.[0-9]+$"))
			throw new BuildException("Invalid Ascend FC test version");
		PrivateDefinitions.Add($"AFC_TEST_VERSION=\"{version}\"");

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
