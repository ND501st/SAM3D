#include "SimLiveMap.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "TextureResource.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "SAM3D.h"
#include "SimAirCampaignSubsystem.h"
#include "SimFxImpl.h"
#include "SimFxSubsystem.h"
#include "SimMapActor.h"
#include "SimScenarioDirector.h"
#include "SimWorldSubsystem.h"

namespace SimObserver
{
using V = FVector2D;
using Kind = FSimLiveMap::EKind;
using Mark = FSimLiveMap::FMark;
using simcore::Vec3;
using simcore::LocalFrame;
using simcore::airwar::MoveFrame;

FString TextOf(const std::string& S) { return UTF8_TO_TCHAR(S.c_str()); }
FString Words(FString S) { return S.Replace(TEXT("_"),TEXT(" ")); }
V XY(const Vec3& P) { return V(P.x,P.y); }
FVector2D Direction(double H)
{
	const double R = FMath::DegreesToRadians(H);
	return V(FMath::Sin(R),-FMath::Cos(R));
}
const simcore::CountryMap* Country()
{
	static const auto Map = simcore::LoadCountryMap(TCHAR_TO_UTF8(*USimAirCampaignSubsystem::DataDirectory()), "maps/pannonia.json", nullptr);
	return Map.get();
}
LocalFrame ChartFrame(const simcore::ScenarioRunner& Runner)
{
	return LocalFrame(Country() ? Country()->Def().ground.origin : Runner.Def().origin);
}
FString Distance(double M)
{
	return M >= 1000. ? FString::Printf(TEXT("%.1f km"), M*.001) : FString::Printf(TEXT("%.0f m"),M);
}
double Division(double Requested)
{
	const double Base = std::pow(10., std::floor(std::log10(FMath::Max(1.,Requested))));
	return Base*(Requested <= Base ? 1. : Requested <= 2.*Base ? 2. : Requested <= 5.*Base ? 5. : 10.);
}
bool Clip(V& A, V& B, V Size)
{
	const V D = B-A;
	double L=0., H=1.;
	auto Limit = [&](double From, double Delta, double Bound)
	{
		if (FMath::Abs(Delta)<1.e-9) return From>=0. && From<=Bound;
		double U=-From/Delta, W=(Bound-From)/Delta;
		if (U>W) Swap(U,W);
		L=FMath::Max(L,U); H=FMath::Min(H,W);
		return H>=L;
	};
	if (!Limit(A.X,D.X,Size.X) || !Limit(A.Y,D.Y,Size.Y)) return false;
	B=A+D*H; A+=D*L;
	return true;
}
}

using namespace SimObserver;

void FSimLiveMap::BuildBase(USimWorldSubsystem& Sim)
{
	Lines.Reset(); Towns.Reset();
	const auto* C = Country();
	const auto* Actor = Sim.GetGroundMap();
	const auto* Ground = Actor ? Actor->GetMapData() : nullptr;
	const auto& Runner = *Sim.GetScenarioRunner();
	const LocalFrame Frame = ChartFrame(Runner);
	constexpr int32 N = 896;
	if (C)
	{
		const auto& Grid = C->Grid();
		ReliefArea=FBox2D(V(Grid.west_m,Grid.south_m),
			V(Grid.west_m+(Grid.cols-1)*Grid.spacing_m,Grid.south_m+(Grid.rows-1)*Grid.spacing_m));
	}
	else ReliefArea=FBox2D(V(-200000.,-200000.),V(200000.,200000.));
	const V Span=ReliefArea.GetSize();
	if (Span.X<=0. || Span.Y<=0.) return;
	TArray<FColor> Pixels;
	Pixels.SetNumUninitialized(N*N);
	const double Dx=Span.X/N, Dy=Span.Y/N;
	// Hillshade from actual elevation samples. The district grid supplies the finer relief where it exists.
	const LocalFrame District(Ground ? Ground->Def().origin : Runner.Def().origin);
	const auto Height = [&](double X, double Y)
	{
		if (Ground && Ground->CoreGrid().Covers(X,Y) &&
			FMath::Abs(Ground->Def().origin.lat_rad-(C ? C->Def().ground.origin : Runner.Def().origin).lat_rad)<1.e-7 &&
			FMath::Abs(Ground->Def().origin.lon_rad-(C ? C->Def().ground.origin : Runner.Def().origin).lon_rad)<1.e-7)
			return Ground->CoreGrid().SampleTri(X,Y);
		return C ? C->Grid().SampleTri(X,Y) : 110.;
	};
	auto Byte=[](double F) { return static_cast<uint8>(FMath::Clamp(F,0.,255.)); };
	for (int32 J=0; J<N; ++J)
	{
		const double Y=ReliefArea.Max.Y-(J+.5)*Dy;
		for (int32 I=0; I<N; ++I)
		{
			const double X=ReliefArea.Min.X+(I+.5)*Dx, Z=Height(X,Y);
			const double S=FMath::Clamp((Height(X+Dx,Y)-Height(X,Y+Dy))*.34,-20.,24.);
			const double Light=S+FMath::Clamp((Z-85.)*.038,-5.,23.)+2.*std::sin(.07*Z);
			Pixels[J*N+I]=FColor(Byte(40.+Light*1.3),Byte(58.+Light),Byte(59.+Light*.85));
		}
	}
	// Scan convert the actual woods, lakes and towns once. No world scene capture or additional camera.
	auto Fill = [&](const TArray<V>& Path, FColor ObserverInk)
	{
		if (Path.Num()<3) return;
		TArray<V> P;
		double Lo=N, Hi=0.;
		for (V Pt : Path)
		{
			V Q((Pt.X-ReliefArea.Min.X)/Dx,(ReliefArea.Max.Y-Pt.Y)/Dy);
			P.Add(Q); Lo=FMath::Min(Lo,Q.Y); Hi=FMath::Max(Hi,Q.Y);
		}
		TArray<double> Edges;
		for (int32 Y=FMath::Max(0,FMath::FloorToInt(Lo));Y<N && Y<=Hi;++Y)
		{
			Edges.Reset();
			for (int32 I=0;I<P.Num();++I)
			{
				const V U=P[I], W=P[(I+1)%P.Num()];
				if ((U.Y>Y+.5)!=(W.Y>Y+.5)) Edges.Add(U.X+(W.X-U.X)*(Y+.5-U.Y)/(W.Y-U.Y));
			}
			Edges.Sort();
			for (int32 K=1;K<Edges.Num();K+=2)
				for (int32 X=FMath::Max(0,FMath::CeilToInt(Edges[K-1]));X<N && X<Edges[K];++X)
				{
					FColor& Pxl=Pixels[Y*N+X];
					Pxl=FColor((Pxl.R+2*ObserverInk.R)/3,(Pxl.G+2*ObserverInk.G)/3,(Pxl.B+2*ObserverInk.B)/3);
				}
		}
	};
	auto Data = [&](const simcore::MapDef& D, bool Local)
	{
		auto Convert = [&](const simcore::MapPoint& P)
		{
			const Vec3 Loc{P.east_m,P.north_m,0.};
			return Local ? XY(MoveFrame(District,Frame,Loc)) : XY(Loc);
		};
		auto Path = [&](const auto& Points,int32 Layer,bool Close)
		{
			TArray<V> P;
			for (const auto& Pt : Points) P.Add(Convert(Pt));
			if (Layer==0) Fill(P,FColor(25,65,51));
			if (Layer==1) Fill(P,FColor(23,74,103));
			if (Close && P.Num()>2) P.Add(P[0]+V::ZeroVector);
			for (int32 I=1;I<P.Num();++I) Lines.Add(FLine{P[I-1],P[I],Layer});
		};
		for (const auto& F:D.forests) Path(F.points,0,true);
		for (const auto& L:D.lakes) Path(L.points,1,true);
		for (const auto& R:D.rivers) Path(R.points,2,false);
		for (const auto& R:D.railways) Path(R.points,3,false);
		for (const auto& R:D.roads) Path(R.points,R.line_class=="main" ? 6 : R.line_class=="track" ? 4 : 5,false);
		auto Place=[&](const auto& T)
		{
			const V P=Convert(T.centre);
			for (const FTown& Existing:Towns) if (Existing.Label==TextOf(T.name) && (P-Existing.At).Size()<1500.) return;
			Towns.Add(FTown{P,TextOf(T.name),T.radius_m});
		};
		if (!Local && C)
		{
			Path(C->Def().outline,7,true);
			for (const auto& T:C->Def().settlements) Place(T);
		}
		else
		{
			for (const auto& T:D.settlements) Place(T);
			for (const auto& T:D.detail_settlements) Place(T);
		}
	};
	if (C) Data(C->Def().ground,false);
	if (Ground)
	{
		Data(Ground->Def(),true);
		// At street scale include the district road layout, including side streets
		// which are generated by the settlement pass rather than the country chart.
		for (const auto& Strip:Ground->Layout().strips)
		{
			if (Strip.surface!=simcore::MapSurface::Track && Strip.surface!=simcore::MapSurface::Road) continue;
			if (Strip.points.size()<2) continue;
			V Start=XY(MoveFrame(District,Frame,Strip.points.front()));
			for (size_t I=1; I<Strip.points.size(); ++I)
			{
				const V End=XY(MoveFrame(District,Frame,Strip.points[I]));
				if (I+1<Strip.points.size() && (End-Start).SizeSquared()<225.) continue;
				Lines.Add(FLine{Start,End,8});
				Start=End;
			}
		}
	}
	Lines.StableSort([](const FLine& L,const FLine& R){return L.Layer<R.Layer;});
	Towns.StableSort([](const FTown& L,const FTown& R){return L.Radius>R.Radius;});
	if (!CheckPath.IsEmpty()) FFileHelper::SaveArrayToFile(MakeArrayView(reinterpret_cast<const uint8*>(Pixels.GetData()), Pixels.Num()*4), *(CheckPath/TEXT("relief.bgra")));
	if (FApp::CanEverRender())
	{
		Relief.Reset(UTexture2D::CreateTransient(N,N,PF_B8G8R8A8));
		if (Relief.IsValid())
		{
			auto& Mip=Relief->GetPlatformData()->Mips[0];
			FMemory::Memcpy(Mip.BulkData.Lock(LOCK_READ_WRITE),Pixels.GetData(),Pixels.Num()*4);
			Mip.BulkData.Unlock();
			Relief->SRGB=true;
			Relief->Filter=TF_Bilinear;
			Relief->UpdateResource();
		}
	}
}


