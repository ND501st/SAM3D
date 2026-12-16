#include "SimPannonia.h"
#include "SimCivicPower.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "PhysicsEngine/BodySetup.h"
#include "Serialization/MemoryReader.h"
#include "SimRuntimeMesh.h"
#include "SimWorldSubsystem.h"
#include "SimSceneryWindow.h"
#include "SAM3D.h"
#include <algorithm>

namespace SimPannonia
{
static FString Directory()
{
	return FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("../../build/placement")));
}

const simcore::scenery::PlacementSet* Resolve(const std::shared_ptr<const simcore::MapData>& Map)
{
	if (FParse::Param(FCommandLine::Get(), TEXT("SimPannoniaLegacy"))) return nullptr;
	static std::weak_ptr<const simcore::MapData> Loaded;
	static TUniquePtr<simcore::scenery::PlacementSet> Plan;
	if (Loaded.lock() == Map) return Plan.Get();
	Plan.Reset();
	Loaded = Map;
	const FString Id(UTF8_TO_TCHAR(Map->Def().map_id.c_str()));
	const FString Folder = Id + (FParse::Param(FCommandLine::Get(), TEXT("SimPannoniaWet")) ? TEXT("-wet") : TEXT(""));
	const FString Source = Directory() / Folder / TEXT("assignments.txt");
	if (!FPaths::FileExists(Source)) return nullptr;
	const FDateTime Generated = IFileManager::Get().GetTimeStamp(*Source);
	const FString Root = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("../../data"));
	for (const FString& Relative : {FString(TEXT("maps/pannonia.json")), FString(TEXT("maps/kesmark_range.json")),
		FString(TEXT("maps/")) + Id + TEXT(".json"), FString(TEXT("scenery/recipes/pannonia/profiles.json")),
		FString(TEXT("scenery/recipes/pannonia/assets.csv"))})
	{
		if (IFileManager::Get().GetTimeStamp(*(Root / Relative)) > Generated)
		{
			UE_LOG(LogSAM3D, Warning, TEXT("Pannonia: stale plan for %s, regenerate with tools/placement/plan.py"), *Id);
			return nullptr;
		}
	}
	Plan = MakeUnique<simcore::scenery::PlacementSet>();
	if (!simcore::scenery::LoadPlacements(TCHAR_TO_UTF8(*Source), *Map, *Plan))
	{
		UE_LOG(LogSAM3D, Warning, TEXT("Pannonia: plan rejected for %s"), *Id);
		Plan.Reset();
	}
	else UE_LOG(LogSAM3D, Log, TEXT("Pannonia: %s plan %d strips, %d surface patches, %d stale placements"),
		*Folder, int32(Plan->roads.size()), int32(Plan->patches.size()), Plan->skipped);
	return Plan.Get();
}

UMaterialInterface* RoadMaterial()
{
	return LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/PannoniaScenery/M_PannoniaR.M_PannoniaR"));
}

UStaticMesh* MeshFor(const FString& Key, UMaterialInterface* Material)
{
	static TMap<FString, UStaticMesh*> Meshes;
	if (UStaticMesh** Cached = Meshes.Find(Key)) return *Cached;
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *(Directory() / TEXT("runtime") / (Key + TEXT(".mesh")))) || Bytes.Num() < 12) return nullptr;
	FMemoryReader Reader(Bytes);
	uint32 Magic, Boxes, Count;
	Reader << Magic << Boxes << Count;
	if (Magic != 0x324d4e50 || Boxes > 128 || Count != 3) return nullptr;
	TArray<FKBoxElem> Hulls;
	for (uint32 I = 0; I < Boxes; ++I)
	{
		float P[6]{};
		Reader.Serialize(P, sizeof(P));
		if (Reader.IsError()) return nullptr;
		FKBoxElem Box;
		Box.Center = FVector(P[0],P[1],P[2]) * 100.0;
		Box.X = P[3]*100; Box.Y = P[4]*100; Box.Z = P[5]*100;
		if (FMath::Min3(Box.X,Box.Y,Box.Z) > 0.01f) Hulls.Add(Box);
	}
	TArray<simcore::scenery::TriMesh> Lods;
	TArray<TArray<FVector3f>> Coordinates;
	for (uint32 I = 0; I < Count; ++I)
	{
		uint32 Vertices = 0, Faces = 0;
		Reader << Vertices << Faces;
		if (Reader.IsError() || Vertices > 1000000 || Faces > 1000000 || !Vertices || !Faces ||
			Reader.TotalSize() - Reader.Tell() < int64(Vertices)*48 + int64(Faces)*12) return nullptr;
		auto& Data = Lods.AddDefaulted_GetRef();
		auto& UV = Coordinates.AddDefaulted_GetRef();
		UV.Reserve(Vertices);
		Data.positions.reserve(Vertices);
		Data.normals.reserve(Vertices);
		Data.colours.reserve(Vertices);
		for (uint32 V = 0; V < Vertices; ++V)
		{
			float P[12];
			Reader.Serialize(P, sizeof(P));
			Data.positions.push_back({P[0],P[1],P[2]});
			Data.normals.push_back({P[3],P[4],P[5]});
			Data.colours.push_back({P[6],P[7],P[8]});
			UV.Add(FVector3f(P[9],P[10],P[11]));
		}
		Data.indices.resize(Faces*3);
		Reader.Serialize(Data.indices.data(), int64(Faces)*12);
		for (auto Index : Data.indices) if (Index >= Vertices) return nullptr;
	}
	if (Reader.IsError() || !Reader.AtEnd()) return nullptr;
	const float Thresholds[] = {1.0f, .105f, .027f};
	auto* Mesh = FSimRuntimeMesh::Build(Lods, TEXT("Pannonia_") + Key, Material, MakeArrayView(Thresholds), NAME_None, &Coordinates);
	if (!Mesh) return nullptr;
	if (!Hulls.IsEmpty())
	{
		Mesh->CreateBodySetup();
		UBodySetup* Body = Mesh->GetBodySetup();
		Body->AggGeom.BoxElems = MoveTemp(Hulls);
		Body->CollisionTraceFlag = CTF_UseSimpleAsComplex;
		Body->CreatePhysicsMeshes();
	}
	Meshes.Add(Key, Mesh);
	return Mesh;
}

