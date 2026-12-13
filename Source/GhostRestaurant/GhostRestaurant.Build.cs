// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class GhostRestaurant : ModuleRules
{
    public GhostRestaurant(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        // 모든 모듈을 한 줄에 깔끔하게 합침
        PublicDependencyModuleNames.AddRange(new string[] {"Core","CoreUObject", "Engine", "InputCore", "EnhancedInput", "Paper2D", "UMG", "HTTP", "Json", "JsonUtilities", "AIModule" });

        // UI 관련 기능을 쓰기 위해 Private 모듈도 추가
        PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
    }
}