void FSimLiveMap::Collect(USimWorldSubsystem& Sim)
{
	const auto& Runner=*Sim.GetScenarioRunner();
	const LocalFrame Local(Runner.Def().origin), Chart=ChartFrame(Runner);
	const auto* Session=Sim.GetCampaignSession();
	const auto* War=Session ? Session->Campaign() : nullptr;
	const LocalFrame Theatre(War ? War->Data().theatre.origin : Runner.Def().origin);
	Marks.Reset(); ByKey.Reset(); ContactLine.Reset();
	auto Add=[&](FString Key,FString Name,FString Model,EKind KindOf,bool Friend,const Vec3& P,double H=0.,double Speed=0.)
	{
		if ((!Friend && !bAll) || ByKey.Contains(Key)) return;
		const Vec3 Q=MoveFrame(Local,Chart,P);
		if (!FMath::IsFinite(Q.x) || !FMath::IsFinite(Q.y)) return;
		const V At=XY(Q);
		const bool Flying=KindOf==EKind::Air || KindOf==EKind::Missile;
		ByKey.Add(Key,Marks.Num());
		Marks.Add(FMark{Key,Words(Name),Words(Model),KindOf,Friend,At,FMath::Fmod(H+720.,360.),Speed,
			Flying ? Local.AltitudeOf(P) : 0.});
		if (Flying || KindOf==EKind::Own)
		{
			auto& Path=Trails.FindOrAdd(Key).Points;
			if (Path.Num() && (Now-Path.Last().Time>3. || (Path.Last().At-At).Size()>5000.)) Path.Reset();
			if (!Path.Num() || Now-Path.Last().Time>=.25)
			{
				Path.Add(FTrail::FSample{At,Now});
				while (Path.Num()>25 || (Path.Num() && Now-Path[0].Time>6.5)) Path.RemoveAt(0,1,EAllowShrinking::No);
			}
		}
	};
	Add(TEXT("own"),TEXT("YOU"),Sim.IsCommandPost()?TEXT("PU-12M"):TEXT("Osa"),EKind::Own,true,Runner.UnitPosition(),Sim.GetUnitHeading());
	TMap<FString,bool> AirSides;
	const auto& Entities=Sim.GetEntityStatesCached();
	for (const FSimEntityState& E:Entities)
	{
		if (!E.bAlive) continue;
		const EKind K=E.bIsGround ? EKind::Ground : (E.bIsMissile || E.bIsWeapon) ? EKind::Missile : EKind::Air;
		const FVector Location=Sim.GetRenderLocation(E);
		if (K==EKind::Air) AirSides.Add(E.Name,E.bFriendly);
		FString Key=FString::Printf(TEXT("e%d"),E.Id);
		FString Detail=E.Model.IsEmpty()?E.Kind:E.Model;
		// F10 follows one tail across the pose/target handoff. Crew maps stay report-only.
		if (Session && K==EKind::Air && E.bFriendly)
		{
			static const TCHAR* const Phases[] = {
				TEXT("Ready"),TEXT("Taxi out"),TEXT("Takeoff"),TEXT("Climb"),TEXT("Hold"),TEXT("Join"),
				TEXT("CAP"),TEXT("Intercept"),TEXT("CAS"),TEXT("RTB"),TEXT("Stack"),TEXT("Final"),
				TEXT("Emergency"),TEXT("Rollout"),TEXT("Taxi in"),TEXT("Repair"),TEXT("Refuel"),TEXT("Rearm"),TEXT("Lift"),TEXT("Ferry"),TEXT("Descend"),TEXT("Unload"),TEXT("Lost")
			};
			static_assert(UE_ARRAY_COUNT(Phases)==1+static_cast<int32>(simcore::campaign::SortiePhase::Lost));
			const auto& Tails = Session->Sorties().Planes();
			const std::size_t First = E.bFlightLine && E.Id>=99000 ? static_cast<std::size_t>(E.Id-99000) : 0;
			for (std::size_t J=First; J<Tails.size(); ++J)
			{
				const auto& Tail = Tails[J];
				if (!E.bFlightLine && E.Name!=TextOf(Tail.Flight())) continue;
				Key=TEXT("tail/")+TextOf(Tail.Tail());
				const TCHAR* Links[]={TEXT(""),TEXT("Tanker outbound"),TEXT("Tanker orbit"),TEXT("Joining tanker"),TEXT("Taking fuel"),TEXT("Disconnect")};
				const TCHAR* Phase=Tail.link==simcore::campaign::LinkStage::None ? Phases[static_cast<int32>(Tail.phase)] : Links[static_cast<int32>(Tail.link)];
				Detail=FString::Printf(TEXT("%s%s | %.0f%% fuel | %.0f%% stores"),Tail.kit?TEXT("An-26P "):TEXT(""),Phase,100.*Tail.fuel,100.*Tail.stores);
				if (Tail.received_kg) Detail+=FString::Printf(TEXT(" | +%d kg"),Tail.received_kg);
				if (Tail.phase!=simcore::campaign::SortiePhase::Ready && !Tail.reason.empty()) Detail+=TEXT(" | ")+TextOf(Tail.reason);
				if (Tail.phase==simcore::campaign::SortiePhase::Ferry && Tail.route.leg!=simcore::campaign::RemoteLeg::None)
				{
					if (Tail.crew.called && Tail.crew.report_s>0.) Detail+=TEXT(" | Warning sent");
					if (Tail.crew.released) Detail+=TEXT(" | Weapons used");
				}
				break;
			}
		}
		Add(Key,E.Name,Detail,K,E.bFriendly,
			Sim.ToEnu(Location),Sim.YawToHeadingDeg(Location,E.Rotation.Yaw),E.Velocity.Size()*.01);
	}
	if (!Sim.IsMirrorOnly())
	{
		// The director owns all placed vehicles. Retain the layout index when names repeat.
		TSet<FString> Placed;
		for (TActorIterator<ASimScenarioDirector> It(Sim.GetWorld());It;++It)
		{
			It->VisitMapSites([&](const FString& Group,int32 I,const FString& Model,const AActor& Actor)
			{
				Placed.Add(Group);
				const auto P=Actor.GetActorLocation();
				Add(FString::Printf(TEXT("site/%s/%d"),*Group,I),Model,Group,EKind::Site,true,
					Sim.ToEnu(P),Sim.YawToHeadingDeg(P,Actor.GetActorRotation().Yaw));
			});
		}
		for (const auto& S:Runner.Scenery())
			Add(TEXT("sc/")+TextOf(S.id),TextOf(S.name),TextOf(S.model),EKind::Site,S.friendly,S.position,S.heading_deg);
		auto Site=[&](const std::string& Id,const std::string& Name,const std::string& Type,Vec3 P)
		{
			const FString Group=TextOf(Id);
			if (Placed.Contains(Group)) return;
			double H=0.;
			if (Session) Session->SiteDrive(Id,P,H);
			Add(TEXT("obj/")+Group,TextOf(Name),TextOf(Type),EKind::Site,true,P,H);
			Placed.Add(Group);
		};
		for (const auto& Nb:Runner.Neighbours()) if (!Nb.fights || Nb.launchers>0) Site(Nb.id,Nb.name,Nb.system,Nb.position);
		TSet<FString> LocalHulls;
		// M2 vehicles already have entity numbers. Resolve the same numbers beyond the 3D drawing range.
		if (const auto* Nav=Runner.Nav())
		{
			const auto& Movers=Nav->GetMovers().All();
			for (size_t I=0;I<Movers.size();++I)
			{
				const auto& M=Movers[I];
				if (M.route.path.size()<2 || (M.ground_war && M.level==simcore::nav::MoverLevel::M0)) continue;
				if (M.ground_war) LocalHulls.Add(TextOf(M.id));
				const double Head=simcore::nav::DisplayArc(M);
				for (int32 J=0;J<M.vehicles;++J)
				{
					const int32 Code=300000+static_cast<int32>(I)*1000+FMath::Min(J,999);
					const FString Key=FString::Printf(TEXT("e%d"),Code);
					if (ByKey.Contains(Key)) continue;
					double Heading=0.;
					const auto P=simcore::nav::QueuedPoint(M,Head-J*M.spacing_m,Heading);
					Add(Key,TextOf(M.id),TextOf(M.kind),EKind::Ground,!M.enemy,{P.east_m,P.north_m,0.},FMath::RadiansToDegrees(Heading));
				}
			}
		}
		if (War)
		{
			using O=simcore::airwar::ObjectKind;
			for (size_t I=0;I<War->Truth().size();++I)
			{
				const auto& Obj=War->Data().theatre.objects[I];
				const auto& St=War->Truth()[I];
				if (Obj.kind==O::Airfield && !St.overrun)
				{
					const auto P=MoveFrame(Theatre,Local,St.pos);
					FString Status=St.function>=1. ? TEXT("Open") : St.function>=.5 ? TEXT("Light jets / heli") : TEXT("Helicopters only");
					if (Obj.id=="dombas_heliport") Status=TEXT("Heliport");
					if (War->Supply().Rear().On())
					{
						const auto& Rear = War->Supply().Rear();
						const auto& Stock = Rear.Node(I).stock;
						int32 Ready=0, Tankers=0;
						for (const auto& Airframe : Rear.Fleet())
						{
							if (Airframe.field!=I || !Rear.Dispatchable(War->Data(),Airframe,War->Truth())) continue;
							++Ready;
							if (Airframe.tanker) ++Tankers;
						}
						Status+=FString::Printf(TEXT(" | %d ready"),Ready);
						if (Tankers>0) Status+=FString::Printf(TEXT(" (%d tanker)"),Tankers);
						Status += FString::Printf(TEXT(" | %d kg fuel, %d loads, %d parts"),
							Stock[simcore::airwar::JetKg], Stock[simcore::airwar::AirLoads], Stock[simcore::airwar::Parts]);
					}
					if (St.function<1.)
					{
						FString Work=TEXT("awaiting supply");
						for (const auto& Team : War->Rebuilding().Teams())
						{
							if (Team.site!=static_cast<int32>(I)) continue;
							const double ClockH=Session->CampaignHourAtStart()+Runner.Time()/3600.;
							Work=ClockH<Team.start_h ?
								FString::Printf(TEXT("delivery %d lots %.1fh"),Team.cargo,Team.start_h-ClockH) :
								FString::Printf(TEXT("repair %.1fh"),FMath::Max(0.,Team.done_h-ClockH));
						}
						Status+=TEXT(" | ")+Work;
					}
					Add(TEXT("runway/")+TextOf(Obj.id),TextOf(Obj.name),Status,EKind::Site,true,P);
					continue;
				}
				if (Obj.player || St.overrun || St.function<=.05) continue;
				switch (Obj.kind)
				{
				case O::SamSite: case O::Aaa: case O::EwRadar: case O::CommandPost: case O::Headquarters:
				case O::Airfield: case O::Troops: case O::Convoy: case O::Train: case O::Column:
					Site(Obj.id,Obj.name,Obj.defence.system,MoveFrame(Theatre,Local,St.pos));
					break;
				default: break;
				}
			}
			// The exterior bases are campaign sites, not extra combat actors.
			// Only the unrestricted observer receives hostile sites and the contact line.
			if (bAll)
			{
				for (const auto& Station:War->Data().OuterSites())
				{
					const TCHAR* Type=Station.field?TEXT("Air station"):Station.battery?TEXT("Area air defence"):TEXT("Early warning radar");
					Add(TEXT("outer/")+TextOf(Station.id),TextOf(Station.name),Type,EKind::Site,false,MoveFrame(Theatre,Local,Station.pos));
				}
			}
			if (const auto* Ground=War->Ground())
			{
				const auto& Front=War->FrontLine();
				if (bAll)
				{
					for (size_t J=0;J<Front.StationCount();++J)
						ContactLine.Add(XY(MoveFrame(Theatre,Chart,Front.ContactPoint(J))));
				}
				const double Hour=War->Now();
				const bool Moving=Ground->Manoeuvre();
				const auto Unit=[&](const FString& Key,const std::string& Name,const FString& Detail,bool Friend,
					const simcore::groundwar::GroundWar::Track& Track)
				{
					const Vec3 Point=Track.At(Hour-Ground->Now());
					if (!Track.count && Point.HorizontalLength()<.01) return;
					const Vec3 Velocity=Track.VelocityAt(Hour-Ground->Now());
					Add(Key,TextOf(Name),Detail,EKind::Formation,Friend,MoveFrame(Theatre,Local,Point),
						FMath::RadiansToDegrees(std::atan2(Velocity.x,Velocity.y)),Velocity.HorizontalLength());
				};
				for (size_t J=0;J<Ground->Formations().size();++J)
				{
					const auto& F=Ground->Formations()[J];
					const bool Friend=F.unit.side==simcore::groundwar::Side::Ours;
					const bool Destroyed=Ground->LocalRelief() && Ground->Field(J).destroyed;
					if ((!Friend && !bAll) || (F.spent && !Moving) || (F.unit.strength<=0. && !Destroyed)) continue;
					const FString Detail=Moving ? TextOf(Ground->Movement(J))+TEXT(" | ")+TextOf(F.kind) : TextOf(F.kind);
					Unit(TEXT("form/")+TextOf(F.unit.id),F.name,Detail,Friend,Ground->FormationTrack(J));
				}
				for (size_t J=0;J<Ground->Regiments().size();++J)
				{
					const auto& R=Ground->Regiments()[J];
					if (R.formation<0 || static_cast<size_t>(R.formation)>=Ground->Formations().size()) continue;
					const auto& F=Ground->Formations()[static_cast<size_t>(R.formation)];
					const bool Friend=F.unit.side==simcore::groundwar::Side::Ours;
					if (!Friend && !bAll) continue;
					const char* Duty=Ground->LocalStatus(J);
					if (!Duty && (F.unit.strength<=0. || R.part<=0.)) continue;
					if (!Moving && (F.spent || F.level!=simcore::groundwar::UnitLevel::U1)) continue;
					const FString Role=Duty?TextOf(Duty):R.support?TEXT("Support"):R.first?TEXT("Forward"):TEXT("In depth");
					Unit(TEXT("reg/")+TextOf(F.unit.id)+TEXT("/")+TextOf(R.id),R.name,
						Moving ? Role+TEXT(" | ")+TextOf(Ground->Movement(static_cast<size_t>(R.formation))) : TextOf(R.kind),
						Friend,Ground->RegimentTrack(J));
				}
				// Individual remote hulls only at street scale. Local movers own
				// their markers. Cull in theatre metres before projecting into the chart.
				if (Moving && Lens.Mpp<=25.)
				{
					const Vec3 Centre=MoveFrame(Chart,Theatre,{Lens.Centre.X,Lens.Centre.Y,0.});
					const double Radius=Lens.Mpp*Extent.Size()*.6+1000.;
					for (const auto& Fleet:Ground->MotorPool()) for (const auto& Vehicle:Fleet)
					{
						if (Vehicle.enemy && !bAll) continue;
						const Vec3 Point=Ground->VehiclePosition(Vehicle,Hour);
						const Vec3 Delta=Point-Centre;
						if (Delta.x*Delta.x+Delta.y*Delta.y>Radius*Radius && (Selected.IsEmpty() || Selected!=TextOf(Vehicle.id))) continue;
						const FString Id=TextOf(Vehicle.id);
						if (LocalHulls.Contains(Id)) continue;
						const Vec3 Dir=Vehicle.moving?Ground->VehicleVelocity(Vehicle,Hour):Vehicle.facing;
						Add(Id,TextOf(Vehicle.type),TextOf(Vehicle.Status())+TEXT(" | ")+TextOf(Vehicle.owner),
							EKind::Ground,!Vehicle.enemy,MoveFrame(Theatre,Local,Point),
							FMath::RadiansToDegrees(std::atan2(Dir.x,Dir.y)),Vehicle.moving?Dir.HorizontalLength():0.);
					}
				}
			}
		}
		const auto* FxSubsystem=Sim.GetWorld()->GetSubsystem<USimFxSubsystem>();
		if (const auto* Fx=FxSubsystem ? FxSubsystem->GetFxWorld() : nullptr)
		{
			// Skip plumes attached to entity missiles. Other flights are simulated only by the effects layer.
			auto Flight=[&](uint64 Id,const FString& Weapon,const FString& SourceName,bool Friend,const Vec3& P,const Vec3& Vel)
			{
				Add(FString::Printf(TEXT("fx%llu"),static_cast<unsigned long long>(Id)),Weapon.IsEmpty()?TEXT("Missile"):Weapon,
					SourceName,EKind::Missile,Friend,P,FMath::RadiansToDegrees(std::atan2(Vel.x,Vel.y)),Vel.Length());
			};
			for (const FSimFxMissile& M:Fx->Missiles)
			{
				if (M.Mode!=FSimFxMissile::EMode::Flown || M.bDone || !M.bAlive || M.LaunchT>Fx->Now) continue;
				const bool Friend=M.bAam ? AirSides.FindRef(M.Source) : !M.bArm;
				Flight(M.Key,M.Weapon,M.Source,Friend,M.Pos,M.Vel);
			}
			for (const auto& Bm:Fx->Bombs)
			{
				if (!Bm.bReleased || Bm.bDone || Bm.bInert || !Bm.Mun || Bm.Mun->Kind!=TEXT("missile") || Fx->Now>=Bm.ImpactT) continue;
				const auto* Parent=Sim.FindEntityStateCached(Bm.SourceId);
				Flight(Bm.Key,Bm.Weapon,Bm.Source,Parent && Parent->bFriendly,Bm.Path.Position(Fx->Now),Bm.Path.Velocity(Fx->Now));
			}
		}
	}
	for (auto It=Trails.CreateIterator();It;++It) if (!ByKey.Contains(It.Key())) It.RemoveCurrent();
	if (!ByKey.Contains(Selected)) { Selected.Reset(); bFollow=false; }
}


