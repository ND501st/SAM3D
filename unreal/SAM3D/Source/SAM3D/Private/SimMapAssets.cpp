#include "SimMapAssets.h"

#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Paths.h"
#include "SAM3D.h"
#include "SimAirCampaignSubsystem.h"
#include "SimRuntimeMesh.h"

namespace
{
	TUniquePtr<simcore::scenery::AssetRegister> GSimMapAssetRegister;
	bool bSimMapAssetRegisterTried = false;
	UMaterialInterface* GSimMapAssetMaterial = nullptr;
	bool bSimMapAssetMaterialTried = false;

	/** A built or loaded mesh with its fix into the part's frame; a null mesh is a part that can't be had (asked once). */
	struct FSimMapAssetMesh
	{
		UStaticMesh* Mesh = nullptr;
		FTransform Fix = FTransform::Identity;
	};
	/** By "part#variant". Each mesh is rooted when built or loaded, so the raw pointers stay valid. */
	TMap<FString, FSimMapAssetMesh> GSimMapAssetMeshes;
	/** Whole models and munitions by "model:<id>" and "munition:<id>"; a null mesh: none on this machine (asked once). */
	TMap<FString, FSimMapAssetMesh> GSimWholeAssetMeshes;

	FString SimMapStd(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); }
}

const simcore::scenery::AssetRegister* FSimMapAssets::Register()
{
	if (!bSimMapAssetRegisterTried)
	{
		bSimMapAssetRegisterTried = true;
		TUniquePtr<simcore::scenery::AssetRegister> Reg = MakeUnique<simcore::scenery::AssetRegister>();
		const FString Path = FPaths::Combine(USimAirCampaignSubsystem::DataDirectory(), TEXT("scenery/assets.json"));
		std::string Error;
		if (Reg->Load(std::string(TCHAR_TO_UTF8(*Path)), &Error))
		{
			GSimMapAssetRegister = MoveTemp(Reg);
			UE_LOG(LogSAM3D, Log, TEXT("Map assets: %d registered in %s"), static_cast<int32>(GSimMapAssetRegister->assets.size()), *Path);
		}
		else
		{
			UE_LOG(LogSAM3D, Warning, TEXT("Map assets: the register doesn't load (%s): every part is procedural"), *SimMapStd(Error));
		}
	}
	return GSimMapAssetRegister.Get();
}

UMaterialInterface* FSimMapAssets::Material()
{
	if (!bSimMapAssetMaterialTried)
	{
		bSimMapAssetMaterialTried = true;
		GSimMapAssetMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/SAM3D/Map/M_SimMapVertexColor.M_SimMapVertexColor"), nullptr,
			LOAD_NoWarn | LOAD_Quiet);
		if (GSimMapAssetMaterial == nullptr)
		{
			GSimMapAssetMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineDebugMaterials/VertexColorMaterial.VertexColorMaterial"));
			UE_LOG(LogSAM3D, Log, TEXT("Map assets: no M_SimMapVertexColor, the procedural parts drawn with the engine's vertex colour material"));
		}
		if (GSimMapAssetMaterial != nullptr)
		{
			GSimMapAssetMaterial->AddToRoot();
		}
	}
	return GSimMapAssetMaterial;
}

bool FSimMapAssets::NearOnMachine(const FString& Part)
{
	const simcore::scenery::AssetRegister* Reg = Register();
	const int32 Count = Reg != nullptr ? Reg->NearCount(std::string(TCHAR_TO_UTF8(*Part))) : 0;
	for (int32 K = 0; K < Count; ++K)
	{
		FTransform Fix;
		if (MeshFor(Part, 0, Fix, NearAlternate + K) == nullptr)
		{
			return false;
		}
	}
	return Count > 0;
}

float FSimMapAssets::LodScreenSize(int32 Lod)
{
	// A tree or a house fills little of the screen: its full shape while its bounds' sphere is a tenth of the screen or
	// more, then 3 %, then 1 % (a 15 m tree about 10 px tall at 1080 lines): there the crown alone. Game values, to be
	// tuned against -SimMapShots.
	static const float Sizes[] = {1.0f, 0.1f, 0.03f, 0.01f};
	return Sizes[FMath::Clamp(Lod, 0, 3)];
}

