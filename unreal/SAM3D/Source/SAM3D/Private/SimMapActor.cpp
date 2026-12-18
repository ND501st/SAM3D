#include "SimMapActor.h"
#include "SimFieldGround.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Paths.h"
#include "Async/ParallelFor.h"
#include "ProceduralMeshComponent.h"
#include "Engine/GameInstance.h"
#include "SAM3D.h"
#include "SimAirCampaignSubsystem.h"
#include "SimBasicModels.h"
#include "SimClutterRing.h"
#include "SimVegetation.h"
#include "SimCoreIncludes.h"
#include "SimMapAssets.h"
#include "SimPannonia.h"
#include "SimCivicPower.h"
#include "simcore/scenery/clutter.hpp"
#include "simcore/scenery/plots.hpp"
#include "simcore/scenery/views.hpp"
#include "simcore/scenery/country_surface.hpp"
#include "simcore/scenery/landscape_mask.hpp"
#include "simcore/scenery/stream_surface.hpp"
#include "simcore/scenery/pass_tunnel.hpp"
#include "simcore/scenery/bridge_span.hpp"
#include "simcore/scenery/town_trees.hpp"
#include "simcore/scenery/river_port.hpp"
#include "TextureResource.h"
#include "UObject/Package.h"
#include "simcore/scenery/standing_crops.hpp"
#include "simcore/scenery/tree_tint.hpp"
#include "SimWorldSubsystem.h"
#include "SimSceneryWindow.h"
#include "HAL/PlatformMemory.h"
#include "Misc/CoreDelegates.h"
#include "RenderingThread.h"
#include "UObject/GarbageCollection.h"
#include "UnrealClient.h"
#include "EngineUtils.h"
#include "SimSkyWeatherActor.h"
#include "SimLocalWeather.h"
#include "SimRainField.h"
#include "UObject/UObjectIterator.h"

namespace
{
	// Abort a guarded game session before a new phase can consume the desktop's reserve.
	// The launcher also monitors commit while long asynchronous loads are in progress.
	bool SceneryMemory(const TCHAR* Phase)
	{
		if (!FSimSceneryWindow::Enabled()) return true;
		const FPlatformMemoryStats Stats = FPlatformMemory::GetStats();
		constexpr uint64 MB = 1024ull * 1024ull;
		if (Phase)
			UE_LOG(LogSAM3D, Log, TEXT("Local scenery %s: process %llu MiB, free commit %llu MiB, free RAM %llu MiB"),
				Phase, Stats.UsedVirtual/MB, Stats.AvailableVirtual/MB, Stats.AvailablePhysical/MB);
#if PLATFORM_WINDOWS
		if ((Stats.AvailableVirtual && Stats.AvailableVirtual < 5120 * MB) ||
			(Stats.AvailablePhysical && Stats.AvailablePhysical < 2048 * MB))
		{
			UE_LOG(LogSAM3D, Error, TEXT("Local scenery: insufficient memory reserve. Exiting the preview."));
			FGenericPlatformMisc::RequestExit(false);
			return false;
		}
#endif
		return true;
	}

	bool FleetStudioLocalGround()
	{
		return FParse::Param(FCommandLine::Get(), TEXT("FleetStudioReview")) &&
			FParse::Param(FCommandLine::Get(), TEXT("FleetStudioLite"));
	}

	// Two sections per map level, independent of the number of reaches.
	// The compact UV attributes avoid half-float drift on long rivers.
	struct FReachSections
	{
		struct FLayer
		{
			TArray<FVector> Positions,Normals;
			TArray<FVector2D> Directions,Profiles;
			TArray<int32> Indices;
			UMaterialInterface* Material=nullptr;

			void Append(const simcore::scenery::ReachVertex* Points,int32 Count,int32 Stride,bool bFirst,
				const FVector2D& Flow,TFunctionRef<FVector(double,double,double)> GroundPoint)
			{
				const int32 Base=Positions.Num();
				for (int32 I=0;I<Count;++I)
				{
					const auto& P=Points[I];
					Positions.Add(GroundPoint(P.east_m,P.north_m,P.level_m));
					Normals.Add(FVector::UpVector);
					Directions.Add(Flow);
					Profiles.Emplace(P.edge_m,P.response);
					if (!bFirst && I>0)
					{
						const int32 A=Base+I-1-Stride,B=A+Stride;
						Indices.Append({A,A+1,B,A+1,B+1,B});
					}
				}
			}
			void Submit(UProceduralMeshComponent* Mesh,int32& Slot)
			{
				if (Indices.IsEmpty()) return;
				const TArray<FVector2D> Empty;
				Mesh->CreateMeshSection_LinearColor(Slot,Positions,Indices,Normals,Directions,Profiles,Empty,Empty,
					TArray<FLinearColor>(),TArray<FProcMeshTangent>(),false);
				Mesh->SetMaterial(Slot++,Material);
			}
		};
		FLayer Wet,Dry;
		simcore::scenery::ChannelMouths Mouths;
		simcore::mapgeo::SegmentIndex FixedBanks{160.};
		FReachSections(const simcore::MapData& M,const simcore::scenery::PlacementSet* Plan)
		{
			Wet.Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/PannoniaScenery/M_RiverReach.M_RiverReach"),nullptr,LOAD_Quiet);
			Dry.Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/PannoniaScenery/M_RiverBank.M_RiverBank"),nullptr,LOAD_Quiet);
			if (Plan) for (const auto& Q:Plan->quays)
				FixedBanks.Add({Q.Point(-63,0),Q.Point(63,0)},12.);
			for (const auto& C:M.Layout().crossings)
			{
				const double L=C.half_length_m+23.;
				const double X=L*FMath::Sin(C.heading_rad),Y=L*FMath::Cos(C.heading_rad);
				FixedBanks.Add({{C.at.east_m-X,C.at.north_m-Y},{C.at.east_m+X,C.at.north_m+Y}},C.width_m*.5+12.);
			}
		}
		bool Ready() const { return Wet.Material && Dry.Material; }
		void Append(const simcore::MapStrip& S,bool bFar,TFunctionRef<double(double,double)> HeightAt,
			TFunctionRef<FVector(double,double,double)> GroundPoint,TFunctionRef<simcore::MapPoint(double,double)> ToMapPoint)
		{
			bool bFirst=true;
			simcore::scenery::SampleReach(S,bFar,HeightAt,[&](double E,double N)
			{
				const auto P=ToMapPoint(E,N);
				return FixedBanks.Near(P.east_m,P.north_m,.5);
			},[&](const simcore::scenery::ReachRow& Row)
			{
				const FVector2D Flow(Row.flow_n,Row.flow_e);
				Wet.Append(Row.water,5,5,bFirst,Flow,GroundPoint);
				if (Row.margins)
				{
					Dry.Append(Row.left,3,6,bFirst,Flow,GroundPoint);
					Dry.Append(Row.right,3,6,bFirst,Flow,GroundPoint);
				}
				bFirst=false;
			},&Mouths);
		}
		void Submit(UProceduralMeshComponent* Mesh,int32& Slot)
		{
			Wet.Submit(Mesh,Slot);
			Dry.Submit(Mesh,Slot);
			UE_LOG(LogSAM3D,Log,TEXT("River surface %s: %d wet triangles, %d bank triangles, native material %d"),
				*GetNameSafe(Mesh),Wet.Indices.Num()/3,Dry.Indices.Num()/3,Ready()?1:0);
		}
	};

	// Half precision UVs lose the fractional repeat on a long road. Duplicate
	// only the seam pair and subtract whole repeats on both sides of each run.
	void StripTriangles(int32 Base, int32 Pairs, TArray<FVector>& Positions, TArray<FVector>& Normals,
		TArray<FVector2D>& UV, TArray<int32>& Indices, TArray<FVector2D>* Slices = nullptr, const TArray<uint8>* Gaps = nullptr)
	{
		double Origin = 0;
		for (int32 I = 0; I + 1 < Pairs; ++I)
		{
			int32 A = Base + I*2;
			const int32 B = A+2;
			const double U = UV[A].X + Origin;
			if (UV[B].X - Origin > 24.0 && UV[A].X >= 1.0)
			{
				Origin = FMath::FloorToDouble(U);
				for (int J = 0; J < 2; ++J)
				{
					const FVector P = Positions[A+J], N = Normals[A+J];
					Positions.Add(P);
					Normals.Add(N);
					UV.Emplace(U-Origin,J);
					if (Slices) { const FVector2D S = (*Slices)[A+J]; Slices->Add(S); }
				}
				A = Positions.Num()-2;
			}
			UV[B].X -= Origin;
			UV[B+1].X -= Origin;
			if (!Gaps || !Gaps->IsValidIndex(I) || !(*Gaps)[I]) Indices.Append({A,A+1,B,A+1,B+1,B});
		}
	}

	FVector ToUnreal(const simcore::Vec3& Enu) { return USimWorldSubsystem::EnuToUnreal(Enu); }

	// An ENU direction as an Unreal direction (X north, Y east, Z up; no scale).
	FVector DirToUnreal(const simcore::Vec3& D) { return FVector(D.y, D.x, D.z); }

	// The colour each kind of box is drawn in: flat, a little muted, so the shapes read and nothing else.
	FLinearColor PartColour(simcore::MapPart P)
	{
		using simcore::MapPart;
		switch (P)
		{
		case MapPart::House: return FLinearColor(0.62f, 0.52f, 0.38f);
		case MapPart::Flats: return FLinearColor(0.52f, 0.52f, 0.50f);
		case MapPart::Industrial: return FLinearColor(0.42f, 0.40f, 0.37f);
		case MapPart::Farm: return FLinearColor(0.55f, 0.45f, 0.32f);
		case MapPart::Military: return FLinearColor(0.27f, 0.31f, 0.21f);
		case MapPart::Hangar: return FLinearColor(0.36f, 0.38f, 0.35f);
		case MapPart::Shelter: return FLinearColor(0.35f, 0.37f, 0.31f);
		case MapPart::Tower: return FLinearColor(0.75f, 0.72f, 0.64f);
		case MapPart::Station: return FLinearColor(0.55f, 0.36f, 0.27f);
		case MapPart::Tank: return FLinearColor(0.62f, 0.62f, 0.58f);
		case MapPart::Chimney: return FLinearColor(0.45f, 0.25f, 0.20f);
		case MapPart::CoolingTower: return FLinearColor(0.60f, 0.60f, 0.57f);
		case MapPart::Bridge: return FLinearColor(0.42f, 0.42f, 0.42f);
		case MapPart::Canopy: return FLinearColor(0.09f, 0.17f, 0.06f);
		case MapPart::Marsh: return FLinearColor(0.20f, 0.26f, 0.15f);
		case MapPart::Revetment: return FLinearColor(0.33f, 0.27f, 0.18f);
		case MapPart::Pad: return FLinearColor(0.36f, 0.33f, 0.27f);
		case MapPart::Runway: return FLinearColor(0.38f, 0.38f, 0.37f);
		case MapPart::Mast: return FLinearColor(0.20f, 0.20f, 0.20f);
		case MapPart::Tent: return FLinearColor(0.27f, 0.31f, 0.20f);
		case MapPart::Bunker: return FLinearColor(0.28f, 0.30f, 0.22f);
		case MapPart::Launcher: return FLinearColor(0.24f, 0.29f, 0.18f);
		case MapPart::TreeRow: return FLinearColor(0.09f, 0.17f, 0.06f);
		case MapPart::Count: break;
		}
		return FLinearColor::Gray;
	}

	FLinearColor SurfaceColour(simcore::MapSurface S)
	{
		using simcore::MapSurface;
		switch (S)
		{
		case MapSurface::Water: return FLinearColor(0.05f, 0.11f, 0.15f);
		case MapSurface::MainRoad: return FLinearColor(0.16f, 0.16f, 0.16f);
		case MapSurface::Road: return FLinearColor(0.22f, 0.22f, 0.21f);
		case MapSurface::Track: return FLinearColor(0.33f, 0.27f, 0.18f);
		case MapSurface::Rail: return FLinearColor(0.20f, 0.17f, 0.14f);
		}
		return FLinearColor::Gray;
	}

	// Ground colours: farmland in big patches (fields, a few tints), greener low by the river, browner up the hills.
	FLinearColor GroundColour(const simcore::MapDef& Def, double E, double N, double H)
	{
		static const FLinearColor Fields[] = {
			FLinearColor(0.20f, 0.26f, 0.10f), FLinearColor(0.26f, 0.28f, 0.12f), FLinearColor(0.30f, 0.27f, 0.15f),
			FLinearColor(0.17f, 0.23f, 0.09f), FLinearColor(0.33f, 0.30f, 0.19f)};
		const uint64 Seed = Def.seed ^ 0xF1E1Dull;
		const double U = simcore::noise::Value(Seed, E, N, 450.0);
		FLinearColor C = Fields[FMath::Clamp(static_cast<int32>(U * 5.0), 0, 4)];
		const double Rise = FMath::Clamp((H - Def.base_m) / 60.0, -0.3, 1.0);
		C = FMath::Lerp(C, FLinearColor(0.30f, 0.27f, 0.18f), static_cast<float>(FMath::Max(0.0, Rise) * 0.4));
		if (Rise < 0.0)
		{
			C = FMath::Lerp(C, FLinearColor(0.13f, 0.20f, 0.08f), static_cast<float>(-Rise * 2.0));
		}
		return C;
	}

	// The country's land cover over the fields' colour (docs/COUNTRY_MAP.md): reed beds and wet meadow, woods, water.
	FLinearColor CoverTint(const FLinearColor& Fields, const char* Cover)
	{
		if (FCStringAnsi::Strcmp(Cover, "marsh") == 0)
		{
			return FMath::Lerp(Fields, FLinearColor(0.16f, 0.20f, 0.12f), 0.7f);
		}
		if (FCStringAnsi::Strcmp(Cover, "forest") == 0)
		{
			return FLinearColor(0.07f, 0.13f, 0.05f);
		}
		if (FCStringAnsi::Strcmp(Cover, "lake") == 0 || FCStringAnsi::Strcmp(Cover, "river") == 0)
		{
			return SurfaceColour(simcore::MapSurface::Water);
		}
		return Fields;
	}

	FLinearColor Linear(const std::array<float, 3>& C) { return FLinearColor(C[0], C[1], C[2]); }

	// The dressing is built once per map (a second or two) and kept while the map is: every raid's level on it shares it.
	struct FSimDressingCache
	{
		std::weak_ptr<const simcore::MapData> Map;
		FString RulesPath;
		std::shared_ptr<const simcore::scenery::DressingRules> Rules;
		std::shared_ptr<const simcore::scenery::CoverRaster> Cover;
		std::shared_ptr<const simcore::scenery::MapDressing> Dressing;
	};
	FSimDressingCache GSimDressingCache;

	// The day of the year the ground's crops are read on: the scenario's date (15 October, day 288, the sky clock's default,
	// without a scenario). The crop calendar (simcore/scenery/ground_layers.hpp) turns it into each field's layer.
	// Render-only field study. Never change the scenario clock in play.
	bool SummerStudy()
	{
		static const bool bStudy = []()
		{
			FString Folder;
			return FParse::Param(FCommandLine::Get(), TEXT("SimSummerPlots"))
				&& FParse::Value(FCommandLine::Get(), TEXT("SimMapShots="), Folder) && !Folder.IsEmpty();
		}();
		return bStudy;
	}

	int GroundDay(const UWorld* World)
	{
		if (SummerStudy()) return 171;
		simcore::SkyClock Clock;
		if (USimWorldSubsystem* Sim = World != nullptr ? World->GetSubsystem<USimWorldSubsystem>() : nullptr)
		{
			Sim->GetSkyClock(Clock);
		}
		return Clock.day_of_year;
	}

	// The ground's layer mask as a texture (roadmap T1): a texel per land cover cell, unfiltered (the material reads the
	// four cells round a point itself), row 0 the southernmost, as simcore bakes it.
	UTexture2D* MaskTexture(const simcore::scenery::GroundMask& Mask, bool bLinear = false)
	{
		if (Mask.cols <= 0 || Mask.rows <= 0 || Mask.cols > 16384 || Mask.rows > 16384)
		{
			return nullptr;
		}
		UTexture2D* T = UTexture2D::CreateTransient(Mask.cols, Mask.rows, PF_B8G8R8A8,
			MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), FName(*FString::Printf(TEXT("GroundMask_%hs"), Mask.id.c_str()))));
		if (T == nullptr || T->GetPlatformData() == nullptr || T->GetPlatformData()->Mips.Num() == 0)
		{
			return nullptr;
		}
		T->Filter = bLinear ? TF_Bilinear : TF_Nearest;
		T->SRGB = false;
		T->AddressX = TA_Clamp;
		T->AddressY = TA_Clamp;
		T->NeverStream = true;
		T->CompressionSettings = TC_VectorDisplacementmap;
		FTexture2DMipMap& Mip = T->GetPlatformData()->Mips[0];
		uint8* Out = static_cast<uint8*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
		const int64 Count = static_cast<int64>(Mask.cols) * Mask.rows;
		for (int64 I = 0; I < Count; ++I)
		{
			// simcore's RGBA to the texture's BGRA.
			Out[I * 4 + 0] = Mask.texels[I * 4 + 2];
			Out[I * 4 + 1] = Mask.texels[I * 4 + 1];
			Out[I * 4 + 2] = Mask.texels[I * 4 + 0];
			Out[I * 4 + 3] = Mask.texels[I * 4 + 3];
		}
		Mip.BulkData.Unlock();
		T->UpdateResource();
		return T;
	}
}

ASimMapActor::ASimMapActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.0f;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
}

FString ASimMapActor::FindDataDirectory()
{
	// The repo's data folder: <project>/../../data (as USimWorldSubsystem finds it).
	return FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT(".."), TEXT(".."), TEXT("data")));
}

void ASimMapActor::BeginPlay()
{
	Super::BeginPlay();
	SetActorTransform(FTransform::Identity);  // the meshes are in the sim's frame: the actor stays at the origin
	// The level's drawn ground is this map's: entities are put on it by GroundAt, not by traces (roadmap R5).
	if (USimWorldSubsystem* Sim = GetWorld() != nullptr ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr)
	{
		Sim->SetGroundMap(this);
	}
	CheckTimer = 0.0f;
	if (FParse::Value(FCommandLine::Get(), TEXT("SimMapShots="), ShotFolder) && !ShotFolder.IsEmpty())
	{
		ShotIndex = 0;
		ShotTimer = 12.0f;  // the scenario loads, the map is drawn, the ground's collision cooks, the sky captures
	}
}

void ASimMapActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	FCoreDelegates::OnBeginFrame.Remove(PendingSceneryReload);
	PendingSceneryReload.Reset();
	if (USimWorldSubsystem* Sim = GetWorld() != nullptr ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr)
	{
		if (Sim->GetGroundMap() == this)
		{
			Sim->SetGroundMap(nullptr);
		}
	}
	Super::EndPlay(EndPlayReason);
}

// -SimFoliageTravel with -SimShotSet=plots. Resolve sites once, then keep site
// searches, screenshot readbacks and file I/O out of the measured intervals.
struct FSimFoliageTravel
{
	struct FRoute
	{
		FString Name;
		FVector2D End, Direction;
		float Fov;
		bool bHigh;
		// Map east, north, road elevation and cumulative horizontal distance.
		TArray<FVector4d> Road;
		double StartM = 0.;

		FVector RoadEye(const simcore::MapData& MapData, double DistanceM) const
		{
			int32 Low = 0, High = Road.Num() - 1;
			while (High - Low > 1)
			{
				const int32 Mid = (Low + High) / 2;
				if (Road[Mid].W < DistanceM) Low = Mid;
				else High = Mid;
			}
			const auto& A = Road[Low];
			const auto& B = Road[High];
			const double Alpha = FMath::Clamp((DistanceM - A.W) / (B.W - A.W), 0., 1.);
			const double E = FMath::Lerp(A.X, B.X, Alpha), N = FMath::Lerp(A.Y, B.Y, Alpha);
			const double Lift = FMath::Lerp(A.Z - MapData.GroundHeight(A.X, A.Y), B.Z - MapData.GroundHeight(B.X, B.Y), Alpha);
			const double H = Lift >= 1. ? FMath::Lerp(A.Z, B.Z, Alpha) : MapData.GroundHeight(E, N) + Lift;
			return FVector(E, N, H);
		}

		// Resolve the nearest sufficiently long road to this existing plot.
		// Follow the live strip, including bends and elevated crossings.
		bool FindRoad(const simcore::MapData& MapData, double LengthM)
		{
			double Best = TNumericLimits<double>::Max();
			FString RoadName;
			for (const auto& Strip : MapData.Layout().strips)
			{
				if (Strip.surface != simcore::MapSurface::Road && Strip.surface != simcore::MapSurface::MainRoad) continue;
				double Along = 0., Closest = Best, Station = 0.;
				TArray<FVector4d> Points;
				for (const auto& P : Strip.points)
				{
					if (!Points.IsEmpty())
					{
						const auto& Prev = Points.Last();
						const FVector2D A(Prev.X, Prev.Y), Segment(P.x - Prev.X, P.y - Prev.Y);
						const double Len = Segment.Size();
						if (Len < .01) continue;
						const double T = FMath::Clamp(FVector2D::DotProduct(End - A, Segment) / (Len * Len), 0., 1.);
						const double D = (End - A - T * Segment).SizeSquared();
						if (D < Closest)
						{
							Closest = D;
							Station = Along + T * Len;
						}
						Along += Len;
					}
					Points.Emplace(P.x, P.y, P.z, Along);
				}
				if (Along < LengthM + 30. || Closest >= Best) continue;
				Best = Closest;
				Road = MoveTemp(Points);
				RoadName = UTF8_TO_TCHAR(Strip.id.c_str());
				StartM = FMath::Clamp(Station - LengthM * .5, 0., Along - LengthM - 30.);
			}
			if (Road.IsEmpty()) return false;
			UE_LOG(LogSAM3D, Log, TEXT("Foliage road %s on %s from %.1f m for %.1f m"), *Name, *RoadName, StartM, LengthM);
			return true;
		}
	};
	double DriveSeconds = 0.;
	static constexpr double SpeedMps = 16.;
	TArray<FRoute> Routes;
	TWeakObjectPtr<USimClutterRing> Ring;
	FString Rows;
	int32 Route = 0;
	bool bThenShots = false, bFinished = false;
	double Start = 0., Last = 0.;
};

