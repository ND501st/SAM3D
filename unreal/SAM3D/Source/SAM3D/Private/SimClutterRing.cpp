#include "SimClutterRing.h"

#include "Async/Async.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "SAM3D.h"
#include "SimCoreIncludes.h"
#include "SimMapAssets.h"
#include "SimPannonia.h"
#include "SimVegetation.h"
#include "simcore/scenery/town_trees.hpp"
#include "simcore/scenery/stream_surface.hpp"
#include "SimWorldSubsystem.h"
#include "simcore/scenery/clutter.hpp"

struct FSimShore
{
	// Sample both edges of the same triangles that carry the bank material.
	// Index them in 128 m squares so the moving ring only visits nearby banks.
	struct FPanel
	{
		FVector3f A[3], B[3]; // toe, bench and upper edge in map metres
		bool bLeft;
		bool bReeds;
	};
	TMap<FIntPoint,TArray<FPanel>> Cells;
	static int32 Cell(double X) { return FMath::FloorToInt(X / 128.); }
};

namespace
{
	// Over this height above the ground the ring is empty: a plant a hand high is nothing from a hundred metres up.
	constexpr double MaxCameraHeightM = 150.0;
}

USimClutterRing::USimClutterRing()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

bool USimClutterRing::Init(const std::shared_ptr<const simcore::MapData>& InMap, const std::shared_ptr<const simcore::MapFrameLink>& InLink,
	const std::shared_ptr<const simcore::scenery::CoverRaster>& InCover, const std::shared_ptr<const simcore::scenery::DressingRules>& InDressing,
	const std::shared_ptr<const simcore::scenery::GroundLayerRules>& InLayers, const std::shared_ptr<const simcore::scenery::ClutterRules>& InRules,
	int32 InDay, UMaterialInterface* SwardOverride)
{
	Map = InMap;
	Link = InLink;
	Cover = InCover;
	Dressing = InDressing;
	Layers = InLayers;
	Rules = InRules;
	Day = InDay;
	// Only one worker can be pending. Keep its window alive through teardown.
	if (!FParse::Param(FCommandLine::Get(), TEXT("SimColdClutter")))
		Window = std::make_shared<simcore::scenery::ClutterWindow>();
	if (!Map || !Link || !Cover || !Dressing || !Layers || !Rules)
	{
		return false;
	}
	// The base cover predates the offline parcels. Keep pavement and berths
	// free of grass, including around the edges of the market and café.
	const auto* Plan=SimPannonia::Resolve(Map);
	auto Mask=std::make_shared<simcore::mapgeo::SegmentIndex>(56.);
	if (Plan)
	{
		simcore::scenery::ReserveDevelopedGround(*Mask,Plan,simcore::scenery::ServiceDrives(*Map,Plan),false);
		for (const auto& Q:Plan->quays) Mask->Add({Q.Point(-56,-10),Q.Point(56,-10)},12.);
	}
	// The cover raster can label an entire channel as reed bed. Exclude
	// the deep centre, retaining a narrow fringe in the shallows. Pond
	// plants already have their own separate shoreline mask.
	for (const auto& Stream:Map->Layout().strips)
	{
		const bool bRiver=Stream.surface==simcore::MapSurface::Water;
		if (bRiver && (Stream.width_m<4. || Stream.id.rfind("pond_",0)==0)) continue;
		std::vector<simcore::MapPoint> Line;
		Line.reserve(Stream.points.size());
		for (const auto& P:Stream.points) Line.push_back({P.x,P.y});
		Mask->Add(Line,.5*Stream.width_m+(bRiver ? -1.45 : .45));
	}
	Paving=Mask;
	// The ground below a rendered bank can be below the water. Keep the
	// visible triangles so grass and reeds follow the slope at river bends.
	auto Beds=std::make_shared<FSimShore>();
	simcore::scenery::ChannelMouths Mouths;
	for (const auto& S:Map->Layout().strips) Mouths.Add(S);
	int32 NumBeds=0;
	for (const auto& Stream:Map->Layout().strips)
	{
		if (Stream.surface!=simcore::MapSurface::Water || Stream.width_m<7. ||
			Stream.id.rfind("pond_",0)==0) continue;
		simcore::scenery::ReachRow Previous{};
		simcore::scenery::SampleReach(simcore::scenery::StreamSurface(Stream),false,
			[&](double E,double N){return Map->GroundHeight(E,N);},
			[](double,double){return false;},[&](const simcore::scenery::ReachRow& Row)
			{
				if (!Row.margins) return;
				if (Previous.margins) for (bool bLeft:{false,true})
				{
					const auto* From=bLeft ? Previous.left : Previous.right;
					const auto* To=bLeft ? Row.left : Row.right;
					const auto& Lip=To[1];
					if (From[1].response>.88 || Lip.response>.88 || Mask->Near(Lip.east_m,Lip.north_m,.5)) continue;
					const auto Point=[](const simcore::scenery::ReachVertex& V)
					{
						return FVector3f(float(V.east_m),float(V.north_m),float(V.level_m));
					};
					const auto Key=FIntPoint(FSimShore::Cell(Lip.east_m),FSimShore::Cell(Lip.north_m));
					auto& Panel=Beds->Cells.FindOrAdd(Key).AddDefaulted_GetRef();
					for (int32 I=0;I<3;++I)
					{
						Panel.A[I]=Point(From[bLeft ? 2-I : I]);
						Panel.B[I]=Point(To[bLeft ? 2-I : I]);
					}
					Panel.bLeft=bLeft;
					Panel.bReeds=Lip.response<.78 && Panel.B[1].Z-Panel.B[0].Z<1.6f;
					++NumBeds;
				}
				Previous=Row;
			},&Mouths);
	}
	Shore=Beds;
	UE_LOG(LogSAM3D,Log,TEXT("Clutter: %d riparian bank panels"),NumBeds);
	// The clutter material: the vertex colours times each instance's brightness (tools/ue_build_tree_material.py). Without
	// it the plain vertex colour material draws them, every plant of a kind the same.
	UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/SAM3D/Map/M_SimMapClutter.M_SimMapClutter"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	bTinted = Material != nullptr;
	const simcore::scenery::AssetRegister* Reg = FSimMapAssets::Register();
	if (Material == nullptr)
	{
		Material = FSimMapAssets::Material();
		UE_LOG(LogSAM3D, Log, TEXT("Clutter: no M_SimMapClutter (tools/ue_build_tree_material.py): every plant of a kind the same brightness"));
	}
	UMaterialInterface* Sward = SimVegetation::Enabled() ? LoadObject<UMaterialInterface>(nullptr,
		TEXT("/Game/SAM3D/Map/M_PannoniaSward.M_PannoniaSward"), nullptr, LOAD_Quiet | LOAD_NoWarn) : nullptr;
	if (Sward) bTinted = true;
	for (const std::string& PartStd : Rules->parts)
	{
		const FString Part = UTF8_TO_TCHAR(PartStd.c_str());
		FTransform Fix = FTransform::Identity;
		// The flowering form precedes the first dry sunflower parcels.
		const bool bBloom = InDay >= 157 && InDay < 210 && Part.StartsWith(TEXT("clutter_sunflower"));
		const bool bLiving = !Part.Contains(TEXT("straw")) && !Part.Contains(TEXT("stalk")) &&
			!Part.Contains(TEXT("swath")) && !Part.Contains(TEXT("litter"));
		UMaterialInterface* PlantMat = bLiving && Sward ? Sward : Material;
		UStaticMesh* Mesh = SimVegetation::Mesh(bBloom ? Part + TEXT("_bloom") : Part, PlantMat);
		const bool bBotanical = Mesh != nullptr;
		if (!Mesh) Mesh = FSimMapAssets::MeshFor(Part, 0, Fix);
		UInstancedStaticMeshComponent* Ism = NewObject<UInstancedStaticMeshComponent>(GetOwner(), FName(*FString::Printf(TEXT("Clutter_%s"), *Part)));
		Ism->SetupAttachment(this);
		Ism->SetStaticMesh(Mesh);
		// A registered model (a card with its alpha texture) keeps its own materials, which read each plant's brightness
		// from the instance's custom data (M_SimFoliage); a procedural part wears the vertex-colour clutter material.
		const bool bReal = !bBotanical && Reg != nullptr && Reg->AssetFor(PartStd, 0) != nullptr;
		if (bBotanical && Sward && PlantMat == Sward)
		{
			Ism->SetMaterial(0, SwardOverride ? SwardOverride : Sward);
			Ism->bEvaluateWorldPositionOffset = true;
			Ism->SetWorldPositionOffsetDisableDistance(SimVegetation::IsStandingCrop(Part) ? 11000 : 3600);
		}
		else if (Material != nullptr && !bReal)
		{
			Ism->SetMaterial(0, Material);
		}
		Ism->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Ism->SetCastShadow(false);
		// The ring is redrawn as the camera moves. Capturing thousands of
		// ankle-high cards into the Lumen surface cache can swamp a frame.
		Ism->SetAffectDistanceFieldLighting(false);
		Ism->SetAffectDynamicIndirectLighting(false);
		Ism->SetVisibleInRayTracing(false);
		// Only a few pixels high at a distance. The ground takes over.
		const double MaxM = Part == TEXT("clutter_litter") ? 26. : Part == TEXT("clutter_herb") ? 47. :
			Part == TEXT("clutter_fern") ? 55. : Rules->ring_m + 5.;
		Ism->SetCullDistances(0, static_cast<int32>(MaxM * 100.));
		Ism->NumCustomDataFloats = 3;  // each plant's brightness, read by M_SimMapClutter or M_SimFoliage
		Ism->RegisterComponent();
		Parts.Add(Ism);
		Fixes.Add(Fix);
		if (bReal)
		{
			bTinted = true;
		}
	}
	SetComponentTickEnabled(true);
	UE_LOG(LogSAM3D, Log, TEXT("Clutter: a ring of %.0f m, %d parts, the colours of day %d"), Rules->ring_m, Parts.Num(), Day);
	return Parts.Num() > 0;
}

