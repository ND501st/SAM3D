#include "SimCivicPower.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicsEngine/BodySetup.h"
#include "SimMapActor.h"
#include "SimPannonia.h"
#include "SimWorldSubsystem.h"
#include "SimMapAssets.h"
#include "SimRuntimeMesh.h"
#include "SimAirCampaignSubsystem.h"
#include "SAM3D.h"
#include "simcore/scenery/electric_works.hpp"

namespace
{
	UStaticMesh* CivicMesh(simcore::civic::Fixture Type)
	{
		static TMap<int32,UStaticMesh*> Cache;
		const int32 Key = static_cast<int32>(Type);
		if (auto** Loaded=Cache.Find(Key)) return *Loaded;
		auto Model=simcore::civic::MakeFixture(Type,true);
		TArray<simcore::scenery::TriMesh> Geometry;
		Geometry.Add(MoveTemp(Model.mesh));
		Geometry.Add(simcore::civic::MakeFixture(Type,false).mesh);
		const float Thresholds[]={1.f,.057f};
		UStaticMesh* Mesh=FSimRuntimeMesh::Build(Geometry,FString::Printf(TEXT("CivicWorks_%d"),Key),
			FSimMapAssets::Material(),MakeArrayView(Thresholds));
		if (!Mesh) return nullptr;
		if (!Model.collision.empty())
		{
			Mesh->CreateBodySetup();
			auto* Body=Mesh->GetBodySetup();
			for (const auto& H:Model.collision)
			{
				FKBoxElem Box;
				Box.Center=FVector(H.at.x,H.at.y,H.at.z)*100.;
				Box.X=static_cast<float>(H.size.x*100.);
				Box.Y=static_cast<float>(H.size.y*100.);
				Box.Z=static_cast<float>(H.size.z*100.);
				Body->AggGeom.BoxElems.Add(Box);
			}
			Body->CollisionTraceFlag=CTF_UseSimpleAsComplex;
			Body->CreatePhysicsMeshes();
		}
		Cache.Add(Key,Mesh);
		return Mesh;
	}
}

void FSimCivicPower::Bind(FGroup* Group,const TArray<const FItem*>& Ordered,const TArray<FTransform>& Transforms)
{
	if (!Group || Ordered.IsEmpty() || Ordered.Num()!=Transforms.Num()) return;
	const auto& Code=Ordered[0]->key;
	const bool bLamp=simcore::civic::Lamp(Code);
	const bool bPole=Code=="P054";
	if (!bLamp && !bPole && Code.front()!='B') return;
	auto& Batch=Batches.FindOrAdd(Group);
	if (Windows && !bPole)
	{
		Group->SetMaterial(0,Windows);
		Group->NumCustomDataFloats=1;
	}
	for (int32 I=0;I<Ordered.Num();++I)
	{
		const FId Id=Grid.Connection(simcore::civic::Address(*Ordered[I]));
		if (Id==simcore::civic::none) ++Missing;
		Batch.Circuit.Add(Id);
		if (bPole) continue;
		++AddressCount;
		const float Warmth=.64f+.56f*float((Id*6173u)%997u)/997.f;
		Batch.Brightness.Add(bLamp ? -1.f : Warmth);
		Batch.Energized.Add(2);
		if (bLamp)
		{
			// Packed model local centimetres, at the optical centre.
			const double Z=Code=="P041" ? 368. : Code=="P042" ? 604. : Code=="P043" ? 395. :
				Code=="P044" ? 684. : Code=="P045" ? 417. : Code=="P046" ? 383. : Code=="P047" ? 294. :
				Code=="P048" ? 362. : Code=="P049" ? 90. : 209.;
			const double X=Code=="P044" ? 200. : Code=="P043" ? 109. : 0.;
			const double Y=(Code=="P045" || Code=="P050") ? 14. : 0.;
			const float Intensity=Code=="P049" ? 175.f : Code=="P050" ? 640.f : Code=="P045" ? 2800.f : 1800.f;
			Lamps.Add({Transforms[I].TransformPosition(FVector(X,Y,Z)),Id,Intensity});
		}
	}
}