bool FSimLiveMap::Visible(const FMark& M) const
{
	return M.Kind==EKind::Own || ((M.Friend ? bFriends : bAll && bEnemies) && (M.Kind!=EKind::Missile || bMissiles));
}

void FSimLiveMap::FitAll()
{
	FBox2D Bounds(ForceInit);
	for (const auto& M:Marks) if (Visible(M)) Bounds+=M.At;
	if (!Bounds.bIsValid) return;
	// A narrow edge margin triggers a refit with a wider gutter. Never pulse the
	// scale as aircraft appear or disappear. Explicit Fit All may zoom back in.
	const V Span=Bounds.GetSize(), Centre=Bounds.GetCenter();
	if (!bFit)
	{
		const V Edge=(Centre-Lens.Centre).GetAbs()+Span*.5;
		if (Edge.X<Extent.X*Lens.Mpp*.46 && Edge.Y<Extent.Y*Lens.Mpp*.39) return;
	}
	const double Needed=FMath::Max3(Span.X/(Extent.X*.77),Span.Y/(Extent.Y*.63),14000./Extent.Y);
	Lens.Mpp=FMath::Clamp(bFit ? Needed : FMath::Max(Needed,Lens.Mpp),.125,3000.);
	Lens.Centre=Centre;
	bFit=false; bAutoFit=true; bFollow=false;
	NextFit=Now+1.;
}