void USimClutterRing::OnComponentDestroyed(bool bDestroyingHierarchy)
{
	for (UInstancedStaticMeshComponent* P : Parts)
	{
		if (P != nullptr)
		{
			P->DestroyComponent();
		}
	}
	Parts.Reset();
	Super::OnComponentDestroyed(bDestroyingHierarchy);
}

void USimClutterRing::EmptyRing()
{
	for (UInstancedStaticMeshComponent* P : Parts)
	{
		if (P != nullptr)
		{
			P->ClearInstances();
		}
	}
	LastCount = 0;
	// A build under way was for the ring just emptied: dropped when it lands.
	++Generation;
}

USimClutterRing::FSurface USimClutterRing::SoundSurface(double East, double North) const
{
	using ECover = simcore::scenery::Cover;
	const auto C = Cover ? Cover->At(East, North) : ECover::Field;
	const bool bWater = C == ECover::Water || (Map && Map->WaterAt(East, North));
	const bool bHard = !bWater && (C == ECover::Road || (Paving && Paving->Near(East, North, .15)));
	return {C == ECover::Forest, bWater, bHard};
}

void USimClutterRing::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Map || !Link || Parts.Num() == 0 || GetWorld() == nullptr)
	{
		return;
	}
	// A finished build swaps in (unless the ring was emptied since it started).
	if (Pending.IsValid() && Pending.IsReady())
	{
		const TSharedPtr<FSimClutterBuild> Done = Pending.Get();
		Pending = TFuture<TSharedPtr<FSimClutterBuild>>();
		if (Done.IsValid() && Done->Generation == Generation)
		{
			Apply(*Done);
		}
	}
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(GetWorld(), 0);
	if (Camera == nullptr)
	{
		return;
	}
	const FVector Eye = Camera->GetCameraLocation();
	const simcore::Vec3 P = USimWorldSubsystem::UnrealToEnu(Eye);
	const simcore::MapPoint Mp = Link->FrameToMap(P.x, P.y);
	// Over the map's own ground only, and low over it.
	const double Ground = Link->GroundPoint(Mp.east_m, Mp.north_m, Map->GroundHeight(Mp.east_m, Mp.north_m)).z;
	if (!Cover->GridAt(Mp.east_m, Mp.north_m) || P.z - Ground > MaxCameraHeightM)
	{
		if (bBuilt || Pending.IsValid())
		{
			EmptyRing();
			bBuilt = false;
		}
		return;
	}
	// Clearing turf invalidates the ring even when the crew stays at the cut.
	if (auto* WorldSim = GetWorld()->GetSubsystem<USimWorldSubsystem>())
	{
		const auto* Runner = WorldSim->GetScenarioRunner();
		const auto* Site = Runner ? &Runner->Party().site : nullptr;
		FVector Cut = Site && Site->marked && Site->dig_s >= 120. ?
			USimWorldSubsystem::EnuToUnreal(Site->Point(1)) : FVector::ZeroVector;
		// LastCut is only a change key. Each newly opened vehicle lane
		// invalidates the vegetation once, including under a stationary camera.
		if (Runner)
		{
			const auto& Sites=Runner->LocalPositions();
			if (Sites.farm.active) Cut.Z+=.25;
			for (const auto& Stand:Sites.stands) if (Stand.Depth()>0.) Cut.Z+=1.;
		}
		if (Cut != LastCut)
		{
			LastCut = Cut;
			bBuilt = false;
		}
	}
	// One build at a time; the ring drawn stays until the next lands.
	if (Pending.IsValid())
	{
		return;
	}
	if (bBuilt && FMath::Square(Mp.east_m - LastEast) + FMath::Square(Mp.north_m - LastNorth) < FMath::Square(Rules->rebuild_m))
	{
		return;
	}
	Rebuild(Mp.east_m, Mp.north_m);
}

