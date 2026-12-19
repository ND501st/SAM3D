#include "SimEntityActor.h"
#include "SimFlightArt.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "SimBasicModels.h"
#include "SimPu12MastComponent.h"
#include "SimWorldSubsystem.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

// The effects' subsystem (u1's USimFxSubsystem: the wrecks' falls) arrives with the weapons effects; until its header is
// in, a destroyed aircraft simply hides.
#if __has_include("SimFxSubsystem.h")
#include "SimFxSubsystem.h"
#define SIM_ENTITY_HAS_FX_SUBSYSTEM 1
#else
#define SIM_ENTITY_HAS_FX_SUBSYSTEM 0
#endif

ASimEntityActor::ASimEntityActor()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetRelativeRotation(FRotator(-90.0, 0.0, 0.0));  // cone tip (+Z) -> +X

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		BoxMesh = CubeMesh.Object;
	}
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));
	if (ConeMesh.Succeeded())
	{
		Mesh->SetStaticMesh(ConeMesh.Object);
	}
}

void ASimEntityActor::UseGroundStandIn()
{
	if (BoxMesh != nullptr)
	{
		Mesh->SetStaticMesh(BoxMesh);
		Mesh->SetRelativeRotation(FRotator::ZeroRotator);
		Mesh->SetRelativeLocation(FVector(0.0, 0.0, 50.0));  // the box stands on the ground
	}
}

bool ASimEntityActor::UseBasicModel(const FString& ModelId)
{
	if (ModelId.IsEmpty() || ModelId == BasicModel)
	{
		return !ModelId.IsEmpty();
	}
	if (FSimBasicModels::Library() == nullptr || FSimBasicModels::Library()->Find(TCHAR_TO_UTF8(*ModelId)) != nullptr)
	{
		FSimBasicModels::RemoveTurningAntennas(this);  // the old model's: its parts go below
	}
	TArray<UStaticMeshComponent*> Parts;
	if (FSimBasicModels::Build(ModelId, Root, &Parts) == 0)
	{
		return false;
	}
	FlightArt.Reset();
	for (TObjectPtr<UStaticMeshComponent>& Old : ModelParts)
	{
		if (Old != nullptr)
		{
			Old->DestroyComponent();
		}
	}
	ModelParts.Reset();
	for (UStaticMeshComponent* P : Parts)
	{
		ModelParts.Add(P);
	}
	Mesh->SetVisibility(false);
	BasicModel = ModelId;
	return true;
}

void ASimEntityActor::UseOsaStandIn()
{
	if (BoxMesh == nullptr)
	{
		return;
	}
	// The own vehicle's placeholder proportions (SimOsaVehicle): hull 9.1 x 2.8 x 1.6 m, turret 2.4 x 2.0 x 1.2 m, the
	// search antenna folded down on the turret.
	struct Part
	{
		FVector SizeM;
		FVector CentreM;
	};
	const Part Parts[] = {{FVector(9.1, 2.8, 1.6), FVector(0.0, 0.0, 1.4)}, {FVector(2.4, 2.0, 1.2), FVector(-1.0, 0.0, 2.8)},
		{FVector(1.4, 2.4, 0.2), FVector(-1.6, 0.0, 3.5)}};
	Mesh->SetStaticMesh(BoxMesh);
	Mesh->SetRelativeRotation(FRotator::ZeroRotator);
	Mesh->SetRelativeScale3D(Parts[0].SizeM);
	Mesh->SetRelativeLocation(Parts[0].CentreM * 100.0);
	for (int32 I = 1; I < 3; ++I)
	{
		UStaticMeshComponent* Box = NewObject<UStaticMeshComponent>(this);
		Box->SetupAttachment(Root);
		Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Box->SetStaticMesh(BoxMesh);
		Box->RegisterComponent();
		Box->SetRelativeScale3D(Parts[I].SizeM);
		Box->SetRelativeLocation(Parts[I].CentreM * 100.0);
	}
}