void FSimLiveMap::Layout()
{
	Hits.Reset(); Buttons.Reset(); Hover.Reset(); Crowd=0;
	Scale=FMath::Clamp(FMath::Min(Extent.X/1240.,Extent.Y/660.),.43,2.);
	Lens.Origin=Extent*.5;
	if (bFit || (bAutoFit && !bRuler && Now>=NextFit)) FitAll();
	const int32* Pick=ByKey.Find(Selected);
	if (Pick && !Visible(Marks[*Pick])) { Selected.Reset(); bFollow=false; Pick=nullptr; }
	if (bFollow && Pick) Lens.Centre=Marks[*Pick].At;
	double X=189.;
	for (int32 Id=1;Id<=8;++Id)
	{
		const double Width=Id<=3 ? 128. : Id==6 ? 94. : 82.;
		Buttons.Add(FButton{FBox2D(V(X,11.)*Scale,V(X+Width,48.)*Scale),Id});
		X+=Width+6.;
	}
	if (Pick) Buttons.Add(FButton{FBox2D(V(23.,205.)*Scale,V(285.,234.)*Scale),9});
	// Never combine different sides or symbol classes. Keep every stable id in the stack.
	TMap<FIntPoint,TArray<int32>> Cells;
	for (int32 I=0; I<Marks.Num(); ++I)
	{
		const auto& M=Marks[I];
		if (!Visible(M)) continue;
		const V P=Lens.Screen(M.At);
		if (P.X<0. || P.Y<59.*Scale || P.X>Extent.X || P.Y>Extent.Y-34.*Scale) continue;
		const double Radius=(M.Kind==EKind::Missile?11.:M.Kind==EKind::Air?21.:28.)*Scale;
		const FIntPoint Cell(FMath::FloorToInt(P.X/(28.*Scale)),FMath::FloorToInt(P.Y/(28.*Scale)));
		int32 Group=INDEX_NONE;
		for (int32 Dx=-1;Dx<=1 && Group==INDEX_NONE;++Dx) for (int32 Dy=-1;Dy<=1 && Group==INDEX_NONE;++Dy)
		{
			const auto* Neighbours=Cells.Find(Cell+FIntPoint(Dx,Dy));
			if (!Neighbours) continue;
			for (int32 K:*Neighbours)
			{
				const auto& H=Hits[K];
				const auto& Other=Marks[H.Indices[0]];
				if (Other.Friend==M.Friend && Other.Kind==M.Kind && (H.At-P).SizeSquared()<Radius*Radius) { Group=K; break; }
			}
		}
		if (Group==INDEX_NONE)
		{
			Group=Hits.Add(FHit{P,{}});
			Cells.FindOrAdd(Cell).Add(Group);
		}
		auto& H=Hits[Group];
		H.Indices.Add(I);
		if (M.Key==Selected) H.Indices.Swap(0,H.Indices.Num()-1);
	}
	// A changed selection cannot change cluster membership during this pass.
	for (auto& H:Hits) H.At=Lens.Screen(Marks[H.Indices[0]].At);
	double Best=19.*Scale;
	for (const auto& H:Hits)
	{
		const double D=(H.At-Mouse).Size();
		if (D<Best) { Hover=Marks[H.Indices[0]].Key; Best=D; Crowd=H.Indices.Num(); }
	}
}