void USimClutterRing::Rebuild(double MapEast, double MapNorth)
{
	// Everything the worker reads is the map's immutable data (held by the lambda, so it outlives the component) and
	// copies; nothing of the component is touched off the game thread.
	LastEast = MapEast;
	LastNorth = MapNorth;
	const int32 NumParts = Parts.Num();
	const TArray<FTransform> PartFixes = Fixes;
	const bool bWithData = bTinted;
	const int32 Gen = Generation;
	Pending = Async(EAsyncExecution::ThreadPool,
		[MapP = Map, LinkP = Link, HardP = Paving, Banks = Shore, CoverP = Cover, DressingP = Dressing, LayersP = Layers, RulesP = Rules, D = Day, MapEast, MapNorth, NumParts, PartFixes,
			bWithData, Gen, Cache = Window, Queued = FPlatformTime::Seconds()]() -> TSharedPtr<FSimClutterBuild>
		{
			const double T0 = FPlatformTime::Seconds();
			TSharedPtr<FSimClutterBuild> B = MakeShared<FSimClutterBuild>();
			B->East = MapEast;
			B->North = MapNorth;
			B->Generation = Gen;
			std::vector<simcore::scenery::ClutterPlant> Plants;
			B->QueueMs = (T0 - Queued) * 1000.;
			Plants.reserve(32768);
			simcore::scenery::ClutterAround(*RulesP, *CoverP, *DressingP, *LayersP, D, MapEast, MapNorth, Plants, Cache.get());
			B->RecipeMs = (FPlatformTime::Seconds() - T0) * 1000.;
			if (Cache)
			{
				B->Reused = static_cast<int32>(Cache->hits);
				B->Generated = static_cast<int32>(Cache->misses);
				B->CacheBytes = static_cast<int32>(Cache->Bytes());
			}
			B->Xf.SetNum(NumParts);
			B->Data.SetNum(NumParts);
			const int32 Litter = static_cast<int32>(std::find(RulesP->parts.begin(), RulesP->parts.end(),
				"clutter_litter") - RulesP->parts.begin());
			for (const simcore::scenery::ClutterPlant& Plant : Plants)
			{
				// The part the plant drew among its kind's variants.
				const int32 Part = Plant.part;
				if (Part < 0 || Part >= NumParts)
				{
					continue;
				}
				if (HardP && HardP->Near(Plant.east_m,Plant.north_m,.28)) continue;
				// Very low litter and straw would be buried by the old 2 cm root offset.
				const double Embed = FMath::Min(.02, .095 * Plant.height_m);
				const double H = MapP->GroundHeight(Plant.east_m, Plant.north_m);
				const FVector At = USimWorldSubsystem::EnuToUnreal(LinkP->GroundPoint(Plant.east_m, Plant.north_m, H - Embed));
				FRotator Rotation(0.0, FMath::RadiansToDegrees(Plant.yaw_rad), 0.0);
				if (Part == Litter)
				{
					// Thin leaves otherwise disappear into one side of the slope
					// and float on the other. Living stems stay upright.
					const double E = Plant.east_m, N = Plant.north_m;
					const double North = MapP->GroundHeight(E, N + .5) - MapP->GroundHeight(E, N - .5);
					const double East = MapP->GroundHeight(E + .5, N) - MapP->GroundHeight(E - .5, N);
					const auto Normal = FVector(-North, -East, 1.).GetSafeNormal();
					Rotation = FRotationMatrix::MakeFromZX(Normal, Rotation.Vector()).Rotator();
				}
				const FTransform T(Rotation, At, FVector(Plant.width_m, Plant.width_m, Plant.height_m));
				B->Xf[Part].Add(PartFixes[Part] * T);
				if (bWithData)
				{
					// Its brightness times its colour (A.3.40: the kind's tints), read by M_SimMapClutter or M_SimFoliage.
					for (int32 Channel = 0; Channel < 3; ++Channel)
						B->Data[Part].Add(float(Plant.brightness * Plant.tint[Channel]));
				}
			}
			const auto PartFor=[&](const char* Name)
			{
				return static_cast<int32>(std::find(RulesP->parts.begin(),RulesP->parts.end(),Name)-RulesP->parts.begin());
			};
			const int32 Reed=PartFor("clutter_reed"),Grass=PartFor("clutter_grass"),GrassB=PartFor("clutter_grass_b");
			const double Reach=RulesP->ring_m+32.;
			if (Banks) for (int32 X=FSimShore::Cell(MapEast-Reach);X<=FSimShore::Cell(MapEast+Reach);++X)
			for (int32 Y=FSimShore::Cell(MapNorth-Reach);Y<=FSimShore::Cell(MapNorth+Reach);++Y)
			{
				const auto* Local=Banks->Cells.Find(FIntPoint(X,Y));
				if (!Local) continue;
				for (const auto& Panel:*Local)
				{
					const auto& A=Panel.A;
					const auto& V=Panel.B;
					if (FMath::Square(MapEast-V[1].X)+FMath::Square(MapNorth-V[1].Y)>Reach*Reach) continue;
					const float Span=FVector3f::Dist(A[1],V[1]);
					if (Span<.1f || Span>28.f) continue;
					FRandomStream Rng(HashCombine(GetTypeHash(V[1].X),GetTypeHash(V[1].Y)));
					// Wider reaches have a band of sedges behind the first reed belt.
					// Bound the work by the actual width and soften the bank in patches.
					const float Width=FVector3f::Dist(V[0],V[2]);
					// A dry apron needs a continuous root mat on the slope
					// even if the coarse land-cover cell is a harvested field.
					const bool bLevee=V[1].Z-V[2].Z>.55f && A[1].Z-A[2].Z>.55f;
					const int32 Trials=FMath::CeilToInt(Span*FMath::Clamp(Width*(bLevee?3.7f:2.8f),11.f,bLevee?49.f:27.f));
					for (int32 J=0;J<Trials;++J)
					{
						const bool bReed=Panel.bReeds && Rng.FRand()<(bLevee?.22f:.35f);
						const int32 Part=bReed ? Reed : (Rng.FRand()<.5f ? Grass : GrassB);
						if (Part>=NumParts) continue;
						const float Depth=bReed ? Rng.FRandRange(.04f,.69f) : Rng.FRandRange(.54f,2.f);
						const int32 K=Depth>=1.f ? 1 : 0;
						const float T=Depth-K;
						const float U=Rng.FRand();
						// The mesh diagonal is reversed on the left bank.
						const int32 L=Panel.bLeft ? K+1 : K,R=Panel.bLeft ? K : K+1;
						const float W=Panel.bLeft ? 1.f-T : T;
						const FVector3f P=U+W<1.f ? A[L]+U*(V[L]-A[L])+W*(A[R]-A[L])
							: V[R]+(1.f-U)*(A[R]-V[R])+(1.f-W)*(V[L]-V[R]);
						const double E=P.X,N=P.Y;
						const double Density=simcore::noise::Value(bReed ? 698 : 813,E,N,bReed ? 10. : 3.6);
						if (Density<(bReed ? .48 : bLevee ? .23 : .34) || HardP->Near(E,N,.35) || MapP->ObstacleHeightWithin(E,N,1.)>0) continue;
						const double H=FMath::Max(double(P.Z),MapP->GroundHeight(E,N))-(bReed ? .13 : .055);
						const FVector At=USimWorldSubsystem::EnuToUnreal(LinkP->GroundPoint(E,N,H));
						const double Size=Rng.FRandRange(.57f,1.1f)*(!bReed && bLevee ? 1.22 : 1.);
						const FTransform Tm(FRotator(0.,Rng.FRand()*360.,0.),At,FVector(Size,Size,Size*(bReed ? 2.56 : .61)));
						B->Xf[Part].Add(PartFixes[Part]*Tm);
						// Damp greens near the reeds give way to straw on the
						// drier slope. Match coherent patches across panel seams.
						const float Dry=FMath::Clamp((Depth-.76f)*.57f+.46f*(1.f-float(Density)),0.f,1.f);
						const FVector3f Tint=bReed ? FVector3f(.84f,.69f,.4f)
							: FMath::Lerp(FVector3f(.18f,.37f,.14f),FVector3f(.49f,.51f,.30f),Dry);
						if (bWithData)
						{
							const FVector3f C = Tint*Rng.FRandRange(.69f,1.07f);
							B->Data[Part].Append({C.X, C.Y, C.Z});
						}
					}
				}
			}
			B->Count=0;
			for (const auto& Set:B->Xf) B->Count+=Set.Num();
			B->Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
			return B;
		});
}