void ASimMapActor::RunFoliageTravel()
{
	auto& Test = *Travel;
	if (!Test.Routes.IsValidIndex(Test.Route) || !GroundLink)
	{
		UE_LOG(LogSAM3D, Log, TEXT("Foliage travel complete (%d routes)"), Test.Route);
		if (Test.bThenShots && GroundLink)
		{
			Test.bFinished = true;
			ShotTimer = 1.5f;
			return;
		}
		ShotIndex = -1;
		FGenericPlatformMisc::RequestExit(false);
		return;
	}
	const auto& Route = Test.Routes[Test.Route];
	const double Now = FPlatformTime::Seconds();
	const bool bCut = Test.Start == 0.;
	if (bCut)
	{
		Test.Start = Now + (Test.Route == 0 ? 12. : 3.);
		Test.Last = Now;
		Test.Rows.Reset(Route.Road.IsEmpty() ? 100000 : 1600000);
		Test.Rows += TEXT("elapsed_s,wall_ms,gpu_ms,game_ms,render_ms,upload,plants,scatter_ms,swap_ms,queue_ms,recipe_ms,hits,misses,cache_bytes,east_m,north_m,lag_m\n");
	}
	const double Elapsed = Now - Test.Start;
	const bool bDrive = !Route.Road.IsEmpty();
	const double Seconds = bDrive ? Test.DriveSeconds : 10.;
	const double Remaining = 1. - FMath::Clamp(Elapsed / Seconds, 0., 1.);
	const double Station = Route.StartM + (1. - Remaining) * Seconds * FSimFoliageTravel::SpeedMps;
	const FVector Car = bDrive ? Route.RoadEye(*Map, Station) : FVector::ZeroVector;
	const FVector2D Position = bDrive ? FVector2D(Car.X, Car.Y) :
		Route.End - Route.Direction * (Remaining * (Route.bHigh ? 240. : 120.));
	if (Test.Last >= Test.Start)
	{
		const auto Upload = Test.Ring.IsValid() ? Test.Ring->LastUpload() : USimClutterRing::FUpload{};
		Test.Rows += FString::Printf(TEXT("%.5f,%.3f,%.3f,%.3f,%.3f,%d,%d,%.3f,%.3f,%.3f,%.3f,%d,%d,%d,%.3f,%.3f,%.3f\n"),
			Elapsed, (Now - Test.Last) * 1000., FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()),
			FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime),
			Upload.Number, Upload.Count, Upload.ScatterMs, Upload.SwapMs, Upload.QueueMs, Upload.RecipeMs,
			Upload.Reused, Upload.Generated, Upload.CacheBytes, Position.X, Position.Y,
			(Position - FVector2D(Upload.East, Upload.North)).Size());
	}
	Test.Last = Now;
	if (Elapsed >= Seconds)
	{
		const FString Path = FPaths::Combine(ShotFolder, Route.Name + TEXT(".csv"));
		if (!FFileHelper::SaveStringToFile(Test.Rows, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
			UE_LOG(LogSAM3D, Error, TEXT("Could not write %s"), *Path);
		UE_LOG(LogSAM3D, Log, TEXT("Foliage travel recorded %s"), *Route.Name);
		++Test.Route;
		Test.Start = 0.;
		return;
	}
	const auto At = [&](FVector2D XY, double Up)
	{
		return ToUnreal(GroundLink->GroundPoint(XY.X, XY.Y, Map->GroundHeight(XY.X, XY.Y) + Up));
	};
	const auto RoadPoint = [&](const FVector& Point, double Height)
	{
		return ToUnreal(GroundLink->GroundPoint(Point.X, Point.Y, Point.Z + Height));
	};
	const FVector From = bDrive ? RoadPoint(Car, 1.75) : At(Position, Route.bHigh ? 8. + 37. * Remaining : 1.75);
	const FVector To = bDrive ? RoadPoint(Route.RoadEye(*Map, Station + 25.), 1.45) :
		At(Position + Route.Direction * (Route.bHigh ? 80. : 28.), Route.bHigh ? 2. : 1.45);
	if (!ShotCamera) ShotCamera = GetWorld()->SpawnActor<ACameraActor>(From, (To - From).Rotation());
	ShotCamera->SetActorLocationAndRotation(From, (To - From).Rotation());
	if (bCut)
	{
		ShotCamera->GetCameraComponent()->SetFieldOfView(Route.Fov);
		if (auto* Pc = UGameplayStatics::GetPlayerController(this, 0))
		{
			Pc->SetViewTarget(ShotCamera);
			if (Pc->MyHUD) Pc->MyHUD->bShowHUD = false;
		}
	}
}

void ASimMapActor::RunShots(float DeltaSeconds)
{
	// Views: a camera over the map's (east, north) km, metres above the ground there, looking at another point.
	struct FView
	{
		FString Name;
		double E, N, Up, Te, Tn, TUp;
		double FovDeg = 0.0;  // 0: the camera's own (90)
	};
	static const FView Views[] = {
		{TEXT("battery"), 5.75, -9.05, 4.0, 12.0, -6.0, 30.0},
		{TEXT("kesmark"), 5.0, -4.5, 300.0, 9.0, -1.0, 0.0},
		{TEXT("bridges"), 10.5, -8.5, 120.0, 13.0, -5.0, 0.0},
		{TEXT("woods"), -16.0, -6.0, 60.0, 9.0, -1.0, 20.0},
		{TEXT("aerial"), -6.0, -16.0, 3000.0, 6.0, -2.0, 0.0},
		{TEXT("high"), -20.0, -30.0, 9000.0, 25.0, 20.0, 0.0},
		{TEXT("country"), -20.0, -260.0, 90000.0, -10.0, 10.0, 0.0},  // the whole country from very high in the south
		{TEXT("refinery"), 33.3, 39.2, 250.0, 34.0, 40.0, 0.0},
		{TEXT("capital"), 26.0, 44.0, 3000.0, 36.0, 58.0, 0.0},
		{TEXT("reservoir"), 47.5, 104.0, 400.0, 52.5, 120.0, 100.0},      // up the Rava's gorge to the reservoir above the dam
		{TEXT("border_range"), 30.0, 112.0, 900.0, 45.0, 126.0, 300.0},   // the border range against the Pact
		{TEXT("lake_siro"), -78.0, -8.0, 600.0, -78.0, 2.0, 0.0},         // Lake Siro in its reeds
	};
	if (ShotIndex < 0 || !Map || BuiltFor.X > 1e8)
	{
		return;
	}
	if (Travel && !Travel->bFinished)
	{
		RunFoliageTravel();
		return;
	}
	// And R6's close views, found on the map as it is laid out: a tree at a wood's edge in the Lazne woods, a street of
	// Kesmark, a bridge's pier from the bank, the capital from 150 m.
	TArray<FView> All(Views, UE_ARRAY_COUNT(Views));
	if (Dressing && !Dressing->trees.empty())
	{
		const simcore::scenery::TreeInstance* Best = nullptr;
		double BestD = 1e18;
		for (const simcore::scenery::TreeInstance& T : Dressing->trees)
		{
			const double Dd = FMath::Square(T.east_m + 11000.0) + FMath::Square(T.north_m + 3000.0);
			if (Dd < BestD)
			{
				BestD = Dd;
				Best = &T;
			}
		}
		const double E = Best->east_m / 1000.0, N = Best->north_m / 1000.0;
		All.Add(FView{TEXT("tree"), E, N - 0.03, 1.7, E, N, 0.6 * Best->height_m});
	}
	for (const simcore::MapSettlementDef& S : Map->Def().settlements)
	{
		if (S.id == "kesmark")
		{
			const double E = S.centre.east_m / 1000.0, N = S.centre.north_m / 1000.0;
			All.Add(FView{TEXT("street"), E - 0.05, N, 1.7, E + 0.25, N, 2.0});
		}
	}
	if (!Map->Layout().crossings.empty())
	{
		const simcore::MapCrossing& C = Map->Layout().crossings.front();
		const double E = C.at.east_m / 1000.0, N = C.at.north_m / 1000.0;
		const double Se = FMath::Sin(C.heading_rad), Sn = FMath::Cos(C.heading_rad);
		// From 60 m off the bridge's side, a little above the water, at its middle.
		All.Add(FView{TEXT("bridge_pier"), E + 0.06 * Sn, N - 0.06 * Se, 2.5, E, N, 2.0});
	}
	if (!Map->Def().detail_settlements.empty())
	{
		const simcore::MapSettlementDef& S = Map->Def().detail_settlements.front();
		const double E = S.centre.east_m / 1000.0, N = S.centre.north_m / 1000.0;
		All.Add(FView{TEXT("capital_150m"), E, N - 1.5, 150.0, E, N, 0.0});
	}
	// Track T's furrows (docs/scenery/TERRAIN_ROADMAP.md, view V1): 1.7 m over the turned field nearest the battery, well
	// inside it, looking along its furrows. The ground material turns a field's texture with them, so they run straight
	// ahead.
	if (bTexturedGround && GroundLayers && Cover && DressRules)
	{
		const int Day = GroundDay(GetWorld());
		const double Be = 5750.0, Bn = -9050.0, Reach = 1500.0;
		double BestD = 1e18, Fe = 0.0, Fn = 0.0, Fh = 0.0;
		for (const simcore::scenery::CoverGrid& G : Cover->grids)
		{
			for (int32 Row = 0; Row < G.rows; Row += 2)
			{
				const double Cn = G.CentreNorth(Row);
				if (FMath::Abs(Cn - Bn) > Reach)
				{
					continue;
				}
				for (int32 Col = 0; Col < G.cols; Col += 2)
				{
					const double Ce = G.CentreEast(Col);
					const double D = FMath::Square(Ce - Be) + FMath::Square(Cn - Bn);
					const std::size_t I = G.Index(Col, Row);
					if (D >= BestD || D > Reach * Reach || G.cover[I] != static_cast<std::uint8_t>(simcore::scenery::Cover::Field))
					{
						continue;
					}
					const int Layer = GroundLayers->LayerOnDay(simcore::scenery::Cover::Field, G.crop[I],
							simcore::FieldParcel(G.fields, Ce, Cn), Day);
					if (!GroundLayers->layers[static_cast<std::size_t>(Layer)].rows)
					{
						continue;
					}
					const double H = simcore::FieldHeading(G.fields, Ce, Cn);
					const double Ae = FMath::Sin(H), An = FMath::Cos(H);
					const std::uint64_t P = simcore::FieldParcel(G.fields, Ce, Cn);
					const auto Same = [&](double Along, double Across)
					{
						return simcore::FieldParcel(G.fields, Ce + Along * Ae + Across * An, Cn + Along * An - Across * Ae) == P;
					};
					if (Same(60.0, 0.0) && Same(-20.0, 0.0) && Same(0.0, 30.0) && Same(0.0, -30.0))
					{
						BestD = D;
						Fe = Ce;
						Fn = Cn;
						Fh = H;
					}
				}
			}
		}
		if (BestD < 1e18)
		{
			All.Add(FView{TEXT("furrows"), Fe / 1000.0, Fn / 1000.0, 1.7, (Fe + 12.0 * FMath::Sin(Fh)) / 1000.0, (Fn + 12.0 * FMath::Cos(Fh)) / 1000.0, 0.0});
		}
	}
	// -SimShotSet=views (roadmap T2, data/scenery/views.json): the terrain's check views, resolved on the map by simcore, in
	// place of the list above. A view the map cannot give leaves <name>.missing.txt with its reason.
	FString ShotSet;
	FParse::Value(FCommandLine::Get(), TEXT("SimShotSet="), ShotSet);
	// -SimShotSet=plots (roadmap L1, data/scenery/plots.json): each test plot's three cameras (eye, low, high), named
	// <plot>_<camera>; -SimPlots=<id>,<id> renders only those.
	const bool bReaches = ShotSet == TEXT("reaches");
	const bool bWaterfront = bReaches || ShotSet == TEXT("waterfront");
	const bool bUrban = ShotSet == TEXT("towns");
	const bool bPlotShots = ShotSet == TEXT("plots");
	const bool bCountryShots = ShotSet == TEXT("country");
	const bool bCombined = bPlotShots && FParse::Param(FCommandLine::Get(), TEXT("SimTerrainReview"));
	const bool bPortals = ShotSet == TEXT("portals");
	const bool bGeology = ShotSet == TEXT("geology") || bCombined || bPortals;
	const bool bRealism = ShotSet == TEXT("realism") || bGeology;
	const bool bInteriorShots = ShotSet == TEXT("interior") || bRealism;
	const bool bReliefShots = ShotSet == TEXT("relief") || bInteriorShots;
	const bool bWeatherShots = ShotSet == TEXT("weather");
	const bool bViewShots = bWeatherShots || ShotSet==TEXT("grid") || bWaterfront || bUrban || ShotSet == TEXT("views") || bPlotShots || bCountryShots || bReliefShots;
	if (bInteriorShots)
	{
		// Across each divide and down the neighbouring valley. Heights above the local surface.
		All.Reset();
		if (bGeology)
		{
			All.Add(FView{TEXT("javor_road"), 53.873, 59.928, 7.0, 54.0, 59.95, 4.0, 55.0});
			All.Add(FView{TEXT("javor_rail"), 53.906, 61.815, 7.0, 54.016, 61.85, 3.0, 46.0});
			All.Add(FView{TEXT("kralovo_range"), 42.0, 57.0, 1930.0, 55.0, 51.0, -900.0, 66.0});
			All.Add(FView{TEXT("western_bends"), -138.0, -29.0, 3500.0, -144.0, -24.0, 0.0, 72.0});
			All.Add(FView{TEXT("vysoka_scarp"), 70.5, 116.6, 265.0, 71.56, 117.81, -170.0, 65.0});
			All.Add(FView{TEXT("cerna_ledge"), -41.0, -45.0, 190.0, -40.18, -44.18, -85.0, 61.0});
			All.Add(FView{TEXT("radna_gorge"), 21.7, 116.4, 390.0, 20.68, 115.44, -130.0, 62.0});
			All.Add(FView{TEXT("siro_outflow"), -82.0, -6.0, 1200.0, -80.5, -1.65, 0.0, 60.0});
			All.Add(FView{TEXT("rail_pass"), -70.0, -7.0, 1300.0, -69.0, -12.0, 0.0, 60.0});
			All.Add(FView{TEXT("confluence"), 31.0, -48.0, 1640.0, 30.0, -45.0, 0.0, 62.0});
		}
		All.Add(FView{TEXT("bela"), -108.0, 66.0, 1670.0, -104.7, 69.7, -360.0, 56.0});
		All.Add(FView{TEXT("bela_valley"), -70.0, 80.0, 940.0, -76.0, 74.0, 0.0, 68.0});
		All.Add(FView{TEXT("siro"), -84.0, 11.0, 900.0, -78.0, 2.0, 0.0, 65.0});
		All.Add(FView{TEXT("cerna"), -19.0, -65.0, 1500.0, -23.3, -61.3, -190.0, 49.0});
		All.Add(FView{TEXT("cerna_spurs"), -30.0, -68.0, 2750.0, -28.0, -60.0, 0.0, 60.0});
		All.Add(FView{TEXT("hollos"), -39.0, -78.0, 470.0, -40.0, -75.0, 40.0, 60.0});
		All.Add(FView{TEXT("orlava"), -75.0, -96.0, 1710.0, -71.0, -92.0, -240.0, 57.0});
		All.Add(FView{TEXT("vesna"), 102.0, -37.0, 1670.0, 102.3, -33.4, -200.0, 60.0});
		All.Add(FView{TEXT("vesna_valley"), 65.0, -75.0, 1800.0, 67.0, -70.0, 0.0, 67.0});
		All.Add(FView{TEXT("lower_rava"), 24.0, -71.0, 1850.0, 27.7, -73.0, 0.0, 65.0});
		All.Add(FView{TEXT("western_approach"), -25.0, 11.0, 480.0, -20.0, 6.0, 0.0, 60.0});
		All.Add(Views[1]);
		if (bRealism)
		{
			All.Add(Views[2]);
			All.Add(Views[3]);
			All.Add(Views[8]);
			All.Add(Views[10]);
			All.Add(FView{TEXT("river_bend"), 11.5, -7.5, 740.0, 13.0, -5.0, 0.0, 60.0});
			All.Add(FView{TEXT("orchards"), 7.9, -2.0, 240.0, 9.0, -1.0, 0.0, 54.0});
		}
	}
	else if (bReliefShots)
	{
		All.Reset();
		All.Add(Views[10]);
		All.Add(FView{TEXT("summit"), 69.5, 115.0, 565.0, 73.0, 118.5, 25.0, 52.0});
		All.Add(FView{TEXT("divide"), 75.5, 116.0, 825.0, 72.5, 118.5, 0.0, 68.0});
		All.Add(FView{TEXT("gorge"), 52.0, 114.0, 780.0, 58.0, 119.0, 0.0, 63.0});
		All.Add(FView{TEXT("forest"), 34.0, 113.0, 610.0, 36.0, 116.0, 0.0, 64.0});
		All.Add(FView{TEXT("foothills"), 67.0, 105.0, 820.0, 70.0, 113.0, 70.0, 65.0});
	}
	else if (bCountryShots)
	{
		// One approach per settlement, scaled to its radius. Keep the cameras tied to the map data.
		All.Reset();
		if (Country)
		{
			const simcore::MapFrameLink ToMap(Map->Def().origin, Country->Def().ground.origin);
			FString Selection;
			FParse::Value(FCommandLine::Get(), TEXT("SimTowns="), Selection, false);
			TArray<FString> Ids;
			Selection.ParseIntoArray(Ids, TEXT(","), true);
			for (const simcore::CountrySettlementDef& Town : Country->Def().settlements)
			{
				if (!Ids.IsEmpty() && !Ids.Contains(FString(UTF8_TO_TCHAR(Town.id.c_str()))))
				{
					continue;
				}
				const simcore::MapPoint P = ToMap.FrameToMap(Town.centre.east_m, Town.centre.north_m);
				const double E = P.east_m / 1000.0, N = P.north_m / 1000.0;
				const double R = Town.radius_m / 1000.0;
				All.Add(FView{FString(TEXT("town_")) + UTF8_TO_TCHAR(Town.id.c_str()), E - R, N - R,
					0.43 * Town.radius_m, E, N, 0.0, 75.0});
			}
		}
	}
	if (bPlotShots)
	{
		static TArray<FView> PlotList;
		static bool bPlotListBuilt = false;
		if (!bPlotListBuilt)
		{
			bPlotListBuilt = true;
			IFileManager::Get().MakeDirectory(*ShotFolder, true);
			FString Only;
			FParse::Value(FCommandLine::Get(), TEXT("SimPlots="), Only, false);  // the whole list, past its commas
			TArray<FString> OnlyIds;
			Only.ParseIntoArray(OnlyIds, TEXT(","), true);
			simcore::scenery::PlotSet Set;
			std::string Error;
			const FString PlotsPath = FPaths::Combine(FindDataDirectory(), SummerStudy() ? TEXT("scenery/plots_summer.json") : TEXT("scenery/plots.json"));
			if (!simcore::scenery::LoadPlots(TCHAR_TO_UTF8(*PlotsPath), Set, &Error))
			{
				UE_LOG(LogSAM3D, Error, TEXT("Map shots: %s: %s"), *PlotsPath, UTF8_TO_TCHAR(Error.c_str()));
			}
			else if (DressRules && Cover && GroundLayers)
			{
				const int Day = GroundDay(GetWorld());
				// District comparisons keep each habitat query and change
				// only its search origin. Report the resolved location.
				double StudyE = 0., StudyN = 0.;
				const bool bLocal = FParse::Value(FCommandLine::Get(), TEXT("SimPlotEastKm="), StudyE)
					&& FParse::Value(FCommandLine::Get(), TEXT("SimPlotNorthKm="), StudyN);
				for (auto Def : Set.plots)
				{
					if (OnlyIds.Num() > 0 && !OnlyIds.Contains(FString(UTF8_TO_TCHAR(Def.id.c_str()))))
					{
						continue;
					}
					if (bLocal)
					{
						Def.anchor.close_e_m = StudyE * 1000.;
						Def.anchor.close_n_m = StudyN * 1000.;
					}
					for (const simcore::scenery::ResolvedView& C : simcore::scenery::ResolvePlot(*Map, *DressRules, *Cover, *GroundLayers, Day, Def))
					{
						const FString Name = UTF8_TO_TCHAR(C.id.c_str());
						if (!C.ok)
						{
							UE_LOG(LogSAM3D, Log, TEXT("Map shots: %s is missing: %s"), *Name, UTF8_TO_TCHAR(C.missing_reason.c_str()));
							FFileHelper::SaveStringToFile(FString(UTF8_TO_TCHAR(C.missing_reason.c_str())), *FPaths::Combine(ShotFolder, Name + TEXT(".missing.txt")));
							continue;
						}
						if (bLocal && Name.EndsWith(TEXT("_eye")))
							UE_LOG(LogSAM3D, Log, TEXT("District plot %s target %.1f %.1f m"), *Name, C.target_e, C.target_n);
						PlotList.Add(FView{Name, C.eye_e / 1000.0, C.eye_n / 1000.0, C.eye_up_m, C.target_e / 1000.0, C.target_n / 1000.0, C.target_up_m,
							FMath::RadiansToDegrees(C.fov_rad)});
						if (FParse::Param(FCommandLine::Get(), TEXT("SimBreezePair")) &&
							(Name == TEXT("p24_tall_grass_eye") || Name == TEXT("p11_forest_edge_eye")))
						{
							FView Later = PlotList.Last();
							Later.Name += TEXT("_later");
							PlotList.Add(MoveTemp(Later));
						}
						// -SimSkyShots (A.3.32, a measurement): from each eye camera also the sky ahead, 1 km on and 600 m up (31 deg up
						// the middle), named <plot>_sky, to measure the clouds' share of it.
						static const bool bSkyShots = FParse::Param(FCommandLine::Get(), TEXT("SimSkyShots"));
						if (bSkyShots && Name.EndsWith(TEXT("_eye")))
						{
							const FVector2D Ahead = FVector2D(C.target_e - C.eye_e, C.target_n - C.eye_n).GetSafeNormal();
							PlotList.Add(FView{Name.LeftChop(4) + TEXT("_sky"), C.eye_e / 1000.0, C.eye_n / 1000.0, C.eye_up_m,
								(C.eye_e + 1000.0 * Ahead.X) / 1000.0, (C.eye_n + 1000.0 * Ahead.Y) / 1000.0, C.eye_up_m + 600.0,
								FMath::RadiansToDegrees(C.fov_rad)});
						}
					}
				}
			}
			UE_LOG(LogSAM3D, Log, TEXT("Map shots: %d plot cameras from %s"), PlotList.Num(), *PlotsPath);
		}
		if (bCombined) All.Append(PlotList);
		else All = PlotList;
		if (FParse::Param(FCommandLine::Get(), TEXT("SimSceneryReview")))
		{
			All.Add(FView{TEXT("station"), 10.498, -2.294, 47, 10.6, -2.2, 4, 65});
			All.Add(FView{TEXT("works"), 10.87, .649, 35, 10.939, .725, 6, 66});
			All.Add(FView{TEXT("farmstead"), -11.745, -11.395, 36, -11.789, -11.349, 3, 59});
			All.Add(FView{TEXT("flats"), 8.840, -1.363, 29, 8.900, -1.306, 6, 62});
			All.Add(FView{TEXT("village"), -17.455, 9.118, 14, -17.422, 9.146, 2, 67});
			All.Add(FView{TEXT("capital_block"), 34.924, 57.807, 54, 35.016, 57.894, 8, 62});
			All.Add(FView{TEXT("hollos_farm"), -39.074, -74.822, 31, -39.013, -74.757, 3, 60});
		}
	}
	else if (ShotSet == TEXT("views"))
	{
		static TArray<FView> ViewList;
		static bool bViewListBuilt = false;
		if (!bViewListBuilt)
		{
			bViewListBuilt = true;
			IFileManager::Get().MakeDirectory(*ShotFolder, true);
			simcore::scenery::ViewSet Set;
			std::string Error;
			const FString ViewsPath = FPaths::Combine(FindDataDirectory(), TEXT("scenery/views.json"));
			if (!simcore::scenery::LoadViews(TCHAR_TO_UTF8(*ViewsPath), Set, &Error))
			{
				UE_LOG(LogSAM3D, Error, TEXT("Map shots: %s: %s"), *ViewsPath, UTF8_TO_TCHAR(Error.c_str()));
			}
			else if (DressRules && Cover)
			{
				for (const simcore::scenery::ViewDef& Def : Set.views)
				{
					for (const simcore::scenery::ResolvedView& C : simcore::scenery::ResolveView(*Map, *DressRules, *Cover, Def))
					{
						const FString Name = UTF8_TO_TCHAR(C.id.c_str());
						if (!C.ok)
						{
							UE_LOG(LogSAM3D, Log, TEXT("Map shots: %s is missing: %s"), *Name, UTF8_TO_TCHAR(C.missing_reason.c_str()));
							FFileHelper::SaveStringToFile(FString(UTF8_TO_TCHAR(C.missing_reason.c_str())), *FPaths::Combine(ShotFolder, Name + TEXT(".missing.txt")));
							continue;
						}
						ViewList.Add(FView{Name, C.eye_e / 1000.0, C.eye_n / 1000.0, C.eye_up_m, C.target_e / 1000.0, C.target_n / 1000.0, C.target_up_m,
							FMath::RadiansToDegrees(C.fov_rad)});
					}
				}
			}
			UE_LOG(LogSAM3D, Log, TEXT("Map shots: %d views from %s"), ViewList.Num(), *ViewsPath);
		}
		All = ViewList;
	}
	if (bPortals) All.SetNum(2);
	if (bUrban)
	{
		All.Reset();
		All.Add(FView{TEXT("road_open"),11.935,-6.102,38,12,-6,6,67});
		All.Add(FView{TEXT("road_closed"),11.935,-6.102,38,12,-6,6,67});
		All.Add(FView{TEXT("road_reopened"),11.949,-5.952,19,12,-6,6,66});
		All.Add(FView{TEXT("rail_open"),14.055,-3.903,38,14,-4,7,67});
		All.Add(FView{TEXT("rail_closed"),14.055,-3.903,38,14,-4,7,67});
		All.Add(FView{TEXT("market"),8.87,-1.13,96,9,-1,4,62});
		All.Add(FView{TEXT("kesmark"),8.3,-1.9,1350,9.12,-.87,0,78});
		All.Add(FView{TEXT("vrbice"),2.23,-12.69,330,2.50,-12.50,4,64});
		All.Add(FView{TEXT("green"),2.78,16.72,296,3,17,4,64});
		All.Add(FView{TEXT("station"),10.46,-2.26,55,10.6,-2.2,3,61});
		All.Add(FView{TEXT("sugar"),10.79,.58,140,11,.8,8,60});
		All.Add(FView{TEXT("works"),-32.26,46.8,154,-32,47,7,62});
		All.Add(FView{TEXT("capital"),35.2,56.5,2170,36,58,0,71});
		All.Add(FView{TEXT("estate"),35.05,58.25,196,34.7,58.55,6,63});
		All.Add(FView{TEXT("varosd"),-30.65,39.1,1260,-30,40,0,74});
		All.Add(FView{TEXT("tiszavar"),67.4,11.45,740,68,12,0,74});
	}

	if (bWaterfront)
	{
		All.Reset();
		if (const auto* Programme=SimPannonia::Resolve(Map))
		{
			int32 Number=0;
			for (const auto& Q:Programme->quays)
			{
				const auto Eye=Q.Point(-93,-102);
				All.Add(FView{FString::Printf(TEXT("port_%02d_%hs"),Number,Q.mode.c_str()),
					Eye.east_m/1000.,Eye.north_m/1000.,52,Q.e/1000.,Q.n/1000.,9,60});
				if (Number==0)
				{
					const auto Low=Q.Point(61,-58), Focus=Q.Point(-6,2);
					All.Add(FView{TEXT("quayside"),Low.east_m/1000.,Low.north_m/1000.,12,
						Focus.east_m/1000.,Focus.north_m/1000.,10,69});
					const auto High=Q.Point(94,192);
					All.Add(FView{TEXT("port_access"),High.east_m/1000.,High.north_m/1000.,122,
						Q.e/1000.,Q.n/1000.,6,61});
				}
				++Number;
			}
		}
		All.Add(FView{TEXT("square"),8.892,-1.200,29,8.93,-1.167,2,63});
		All.Add(FView{TEXT("cafe"),9.026,-.985,12,9.0355,-1.0072,2,59});
		All.Add(FView{TEXT("market"),8.87,-1.13,96,9,-1,4,62});
		All.Add(FView{TEXT("estate"),35.05,58.25,196,34.7,58.55,6,63});
		All.Add(FView{TEXT("vrbice"),2.23,-12.69,330,2.50,-12.50,4,64});
		All.Add(FView{TEXT("gardens"),2.428,-12.542,66,2.5,-12.50,2,63});
		All.Add(FView{TEXT("station"),10.46,-2.26,55,10.6,-2.2,3,61});
		All.Add(FView{TEXT("sugar"),10.79,.58,140,11,.8,8,60});
		All.Add(FView{TEXT("works"),-32.26,46.8,154,-32,47,7,62});
		All.Add(FView{TEXT("river"),11.935,-6.102,38,12,-6,6,67});
		if (bReaches)
		{
			All.Add(FView{TEXT("low_water"),11.998,-6.096,5,12.007,-6.01,3,66});
			All.Add(FView{TEXT("mudflat"),12.038,-6.166,11,12.047,-6.11,0,64});
			All.Add(FView{TEXT("loom"),-48.38,79.35,126,-48.134,79.5,6,58});
			All.Add(FView{TEXT("casting"),105.75,22.87,128,106,23,5,61});
		}
	}
	if (ShotSet==TEXT("grid") && CivilPower)
	{
		All.Reset();
		for (const TCHAR* NameOfView:{TEXT("evening"),TEXT("outage"),TEXT("restored")})
			All.Add(FView{NameOfView,35.05,58.25,89,34.94,58.44,2,61});
		for (const TCHAR* NameOfView:{TEXT("street_lit"),TEXT("street_off"),TEXT("street_back")})
			All.Add(FView{NameOfView,8.892,-1.200,24,8.93,-1.167,2,63});
		All.Add(FView{TEXT("village"),2.23,-12.69,83,2.50,-12.50,4,64});
		const auto& G=CivilPower->Grid;
		bool bBrick=false,bKiosk=false;
		for (const auto Id:G.transformers)
		{
			const auto& T=G.nodes[Id];
			if (T.existing) continue;
			const bool bHigh=Id%4==0;
			if (bHigh ? bBrick : (bKiosk || G.nodes[T.input].key!="town/vrbice")) continue;
			const double X=T.at.east_m/1000.,Y=T.at.north_m/1000.;
			const double Heading=(Id%4)*UE_DOUBLE_HALF_PI;
			const double DX=.009*FMath::Cos(Heading)+.007*FMath::Sin(Heading);
			const double DY=.007*FMath::Cos(Heading)-.009*FMath::Sin(Heading);
			All.Add(FView{bHigh ? TEXT("brick") : TEXT("kiosk"),X+DX,Y+DY,bHigh ? 7. : 4.,X,Y,bHigh ? 3.6 : 1.4,74});
			if (bHigh) bBrick=true; else bKiosk=true;
			if (bBrick && bKiosk) break;
		}
		if (CivilPower->WireSpans>0)
		{
			const auto& A=CivilPower->SpanStart;
			const auto& B=CivilPower->SpanEnd;
			const double X=A.east_m/1000.,Y=A.north_m/1000.;
			const double DX=(B.east_m-A.east_m)/1000.,DY=(B.north_m-A.north_m)/1000.;
			All.Add(FView{TEXT("towers"),X-.19*DX+.16*DY,Y-.19*DY-.16*DX,18.,X+.06*DX,Y+.06*DY,13.,65});
		}
	}
	// A fixed pair on the Lazne road and over the fields, repeated through
	// one day. Study hours never alter the running scenario or simulation.
	static constexpr double StudyHours[] = {5.85, 385. / 60., 9.5, 14., 15.35, 15.70, 961. / 60., 988. / 60., 1003. / 60., 17.05, 17.50, 18.35};
	if (bWeatherShots)
	{
		All.Reset();
		for (double Hour : StudyHours)
		{
			const int32 Minutes = FMath::RoundToInt(60. * Hour);
			const FString Label = FString::Printf(TEXT("%02d%02d"), Minutes / 60, Minutes % 60);
			All.Add(FView{TEXT("road_") + Label, 9.33677,-6.45655,1.75, 9.414,-6.4433,4.8, 77.});
			All.Add(FView{TEXT("valley_") + Label, 5.,-4.5,158., 1.,-6.5,350., 78.});
		}
		// Compare the same hollow at first light and after morning mixing.
		// Search the local fog lattice once per study, never in normal play.
		struct FBasin { double E, N; };
		static const FBasin Basin = [this]()
		{
			FBasin Best{};
			double High = -1.;
			for (int32 I = -22; I <= 22; ++I) for (int32 J = -22; J <= 22; ++J)
			{
				const double E = I * 510., N = J * 510.;
				const auto Local = SimLocalWeather::Site(*Map, E, N);
				const double Score = Local.water + FMath::Clamp(Local.relief_m / 42., 0., 1.) + Local.shelter * .15;
				if (Score > High) { High = Score; Best = {E * .001, N * .001}; }
			}
			return Best;
		}();
		for (const TCHAR* Name : {TEXT("hollow_0625"), TEXT("hollow_0930")})
			All.Add(FView{Name, Basin.E - .21,Basin.N + .07,32., Basin.E,Basin.N,12., 73.});
	}
	FString RouteList;
	const bool bThenShots = bPlotShots && !Travel && FParse::Value(FCommandLine::Get(), TEXT("SimTravelFirst="), RouteList, false);
	if (bThenShots || (bPlotShots && !Travel && FParse::Param(FCommandLine::Get(), TEXT("SimFoliageTravel"))))
	{
		Travel = MakeShared<FSimFoliageTravel>();
		Travel->Ring = FindComponentByClass<USimClutterRing>();
		Travel->bThenShots = bThenShots;
		if (FParse::Value(FCommandLine::Get(), TEXT("SimDriveSeconds="), Travel->DriveSeconds))
			Travel->DriveSeconds = FMath::Clamp(Travel->DriveSeconds, 10., 300.);
		TArray<FString> Selected;
		RouteList.ParseIntoArray(Selected, TEXT(","), true);
		for (const auto& V : All)
		{
			if (!V.Name.EndsWith(TEXT("_eye"))) continue;
			if (bThenShots && !Selected.Contains(V.Name.LeftChop(4))) continue;
			const auto Dir = FVector2D(V.Te - V.E, V.Tn - V.N).GetSafeNormal();
			if (Dir.IsNearlyZero()) continue;
			FSimFoliageTravel::FRoute Route{V.Name, FVector2D(V.E, V.N) * 1000., Dir,
				V.FovDeg > 0. ? float(V.FovDeg) : 70.f, V.Name.StartsWith(TEXT("p25_")), {}, 0.};
			if (Travel->DriveSeconds > 0. && !Route.FindRoad(*Map, Travel->DriveSeconds * FSimFoliageTravel::SpeedMps))
			{
				UE_LOG(LogSAM3D, Error, TEXT("No long road for %s"), *V.Name);
				continue;
			}
			Travel->Routes.Add(MoveTemp(Route));
		}
		if (Travel->Routes.IsEmpty())
			UE_LOG(LogSAM3D, Error, TEXT("No matching eye views for foliage travel"));
		return;
	}
	const int32 Count = All.Num();
	ShotTimer -= DeltaSeconds;
	// The background task can take longer than a normal capture interval
	// when the CPU is busy. Leave half a second to settle before profiling.
	if (bWeatherShots && ShotIndex % 2 == 1 && ShotTimer < 2.f && RainField &&
		!RainField->ReadyForShot(WeatherStudyHour, SimLocalWeather::Eye(this)))
	{
		if (FPlatformTime::Seconds() > RainField->ShotDeadline)
		{
			UE_LOG(LogSAM3D, Error, TEXT("Weather grid timeout for shot %d"), ShotIndex / 2);
			FGenericPlatformMisc::RequestExit(false);
			ShotIndex = -1;
		}
		ShotTimer = 2.f;
		return;
	}
	// The cost: the frames' times over the last second and a half of the wait before the picture (the sky has settled).
	if (bViewShots && ShotIndex >= 0 && ShotIndex % 2 == 1 && ShotTimer > 0.0f && ShotTimer < 1.5f)
	{
		ShotGpuMs += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
		ShotGameMs += FPlatformTime::ToMilliseconds(GGameThreadTime);
		ShotRenderMs += FPlatformTime::ToMilliseconds(GRenderThreadTime);
		++ShotSamples;
	}
	if (ShotTimer > 0.0f)
	{
		return;
	}
	if (ShotIndex >= 2 * Count)
	{
		UE_LOG(LogSAM3D, Log, TEXT("Map shots: done (%s)"), *ShotFolder);
		FGenericPlatformMisc::RequestExit(false);
		ShotIndex = -1;
		return;
	}
	const FView& V = All[ShotIndex / 2];
	if (ShotIndex % 2 == 0)  // place the camera, then give the picture two seconds to settle
	{
		if (bWeatherShots)
		{
			if (RainField) RainField->ShotDeadline = FPlatformTime::Seconds() + 35.;
			WeatherStudyHour = V.Name.StartsWith(TEXT("hollow_")) ? (V.Name.EndsWith(TEXT("0625")) ? 385. / 60. : 9.5) : StudyHours[ShotIndex / 4];
			for (TActorIterator<ASimSkyWeatherActor> It(GetWorld()); It; ++It)
				It->SetWeatherStudyHour(WeatherStudyHour);
		}
		const simcore::MapFrameLink Link(Map->Def().origin, simcore::GeoPoint::FromDegrees(BuiltFor.Y, BuiltFor.X, BuiltFor.Z));
		if (ShotSet==TEXT("grid") && CivilPower)
		{
			if (V.Name==TEXT("evening"))
			{
				// Query the live collision mesh, interrupt its service through
				// the ordinary damage receiver and restore before taking shots.
				bool bChecked=false;
				const auto& G=CivilPower->Grid;
				for (const auto& Pair:CivilPower->Batches)
				{
					if (bChecked) break;
					for (int32 I=0;I<Pair.Value.Circuit.Num();++I)
					{
						const auto Id=Pair.Value.Circuit[I];
						if (Id>=G.nodes.size() || G.nodes[Id].kind!=simcore::civic::Kind::Transformer ||
							G.nodes[Id].existing || G.nodes[Id].flow<1.) continue;
						FTransform Pose;
						if (!Pair.Key->GetInstanceTransform(I,Pose,true)) continue;
						const auto P=Pose.GetLocation();
						FHitResult Contact;
						FCollisionQueryParams Params;
						if (!GetWorld()->LineTraceSingleByChannel(Contact,P+FVector(0,0,950),P,ECC_Visibility,Params) ||
							CivilPower->Hit(Contact)!=Id) continue;
						const FString Key=UtilityAt(Contact);
						const auto StartCount=G.totals.served;
						FPointDamageEvent Test;
						Test.HitInfo=Contact;
						TakeDamage(1.f,Test,nullptr,nullptr);
						const bool bCut=!HasUtilityPower(Key) && G.totals.served<StartCount;
						SetUtilityOutage(Key,false);
						bChecked=bCut && HasUtilityPower(Key) && G.totals.served==StartCount;
						break;
					}
				}
				UE_LOG(LogSAM3D,Log,TEXT("Civil check: physical transformer, outage, restore %s"),bChecked ? TEXT("PASS") : TEXT("FAIL"));
			}
			if (V.Name==TEXT("outage") || V.Name==TEXT("restored"))
				SetUtilityOutage(TEXT("town/capital"),V.Name==TEXT("outage"));
			if (V.Name==TEXT("street_off") || V.Name==TEXT("street_back"))
				SetUtilityOutage(TEXT("town/kesmark"),V.Name==TEXT("street_off"));
		}
		const auto At = [&](double Ek, double Nk, double Up)
		{
			const double E = Ek * 1000.0, N = Nk * 1000.0;
			return ToUnreal(Link.GroundPoint(E, N, Map->GroundHeight(E, N) + Up));
		};
		if (bWaterfront && ShotIndex==0)
		{
			int32 Tests=0,Gaps=0,Blocked=0;
			if (const auto* Plan=SimPannonia::Resolve(Map))
			{
				FCollisionQueryParams Params;
				const auto Car=FCollisionShape::MakeBox(FVector(215.,95.,70.));
				for (const auto& Q:Plan->quays)
				{
					const auto Toe=Q.Point(0,84);
					const double End=Map->GroundHeight(Toe.east_m,Toe.north_m)+.13;
					const auto OnDeck=[&](double X,double D,double Z)
					{
						const auto P=Q.Point(X,D);
						const double H=Q.deck+FMath::Max(0.,(D-38.)/46.)*(End-Q.deck);
						return ToUnreal(Link.GroundPoint(P.east_m,P.north_m,H+Z));
					};
					for (double D=5.;D<84.;D+=1.)
					{
						FHitResult Hit;
						for (double X:{-.85,.85})
						{
							++Tests;
							if (!GetWorld()->LineTraceSingleByChannel(Hit,OnDeck(X,D,.35),OnDeck(X,D,-.35),ECC_Visibility,Params))
								++Gaps;
						}
						const auto A=OnDeck(0,D,1.12),B=OnDeck(0,D+1.,1.12);
						if (GetWorld()->SweepSingleByChannel(Hit,A,B,(B-A).Rotation().Quaternion(),ECC_Vehicle,Car,Params))
							++Blocked;
					}
				}
			}
			UE_LOG(LogSAM3D,Log,TEXT("Port check: wheel traces %d, gaps %d, obstructed car sweeps %d"),Tests,Gaps,Blocked);
		}
		// Sweep a 4.3 m x 1.9 m car body in world space. Check against the
		// whole level, including terrain, secondary meshes and closed barriers.
		const auto Drive=[&](const simcore::MapCrossing& C,bool bClosed)
		{
			const auto Centre=[&](double D)
			{
				const auto P=simcore::scenery::BridgeCentre(C,D);
				const double H=C.Surface(FMath::Abs(D),Map->GroundHeight(P.east_m,P.north_m)+.25);
				return ToUnreal(Link.GroundPoint(P.east_m,P.north_m,H+.99));
			};
			const auto Body=FCollisionShape::MakeBox(FVector(215.,95.,70.));
			const double End=C.half_length_m+C.ramp_m-2.5;
			FCollisionQueryParams Params;
			for (double Side:{-1.,1.})
			{
				bool bBlocked=false;
				for (double D=End; D>0; D-=2.)
				{
					const FVector A=Centre(Side*D);
					const FVector B=Centre(Side*FMath::Max(0.,D-2.));
					FHitResult Hit;
					if (!GetWorld()->SweepSingleByChannel(Hit,A,B,(B-A).Rotation().Quaternion(),ECC_Vehicle,Body,Params)) continue;
					if (!bClosed || FMath::Abs(D-C.GapHalf()-6.)>3.)
					{
						UE_LOG(LogSAM3D,Warning,TEXT("Car check %hs at %.1f m obstructed by %s"),C.key.c_str(),Side*D,*GetNameSafe(Hit.GetComponent()));
						return false;
					}
					bBlocked=true;
					break;
				}
				if (bClosed!=bBlocked) return false;
			}
			return true;
		};
		if (bUrban && ShotIndex==0)
		{
			// Two wheel paths through every deck and both approaches. Sample off
			// the section boundaries so a triangle seam cannot hide a hole.
			int32 Probes=0, Gaps=0, RoadsChecked=0, RoadsBlocked=0;
			double WorstStep=0.0;
			FCollisionQueryParams Params;
			Params.bTraceComplex=true;
			for (int32 J=0; J<Bridges.Num(); ++J)
			{
				const auto& C=Map->Layout().crossings[J];
				if (!C.rail)
				{
					++RoadsChecked;
					if (!Drive(C,false)) ++RoadsBlocked;
				}
				const int32 Previous=Gaps;
				for (double Wheel : {-.875,.875})
				{
					const double Run=C.half_length_m+C.ramp_m-1.0;
					double LastZ=0.0;
					bool bLast=false;
					for (double D=-Run+.31; D<Run; D+=1.0)
					{
						const auto P=simcore::scenery::BridgeCentre(C,D),A=simcore::scenery::BridgeCentre(C,D-.5),B=simcore::scenery::BridgeCentre(C,D+.5);
						const double DX=B.east_m-A.east_m,DY=B.north_m-A.north_m;
						const double Offset=Wheel/FMath::Max(.01,FMath::Sqrt(DX*DX+DY*DY));
						const double E=P.east_m+DY*Offset,N=P.north_m-DX*Offset;
						const double H=C.Surface(FMath::Abs(D),Map->GroundHeight(P.east_m,P.north_m)+(C.rail ? .45 : .25));
						FHitResult Hit;
						++Probes;
						if (!Bridges[J]->LineTraceComponent(Hit,ToUnreal(Link.GroundPoint(E,N,H+1.5)),
							ToUnreal(Link.GroundPoint(E,N,H-1.5)),Params))
						{
							++Gaps;
							bLast=false;
							continue;
						}
						const double Z=H+1.5-.01*Hit.Distance;
						if (bLast) WorstStep=FMath::Max(WorstStep,FMath::Abs(Z-LastZ));
						LastZ=Z;
						bLast=true;
					}
				}
				if (Gaps!=Previous) UE_LOG(LogSAM3D,Warning,TEXT("Wheel check %hs missing %d"),C.key.c_str(),Gaps-Previous);
			}
			UE_LOG(LogSAM3D,Log,TEXT("Car check %d roads %d blocked"),RoadsChecked,RoadsBlocked);
			UE_LOG(LogSAM3D,Log,TEXT("Wheel check %d crossings %d probes %d gaps, max rise %.3f m per metre"),Bridges.Num(),Probes,Gaps,WorstStep);
		}
		if (bUrban && ShotIndex<=10)
		{
			const bool bRail=ShotIndex>=6;
			const bool bDown=ShotIndex==2 || ShotIndex==8;
			for (int32 J=0; J<Bridges.Num(); ++J)
			{
				const auto& C=Map->Layout().crossings[J];
				if (C.rail!=bRail || FMath::Abs(C.at.east_m-(bRail ? 14000.0 : 12000.0))>1.0) continue;
				SetBridgeDestroyed(UTF8_TO_TCHAR(C.key.c_str()),bDown);
				if (!bRail) UE_LOG(LogSAM3D,Log,TEXT("Car check %hs down=%d passed=%d"),C.key.c_str(),bDown,Drive(C,bDown));
				int32 Missed=0,Checked=0;
				for (double D=0; D<C.half_length_m+119; D+=2)
				{
					if (bDown && D>0) break;
					for (double Side : {-1.0,1.0})
					{
						const auto P=simcore::scenery::BridgeCentre(C,Side*D);
						const double H=C.Surface(D,Map->GroundHeight(P.east_m,P.north_m)+(bRail ? .45 : .25));
						FHitResult Hit;
						FCollisionQueryParams Params;
						Params.bTraceComplex=true;
						const bool bHit=Bridges[J]->LineTraceComponent(Hit,ToUnreal(Link.GroundPoint(P.east_m,P.north_m,H+1.5)),
							ToUnreal(Link.GroundPoint(P.east_m,P.north_m,H-1.5)),Params);
						const bool bFloor=GetWorld()->LineTraceSingleByChannel(Hit,
							ToUnreal(Link.GroundPoint(P.east_m,P.north_m,H+1.5)),
							ToUnreal(Link.GroundPoint(P.east_m,P.north_m,H-1.5)),ECC_Visibility,Params);
						if (bHit==bDown || bFloor==bDown) ++Missed;
						++Checked;
					}
				}
				UE_LOG(LogSAM3D,Log,TEXT("Span check %hs down=%d errors=%d/%d"),C.key.c_str(),bDown,Missed,Checked);
				break;
			}
		}
		const FVector From = At(V.E, V.N, V.Up), To = At(V.Te, V.Tn, V.TUp);
		if (ShotCamera == nullptr)
		{
			ShotCamera = GetWorld()->SpawnActor<ACameraActor>(From, (To - From).Rotation());
		}
		ShotCamera->SetActorLocationAndRotation(From, (To - From).Rotation());
		ShotCamera->GetCameraComponent()->SetFieldOfView(V.FovDeg > 0.0 ? static_cast<float>(V.FovDeg) : 90.0f);
		// This view's cost starts afresh.
		ShotGpuMs = ShotGameMs = ShotRenderMs = 0.0;
		ShotSamples = 0;
		if (APlayerController* Pc = UGameplayStatics::GetPlayerController(this, 0))
		{
			Pc->SetViewTarget(ShotCamera);
			if (Pc->MyHUD != nullptr)
			{
				Pc->MyHUD->bShowHUD = false;  // clean pictures
			}
		}
		ShotTimer = bWeatherShots ? 4.0f : 2.5f;
	}
	else
	{
		// -SimShotHide=a,b: hide every actor whose name contains one of these (a probe: what hides the ground at a view).
		FString HideList;
		if (FParse::Value(FCommandLine::Get(), TEXT("SimShotHide="), HideList, false) && !HideList.IsEmpty())
		{
			TArray<FString> Names;
			HideList.ParseIntoArray(Names, TEXT(","));
			for (TActorIterator<AActor> It(GetWorld()); It; ++It)
			{
				for (const FString& N : Names)
				{
					if (It->GetName().Contains(N))
					{
						It->SetActorHiddenInGame(true);
					}
				}
			}
		}
		// -SimShotProbe: what the picture's eye is inside or beside (a probe): every visible primitive within 300 m of the eye, its
		// class, owner, size and first material.
		if (FParse::Param(FCommandLine::Get(), TEXT("SimShotProbe")) && ShotCamera != nullptr)
		{
			const FVector Eye = ShotCamera->GetActorLocation();
			for (TObjectIterator<UPrimitiveComponent> It; It; ++It)
			{
				UPrimitiveComponent* P = *It;
				if (P->GetWorld() != GetWorld() || !P->IsVisible() || !P->IsRegistered())
				{
					continue;
				}
				const FBoxSphereBounds& B = P->Bounds;
				const double Away = FMath::Max(0.0, FVector::Dist(B.Origin, Eye) - B.SphereRadius);
				if (Away > 30000.0)
				{
					continue;
				}
				UMaterialInterface* Mat = P->GetNumMaterials() > 0 ? P->GetMaterial(0) : nullptr;
				UE_LOG(LogSAM3D, Log, TEXT("Probe %s: %s (%s) owner %s, extent %.0f x %.0f x %.0f m, %.0f m away, material %s"), *V.Name,
					*P->GetName(), *P->GetClass()->GetName(), P->GetOwner() != nullptr ? *P->GetOwner()->GetName() : TEXT("-"), B.BoxExtent.X / 50.0,
					B.BoxExtent.Y / 50.0, B.BoxExtent.Z / 50.0, Away / 100.0, Mat != nullptr ? *Mat->GetName() : TEXT("-"));
			}
		}
		const FString Path = FPaths::Combine(ShotFolder, bViewShots ? V.Name + TEXT(".png") : FString::Printf(TEXT("map_%d_%s.png"), ShotIndex / 2, *V.Name));
		FScreenshotRequest::RequestScreenshot(Path, false, false);
		UE_LOG(LogSAM3D, Log, TEXT("Map shots: %s"), *Path);
		if (bViewShots)
		{
			// The mean of each time over the wait's frames, ms; 0 where the platform does not give one.
			const double N = FMath::Max(1, ShotSamples);
			FFileHelper::SaveStringToFile(FString::Printf(TEXT("{\"view\": \"%s\", \"samples\": %d, \"gpu_ms\": %.3f, \"game_ms\": %.3f, \"render_ms\": %.3f}\n"),
				*V.Name, ShotSamples, ShotGpuMs / N, ShotGameMs / N, ShotRenderMs / N), *FPaths::Combine(ShotFolder, V.Name + TEXT(".cost.json")));
			// The GPU's passes of one frame, to the log (read by tools/terrain_views.py).
			if (!bWeatherShots && !bCountryShots && !bReliefShots)
			{
				GEngine->Exec(GetWorld(), TEXT("r.ProfileGPU.ShowUI 0"));
				GEngine->Exec(GetWorld(), TEXT("ProfileGPU"));
			}
		}
		ShotTimer = 1.0f;
	}
	++ShotIndex;
}

void ASimMapActor::UpdateMassTiles()
{
	// The woods' masses near the camera give way to the trees inside them (A.3.19): a tile is hidden while its nearest
	// point is within nine tenths of the distance the inside trees are drawn to, so the trees always cover it.
	if (MassTiles.Num() == 0 || GetWorld() == nullptr)
	{
		return;
	}
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (Cam == nullptr)
	{
		return;
	}
	const FVector At = Cam->GetCameraLocation();
	const double Near = bDrawTrees ? .9 * 100. * FMath::Min(InteriorTreeDistanceM, TreeCullDistanceM) : 0.;
	// Distance to a box changes by at most the distance travelled. Until
	// the closest transition is reachable all visibility decisions stand.
	if (MassLastCount == MassTiles.Num() && Near == MassLastNearCm &&
		FVector::DistSquared(At, MassLastEye) < MassSafeTravelCm * MassSafeTravelCm) return;
	MassLastEye = At;
	MassLastNearCm = Near;
	MassLastCount = MassTiles.Num();
	MassSafeTravelCm = 100000.;
	for (int32 I = 0; I < MassTiles.Num(); ++I)
	{
		UHierarchicalInstancedStaticMeshComponent* T = MassTiles[I];
		if (T == nullptr)
		{
			continue;
		}
		const double DistSq = MassTileBounds[I].ComputeSquaredDistanceToPoint(At);
		MassSafeTravelCm = FMath::Min(MassSafeTravelCm, FMath::Abs(FMath::Sqrt(DistSq) - Near));
		const bool bShow = !bDrawTrees || DistSq >= Near * Near;
		if (T->IsVisible() != bShow)
		{
			T->SetVisibility(bShow);
		}
	}
}

void ASimMapActor::ReloadLocalScenery()
{
	FCoreDelegates::OnBeginFrame.Remove(PendingSceneryReload);
	PendingSceneryReload.Reset();
	UWorld* World = GetWorld();
	auto* Sim = World ? World->GetSubsystem<USimWorldSubsystem>() : nullptr;
	if (!Sim || !Sim->IsScenarioRunning() || !Sim->GetSimWorld() || Sim->GetGroundMap() != this) return;
	const auto& O = Sim->GetSimWorld()->Frame().Origin();
	const FVector Origin(O.LonDeg(), O.LatDeg(), O.alt_m);
	if (const auto* R = Sim->GetScenarioRunner())
	{
		if (!R->Def().map_file.empty()) MapFile = UTF8_TO_TCHAR(R->Def().map_file.c_str());
	}
	FString Error;
	if (!Build(Origin, Sim->GetDataDirectory(), Error, true))
	{
		UE_LOG(LogSAM3D, Error, TEXT("Local scenery reload failed for %s: %s"), *MapFile, *Error);
		return;
	}
	CheckTimer = 0.f;
	bWarnedFlat = false;
}

void ASimMapActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	RunShots(DeltaSeconds);
	UpdateMassTiles();
	if (auto* WorldSim = GetWorld()->GetSubsystem<USimWorldSubsystem>())
	{
		const auto* Active = WorldSim->GetScenarioRunner();
		const auto* Work = Active ? &Active->Party().site : nullptr;
		TArray<FSimFieldGround::FStand> Bays;
		if (Active) for (const auto& Bay:Active->LocalPositions().stands)
			if (Bay.Depth()>0. && (Bay.point-Active->UnitPosition()).HorizontalLength()<=4500.) Bays.Add(Bay);
		if (Work && ((Work->marked && Work->Depth()>0.) || !Bays.IsEmpty()) && !GroundTiles.IsEmpty())
		{
			if (!FieldGround) FieldGround = MakeShared<FSimFieldGround>();
			FieldGround->Sync(*Work,GroundTiles,Bays);
		}
		else if (FieldGround)
		{
			FieldGround->Sync({},GroundTiles,Bays);
			FieldGround.Reset();
		}
	}
	CheckTimer -= DeltaSeconds;
	if (CheckTimer > 0.0f)
	{
		return;
	}
	CheckTimer = 0.5f;
	// Draw it in the running scenario's frame; rebuild when a scenario with another origin starts.
	USimWorldSubsystem* Sim = GetWorld() != nullptr ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr;
	const simcore::World* W = Sim != nullptr ? Sim->GetSimWorld() : nullptr;
	if (Sim == nullptr || W == nullptr || !Sim->IsScenarioRunning())
	{
		return;
	}
	const simcore::GeoPoint& O = W->Frame().Origin();
	const FVector Origin(O.LonDeg(), O.LatDeg(), O.alt_m);
	// Track O, O6: a war's district is its own map (the test map with that district's detail area): draw the running
	// scenario's map, rebuilt when a scenario on another map starts.
	bool bOtherMap = false;
	if (const simcore::ScenarioRunner* R = Sim->GetScenarioRunner())
	{
		const FString ScenarioMap = UTF8_TO_TCHAR(R->Def().map_file.c_str());
		if (!ScenarioMap.IsEmpty() && ScenarioMap != MapFile)
		{
			UE_LOG(LogSAM3D, Log, TEXT("Map: the scenario plays on %s (was %s): redrawn"), *ScenarioMap, *MapFile);
			MapFile = ScenarioMap;
			bOtherMap = true;
		}
	}
	if (!SceneryMemory(nullptr)) return;
	// Keep at least 1.5 km of detailed vegetation ahead of a moving player.
	const bool bMoveWindow = FSimSceneryWindow::Enabled() &&
		FVector::DistSquared2D(FSimSceneryWindow::PlayerLocation(GetWorld()), SceneryAnchor) > FMath::Square(300000.);
	if (bOtherMap || bMoveWindow || !Origin.Equals(BuiltFor, 1e-9))
	{
		// The old window is still live for this frame. At the next frame boundary
		// no actor tick or physics task can be using components during the purge.
		if (FSimSceneryWindow::Enabled() && !GroundTiles.IsEmpty())
		{
			if (!PendingSceneryReload.IsValid())
				PendingSceneryReload = FCoreDelegates::OnBeginFrame.AddUObject(this, &ASimMapActor::ReloadLocalScenery);
			return;
		}
		FString Error;
		if (!Build(Origin, Sim->GetDataDirectory(), Error))
		{
			UE_LOG(LogSAM3D, Error, TEXT("Map %s: %s"), *MapFile, *Error);
			BuiltFor = Origin;  // don't retry every half second
			return;
		}
		bWarnedFlat = false;
	}
	// A material per terrain tile and one shared instance for the entire
	// road library. Only update when the accumulated water changes.
	simcore::SurfaceWeather Air;
	if (const auto* Session = Sim->GetScenarioRunner())
	{
		const auto Site = SimLocalWeather::AtEye(Session->MapGround(), SimLocalWeather::Eye(this));
		Air = SimLocalWeather::Sample(*Session, W->GetWeather().Preset(), Site, Sim->GetSimTimeSeconds(), WeatherStudyHour);
		if (!RainField) RainField = MakeShared<FSimRainField>();
		RainField->Update(this, Map, GroundLink, W->GetWeather().Preset(), Session->Clock(),
			Sim->GetSimTimeSeconds(), WeatherStudyHour, WeatherAtlas, TexturedMaterials, RoadWeather.Get());
	}
	auto Regional = Air;
	if (WeatherAtlas)
	{
		const auto* Session = Sim->GetScenarioRunner();
		if (Session && WeatherStudyHour >= 0.)
		{
			auto Clock = Session->Clock();
			Clock.start_local_h = WeatherStudyHour;
			Regional = simcore::SurfaceAt(W->GetWeather().Preset(), Clock, 0.);
		}
		else if (Session) Regional = Session->SurfaceConditions();
	}
	const float GroundWater = float(Regional.SoilWet());
	const float RoadWater = float(Regional.PavementWet());
	if (!FMath::IsNearlyEqual(GroundWater, LastSoilWet, .001f))
	{
		for (auto& Mid : TexturedMaterials)
			if (Mid) Mid->SetScalarParameterValue(TEXT("SoilWater"), GroundWater);
		LastSoilWet = GroundWater;
	}
	if (RoadWeather && !FMath::IsNearlyEqual(RoadWater, LastRoadWet, .001f))
	{
		RoadWeather->SetScalarParameterValue(TEXT("RoadFilm"), RoadWater);
		LastRoadWet = RoadWater;
	}
	// The weather supplies ENU air velocity towards the destination.
	// Unreal X is north. Sample the surface layer separately at stem
	// and crown height, keeping simulation state read-only.
	if (CrownWeather || SwardWeather)
	{
		const auto& Weather = W->GetWeather();
		const auto High = Weather.WindAt(Weather.GroundM() + 10., 10.);
		const auto Low = Weather.WindAt(Weather.GroundM() + 1.5, 1.5);
		const FLinearColor Wind = FLinearColor(float(High.y), float(High.x), float(Low.y), float(Low.x)) * float(Air.wind_factor);
		if (!Wind.Equals(LastFoliageWind, .001f))
		{
			if (CrownWeather)
				CrownWeather->SetVectorParameterValue(TEXT("AirVelocity"), FLinearColor(Wind.R, Wind.G, 0.f));
			if (SwardWeather)
				SwardWeather->SetVectorParameterValue(TEXT("AirVelocity"), FLinearColor(Wind.B, Wind.A, 0.f));
			if (LastFoliageWind.R > 1.e7f)
				UE_LOG(LogSAM3D, Log, TEXT("Foliage weather %s: crown EN %.2f %.2f, grass EN %.2f %.2f m/s"),
				UTF8_TO_TCHAR(Weather.Preset().id.c_str()), High.x, High.y, Low.x, Low.y);
			LastFoliageWind = Wind;
		}
	}
	// The sim's ground should be the map's: say so once if the scenario plays on its own flat ground here.
	if (Map && GroundLink) BuildBridges(*GroundLink);
	RefreshCivilPower();
	if (!bWarnedFlat && Map)
	{
		bWarnedFlat = true;
		const simcore::MapTerrain Mt(Map, O);
		const double Diff = FMath::Abs(W->GetTerrain().HeightAt(3000.0, 2000.0) - Mt.HeightAt(3000.0, 2000.0)) +
							FMath::Abs(W->GetTerrain().HeightAt(-4000.0, -3000.0) - Mt.HeightAt(-4000.0, -3000.0));
		if (Diff > 0.5)
		{
			UE_LOG(LogSAM3D, Warning,
				TEXT("Map %s: the scenario plays on its own ground, not the map's (set its \"terrain\" to {\"type\": \"map\", \"map\": \"%s\"}): line of sight and heights won't match what you see"),
				*MapFile, *MapFile);
		}
	}
}