void FSimLiveMap::Action(int32 N)
{
	switch(N)
	{
	case 1: bFriends=!bFriends; break;
	case 2: if (bAll) bEnemies=!bEnemies; break;
	case 3: bMissiles=!bMissiles; break;
	case 4: bLabels=!bLabels; break;
	case 5: bTrails=!bTrails; break;
	case 6: bRuler=!bRuler; if (bRuler) bFollow=false; Points=0; break;
	case 7: bFit=true; bFollow=false; break;
	case 8: bFit=bAutoFit=false; Selected=TEXT("own"); bFollow=true; Lens.Mpp=FMath::Min(10.,Lens.Mpp); break;
	case 9: if (!Selected.IsEmpty()) { bAutoFit=false; bFollow=!bFollow; } break;
	}
}

void FSimLiveMap::SelectAt(V Point)
{
	for (const auto& Btn:Buttons) if (Btn.Box.IsInside(Point)) { Action(Btn.Id); return; }
	if (Point.Y<59.*Scale || Point.Y>Extent.Y-34.*Scale) return;
	if (bRuler)
	{
		if (Points==1) { B=Lens.World(Point); Points=2; }
		else { A=B=Lens.World(Point); Points=1; }
		return;
	}
	TArray<int32> Choices;
	for (const auto& H:Hits)
	{
		for (const int32 Idx:H.Indices)
		{
			if ((Lens.Screen(Marks[Idx].At)-Point).Size()<19.*Scale)
			{
				Choices.Append(H.Indices);
				break;
			}
		}
	}
	Choices.Sort([&](int32 L,int32 R)
	{
		const double DL=(Lens.Screen(Marks[L].At)-Point).SizeSquared(), DR=(Lens.Screen(Marks[R].At)-Point).SizeSquared();
		return DL==DR ? L<R : DL<DR;
	});
	const int32 Previous=Choices.IndexOfByPredicate([&](int32 I){return Marks[I].Key==Selected;});
	Selected=Choices.IsEmpty() ? FString() : Marks[Choices[(Previous+1)%Choices.Num()]].Key;
	bFollow=false;
}

void FSimLiveMap::Input(APlayerController& Pc)
{
	float X=0.f,Y=0.f;
	const bool Pointer=Pc.GetMousePosition(X,Y);
	if (Pointer) Mouse=V(X,Y);
	auto Pressed=[&](const FKey& Key){return Pc.WasInputKeyJustPressed(Key);};
	if (Pressed(EKeys::Home)) Action(8);
	if (Pressed(EKeys::End)) Action(7);
	if (Pressed(EKeys::R)) Action(6);
	if (Pressed(EKeys::L)) Action(4);
	if (Pressed(EKeys::T)) Action(5);
	if (Pressed(EKeys::F)) Action(9);
	if (Pressed(EKeys::One)) Action(1);
	if (Pressed(EKeys::Two)) Action(2);
	if (Pressed(EKeys::Three)) Action(3);
	const int32 Wheel=(Pressed(EKeys::MouseScrollUp)||Pressed(EKeys::Equals)?1:0)-(Pressed(EKeys::MouseScrollDown)||Pressed(EKeys::Hyphen)?1:0);
	if (Wheel)
	{
		bAutoFit=false;
		Lens.Zoom(Pointer && !bFollow ? Mouse : Lens.Origin,Wheel>0 ? .72 : 1./.72);
	}
	if (Pointer && Pressed(EKeys::RightMouseButton)) { Drag=Mouse; bDragging=true; }
	if (!Pc.IsInputKeyDown(EKeys::RightMouseButton)) bDragging=false;
	if (bDragging && Pointer)
	{
		if (Drag!=Mouse) { bFollow=bAutoFit=false; Lens.Pan(Mouse-Drag); Drag=Mouse; }
	}
	if (Pointer && Pressed(EKeys::LeftMouseButton)) SelectAt(Mouse);
	if (bRuler && Points==1) B=Lens.World(Mouse);
}

void FSimLiveMap::Update(USimWorldSubsystem& Sim,APlayerController& Pc,bool bBothSides)
{
	const auto* Runner=Sim.GetScenarioRunner();
	if (!Runner) { Marks.Reset(); Hits.Reset(); Selected.Reset(); ByKey.Reset(); return; }
	const double T=Sim.GetRenderTimeSeconds();
	if (Source!=Runner || T<LastUpdate-.2 || bAll!=bBothSides)
	{
		Source=Runner; bAll=bBothSides; bFit=true; Selected.Reset(); Trails.Reset(); bDragging=bFollow=bRuler=false; Points=0;
		LastUpdate=-1.;
#if WITH_DEV_AUTOMATION_TESTS
		if (FApp::IsUnattended() && FParse::Param(FCommandLine::Get(),TEXT("SimLiveMapCheck")))
		{
			CheckPath=FPaths::ProjectSavedDir()/TEXT("LiveMap");
			IFileManager::Get().MakeDirectory(*CheckPath,true);
		}
#endif
		BuildBase(Sim);
	}
	Now=T; bPaused=Sim.IsSimPaused();
	int32 Width=0,Height=0;
	Pc.GetViewportSize(Width,Height);
	if (Width>0 && Height>0) Extent=V(Width,Height);
	if (!CheckPath.IsEmpty()) Extent=V(1440,850);
	if (LastUpdate<0. || Now-LastUpdate>=.032 || Now<LastUpdate)
	{
		Collect(Sim);
		LastUpdate=Now;
	}
	const int32 Sec=FMath::Max(0,FMath::FloorToInt(Now));
	Clock=FString::Printf(TEXT("T+%02d:%02d:%02d   x%g"),Sec/3600,(Sec/60)%60,Sec%60,Sim.GetTimeScale());
	Layout();
	Input(Pc);
	Layout();
	const V Under=Lens.World(Mouse);
	const auto Geo=ChartFrame(*Runner).EnuToGeodetic({Under.X,Under.Y,0.});
	Coordinate=FString::Printf(TEXT("%.4f N    %.4f E"),Geo.LatDeg(),Geo.LonDeg());
#if WITH_DEV_AUTOMATION_TESTS
	if (!CheckPath.IsEmpty() && Sec!=LastCheck)
	{
		LastCheck=Sec;
		if (Sec==4) { Action(8); Layout(); }
		if (Sec==7) { Action(6); SelectAt(V(610,335)); SelectAt(V(991,618)); }
		if (Sec==13 && Hits.Num()>1) { SelectAt(Hits.Last().At); Layout(); }
		if (Sec==16) { Selected.Reset(); Layout(); }
		if (Sec==301)
		{
			for (const auto& M:Marks) if (M.Kind==EKind::Missile)
			{
				Selected=M.Key; Action(9); Lens.Mpp=16.; Layout(); break;
			}
		}
		if (Sec==305) { Selected.Reset(); Action(7); Layout(); }
		int32 Blue=0,Red=0,Flying=0;
		for (const auto& M:Marks) { M.Friend ? ++Blue : ++Red; if (M.Kind==EKind::Missile) ++Flying; }
		int32 FriendlyGroups=0,HostileGroups=0,MovingGroups=0,Outer=0;
		for (const auto& M:Marks)
		{
			if (M.Kind==EKind::Formation)
			{
				if (M.Friend) ++FriendlyGroups; else ++HostileGroups;
				if (M.Speed>.001) ++MovingGroups;
			}
			if (M.Key.StartsWith(TEXT("outer/"))) ++Outer;
		}
		UE_LOG(LogSAM3D,Log,TEXT("GroundMapCheck own=%d enemy=%d moving=%d outer=%d line=%d"),
			FriendlyGroups,HostileGroups,MovingGroups,Outer,ContactLine.Num());
		int32 Drawn=0;
		for (const auto& Hit:Hits) Drawn+=Hit.Indices.Num();
		UE_LOG(LogSAM3D,Log,TEXT("ObserverCheck t=%d units=%d ids=%d friendly=%d enemy=%d missiles=%d stacks=%d mpp=%.3f visible=%d auto=%d"),
			Sec,Marks.Num(),ByKey.Num(),Blue,Red,Flying,Hits.Num(),Lens.Mpp,Drawn,int32(bAutoFit));
		if (Sec==3 || Sec==5 || Sec==8 || Sec==14 || Sec==30 || Sec==120 || Sec==300 || Sec==302 || (Flying && !bRecordedMissile))
		{
			Paint(nullptr,true);
			if (Flying) bRecordedMissile=true;
		}
	}
#endif
}