bool ASimEntityActor::UseVehicleModel(const FString& Kind)
{
	if (Kind==TEXT("command_post") && FPaths::FileExists(FPaths::ProjectDir()/TEXT("../../build/placement/runtime/fleet_pu12m.mesh")) &&
		!FParse::Param(FCommandLine::Get(),TEXT("SimPannoniaLegacy")) && UseBasicModel(TEXT("pu12m")))
	{
		if (!Mast)
		{
			Mast=NewObject<USimPu12MastComponent>(this,TEXT("Pu12Mast"));
			Mast->SetupAttachment(Root);
			Mast->RegisterComponent();
		}
		return true;
	}
	const FString RoadModel = Kind == TEXT("reload") ? TEXT("tzm_9t217") : Kind == TEXT("fuel") ? TEXT("atz_38") : TEXT("");
	if (!RoadModel.IsEmpty() && !FParse::Param(FCommandLine::Get(), TEXT("SimPannoniaLegacy")) &&
		FPaths::FileExists(FPaths::ProjectDir() / TEXT("../../build/placement/runtime") / (TEXT("fleet_") + RoadModel + TEXT(".motion"))) &&
		UseBasicModel(RoadModel)) return true;
	const TCHAR* Path = Kind == TEXT("reload") ? TEXT("/Game/SAM3D/Vehicles/SM_TZM_9T217.SM_TZM_9T217")
		: Kind == TEXT("fuel") ? TEXT("/Game/SAM3D/Vehicles/SM_ATZ_38_131.SM_ATZ_38_131")
		: Kind == TEXT("command_post") ? TEXT("/Game/SAM3D/Vehicles/SM_PU12M.SM_PU12M")
		: nullptr;
	if (Path == nullptr)
	{
		return false;
	}
	UStaticMesh* Model = LoadObject<UStaticMesh>(nullptr, Path);
	if (Model == nullptr)
	{
		return false;
	}
	Mesh->SetStaticMesh(Model);
	Mesh->SetRelativeRotation(FRotator::ZeroRotator);
	Mesh->SetRelativeLocation(FVector::ZeroVector);
	if (Kind == TEXT("command_post") && Mast == nullptr)
	{
		// The PU-12M's moving parts: the mast's sections, the guys, the AB-1 set (tools/blender/pu12m_model.py).
		Mast = NewObject<USimPu12MastComponent>(this, TEXT("Pu12Mast"));
		Mast->SetupAttachment(Mesh);
		Mast->RegisterComponent();
	}
	return true;
}

FVector ASimEntityActor::GroundBelow(const FVector& At, const USimWorldSubsystem& Sim)
{
	// One ground (roadmap R5): on a map's level the map's drawn ground at this east and north, the very triangles the sim
	// samples, so a battery row's ground point is already on it.
	FVector Ground;
	if (Sim.GetGroundMap() != nullptr && Sim.GroundAt(At, Ground, &GroundNormal, this))
	{
		return Ground;
	}
	// A level without a map actor (Cesium's tiles, which load late): a ground-only trace from 3 km over (GroundAt's
	// fallback), made again every half second or once it has moved more than a metre; between, the offset found is kept.
	UWorld* MyWorld = GetWorld();
	const double Now = MyWorld != nullptr ? MyWorld->GetTimeSeconds() : 0.0;
	if (MyWorld != nullptr && (LastGroundTraceSeconds < 0.0 || Now - LastGroundTraceSeconds >= 0.5 ||
								  FVector::DistSquared(At, LastGroundTraceFrom) > 100.0 * 100.0))
	{
		LastGroundTraceSeconds = Now;
		LastGroundTraceFrom = At;
		GroundOffset = FVector::ZeroVector;
		GroundNormal = FVector::UpVector;
		if (Sim.GroundAt(At, Ground, &GroundNormal, this))
		{
			GroundOffset = Ground - At;
		}
	}
	return At + GroundOffset;
}

void ASimEntityActor::DarkenAsWreck()
{
	if (bDarkened)
	{
		return;
	}
	bDarkened = true;
	UMaterialInterface* Dark = FSimBasicModels::ColourMaterial(FString(TEXT("#2b2a28")));
	if (Dark == nullptr)
	{
		return;
	}
	auto Paint = [Dark](UStaticMeshComponent* C)
	{
		if (C != nullptr)
		{
			for (int32 I = 0; I < FMath::Max(1, C->GetNumMaterials()); ++I)
			{
				C->SetMaterial(I, Dark);
			}
		}
	};
	Paint(Mesh);
	for (TObjectPtr<UStaticMeshComponent>& Part : ModelParts)
	{
		Paint(Part.Get());
	}
}