void ASimMapActor::BuildPreview()
{
	if (!Map)
	{
		std::string Error;
		Map = simcore::LoadMapCached(TCHAR_TO_UTF8(*FindDataDirectory()), TCHAR_TO_UTF8(*MapFile), &Error);
		if (!Map)
		{
			UE_LOG(LogSAM3D, Error, TEXT("Map %s: %s"), *MapFile, UTF8_TO_TCHAR(Error.c_str()));
			return;
		}
	}
	const simcore::GeoPoint& O = Map->Def().origin;
	FString Error;
	Build(FVector(O.LonDeg(), O.LatDeg(), O.alt_m), FindDataDirectory(), Error);
}

bool ASimMapActor::BuildMap(FString& OutError)
{
	USimWorldSubsystem* Sim = GetWorld() != nullptr ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr;
	const simcore::World* W = Sim != nullptr ? Sim->GetSimWorld() : nullptr;
	const FString Data = Sim != nullptr ? Sim->GetDataDirectory() : FindDataDirectory();
	if (W != nullptr && Sim->IsScenarioRunning())
	{
		const simcore::GeoPoint& O = W->Frame().Origin();
		return Build(FVector(O.LonDeg(), O.LatDeg(), O.alt_m), Data, OutError);
	}
	std::string Error;
	Map = simcore::LoadMapCached(TCHAR_TO_UTF8(*Data), TCHAR_TO_UTF8(*MapFile), &Error);
	if (!Map)
	{
		OutError = UTF8_TO_TCHAR(Error.c_str());
		return false;
	}
	const simcore::GeoPoint& O = Map->Def().origin;
	return Build(FVector(O.LonDeg(), O.LatDeg(), O.alt_m), Data, OutError);
}

bool ASimMapActor::Build(const FVector& FrameOriginLonLatAlt, const FString& DataDirectory, FString& OutError, bool bReleaseWindow)
{
	const double T0 = FPlatformTime::Seconds();
	std::string Error;
	Map = simcore::LoadMapCached(TCHAR_TO_UTF8(*DataDirectory), TCHAR_TO_UTF8(*MapFile), &Error);
	if (!Map)
	{
		OutError = UTF8_TO_TCHAR(Error.c_str());
		return false;
	}
	Country.reset();
	if (!CountryFile.IsEmpty())
	{
		// Built once a session (a fraction of a second) and kept: every raid's level draws the same country.
		static TMap<FString, std::shared_ptr<const simcore::CountryMap>> Cache;
		const FString Key = FPaths::Combine(DataDirectory, CountryFile);
		if (const std::shared_ptr<const simcore::CountryMap>* Found = Cache.Find(Key))
		{
			Country = *Found;
		}
		else
		{
			Country = simcore::LoadCountryMap(TCHAR_TO_UTF8(*DataDirectory), TCHAR_TO_UTF8(*CountryFile), &Error);
			if (!Country)
			{
				UE_LOG(LogSAM3D, Warning, TEXT("Map %s: the country %s does not load (%s): the map's far ground instead"), *MapFile, *CountryFile,
					UTF8_TO_TCHAR(Error.c_str()));
			}
			else
			{
				Cache.Add(Key, Country);
			}
		}
	}
	const double T1 = FPlatformTime::Seconds();
	const auto PreviousPower=MoveTemp(CivilPower);
	if (bReleaseWindow) SceneryMemory(TEXT("before release"));
	Clear();
	if (bReleaseWindow)
	{
		// DestroyComponent unregisters the scene proxies but the tile buffers and
		// collision data live until GC. Do not allocate a second district on top.
		FlushRenderingCommands();
		CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS, true);
		FlushRenderingCommands();
		FMemory::Trim();
		if (!SceneryMemory(TEXT("after release"))) return false;
	}
	SceneryAnchor = FSimSceneryWindow::PlayerLocation(GetWorld());
	if (!SceneryMemory(TEXT("layout"))) return false;
	GroundLink = std::make_shared<const simcore::MapFrameLink>(Map->Def().origin,
		simcore::GeoPoint::FromDegrees(FrameOriginLonLatAlt.Y, FrameOriginLonLatAlt.X, FrameOriginLonLatAlt.Z));
	const simcore::MapFrameLink& Link = *GroundLink;
	LoadDressing(DataDirectory);
	BuildGround(Link);
	if (!SceneryMemory(TEXT("terrain"))) return false;
	if (FleetStudioLocalGround())
	{
		BuildBoxes(Link);
		BuiltFor = FrameOriginLonLatAlt;
		UE_LOG(LogSAM3D, Log, TEXT("Fleet studio using local terrain and %d map instances"), BoxCount);
		return true;
	}
	BuildStrips(Link);
	if (!SceneryMemory(TEXT("surfaces"))) return false;
	StartCivilPower();
	if (PreviousPower && CivilPower) CivilPower->Grid.Resume(PreviousPower->Grid);
	BuildBoxes(Link);
	CrownWeather = nullptr;
	if (!SceneryMemory(TEXT("buildings"))) return false;
	SwardWeather = nullptr;
	LastFoliageWind = FLinearColor(1.e8f, 0.f, 0.f, 0.f);
	if (bDrawTrees && SimVegetation::Enabled())
	{
		if (auto* Base = SimVegetation::CrownMaterial())
			CrownWeather = UMaterialInstanceDynamic::Create(Base, this);
		if (auto* Base = LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Game/SAM3D/Map/M_PannoniaSward.M_PannoniaSward"), nullptr, LOAD_Quiet | LOAD_NoWarn))
			SwardWeather = UMaterialInstanceDynamic::Create(Base, this);
	}
	BuildTrees(Link);
	if (!SceneryMemory(TEXT("foliage"))) return false;
	BuildBridges(Link);
	BuildCrops(Link, DataDirectory);
	// The ground clutter round the camera (roadmap T6.1): simcore's ring and kinds, placed by the land's recipes (L2), one
	// ring that follows the camera.
	if (bDrawTrees && GroundLayers && Cover && DressRules)
	{
		auto ClutterRules = std::make_shared<simcore::scenery::ClutterRules>();
		std::string ClutterError;
		const FString ClutterPath = FPaths::Combine(DataDirectory, TEXT("scenery/clutter.json"));
		const FString RecipeDir = FPaths::Combine(DataDirectory, TEXT("scenery/recipes"));
		if (simcore::scenery::LoadClutterRules(TCHAR_TO_UTF8(*ClutterPath), *ClutterRules, &ClutterError) &&
			simcore::scenery::LoadClutterRecipes(TCHAR_TO_UTF8(*RecipeDir), *GroundLayers, *ClutterRules, &ClutterError))
		{
			USimClutterRing* Ring = NewObject<USimClutterRing>(this, TEXT("Map_clutter"));
			Ring->SetupAttachment(Root);
			Ring->RegisterComponent();
			if (SwardWeather)
				SwardWeather->SetVectorParameterValue(TEXT("CropBandCm"), FLinearColor(
					float(ClutterRules->crop_fade_from_m * 100.), float(ClutterRules->crop_fade_to_m * 100.), 0.f));
			if (Ring->Init(Map, GroundLink, Cover, DressRules, GroundLayers, ClutterRules, GroundDay(GetWorld()), SwardWeather.Get()))
			{
				AssetParts.Add(Ring);
			}
			else
			{
				Ring->DestroyComponent();
			}
		}
		else
		{
			UE_LOG(LogSAM3D, Warning, TEXT("Map: no ground clutter (%s)"), UTF8_TO_TCHAR(ClutterError.c_str()));
		}
	}
	if (Country && !FSimSceneryWindow::Enabled())
	{
		BuildCountry(FrameOriginLonLatAlt);
	}
	if (bDrawAssets)
	{
		BuildAssets(FrameOriginLonLatAlt);
	}
	if (CivilPower)
	{
		CivilPower->Install(*this,*Map,Link,bCollision,Parts,AssetParts);
		RefreshCivilPower();
	}
	if (!SceneryMemory(TEXT("ready"))) return false;
	BuiltFor = FrameOriginLonLatAlt;
	UE_LOG(LogSAM3D, Log, TEXT("Map %s drawn for the frame at %.5f N %.5f E: %d boxes%s, %d assets' models; laid out in %.2f s, meshes %.2f s"),
		UTF8_TO_TCHAR(Map->Def().map_id.c_str()), FrameOriginLonLatAlt.Y, FrameOriginLonLatAlt.X, BoxCount,
		Country ? TEXT(" in the country") : TEXT(""), AssetCount, T1 - T0, FPlatformTime::Seconds() - T1);
	return true;
}