namespace SimObserver
{
using Colour = FLinearColor;
Colour RGB(uint32 Code, float Opacity=1.f)
{
	auto C=Colour::FromSRGBColor(FColor(uint8(Code>>16),uint8(Code>>8),uint8(Code)));
	C.A=Opacity;
	return C;
}
const Colour ObserverInk=RGB(0x0a171f), Panel=RGB(0x0d1c26,.97f), White=RGB(0xf1f6f4), Muted=RGB(0xabbfc3);
const Colour Blue=RGB(0x76d6ff), Red=RGB(0xff8679), Player=RGB(0xffda80), Mint=RGB(0x71e4c1);
Colour Team(const Mark& M) { return M.Kind==Kind::Own ? Player : M.Friend ? Blue : Red; }
FString ShortName(const Mark& M)
{
	FString S=M.Name, Left, Right;
	if (S.Split(TEXT(" ("),&Left,&Right)) S=Left;
	if (M.Kind==Kind::Site)
	{
		if (S.Split(TEXT(" radar"),&Left,&Right) || S.Split(TEXT(" of the "),&Left,&Right)) S=Left;
		if (S.Len()>21 && !M.Model.IsEmpty() && M.Model.Len()<=21) S=M.Model;
		S=S.ToUpper();
	}
	if (M.Kind==Kind::Ground && S.IsNumeric() && M.Model.StartsWith(TEXT("osa"))) S=TEXT("Osa ")+S;
	if (M.Kind==Kind::Air && S.Len()>24 && S.Split(TEXT(": "),&Left,&Right)) S=Right;
	return S;
}
FString Category(Kind K)
{
	switch(K)
	{
	case Kind::Own: return TEXT("PLAYER");
	case Kind::Air: return TEXT("AIRCRAFT");
	case Kind::Missile: return TEXT("MISSILE");
	case Kind::Site: return TEXT("SITE");
	case Kind::Formation: return TEXT("FORMATION");
	default: return TEXT("GROUND");
	}
}

// Use the same drawing calls for the player HUD and unattended layout checks.
struct FMapPaint
{
	AHUD* Hud;
	UFont* Font;
	bool Record;
	double Unit, FontHeight=16.;
	FString Output;
	FMapPaint(AHUD* Client,bool Capture,double UIScale):Hud(Client),Font(GEngine?GEngine->GetMediumFont():nullptr),Record(Capture),Unit(UIScale)
	{
		if (Hud && Font)
		{
			float W=0,H=0;
			Hud->GetTextSize(TEXT("Hg"),W,H,Font,1.f);
			if (H>1.f) FontHeight=H;
		}
	}
	void Stamp(TCHAR Op,V P,V Q,Colour C,double D=0.,const FString& S=FString())
	{
		if (Record) Output+=FString::Printf(TEXT("%c\t%.2f\t%.2f\t%.2f\t%.2f\t%s\t%.2f\t%s\n"),
			Op,P.X,P.Y,Q.X,Q.Y,*C.ToFColorSRGB().ToHex(),D,*S);
	}
	void Box(V P,V Size,Colour C)
	{
		if (Hud) Hud->DrawRect(C,float(P.X),float(P.Y),float(Size.X),float(Size.Y));
		if (Record) Stamp('B',P,Size,C);
	}
	void Line(V P,V Q,Colour C,double Weight=1.)
	{
		if (Hud) Hud->DrawLine(float(P.X),float(P.Y),float(Q.X),float(Q.Y),C,float(Weight));
		if (Record) Stamp('L',P,Q,C,Weight);
	}
	double Width(const FString& S,double Height)
	{
		if (Hud && Font)
		{
			float W=0,H=0;
			Hud->GetTextSize(S,W,H,Font,float(Height*Unit/FontHeight));
			return W;
		}
		return S.Len()*Height*Unit*.495;
	}
	void Text(const FString& S,V P,Colour C,double Size=15.,bool Centre=false)
	{
		if (Centre) P.X-=Width(S,Size)*.5;
		P.Y-=Size*Unit*.5;
		if (Hud && Font) Hud->DrawText(S,C,FMath::RoundToFloat(P.X),FMath::RoundToFloat(P.Y),Font,float(Size*Unit/FontHeight));
		if (Record) Stamp('T',P,V(0.,0.),C,Size*Unit,S);
	}
	void Ring(V P,double Radius,Colour C,double Weight=1.)
	{
		for (int32 I=0;I<24;++I) Line(P+Direction(I*15.)*Radius,P+Direction((I+1)*15.)*Radius,C,Weight);
	}
	void Symbol(V P,const Mark& M,double S,bool Selected)
	{
		const Colour C=Team(M);
		const V D=Direction(M.Heading), R(-D.Y,D.X);
		auto Stroke=[&](V A,V B,Colour Hue,double W)
		{
			Line(P+A*S,P+B*S,ObserverInk,(W+2.8)*S);
			Line(P+A*S,P+B*S,Hue,W*S);
		};
		if (Selected) Ring(P,17.*S,White,1.4*S);
		if (M.Kind==Kind::Missile)
		{
			if (!M.Friend) Stroke(-D*9.-R*3.,-D*9.+R*3.,C,2.);
			Stroke(-D*12.,D*5.,C,2.8);
			Stroke(D*2.-R*3.,D*10.,Player,2.2);
			Stroke(D*2.+R*3.,D*10.,Player,2.2);
			return;
		}
		if (M.Kind==Kind::Air || M.Kind==Kind::Own)
		{
			const bool Me=M.Kind==Kind::Own;
			if (Me) { Ring(P,13.*S,ObserverInk,4.*S); Ring(P,13.*S,C,1.8*S); }
			else Stroke(D*7.,D*20.,C,1.3);
			Stroke(D*9.,-D*(Me?5.:8.),C,2.7);
			Stroke(D*6.,-D*3.+R*8.,C,2.3);
			Stroke(D*6.,-D*3.-R*8.,C,2.3);
			if (!Me) Stroke(-D*7.-R*3.,-D*7.+R*3.,C,1.7);
			if (!M.Friend) Stroke(-D*3.-R*8.,-D*3.+R*8.,C,1.6);
			return;
		}
		if (M.Kind==Kind::Ground) Stroke(D*5.,D*13.,C,1.6);
		if (M.Friend)
		{
			Box(P-V(8.,6.)*S,V(16.,12.)*S,ObserverInk);
			Box(P-V(7.,5.)*S,V(14.,10.)*S,C);
			Box(P-V(5.3,3.3)*S,V(10.6,6.6)*S,ObserverInk);
		}
		else
		{
			for (int32 I=0;I<4;++I) Stroke(Direction(I*90.)*8.,Direction((I+1)*90.)*8.,C,1.8);
		}
		if (M.Kind==Kind::Site) Box(P-V(2.,2.)*S,V(4.,4.)*S,C);
		if (M.Kind==Kind::Formation)
		{
			if (M.Speed>.01)
			{
				Stroke(D*8.,D*21.,C,1.8);
				Stroke(D*21.,D*16.+R*3.,C,1.6);
				Stroke(D*21.,D*16.-R*3.,C,1.6);
			}
			Line(P-V(4.,3.)*S,P+V(4.,3.)*S,C,1.3*S);
			Line(P-V(4.,-3.)*S,P+V(4.,-3.)*S,C,1.3*S);
		}
	}
};
}

void FSimLiveMap::Draw(AHUD& Hud,UCanvas& Surface)
{
	if (Surface.ClipX<1 || Surface.ClipY<1) return;
	const V Actual(Surface.ClipX,Surface.ClipY);
	if (Actual!=Extent) { Extent=Actual; Layout(); }
	Paint(&Hud,false);
}