namespace
{
	/** A registered asset's mesh for a whole model or munition, loaded once and kept (rooted); logged once by Key. */
	const FSimMapAssetMesh& SimWholeAsset(const FString& Key, const simcore::scenery::AssetEntry* Asset)
	{
		if (const FSimMapAssetMesh* Found = GSimWholeAssetMeshes.Find(Key))
		{
			return *Found;
		}
		FSimMapAssetMesh Entry;
		if (Asset != nullptr)
		{
			const FString Path = SimMapStd(Asset->unreal_path);
			if (UStaticMesh* Real = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				Real->AddToRoot();
				Entry.Mesh = Real;
				Entry.Fix = FTransform(FRotator(0.0, Asset->yaw_deg, 0.0), FVector(0.0, 0.0, Asset->z_offset_m * 100.0), FVector(Asset->scale));
				UE_LOG(LogSAM3D, Log, TEXT("Assets: %s drawn by %s (%s, %s)"), *Key, *SimMapStd(Asset->id), *Path, *SimMapStd(Asset->licence));
			}
			else
			{
				UE_LOG(LogSAM3D, Log, TEXT("Assets: %s's asset %s is not on this machine (%s; docs/scenery/ASSETS.md): its own shape"), *Key,
					*SimMapStd(Asset->id), *Path);
			}
		}
		return GSimWholeAssetMeshes.Add(Key, Entry);
	}
}

UStaticMesh* FSimMapAssets::ModelMesh(const FString& ModelId, FTransform& OutFix)
{
	OutFix = FTransform::Identity;
	const simcore::scenery::AssetRegister* Reg = Register();
	if (Reg == nullptr || ModelId.IsEmpty())
	{
		return nullptr;
	}
	const FSimMapAssetMesh& Entry = SimWholeAsset(TEXT("model:") + ModelId, Reg->AssetForModel(std::string(TCHAR_TO_UTF8(*ModelId))));
	OutFix = Entry.Fix;
	return Entry.Mesh;
}

UStaticMesh* FSimMapAssets::MunitionMesh(const FString& MunitionId)
{
	const simcore::scenery::AssetRegister* Reg = Register();
	if (Reg == nullptr || MunitionId.IsEmpty())
	{
		return nullptr;
	}
	return SimWholeAsset(TEXT("munition:") + MunitionId, Reg->AssetForMunition(std::string(TCHAR_TO_UTF8(*MunitionId)))).Mesh;
}