void FSimCivicPower::Install(ASimMapActor& Owner,const simcore::MapData& Map,const simcore::MapFrameLink& Link,
	bool bCollision,TArray<TObjectPtr<FGroup>>& Parts,TArray<TObjectPtr<USceneComponent>>& Extras)
{
	using simcore::civic::Fixture;
	using simcore::civic::Kind;
	using simcore::MapPoint;
	struct FSet { TArray<FTransform> Poses; TArray<FId> Nodes; };
	TMap<Fixture,FSet> ByType;
	const auto ToWorld=[&](MapPoint P,double Up=0.)
	{
		return USimWorldSubsystem::EnuToUnreal(Link.GroundPoint(P.east_m,P.north_m,Map.GroundHeight(P.east_m,P.north_m)+Up));
	};
	const auto Model=[&](Fixture Type,FId Node,MapPoint P,double Heading)
	{
		simcore::Vec3 E,N,U;
		Link.AxesAt(P.east_m,P.north_m,E,N,U);
		const auto Forward=E*FMath::Sin(Heading)+N*FMath::Cos(Heading);
		const auto Rot=FRotationMatrix::MakeFromXZ(FVector(Forward.y,Forward.x,Forward.z),FVector(U.y,U.x,U.z)).ToQuat();
		auto& Set=ByType.FindOrAdd(Type);
		Set.Poses.Emplace(Rot,ToWorld(P));
		Set.Nodes.Add(Node);
		return Set.Poses.Last();
	};
	// Most local feeders are buried. A cabinet at the first suitable
	// freestanding transformer represents the settlement's switching point.
	TSet<FId> Cabinets;
	for (auto Id:Grid.transformers)
	{
		const auto& T=Grid.nodes[Id];
		if (T.existing) continue;
		const double Heading=(Id%4)*UE_DOUBLE_HALF_PI;
		Model((Id%4==0) ? Fixture::Brick : Fixture::Kiosk,Id,T.at,Heading);
		if (!Cabinets.Contains(T.input))
		{
			Model(Fixture::Feeder,T.input,{T.at.east_m+2.75*FMath::Sin(Heading),T.at.north_m+2.75*FMath::Cos(Heading)},Heading);
			Cabinets.Add(T.input);
		}
		++Kiosks;
	}
	for (const auto& Group:{&Grid.stations,&Grid.sources}) for (auto Id:*Group)
	{
		const auto& S=Grid.nodes[Id];
		bool bExisting=false;
		for (const auto& Site:Map.Def().sites) if (Site.id==S.key) { bExisting=true; break; }
		const auto At=[&](double X,double Y){return MapPoint{S.at.east_m+X,S.at.north_m+Y};};
		if (S.kind==Kind::Station && !bExisting)
		{
			Model(Fixture::Kiosk,Id,At(0,0),0);
			for (int32 J=-1;J<=1;++J) Model(Fixture::Yard,Id,At(J*9.,13.),UE_DOUBLE_HALF_PI);
		}
		else
		{
			// Preserve existing production buildings and dam. Put the new
			// plant room on surveyed land outside their standing footprint.
			for (int32 J=0;J<40;++J)
			{
				const double Radius=J<20 ? 85. : 165.;
				const auto P=At(Radius*FMath::Cos(J*2.4),Radius*FMath::Sin(J*2.4));
				if (Map.WaterAt(P.east_m,P.north_m) || Map.ObstacleHeightWithin(P.east_m,P.north_m,12.)>0) continue;
				if (FMath::Abs(Map.GroundHeight(P.east_m+4.,P.north_m)-Map.GroundHeight(P.east_m-4.,P.north_m))>1.) continue;
				Model(Fixture::Yard,Id,P,0);
				if (!bExisting && S.kind==Kind::Thermal)
				{
					Model(Fixture::Hall,Id,S.at,0);
					Model(Fixture::Hall,Id,At(29,0),0);
				}
				break;
			}
		}
	}
	// Overhead regional runs. Move supports off roads, buildings, deep
	// water and steep ground. Treat failed surveys as buried sections.
	simcore::mapgeo::SegmentIndex KeepClear(160.);
	for (const auto& Strip:Map.Layout().strips)
	{
		std::vector<MapPoint> Points;
		for (const auto& V:Strip.points) Points.push_back({V.x,V.y});
		KeepClear.Add(Points,Strip.width_m*.5);
	}
	simcore::mapgeo::Occupancy Taken(60.);
	for (auto Id:Grid.transformers)
	{
		const auto& T=Grid.nodes[Id];
		Taken.Take(T.at.east_m,T.at.north_m,8.);
	}
	for (auto Id:Grid.lines)
	{
		const auto& Line=Grid.nodes[Id];
		const auto A=Grid.nodes[Line.input].at,B=Line.at;
		const double Length=simcore::civic::Distance(A,B);
		if (Length<450.) continue;
		const double Heading=FMath::Atan2(B.east_m-A.east_m,B.north_m-A.north_m);
		const int32 Count=FMath::CeilToInt(Length/215.);
		bool bPrevious=false;
		MapPoint Last{};
		FTransform PreviousPylon=FTransform::Identity;
		for (int32 J=1;J<Count;++J)
		{
			const double T=double(J)/Count;
			bool bPlaced=false;
			for (double Shift:{0.,16.,-16.,36.,-36.,65.,-65.})
			{
				const double E=FMath::Lerp(A.east_m,B.east_m,T)+Shift*FMath::Cos(Heading);
				const double N=FMath::Lerp(A.north_m,B.north_m,T)-Shift*FMath::Sin(Heading);
				if (KeepClear.Near(E,N,11.) || !Taken.Free(E,N,12.) || Map.WaterAt(E,N) || Map.ObstacleHeightWithin(E,N,17.)>0) continue;
				const double H=Map.GroundHeight(E,N);
				bool bFlat=true;
				for (double X:{-3.,3.}) for (double Y:{-3.,3.})
					if (FMath::Abs(Map.GroundHeight(E+X,N+Y)-H)>.72) bFlat=false;
				if (!bFlat) continue;
				const MapPoint P{E,N};
				Taken.Take(E,N,10.);
				const FTransform Pylon=Model(Fixture::Pylon,Id,P,Heading);
				++LineSupports;
				if (bPrevious)
				{
					const double PrevH=Map.GroundHeight(Last.east_m,Last.north_m);
					bool bSpace=true;
					for (int32 K=1;K<16;++K)
					{
						const double F=K/16.,X=FMath::Lerp(Last.east_m,E,F),Y=FMath::Lerp(Last.north_m,N,F);
						const double Floor=Map.GroundHeight(X,Y)+Map.ObstacleHeightWithin(X,Y,8.);
						if (Floor>FMath::Lerp(PrevH,H,F)+14.-17.*F*(1.-F)) { bSpace=false; break; }
					}
					if (bSpace)
					{
						auto& Set=ByType.FindOrAdd(Fixture::Span);
						// The two towers may have different local up vectors. A
						// pitched bundle would miss the insulators after a bend.
						for (double Side:{-1.,0.,1.})
						{
							const FVector Socket(0.,Side*610.,Side==0. ? 2666. : 2210.);
							const FVector Start=PreviousPylon.TransformPosition(Socket);
							const FVector End=Pylon.TransformPosition(Socket);
							Set.Poses.Emplace((End-Start).Rotation(),Start,FVector((End-Start).Size()/20000.,1.,1.));
							Set.Nodes.Add(Id);
						}
						if (WireSpans==0) { SpanStart=Last; SpanEnd=P; }
						++WireSpans;
					}
				}
				PreviousPylon=Pylon;
				Last=P;
				bPlaced=true;
				break;
			}
			bPrevious=bPlaced;
		}
	}
	for (auto& Pair:ByType)
	{
		auto* Mesh=CivicMesh(Pair.Key);
		if (!Mesh) continue;
		auto* Group=NewObject<FGroup>(&Owner);
		Group->SetupAttachment(Owner.GetRootComponent());
		Group->SetStaticMesh(Mesh);
		Group->SetCanEverAffectNavigation(false);
		const bool bSpan=Pair.Key==Fixture::Span;
		const bool bTall=Pair.Key==Fixture::Pylon || Pair.Key==Fixture::Hall;
		const int32 Cull=bSpan ? 200000 : bTall ? 950000 : 250000;
		Group->SetCullDistances(Cull*9/10,Cull);
		Group->SetCastShadow(!bSpan);
		Group->SetCollisionEnabled(bCollision && !bSpan ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		Group->RegisterComponent();
		Group->AddInstances(Pair.Value.Poses,false,true,false);
		Batches.FindOrAdd(Group).Circuit=MoveTemp(Pair.Value.Nodes);
		Parts.Add(Group);
	}
	// Only a small pool of nearby lamps casts actual light. Every powered
	// bulb and window is emissive at all distances at which its mesh draws.
	for (int32 I=0;I<24 && !Lamps.IsEmpty();++I)
	{
		auto* Light=NewObject<UPointLightComponent>(&Owner);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetupAttachment(Owner.GetRootComponent());
		Light->SetCastShadows(false);
		Light->SetAttenuationRadius(1480.f);
		Light->SetLightColor(FLinearColor(1.f,.60f,.28f));
		Light->SetVisibility(false);
		Light->RegisterComponent();
		Extras.Add(Light);
		Pool.Add(Light);
	}
	UE_LOG(LogSAM3D,Log,TEXT("Civil grid: %d sources, %d substations, %d transformers, %d kiosks, %d supports, %d spans, %d light bindings, %d missing"),
		int32(Grid.sources.size()),int32(Grid.stations.size()),int32(Grid.transformers.size()),Kiosks,LineSupports,WireSpans,AddressCount,Missing);
}

void FSimCivicPower::Refresh(ASimMapActor& Owner,USimWorldSubsystem* Sim)
{
	const double Now=Sim ? Sim->GetSkyTimeSeconds() : 0.;
	double Elevation=45.,Azimuth=0.;
	bool bDay=true;
	float Night=0.f;
	if (Sim) Sim->GetSunNow(Elevation,Azimuth,bDay,Night);
	if (Now<Grid.clock) Grid.Restart();
	// Read existing civilian service state only. The electricity simulation
	// has no authority over the campaign or any of its systems.
	const auto* Session=Owner.GetGameInstance() ? Owner.GetGameInstance()->GetSubsystem<USimAirCampaignSubsystem>() : nullptr;
	const auto* Campaign=Session ? Session->GetCampaign() : nullptr;
	if (LastCampaign!=Campaign)
	{
		for (FId Id:ExternalNodes) Grid.External(Id,false);
		ExternalNodes.Reset();
		LastCampaign=Campaign;
		if (Campaign) for (const auto& Object:Campaign->Data().theatre.objects)
			ExternalNodes.Add(Grid.Find(Object.id));
	}
	if (Campaign) for (int32 I=0;I<ExternalNodes.Num();++I)
	{
		const FId Id=ExternalNodes[I];
		if (Id!=simcore::civic::none && static_cast<FId>(I)<Campaign->Truth().size())
			Grid.External(Id,Campaign->Truth()[static_cast<FId>(I)].function<=.05);
	}
	Grid.Advance(Now,Night>.02f);
	const bool bRewire=Rendered!=Grid.revision;
	const bool bSky=FMath::Abs(LastNight-Night)>.003f || (LastNight>.02f)!=(Night>.02f);
	if (bSky)
	{
		LastNight=Night;
		if (Windows) Windows->SetScalarParameterValue(TEXT("Evening"),Night>.02f ? Night : 0.f);
	}
	if (bRewire)
	{
		DarkModels=0;
		for (auto& Pair:Batches)
		{
			auto& Batch=Pair.Value;
			bool bChanged=false;
			for (int32 I=0;I<Batch.Brightness.Num();++I)
			{
				const bool bLit=Grid.Powered(Batch.Circuit[I]);
				if (!bLit) ++DarkModels;
				if (Batch.Energized[I]==uint8(bLit)) continue;
				Batch.Energized[I]=uint8(bLit);
				if (Windows)
				{
					const float Signal=bLit ? Batch.Brightness[I] : 0.f;
					const bool bSet=Pair.Key->SetCustomDataValue(I,0,Signal,false);
					if (!bSet && I==0) UE_LOG(LogSAM3D,Warning,TEXT("Civil supply: missing data on %s"),*Pair.Key->GetName());
				}
				bChanged=true;
			}
			if (bChanged && Windows) Pair.Key->MarkRenderStateDirty();
		}
		const auto& B=Grid.totals;
		UE_LOG(LogSAM3D,Log,TEXT("Civil supply: %d/%d buildings, %d/%d street lights, %d disconnected models, %.1f kW generated, %.1f kW delivered, night %.3f"),
			int32(B.served),int32(B.buildings),int32(B.lit),int32(B.lamps),DarkModels,B.produced,B.delivered,Night);
		Rendered=Grid.revision;
	}
	if (Pool.IsEmpty()) return;
	if (Night<=.02f)
	{
		if (bSky) for (auto* Light:Pool) Light->SetVisibility(false);
		return;
	}
	auto* Controller=Owner.GetWorld()->GetFirstPlayerController();
	if (!Controller || !Controller->PlayerCameraManager) return;
	const FVector Eye=Controller->PlayerCameraManager->GetCameraLocation();
	if (!bSky && !bRewire && FVector::DistSquared(Eye,LastEye)<FMath::Square(350.)) return;
	LastEye=Eye;
	struct FCandidate { double D; int32 I; };
	TArray<FCandidate> Candidates;
	for (int32 I=0;I<Lamps.Num();++I)
	{
		const double D=FVector::DistSquared(Eye,Lamps[I].Position);
		if (D<22500.*22500. && Grid.Powered(Lamps[I].Meter)) Candidates.Add({D,I});
	}
	Candidates.Sort([](const FCandidate& A,const FCandidate& B){return A.D<B.D;});
	for (int32 I=0;I<Pool.Num();++I)
	{
		auto* Light=Pool[I];
		const bool bOn=I<Candidates.Num();
		if (bOn)
		{
			const auto& C=Candidates[I];
			Light->SetWorldLocation(Lamps[C.I].Position);
			Light->SetIntensity(Lamps[C.I].Intensity*Night*float(FMath::Clamp((22500.-FMath::Sqrt(C.D))/6500.,0.,1.)));
		}
		Light->SetVisibility(bOn);
	}
}

FSimCivicPower::FId FSimCivicPower::Hit(const FHitResult& Result) const
{
	auto* Group=Cast<FGroup>(Result.GetComponent());
	const FBatch* Batch=Group ? Batches.Find(Group) : nullptr;
	return Batch && Batch->Circuit.IsValidIndex(Result.Item) ? Batch->Circuit[Result.Item] : simcore::civic::none;
}

void ASimMapActor::StartCivilPower()
{
	if (!Country || !Map) return;
	CivilPower=std::make_shared<FSimCivicPower>();
	CivilPower->Grid=simcore::civic::Build(*Map,&Country->Def(),SimPannonia::Resolve(Map));
	if (CivilPower->Grid.nodes.empty()) { CivilPower.reset(); return; }
	auto* Mat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/PannoniaScenery/M_PannoniaPowered.M_PannoniaPowered"),nullptr,LOAD_Quiet);
	if (Mat)
	{
		PowerMaterial=UMaterialInstanceDynamic::Create(Mat,this);
		CivilPower->Windows=PowerMaterial;
	}
	else UE_LOG(LogSAM3D,Warning,TEXT("Civil grid: window material missing, run tools/ue_pannonia_scenery.py with PANNONIA_GROUPS=L"));
}

void ASimMapActor::RefreshCivilPower()
{
	if (!CivilPower) return;
	const uint64 Before=CivilPower->Rendered;
	CivilPower->Refresh(*this,GetWorld()->GetSubsystem<USimWorldSubsystem>());
	if (CivilPower->Rendered!=Before) OnUtilityChanged.Broadcast();
}

bool ASimMapActor::SetUtilityOutage(const FString& Service,bool bOffline,double RepairSeconds)
{
	if (!CivilPower || !HasAuthority()) return false;
	auto& G=CivilPower->Grid;
	const auto Id=G.Find(TCHAR_TO_UTF8(*Service));
	const bool bOk=bOffline ? G.Fault(Id,RepairSeconds) : G.Repair(Id);
	if (bOk) RefreshCivilPower();
	return bOk;
}

bool ASimMapActor::HasUtilityPower(const FString& Service) const
{
	return CivilPower && CivilPower->Grid.Operating(CivilPower->Grid.Find(TCHAR_TO_UTF8(*Service)));
}

FString ASimMapActor::UtilityAt(const FHitResult& Contact) const
{
	if (!CivilPower) return FString();
	const auto Id=CivilPower->Hit(Contact);
	if (Id==simcore::civic::none) return FString();
	return FString(UTF8_TO_TCHAR(CivilPower->Grid.nodes[Id].key.c_str()));
}

float ASimMapActor::TakeDamage(float Amount,const FDamageEvent& Event,AController* InstigatorController,AActor* Cause)
{
	const float Accepted=Super::TakeDamage(Amount,Event,InstigatorController,Cause);
	if (!CivilPower || !HasAuthority() || Accepted<=0.f) return Accepted;
	auto& G=CivilPower->Grid;
	bool bDirty=false;
	const auto Interrupt=[&](const FHitResult& Contact)
	{
		const auto Id=CivilPower->Hit(Contact);
		if (Id==simcore::civic::none) return;
		const auto K=G.nodes[Id].kind;
		const double Delay=simcore::civic::Customer(K) ? 900. : K==simcore::civic::Kind::Transformer ? 1800. : 3600.;
		bDirty|=G.Fault(Id,Delay);
	};
	if (Event.IsOfType(FPointDamageEvent::ClassID))
		Interrupt(static_cast<const FPointDamageEvent&>(Event).HitInfo);
	else if (Event.IsOfType(FRadialDamageEvent::ClassID))
		for (const auto& Contact:static_cast<const FRadialDamageEvent&>(Event).ComponentHits) Interrupt(Contact);
	if (bDirty) RefreshCivilPower();
	return Accepted;
}