void FSimLiveMap::Paint(AHUD* Hud,bool bRecord)
{
	FMapPaint D(Hud,bRecord,Scale);
	const double U=Scale,W=Extent.X,H=Extent.Y;
	const auto At=[&](double X,double Y){return V(X,Y)*U;};
	D.Box(V::ZeroVector,Extent,RGB(0x203239));
	const V TL=Lens.Screen(V(ReliefArea.Min.X,ReliefArea.Max.Y)), BR=Lens.Screen(V(ReliefArea.Max.X,ReliefArea.Min.Y));
	if (Hud && Relief.IsValid())
	{
		const V Min(FMath::Max(0.,TL.X),FMath::Max(0.,TL.Y)), Max(FMath::Min(W,BR.X),FMath::Min(H,BR.Y));
		if (Max.X>Min.X && Max.Y>Min.Y)
		{
			const V UV=(Min-TL)/(BR-TL), Size=(Max-Min)/(BR-TL);
			Hud->DrawTexture(Relief.Get(),float(Min.X),float(Min.Y),float(Max.X-Min.X),float(Max.Y-Min.Y),
				float(UV.X),float(UV.Y),float(Size.X),float(Size.Y));
		}
	}
	if (bRecord) D.Stamp('I',TL,BR,White);
	const double Mpp=Lens.Mpp;
	const double Step=Division(82.*U*Mpp);
	const V Lo=Lens.World(V(0.,H)),Hi=Lens.World(V(W,0.));
	for (double E=std::ceil(Lo.X/Step)*Step; E<=Hi.X; E+=Step)
	{
		const double X=Lens.Screen(V(E,0.)).X;
		D.Line(V(X,0.),V(X,H),RGB(0xb6cfc8,.13f));
	}
	for (double N=std::ceil(Lo.Y/Step)*Step; N<=Hi.Y; N+=Step)
	{
		const double Y=Lens.Screen(V(0.,N)).Y;
		D.Line(V(0.,Y),V(W,Y),RGB(0xb6cfc8,.13f));
	}
	const Colour Tints[]={RGB(0x609777,.38f),RGB(0x65b5cd),RGB(0x6cb2ca),RGB(0xb5a6a2,.50f),
		RGB(0xacafa1,.42f),RGB(0xc8b89a,.57f),RGB(0xe5c996,.76f),RGB(0xdae1d8,.74f),RGB(0xb8bfb5,.33f)};
	const double Weights[]={1.,1.6,2.6,1.,1.,1.3,1.9,1.7,.9};
	for (const auto& L:Lines)
	{
		if (L.Layer==8 && Mpp>35.) break;
		if ((L.Layer==4 && Mpp>38.) || (L.Layer==5 && Mpp>400.) || (L.Layer==3 && Mpp>175.)) continue;
		V P=Lens.Screen(L.A), Q=Lens.Screen(L.B);
		if (!Clip(P,Q,Extent)) continue;
		const double Thickness=FMath::Max(.7,Weights[L.Layer]*U*FMath::Clamp(1.22-Mpp*.0014,.62,1.25));
		if (L.Layer==6 || L.Layer==2) D.Line(P,Q,ObserverInk,Thickness+1.2);
		D.Line(P,Q,Tints[L.Layer],Thickness);
	}
	if (bAll && bEnemies)
	{
		for (int32 I=1;I<ContactLine.Num();++I)
		{
			V P=Lens.Screen(ContactLine[I-1]), Q=Lens.Screen(ContactLine[I]);
			if (!Clip(P,Q,Extent)) continue;
			D.Line(P,Q,ObserverInk,4.*U);
			D.Line(P,Q,RGB(0xe5b564,.95f),1.8*U);
		}
	}
	for (const auto& Town:Towns)
	{
		const V P=Lens.Screen(Town.At);
		const double R=FMath::Clamp(Town.Radius/Mpp,2.,75.*U);
		if (P.X<-R || P.Y<-R || P.X>W+R || P.Y>H+R) continue;
		D.Ring(P,R,RGB(0xb6c1b5,.32f),1.3*U);
		D.Box(P-At(2.,2.),At(4.,4.),RGB(0xc9cec1,.75f));
	}
	int32 Friends=0,Enemies=0,Flying=0;
	for (const auto& M:Marks)
	{
		if (M.Kind==EKind::Missile) ++Flying;
		else if (M.Friend) ++Friends;
		else ++Enemies;
		if (!bTrails || !Visible(M)) continue;
		const auto* Path=Trails.Find(M.Key);
		if (!Path) continue;
		for (int32 J=1;J<Path->Points.Num();++J)
		{
			V P=Lens.Screen(Path->Points[J-1].At), Q=Lens.Screen(Path->Points[J].At);
			if (!Clip(P,Q,Extent) || (P-Q).SizeSquared()<.05) continue;
			Colour C=Team(M);
			C.A=float(.1+.78*J/Path->Points.Num());
			D.Line(P,Q,C,1.8*U);
		}
	}
	// Symbols outrank text. Reserve map furniture, then try four label anchors in priority order.
	TArray<FBox2D> Used;
	const int32* Focus=ByKey.Find(Selected.IsEmpty()?Hover:Selected);
	if (Focus) Used.Add(FBox2D(At(12.,68.),At(303.,251.)));
	Used.Add(FBox2D(V(W-78.*U,60.*U),V(W,148.*U)));
	Used.Add(FBox2D(V(0.,H-92.*U),V(240.*U,H)));
	TArray<int32> Order;
	for (int32 K=0;K<Hits.Num();++K)
	{
		Order.Add(K);
		Used.Add(FBox2D(Hits[K].At-At(12.,12.),Hits[K].At+At(Hits[K].Indices.Num()>1?30.:12.,12.)));
	}
	auto Rank=[&](int32 K)
	{
		const auto& M=Marks[Hits[K].Indices[0]];
		return M.Key==Selected ? -2 : M.Key==Hover ? -1 : int32(M.Kind)*2+int32(M.Friend);
	};
	Order.StableSort([&](int32 L,int32 R){return Rank(L)<Rank(R);});
	auto Label=[&](V P,FString Text,Colour C,double FontSize,double Pad,bool Tag)
	{
		if (Text.Len()>28) Text=Text.Left(26)+TEXT("..");
		const V BoxSize(D.Width(Text,FontSize)+10.*U,(FontSize+4.)*U);
		const V Offsets[]={V(Pad,-BoxSize.Y*.5),V(-Pad-BoxSize.X,-BoxSize.Y*.5),
			V(-BoxSize.X*.5,14.*U),V(-BoxSize.X*.5,-14.*U-BoxSize.Y)};
		for (const V& Offset:Offsets)
		{
			const FBox2D Candidate(P+Offset,P+Offset+BoxSize);
			if (Candidate.Min.X<5.*U || Candidate.Max.X>W-5.*U || Candidate.Min.Y<64.*U || Candidate.Max.Y>H-40.*U) continue;
			bool Clear=true;
			for (const auto& Box:Used) if (Box.Intersect(Candidate)) {Clear=false; break;}
			if (!Clear) continue;
			Used.Add(Candidate.ExpandBy(U));
			if (Tag) D.Box(Candidate.Min,BoxSize,RGB(0x0a171f,.84f));
			else D.Text(Text,Candidate.Min+V(6.*U,BoxSize.Y*.5+U),ObserverInk,FontSize);
			D.Text(Text,Candidate.Min+V(5.*U,BoxSize.Y*.5),C,FontSize);
			break;
		}
	};
	for (int32 K:Order)
	{
		const auto& Hit=Hits[K];
		const auto& M=Marks[Hit.Indices[0]];
		const bool Important=Rank(K)<=1;
		const bool Cluster=Hit.Indices.Num()>1;
		if (!Important && (M.Kind==EKind::Ground || M.Kind==EKind::Site) &&
			((Mpp>90. && Cluster) || Mpp>180. || Used.Num()>Hits.Num()+23)) continue;
		if (!Important && (!bLabels || (Mpp>130. && Cluster && M.Kind==EKind::Formation))) continue;
		const FString Title=Cluster && M.Kind==EKind::Site && !Important ? M.Model.ToUpper() : ShortName(M);
		Label(Hit.At,Title.IsEmpty()?Category(M.Kind):Title,Team(M),Important?16.:14.,(Hit.Indices.Num()>1?34.:16.)*U,true);
	}
	for (const auto& Town:Towns)
	{
		if (Town.Radius/Mpp<2.2 && Town.Radius<1500.) continue;
		Label(Lens.Screen(Town.At),Town.Label,RGB(0xd6ded6),Town.Radius>1600.?18.:14.,14.*U,false);
	}
	for (int32 K=Order.Num()-1;K>=0;--K)
	{
		const auto& Hit=Hits[Order[K]];
		const auto& M=Marks[Hit.Indices[0]];
		D.Symbol(Hit.At,M,U,M.Key==Selected || M.Key==Hover);
		if (Hit.Indices.Num()>1)
		{
			const FString Count=FString::FromInt(Hit.Indices.Num());
			const double Size=D.Width(Count,13.)+6.*U;
			D.Box(Hit.At+At(8.,-12.),V(Size,15.*U),Team(M));
			D.Text(Count,Hit.At+At(11.,-4.5),ObserverInk,13.);
		}
	}


	if (bRuler && Points)
	{
		const V P=Lens.Screen(A), Q=Lens.Screen(B);
		V Start=P,Stop=Q;
		if (Clip(Start,Stop,Extent))
		{
			D.Line(Start,Stop,ObserverInk,4.*U);
			D.Line(Start,Stop,Player,1.9*U);
			for (V Pt:{P,Q}) D.Ring(Pt,5.*U,Player,2.*U);
			const double Bearing=FMath::Fmod(FMath::RadiansToDegrees(std::atan2(B.X-A.X,B.Y-A.Y))+360.,360.);
			const FString Value=FString::Printf(TEXT("%s    %03d deg"),*Distance((B-A).Size()),FMath::RoundToInt(Bearing)%360);
			const V Mid=(Start+Stop)*.5;
			D.Box(Mid-At(83.,13.),At(166.,26.),ObserverInk);
			D.Text(Value,Mid,Player,16.,true);
		}
	}
	// North arrow and a scale derived from the same projection as the symbols.
	const V North(W-41.*U,100.*U);
	D.Box(North-At(19.,30.),At(38.,63.),Panel);
	D.Text(TEXT("N"),North-At(0.,17.),White,16.,true);
	D.Line(North-At(0.,5.),North+At(0.,22.),White,2.*U);
	D.Line(North-At(0.,5.),North+At(-7.,10.),White,2.*U);
	D.Line(North-At(0.,5.),North+At(7.,10.),White,2.*U);
	const double Bar=Step/Mpp;
	const V Foot(23.*U,H-52.*U);
	D.Box(Foot-At(10.,29.),At(21.,42.)+V(Bar,0.),Panel);
	D.Text(Distance(Step),Foot-At(0.,17.),White,14.);
	for (int32 J=0;J<4;++J) D.Box(Foot+V(Bar*J*.25,0.),V(Bar*.25,4.*U),J%2?Muted:White);
	if (Focus)
	{
		const auto& M=Marks[*Focus];
		const Colour Col=Team(M);
		const bool Pinned=!Selected.IsEmpty();
		D.Box(At(14.,70.),At(280.,Pinned?173.:134.),Panel);
		D.Box(At(14.,70.),At(3.,Pinned?173.:134.),Col);
		D.Text(FString::Printf(TEXT("%s   /   %s"),M.Friend?TEXT("FRIENDLY"):TEXT("ENEMY"),*Category(M.Kind)),At(30.,90.),Col,14.);
		auto FitText=[&](FString S,double Height)
		{
			if (D.Width(S,Height)<=249.*U) return S;
			while (S.Len()>1 && D.Width(S+TEXT("..."),Height)>249.*U) S.LeftChopInline(1);
			return S+TEXT("...");
		};
		D.Text(FitText(ShortName(M),20.),At(30.,116.),White,20.);
		D.Text(FitText(M.Model.IsEmpty()?Category(M.Kind):M.Model,14.),At(30.,139.),Muted,14.);
		const bool Airborne=M.Kind==EKind::Air || M.Kind==EKind::Missile;
		const FString Stats=Airborne ? FString::Printf(TEXT("%03d deg    %.0f m    %.0f km/h"),FMath::RoundToInt(M.Heading)%360,M.Alt,M.Speed*3.6) :
			M.Speed>.01 ? FString::Printf(TEXT("%03d deg    %.1f km/h"),FMath::RoundToInt(M.Heading)%360,M.Speed*3.6) :
			FString::Printf(TEXT("E  %.2f km     N  %.2f km"),M.At.X*.001,M.At.Y*.001);
		D.Text(Stats,At(30.,164.),White,15.);
		D.Text(Crowd>1?TEXT("Click again to cycle this stack"):(Pinned?TEXT("Click empty ground to clear"):TEXT("Click to select")),At(30.,187.),Muted,13.);
	}
	// Top command strip. The map never issues commands to the simulation.
	D.Box(V::ZeroVector,V(W,59.*U),ObserverInk);
	D.Box(V(0.,58.*U),V(W,U),RGB(0x48636b));
	D.Box(At(16.,14.),At(4.,31.),Mint);
	D.Text(TEXT("PANNONIA"),At(29.,21.),White,21.);
	D.Text(bAll?TEXT("LIVE MAP    /    ALL SIDES"):TEXT("LIVE MAP    /    ALLIES"),At(29.,40.),Mint,12.);
	for (const auto& Btn:Buttons)
	{
		FString Title;
		bool On=false;
		Colour Hue=Mint;
		switch(Btn.Id)
		{
		case 1: Title=FString::Printf(TEXT("FRIENDLY  %d"),Friends); On=bFriends; Hue=Blue; break;
		case 2: Title=bAll ? FString::Printf(TEXT("ENEMY  %d"),Enemies) : FString(TEXT("RESTRICTED")); On=bEnemies && bAll; Hue=Red; break;
		case 3: Title=FString::Printf(TEXT("MISSILES  %d"),Flying); On=bMissiles; Hue=Player; break;
		case 4: Title=TEXT("LABELS"); On=bLabels; break;
		case 5: Title=TEXT("TRAILS"); On=bTrails; break;
		case 6: Title=TEXT("RULER"); On=bRuler; break;
		case 7: Title=bAutoFit ? TEXT("AUTO FIT") : TEXT("FIT ALL"); On=bAutoFit; break;
		case 8: Title=TEXT("HOME"); break;
		case 9: Title=bFollow?TEXT("F    STOP FOLLOWING"):TEXT("F    FOLLOW SELECTION"); On=bFollow; break;
		}
		const bool Hot=Btn.Box.IsInside(Mouse);
		D.Box(Btn.Box.Min,Btn.Box.GetSize(),Hot ? RGB(0x39525d) : On ? RGB(0x223642) : RGB(0x172732));
		if (On) D.Box(V(Btn.Box.Min.X,Btn.Box.Max.Y-2.*U),V(Btn.Box.GetSize().X,2.*U),Hue);
		D.Text(Title,Btn.Box.GetCenter(),On?Hue:Hot?White:Muted,14.,true);
	}
	D.Text(bPaused?TEXT("PAUSED"):Clock,V(W-88.*U,29.*U),bPaused?Player:White,15.,true);
	D.Box(V(0.,H-34.*U),V(W,34.*U),ObserverInk);
	const double Y=H-17.*U;
	D.Text(TEXT("F10  /  ESC     RETURN"),V(16.*U,Y),Mint,14.);
	D.Text(bRuler ? TEXT("Click two points to measure     R  Cancel ruler") :
		TEXT("Wheel  Zoom      Right drag  Pan      Click  Select / cycle      F  Follow      R  Ruler"),
		V(214.*U,Y),Muted,14.);
	D.Text(Coordinate,V(W-125.*U,Y),White,14.,true);
#if WITH_DEV_AUTOMATION_TESTS
	if (bRecord) FFileHelper::SaveStringToFile(D.Output,*(CheckPath/FString::Printf(TEXT("map-%04d.tsv"),LastCheck)),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
#endif
}