void ASimMapActor::Clear()
{
	CivilPower.reset();
	PowerMaterial=nullptr;
	CrownWeather=nullptr;
	SwardWeather=nullptr;
	for (UHierarchicalInstancedStaticMeshComponent* P : Parts)
	{
		if (P != nullptr)
		{
			P->DestroyComponent();
		}
	}
	Parts.Reset();
	MassTiles.Reset();
	MassLastCount = 0;
	MassTileBounds.Reset();
	for (UProceduralMeshComponent* T : GroundTiles)
	{
		if (T != nullptr)
		{
			T->DestroyComponent();
		}
	}
	FieldGround.Reset();
	GroundTiles.Reset();
	GroundMaterials.Reset();
	if (RainField) RainField->Clear();
	RainField.Reset();
	WeatherAtlas = nullptr;
	TexturedMaterials.Reset();
	RoadWeather = nullptr;
	LastSoilWet = LastRoadWet = -1.f;
	GroundMasks.Reset();
	bLandscapeCanopy = false;
	CoverTextures.Reset();
	FarCover.reset();
	if (Strips != nullptr)
	{
		Strips->DestroyComponent();
		Strips = nullptr;
	}
	if (CountryStrips != nullptr)
	{
		CountryStrips->DestroyComponent();
		CountryStrips = nullptr;
	}
	for (auto& Span : Bridges) if (Span) Span->DestroyComponent();
	Bridges.Reset();
	BridgeCuts.Reset();
	LocalCuts.Reset();
	for (auto& Tile : CropTiles) if (Tile) Tile->DestroyComponent();
	CropTiles.Reset();
	for (USceneComponent* P : AssetParts)
	{
		if (P != nullptr)
		{
			P->DestroyComponent();
		}
	}
	AssetParts.Reset();
	FSimBasicModels::RemoveTurningAntennas(this);
	AssetCount = 0;
	BoxCount = 0;
}

UMaterialInterface* ASimMapActor::ColourMaterial(const FLinearColor& Colour)
{
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Base, this);
	if (Mid != nullptr)
	{
		Mid->SetVectorParameterValue(TEXT("Color"), Colour);
	}
	return Mid;
}

UMaterialInterface* ASimMapActor::RibbonMaterial(const FLinearColor& Colour, const FLinearColor& Channel, float Roughness)
{
	// The ribbons' material (roadmap S9, tools/ue_make_map_materials.py): the strip's colour times one channel of
	// T_MapRibbon; the plain colour without it.
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/SAM3D/Map/M_SimMapRibbon.M_SimMapRibbon"));
	if (Base == nullptr)
	{
		return ColourMaterial(Colour);
	}
	UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Base, this);
	if (Mid != nullptr)
	{
		Mid->SetVectorParameterValue(TEXT("Colour"), Colour);
		Mid->SetVectorParameterValue(TEXT("Channel"), Channel);
		Mid->SetScalarParameterValue(TEXT("Roughness"), Roughness);
	}
	return Mid;
}

UMaterialInterface* ASimMapActor::GroundMaterialFor(const simcore::scenery::CoverGrid* Grid)
{
	const FString Key = Grid != nullptr ? FString(UTF8_TO_TCHAR(Grid->id.c_str())) : FString(TEXT("-"));
	if (TObjectPtr<UMaterialInterface>* Found = GroundMaterials.Find(Key))
	{
		return *Found;
	}
	// The ground's material (roadmap S9): M_SimMapGround's detail and normal textures over the land cover's colours; the
	// vertex colour material without it.
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/SAM3D/Map/M_SimMapGround.M_SimMapGround"));
	if (Base == nullptr)
	{
		Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/SAM3D/Map/M_SimMapVertexColor.M_SimMapVertexColor"));
		if (Base == nullptr)
		{
			Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineDebugMaterials/VertexColorMaterial.VertexColorMaterial"));
		}
		GroundMaterials.Add(Key, Base);
		return Base;
	}
	UMaterialInterface* Result = Base;
	if (Grid != nullptr && DressRules && Map && Grid->cols > 0 && Grid->rows > 0)
	{
		// The land cover cell by cell as a texture: each texel a cell's colour (sRGB) and its detail kind in A (0 a field,
		// 128 grass and litter, 255 hard ground: simcore CoverDetail), row 0 the grid's south, as the material reads it
		// through CoverRect. Bilinear, so the cells' edges are soft at 25 m, sharper than the vertices' colours at 50 m.
		UTexture2D* Tex = UTexture2D::CreateTransient(Grid->cols, Grid->rows, PF_B8G8R8A8);
		if (Tex != nullptr)
		{
			Tex->SRGB = true;
			Tex->Filter = TF_Bilinear;
			Tex->AddressX = TA_Clamp;
			Tex->AddressY = TA_Clamp;
			Tex->NeverStream = true;
			FTexture2DMipMap& Mip = Tex->GetPlatformData()->Mips[0];
			FColor* Texels = static_cast<FColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
			const simcore::MapDef& D = Map->Def();
			for (int32 r = 0; r < Grid->rows; ++r)
			{
				for (int32 c = 0; c < Grid->cols; ++c)
				{
					const std::size_t I = Grid->Index(c, r);
					const simcore::scenery::Cover K = Grid->CoverOf(c, r);
					FLinearColor Col = Linear(simcore::scenery::CoverRaster::ColourOf(*DressRules, K, Grid->crop[I]));
					// A little browner up the hills, as the vertices' colours (BuildGround).
					const double H = Map->GroundHeight(Grid->CentreEast(c), Grid->CentreNorth(r));
					const double Rise = FMath::Clamp((H - D.base_m) / 60.0, -0.3, 1.0);
					Col = FMath::Lerp(Col, FLinearColor(0.30f, 0.27f, 0.18f), static_cast<float>(FMath::Max(0.0, Rise) * 0.25));
					FColor Out = Col.ToFColor(true);
					Out.A = static_cast<uint8>(FMath::Clamp(simcore::scenery::CoverDetail(K) * 128, 0, 255));
					Texels[I] = Out;
				}
			}
			Mip.BulkData.Unlock();
			Tex->UpdateResource();
			CoverTextures.Add(Tex);
			UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Base, this);
			if (Mid != nullptr)
			{
				Mid->SetTextureParameterValue(TEXT("CoverTex"), Tex);
				Mid->SetVectorParameterValue(TEXT("CoverRect"),
					FLinearColor(static_cast<float>(Grid->west_m / 1000.0), static_cast<float>(Grid->south_m / 1000.0),
						static_cast<float>(Grid->cols * Grid->cell_m / 1000.0), static_cast<float>(Grid->rows * Grid->cell_m / 1000.0)));
				Mid->SetScalarParameterValue(TEXT("UseCover"), 1.0f);
				Result = Mid;
			}
		}
	}
	GroundMaterials.Add(Key, Result);
	return Result;
}

FVector ASimMapActor::GroundVertex(const simcore::MapFrameLink& Link, const simcore::MapGrid& Grid, int32 C, int32 R)
{
	return ToUnreal(Link.GroundPoint(Grid.EastOf(C), Grid.NorthOf(R), Grid.At(C, R)));
}

bool ASimMapActor::BuildForFrame(const FVector& FrameOriginLonLatAlt, FString& OutError)
{
	return Build(FrameOriginLonLatAlt, FindDataDirectory(), OutError);
}

bool ASimMapActor::DrawnGroundAt(const FVector& UnrealPos, FVector& OutGround) const
{
	// Straight down the frame's up (Unreal Z: a ground point keeps its east and north, MapFrameLink::GroundPoint), so a
	// face is found by its corners' X and Y alone; the skirts, edge-on from above, have none.
	bool bFound = false;
	double Highest = -UE_BIG_NUMBER;
	for (const TObjectPtr<UProceduralMeshComponent>& TilePtr : GroundTiles)
	{
		UProceduralMeshComponent* Tile = TilePtr.Get();
		if (Tile == nullptr)
		{
			continue;
		}
		const FBox Box = Tile->Bounds.GetBox();
		if (UnrealPos.X < Box.Min.X || UnrealPos.X > Box.Max.X || UnrealPos.Y < Box.Min.Y || UnrealPos.Y > Box.Max.Y)
		{
			continue;
		}
		const FProcMeshSection* Section = Tile->GetProcMeshSection(0);
		if (Section == nullptr)
		{
			continue;
		}
		const FTransform& Xf = Tile->GetComponentTransform();
		const TArray<FProcMeshVertex>& Verts = Section->ProcVertexBuffer;
		const TArray<uint32>& Index = Section->ProcIndexBuffer;
		for (int32 I = 0; I + 2 < Index.Num(); I += 3)
		{
			const FVector A = Xf.TransformPosition(Verts[static_cast<int32>(Index[I])].Position);
			const FVector B = Xf.TransformPosition(Verts[static_cast<int32>(Index[I + 1])].Position);
			const FVector C = Xf.TransformPosition(Verts[static_cast<int32>(Index[I + 2])].Position);
			const double D = (B.X - A.X) * (C.Y - A.Y) - (C.X - A.X) * (B.Y - A.Y);
			if (FMath::Abs(D) < 1.0)  // under a square centimetre from above: a skirt
			{
				continue;
			}
			const double U = ((UnrealPos.X - A.X) * (C.Y - A.Y) - (C.X - A.X) * (UnrealPos.Y - A.Y)) / D;
			const double V = ((B.X - A.X) * (UnrealPos.Y - A.Y) - (UnrealPos.X - A.X) * (B.Y - A.Y)) / D;
			if (U < -1e-9 || V < -1e-9 || U + V > 1.0 + 1e-9)
			{
				continue;
			}
			const double Z = A.Z + U * (B.Z - A.Z) + V * (C.Z - A.Z);
			if (Z > Highest)
			{
				Highest = Z;
				bFound = true;
			}
		}
	}
	if (bFound)
	{
		OutGround = FVector(UnrealPos.X, UnrealPos.Y, Highest);
	}
	return bFound;
}

bool ASimMapActor::GroundAt(const FVector& UnrealPos, FVector& OutGround, FVector* OutNormal) const
{
	if (!Map || !GroundLink)
	{
		return false;
	}
	const simcore::Vec3 P = USimWorldSubsystem::UnrealToEnu(UnrealPos);
	const simcore::MapPoint Mp = GroundLink->FrameToMap(P.x, P.y);
	const int32 Level = Map->LevelAt(Mp.east_m, Mp.north_m);
	if (Level < 0)
	{
		return false;
	}
	const double H = Map->GroundHeight(Mp.east_m, Mp.north_m);
	OutGround = ToUnreal(simcore::GroundPointInFrame(GroundLink->Frame(), P.x, P.y, H));
	if (FieldGround) OutGround.Z += FieldGround->Offset(UnrealPos);
	if (OutNormal != nullptr)
	{
		// The face of the triangle the point is on: {A, B, C} or {B, D, C} of its cell (MapGrid::SampleTri).
		const std::vector<const simcore::MapGrid*> Levels = Map->DrawnLevels();
		const simcore::MapGrid& G = *Levels[static_cast<std::size_t>(Level)];
		int C = 0, R = 0;
		G.CellOf(Mp.east_m, Mp.north_m, C, R);
		const double Tx = (Mp.east_m - G.EastOf(C)) / G.spacing_m, Ty = (Mp.north_m - G.NorthOf(R)) / G.spacing_m;
		const bool bLower = Tx + Ty <= 1.0;
		const FVector A = bLower ? GroundVertex(*GroundLink, G, C, R) : GroundVertex(*GroundLink, G, C + 1, R + 1);
		const FVector B = GroundVertex(*GroundLink, G, C + 1, R);
		const FVector Cc = GroundVertex(*GroundLink, G, C, R + 1);
		FVector Nrm = FVector::CrossProduct(B - A, Cc - A).GetSafeNormal();
		if (Nrm.Z < 0.0)
		{
			Nrm = -Nrm;
		}
		if (FieldGround && FieldGround->Offset(UnrealPos) < 0.)
		{
			const double DzX = FieldGround->Offset(UnrealPos+FVector(1.,0.,0.))-FieldGround->Offset(UnrealPos);
			const double DzY = FieldGround->Offset(UnrealPos+FVector(0.,1.,0.))-FieldGround->Offset(UnrealPos);
			if (FMath::Abs(DzX)+FMath::Abs(DzY)<1.5)
				Nrm = (Nrm-FVector(DzX,DzY,0.)*Nrm.Z).GetSafeNormal();
		}
		*OutNormal = Nrm.IsNearlyZero() ? FVector::UpVector : Nrm;
	}
	return true;
}

void ASimMapActor::LoadDressing(const FString& DataDirectory)
{
	// The map's dressing (roadmap R6): the rules, the land cover and the trees, simcore's (scenery/map_dressing.hpp), built
	// once per map. Without the rules' file the defaults (the file's values) serve.
	const FString RulesPath = FPaths::Combine(DataDirectory, TEXT("scenery/map_dressing.json"));
	FSimDressingCache& C = GSimDressingCache;
	if (C.Map.lock() != Map || C.RulesPath != RulesPath || !C.Rules || !C.Cover || !C.Dressing)
	{
		const double T0 = FPlatformTime::Seconds();
		std::shared_ptr<simcore::scenery::DressingRules> Rules = std::make_shared<simcore::scenery::DressingRules>();
		std::string Error;
		if (!simcore::scenery::LoadDressingRules(TCHAR_TO_UTF8(*RulesPath), *Rules, &Error))
		{
			UE_LOG(LogSAM3D, Warning, TEXT("Map %s: %s: the dressing's defaults instead"), *MapFile, UTF8_TO_TCHAR(Error.c_str()));
		}
		C.Map = Map;
		C.RulesPath = RulesPath;
		C.Rules = Rules;
		auto Trees = std::make_shared<simcore::scenery::MapDressing>(simcore::scenery::PlaceTrees(*Map, *Rules));
		C.Cover = std::make_shared<const simcore::scenery::CoverRaster>(simcore::scenery::CountryGardens(*Map, *Rules, Trees.get()));
		C.Dressing = Trees;
		UE_LOG(LogSAM3D, Log, TEXT("Map %s: dressing %d trees, %d wood masses, the land cover in %d squares (%.2f s)"), *MapFile,
			static_cast<int32>(C.Dressing->trees.size() + C.Dressing->district_woods.size()), static_cast<int32>(C.Dressing->masses.size()), static_cast<int32>(C.Cover->grids.size()),
			FPlatformTime::Seconds() - T0);
	}
	DressRules = C.Rules;
	Cover = C.Cover;
	Dressing = C.Dressing;
	// The ground's layers (roadmap T1): a small file, read each build. Without it the ground keeps the cover's colours.
	GroundLayers.reset();
	const FString LayersPath = FPaths::Combine(DataDirectory, TEXT("scenery/ground_layers.json"));
	std::shared_ptr<simcore::scenery::GroundLayerRules> LayerRules = std::make_shared<simcore::scenery::GroundLayerRules>();
	std::string Error;
	if (simcore::scenery::LoadGroundLayers(TCHAR_TO_UTF8(*LayersPath), *DressRules, *LayerRules, &Error))
	{
		GroundLayers = LayerRules;
	}
	else
	{
		UE_LOG(LogSAM3D, Warning, TEXT("Map %s: %s: the ground keeps the land cover's colours"), *MapFile, UTF8_TO_TCHAR(Error.c_str()));
	}
}

TArray<UMaterialInterface*> ASimMapActor::TexturedGround(const simcore::MapFrameLink& Link, const std::vector<const simcore::MapGrid*>& Levels)
{
	TArray<UMaterialInterface*> Out;
	Out.Init(nullptr, static_cast<int32>(Levels.size()));
	if (!bTexturedGround || !GroundLayers || !Cover || !DressRules)
	{
		return Out;
	}
	// The ground material with this machine's texture arrays (tools/ue_build_ground_material.py makes it once the
	// textures are fetched, docs/scenery/TERRAIN_ROADMAP.md). Not there: the plain ground, said once.
	UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/PannoniaGround/MI_SimGround.MI_SimGround"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	const bool bLandscape = Parent != nullptr;
	if (!bLandscape)
	{
		Parent = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ThirdParty/Ground/MI_SimGround.MI_SimGround"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (Parent == nullptr)
	{
		static bool bSaid = false;
		if (!bSaid)
		{
			bSaid = true;
			UE_LOG(LogSAM3D, Log, TEXT("Map %s: no /Game/ThirdParty/Ground/MI_SimGround on this machine: the ground keeps the land cover's colours "
				"(python tools/fetch_textures.py, then tools/ue_build_ground_material.py)"), *MapFile);
		}
		return Out;
	}
	const int Day = GroundDay(GetWorld());
	// The world's (east, north) in m to the map's: the scenario's frame is the world's less this actor's place, and the
	// frame's (east, north) goes to the map's by an affine map (MapFrameLink::FrameToMap, exactly). The material finds a
	// pixel's land cover cell by it (the tiles' UVs would do, but a procedural mesh may store them as 16-bit floats: steps
	// of 30 m this far out).
	const FVector Here = GetActorLocation();
	const double ActE = Here.Y / 100.0, ActN = Here.X / 100.0;
	const simcore::MapPoint O = Link.FrameToMap(0.0, 0.0), Ex = Link.FrameToMap(1000.0, 0.0), Ny = Link.FrameToMap(0.0, 1000.0);
	const double Ma = (Ex.east_m - O.east_m) / 1000.0, Mb = (Ny.east_m - O.east_m) / 1000.0;
	const double Mc = (Ex.north_m - O.north_m) / 1000.0, Md = (Ny.north_m - O.north_m) / 1000.0;
	const FLinearColor MapOff(static_cast<float>(O.east_m - Ma * ActE - Mb * ActN), static_cast<float>(O.north_m - Mc * ActE - Md * ActN), 0.0f, 0.0f);
	const FLinearColor MapAxes(static_cast<float>(Ma), static_cast<float>(Mb), static_cast<float>(Mc), static_cast<float>(Md));
	FLinearColor Tiles[4], Patches[4], Breaks[4], Furrows[4], FurrowDepths[4];
	for (int32 I = 0; I < simcore::scenery::kMaxGroundLayers; ++I)
	{
		const bool bLayer = I < static_cast<int32>(GroundLayers->layers.size());
		Tiles[I / 4].Component(I % 4) = bLayer ? static_cast<float>(GroundLayers->layers[I].tile_m) : 3.0f;
		// Its surface's variation (plot lab, roadmap L4): damp and dry patches, and its repeat broken.
		Patches[I / 4].Component(I % 4) = bLayer ? static_cast<float>(GroundLayers->layers[I].patch) : 0.0f;
		Breaks[I / 4].Component(I % 4) = bLayer ? static_cast<float>(GroundLayers->layers[I].break_up) : 0.0f;
		// Its furrows drawn procedurally: spacing and depth, m.
		Furrows[I / 4].Component(I % 4) = bLayer ? static_cast<float>(GroundLayers->layers[I].furrow_m) : 0.0f;
		FurrowDepths[I / 4].Component(I % 4) = bLayer ? static_cast<float>(GroundLayers->layers[I].furrow_depth_m) : 0.0f;
	}
	// The far ground wears the country's land cover (roadmap T3.2): baked once a session (a second) and kept.
	if (Country && !FarCover)
	{
		static TMap<FString, std::shared_ptr<const simcore::scenery::CoverGrid>> FarCache;
		const FString Key = MapFile + TEXT("|") + CountryFile;
		if (const std::shared_ptr<const simcore::scenery::CoverGrid>* Found = FarCache.Find(Key))
		{
			FarCover = *Found;
		}
		else
		{
			FarCover = std::make_shared<const simcore::scenery::CoverGrid>(simcore::scenery::CountrySurface(*Map, *Country, *DressRules));
			FarCache.Add(Key, FarCover);
		}
	}
	// A level is drawn with the land cover square that matches it: a detail area's own, the map proper's ("map"), the far
	// ground's.
	const simcore::MapGrid& Proper = Map->CoreGrid();
	const FSimSceneryWindow LocalView(GetWorld(), Link);
	for (std::size_t L = 0; L < Levels.size(); ++L)
	{
		const simcore::MapGrid& G = *Levels[L];
		const simcore::scenery::CoverGrid* Square = nullptr;
		if (!LocalView.Intersects(G.west_m, G.south_m, G.EastOf(G.cols-1), G.NorthOf(G.rows-1), FSimSceneryWindow::TerrainReachM)) continue;
		// Both levels share the same country mask, including the western and southern border.
		if (&G == &Map->CountryGrid() && L > 0 && Levels[L - 1] == &Map->FarGrid())
		{
			Out[static_cast<int32>(L)] = Out[static_cast<int32>(L - 1)];
			continue;
		}
		const bool bFarLevel = &G == &Map->FarGrid() && FarCover != nullptr;
		if (bFarLevel)
		{
			Square = FarCover.get();
		}
		for (const simcore::scenery::CoverGrid& C : Cover->grids)
		{
			if (bFarLevel)
			{
				break;
			}
			const bool bProper = C.id == "map";
			if ((&G == &Proper) == bProper && (bProper || (FMath::Abs(C.west_m - G.west_m) < 1.0 && FMath::Abs(C.south_m - G.south_m) < 1.0)))
			{
				Square = &C;
				break;
			}
		}
		if (Square == nullptr)
		{
			continue;
		}
		auto Surface = simcore::scenery::BakeGroundMask(*Square, *DressRules, *GroundLayers, Day);
		if (bFarLevel && !bLandscape)
		{
			// The existing soil-and-gravel texture doubles as exposed scree.
			// Change only the material mask, keeping land use and tree cover intact.
			const int Gravel = GroundLayers->LayerOnDay(simcore::scenery::Cover::Town, 0, 0, Day);
			for (int Row = 0; Gravel >= 0 && Row < Surface.rows; ++Row)
			{
				for (int Col = 0; Col < Surface.cols; ++Col)
				{
					if (Square->CoverOf(Col, Row) != simcore::scenery::Cover::Field) continue;
					const double E = Square->CentreEast(Col), N = Square->CentreNorth(Row);
					const double H = G.SampleTri(E, N);
					if (H < 950.0) continue;
					const double Relief = FMath::Abs(G.SampleTri(E + 250, N) - G.SampleTri(E - 250, N))
						+ FMath::Abs(G.SampleTri(E, N + 250) - G.SampleTri(E, N - 250));
					const double Line = 1480.0 + 360.0 * simcore::noise::Value(Map->Def().seed ^ 75, E, N, 940.0);
					if (H + Relief * 2.5 < Line) continue;
					auto* Pixel = &Surface.texels[4 * Square->Index(Col, Row)];
					Pixel[0] = static_cast<uint8>(Gravel);
					Pixel[1] = Pixel[3] = 0;
					Pixel[2] = 64;
				}
			}
		}
		UTexture2D* Mask = MaskTexture(Surface);
		if (Mask == nullptr)
		{
			continue;
		}
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Parent, this);
		Mid->SetTextureParameterValue(TEXT("Mask"), Mask);
		if (bLandscape)
		{
			const auto Context = simcore::scenery::LandscapeMask(*Square, Map->Layout(), G, Map->CountryGrid(),
				Country ? &Country->Def() : nullptr, Map->Def());
			if (UTexture2D* WeightMap = MaskTexture(Context, true))
			{
				GroundMasks.Add(WeightMap);
				Mid->SetTextureParameterValue(TEXT("LandscapeWeights"), WeightMap);
				Mid->SetScalarParameterValue(TEXT("UseLandscape"), 1.0f);
				if (bFarLevel) bLandscapeCanopy = true;
			}
		}
		// -SimGroundDebug=1 or 2: the material draws what it found (the layers, the depth) instead of the ground (a probe).
		float GroundDebug = 0.0f;
		FParse::Value(FCommandLine::Get(), TEXT("SimGroundDebug="), GroundDebug);
		Mid->SetScalarParameterValue(TEXT("Debug"), GroundDebug);
		// The layers' average colours take over from the detail textures: near on the map proper, after 180 m on the
		// far ground. They give way to the vertex colours over 60-120 km,
		// the same for every level, so the map proper and the far ground meet at the same colour at any depth (the 40 km map
		// seen from one edge has its far edge 40-57 km off; roadmap T3.2).
		Mid->SetScalarParameterValue(TEXT("FarStartM"), bFarLevel ? 180.0f : 400.0f);
		Mid->SetScalarParameterValue(TEXT("FarLengthM"), bFarLevel ? 720.0f : 1600.0f);
		Mid->SetScalarParameterValue(TEXT("CoverStartM"), 60000.0f);
		Mid->SetScalarParameterValue(TEXT("CoverLengthM"), 60000.0f);
		Mid->SetVectorParameterValue(TEXT("MapOff"), MapOff);
		Mid->SetVectorParameterValue(TEXT("MapAxes"), MapAxes);
		Mid->SetScalarParameterValue(TEXT("PeriodM"), static_cast<float>(simcore::scenery::kGroundTilePeriodM));
		// The square in the map's frame, km.
		Mid->SetVectorParameterValue(TEXT("MaskRect"), FLinearColor(static_cast<float>(Square->west_m / 1000.0), static_cast<float>(Square->south_m / 1000.0),
			static_cast<float>(Square->cell_m * Square->cols / 1000.0), static_cast<float>(Square->cell_m * Square->rows / 1000.0)));
		Mid->SetScalarParameterValue(TEXT("MaskCols"), static_cast<float>(Square->cols));
		Mid->SetScalarParameterValue(TEXT("MaskRows"), static_cast<float>(Square->rows));
		// The plain's fields (simcore/farm_fields.hpp), found exactly by the material's port of FieldAt. The seed is a 32-bit
		// number: two halves, each exact in a float. Without a "farmland" block the estate size 0 turns the port off.
		if (Map->Def().farmland.laid)
		{
			const simcore::FieldGrid FG = Map->Fields();
			Mid->SetVectorParameterValue(TEXT("FieldGridA"), FLinearColor(static_cast<float>(FG.estate_m), static_cast<float>(FG.length_min_m),
				static_cast<float>(FG.length_max_m), static_cast<float>(FG.width_min_m)));
			Mid->SetVectorParameterValue(TEXT("FieldGridB"), FLinearColor(static_cast<float>(FG.width_max_m), static_cast<float>(FG.seed >> 16),
				static_cast<float>(FG.seed & 0xFFFFu), 0.0f));
		}
		Mid->SetVectorParameterValue(TEXT("TileA"), Tiles[0]);
		Mid->SetVectorParameterValue(TEXT("TileB"), Tiles[1]);
		Mid->SetVectorParameterValue(TEXT("TileC"), Tiles[2]);
		Mid->SetVectorParameterValue(TEXT("TileD"), Tiles[3]);
		Mid->SetVectorParameterValue(TEXT("PatchA"), Patches[0]);
		Mid->SetVectorParameterValue(TEXT("PatchB"), Patches[1]);
		Mid->SetVectorParameterValue(TEXT("PatchC"), Patches[2]);
		Mid->SetVectorParameterValue(TEXT("PatchD"), Patches[3]);
		Mid->SetVectorParameterValue(TEXT("BreakA"), Breaks[0]);
		Mid->SetVectorParameterValue(TEXT("BreakB"), Breaks[1]);
		Mid->SetVectorParameterValue(TEXT("BreakC"), Breaks[2]);
		Mid->SetVectorParameterValue(TEXT("BreakD"), Breaks[3]);
		Mid->SetVectorParameterValue(TEXT("FurrowA"), Furrows[0]);
		Mid->SetVectorParameterValue(TEXT("FurrowB"), Furrows[1]);
		Mid->SetVectorParameterValue(TEXT("FurrowC"), Furrows[2]);
		Mid->SetVectorParameterValue(TEXT("FurrowD"), Furrows[3]);
		Mid->SetVectorParameterValue(TEXT("FurrowDepthA"), FurrowDepths[0]);
		Mid->SetVectorParameterValue(TEXT("FurrowDepthB"), FurrowDepths[1]);
		Mid->SetVectorParameterValue(TEXT("FurrowDepthC"), FurrowDepths[2]);
		Mid->SetVectorParameterValue(TEXT("FurrowDepthD"), FurrowDepths[3]);
		GroundMasks.Add(Mask);
		TexturedMaterials.Add(Mid);
		Out[static_cast<int32>(L)] = Mid;
	}
	// The sunken lanes' tiles (A.3.34) are the map proper's ground, finer: its material.
	for (std::size_t L = 0; L < Levels.size(); ++L)
	{
		if (Levels[L] == &Proper)
		{
			for (std::size_t T = 0; T < Levels.size(); ++T)
			{
				if (Map->IsLaneTile(T))
				{
					Out[static_cast<int32>(T)] = Out[static_cast<int32>(L)];
				}
			}
		}
	}
	UE_LOG(LogSAM3D, Log, TEXT("Map %s: the textured ground on %d of %d levels (crops of day %d)"), *MapFile, TexturedMaterials.Num(), static_cast<int32>(Levels.size()),
		Day);
	return Out;
}