void ASimEntityActor::FollowWreck(const USimWorldSubsystem& Sim)
{
	FlightArt.Reset();
#if SIM_ENTITY_HAS_FX_SUBSYSTEM
	const USimFxSubsystem* Fx = GetWorld() != nullptr ? GetWorld()->GetSubsystem<USimFxSubsystem>() : nullptr;
	FVector Loc;
	FRotator Rot;
	bool bVisible = false;
	if (Fx != nullptr && Fx->GetWreckPose(EntityId, Loc, Rot, bVisible))
	{
		bWreckSeen = true;
		if (bVisible)
		{
			// Falling, burning: drawn where its wreck is, blackened.
			DarkenAsWreck();
			SetActorLocationAndRotation(Loc, Rot);
			SetActorHiddenInGame(false);
		}
		else if (bHideWhenInactive)
		{
			SetActorHiddenInGame(true);  // down: the impact's explosion and smoke take its place
		}
		return;
	}
#endif
	// No wreck (yet): the effects may hear of the kill a frame after this actor does (their subsystem ticks after the
	// actors), so it stays where it was drawn for two frames before it hides; not a blink out and back.
	if (bHideWhenInactive && (bWreckSeen || GFrameCounter - InactiveSinceFrame > 2))
	{
		SetActorHiddenInGame(true);
	}
	// Its wreck has come and gone, or none came in 5 s of sim time (no effects): nothing more to draw, ever (an aircraft
	// destroyed stays destroyed in its world), so it stops ticking. Sim time: a paused game still waits for the wreck.
	if (bWreckSeen || Sim.GetSimTimeSeconds() - InactiveSinceSimSeconds > 5.0)
	{
		SetActorTickEnabled(false);
	}
}

// Generic retractable gear for the flight-line stand-ins. Dimensions are visual game values.
void ASimEntityActor::DrawFlightGear(double Extension)
{
	if (FMath::IsNearlyEqual(DrawnExtension, Extension, .0001)) return;
	DrawnExtension = Extension;
	if (FlightGear.IsEmpty())
	{
		if (Extension <= 0.) return;
		UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		if (!Cylinder) return;
		for (int32 I=0; I<9; ++I)
		{
			UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
			Part->SetupAttachment(Root);
			Part->SetStaticMesh(Cylinder);
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part->SetMaterial(0,FSimBasicModels::ColourMaterial(FString(I%3==1 ? TEXT("#222222") : TEXT("#777973"))));
			Part->RegisterComponent();
			FlightGear.Add(Part);
		}
	}
	for (int32 I=0; I<FlightGear.Num(); ++I)
	{
		UStaticMeshComponent* Part = FlightGear[I];
		Part->SetVisibility(Extension > .01);
		if (Extension <= .01) continue;
		const bool bFront = I < 3;
		const bool bLeg = I%3 == 0;
		// Game rig dimensions in cm. Main struts hinge inside the fuselage
		// and rotate out to the axle, so they never pierce the upper wing.
		struct FStance { double Nose, Main, HalfTrack, NoseTyre, MainTyre; };
		const FStance Fit = BasicModel.StartsWith(TEXT("mig23")) ? FStance{460.,-115.,182.,55.,84.} :
			BasicModel.StartsWith(TEXT("su22")) ? FStance{430.,-130.,188.,56.,83.} :
			BasicModel == TEXT("l39") ? FStance{298.,-85.,116.,42.,58.} :
			BasicModel == TEXT("an26") ? FStance{585.,-165.,320.,65.,95.} :
			BasicModel == TEXT("an2") ? FStance{-445.,112.,160.,38.,77.} :
			FStance{385.,-110.,148.,52.,72.};
		const double X = bFront ? Fit.Nose : Fit.Main;
		const double Side = I<6 ? -1. : 1.;
		const double Diameter = bFront ? Fit.NoseTyre : Fit.MainTyre;
		const FVector Hinge(X,bFront ? 0. : Side*36.,-27.);
		const FVector Extended(X,bFront ? 0. : Side*Fit.HalfTrack,Diameter*.5-180.);
		const FVector Stowed(X+(bFront ? -85. : 82.),Hinge.Y,-16.);
		const FVector Axle = FMath::Lerp(Stowed,Extended,Extension);
		Part->SetRelativeLocation(bLeg ? .5*(Hinge+Axle) : Axle);
		if (bLeg)
		{
			Part->SetRelativeRotation(FRotationMatrix::MakeFromZ(Hinge-Axle).Rotator());
			Part->SetRelativeScale3D(FVector(.12,.12,(Hinge-Axle).Size()*.01));
		}
		else
		{
			const double D = Diameter*(I%3==1 ? .01 : .005);
			Part->SetRelativeScale3D(FVector(D,D,I%3==1 ? .21 : .23));
			Part->SetRelativeRotation(FRotator(0.,0.,90.));
		}
	}
}