UStaticMesh* FSimMapAssets::MeshFor(const FString& Part, int32 Variant, FTransform& OutFix, int32 Alternate)
{
	OutFix = FTransform::Identity;
	const FString Key = Alternate > 0 ? FString::Printf(TEXT("%s#%d/%d"), *Part, Variant, Alternate) : FString::Printf(TEXT("%s#%d"), *Part, Variant);
	if (const FSimMapAssetMesh* Found = GSimMapAssetMeshes.Find(Key))
	{
		OutFix = Found->Fix;
		return Found->Mesh;
	}
	FSimMapAssetMesh Entry;
	const std::string PartStd(TCHAR_TO_UTF8(*Part));

	// A real asset, if the register names one and it is on this machine.
	const simcore::scenery::AssetRegister* Reg = Register();
	// An alternate (A.3.25) is another model of the same part, drawn in place of the first instance by instance.
	const bool bNear = Alternate >= NearAlternate;
	const simcore::scenery::AssetEntry* Asset = Reg == nullptr ? nullptr
		: bNear						   ? Reg->NearFor(PartStd, Alternate - NearAlternate)
		: Alternate > 0				   ? Reg->AlternateFor(PartStd, Alternate)
									   : Reg->AssetFor(PartStd, Variant);
	if (Asset != nullptr)
	{
		const FString Path = SimMapStd(Asset->unreal_path);
		if (UStaticMesh* Real = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			Real->AddToRoot();
			Entry.Mesh = Real;
			Entry.Fix = FTransform(FRotator(0.0, Asset->yaw_deg, 0.0), FVector(0.0, 0.0, Asset->z_offset_m * 100.0), FVector(Asset->scale));
			UE_LOG(LogSAM3D, Log, TEXT("Map assets: %s drawn by %s (%s, %s), %d LODs, %d material slots"), *Key, *SimMapStd(Asset->id), *Path,
					*SimMapStd(Asset->licence), Real->GetNumLODs(), Real->GetStaticMaterials().Num());
		}
		else
		{
			// Its fallback (A.3.40: our own card where a Fab model is not on this machine), else procedural.
			const simcore::scenery::AssetEntry* Fallback = (Alternate == 0 && Reg != nullptr) ? Reg->FallbackFor(PartStd) : nullptr;
			UStaticMesh* Instead = Fallback != nullptr
				? LoadObject<UStaticMesh>(nullptr, *SimMapStd(Fallback->unreal_path), nullptr, LOAD_NoWarn | LOAD_Quiet)
				: nullptr;
			if (Instead != nullptr)
			{
				Instead->AddToRoot();
				Entry.Mesh = Instead;
				Entry.Fix = FTransform(FRotator(0.0, Fallback->yaw_deg, 0.0), FVector(0.0, 0.0, Fallback->z_offset_m * 100.0), FVector(Fallback->scale));
				UE_LOG(LogSAM3D, Log, TEXT("Map assets: %s's asset %s is not on this machine (%s): its fallback %s draws"), *Key,
					*SimMapStd(Asset->id), *Path, *SimMapStd(Fallback->id));
			}
			else
			{
				UE_LOG(LogSAM3D, Log, TEXT("Map assets: %s's asset %s is not on this machine (%s; docs/scenery/ASSETS.md): procedural"), *Key,
					*SimMapStd(Asset->id), *Path);
			}
		}
	}

	// Else simcore's own mesh, LOD 0 down to the first empty one (never for a near model: there the part's own draws).
	if (Entry.Mesh == nullptr && !bNear)
	{
		TArray<simcore::scenery::TriMesh> Lods;
		for (int32 L = 0; L < 4; ++L)
		{
			simcore::scenery::TriMesh T = simcore::scenery::MapPartMesh(PartStd, Variant, L);
			if (T.Empty())
			{
				break;
			}
			// Round the square sample into a lobed crown. Use the same radial
			// deformation for the top and skirts so their vertices stay joined.
			if (PartStd == "canopy_mass")
			{
				for (auto& P : T.positions)
				{
					const double A = FMath::Atan2(P.y, P.x);
					const double Radius = FMath::Sqrt(P.x * P.x + P.y * P.y);
					if (Radius < 1e-6) continue;
					const double Edge = FMath::Max(FMath::Abs(P.x), FMath::Abs(P.y));
					const double Shape = 1.0 + 0.09 * FMath::Sin(5.0 * A + Variant)
						+ 0.065 * FMath::Cos(9.0 * A - Variant) + 0.045 * FMath::Sin(13.0 * A);
					const double Scale = FMath::Lerp(1.0, Shape * Edge / Radius, FMath::Min(1.0, 2.0 * Edge));
					P.x *= Scale;
					P.y *= Scale;
				}
			}
			Lods.Add(MoveTemp(T));
		}
		if (Lods.Num() > 0)
		{
			const float Sizes[] = {LodScreenSize(0), LodScreenSize(1), LodScreenSize(2), LodScreenSize(3)};
			Entry.Mesh = FSimRuntimeMesh::Build(Lods, FString::Printf(TEXT("Map_%s_%d"), *Part, Variant), Material(), MakeArrayView(Sizes, 4));
			UE_LOG(LogSAM3D, Log, TEXT("Map assets: %s procedural (%d LODs)"), *Key, Lods.Num());
		}
		else
		{
			UE_LOG(LogSAM3D, Warning, TEXT("Map assets: no part %s"), *Part);
		}
	}
	GSimMapAssetMeshes.Add(Key, Entry);
	OutFix = Entry.Fix;
	return Entry.Mesh;
}