void ASimMapActor::BuildGround(const simcore::MapFrameLink& Link)
{
	const FSimSceneryWindow LocalView(GetWorld(), Link);
	// The optional low-memory art review only needs the tiles around its concrete pads.
	TArray<FVector2D> ReviewSites;
	if (FleetStudioLocalGround())
	{
		for (const simcore::MapBox& B : Map->Layout().boxes)
			if (B.part == simcore::MapPart::Pad) ReviewSites.Emplace(B.east_m, B.north_m);
	}
	// The ground's material per level (GroundMaterialFor, roadmap S9): the land cover's grid as a texture where the level
	// has one, the vertices' colours elsewhere.
	const simcore::MapData& M = *Map;
	const simcore::MapDef& D = M.Def();
	// One ground (roadmap R5): every level simcore samples (MapData::DrawnLevels: the map proper at 50 m, its far
	// ground at 250 m, the country's 1 km grid and the 4 km land beyond it), each vertex simcore's node placed straight
	// down the scenario frame's up (MapFrameLink::GroundPoint), each cell the two triangles MapGrid::SampleTri samples,
	// a coarser level leaving out only the cells wholly under a finer one (MapData::DrawsCell). No sinks, no patches
	// laid over it: what stands on the sim's ground stands on this. A skirt 5 m deep hangs from every edge where a level
	// stops, to hide the cracks where a coarse edge meets the finer level's nodes.
	if (Country && !D.far_ground)
	{
		UE_LOG(LogSAM3D, Warning, TEXT("Map %s: no \"far_ground\" (the country's file): the country's ground is not drawn round it"), *MapFile);
	}
	const simcore::MapFrameLink ToCountry(Country ? Country->Def().ground.origin : D.origin, D.origin);
	const simcore::MapFrameLink CountryToMap(D.origin, Country ? Country->Def().ground.origin : D.origin);
	// The towns the map does not draw itself: their ground in the town's colour (the patch laid over it before R5).
	struct FTown
	{
		double E, N, R2;
	};
	TArray<FTown> Towns;
	if (Country)
	{
		for (const simcore::CountrySettlementDef& S : Country->Def().settlements)
		{
			const simcore::MapPoint P = CountryToMap.FrameToMap(S.centre.east_m, S.centre.north_m);
			const bool bUnderMap = P.east_m > D.west_m - S.radius_m && P.east_m < D.east_m + S.radius_m && P.north_m > D.south_m - S.radius_m &&
								   P.north_m < D.north_m + S.radius_m;
			if (!bUnderMap)
			{
				Towns.Add({P.east_m, P.north_m, S.radius_m * S.radius_m});
			}
		}
	}
	const FLinearColor TownColour(0.21f, 0.2f, 0.18f);
	const std::vector<const simcore::MapGrid*> Levels = M.DrawnLevels();
	// The map proper and the detail areas with their layers' textures where this machine has them (roadmap T1).
	const TArray<UMaterialInterface*> Textured = TexturedGround(Link, Levels);
	// The detail areas (roadmap R6) come first in the levels: one inside the map proper is drawn as the map proper is
	// (its colours, collision, shadows), one beyond it as the far ground near the scenario is.
	const auto IsCoreLike = [&](std::size_t Level)
	{
		const simcore::MapGrid* G = Levels[Level];
		return G == &M.CoreGrid() || (Level < M.FinerLevelCount() && D.InCore(G->west_m + 1.0, G->south_m + 1.0));
	};
	const auto IsFarLike = [&](std::size_t Level)
	{
		return Levels[Level] == &M.FarGrid() || (Level < M.FinerLevelCount() && !IsCoreLike(Level));
	};
	const auto Colour = [&](std::size_t Level, double E, double N, double H)
	{
		// The map proper and the detail areas: the land cover's colour (roadmap R6: a field's crop, a wood, a town, military
		// ground), a little browner up the hills and greener low by the river, as GroundColour tints its fields.
		if ((IsCoreLike(Level) || Level < M.FinerLevelCount()) && Cover && DressRules && Cover->Has(E, N))
		{
			FLinearColor C = Linear(Cover->ColourAt(*DressRules, E, N));
			const double Rise = FMath::Clamp((H - D.base_m) / 60.0, -0.3, 1.0);
			C = FMath::Lerp(C, FLinearColor(0.30f, 0.27f, 0.18f), static_cast<float>(FMath::Max(0.0, Rise) * 0.25));
			return C;
		}
		if (IsCoreLike(Level))
		{
			return GroundColour(D, E, N, H);
		}
		for (const FTown& T : Towns)
		{
			if (FMath::Square(E - T.E) + FMath::Square(N - T.N) < T.R2)
			{
				return TownColour;
			}
		}
		if (!Country)
		{
			return GroundColour(D, E, N, H);
		}
		if (FarCover && DressRules && FarCover->Covers(E, N))
		{
			const std::size_t Cell = FarCover->IndexAt(E, N);
			return Linear(simcore::scenery::CoverRaster::ColourOf(*DressRules,
				static_cast<simcore::scenery::Cover>(FarCover->cover[Cell]), FarCover->crop[Cell]));
		}
		const simcore::MapPoint P = ToCountry.FrameToMap(E, N);
		return CoverTint(GroundColour(IsFarLike(Level) ? D : Country->Def().ground, E, N, H), Country->LandCoverAt(P.east_m, P.north_m));
	};
	// The ground material's detail kind in the vertex colour's alpha (roadmap S9): simcore's CoverDetail halved (0 a field,
	// 0.5 grass and litter, 1 hard ground), from the land cover where the map has one, else the towns' and the country's.
	const auto DetailKind = [&](std::size_t Level, double E, double N)
	{
		if ((IsCoreLike(Level) || Level < M.DetailGrids().size()) && Cover && Cover->Has(E, N))
		{
			return 0.5f * static_cast<float>(simcore::scenery::CoverDetail(Cover->At(E, N)));
		}
		if (IsCoreLike(Level))
		{
			return 0.0f;
		}
		for (const FTown& T : Towns)
		{
			if (FMath::Square(E - T.E) + FMath::Square(N - T.N) < T.R2)
			{
				return 1.0f;
			}
		}
		if (!Country)
		{
			return 0.0f;
		}
		const simcore::MapPoint P = ToCountry.FrameToMap(E, N);
		const std::string Land = Country->LandCoverAt(P.east_m, P.north_m);
		return Land == "town" ? 1.0f : (Land == "forest" || Land == "marsh" ? 0.5f : 0.0f);
	};
	// The vertex colour's alpha: on a level with the textured ground (roadmap T1), a village pond's wet margin on a sunken
	// lane's tile (A.3.35: its material darkens and smooths the ground by 1 - alpha), 1 elsewhere; else the S9 detail kind.
	const auto VertexAlpha = [&](std::size_t Level, double E, double N, bool bLane) -> float
	{
		if (Textured[static_cast<int32>(Level)] != nullptr)
		{
			return bLane ? static_cast<float>(1.0 - M.PondWetness(E, N)) : 1.0f;
		}
		return DetailKind(Level, E, N);
	};
	// The land cover's grid a level is drawn with: the map proper's ("map") or a detail area's (its id); none beyond.
	const auto CoverGridFor = [&](std::size_t Level) -> const simcore::scenery::CoverGrid*
	{
		if (!Cover)
		{
			return nullptr;
		}
		const simcore::MapGrid* G = Levels[Level];
		std::string Id;
		if (G == &M.CoreGrid())
		{
			Id = "map";
		}
		else if (Level < M.DetailGrids().size())
		{
			const double Ce = G->west_m + 0.5 * G->spacing_m * (G->cols - 1), Cn = G->south_m + 0.5 * G->spacing_m * (G->rows - 1);
			for (const simcore::MapDetailDef& A : D.detail)
			{
				if (A.Contains(Ce, Cn))
				{
					Id = A.id;
				}
			}
		}
		if (Id.empty())
		{
			return nullptr;
		}
		for (const simcore::scenery::CoverGrid& Cg : Cover->grids)
		{
			if (Cg.id == Id)
			{
				return &Cg;
			}
		}
		return nullptr;
	};
	// The scenario's origin in the map: the far ground's tiles within 15 km of it take queries (the camera's, physics').
	const simcore::MapPoint Here = Link.FrameToMap(0.0, 0.0);
	constexpr double QueryReachM = 15000.0;
	constexpr double SkirtM = 5.0;
	struct FLaneBlock
	{
		std::size_t Level = 0;
		TArray<FVector> Verts;
		TArray<FVector> Normals;
		TArray<FLinearColor> Colours;
		TArray<FVector2D> Uv;
		TArray<int32> Tris;
	};
	TMap<FIntPoint, FLaneBlock> LaneBlocks;
	// One square of a level as a mesh of its own: cells [C0, C1) x [R0, R1).
	auto AddSection = [&](std::size_t Level, int32 C0, int32 C1, int32 R0, int32 R1)
	{
		const simcore::MapGrid& G = *Levels[Level];
		if (!LocalView.Intersects(G.EastOf(C0), G.NorthOf(R0), G.EastOf(C1), G.NorthOf(R1), FSimSceneryWindow::TerrainReachM)) return;
		if (!ReviewSites.IsEmpty())
		{
			const double West=FMath::Min(G.EastOf(C0),G.EastOf(C1))-750.;
			const double East=FMath::Max(G.EastOf(C0),G.EastOf(C1))+750.;
			const double South=FMath::Min(G.NorthOf(R0),G.NorthOf(R1))-750.;
			const double North=FMath::Max(G.NorthOf(R0),G.NorthOf(R1))+750.;
			if (!ReviewSites.ContainsByPredicate([&](const FVector2D& V)
				{ return V.X>=West && V.X<=East && V.Y>=South && V.Y<=North; })) return;
		}
		const int32 Nc = C1 - C0 + 1, Nr = R1 - R0 + 1;
		TArray<int32> Tris;
		TArray<uint8> Drawn;
		Drawn.SetNumZeroed((C1 - C0) * (R1 - R0));
		bool bAny = false;
		for (int32 r = R0; r < R1; ++r)
		{
			for (int32 c = C0; c < C1; ++c)
			{
				const bool bDraws = M.DrawsCell(Level, c, r);
				Drawn[(r - R0) * (C1 - C0) + (c - C0)] = bDraws ? 1 : 0;
				bAny = bAny || bDraws;
			}
		}
		if (!bAny)
		{
			return;
		}
		TArray<FVector> Verts;
		TArray<FVector> Normals;
		TArray<FLinearColor> Colours;
		TArray<FVector2D> Uv;
		TArray<FProcMeshTangent> Tangents;
		Verts.Reserve(Nc * Nr);
		Normals.Reserve(Nc * Nr);
		Colours.Reserve(Nc * Nr);
		Uv.Reserve(Nc * Nr);
		simcore::Vec3 Ae, An, Au;
		Link.AxesAt(G.EastOf((C0 + C1) / 2), G.NorthOf((R0 + R1) / 2), Ae, An, Au);
		const bool bLaneTile = M.IsLaneTile(Level);
		const simcore::MapGrid& Core = M.CoreGrid();
		// The map proper's slope at its node (c, r), per metre east and north.
		const auto CoreSlope = [&](int32 Cc, int32 Cr, double& Se, double& Sn)
		{
			Se = (Core.At(FMath::Min(Cc + 1, Core.cols - 1), Cr) - Core.At(FMath::Max(Cc - 1, 0), Cr)) / (2.0 * Core.spacing_m);
			Sn = (Core.At(Cc, FMath::Min(Cr + 1, Core.rows - 1)) - Core.At(Cc, FMath::Max(Cr - 1, 0))) / (2.0 * Core.spacing_m);
		};
		const auto NormalAt = [&](int32 Gc, int32 Gr)
		{
			double Se = 0.0, Sn = 0.0;
			if (bLaneTile)
			{
				// A sunken lane's tile (A.3.34): the map proper's slope as its triangle carries it between its nodes' (as
				// the GPU interpolates the map proper's normals, so the tile's edge shades as its neighbours do), less the
				// lane's cut.
				const double E = G.EastOf(Gc), N = G.NorthOf(Gr);
				int Cc = 0, Cr = 0;
				Core.CellOf(E, N, Cc, Cr);
				const double Tx = FMath::Clamp((E - Core.EastOf(Cc)) / Core.spacing_m, 0.0, 1.0), Ty = FMath::Clamp((N - Core.NorthOf(Cr)) / Core.spacing_m, 0.0, 1.0);
				struct FCorner
				{
					int32 C, R;
					double W;
				};
				const bool bLower = Tx + Ty <= 1.0;
				const FCorner Corners[3] = {bLower ? FCorner{Cc, Cr, 1.0 - Tx - Ty} : FCorner{Cc + 1, Cr + 1, Tx + Ty - 1.0},
					FCorner{Cc + 1, Cr, bLower ? Tx : 1.0 - Ty}, FCorner{Cc, Cr + 1, bLower ? Ty : 1.0 - Tx}};
				for (const FCorner& K : Corners)
				{
					double Ke = 0.0, Kn = 0.0;
					CoreSlope(K.C, K.R, Ke, Kn);
					Se += K.W * Ke;
					Sn += K.W * Kn;
				}
				// The cut: the map proper's triangles less the tile's (a lane's cut, a pond's bed and banks), across a node.
				const double Step = 0.5 * G.spacing_m;
				const auto Cut = [&](double Pe, double Pn) { return Core.SampleTri(Pe, Pn) - M.GroundHeight(Pe, Pn); };
				Se -= (Cut(E + Step, N) - Cut(E - Step, N)) / (2.0 * Step);
				Sn -= (Cut(E, N + Step) - Cut(E, N - Step)) / (2.0 * Step);
			}
			else
			{
				Se = (G.At(FMath::Min(Gc + 1, G.cols - 1), Gr) - G.At(FMath::Max(Gc - 1, 0), Gr)) / (2.0 * G.spacing_m);
				Sn = (G.At(Gc, FMath::Min(Gr + 1, G.rows - 1)) - G.At(Gc, FMath::Max(Gr - 1, 0))) / (2.0 * G.spacing_m);
			}
			const simcore::Vec3 Local(-Se, -Sn, 1.0);
			return DirToUnreal((Ae * Local.x + An * Local.y + Au * Local.z).Normalized());
		};
		for (int32 r = 0; r < Nr; ++r)
		{
			for (int32 c = 0; c < Nc; ++c)
			{
				const int32 Gc = C0 + c, Gr = R0 + r;
				const double E = G.EastOf(Gc), N = G.NorthOf(Gr), H = G.At(Gc, Gr);
				Verts.Add(GroundVertex(Link, G, Gc, Gr));
				Normals.Add(NormalAt(Gc, Gr));
				FLinearColor Col = Colour(Level, E, N, H);
				Col.A = VertexAlpha(Level, E, N, bLaneTile);
				Colours.Add(Col);
				Uv.Add(FVector2D(E / 1000.0, N / 1000.0));
			}
		}
		// A skirt down from the edge between two nodes of the grid: both faces, so it hides the crack from either side.
		const auto Skirt = [&](int32 Ca, int32 Ra, int32 Cb, int32 Rb)
		{
			const int32 Base = Verts.Num();
			for (const FIntPoint& Node : {FIntPoint(Ca, Ra), FIntPoint(Cb, Rb)})
			{
				const double E = G.EastOf(Node.X), N = G.NorthOf(Node.Y), H = G.At(Node.X, Node.Y);
				Verts.Add(GroundVertex(Link, G, Node.X, Node.Y));
				Verts.Add(ToUnreal(Link.GroundPoint(E, N, H - SkirtM)));
				const FVector Nrm = NormalAt(Node.X, Node.Y);
				Normals.Add(Nrm);
				Normals.Add(Nrm);
				FLinearColor Col = Colour(Level, E, N, H);
				Col.A = VertexAlpha(Level, E, N, false);
				Colours.Add(Col);
				Colours.Add(Col);
				Uv.Add(FVector2D(E / 1000.0, N / 1000.0));
				Uv.Add(FVector2D(E / 1000.0, N / 1000.0));
			}
			const int32 Ta = Base, Ba = Base + 1, Tb = Base + 2, Bb = Base + 3;
			Tris.Append({Ta, Tb, Ba, Tb, Bb, Ba, Ta, Ba, Tb, Tb, Ba, Bb});
		};
		const auto DrawnAt = [&](int32 c, int32 r)
		{
			if (c < 0 || r < 0 || c >= G.cols - 1 || r >= G.rows - 1)
			{
				return false;
			}
			if (c >= C0 && c < C1 && r >= R0 && r < R1)
			{
				return Drawn[(r - R0) * (C1 - C0) + (c - C0)] != 0;
			}
			return M.DrawsCell(Level, c, r);
		};
		for (int32 r = 0; r + 1 < Nr; ++r)
		{
			for (int32 c = 0; c + 1 < Nc; ++c)
			{
				const int32 Gc = C0 + c, Gr = R0 + r;
				if (Drawn[r * (C1 - C0) + c] == 0)
				{
					continue;
				}
				const int32 A = r * Nc + c, B = A + 1, Cc = A + Nc, Dd = Cc + 1;
				// The face's normal is (C - A) x (B - A) for (A, B, C): A, B (east), C (north) faces up. The split along
				// B-C is simcore's (MapGrid::SampleTri): the contract.
				Tris.Append({A, B, Cc, B, Dd, Cc});
				if (bLaneTile)
				{
					continue;  // a lane's tile meets the map proper's triangles node for node along their edge: no skirt
				}
				if (!DrawnAt(Gc, Gr - 1))
				{
					Skirt(Gc, Gr, Gc + 1, Gr);
				}
				if (!DrawnAt(Gc, Gr + 1))
				{
					Skirt(Gc, Gr + 1, Gc + 1, Gr + 1);
				}
				if (!DrawnAt(Gc - 1, Gr))
				{
					Skirt(Gc, Gr, Gc, Gr + 1);
				}
				if (!DrawnAt(Gc + 1, Gr))
				{
					Skirt(Gc + 1, Gr, Gc + 1, Gr + 1);
				}
			}
		}
		// Collision: the map proper's (bCollision), the far ground's near the scenario for queries only.
		const double E0 = G.EastOf(C0), E1 = G.EastOf(C1), N0 = G.NorthOf(R0), N1 = G.NorthOf(R1);
		if (bLaneTile)
		{
			// The sunken lanes' tiles go into one mesh per kilometre square (hundreds of 50 m tiles: one component each would
			// be a draw call each).
			FLaneBlock& Block = LaneBlocks.FindOrAdd(FIntPoint(FMath::FloorToInt32(E0 / 1000.0), FMath::FloorToInt32(N0 / 1000.0)));
			Block.Level = Level;
			const int32 Base = Block.Verts.Num();
			Block.Verts.Append(Verts);
			Block.Normals.Append(Normals);
			Block.Colours.Append(Colours);
			Block.Uv.Append(Uv);
			for (const int32 T : Tris)
			{
				Block.Tris.Add(Base + T);
			}
			return;
		}
		const double Away = FMath::Sqrt(FMath::Square(FMath::Max3(E0 - Here.east_m, 0.0, Here.east_m - E1)) +
										FMath::Square(FMath::Max3(N0 - Here.north_m, 0.0, Here.north_m - N1)));
		const bool bCollide = IsCoreLike(Level) ? bCollision : (IsFarLike(Level) && bCollision && Away < QueryReachM);
		// A component per square: each cooks its own collision once (sections of one component would re-cook all of it).
		UProceduralMeshComponent* Tile = NewObject<UProceduralMeshComponent>(this);
		Tile->SetupAttachment(Root);
		Tile->bUseAsyncCooking = true;
		Tile->SetCastShadow(IsCoreLike(Level));
		Tile->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, Uv, Colours, Tangents, bCollide);
		Tile->SetMaterial(0, Textured[static_cast<int32>(Level)] != nullptr ? Textured[static_cast<int32>(Level)] : GroundMaterialFor(CoverGridFor(Level)));
		Tile->SetCollisionEnabled(!bCollide ? ECollisionEnabled::NoCollision
											: (IsCoreLike(Level) ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::QueryOnly));
		Tile->RegisterComponent();
		GroundTiles.Add(Tile);
	};
	for (std::size_t Level = 0; Level < Levels.size(); ++Level)
	{
		const simcore::MapGrid& G = *Levels[Level];
		const int32 Square = 50;
		for (int32 R0 = 0; R0 < G.rows - 1; R0 += Square)
		{
			for (int32 C0 = 0; C0 < G.cols - 1; C0 += Square)
			{
				AddSection(Level, C0, FMath::Min(C0 + Square, G.cols - 1), R0, FMath::Min(R0 + Square, G.rows - 1));
			}
		}
	}
	int32 LaneTris = 0;
	for (TPair<FIntPoint, FLaneBlock>& Pair : LaneBlocks)
	{
		FLaneBlock& Block = Pair.Value;
		UProceduralMeshComponent* Tile = NewObject<UProceduralMeshComponent>(this);
		Tile->SetupAttachment(Root);
		Tile->bUseAsyncCooking = true;
		Tile->SetCastShadow(true);
		Tile->CreateMeshSection_LinearColor(0, Block.Verts, Block.Tris, Block.Normals, Block.Uv, Block.Colours, TArray<FProcMeshTangent>(), bCollision);
		Tile->SetMaterial(0, Textured[static_cast<int32>(Block.Level)] != nullptr ? Textured[static_cast<int32>(Block.Level)] : GroundMaterialFor(CoverGridFor(Block.Level)));
		Tile->SetCollisionEnabled(bCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		Tile->RegisterComponent();
		GroundTiles.Add(Tile);
		LaneTris += Block.Tris.Num() / 3;
	}
	// Broken ledges along exposed facets. The landform supplies the major
	// cliff and slope. These short ribs break up the silhouette at close range.
	if (M.Def().far_ground && M.Def().far_ground->interior)
	{
		const simcore::MapGrid& G = M.FarGrid();
		const auto& Region = *M.Def().far_ground;
		simcore::mapgeo::SegmentIndex Corridors(500.0);
		for (const auto* Lines : {&Region.rivers, &Region.roads, &Region.railways})
			for (const auto& L : *Lines) Corridors.Add(L.points, L.width_m * 0.5);

		TMap<FIntPoint, FLaneBlock> Ledges;
		int32 Count = 0;
		for (int Row = 1; Row + 1 < G.rows; ++Row)
		{
			for (int Col = 1; Col + 1 < G.cols; ++Col)
			{
				const double Z = G.At(Col, Row);
				if (Z < 325.0) continue;
				const double Dx = (G.At(Col + 1, Row) - Z) / G.spacing_m;
				const double Dy = (G.At(Col, Row + 1) - Z) / G.spacing_m;
				const double Grade = FMath::Sqrt(Dx * Dx + Dy * Dy);
				if (Grade < 0.59) continue;
				const double E = G.EastOf(Col) + G.spacing_m * 0.27, N = G.NorthOf(Row) + G.spacing_m * 0.27;
				if (!LocalView.Contains(E, N)) continue;
				if (M.Def().InDetail(E, N) || Corridors.Near(E, N, 108.0) || M.NearLine(E, N, 108.0)) continue;
				const double U = Dx / Grade, V = Dy / Grade;
				auto& Block = Ledges.FindOrAdd(FIntPoint(Col / 48, Row / 48));
				simcore::noise::Stream Rng(simcore::noise::Mix64(M.Def().seed ^ (static_cast<uint64>(Row) << 32) ^ Col));
				const double Shift = Rng.Range(-52.0, 52.0), Dip = Rng.Range(-0.45, 0.45);
				const double Size = Rng.Range(0.48, 1.42);
				const int Run = Rng.Chance(0.58) ? 2 : 4;
				for (int J = -Run; J <= Run; ++J)
				{
					if (Rng.Chance(0.26)) continue;
					const double Along = J * 17.0 + Rng.Range(-7.0, 7.0), Across = Shift + Dip * Along + Rng.Range(-10.0, 10.0);
					const double X = E + V * Along + U * Across, Y = N - U * Along + V * Across;
					if (Corridors.Near(X, Y, 35.0) || M.NearLine(X, Y, 35.0)) continue;
					const double H = M.GroundHeight(X, Y), Rise = Size * Rng.Range(3.0, 17.0), Radius = Size * Rng.Range(7.0, 19.0);
					const double Tint = Rng.Range(0.16, 0.28);
					const double Lean = Rng.Range(0.12, 0.46) * Radius;
					const FVector Cap = ToUnreal(Link.GroundPoint(X + U * Lean, Y + V * Lean, H + Rise + Grade * Lean));
					FVector Rim[2][6];
					for (int K = 0; K < 6; ++K)
					{
						const double Angle = (K + Rng.Range(-0.12, 0.12)) * UE_DOUBLE_PI / 6.0;
						const double S = Radius * FMath::Cos(Angle) * Rng.Range(0.75, 1.20), T = Radius * 0.82 * FMath::Sin(Angle);
						const double A = V * S + U * T, B = -U * S + V * T;
						const double Taper = Rng.Range(0.33, 0.86);
						Rim[0][K] = ToUnreal(Link.GroundPoint(X + A, Y + B, M.GroundHeight(X + A, Y + B) - 3.0));
						Rim[1][K] = ToUnreal(Link.GroundPoint(X + A * Taper + U * Lean, Y + B * Taper + V * Lean,
							H + Rise * Rng.Range(0.38, 0.96) + Grade * (Lean + T * Taper * 0.62)));
					}
					const auto Face = [&](const FVector& A, const FVector& B, const FVector& C, double Shade)
					{
						const int32 I = Block.Verts.Num();
						const FVector Normal = FVector::CrossProduct(C - A, B - A).GetSafeNormal();
						const float Tone = static_cast<float>(Tint * Shade);
						Block.Tris.Append({I, I + 1, I + 2});
						Block.Verts.Append({A, B, C});
						for (int K = 0; K < 3; ++K)
						{
							Block.Normals.Add(Normal);
							Block.Colours.Add(FLinearColor(Tone, Tone * 0.93f, Tone * 0.81f));
						}
					};
					for (int K = 0; K < 6; ++K)
					{
						const int Next = (K + 1) % 6;
						Face(Rim[1][K], Rim[1][Next], Cap, 1.13);
						Face(Rim[0][K], Rim[0][Next], Rim[1][Next], 0.91);
						Face(Rim[0][K], Rim[1][Next], Rim[1][K], 0.94);
					}
					++Count;
				}
			}
		}
		for (auto& Pair : Ledges)
		{
			auto& B = Pair.Value;
			auto* Tile = NewObject<UProceduralMeshComponent>(this);
			Tile->SetupAttachment(Root);
			Tile->bUseAsyncCooking = true;
			Tile->SetCullDistance(1600000.0f);
			Tile->SetCastShadow(false);
			Tile->CreateMeshSection_LinearColor(0, B.Verts, B.Tris, B.Normals, B.Uv, B.Colours, TArray<FProcMeshTangent>(), bCollision);
			Tile->SetMaterial(0, FSimMapAssets::Material());
			Tile->SetCollisionEnabled(bCollision ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
			Tile->RegisterComponent();
			GroundTiles.Add(Tile);
		}
		UE_LOG(LogSAM3D, Log, TEXT("Map: %d rock outcrops in %d tiles"), Count, Ledges.Num());
	}
	UE_LOG(LogSAM3D, Log, TEXT("Map %s: %d sunken lanes on %d blocks of finer ground (%d triangles)"), *MapFile, static_cast<int32>(M.LaneCount()), LaneBlocks.Num(),
		LaneTris);
}

UMaterialInterface* ASimMapActor::WeatherRoadMaterial()
{
	if (!RoadWeather)
	{
		if (UMaterialInterface* Base = SimPannonia::RoadMaterial())
			RoadWeather = UMaterialInstanceDynamic::Create(Base, this);
	}
	return RoadWeather.Get();
}

void ASimMapActor::BuildStrips(const simcore::MapFrameLink& Link)
{
	const FSimSceneryWindow LocalView(GetWorld(), Link);
	Strips = NewObject<UProceduralMeshComponent>(this, TEXT("MapStrips"));
	Strips->SetupAttachment(Root);
	Strips->SetCastShadow(false);
	Strips->RegisterComponent();
	// The five surfaces (simcore::MapSurface), then a road's and a railway's shoulders (gravel 1.5 m each side, under the
	// surface) and a river's banks (6 m each side, from under the water's edge out to the ground: roadmap R6). Each ribbon
	// has UVs along it (a unit every 10 m) and across it (0 to 1), for a material that wants them.
	constexpr int32 Surfaces = 5;
	constexpr int32 Shoulder = Surfaces, Bank = Surfaces + 1, Layered = Surfaces + 2, Kinds = Surfaces + 3;
	const auto* Plan = SimPannonia::Resolve(Map);
	auto* Paved = Plan ? WeatherRoadMaterial() : nullptr;
	TArray<FVector2D> SurfaceSlices;
	int32 Resurfaced = 0;
	constexpr double ShoulderM = 1.5, BankM = 6.0, BankIntoWaterM = 1.0;  // game values
	TArray<FVector> Verts[Kinds];
	TArray<int32> Tris[Kinds];
	TArray<FVector> Normals[Kinds];
	TArray<FVector2D> Uvs[Kinds];
	// A ribbon along the strip's points from Inner to Outer metres right of its line (negative: left), at the heights
	// HeightAt gives for each edge.
	const auto Ribbon = [&](const simcore::MapStrip& S, int32 K, double Inner, double Outer, const TFunctionRef<double(const simcore::Vec3&, double, double, bool)>& HeightAt,
		int32 Layer = -1, int32 Detail = -1, const simcore::scenery::RoadBand* Band = nullptr)
	{
		const int32 N = static_cast<int32>(S.points.size());
		TArray<const simcore::MapCrossing*> Spans;
		for (const auto& C : Map->Layout().crossings) if (C.line_id==S.id) Spans.Add(&C);
		TArray<uint8> Gaps;
		if (Layer >= 0) K = Layered;
		simcore::Vec3 Ae, An, Au;
		Link.AxesAt(S.points[N / 2].x, S.points[N / 2].y, Ae, An, Au);
		const FVector Up = DirToUnreal(Au);
		const int32 Base = Verts[K].Num();
		double Along = 0.0;
		for (int32 i = 0; i < N; ++i)
		{
			const simcore::Vec3& P = S.points[i];
			const simcore::Vec3& A = S.points[FMath::Max(i - 1, 0)];
			const simcore::Vec3& B = S.points[FMath::Min(i + 1, N - 1)];
			if (i > 0)
			{
				Along += FMath::Sqrt(FMath::Square(P.x - S.points[i - 1].x) + FMath::Square(P.y - S.points[i - 1].y));
			}
			if (Band && Along < Band->start - .001) continue;
			if (Band && Along > Band->end + .001) break;
			if (Spans.Num() && Verts[K].Num()>Base)
			{
				bool bCovered=false;
				for (const auto* C:Spans)
					bCovered |= simcore::scenery::BridgeReplaces(*C,(P.x+A.x)*.5,(P.y+A.y)*.5);
				Gaps.Add(bCovered);
			}
			const double Dx = B.x - A.x, Dy = B.y - A.y, L = FMath::Max(FMath::Sqrt(Dx * Dx + Dy * Dy), 1e-6);
			const double Re = Dy / L, Rn = -Dx / L;  // to the right of the line
			const double Lo = FMath::Min(Inner, Outer), Hi = FMath::Max(Inner, Outer);
			const double El = P.x + Re * Lo, Nl = P.y + Rn * Lo, Er = P.x + Re * Hi, Nr = P.y + Rn * Hi;
			Verts[K].Add(ToUnreal(Link.GroundPoint(El, Nl, HeightAt(P, El, Nl, Lo == Inner))));
			Verts[K].Add(ToUnreal(Link.GroundPoint(Er, Nr, HeightAt(P, Er, Nr, Hi == Inner))));
			Normals[K].Add(Up);
			Normals[K].Add(Up);
			Uvs[K].Add(FVector2D(Along / 10.0, 0.0));
			Uvs[K].Add(FVector2D(Along / 10.0, 1.0));
			if (Layer >= 0)
			{
				SurfaceSlices.Emplace(Layer, Detail);
				SurfaceSlices.Emplace(Layer, Detail);
			}
		}
		const int32 Pairs = (Verts[K].Num() - Base) / 2;
		StripTriangles(Base,Pairs,Verts[K],Normals[K],Uvs[K],Tris[K],Layer >= 0 ? &SurfaceSlices : nullptr,&Gaps);
	};
	const simcore::MapData& M = *Map;
	// A road or track on a slope (terrain roadmap A.3.18, the look target's K8): each edge on the ground under it, at the
	// strip's own lift over the ground at its line, so the uphill edge is not buried and the downhill one does not float;
	// points every 12.5 m (a quarter of the core's cell), so the ribbon follows the ground's cells between the map's points.
	// On a bridge or its ramp (the strip a metre or more over the ground) the deck stays level across.
	constexpr double DrapeStepM = 12.5, OnDeckM = 1.0;
	const auto Densify = [&M](const simcore::MapStrip& S)
	{
		simcore::MapStrip D = S;
		D.points.clear();
		D.points.push_back(S.points.front());
		for (size_t i = 1; i < S.points.size(); ++i)
		{
			const simcore::Vec3& A = S.points[i - 1];
			const simcore::Vec3& B = S.points[i];
			const double Len = FMath::Sqrt(FMath::Square(B.x - A.x) + FMath::Square(B.y - A.y));
			const int32 Steps = FMath::Max(1, FMath::CeilToInt32(Len / DrapeStepM));
			const double LiftA = A.z - M.GroundHeight(A.x, A.y), LiftB = B.z - M.GroundHeight(B.x, B.y);
			for (int32 k = 1; k < Steps; ++k)
			{
				const double F = static_cast<double>(k) / Steps;
				const double E = A.x + (B.x - A.x) * F, N = A.y + (B.y - A.y) * F;
				const double Lift = LiftA + (LiftB - LiftA) * F;
				D.points.push_back({E, N, Lift >= OnDeckM ? A.z + (B.z - A.z) * F : M.GroundHeight(E, N) + Lift});
			}
			D.points.push_back(B);
		}
		return D;
	};
	// ENU shoreline frames are local to one berth. Keep small fittings
	// separate from the skyline and from the driving surface.
	if (Plan)
	{
		int32 BerthCount=0;
		for (const auto& Q:Plan->quays)
		{
			const auto Toe=Q.Point(0,84);
			if (!LocalView.Contains(Q.e,Q.n,9000.)) continue;
			const auto Geo=simcore::scenery::RiverTerminal(Q,M.GroundHeight(Toe.east_m,Toe.north_m)+.13);
			const FVector Anchor=ToUnreal(Link.GroundPoint(Q.e,Q.n,Q.deck));
			simcore::Vec3 East,North,Vertical;
			Link.AxesAt(Q.e,Q.n,East,North,Vertical);
			const double Cos=FMath::Cos(Q.angle),Sin=FMath::Sin(Q.angle);
			const auto DrawPort=[&](const simcore::scenery::TriMesh& Shape,bool bFittings)
			{
				auto* Dock=NewObject<UProceduralMeshComponent>(this);
				Dock->SetupAttachment(Root);
				Dock->SetCastShadow(true);
				Dock->bUseAsyncCooking=false;
				Dock->bUseComplexAsSimpleCollision=true;
				Dock->SetCollisionProfileName(TEXT("BlockAll"));
				const bool bPhysical=bCollision && !bFittings;
				Dock->SetCollisionEnabled(bPhysical ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
				Dock->SetCullDistance(bFittings ? 190000.f : 2200000.f);
				Dock->RegisterComponent();
				Dock->SetWorldLocation(Anchor);
				AssetParts.Add(Dock);
				const auto SectionOf=[&](const simcore::scenery::TriMesh& Mesh,int32 Index)
				{
					TArray<FVector> Positions,Directions;
					TArray<int32> Elements;
					TArray<FLinearColor> Tints;
					for (std::size_t i=0;i<Mesh.positions.size();++i)
					{
						const auto& P=Mesh.positions[i];
						const auto Point=Q.Point(P.x,P.y);
						Positions.Add(ToUnreal(Link.GroundPoint(Point.east_m,Point.north_m,Q.deck+P.z))-Anchor);
						const auto& Direction=Mesh.normals[i];
						Directions.Add(DirToUnreal(East*(Direction.x*Cos-Direction.y*Sin)+
							North*(Direction.x*Sin+Direction.y*Cos)+Vertical*Direction.z));
						Tints.Add(Linear(Mesh.colours[i]));
					}
					for (auto J:Mesh.indices) Elements.Add(static_cast<int32>(J));
					Dock->CreateMeshSection_LinearColor(Index,Positions,Elements,Directions,TArray<FVector2D>(),
						Tints,TArray<FProcMeshTangent>(),Index==1);
				};
				SectionOf(Shape,0);
				Dock->SetMaterial(0,FSimMapAssets::Material());
				if (bPhysical)
				{
					SectionOf(Geo.collision,1);
					Dock->SetMeshSectionVisible(1,false);
				}
			};
			DrawPort(Geo.structure,false);
			DrawPort(Geo.fittings,true);
			++BerthCount;
		}
		UE_LOG(LogSAM3D,Log,TEXT("Pannonia: %d river terminals with freight aprons"),BerthCount);
	}
	const auto Drives=simcore::scenery::ServiceDrives(M,Plan);
	UE_LOG(LogSAM3D,Log,TEXT("Service drives: %d clear connections"),static_cast<int32>(Drives.size()));
	FReachSections Reaches(M,Plan);
	if (Reaches.Ready()) for (const auto& S:M.Layout().strips) Reaches.Mouths.Add(S);
	const auto DrawStrip=[&](const simcore::MapStrip& Raw)
	{
		const int32 K = static_cast<int32>(Raw.surface);
		if (Raw.points.size() < 2) return;
		if (FSimSceneryWindow::Enabled())
		{
			bool bVisible = false;
			for (std::size_t I = 1; I < Raw.points.size(); ++I)
			{
				const auto& A = Raw.points[I-1];
				const auto& B = Raw.points[I];
				if (LocalView.Intersects(A.x,A.y,B.x,B.y,10000.)) { bVisible=true; break; }
			}
			if (!bVisible) return;
		}
		const bool bWater = Raw.surface == simcore::MapSurface::Water;
		const simcore::MapStrip S = bWater ? simcore::scenery::StreamSurface(Raw) : Densify(Raw);
		if (bWater && Reaches.Ready())
		{
			Reaches.Append(S,false,[&M](double E,double N){return M.GroundHeight(E,N);},
				[&](double E,double N,double H){return ToUnreal(Link.GroundPoint(E,N,H));},
				[](double E,double N){return simcore::MapPoint{E,N};});
			return;
		}
		const double Half = 0.5 * S.width_m;
		const auto OnStrip = [&M, bWater](const simcore::Vec3& P, double E, double N, bool)
		{
			if (bWater)
			{
				return P.z;  // water lies level across
			}
			const double Lift = P.z - M.GroundHeight(P.x, P.y);
			return Lift >= OnDeckM ? P.z : M.GroundHeight(E, N) + Lift;
		};
		const auto* Skin = Paved ? Plan->Road(Raw) : nullptr;
		const int32 DriveLayer=Paved && S.id.rfind("drive_",0)==0 ? 13 : -1;
		Ribbon(S, K, -Half, Half, OnStrip, Skin ? Skin->layer : DriveLayer, Skin ? Skin->detail : -1);
		if (Skin)
		{
			++Resurfaced;
			const auto Edge = [&OnStrip](const simcore::Vec3& P, double E, double N, bool) { return OnStrip(P,E,N,false) + 0.025; };
			for (const auto& Band : Skin->bands)
			{
				Ribbon(S,K,Half,Half+Band.width,Edge,Band.layer,-1,&Band);
				Ribbon(S,K,-Half-Band.width,-Half,Edge,Band.layer,-1,&Band);
			}
		}
		// A village pond's water (A.3.34) is a rectangle its ground's bowl clips to its shape: its banks are the ground's own
		// (the wet margin, A.3.35), not a river's ribbons along the rectangle's sides.
		if (S.surface == simcore::MapSurface::Water && S.id.rfind("pond_", 0) != 0)
		{
			// The bank: its inner edge under the water's edge, its outer edge on the ground.
			const auto BankAt = [&M](const simcore::Vec3& P, double E, double N, bool bInner)
			{
				return bInner ? P.z - 0.2 : M.GroundHeight(E, N) + 0.05;
			};
			Ribbon(S, Bank, Half - BankIntoWaterM, Half + BankM, BankAt);
			Ribbon(S, Bank, -Half + BankIntoWaterM, -Half - BankM, BankAt);
		}
		else if (S.surface != simcore::MapSurface::Track && S.surface != simcore::MapSurface::Water)
		{
			const auto ShoulderAt = [&OnStrip](const simcore::Vec3& P, double E, double N, bool bInner) { return OnStrip(P, E, N, bInner) - 0.06; };  // under the surface
			Ribbon(S, Shoulder, -Half - ShoulderM, Half + ShoulderM, ShoulderAt);
		}
	};
	for (const auto& Raw:M.Layout().strips) DrawStrip(Raw);
	for (const auto& Raw:Drives) DrawStrip(Raw);
	if (Paved)
	{
		int32 DrawnPatches = 0;
		for (const auto& Patch : Plan->patches)
		{
			if (!LocalView.Contains(Patch.e,Patch.n,6500. + FMath::Max(Patch.width,Patch.length))) continue;
			++DrawnPatches;
			const double X = FMath::Cos(Patch.angle), Y = FMath::Sin(Patch.angle);
			const bool bStamp = Patch.role == "stamp";
			const bool bTile=Patch.role=="ground" || Patch.role=="border";
			const double Lift = bTile ? (Patch.role=="border" ? .102 : .067) :
				(Patch.role=="port_drive" ? .13 : (bStamp ? .21 : FMath::Max(.135, Patch.h - M.GroundHeight(Patch.e,Patch.n) + .05)));
			const int32 Across = FMath::Max(1, FMath::CeilToInt(Patch.width / 3.0));
			const int32 Along = FMath::Max(1, FMath::CeilToInt(Patch.length / 3.0));
			const int32 Base = Verts[Layered].Num();
			simcore::Vec3 A,B,Up;
			Link.AxesAt(Patch.e, Patch.n, A,B,Up);
			for (int32 I = 0; I <= Along; ++I)
			{
				for (int32 J = 0; J <= Across; ++J)
				{
					const double U = double(I)/Along, V = double(J)/Across;
					// Extend the gravel beneath the ramp so angled junctions meet at both edges.
					const double DX = (U-.5)*Patch.length - (Patch.role=="port_drive" ? 3.*(1.-U) : 0.);
					const double DY = (V-.5)*Patch.width;
					const double E = Patch.e + X*DX + Y*DY, N = Patch.n + Y*DX - X*DY;
					Verts[Layered].Add(ToUnreal(Link.GroundPoint(E,N,M.GroundHeight(E,N)+Lift)));
					Normals[Layered].Add(DirToUnreal(Up));
					Uvs[Layered].Emplace(U*Patch.repeat,bTile ? V*Patch.width*.5 : V);
					SurfaceSlices.Emplace(Patch.layer,-1);
					if (I < Along && J < Across)
					{
						const int32 L = Base + I*(Across+1) + J, R = L+Across+1;
						Tris[Layered].Append({L,L+1,R,L+1,R+1,R});
					}
				}
			}
		}
		UE_LOG(LogSAM3D,Log,TEXT("Pannonia: surfaced %d live strips, %d patches"),Resurfaced,DrawnPatches);
	}
	const TArray<FLinearColor> NoColours;
	const TArray<FProcMeshTangent> NoTangents;
	int32 Section = 0;
	Reaches.Submit(Strips,Section);
	for (int32 K = 0; K < Kinds; ++K)
	{
		if (Tris[K].Num() == 0)
		{
			continue;
		}
		if (K == Layered)
		{
			const TArray<FVector2D> Empty;
			Strips->CreateMeshSection_LinearColor(Section,Verts[K],Tris[K],Normals[K],Uvs[K],SurfaceSlices,Empty,Empty,NoColours,NoTangents,false);
			Strips->SetMaterial(Section++,Paved);
			continue;
		}
		const FLinearColor Colour = K == Shoulder ? FLinearColor(0.30f, 0.28f, 0.23f)
								  : K == Bank	  ? FLinearColor(0.17f, 0.19f, 0.10f)
												  : SurfaceColour(static_cast<simcore::MapSurface>(K));
		Strips->CreateMeshSection_LinearColor(Section, Verts[K], Tris[K], Normals[K], Uvs[K], NoColours, NoTangents, false);
		// The ribbon texture's channel (roadmap S9): R asphalt for the roads, G dirt for the tracks, shoulders and banks,
		// B ballast and sleepers for the railway, A ripples for the water.
		const bool bWater = K == static_cast<int32>(simcore::MapSurface::Water);
		const FLinearColor Channel = bWater ? FLinearColor(0, 0, 0, 1)
								   : (K == Shoulder || K == Bank || K == static_cast<int32>(simcore::MapSurface::Track)) ? FLinearColor(0, 1, 0, 0)
								   : K == static_cast<int32>(simcore::MapSurface::Rail) ? FLinearColor(0, 0, 1, 0)
																					   : FLinearColor(1, 0, 0, 0);
		Strips->SetMaterial(Section, RibbonMaterial(Colour, Channel, bWater ? 0.1f : 0.85f));
		++Section;
	}
}

void ASimMapActor::BuildBoxes(const simcore::MapFrameLink& Link)
{
	const FSimSceneryWindow LocalView(GetWorld(), Link);
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	constexpr int32 Kinds = static_cast<int32>(simcore::MapPart::Count);
	TArray<FTransform> Instances[Kinds];
	// Houses, barns, flats and halls as their meshes (roadmap R6, FSimMapAssets): by part key and variant.
	struct FDressed
	{
		FString Part;
		int32 Variant = 0;
		simcore::MapPart Kind = simcore::MapPart::House;
		TArray<FTransform> Xf;
	};
	TMap<FString, FDressed> Dressed;
	TArray<FString> DressedOrder;  // the order met, so the components are made the same way each time
	std::set<simcore::scenery::LocationKey> Replaced;
	const bool bReviewGround = FleetStudioLocalGround();
	if (!bReviewGround)
	{
		if (const auto* Plan = SimPannonia::Resolve(Map))
			Replaced = SimPannonia::BuildModels(*this, Link, *Plan, bCollision, Parts, BoxCount, CivilPower.get());
	}
	const int32 HouseVariants = DressRules ? DressRules->house_variants : simcore::scenery::kHouseVariants;
	for (const simcore::MapBox& B : Map->Layout().boxes)
	{
		if (bReviewGround && B.part != simcore::MapPart::Pad) continue;
		if (!LocalView.Contains(B.east_m, B.north_m, 8000.)) continue;
		if (B.part == simcore::MapPart::Bridge) continue; // BuildBridges owns deck collision.
		if (B.part == simcore::MapPart::Canopy || B.part == simcore::MapPart::TreeRow)
		{
			continue;  // the woods, tree rows and groves are trees and masses (BuildTrees)
		}
		if (B.part == simcore::MapPart::Marsh)
		{
			continue;  // the marsh is the ground's own (its land cover's colour and its layer's texture), not a slab laid over it
		}
		simcore::Vec3 Ae, An, Au;
		Link.AxesAt(B.east_m, B.north_m, Ae, An, Au);
		const double S = FMath::Sin(B.heading_rad), C = FMath::Cos(B.heading_rad);
		const FVector Forward = DirToUnreal(Ae * S + An * C);
		const FVector Up = DirToUnreal(Au);
		const FRotator Rot = FRotationMatrix::MakeFromXZ(Forward, Up).Rotator();
		const FVector At = ToUnreal(Link.GroundPoint(B.east_m, B.north_m, B.base_m + 0.5 * B.height_m));
		const bool bRound = simcore::MapPartIsRound(B.part);
		const FVector Scale(B.length_m, bRound ? B.length_m : B.width_m, B.height_m);  // the engine's cube and cylinder are 1 m
		int Variant = 0;
		if (!Replaced.empty() && Replaced.count(simcore::scenery::Location(simcore::MapPartName(B.part),B.east_m,B.north_m))) continue;
		const std::string Part = simcore::scenery::BuildingPart(B, Variant, HouseVariants);
		if (!Part.empty())
		{
			// The part's mesh fills the same unit cube as the engine's (scenery/map_meshes.hpp), so the same transform.
			const FString Key = FString::Printf(TEXT("%s#%d"), UTF8_TO_TCHAR(Part.c_str()), Variant);
			FDressed* Found = Dressed.Find(Key);
			if (Found == nullptr)
			{
				Found = &Dressed.Add(Key);
				Found->Part = UTF8_TO_TCHAR(Part.c_str());
				Found->Variant = Variant;
				Found->Kind = B.part;
				DressedOrder.Add(Key);
			}
			Found->Xf.Add(FTransform(Rot, At, Scale));
			continue;
		}
		Instances[static_cast<int32>(B.part)].Add(FTransform(Rot, At, Scale));
	}
	for (const FString& Key : DressedOrder)
	{
		FDressed& Dr = Dressed[Key];
		FTransform Fix;
		UStaticMesh* Mesh = FSimMapAssets::MeshFor(Dr.Part, Dr.Variant, Fix);
		if (Mesh == nullptr)
		{
			Instances[static_cast<int32>(Dr.Kind)].Append(Dr.Xf);  // no mesh: the box, as before
			continue;
		}
		TArray<FTransform> Xf;
		Xf.Reserve(Dr.Xf.Num());
		for (const FTransform& T : Dr.Xf)
		{
			Xf.Add(Fix * T);  // the asset's own fix into the part's frame first, then the box's
		}
		UHierarchicalInstancedStaticMeshComponent* H = NewObject<UHierarchicalInstancedStaticMeshComponent>(
			this, FName(*FString::Printf(TEXT("Map_%s_%d"), *Dr.Part, Dr.Variant)));
		H->SetupAttachment(Root);
		H->SetStaticMesh(Mesh);
		H->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		H->SetCastShadow(true);
		H->RegisterComponent();
		H->AddInstances(Xf, false, true);
		Parts.Add(H);
		BoxCount += Xf.Num();
	}
	for (int32 K = 0; K < Kinds; ++K)
	{
		if (Instances[K].Num() == 0)
		{
			continue;
		}
		const simcore::MapPart Part = static_cast<simcore::MapPart>(K);
		UHierarchicalInstancedStaticMeshComponent* H = NewObject<UHierarchicalInstancedStaticMeshComponent>(
			this, FName(*FString::Printf(TEXT("Map_%s"), UTF8_TO_TCHAR(simcore::MapPartName(Part)))));
		H->SetupAttachment(Root);
		H->SetStaticMesh(simcore::MapPartIsRound(Part) ? Cylinder : Cube);
		H->SetMaterial(0, ColourMaterial(PartColour(Part)));
		// The vehicle finds the ground by tracing: only what it can drive on takes the trace (not tree tops or roofs).
		const bool bSolid = bCollision && (Part == simcore::MapPart::Runway || Part == simcore::MapPart::Pad);
		H->SetCollisionEnabled(bSolid ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
		H->SetCastShadow(Part != simcore::MapPart::Marsh && Part != simcore::MapPart::Pad && Part != simcore::MapPart::Runway);
		H->RegisterComponent();
		H->AddInstances(Instances[K], false, true);
		Parts.Add(H);
		BoxCount += Instances[K].Num();
	}
}

void ASimMapActor::BuildTrees(const simcore::MapFrameLink& Link)
{
	const FSimSceneryWindow LocalView(GetWorld(), Link);
	// The woods (roadmap R6, simcore/scenery/map_dressing.hpp): trees where simcore plants them (the map proper's woods'
	// open sides, the detail areas' woods whole), one instanced component per kind; the rest of each wood a mass, one per
	// variant. No collision (nothing drives into a wood; the sight lines are simcore's), the trees cast shadows.
	if (!Dressing)
	{
		return;
	}
	const simcore::scenery::MapDressing& Dr = *Dressing;
	// Each tree's season (roadmap T5.1, simcore/scenery/tree_tint.hpp): its colour multiplier on the day, in the instances'
	// custom data for M_SimMapTree. Without the rules or the material the trees are drawn as before, in the plain colours.
	simcore::scenery::TreeSeasons Seasons;
	bool bSeasons = false;
	{
		std::string SeasonError;
		const FString SeasonsPath = FPaths::Combine(FindDataDirectory(), TEXT("scenery/tree_seasons.json"));
		bSeasons = simcore::scenery::LoadTreeSeasons(TCHAR_TO_UTF8(*SeasonsPath), Seasons, &SeasonError);
		if (!bSeasons)
		{
			UE_LOG(LogSAM3D, Warning, TEXT("Map: no tree seasons (%s): the trees keep their summer colours"), UTF8_TO_TCHAR(SeasonError.c_str()));
		}
	}
	static UMaterialInterface* TreeMaterial = nullptr;
	static bool bTreeMaterialTried = false;
	if (!bTreeMaterialTried)
	{
		bTreeMaterialTried = true;
		TreeMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/SAM3D/Map/M_SimMapTree.M_SimMapTree"), nullptr, LOAD_Quiet | LOAD_NoWarn);
		if (TreeMaterial != nullptr)
		{
			TreeMaterial->AddToRoot();
		}
		else
		{
			UE_LOG(LogSAM3D, Log, TEXT("Map: no M_SimMapTree (tools/ue_build_tree_material.py): the trees keep their summer colours"));
		}
	}
	UMaterialInterface* Crown = SimVegetation::CrownMaterial();
	const bool bTints = bSeasons && (TreeMaterial != nullptr || Crown != nullptr);
	int32 YoungCount = 0;
	int32 NativeCount = 0;
	const int32 Day = GroundDay(GetWorld());
	const auto Add = [&](const FString& Part, int32 Variant, const TArray<FTransform>& Xf, bool bShadow, float CullM, const TArray<FLinearColor>* Tints = nullptr,
						 float StartM = 0.0f, const FString& Tag = FString(), int32 Alternate = 0, UStaticMesh* Botanical = nullptr) -> UHierarchicalInstancedStaticMeshComponent*
	{
		if (Xf.Num() == 0)
		{
			return nullptr;
		}
		FTransform Fix = FTransform::Identity;
		UStaticMesh* Mesh = Botanical ? Botanical : FSimMapAssets::MeshFor(Part, Variant, Fix, Alternate);
		if (Mesh == nullptr)
		{
			return nullptr;
		}
		TArray<FTransform> Placed;
		Placed.Reserve(Xf.Num());
		for (const FTransform& T : Xf)
		{
			Placed.Add(Fix * T);
		}
		UHierarchicalInstancedStaticMeshComponent* H = NewObject<UHierarchicalInstancedStaticMeshComponent>(
			this, FName(*FString::Printf(TEXT("Map_%s_%d%s"), *Part, Variant, *Tag)));
		H->SetupAttachment(Root);
		H->SetStaticMesh(Mesh);
		H->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		H->SetCastShadow(bShadow);
		if (Botanical)
		{
			H->SetAffectDistanceFieldLighting(false);
			H->SetAffectDynamicIndirectLighting(false);
			H->SetVisibleInRayTracing(false);
		}
		if (CullM > 0.0f)
		{
			H->SetCullDistances(static_cast<int32>(StartM * 100.0f), static_cast<int32>(CullM * 100.0f));
		}
		// The season's tint is for the procedural parts (one vertex-colour material). A registered model has its own materials
		// (several slots): it keeps them, as the model's own season (a fall variant) is its colour.
		const bool bTinted = Tints != nullptr && bTints && Tints->Num() == Placed.Num() && Mesh->GetStaticMaterials().Num() == 1;
		if (bTinted)
		{
			H->SetMaterial(0, Botanical ? (CrownWeather ? CrownWeather.Get() : Crown) : TreeMaterial);
			H->NumCustomDataFloats = 3;  // before the instances: each carries its colour multiplier
		}
		if (Botanical || Mesh->GetStaticMaterials().Num() > 1)
		{
			// Small movements of the leaf sprays only. Stop the vertex
			// work past the near trees and keep cached shadows stable.
			H->bEvaluateWorldPositionOffset = Botanical != nullptr;
			if (Botanical) H->SetWorldPositionOffsetDisableDistance(7000);
			H->ShadowCacheInvalidationBehavior = EShadowCacheInvalidationBehavior::Static;
		}
		H->RegisterComponent();
		H->AddInstances(Placed, false, true);
		if (bTinted)
		{
			for (int32 I = 0; I < Placed.Num(); ++I)
			{
				const FLinearColor& C = (*Tints)[I];
				const float Data[3] = {C.R, C.G, C.B};
				H->SetCustomData(I, MakeArrayView(Data, 3), false);
			}
			H->MarkRenderStateDirty();
		}
		Parts.Add(H);
		BoxCount += Placed.Num();
		return H;
	};
	// The masses: the box the wood's block was, inset, on the engine cube's frame. The far ground's by variant; the map
	// proper's (whose insides are trees near the camera) by 2 km tile, each tile one variant, so a tile can be hidden.
	TArray<FTransform> Masses[simcore::scenery::kCanopyMassVariants];
	TMap<FIntPoint, TArray<FTransform>> TileMasses;
	constexpr double MassTileM = 2000.0;
	for (const simcore::scenery::CanopyMass& C : Dr.masses)
	{
		// Distant crowns follow terrain per pixel. Keep the old meshes on machines
		// without the material or its far mask. Local tree instances remain unchanged.
		if (bLandscapeCanopy) break;
		if (!LocalView.Contains(C.east_m,C.north_m,11000.)) continue;
		simcore::Vec3 Ae, An, Au;
		Link.AxesAt(C.east_m, C.north_m, Ae, An, Au);
		const FVector Forward = DirToUnreal(Ae * FMath::Sin(C.heading_rad) + An * FMath::Cos(C.heading_rad));
		// Its up the normal of its block's plane (A.3.20: a wood on a slope lies along it, as its top does in simcore).
		const FVector Up = DirToUnreal(Au - Ae * C.rise_e - An * C.rise_n).GetSafeNormal();
		const FRotator Rot = FRotationMatrix::MakeFromZX(Up, Forward).Rotator();
		const FVector At = ToUnreal(Link.GroundPoint(C.east_m, C.north_m, C.base_m + 0.5 * C.height_m));
		const FTransform Xf(Rot, At, FVector(C.length_m, C.width_m, C.height_m));
		if (C.near_woods)
		{
			TileMasses.FindOrAdd(FIntPoint(FMath::FloorToInt32(C.east_m / MassTileM), FMath::FloorToInt32(C.north_m / MassTileM))).Add(Xf);
		}
		else
		{
			// Let neighbouring stands overlap. Two irregular crowns follow each
			// slope independently instead of floating on a single 400 m plane.
			const uint64 Key = simcore::noise::Mix64(static_cast<uint64>(FMath::RoundToInt64(C.east_m)) * 7919ull
				^ static_cast<uint64>(FMath::RoundToInt64(C.north_m)));
			const double Angle = (Key & 65535u) * (2.0 * UE_DOUBLE_PI / 65536.0);
			const double Span = FMath::Min(C.length_m, C.width_m);
			const int32 Crowns = Span > 200.0 ? 2 : 1;
			for (int32 I = 0; I < Crowns; ++I)
			{
				const double Offset = Crowns == 1 ? 0.0 : Span * (I == 0 ? 0.19 : -0.21);
				const double E = C.east_m + Offset * FMath::Cos(Angle);
				const double N = C.north_m + Offset * FMath::Sin(Angle);
				const double R = 0.32 * Span;
				const auto H = [&](double X, double Y) { return Map->GroundHeight(X, Y); };
				const double GE = (H(E + R, N) - H(E - R, N)) / (2.0 * R);
				const double GN = (H(E, N + R) - H(E, N - R)) / (2.0 * R);
				const FVector Normal = DirToUnreal(Au - Ae * GE - An * GN).GetSafeNormal();
				const double Heading = Angle + 1.1 + 0.65 * I;
				const FVector Axis = DirToUnreal(Ae * FMath::Sin(Heading) + An * FMath::Cos(Heading));
				const double Size = Span * (1.05 + 0.22 * ((Key >> (16 + 8 * I)) & 255u) / 255.0);
				const double Height = C.height_m * (I == 0 ? 1.0 : 0.84);
				const FVector Centre = ToUnreal(Link.GroundPoint(E, N, H(E, N) + Height * 0.35));
				Masses[(C.variant + I) % simcore::scenery::kCanopyMassVariants].Emplace(
					FRotationMatrix::MakeFromZX(Normal, Axis).ToQuat(), Centre, FVector(Size, Size * 0.84, Height * 1.3));
			}
		}
	}
	const simcore::scenery::TreeTintRgb MassTint = bTints ? simcore::scenery::MassTintOn(Seasons, Day) : simcore::scenery::TreeTintRgb{{1.0f, 1.0f, 1.0f}};
	for (int32 V = 0; V < simcore::scenery::kCanopyMassVariants; ++V)
	{
		TArray<FLinearColor> Tints;
		if (bTints)
		{
			Tints.Init(FLinearColor(MassTint[0], MassTint[1], MassTint[2]), Masses[V].Num());
		}
		Add(TEXT("canopy_mass"), V, Masses[V], false, 0.0f, &Tints);
	}
	for (const TPair<FIntPoint, TArray<FTransform>>& Tile : TileMasses)
	{
		TArray<FLinearColor> Tints;
		if (bTints)
		{
			Tints.Init(FLinearColor(MassTint[0], MassTint[1], MassTint[2]), Tile.Value.Num());
		}
		const uint32 TileHash = (static_cast<uint32>(Tile.Key.X) * 73856093u) ^ (static_cast<uint32>(Tile.Key.Y) * 19349663u);
		const int32 V = static_cast<int32>(TileHash % static_cast<uint32>(simcore::scenery::kCanopyMassVariants));
		UHierarchicalInstancedStaticMeshComponent* H =
			Add(TEXT("canopy_mass"), V, Tile.Value, false, 0.0f, &Tints, 0.0f, FString::Printf(TEXT("_t%d_%d"), Tile.Key.X, Tile.Key.Y));
		if (H != nullptr)
		{
			FBox Bounds(ForceInit);
			for (const FTransform& T : Tile.Value)
			{
				Bounds += T.GetLocation();
			}
			MassTiles.Add(H);
			MassTileBounds.Add(Bounds.ExpandBy(100.0 * 60.0));  // a block's half and a little
		}
	}
	if (!bDrawTrees)
	{
		return;
	}
	// The trees: base on the ground (simcore's, 0.3 m into it), turned by their own yaw, scaled (crown, crown, height)
	// from the unit tree (scenery/map_meshes.hpp TreeMesh).
	constexpr int32 TreeKinds = static_cast<int32>(simcore::scenery::TreeKind::Count);
	// The trees inside the map proper's woods (A.3.19) in components of their own, drawn only as far as InteriorTreeDistanceM.
	TArray<FTransform> Trees[TreeKinds], Inside[TreeKinds];
	TArray<FLinearColor> TreeTints[TreeKinds], InsideTints[TreeKinds];
	const auto Plant=[&](const simcore::scenery::TreeInstance& T)
	{
		if (!LocalView.Contains(T.east_m,T.north_m,4500.)) return;
		simcore::Vec3 Ae, An, Au;
		Link.AxesAt(T.east_m, T.north_m, Ae, An, Au);
		const FVector Forward = DirToUnreal(Ae * FMath::Sin(T.yaw_rad) + An * FMath::Cos(T.yaw_rad));
		const FRotator Rot = FRotationMatrix::MakeFromXZ(Forward, DirToUnreal(Au)).Rotator();
		const FVector At = ToUnreal(Link.GroundPoint(T.east_m, T.north_m, T.base_m));
		const int32 K = T.kind % TreeKinds;
		(T.interior != 0 ? Inside : Trees)[K].Add(FTransform(Rot, At, FVector(T.crown_m, T.crown_m, T.height_m)));
		if (bTints)
		{
			const simcore::scenery::TreeTintRgb C = simcore::scenery::TreeTintOn(Seasons, K, T.east_m, T.north_m, Day);
			(T.interior != 0 ? InsideTints : TreeTints)[K].Add(FLinearColor(C[0], C[1], C[2]));
		}
	};
	const auto* Plan=SimPannonia::Resolve(Map);
	const auto Drives=simcore::scenery::ServiceDrives(*Map,Plan);
	simcore::mapgeo::SegmentIndex Developed(48);
	simcore::scenery::ReserveDevelopedGround(Developed,Plan,Drives,true);
	for (const auto* Layer : {&Dr.trees, &Dr.district_woods})
		for (const auto& T : *Layer)
			if (!Developed.Near(T.east_m, T.north_m, 1.8)) Plant(T);
	const auto StreetTrees=simcore::scenery::TownTrees(*Map,Plan,Drives);
	for (const auto& T:StreetTrees) Plant(T);
	UE_LOG(LogSAM3D,Log,TEXT("Town trees: %d along streets, gardens and banks"),static_cast<int32>(StreetTrees.size()));
	for (int32 K = 0; K < TreeKinds; ++K)
	{
		const FString PartName = FString(TEXT("tree_")) + UTF8_TO_TCHAR(simcore::scenery::TreeKindName(static_cast<simcore::scenery::TreeKind>(K)));
		// A kind the register names a real model for is drawn by that model alone (variant 0), out to the kind's distance:
		// its thinner variants (tools/prepare_model.py's budgets) are the model's own LODs (tools/ue_tree_lods.py). It keeps
		// its own materials (no season tint). A distance ladder of separate meshes cannot work: an instanced component's
		// start distance only fades, it never hides the instances nearer, so every rung was drawn from 0 m (the procedural
		// crown under the model, roadmap A.1 item 6).
		const simcore::scenery::AssetRegister* Reg = FSimMapAssets::Register();
		const std::string PartStd(TCHAR_TO_UTF8(*PartName));
		const bool bRegistered = Reg != nullptr && Reg->AssetFor(PartStd, 0) != nullptr;
		// A wood's fringe of shrubs (hazel, elder) is not drawn as far as the trees: under 4 m, it is lost behind them.
		const float KindCullM = simcore::scenery::IsShrub(static_cast<simcore::scenery::TreeKind>(K)) ? FMath::Min(TreeCullDistanceM, 800.0f) : TreeCullDistanceM;
		// Each host has one draw path. A sapling has a different branching
		// habit from its parent even at the same distance from the camera.
		const bool bShrub = simcore::scenery::IsShrub(static_cast<simcore::scenery::TreeKind>(K));
		if (Crown && bTints && DressRules)
		{
			UStaticMesh* Models[3] = {};
			const int32 Forms = bShrub ? 2 : 3;
			bool bComplete = true;
			for (int32 F = 0; F < Forms; ++F)
			{
				Models[F] = SimVegetation::Mesh(PartName + FString::Printf(TEXT("_%d"), F), Crown, K, F);
				bComplete &= Models[F] != nullptr;
			}
			if (bComplete)
			{
				TArray<FTransform> ByForm[3];
				TArray<FLinearColor> Colours[3];
				for (int32 Pass = 0; Pass < 2; ++Pass)
				{
					const auto& All = Pass == 0 ? Trees[K] : Inside[K];
					const auto& Tint = Pass == 0 ? TreeTints[K] : InsideTints[K];
					for (int32 I = 0; I < All.Num(); ++I)
					{
						const FVector P = All[I].GetLocation();
						// Young trees inside a stand have a narrow crown even when
						// they rise above the smaller trees on its open side.
						const FVector Dimensions = All[I].GetScale3D();
						const bool bYoung = !bShrub && (Pass == 0 ? Dimensions.Z <= 5.8 :
							Dimensions.X < Dimensions.Z * DressRules->crown_ratio * 1.2);
						const int32 F = bYoung ? 2 : simcore::scenery::AssetRegister::AlternateAt(P.X * .01, P.Y * .01, 2);
						ByForm[F].Add(All[I]);
						// Preserve September greens into October and temper strong
						// pigments on the sunlit upper leaves of each crown.
						const auto& C = Tint[I];
						Colours[F].Emplace(.22f + .78f*C.R, .36f + .64f*C.G, .21f + .79f*C.B);
					}
					for (int32 F = 0; F < Forms; ++F)
					{
						// Young plants and shrubs share one draw distance on either
						// side of the wood. Build a single hierarchy for each.
						if (Pass == 0 && (bShrub || F == 2)) continue;
						const float Limit = F == 2 ? 650.f : bShrub ? 510.f : Pass == 0 ? KindCullM : InteriorTreeDistanceM;
						const FString Tag = FString::Printf(TEXT("_botany%d_%d"), Pass, F);
						Add(PartName, 0, ByForm[F], true, FMath::Min(Limit, KindCullM), &Colours[F], 0.f, Tag, 0, Models[F]);
						NativeCount += ByForm[F].Num();
						if (F == 2) YoungCount += ByForm[F].Num();
						ByForm[F].Reset();
						Colours[F].Reset();
					}
				}
				continue;
			}
		}
		// A kind with alternates (A.3.25: a Megaplant's variants) is split among them by each tree's place, the same on every
		// machine (AssetRegister::AlternateAt); each its own component. Registered models carry no tints.
		const int32 Alternates = bRegistered ? Reg->AlternateCount(PartStd) : 1;
		// Near models (A.3.26) only if every one is on this machine, and only over a single own model (its cards).
		const int32 NearCount = bRegistered && Alternates <= 1 && FSimMapAssets::NearOnMachine(PartName) ? Reg->NearCount(PartStd) : 0;
		const float NearM = NearCount > 0 ? static_cast<float>(Reg->NearM(PartStd)) : 0.0f;
		if (NearCount > 0)
		{
			UE_LOG(LogSAM3D, Log, TEXT("Map: %s within %.0f m by %d near model(s), its own beyond"), *PartName, NearM, NearCount);
		}
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			const TArray<FTransform>& All = Pass == 0 ? Trees[K] : Inside[K];
			const float CullM = Pass == 0 ? KindCullM : FMath::Min(InteriorTreeDistanceM, KindCullM);
			const FString Tag = Pass == 0 ? FString() : FString(TEXT("_in"));
			// -SimNearOff (A.3.30, a measurement): the near models left out while the cards still hide within NearM, so what
			// is left near the camera (a shadow with no tree) is the hidden cards'.
			static const bool bNearOff = FParse::Param(FCommandLine::Get(), TEXT("SimNearOff"));
			if (NearM > 0.0f && !bNearOff)
			{
				// The near models (A.3.26): each tree within NearM of the camera drawn by one of them, picked by its place;
				// beyond, by the part's own, which hides its instances within NearM (M_SimFoliage's NearHideM, per instance,
				// by its pivot). No work per frame: both by distance, on the GPU.
				TArray<TArray<FTransform>> Near;
				Near.SetNum(NearCount);
				for (const FTransform& T : All)
				{
					const FVector L = T.GetLocation();
					Near[simcore::scenery::AssetRegister::AlternateAt(L.X / 100.0, L.Y / 100.0, NearCount)].Add(T);
				}
				for (int32 A = 0; A < NearCount; ++A)
				{
					Add(PartName, 0, Near[A], true, NearM, nullptr, 0.0f, Tag + FString::Printf(TEXT("_near%d"), A), FSimMapAssets::NearAlternate + A);
				}
			}
			if (Alternates <= 1)
			{
				// The understorey's shrubs (A.3.21) as near as the edge's; the inside trees out to InteriorTreeDistanceM.
				UHierarchicalInstancedStaticMeshComponent* Own =
					Add(PartName, 0, All, true, CullM, bRegistered ? nullptr : (Pass == 0 ? &TreeTints[K] : &InsideTints[K]), 0.0f, Tag);
				if (Own != nullptr && NearM > 0.0f)
				{
					for (int32 Slot = 0; Slot < Own->GetNumMaterials(); ++Slot)
					{
						UMaterialInstanceDynamic* Hide = UMaterialInstanceDynamic::Create(Own->GetMaterial(Slot), this);
						Hide->SetScalarParameterValue(TEXT("NearHideM"), NearM);
						Own->SetMaterial(Slot, Hide);
					}
				}
				continue;
			}
			TArray<TArray<FTransform>> Split;
			Split.SetNum(Alternates);
			for (const FTransform& T : All)
			{
				const FVector L = T.GetLocation();
				Split[simcore::scenery::AssetRegister::AlternateAt(L.X / 100.0, L.Y / 100.0, Alternates)].Add(T);
			}
			for (int32 A = 0; A < Alternates; ++A)
			{
				Add(PartName, 0, Split[A], true, CullM, nullptr, 0.0f, Tag + FString::Printf(TEXT("_a%d"), A), A);
			}
		}
	}
	UE_LOG(LogSAM3D, Log, TEXT("Vegetation: %d native woody plants including %d saplings"), NativeCount, YoungCount);
	if (bTints)
	{
		UE_LOG(LogSAM3D, Log, TEXT("Map: trees in the colours of day %d"), Day);
	}
}

// Bind the model by position. Clipped district lines can number the same
// river crossings differently from the full navigation graph.
static std::string RoadCrossingId(const simcore::ScenarioRunner* Runner,const simcore::MapCrossing& C)
{
	if (!Runner || !Runner->Nav() || C.rail) return {};
	double Distance=0;
	const auto* Crossing=Runner->Nav()->Graph().NearestCrossing(C.at,&Distance);
	return Crossing && Distance<30.0 ? Crossing->id : std::string{};
}

bool ASimMapActor::SetBridgeDestroyed(const FString& Key, bool bDestroyed)
{
	if (!Map || !GroundLink || !GetWorld()) return false;
	USimWorldSubsystem* Sim=GetWorld()->GetSubsystem<USimWorldSubsystem>();
	auto* Runner=Sim ? Sim->GetScenarioRunner() : nullptr;
	for (const auto& C : Map->Layout().crossings)
	{
		if (Key!=UTF8_TO_TCHAR(C.key.c_str())) continue;
		const auto Id=RoadCrossingId(Runner,C);
		if (!Id.empty())
		{
			Runner->SetCrossingDown(Id,bDestroyed,"map/"+C.key+"/"+std::to_string(Runner->Time()));
		}
		else
		{
			// A rail span, or a map without a session road graph.
			if (bDestroyed) LocalCuts.Add(Key);
			else LocalCuts.Remove(Key);
		}
		BuildBridges(*GroundLink);
		const auto Index=static_cast<int32>(&C-Map->Layout().crossings.data());
		return BridgeCuts.IsValidIndex(Index) && BridgeCuts[Index]==bDestroyed;
	}
	return false;
}

void ASimMapActor::BuildBridges(const simcore::MapFrameLink& Link)
{
	const auto& Crossings=Map->Layout().crossings;
	const int32 Count=static_cast<int32>(Crossings.size());
	USimWorldSubsystem* Sim=GetWorld() ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr;
	const auto* Runner=Sim ? Sim->GetScenarioRunner() : nullptr;
	if (Bridges.Num()!=Count)
	{
		Bridges.SetNum(Count);
		BridgeCuts.Init(false,Count);
	}
	for (int32 I=0; I<Count; ++I)
	{
		const auto& C=Crossings[I];
		const auto Id=RoadCrossingId(Runner,C);
		const bool bDown=Id.empty() ? LocalCuts.Contains(UTF8_TO_TCHAR(C.key.c_str())) :
			Runner->Nav()->Truth().Down(Id,Runner->Time()/3600.0)!=nullptr;
		if (Bridges[I] && bDown==BridgeCuts[I]) continue;
		BridgeCuts[I]=bDown;
		// One collision body per crossing. Remove the previous body completely
		// so no asynchronous cook or hidden static instance can span the gap.
		if (Bridges[I]) Bridges[I]->DestroyComponent();
		auto* Component=NewObject<UProceduralMeshComponent>(this);
		Bridges[I]=Component;
		Component->SetupAttachment(Root);
		Component->SetCastShadow(true);
		Component->bUseAsyncCooking=false;
		Component->bUseComplexAsSimpleCollision=true;
		Component->SetCollisionProfileName(TEXT("BlockAll"));
		Component->SetCollisionEnabled(bCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		Component->RegisterComponent();
		const auto Geometry=simcore::scenery::MakeBridge(C,[this](double E,double N){return Map->GroundHeight(E,N);},bDown);
		simcore::Vec3 Ae, An, Au;
		Link.AxesAt(C.at.east_m,C.at.north_m,Ae,An,Au);
		// Mesh vertices remain local to the crossing even at the far border.
		const FVector Mid=ToUnreal(Link.GroundPoint(C.at.east_m,C.at.north_m,C.deck_m));
		Component->SetWorldLocation(Mid);
		const auto Section=[&](int32 Index,const simcore::scenery::TriMesh& T)
		{
			TArray<FVector> Verts,Normals;
			TArray<int32> Tris;
			TArray<FLinearColor> Colours;
			for (std::size_t J=0; J<T.positions.size(); ++J)
			{
				const auto& P=T.positions[J];
				const auto& Nrm=T.normals[J];
				Verts.Add(ToUnreal(Link.GroundPoint(P.x,P.y,P.z))-Mid);
				Normals.Add(DirToUnreal(Ae*Nrm.x+An*Nrm.y+Au*Nrm.z));
				Colours.Add(Linear(T.colours[J]));
			}
			for (const auto J:T.indices) Tris.Add(static_cast<int32>(J));
			Component->CreateMeshSection_LinearColor(Index,Verts,Tris,Normals,TArray<FVector2D>(),Colours,TArray<FProcMeshTangent>(),Index==1);
		};
		Section(0,Geometry.detail);
		Component->SetMaterial(0,FSimMapAssets::Material());
		if (bCollision)
		{
			Section(1,Geometry.collision);
			Component->SetMeshSectionVisible(1,false);
		}
	}
}

void ASimMapActor::BuildCrops(const simcore::MapFrameLink& Link, const FString& DataDirectory)
{
	// The crops standing on the session's day (roadmap L5, simcore/scenery/standing_crops.hpp): the same bake the sim's
	// sight lines meet (LoadStandingCropsCached shares one per map and day), split into independently culled tiles.
	Standing.reset();
	std::string Error;
	Standing = simcore::scenery::LoadStandingCropsCached(TCHAR_TO_UTF8(*DataDirectory), TCHAR_TO_UTF8(*MapFile), Map, GroundDay(GetWorld()), &Error);
	if (!Standing)
	{
		if (!Error.empty())
		{
			UE_LOG(LogSAM3D, Warning, TEXT("Map %s: no standing crops (%s)"), *MapFile, UTF8_TO_TCHAR(Error.c_str()));
		}
		return;
	}
	if (!Standing->Any())
	{
		UE_LOG(LogSAM3D, Log, TEXT("Map %s: no crop stands on day %d"), *MapFile, Standing->Day());
		return;
	}
	const double T0 = FPlatformTime::Seconds();
	double W = 1e300, S = 1e300, E = -1e300, N = -1e300;
	for (const simcore::scenery::CoverGrid& G : Standing->CoverCells().grids)
	{
		W = FMath::Min(W, G.west_m);
		S = FMath::Min(S, G.south_m);
		E = FMath::Max(E, G.west_m + G.cell_m * G.cols);
		N = FMath::Max(N, G.south_m + G.cell_m * G.rows);
	}
	// Dry maize standing: the tops a warm tan, the faces a little darker (linear; a field's shade varies by its number),
	// matched by eye to the maize cards that stand in near the camera (plot 3, c7).
	const std::array<float, 3> Top{0.30f, 0.225f, 0.11f}, Side{0.27f, 0.20f, 0.10f};
	constexpr double TileM = 4000.0;
	// M_SimMapCrop draws the blocks as plants (their UVs: StandingCrops::BlockMesh) with ragged tops, and near the camera
	// dithers them away (clutter.json's crop_fade_m) so the clutter ring's crop plants stand in their place; without the
	// ring the blocks are drawn whole, and without the material in the plain vertex colour material.
	UMaterialInterface* CropMaterial = FSimMapAssets::Material();
	UMaterialInterface* Plants = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/SAM3D/Map/M_SimMapCrop.M_SimMapCrop"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	if (Plants != nullptr)
	{
		simcore::scenery::ClutterRules Rules;
		const FString ClutterPath = FPaths::Combine(DataDirectory, TEXT("scenery/clutter.json"));
		const bool bFade = bDrawTrees && simcore::scenery::LoadClutterRules(TCHAR_TO_UTF8(*ClutterPath), Rules) && Rules.crop_fade_to_m > 0.0;
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Plants, this);
		Mid->SetScalarParameterValue(TEXT("FadeFromCm"), bFade ? static_cast<float>(Rules.crop_fade_from_m * 100.0) : -2.0f);
		Mid->SetScalarParameterValue(TEXT("FadeToCm"), bFade ? static_cast<float>(Rules.crop_fade_to_m * 100.0) : -1.0f);
		CropMaterial = Mid;
	}
	int32 Section = 0, Triangles = 0;
	// A country-wide component submits every field when any one is in
	// view. Work in small batches, keeping only a bounded set of scratch
	// meshes alive. Worker threads read immutable simcore data. Creation
	// and registration of Unreal objects stay on the game thread.
	struct FCropTile
	{
		double West = 0., South = 0.;
		simcore::scenery::TriMesh Mesh;
		std::vector<std::array<float, 2>> UV;
	};
	const int32 Across = FMath::CeilToInt((E - W) / TileM);
	const int32 Count = Across * FMath::CeilToInt((N - S) / TileM);
	constexpr int32 BatchSize = 12;
	const auto* Fields = Standing.get();
	const FSimSceneryWindow LocalView(GetWorld(), Link);
	const bool bUV = Plants != nullptr;
	for (int32 First = 0; First < Count; First += BatchSize)
	{
		FCropTile Batch[BatchSize];
		const int32 Num = FMath::Min(BatchSize, Count - First);
		ParallelFor(Num, [&](int32 Index)
		{
			auto& Tile = Batch[Index];
			Tile.West = W + ((First + Index) % Across) * TileM;
			Tile.South = S + ((First + Index) / Across) * TileM;
			if (!LocalView.Intersects(Tile.West,Tile.South,Tile.West+TileM,Tile.South+TileM,6500.)) return;
			Tile.Mesh = Fields->BlockMesh(Tile.West, Tile.South, Tile.West + TileM, Tile.South + TileM,
				Top, Side, bUV ? &Tile.UV : nullptr);
		});
		for (int32 Index = 0; Index < Num; ++Index)
		{
			const auto& T = Batch[Index].Mesh;
			const auto& Uv = Batch[Index].UV;
			const double Tw = Batch[Index].West, Ts = Batch[Index].South;
			if (T.Empty())
			{
				continue;
			}
			simcore::Vec3 Ae, An, Au;
			Link.AxesAt(Tw + 0.5 * TileM, Ts + 0.5 * TileM, Ae, An, Au);
			TArray<FVector> Verts;
			TArray<FVector> Normals;
			TArray<FLinearColor> Colours;
			TArray<int32> Tris;
			Verts.Reserve(static_cast<int32>(T.positions.size()));
			for (std::size_t I = 0; I < T.positions.size(); ++I)
			{
				const simcore::Vec3& P = T.positions[I];
				const simcore::Vec3& Nrm = T.normals[I];
				Verts.Add(ToUnreal(Link.GroundPoint(P.x, P.y, P.z)));
				Normals.Add(DirToUnreal(Ae * Nrm.x + An * Nrm.y + Au * Nrm.z));
				Colours.Add(Linear(T.colours[I]));
			}
			for (const std::uint32_t I : T.indices)
			{
				Tris.Add(static_cast<int32>(I));
			}
			TArray<FVector2D> Uvs;
			Uvs.Reserve(static_cast<int32>(Uv.size()));
			for (const std::array<float, 2>& U : Uv)
			{
				Uvs.Add(FVector2D(U[0], U[1]));
			}
			auto* Crop = NewObject<UProceduralMeshComponent>(this);
			Crop->SetupAttachment(Root);
			Crop->SetCanEverAffectNavigation(false);
			Crop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Crop->SetVisibleInRayTracing(false);
			Crop->SetCastShadow(true);
			// Beyond 12 km the terrain carries the dated parcel pattern.
			Crop->SetCullDistance(1200000.f);
			Crop->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, Uvs, Colours, TArray<FProcMeshTangent>(), false);
			Crop->SetMaterial(0, CropMaterial);
			Crop->RegisterComponent();
			CropTiles.Add(Crop);
			++Section;
			Triangles += static_cast<int32>(T.Triangles());
		}
	}
	UE_LOG(LogSAM3D, Log, TEXT("Map %s: crops standing on day %d drawn in %d tiles, %d triangles, tallest %.1f m (%.2f s)"), *MapFile,
		Standing->Day(), Section, Triangles, Standing->TallestStand(), FPlatformTime::Seconds() - T0);
}

void ASimMapActor::BuildCountry(const FVector& FrameOriginLonLatAlt)
{
	const simcore::CountryMap& Cm = *Country;
	const simcore::CountryDef& Cd = Cm.Def();
	const simcore::MapFrameLink Link(Map->Def().origin,
		simcore::GeoPoint::FromDegrees(FrameOriginLonLatAlt.Y, FrameOriginLonLatAlt.X, FrameOriginLonLatAlt.Z));
	const simcore::MapFrameLink ToMap(Map->Def().origin, Cd.ground.origin);
	const simcore::MapDef& D = Map->Def();
	// Whether a point of the country lies under the map proper (which draws its own lines and buildings there).
	const auto UnderMap = [&](double E, double N, double Margin)
	{
		const simcore::MapPoint P = ToMap.FrameToMap(E, N);
		return P.east_m > D.west_m - Margin && P.east_m < D.east_m + Margin && P.north_m > D.south_m - Margin && P.north_m < D.north_m + Margin;
	};
	// The country's ground is drawn with the map's (BuildGround: the country's lattices are levels of the map's ground,
	// roadmap R5). Here what stands on it: its lines, lakes and towns, each on the ground the sim samples there
	// (MapData::GroundHeight), placed down the frame's up (MapFrameLink::GroundPoint).
	const auto GroundOf = [&](double E, double N)
	{
		const simcore::MapPoint P = ToMap.FrameToMap(E, N);
		return Map->GroundHeight(P.east_m, P.north_m);
	};
	const auto PointOf = [&](double E, double N, double H)
	{
		const simcore::MapPoint P = ToMap.FrameToMap(E, N);
		return ToUnreal(Link.GroundPoint(P.east_m, P.north_m, H));
	};
	// The spacing of the ground drawn at a point: a line is resampled at a quarter of it, so it follows the triangles.
	const auto SpacingAt = [&](double E, double N)
	{
		const simcore::MapPoint P = ToMap.FrameToMap(E, N);
		const int32 Level = Map->LevelAt(P.east_m, P.north_m);
		return Level < 0 ? 4000.0 : Map->DrawnLevels()[static_cast<std::size_t>(Level)]->spacing_m;
	};
	constexpr double Lift = 0.15;  // a line's ribbon over the ground (a game value)
	CountryStrips = NewObject<UProceduralMeshComponent>(this, TEXT("CountryStrips"));
	CountryStrips->SetupAttachment(Root);
	CountryStrips->SetCastShadow(false);
	CountryStrips->RegisterComponent();
	struct FKind
	{
		TArray<FVector> Verts;
		TArray<int32> Tris;
		TArray<FVector> Normals;
		TArray<FVector2D> Uvs;  // along (a unit every 10 m) and across (0 to 1), as the map's own ribbons (roadmap S9)
		FLinearColor Colour;
		FLinearColor Channel;  // the ribbon texture's channel (RibbonMaterial)
		float Roughness = 0.85f;
	};
	const auto* CountryPlan=SimPannonia::Resolve(Map);
	FReachSections CountryReaches(*Map,CountryPlan);
	if (CountryReaches.Ready()) for (const auto& L:Cd.ground.rivers) CountryReaches.Mouths.Add(L,FMath::Max(L.width_m,35.0));
	auto* CountryRoads = CountryPlan ? WeatherRoadMaterial() : nullptr;
	FKind Kinds[11];  // water, main roads, other roads, railways, pipelines and the border
	Kinds[0].Colour = SurfaceColour(simcore::MapSurface::Water);
	Kinds[1].Colour = SurfaceColour(simcore::MapSurface::MainRoad);
	Kinds[2].Colour = SurfaceColour(simcore::MapSurface::Road);
	Kinds[3].Colour = SurfaceColour(simcore::MapSurface::Rail);
	Kinds[4].Colour = FLinearColor(0.42f, 0.12f, 0.08f);
	Kinds[0].Channel = FLinearColor(0, 0, 0, 1);
	Kinds[0].Roughness = 0.1f;
	Kinds[1].Channel = FLinearColor(1, 0, 0, 0);
	Kinds[2].Channel = FLinearColor(1, 0, 0, 0);
	Kinds[3].Channel = FLinearColor(0, 0, 1, 0);
	Kinds[4].Channel = FLinearColor(0, 1, 0, 0);
	// Short extruded portal hoods hide the point where the constant-grade
	// deck meets the height field. Geometry is in the country frame in metres.
	Kinds[5].Colour = FLinearColor(.245f, .231f, .202f);
	Kinds[6].Colour = FLinearColor(.009f, .009f, .008f);
	Kinds[7].Colour = FLinearColor(.104f, .086f, .064f);
	Kinds[8].Colour = FLinearColor(.046f, .034f, .024f);
	Kinds[9].Colour = FLinearColor(.245f, .229f, .207f);
	Kinds[10].Colour = FLinearColor(.084f, .081f, .067f);
	const auto Portal = [&](const simcore::scenery::PassTunnel& Bore, double Width, bool bEast, bool bRail)
	{
		const auto& Mouth = bEast ? Bore.east : Bore.west;
		if (UnderMap(Mouth.east_m, Mouth.north_m, 0.0)) return;
		const double Sign = bEast ? -1.0 : 1.0;
		const double X = Sign * (Bore.east.east_m - Bore.west.east_m) / Bore.Length();
		const double Y = Sign * (Bore.east.north_m - Bore.west.north_m) / Bore.Length();
		const double R = Width * .56, Spring = Width * .20;
		const auto Pos = [&](double Along, double Across, double Up)
		{
			const double E = Mouth.east_m + X * Along - Y * Across;
			const double N = Mouth.north_m + Y * Along + X * Across;
			const double Deck = FMath::Min(Bore.Level(E), GroundOf(Mouth.east_m + X * Along, Mouth.north_m + Y * Along));
			return PointOf(E, N, Deck + Up);
		};
		const FVector PortalUp = (Pos(0,0,1) - Pos(0,0,0)).GetSafeNormal();
		const auto Quad = [&](int Index, FVector A, FVector B, FVector C, FVector Dp)
		{
			FKind& K = Kinds[Index];
			const int32 V = K.Verts.Num();
			FVector Normal = FVector::CrossProduct(C - A, B - A).GetSafeNormal();
			// The flanks are mirrored and the direction reverses at the far
			// entrance. Exposed slopes and track beds must face the sky.
			if (Index >= 7 && FVector::DotProduct(Normal, PortalUp) < 0.0) Normal = -Normal;
			K.Verts.Append({A, B, C, Dp});
			for (int J = 0; J < 4; ++J) { K.Normals.Add(Normal); K.Uvs.Add(FVector2D::ZeroVector); }
			K.Tris.Append({V,V+1,V+2,V,V+2,V+3,V+2,V+1,V,V+3,V+2,V});
		};
		// The roof is recessed into a stone embankment. The centre strip
		// meets a dark deck before the sampled ground occludes the bore.
		const auto Bed = [&](double S, double T, double Z)
		{
			const double E = Mouth.east_m + X*S, N = Mouth.north_m + Y*S;
			const double H = FMath::Max3(GroundOf(E,N),GroundOf(E-Y*Width*.5,N+X*Width*.5),
				GroundOf(E+Y*Width*.5,N-X*Width*.5));
			return PointOf(E-Y*T,N+X*T,H+Z);
		};
		// Widen the shoulder towards each retaining wall to keep crops
		// outside the approach. Keep the running surface above the verge.
		for (int J = -59; J < -19; ++J)
		{
			const double S = J*2.0;
			const auto Verge = [&](double Dp, double Side)
			{
				const double Expansion = FMath::Clamp((Dp+118.0)/50.0,0.0,1.0);
				const double Span = (R+2.2)*FMath::Clamp(1.0 - (Dp+38.0)*.012,1.0,1.36);
				return Bed(Dp,Side*FMath::Lerp(Width*.49,Span,Expansion),.065);
			};
			Quad(7,Verge(S,-1),Verge(S,1),Verge(S+2,1),Verge(S+2,-1));
		}
		for (int J = -20; J < 9; ++J)
		{
			const double S = J*2.0;
			Quad(6,Bed(S,-R,.19),Bed(S,R,.19),Bed(S+2,R,.19),Bed(S+2,-R,.19));
		}
		for (double Side : {-1.0, 1.0})
		{
			const double W = Side * (R+2.2);
			for (int J = 0; J < 12; ++J)
			{
				const double A = -37.0 + J*18.0, B = A+18.0;
				const double Flare = R * 2.6;
				const auto Shoulder = [&](double S, double F)
				{
					const double Across = W*F + Side * Flare * F*F;
					const double H = Spring + R + 2.0 - F*F*(Spring+R+6.0);
					return Pos(S + F*F*16.0, Across, H);
				};
				for (int L = 0; L < 4; ++L)
				{
					const double U = L*.25, V = U+.25;
					Quad(7,Shoulder(A,U),Shoulder(B,U),Shoulder(B,V),Shoulder(A,V));
				}
				if (J == 0)
				{
					for (int L = 0; L < 4; ++L)
					{
						const double U = L*.25, V = U+.25;
						const auto Foot = [&](double F)
						{
							const double T = F * UE_DOUBLE_PI * .5;
							return Pos(-37.1,W * FMath::Sin(T), Spring + (R+2.2)*FMath::Cos(T));
						};
						Quad(7,Shoulder(A,U),Shoulder(A,V),Foot(V),Foot(U));
					}
				}
			}
		}
		if (bRail)
		{
			for (int J = -360; J < 6; ++J)
			{
				const double A = J*.66, B = A+.66;
				Quad(10,Bed(A,-2.1,.235),Bed(A,2.1,.235),Bed(B,2.1,.235),Bed(B,-2.1,.235));
				Quad(8,Bed(A,-1.36,.265),Bed(A,1.36,.265),Bed(A+.25,1.36,.265),Bed(A+.25,-1.36,.265));
				for (double Side : {-1.0, 1.0})
				{
					const double T = Side*.7175;
					Quad(9,Bed(A,T-.055,.36),Bed(A,T+.055,.36),Bed(B,T+.055,.36),Bed(B,T-.055,.36));
					Quad(8,Bed(A,T,.36),Bed(B,T,.36),Bed(B,T,.24),Bed(A,T,.24));
				}
			}
		}
		const auto Arch = [&](int J, double Along, double Rad)
		{
			const double Theta = FMath::Clamp(J, 0, 14) * UE_DOUBLE_PI / 14.0;
			return Pos(Along, Rad * FMath::Cos(Theta), J < 0 || J > 14 ? -3.0 : Spring + Rad * FMath::Sin(Theta));
		};
		for (int J = -1; J <= 14; ++J)
		{
			const double Outer = R + 2.2;
			Quad(5, Arch(J,-38,R), Arch(J+1,-38,R), Arch(J+1,-38,Outer), Arch(J,-38,Outer));
			Quad(5, Arch(J,-38,Outer), Arch(J+1,-38,Outer), Arch(J+1,270,Outer), Arch(J,270,Outer));
			Quad(6, Arch(J,-38,R), Arch(J,18,R), Arch(J+1,18,R), Arch(J+1,-38,R));
			Quad(6, Arch(J,14,R), Arch(J+1,14,R), Pos(14,0,0), Pos(14,0,0));
		}
		for (double Side : {-1.0, 1.0})
		{
			const double W = Side * (R + 2.2);
			Quad(5, Pos(-38,W,-4), Pos(-38,W,Spring), Pos(-68,W*1.36,1.2), Pos(-68,W*1.36,-4));
		}
	};
	const auto Ribbon = [&](const std::vector<simcore::MapPoint>& Points, double Width, FKind& K, bool bClosed, const simcore::MapLineDef* River = nullptr, const simcore::MapLineDef* Route = nullptr)
	{
		TArray<const simcore::MapCrossing*> Spans;
		if (Route) for (const auto& C : Map->Layout().crossings) if (C.line_id==Route->id) Spans.Add(&C);
		const auto Bore = Route ? simcore::scenery::JavorTunnel(*Route, GroundOf) : simcore::scenery::PassTunnel{};
		if (Bore.valid())
		{
			Portal(Bore, Width, false, &K == &Kinds[3]);
			Portal(Bore, Width, true, &K == &Kinds[3]);
			UE_LOG(LogSAM3D, Log, TEXT("Javor tunnel %s %.1f m"), UTF8_TO_TCHAR(Route->id.c_str()), Bore.Length());
		}
		// Resampled at a quarter of the ground's spacing (at most every 400 m), each point level across at the highest of
		// the ground under its middle and its two edges; a run is broken where it passes under the map.
		if (Points.size() < 2)
		{
			return;
		}
		std::vector<simcore::MapPoint> P;
		const std::size_t N = Points.size() + (bClosed ? 1 : 0);
		for (std::size_t i = 0; i + 1 < N; ++i)
		{
			const simcore::MapPoint& A = Points[i];
			const simcore::MapPoint& B = Points[(i + 1) % Points.size()];
			const double L = FMath::Sqrt(FMath::Square(B.east_m - A.east_m) + FMath::Square(B.north_m - A.north_m));
			double Every = FMath::Min(400.0, 0.25 * SpacingAt(A.east_m, A.north_m));
			for (const auto* C:Spans)
			{
				if (simcore::mapgeo::DistToSegment(C->at.east_m,C->at.north_m,A.east_m,A.north_m,B.east_m,B.north_m)<C->half_length_m+180.0)
					Every=FMath::Min(Every,12.5);
			}
			const bool bThrough = Bore.valid() && A.east_m <= Bore.west.east_m && B.east_m >= Bore.east.east_m;
			const int32 Steps = FMath::Max(1, static_cast<int32>(FMath::CeilToDouble(L / (bThrough ? 3.0 : Every))));
			for (int32 s = 0; s < Steps; ++s)
			{
				const double T = static_cast<double>(s) / Steps;
				P.push_back({A.east_m + (B.east_m - A.east_m) * T, A.north_m + (B.north_m - A.north_m) * T});
			}
		}
		P.push_back(bClosed ? Points.front() : Points.back());
		int32 RunStart = -1;
		const auto Flush = [&](int32 From, int32 To)  // points [From, To]
		{
			if (To - From < 1)
			{
				return;
			}
			if (River && CountryReaches.Ready())
			{
				simcore::MapStrip Run;
				Run.id=River->id;
				Run.surface=simcore::MapSurface::Water;
				Run.width_m=Width;
				for (int32 I=From;I<=To;++I)
				{
					const auto& Q=P[static_cast<std::size_t>(I)];
					double H=0.,Distance=.5;
					if (!River->StageAt(Q.east_m,Q.north_m,Distance,H))
						H=GroundOf(Q.east_m,Q.north_m)+Lift;
					Run.points.push_back({Q.east_m,Q.north_m,H});
				}
				CountryReaches.Append(Run,true,GroundOf,PointOf,
					[&](double E,double N){return ToMap.FrameToMap(E,N);});
				return;
			}
			const int32 Base = K.Verts.Num();
			double Along = 0.0;
			for (int32 i = From; i <= To; ++i)
			{
				const simcore::MapPoint& Q = P[static_cast<std::size_t>(i)];
				if (i > From)
				{
					const simcore::MapPoint& Prev = P[static_cast<std::size_t>(i - 1)];
					Along += FMath::Sqrt(FMath::Square(Q.east_m - Prev.east_m) + FMath::Square(Q.north_m - Prev.north_m));
				}
				const simcore::MapPoint& Qa = P[static_cast<std::size_t>(FMath::Max(i - 1, From))];
				const simcore::MapPoint& Qb = P[static_cast<std::size_t>(FMath::Min(i + 1, To))];
				const double Dx = Qb.east_m - Qa.east_m, Dy = Qb.north_m - Qa.north_m, L = FMath::Max(FMath::Sqrt(Dx * Dx + Dy * Dy), 1e-6);
				const double Re = Dy / L, Rn = -Dx / L, Half = 0.5 * Width;
				const double El = Q.east_m - Re * Half, Nl = Q.north_m - Rn * Half, Er = Q.east_m + Re * Half, Nr = Q.north_m + Rn * Half;
				double H = 0.0, Distance = 0.5;
				if (!River || !River->StageAt(Q.east_m, Q.north_m, Distance, H))
				{
					H = FMath::Max3(GroundOf(Q.east_m, Q.north_m), GroundOf(El, Nl), GroundOf(Er, Nr)) + Lift;
					if (Bore.valid() && Q.east_m >= Bore.west.east_m && Q.east_m <= Bore.east.east_m)
						H = Bore.Level(Q.east_m) + Lift;
				}
				simcore::Vec3 Ae, An, Au;
				Link.AxesAt(Q.east_m, Q.north_m, Ae, An, Au);
				K.Verts.Add(PointOf(El, Nl, H));
				K.Verts.Add(PointOf(Er, Nr, H));
				K.Normals.Add(DirToUnreal(Au));
				K.Normals.Add(DirToUnreal(Au));
				K.Uvs.Add(FVector2D(Along / 10.0, 0.0));
				K.Uvs.Add(FVector2D(Along / 10.0, 1.0));
			}
			TArray<uint8> Gaps;
			if (Spans.Num()) for (int32 J=From; J<To; ++J)
			{
				const auto& A=P[J];
				const auto& B=P[J+1];
				bool bCovered=false;
				for (const auto* C:Spans) bCovered |= simcore::scenery::BridgeReplaces(*C,
					.5*(A.east_m+B.east_m),.5*(A.north_m+B.north_m));
				Gaps.Add(bCovered);
			}
			StripTriangles(Base,To-From+1,K.Verts,K.Normals,K.Uvs,K.Tris,nullptr,&Gaps);
		};
		for (int32 i = 0; i < static_cast<int32>(P.size()); ++i)
		{
			// Not where the map lays the country's lines as its own strips and bridges (MapData::LaysCountryLinesAt, roadmap
			// R6, S9): under the map proper, in a detail area, or in the kilometre round one its lines are imported into, so
			// no ribbon is drawn twice.
			const simcore::MapPoint Pm = ToMap.FrameToMap(P[static_cast<std::size_t>(i)].east_m, P[static_cast<std::size_t>(i)].north_m);
			const bool bOut = !UnderMap(P[static_cast<std::size_t>(i)].east_m, P[static_cast<std::size_t>(i)].north_m, 0.0) && !Map->LaysCountryLinesAt(Pm.east_m, Pm.north_m);
			if (bOut && RunStart < 0)
			{
				RunStart = i;
			}
			if (!bOut && RunStart >= 0)
			{
				Flush(RunStart, i - 1);
				RunStart = -1;
			}
		}
		if (RunStart >= 0)
		{
			Flush(RunStart, static_cast<int32>(P.size()) - 1);
		}
	};
	for (const simcore::MapLineDef& L : Cd.ground.rivers)
	{
		Ribbon(L.points, FMath::Max(L.width_m, 35.0), Kinds[0], false, &L);
	}
	for (const simcore::MapLineDef& L : Cd.ground.roads)
	{
		const bool bMain = L.line_class == "main";
		Ribbon(L.points, CountryRoads ? (bMain ? 9.0 : 6.5) : (bMain ? 30.0 : 18.0), Kinds[bMain ? 1 : 2], false, nullptr, &L);
	}
	for (const simcore::MapLineDef& L : Cd.ground.railways)
	{
		Ribbon(L.points, L.id == "r_northeast" ? 7.0 : 14.0, Kinds[3], false, nullptr, &L);
	}
	for (const simcore::MapLineDef& L : Cd.pipelines)
	{
		Ribbon(L.points, 8.0, Kinds[4], false);  // the pipeline's cleared strip
	}
	Ribbon(Cd.outline, 25.0, Kinds[4], true);  // the border
	// The lakes: their surface as a sheet of 250 m cells at their level, not where the map draws its own. Under it the
	// ground lies below the level (NaturalGround deepens it from the shore), drawn under the water: no lift.
	for (const simcore::MapLakeDef& Lake : Cd.ground.lakes)
	{
		double Lo0 = 1e18, Lo1 = 1e18, Hi0 = -1e18, Hi1 = -1e18;
		for (const simcore::MapPoint& Q : Lake.points)
		{
			Lo0 = FMath::Min(Lo0, Q.east_m);
			Hi0 = FMath::Max(Hi0, Q.east_m);
			Lo1 = FMath::Min(Lo1, Q.north_m);
			Hi1 = FMath::Max(Hi1, Q.north_m);
		}
		const double Cell = 250.0;
		for (double N = Lo1; N < Hi1; N += Cell)
		{
			for (double E = Lo0; E < Hi0; E += Cell)
			{
				const double Ce = E + 0.5 * Cell, Cn = N + 0.5 * Cell;
				// Not under the map proper, nor in a detail area (roadmap R6: the map draws its own water there; no country's
				// lake reaches one today, and one that does must be imported as its rivers are, MapData::ImportedLines).
				const simcore::MapPoint LakeAt = ToMap.FrameToMap(Ce, Cn);
				if (!simcore::mapgeo::InPolygon(Lake.points, Ce, Cn) || UnderMap(Ce, Cn, 0.0) || D.InDetail(LakeAt.east_m, LakeAt.north_m))
				{
					continue;
				}
				const double H = Lake.level_m;
				simcore::Vec3 Ae, An, Au;
				Link.AxesAt(Ce, Cn, Ae, An, Au);
				FKind& K = Kinds[0];
				const int32 A = K.Verts.Num(), B = A + 1, Cc = A + 2, Dd = A + 3;
				K.Verts.Add(PointOf(E, N, H));
				K.Verts.Add(PointOf(E + Cell, N, H));
				K.Verts.Add(PointOf(E, N + Cell, H));
				K.Verts.Add(PointOf(E + Cell, N + Cell, H));
				for (int32 i = 0; i < 4; ++i)
				{
					K.Normals.Add(DirToUnreal(Au));
				}
				K.Uvs.Add(FVector2D(E / 10.0, N / 10.0));
				K.Uvs.Add(FVector2D((E + Cell) / 10.0, N / 10.0));
				K.Uvs.Add(FVector2D(E / 10.0, (N + Cell) / 10.0));
				K.Uvs.Add(FVector2D((E + Cell) / 10.0, (N + Cell) / 10.0));
				K.Tris.Append({A, B, Cc, B, Dd, Cc});
			}
		}
	}
	const TArray<FLinearColor> NoColours;
	const TArray<FProcMeshTangent> NoTangents;
	int32 Section = 0;
	CountryReaches.Submit(CountryStrips,Section);
	for (FKind& K : Kinds)
	{
		if (K.Tris.Num() == 0)
		{
			continue;
		}
		if (CountryRoads && (&K == &Kinds[1] || &K == &Kinds[2]))
		{
			const bool bMain = &K == &Kinds[1];
			TArray<FVector2D> SurfaceSlices;
			SurfaceSlices.Init(bMain ? FVector2D(12,0) : FVector2D(13,1), K.Verts.Num());
			const TArray<FVector2D> Empty;
			CountryStrips->CreateMeshSection_LinearColor(Section,K.Verts,K.Tris,K.Normals,K.Uvs,SurfaceSlices,Empty,Empty,NoColours,NoTangents,false);
			CountryStrips->SetMaterial(Section++,CountryRoads);
			continue;
		}
		CountryStrips->CreateMeshSection_LinearColor(Section, K.Verts, K.Tris, K.Normals, K.Uvs, NoColours, NoTangents, false);
		CountryStrips->SetMaterial(Section, &K >= &Kinds[5] ? ColourMaterial(K.Colour) : RibbonMaterial(K.Colour, K.Channel, K.Roughness));
		++Section;
	}

	// The towns beyond the map: blocks on the town's ground (tinted in BuildGround: no patch laid over it, R5), the
	// capital's and the cities' taller, placed by a hash of the town's id so they stand where they stood. Each stands
	// on the lowest corner of its footprint, so none floats on a slope.
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	TArray<FTransform> Houses, Blocks;
	for (const simcore::CountrySettlementDef& S : Cd.settlements)
	{
		if (UnderMap(S.centre.east_m, S.centre.north_m, S.radius_m))
		{
			continue;
		}
		// A town the map lays out itself in a detail area (the capital, roadmap R6) is drawn with the map's boxes.
		bool bLaidByMap = false;
		for (const simcore::MapSettlementDef& Laid : Map->Def().settlements)
		{
			bLaidByMap = bLaidByMap || Laid.id == S.id;
		}
		for (const simcore::MapSettlementDef& Laid : Map->Def().detail_settlements)
		{
			bLaidByMap = bLaidByMap || Laid.id == S.id;
		}
		if (bLaidByMap)
		{
			continue;
		}
		simcore::Vec3 Ae, An, Au;
		Link.AxesAt(S.centre.east_m, S.centre.north_m, Ae, An, Au);
		const FVector Up = DirToUnreal(Au);
		const bool bBig = S.kind == "capital" || S.kind == "city";
		const int32 Count = S.kind == "capital" ? 420 : S.kind == "city" ? 200 : S.kind == "town" ? 90 : 20;
		const uint64 Seed = static_cast<uint64>(GetTypeHash(FString(UTF8_TO_TCHAR(S.id.c_str()))));
		for (int32 i = 0; i < Count; ++i)
		{
			const double U1 = simcore::noise::Value(Seed, i * 1.37, 0.5, 1.0), U2 = simcore::noise::Value(Seed ^ 0x51ull, i * 2.11, 1.5, 1.0);
			const double U3 = simcore::noise::Value(Seed ^ 0xA7ull, i * 0.73, 2.5, 1.0);
			const double Rr = S.radius_m * 0.9 * FMath::Sqrt(U1), A = 2.0 * UE_DOUBLE_PI * U2;
			const double E = S.centre.east_m + Rr * FMath::Sin(A), N = S.centre.north_m + Rr * FMath::Cos(A);
			const double Hb = bBig ? 12.0 + 30.0 * U3 * (1.0 - Rr / S.radius_m) : 6.0 + 4.0 * U3;
			const FVector Size = bBig ? FVector(40.0, 18.0, Hb) : FVector(12.0, 9.0, Hb);
			const double Turn = U3 * 3.0;  // the box's long side, from north
			double Base = 1e18;
			for (const FVector2D& Corner : {FVector2D(0.5, 0.5), FVector2D(0.5, -0.5), FVector2D(-0.5, 0.5), FVector2D(-0.5, -0.5)})
			{
				const double Along = Corner.X * Size.X, Across = Corner.Y * Size.Y;
				const double Ec = E + Along * FMath::Sin(Turn) + Across * FMath::Cos(Turn), Nc = N + Along * FMath::Cos(Turn) - Across * FMath::Sin(Turn);
				Base = FMath::Min(Base, GroundOf(Ec, Nc));
			}
			const FRotator Rot = FRotationMatrix::MakeFromXZ(DirToUnreal(Ae * FMath::Sin(Turn) + An * FMath::Cos(Turn)), Up).Rotator();
			(bBig ? Blocks : Houses).Add(FTransform(Rot, PointOf(E, N, Base + 0.5 * Hb), Size));
		}
	}
	const auto AddInstances = [&](const TCHAR* Name, UStaticMesh* Mesh, const TArray<FTransform>& Xf, const FLinearColor& Colour, bool bShadow)
	{
		if (Xf.Num() == 0)
		{
			return;
		}
		UHierarchicalInstancedStaticMeshComponent* H = NewObject<UHierarchicalInstancedStaticMeshComponent>(this, Name);
		H->SetupAttachment(Root);
		H->SetStaticMesh(Mesh);
		H->SetMaterial(0, ColourMaterial(Colour));
		H->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		H->SetCastShadow(bShadow);
		H->RegisterComponent();
		H->AddInstances(Xf, false, true);
		Parts.Add(H);
		BoxCount += Xf.Num();
	};
	AddInstances(TEXT("Country_Houses"), Cube, Houses, PartColour(simcore::MapPart::House), true);
	AddInstances(TEXT("Country_Blocks"), Cube, Blocks, PartColour(simcore::MapPart::Flats), true);
}

void ASimMapActor::BuildAssets(const FVector& FrameOriginLonLatAlt)
{
	using namespace simcore::airwar;
	const simcore::scenery::ModelLibrary* Lib = FSimBasicModels::Library();
	if (Lib == nullptr)
	{
		return;
	}
	// The running campaign's theatre and where it has its objects now, else the theatre file's.
	const USimAirCampaignSubsystem* AirWar = GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<USimAirCampaignSubsystem>() : nullptr;
	const AirCampaign* C = AirWar != nullptr ? AirWar->GetCampaign() : nullptr;
	static TMap<FString, TSharedPtr<TheatreDef>> Theatres;
	const TheatreDef* Th = C != nullptr ? &C->Data().theatre : nullptr;
	if (Th == nullptr)
	{
		const FString Key = FPaths::Combine(FindDataDirectory(), TheatreFile);
		TSharedPtr<TheatreDef>* Found = Theatres.Find(Key);
		if (Found == nullptr)
		{
			TSharedPtr<TheatreDef> Loaded = MakeShared<TheatreDef>();
			std::string Error;
			if (!LoadTheatreFile(TCHAR_TO_UTF8(*Key), *Loaded, &Error))
			{
				UE_LOG(LogSAM3D, Warning, TEXT("Map: the theatre %s does not load (%s): no assets drawn"), *TheatreFile, UTF8_TO_TCHAR(Error.c_str()));
				Loaded.Reset();
			}
			Found = &Theatres.Add(Key, Loaded);
		}
		Th = Found->Get();
	}
	if (Th == nullptr)
	{
		return;
	}
	const simcore::GeoPoint FrameOrigin = simcore::GeoPoint::FromDegrees(FrameOriginLonLatAlt.Y, FrameOriginLonLatAlt.X, FrameOriginLonLatAlt.Z);
	const simcore::MapFrameLink Link(Th->origin, FrameOrigin);
	const simcore::MapFrameLink ToMap(Map->Def().origin, Th->origin);
	const simcore::MapFrameLink MapLink(Map->Def().origin, FrameOrigin);
	// What the scenario draws itself: its neighbours (ASimScenarioDirector), its own battery and its dummies (entities).
	TSet<FString> Skip;
	const USimWorldSubsystem* Sim = GetWorld() != nullptr ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr;
	const simcore::ScenarioRunner* Runner = Sim != nullptr && Sim->IsScenarioRunning() ? Sim->GetScenarioRunner() : nullptr;
	if (Runner != nullptr)
	{
		for (const simcore::ScenarioNeighbour& Nb : Runner->Neighbours())
		{
			Skip.Add(UTF8_TO_TCHAR(Nb.id.c_str()));
		}
	}
	// A theatre symbol can refer to an existing physical site. Keep the
	// viewpoint, but never overlay the generic scale model on its geometry.
	const auto HasWorks=[this](const simcore::MapPoint& P,bool bStation)
	{
		for (const auto& S:Map->Def().sites)
			if (S.kind==(bStation ? "station" : "factory") &&
				FMath::Square(P.east_m-S.centre.east_m)+FMath::Square(P.north_m-S.centre.north_m)<10000.) return true;
		return false;
	};
	const FLinearColor Wreck(0.07f, 0.07f, 0.06f);
	// One basic model on the ground at (E, N) of the theatre's frame, facing a horizontal direction there: on the ground
	// the sim samples and the map draws (roadmap R5), down the frame's up.
	const FSimSceneryWindow LocalView(GetWorld(), MapLink);
	int32 MissingModels = 0;
	int32 EmptyLayouts = 0;
	auto PlaceModel = [&](const std::string& Model, double E, double N, const simcore::Vec3& Facing, bool bWrecked)
	{
		const simcore::MapPoint Pm = ToMap.FrameToMap(E, N);
		if (!LocalView.Contains(Pm.east_m, Pm.north_m, 10000.)) return ToUnreal(MapLink.GroundPoint(Pm.east_m, Pm.north_m, Map->GroundHeight(Pm.east_m, Pm.north_m)));
		const double H = Map->GroundHeight(Pm.east_m, Pm.north_m);
		simcore::Vec3 Ae, An, Au;
		Link.AxesAt(E, N, Ae, An, Au);
		const simcore::Vec3 Fwd = Ae * Facing.x + An * Facing.y;
		USceneComponent* Holder = NewObject<USceneComponent>(this);
		Holder->SetupAttachment(Root);
		Holder->SetRelativeLocationAndRotation(ToUnreal(MapLink.GroundPoint(Pm.east_m, Pm.north_m, H)),
			FRotationMatrix::MakeFromXZ(DirToUnreal(Fwd), DirToUnreal(Au)).Rotator());
		Holder->RegisterComponent();
		AssetParts.Add(Holder);
		TArray<UStaticMeshComponent*> Built;
		FSimBasicModels::Build(UTF8_TO_TCHAR(Model.c_str()), Holder, &Built, bWrecked ? &Wreck : nullptr);
		for (UStaticMeshComponent* Part : Built)
		{
			AssetParts.Add(Part);
		}
		if (Built.IsEmpty())
		{
			++MissingModels;
		}
		else
		{
			++AssetCount;
		}
		return Holder->GetComponentLocation();
	};
	TArray<FSimViewPlace> Places;  // each object drawn, for the views (F12): the theatre is our own side's
	for (int32 I = 0; I < static_cast<int32>(Th->objects.size()); ++I)
	{
		const TheatreObject& O = Th->objects[static_cast<std::size_t>(I)];
		const simcore::Vec3 Pos = C != nullptr ? C->Truth()[static_cast<std::size_t>(I)].pos : O.pos;
		const double Function = C != nullptr ? C->Truth()[static_cast<std::size_t>(I)].function : 1.0;
		if (O.decoy || Skip.Contains(UTF8_TO_TCHAR(O.id.c_str())))
		{
			continue;
		}
		if (Runner != nullptr && O.player)
		{
			continue;  // the player's own battery: the scenario's vehicles
		}
		const auto Anchor=ToMap.FrameToMap(Pos.x,Pos.y);
		bool bAlreadyDrawn=(O.kind==ObjectKind::RailJunction && HasWorks(Anchor,true)) ||
			(O.kind==ObjectKind::Factory && HasWorks(Anchor,false));
		if (CivilPower && (O.kind==ObjectKind::Substation || O.kind==ObjectKind::PowerPlant) &&
			CivilPower->Grid.Find(O.id)!=simcore::civic::none) bAlreadyDrawn=true;
		if (O.kind==ObjectKind::Bridge)
		{
			for (const auto& Span:Map->Layout().crossings)
				if (FMath::Square(Span.at.east_m-Anchor.east_m)+FMath::Square(Span.at.north_m-Anchor.north_m)<900.)
				{
					// A map loaded into an existing game inherits its broken spans.
					// Later scenario events use the same entry point.
					if (Function<=.05) SetBridgeDestroyed(UTF8_TO_TCHAR(Span.key.c_str()),true);
					bAlreadyDrawn=true;
					break;
				}
		}
		if (bAlreadyDrawn)
		{
			FSimViewPlace Place;
			Place.Name=UTF8_TO_TCHAR(O.name.c_str());
			Place.Location=ToUnreal(MapLink.GroundPoint(Anchor.east_m,Anchor.north_m,Map->GroundHeight(Anchor.east_m,Anchor.north_m)));
			Place.SizeM=60.;
			Places.Add(Place);
			continue;
		}
		const std::vector<std::pair<std::string, simcore::Vec3>> Site = Lib->ObjectLayout(ObjectKindName(O.kind), O.defence.system);
		if (Site.empty())
		{
			++EmptyLayouts;
		}
		FVector First = FVector::ZeroVector;
		for (const std::pair<std::string, simcore::Vec3>& V : Site)
		{
			// Each faces out from its site's centre (launchers round their radar), the centre's north.
			const double Len = V.second.HorizontalLength();
			const simcore::Vec3 Facing = Len > 1.0 ? simcore::Vec3{V.second.x / Len, V.second.y / Len, 0.0} : simcore::Vec3{0.0, 1.0, 0.0};
			const FVector At = PlaceModel(V.first, Pos.x + V.second.x, Pos.y + V.second.y, Facing, Function <= 0.05);
			First = &V == &Site.front() ? At : First;
		}
		if (!Site.empty())
		{
			FSimViewPlace Place;
			Place.Name = UTF8_TO_TCHAR(O.name.c_str());
			Place.Location = First;
			Place.SizeM = 60.0;
			Places.Add(Place);
		}
	}
	UE_LOG(LogSAM3D, Log, TEXT("World art: %d layouts, %d empty layouts, %d models built, %d missing models"),
		Places.Num(), EmptyLayouts, AssetCount, MissingModels);
	if (USimWorldSubsystem* Views = GetWorld() != nullptr ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr)
	{
		Views->SetViewPlaces(TEXT("Map"), MoveTemp(Places));
	}
	// The chain of command's places (roadmap P7): the posts, offices, works and villages that are not theatre objects; and
	// with a campaign running, each post's holder where he is at its hour (the people move with their routines).
	const simcore::command::InfoNet* Net = AirWar != nullptr ? AirWar->GetInfoNet() : nullptr;
	const simcore::command::ChainData* Chain = Net != nullptr ? &Net->Data() : nullptr;
	static TSharedPtr<simcore::command::ChainData> FileChain;
	if (Chain == nullptr)
	{
		if (!FileChain.IsValid())
		{
			FileChain = MakeShared<simcore::command::ChainData>();
			std::string Error;
			if (!simcore::command::LoadChainData(TCHAR_TO_UTF8(*FindDataDirectory()), "command/chain_pannonia.json", *FileChain, &Error))
			{
				UE_LOG(LogSAM3D, Warning, TEXT("Map: the chain of command does not load (%s): its places not drawn"), UTF8_TO_TCHAR(Error.c_str()));
			}
		}
		Chain = FileChain->places.empty() ? nullptr : FileChain.Get();
	}
	if (Chain != nullptr)
	{
		std::vector<simcore::command::DistrictPiece> Pieces = simcore::command::DistrictPlaces(*Chain, *Lib);
		if (Net != nullptr)
		{
			const std::vector<simcore::command::DistrictPiece> People = simcore::command::DistrictPeople(*Net, Net->Now());
			Pieces.insert(Pieces.end(), People.begin(), People.end());
		}
		for (const simcore::command::DistrictPiece& P : Pieces)
		{
			if (P.position.empty() && (P.model=="hall" || P.model=="station_building" || P.model=="shed" || P.model=="chimney") &&
				HasWorks(ToMap.FrameToMap(P.pos.x,P.pos.y),P.model=="station_building" || P.model=="shed")) continue;
			PlaceModel(P.model, P.pos.x, P.pos.y, P.facing, false);
		}
	}
}
