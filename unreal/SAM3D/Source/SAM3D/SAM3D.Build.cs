using System.IO;
using UnrealBuildTool;

public class SAM3D : ModuleRules
{
	public SAM3D(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PrivatePCHHeaderFile = "Public/SimCoreIncludes.h";

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"RenderCore",  // frame timings for the scripted view check
			"RHI",
			"ProceduralMeshComponent",  // cabin screens: quads with exact texture coordinates
			"CesiumRuntime"  // Cesium for Unreal: georeference, terrain height sampling
		});

		// Munition models built at run time from simcore's triangle meshes (FSimMunitionModels, docs/fx/README.md 4.3).
		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"MeshDescription",
			"StaticMeshDescription",
			"AssetRegistry",  // texture arrays made by the editor scripts (USimEditorScripting::MakeTextureArray)
			"SlateCore"       // the held map's handwriting font loaded at run time (FFontData, SimHeldMap.cpp)
		});

		// simcore is a header-only C++17 library that lives at the repo root (../../../../simcore).
		// It is shared with the standalone tests and runs on any platform.
		string SimCoreInclude = Path.GetFullPath(Path.Combine(ModuleDirectory, "..", "..", "..", "..", "simcore", "include"));
		PublicIncludePaths.Add(SimCoreInclude);

		// The crew's voices (roadmap 8.10): Windows' speech engine (SAPI) through COM.
		if (Target.Platform == UnrealTargetPlatform.Win64)
		{
			PublicSystemLibraries.AddRange(new string[] { "sapi.lib", "ole32.lib" });
		}
	}
}
