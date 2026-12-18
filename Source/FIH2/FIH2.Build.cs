// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class FIH2 : ModuleRules
{
	public FIH2(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "AIModule", "GameplayTasks", "GeometryCollectionEngine", "Landscape", "UMG", "DeveloperSettings" });

		PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Écran de chargement : MoviePlayer (affichage pendant le chargement bloquant d'une carte), RHI et
		// RenderCore (nombre de shaders/PSO encore en préparation).
		PrivateDependencyModuleNames.AddRange(new string[] { "MoviePlayer", "RHI", "RenderCore" });

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
