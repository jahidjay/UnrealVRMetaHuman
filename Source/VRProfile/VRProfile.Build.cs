// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class VRProfile : ModuleRules
{
	public VRProfile(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"AnimationCore",
			"ControlRig",
			"HeadMountedDisplay",
			"XRBase",
			"EyeTracker",
			"UMG",
			"Slate",
			"SlateCore"
		});
	}
}