void USimClutterRing::Apply(const FSimClutterBuild& Build)
{
	const double T0 = FPlatformTime::Seconds();
	const TArray<TArray<FTransform>>& Xf = Build.Xf;
	const TArray<TArray<float>>& Data = Build.Data;
	const auto* WorldSim = GetWorld()->GetSubsystem<USimWorldSubsystem>();
	const auto* Runner = WorldSim ? WorldSim->GetScenarioRunner() : nullptr;
	const auto* Site = Runner ? &Runner->Party().site : nullptr;
	const bool bPersonnel=Site && Site->marked && Site->dig_s>=120.;
	struct FOpening { simcore::VehiclePose Centre; double HalfWidth,HalfLength; };
	TArray<FOpening> Openings;
	if (Runner)
	{
		const auto& Sites=Runner->LocalPositions();
		const auto Centre=Link->GroundPoint(Build.East,Build.North,0.);
		if (Sites.farm.Near(Centre,Rules->ring_m+50.))
		{
			Openings.Add(FOpening{simcore::Farmstead::Barn(),5.7,12.});
			Openings.Add(FOpening{simcore::Farmstead::House(),4.1,5.});
		}
		for (const auto& Stand:Sites.stands)
			if (Stand.Depth()>0. && (Stand.point-Centre).HorizontalLength()<Rules->ring_m+30.)
				Openings.Add(FOpening{Stand.Frame(),7.7,16.4});
	}
	for (int32 K = 0; K < Parts.Num() && K < Xf.Num(); ++K)
	{
		UInstancedStaticMeshComponent* Ism = Parts[K];
		if (Ism == nullptr)
		{
			continue;
		}
		if (Ism->GetInstanceCount() != 0) Ism->ClearInstances();
		if (Xf[K].Num() == 0)
		{
			continue;
		}
		if (bPersonnel || !Openings.IsEmpty())
		{
			TArray<FTransform> Outside;
			TArray<float> Colour;
			const bool bCustom = bTinted && K < Data.Num() && Data[K].Num() == Xf[K].Num()*3;
			for (int32 I=0; I<Xf[K].Num(); ++I)
			{
				const auto Point=USimWorldSubsystem::UnrealToEnu(Xf[K][I].GetLocation());
				if (bPersonnel)
				{
					const auto Local=Site->frame.ToBody(Point);
					if (FMath::Abs(Local.x)<2.1 && Local.y>3.9 && Local.y<11.4) continue;
				}
				bool bInside=false;
				for (const auto& Area:Openings)
				{
					if (FMath::Abs(Point.x-Area.Centre.origin.x)>19. || FMath::Abs(Point.y-Area.Centre.origin.y)>19.) continue;
					const auto Q=Area.Centre.ToBody(Point);
					if (FMath::Abs(Q.x)<Area.HalfWidth && FMath::Abs(Q.y)<Area.HalfLength) { bInside=true; break; }
				}
				if (bInside) continue;
				Outside.Add(Xf[K][I]);
				if (bCustom) Colour.Append(Data[K].GetData()+I*3,3);
			}
			if (!Outside.IsEmpty())
			{
				Ism->AddInstances(Outside,false,true,false);
				if (bCustom) Ism->SetCustomData(0,Outside.Num()-1,TConstArrayView<float>(Colour),true);
			}
			continue;
		}
		Ism->PreAllocateInstancesMemory(Xf[K].Num());
		Ism->AddInstances(Xf[K], false, true, false);
		if (bTinted && K < Data.Num() && ensure(Data[K].Num() == 3 * Xf[K].Num()))
		{
			// UE 5.8's last index is inclusive.
			const TConstArrayView<float> Colours(Data[K]);
			if (!Ism->SetCustomData(0, Xf[K].Num() - 1, Colours, false))
			{
				for (int32 I = 0; I < Xf[K].Num(); ++I)
					Ism->SetCustomData(I, Colours.Slice(3 * I, 3), false);
			}
			Ism->MarkRenderStateDirty();
		}
	}
	bBuilt = true;
	LastEast = Build.East;
	LastNorth = Build.North;
	LastCount = Build.Count;
	Upload = {Upload.Number + 1, LastCount, Build.Ms, (FPlatformTime::Seconds() - T0) * 1000., Build.QueueMs, Build.RecipeMs,
		Build.Reused, Build.Generated, Build.CacheBytes, Build.East, Build.North};
	UE_LOG(LogSAM3D, Verbose, TEXT("Clutter: %d plants round (%.0f, %.0f), scattered in %.1f ms on a worker, swapped in in %.1f ms"), LastCount, Build.East,
		Build.North, Build.Ms, (FPlatformTime::Seconds() - T0) * 1000.0);
}
