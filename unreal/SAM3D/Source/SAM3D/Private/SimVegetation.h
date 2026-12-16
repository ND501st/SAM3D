#pragma once

#include "CoreMinimal.h"
#include "Materials/MaterialInterface.h"
#include "SimRuntimeMesh.h"
#include "simcore/scenery/vegetation.hpp"

// One built mesh per species and form. Reuse it when the scenery is redrawn.
// FSimRuntimeMesh roots its meshes for the game session.
namespace SimVegetation
{
	inline bool Enabled()
	{
		static const bool bEnabled = !FParse::Param(FCommandLine::Get(), TEXT("SimLegacyPlants"));
		return bEnabled;
	}

	inline UMaterialInterface* CrownMaterial()
	{
		static UMaterialInterface* Mat = []() -> UMaterialInterface*
		{
			if (!Enabled()) return nullptr;
			auto* Found = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/SAM3D/Map/M_PannoniaCrown.M_PannoniaCrown"),
				nullptr, LOAD_Quiet | LOAD_NoWarn);
			if (Found) Found->AddToRoot();
			return Found;
		}();
		return Mat;
	}

	inline bool IsStandingCrop(const FString& Part)
	{
		return Part == TEXT("clutter_wheat") || Part.StartsWith(TEXT("clutter_maize")) || Part.StartsWith(TEXT("clutter_sunflower"));
	}

	inline UStaticMesh* Mesh(const FString& Key, UMaterialInterface* Material, int32 Species = -1, int32 Form = 0)
	{
		if (!Enabled() || !Material) return nullptr;
		static TMap<FString, UStaticMesh*> Cache;
		if (const auto* Found = Cache.Find(Key)) return *Found;
		const bool bCrown = Species >= 0;
		TArray<simcore::scenery::TriMesh> Lods;
		TArray<TArray<FVector3f>> UV;
		for (int32 L = 0; L < (bCrown ? 4 : 3); ++L)
		{
			auto Surface = bCrown
				? simcore::scenery::vegetation::Crown(static_cast<simcore::scenery::TreeKind>(Species), Form == 2, Form, L)
				: simcore::scenery::vegetation::Plants(TCHAR_TO_UTF8(*Key), L);
			if (Surface.mesh.Empty()) return nullptr;
			auto& Layer = UV.AddDefaulted_GetRef();
			Layer.Reserve(static_cast<int32>(Surface.mesh.positions.size()));
			if (bCrown)
			{
				for (const auto& P : Surface.uv) Layer.Emplace(float(P.x), float(P.y), float(P.z));
			}
			else
			{
				// In the grass material UV1.x is flexibility. Only live stems
				// bend, with the root pinned.
				// UV0 uses a separate tile for standing plants. The sward shader
				// can tuck their tips under the distant crop without affecting grass.
				const double Tile = IsStandingCrop(Key) ? 4.0 : 0.0;
				for (const auto& P : Surface.mesh.positions)
					Layer.Emplace(float(P.x + .5 + Tile), float(P.y + .5), float(P.z * P.z));
			}
			Lods.Add(MoveTemp(Surface.mesh));
		}
		const TArray<float> Sizes = bCrown ? TArray<float>{1.f, .31f, .095f, .027f} : TArray<float>{1.f, .105f, .036f};
		auto* Result = FSimRuntimeMesh::Build(Lods, TEXT("Botany_") + Key, Material, Sizes, NAME_None, &UV);
		Cache.Add(Key, Result);
		return Result;
	}
}