std::set<simcore::scenery::LocationKey> BuildModels(AActor& Owner, const simcore::MapFrameLink& Link,
	const simcore::scenery::PlacementSet& Plan, bool bCollision,
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>>& Parts, int32& BoxCount, FSimCivicPower* Power)
{
	std::set<simcore::scenery::LocationKey> Replaced;
	auto* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/PannoniaScenery/M_PannoniaG.M_PannoniaG"));
	if (!Material) return Replaced;
	const double Start = FPlatformTime::Seconds();
	int32 Placed = 0, Groups = 0, Colliding = 0;
	const FSimSceneryWindow LocalView(Owner.GetWorld(), Link);
	for (const auto& Pair : Plan.models)
	{
		const double PlacementRadius = Pair.first[0]=='B' ? 8000. : 6000.;
		const auto Visible = [&](const auto& Item)
		{
			const auto P = Item.Pivot();
			return LocalView.Contains(P.east_m,P.north_m,PlacementRadius);
		};
		if (FSimSceneryWindow::Enabled() && !std::any_of(Pair.second.begin(), Pair.second.end(), Visible)) continue;
		const FString Id(UTF8_TO_TCHAR(Pair.first.c_str()));
		auto* Mesh = MeshFor(Id, Material);
		if (!Mesh) { UE_LOG(LogSAM3D, Warning, TEXT("Pannonia: missing %s"), *Id); continue; }
		const bool bBuilding = Pair.first[0]=='B';
		const bool bSolid = bCollision && Mesh->GetBodySetup() && !Mesh->GetBodySetup()->AggGeom.BoxElems.IsEmpty();
		auto* H = NewObject<UHierarchicalInstancedStaticMeshComponent>(&Owner);
		H->SetupAttachment(Owner.GetRootComponent());
		H->SetStaticMesh(Mesh);
		H->SetCanEverAffectNavigation(false);
		H->SetCollisionEnabled(bSolid ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		H->SetCastShadow(bBuilding || Mesh->GetBounds().SphereRadius > 200.0);
		const float Radius = static_cast<float>(Mesh->GetBounds().SphereRadius);
		const float Cull = bBuilding ? FMath::Clamp(Radius * 1200.0f, 900000.0f, 5000000.0f)
			: FMath::Clamp(Radius * 570.0f, 10000.0f, 280000.0f);
		H->SetCullDistances(int32(Cull * .88f), int32(Cull));
		// Contiguous owner tiles within one mesh batch. HISM handles spatial
		// subdivision without creating thousands of one-instance components.
		std::map<std::pair<int,int>,TArray<FTransform>> Tiles;
		std::map<std::pair<int,int>,TArray<const simcore::scenery::PlacedModel*>> Meters;
		for (const auto& Item : Pair.second)
		{
			if (FSimSceneryWindow::Enabled() && !Visible(Item)) continue;
			const auto P = Item.Pivot();
			simcore::Vec3 E,N,U;
			Link.AxesAt(P.east_m, P.north_m, E,N,U);
			const auto F = E * FMath::Cos(Item.angle) + N * FMath::Sin(Item.angle);
			const auto R = FRotationMatrix::MakeFromXZ(FVector(F.y,F.x,F.z), FVector(U.y,U.x,U.z)).ToQuat();
			const auto At = USimWorldSubsystem::EnuToUnreal(Link.GroundPoint(P.east_m,P.north_m,Item.h));
			Tiles[{Item.tile_x, Item.tile_y}].Emplace(R, At, FVector(Item.sx,Item.sy,Item.sz));
			if (Power) Meters[{Item.tile_x, Item.tile_y}].Add(&Item);
			if (bBuilding && Item.role=="skin") Replaced.insert(Item.host);
		}
		TArray<FTransform> Instances;
		if (!FSimSceneryWindow::Enabled()) Instances.Reserve(int32(Pair.second.size()));
		TArray<const simcore::scenery::PlacedModel*> Ordered;
		for (auto& Tile : Tiles)
		{
			Instances.Append(Tile.second);
			if (Power) Ordered.Append(Meters.at(Tile.first));
		}
		if (Power) Power->Bind(H,Ordered,Instances);
		H->RegisterComponent();
		H->AddInstances(Instances,false,true,false);
		Parts.Add(H);
		Placed += Instances.Num();
		if (bSolid) Colliding += Instances.Num();
		++Groups;
	}
	BoxCount += Placed;
	UE_LOG(LogSAM3D,Log,TEXT("Pannonia: %d instances, %d hosts replaced, %d HISM groups, %d collision instances (%.2fs)"),
		Placed, int32(Replaced.size()), Groups, Colliding, FPlatformTime::Seconds()-Start);
	return Replaced;
}
}