// The drogue centre is 30 m aft and 4 m below the donor. The receiver's
// extended probe ends 9 m forward. The simulation owns both aircraft poses.
void ASimEntityActor::DrawRefuelling(bool bHose, bool bProbe)
{
	const bool bShow = bHose || bProbe;
	if (!FuelRig.IsEmpty())
	{
		if (FuelRig[0]->IsVisible()!=bShow)
			for (auto& Item : FuelRig) Item->SetVisibility(bShow);
		return;
	}
	if (!bShow) return;
	auto* Cylinder=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (!Cylinder) return;
	auto Tube=[&](FVector A, FVector B, double Width, const TCHAR* Colour)
	{
		auto* Section=NewObject<UStaticMeshComponent>(this);
		Section->SetupAttachment(Root);
		Section->SetStaticMesh(Cylinder);
		Section->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Section->SetMaterial(0,FSimBasicModels::ColourMaterial(FString(Colour)));
		Section->SetRelativeLocation((A+B)*.5);
		Section->SetRelativeRotation(FRotationMatrix::MakeFromZ(B-A).Rotator());
		Section->SetRelativeScale3D(FVector(Width,Width,(B-A).Size()*.01));
		Section->RegisterComponent();
		FuelRig.Add(Section);
	};
	if (bProbe)
	{
		Tube({370.,-36.,20.},{690.,-62.,0.},.17,TEXT("#859083"));
		Tube({690.,-62.,0.},{880.,0.,0.},.13,TEXT("#afb1a7"));
		Tube({880.,0.,0.},{910.,0.,0.},.20,TEXT("#262724"));
		return;
	}
	Tube({-270.,0.,-136.},{-650.,0.,-136.},.71,TEXT("#747b6b"));
	FVector Prev(-650.,0.,-136.);
	for (int32 I=1; I<=16; ++I)
	{
		const double U=I/16.;
		const FVector Next(-650.-2260.*U,0.,-136.-264.*U-105.*FMath::Sin(PI*U));
		Tube(Prev,Next,.125,I%4==0 ? TEXT("#d9bf85") : TEXT("#242629"));
		Prev=Next;
	}
	Tube(Prev,{-2970.,0.,-400.},.37,TEXT("#999b93"));
	FVector Edge(-3000.,65.,-400.);
	for (int32 I=1;I<=16;++I)
	{
		const double Angle=I*PI/8.;
		const FVector Rim(-3000.,65.*FMath::Cos(Angle),-400.+65.*FMath::Sin(Angle));
		Tube(Edge,Rim,.125,TEXT("#ede2c3"));
		Tube(Prev,Rim,.062,TEXT("#979d9c"));
		Edge=Rim;
	}
}

void ASimEntityActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UWorld* MyWorld = GetWorld();
	const USimWorldSubsystem* Sim = MyWorld ? MyWorld->GetSubsystem<USimWorldSubsystem>() : nullptr;
	if (Sim == nullptr)
	{
		return;
	}
	// The frame's one snapshot (no copy); an id it has never listed falls back to GetEntityState's not-alive answer.
	const FSimEntityState* State = Sim->FindEntityStateCached(EntityId);
	FSimEntityState Unlisted;
	if (State == nullptr)
	{
		if (!Sim->GetEntityState(EntityId, Unlisted))
		{
			// No longer in the simulation at all (the testbed's waves take the long gone out of the world): hidden.
			if (bHideWhenInactive && !IsHidden())
			{
				SetActorHiddenInGame(true);
			}
			return;
		}
		State = &Unlisted;
	}

	if (State->bAlive)
	{
		// A flight-line pose leaves the list while the airborne target owns the model.
		if (State->bFlightLine)
		{
			if (IsHidden()) SetActorHiddenInGame(false);
			if (!State->bIsGround)
			{
				DrawFlightGear(State->GearExtension);
				DrawRefuelling(State->bHose,State->bProbe);
			}
		}
		if (bReportedInactive)
		{
			RoadPose.Time = -1.;
			// Back in the list: a mover come into sight again, a visitor come back.
			bReportedInactive = false;
			SetActorHiddenInGame(false);
		}
#if SIM_ENTITY_HAS_FX_SUBSYSTEM
		// Down in the effects while the simulation still lists it (their kill event come a step early, or the effects'
		// photographer's shoot-down of a live aircraft): its wreck is drawn, not the aircraft flying on.
		if (!State->bIsMissile && !State->bIsGround)
		{
			const USimFxSubsystem* Fx = MyWorld->GetSubsystem<USimFxSubsystem>();
			FVector WreckAt;
			FRotator WreckRot;
			bool bWreckVisible = false;
			if (Fx != nullptr && Fx->GetWreckPose(EntityId, WreckAt, WreckRot, bWreckVisible))
			{
				FollowWreck(*Sim);
				return;
			}
		}
#endif
		FVector At = Sim->GetRenderLocation(*State);
		FRotator Facing = State->Rotation;
		// The flight line samples bare terrain. MapData raises the taxiway
		// and stands by 25 cm, and the runway by 30 cm. Fade the small
		// visual offset with the gear as the aircraft leaves the pavement.
		if (State->bFlightLine && State->GearExtension > 0.)
		{
			At.Z += 25. * State->GearExtension;
		}
		if (State->bIsGround)
		{
			if (State->Kind == TEXT("wreck") && !bWreckSeen)
			{
				DarkenAsWreck();
				bWreckSeen = true;
			}
			RoadPose.Sample(At, Facing.Yaw, State->SimTimeSeconds, Sim->GetRenderTimeSeconds(), Sim->IsSimPaused() || Sim->IsMirrorOnly());
			At = GroundBelow(At, *Sim);
			// Stand service vehicles also sit on the raised apron. Road traffic uses bare ground.
			if (State->bFlightLine) At.Z += 25.;
			if (GroundNormal.Z > .15) Facing = FRotationMatrix::MakeFromXZ(Facing.Vector(), GroundNormal).Rotator();
		}
		SetActorLocationAndRotation(At, Facing);
		if (!State->bIsGround && !State->bIsMissile && ModelParts.Num()==1 && ModelParts[0] && ModelParts[0]->GetStaticMesh())
		{
			const auto* Camera = UGameplayStatics::GetPlayerCameraManager(this,0);
			const double Range = FlightArt ? 55000.0 : 44000.0;
			if (Camera && FVector::DistSquared(Camera->GetCameraLocation(),At) < Range*Range)
			{
				if (!FlightArt) FlightArt = MakeShared<FSimFlightArt>(ModelParts[0].Get());
				bool bFiring = false;
#if SIM_ENTITY_HAS_FX_SUBSYSTEM
				if (const auto* ArtFx = MyWorld->GetSubsystem<USimFxSubsystem>())
					bFiring = ArtFx->HasGunFlash(EntityId);
#endif
				FlightArt->Update(Sim->GetSimTimeSeconds(),State->Velocity.Size()*.01,State->Rotation,bFiring);
			}
			else FlightArt.Reset();
		}
		if (Mast != nullptr)
		{
			// a battery's post raises its mast and sets the AB-1 out when it deploys, at the mast's own pace
			Mast->SetTargetExtension(State->bDeployed ? 1.f : 0.f);
			Mast->SetGeneratorOut(State->bDeployed);
		}
		return;
	}
	const bool bAircraft = !State->bIsMissile && !State->bIsGround;
	if (!bReportedInactive)
	{
		bReportedInactive = true;
		InactiveSinceSimSeconds = Sim->GetSimTimeSeconds();
		InactiveSinceFrame = GFrameCounter;
		// Hidden where it was last drawn: a finished missile where it burst, not at the origin. A destroyed aircraft is
		// left to its wreck (FollowWreck).
		if (bHideWhenInactive && !bAircraft)
		{
			SetActorHiddenInGame(true);
		}
		OnEntityInactive();
		if (State->bIsMissile && GetClass() == ASimEntityActor::StaticClass())
		{
			SetActorTickEnabled(false);  // a missile's number never flies again
			return;
		}
	}
	if (bAircraft)
	{
		FollowWreck(*Sim);  // shown again, darkened, while its wreck falls
	}
}
