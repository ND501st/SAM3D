#include "SimScenarioDirector.h"
#include "SimPlayerMouse.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "SimRuntimeMesh.h"
#include "SimMapAssets.h"
#include "simcore/scenery/map_meshes.hpp"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/HUD.h"
#include "Misc/App.h"
#include "simcore/campaign/mission_session.hpp"
#include "SimFxSubsystem.h"
#include "SimFleetVisuals.h"

#include "SimPositionWork.h"

#include "Cesium3DTileset.h"
#include "CesiumGeoreference.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/DefaultPawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SAM3D.h"
#include "Misc/Paths.h"
#include "Engine/GameInstance.h"
#include "SimAirCampaignSubsystem.h"
#include "SimBasicModels.h"
#include "SimCampaignHUD.h"
#include "SimEntityActor.h"
#include "SimMissionMenuHUD.h"
#include "SimModelGallery.h"
#include "SimOsaVehicle.h"
#include "SimSkyWeatherActor.h"
#include "UnrealClient.h"

namespace
{
const FName SignalPartTag(TEXT("SignalPlant"));
// The same buried runs used by the campaign. Joint markers and terminal
// cabinets are above ground. The cable itself follows the terrain below grade.
void InstallSignalPlant(AActor& Owner,USimWorldSubsystem& Sim)
{
    const auto* Session=Sim.GetCampaignSession();
    const auto* Runner=Sim.GetScenarioRunner();
    if (!Session || !Session->Campaign() || !Runner || !FApp::CanEverRender()) return;
    const auto& War=*Session->Campaign();
    if (!War.Lines().Def().workshops) return;
    const simcore::LocalFrame TheatreFrame(War.Data().theatre.origin),SceneFrame(Runner->Def().origin);
    const auto Ground=[&](simcore::Vec3 V)
    {
        const auto P=simcore::airwar::MoveFrame(TheatreFrame,SceneFrame,V);
        return Sim.ToUnreal(Runner->GroundEnu(P.x,P.y));
    };
    TArray<FTransform> Dark,Stone;
    for (const auto& Run:War.Lines().Cables())
    {
        for (size_t K=1;K<Run.path.size();++K)
        {
            const auto Start=Run.path[K-1],Delta=Run.path[K]-Start;
            const int32 Count=FMath::Max(1,FMath::CeilToInt(Delta.Length()/25.));
            FVector Prev=Ground(Start);
            for (int32 J=1;J<=Count;++J)
            {
                const FVector Next=Ground(Start+Delta*(double(J)/Count));
                const FVector Leg=Next-Prev;
                if (Leg.Size()>1.)
                {
                    Dark.Emplace(Leg.Rotation().Quaternion(),(Prev+Next)*.5-FVector(0,0,85),FVector(Leg.Size()/100.,.055,.055));
                    if (J%40==0 && J<Count)
                    {
                        Stone.Emplace(FQuat::Identity,Next+FVector(0,0,26),FVector(.13,.13,.62));
                        Dark.Emplace(FQuat::Identity,Next+FVector(0,0,48),FVector(.14,.14,.055));
                    }
                }
                Prev=Next;
            }
        }
    }
    for (const auto& Ex:War.Lines().Def().exchanges)
    {
        const FVector Base=Ground(Ex.at);
        Stone.Emplace(FQuat::Identity,Base+FVector(0,0,8),FVector(1.18,.65,.22));
        Dark.Emplace(FQuat::Identity,Base+FVector(0,0,78),FVector(.95,.46,1.18));
        Stone.Emplace(FQuat::Identity,Base+FVector(0,0,140),FVector(1.06,.55,.06));
    }
    using namespace simcore::scenery::map_mesh_detail;
    static UStaticMesh* Shapes[2]={};
    for (int32 I=0;I<2;++I)
    {
        const auto& Items=I?Stone:Dark;
        if (!Items.Num()) continue;
        if (!Shapes[I])
        {
            const Colour Tint=I?Colour{.36f,.34f,.28f}:Colour{.045f,.058f,.042f};
            TArray<simcore::scenery::TriMesh> Meshes;
            Meshes.Add(UnitBox(Tint,Tint));
            Shapes[I]=FSimRuntimeMesh::Build(Meshes,I?TEXT("LinePost"):TEXT("LineSheath"),FSimMapAssets::Material(),TArrayView<const float>());
        }
        if (!Shapes[I]) continue;
        auto* Component=NewObject<UHierarchicalInstancedStaticMeshComponent>(&Owner);
        Component->ComponentTags.Add(SignalPartTag);
        Component->SetStaticMesh(Shapes[I]);
        Component->SetCanEverAffectNavigation(false);
        Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Component->SetCullDistances(60000,90000);
        Component->RegisterComponent();
        Component->AddInstances(Items,false,true,false);
    }
}
}

ASimScenarioDirector::ASimScenarioDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	AircraftActorClass = ASimEntityActor::StaticClass();
	MissileActorClass = ASimEntityActor::StaticClass();
	PlayerVehicleClass = ASimOsaVehicle::StaticClass();
}

void ASimScenarioDirector::BeginPlay()
{
	Super::BeginPlay();

	USimWorldSubsystem* Sim = GetWorld()->GetSubsystem<USimWorldSubsystem>();
	if (Sim == nullptr)
	{
		UE_LOG(LogSAM3D, Warning, TEXT("SimWorldSubsystem not available in this world type"));
		return;
	}
	Sim->OnSimEvent.AddDynamic(this, &ASimScenarioDirector::HandleSimEvent);
	Sim->OnDebriefEntry.AddDynamic(this, &ASimScenarioDirector::HandleDebriefEntry);
	// The basic models' checks: -SimModelGallery=<folder>, -SimShots=<folder> (docs/scenery/README.md).
	ASimModelGallery::StartIfAsked(GetWorld());

	// ?SimMenu (the mission's menu: "the missions") opens the missions menu whatever else is asked.
	if (Sim->HasUrlOption(TEXT("SimMenu")))
	{
		ShowMissionMenu();
		return;
	}
	// ?SimWar=new:<adversary> or ?SimWar=continue (track O, O1): the game's campaign, from ?SimSeat (a continue: the save's).
	if (Sim->HasUrlOption(TEXT("SimWar")))
	{
		CampaignWar = Sim->GetLaunchOption(TEXT("SimWar"));
		StartSeat = Sim->GetLaunchOption(TEXT("SimSeat"));
		ScenarioFile = TEXT("(the campaign)");
		CabinFile.Reset();
		bShowEventsOnScreen = false;
		FParse::Value(FCommandLine::Get(), TEXT("SimMenuTest="), MenuTestFolder);
		StartScenario(Sim);
		return;
	}
	// The air war (docs/air_war/): ?SimCampaign shows the campaign screen; ?SimAirWarRaid=<id> plays the raid the campaign
	// wrote for it (Saved/AirWar/), from ?SimSeat. A raid the campaign no longer waits for goes back to the screen.
	USimAirCampaignSubsystem* AirWar = GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<USimAirCampaignSubsystem>() : nullptr;
	if (Sim->HasUrlOption(TEXT("SimCampaign")) || (Sim->HasUrlOption(TEXT("SimAirWarRaid")) && (AirWar == nullptr || !AirWar->IsRaidActive())))
	{
		ShowCampaignScreen();
		return;
	}
	const bool bAirWarRaid = Sim->HasUrlOption(TEXT("SimAirWarRaid")) && AirWar != nullptr && AirWar->IsRaidActive();
	// ?SimMission=<id> (a mission chosen in the menu) plays scenarios/<id>.json, in ?SimVehicle (a battery link) and
	// ?SimSeat. -SimScenario=scenarios/<file>.json plays that scenario instead of the level's (a server or a scripted
	// run). Either way with its own vehicle's cabin.
	const FString Mission = Sim->HasUrlOption(TEXT("SimMission")) ? Sim->GetLaunchOption(TEXT("SimMission")) : FString();
	FString CommandLineScenario;
	const bool bValidMission = !Mission.IsEmpty() && !Mission.Contains(TEXT("/")) && !Mission.Contains(TEXT("\\")) && !Mission.Contains(TEXT(".."));
	if (bAirWarRaid)
	{
		UE_LOG(LogSAM3D, Log, TEXT("Air war raid: %s"), *AirWar->GetRaidScenarioFile());
		ScenarioFile = AirWar->GetRaidScenarioFile();
		CabinFile.Reset();
		bShowEventsOnScreen = false;
		for (const FString& Op : GetWorld()->URL.Op)
		{
			if (Op.StartsWith(TEXT("SimSeat="), ESearchCase::IgnoreCase))
			{
				StartSeat = Op.Mid(8);
			}
		}
	}
	else if (bValidMission)
	{
		UE_LOG(LogSAM3D, Log, TEXT("Mission from the menu: %s"), *Mission);
		ScenarioFile = FString::Printf(TEXT("scenarios/%s.json"), *Mission);
		CabinFile.Reset();
		bShowEventsOnScreen = false;  // played, not debugged: the HUD's radio lines and the debrief at the end, no engineering lines
		for (const FString& Op : GetWorld()->URL.Op)
		{
			if (Op.StartsWith(TEXT("SimSeat="), ESearchCase::IgnoreCase))
			{
				StartSeat = Op.Mid(8);
			}
		}
		FParse::Value(FCommandLine::Get(), TEXT("SimMenuTest="), MenuTestFolder);
	}
	else if (FParse::Value(FCommandLine::Get(), TEXT("SimScenario="), CommandLineScenario) && !CommandLineScenario.IsEmpty())
	{
		UE_LOG(LogSAM3D, Log, TEXT("Scenario from the command line: %s"), *CommandLineScenario);
		ScenarioFile = CommandLineScenario;
		CabinFile.Reset();
	}
	else if (FParse::Value(FCommandLine::Get(), TEXT("-SimAirShots="), CommandLineScenario) && !CommandLineScenario.IsEmpty())
	{
		// The air battle's photographer (roadmap B13): its own air battle when no scenario is named.
		ScenarioFile = TEXT("scenarios/air_battle_shots.json");
		CabinFile.Reset();
		UE_LOG(LogSAM3D, Log, TEXT("The air battle's photographer: %s"), *ScenarioFile);
	}
	else if (FParse::Value(FCommandLine::Get(), TEXT("-SimFxShots="), CommandLineScenario) ||
		FParse::Value(FCommandLine::Get(), TEXT("-SimFxShotsNight="), CommandLineScenario))
	{
		// The effects' photographer (docs/fx/README.md 4.1) shoots in a running scenario: the first practice when none
		// is named (it brings its own aircraft where the scenario has none to shoot).
		ScenarioFile = TEXT("scenarios/osa_practice.json");
		CabinFile.Reset();
		UE_LOG(LogSAM3D, Log, TEXT("The effects' photographer: %s"), *ScenarioFile);
	}
	else if (ShouldShowMissionMenu())
	{
		ShowMissionMenu();
		return;
	}

	if (!ScenarioFile.IsEmpty())
	{
		StartScenario(Sim);
		return;
	}
	Sim->ResetSimulation(OriginLatitudeDeg, OriginLongitudeDeg, OriginAltitudeM);
	if (bStartDemoOnBeginPlay)
	{
		Sim->StartDemoScenario();
	}
}

bool ASimScenarioDirector::ShouldShowMissionMenu() const
{
	const UWorld* World = GetWorld();
	if (World == nullptr || World->GetNetMode() != NM_Standalone)
	{
		return false;  // a server plays its scenario; a client its server's
	}
	return MissionMenu == ESimMissionMenu::Always || (MissionMenu == ESimMissionMenu::StandaloneGame && World->WorldType == EWorldType::Game);
}

void ASimScenarioDirector::ShowMissionMenu()
{
	bMissionMenuShown = true;
	APlayerController* Pc = UGameplayStatics::GetPlayerController(this, 0);
	if (Pc == nullptr)
	{
		return;
	}
	Pc->ClientSetHUD(ASimMissionMenuHUD::StaticClass());
	Pc->SetShowMouseCursor(true);
	Pc->SetIgnoreMoveInput(true);
	Pc->SetIgnoreLookInput(true);
	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	Pc->SetInputMode(Mode);
	UE_LOG(LogSAM3D, Log, TEXT("Missions menu shown"));
}

void ASimScenarioDirector::ShowCampaignScreen()
{
	bMissionMenuShown = true;
	APlayerController* Pc = UGameplayStatics::GetPlayerController(this, 0);
	if (Pc == nullptr)
	{
		return;
	}
	Pc->ClientSetHUD(ASimCampaignHUD::StaticClass());
	Pc->SetShowMouseCursor(true);
	Pc->SetIgnoreMoveInput(true);
	Pc->SetIgnoreLookInput(true);
	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	Pc->SetInputMode(Mode);
	UE_LOG(LogSAM3D, Log, TEXT("Air war: campaign screen shown"));
}

void ASimScenarioDirector::StartScenario(USimWorldSubsystem* Sim)
{
	FString Error;
	const bool bCampaign = !CampaignWar.IsEmpty();
	if (bCampaign ? !Sim->StartCampaign(CampaignWar, StartSeat, Error) : !Sim->LoadScenario(ScenarioFile, Error))
	{
		UE_LOG(LogSAM3D, Warning, TEXT("%s failed to load: %s"), bCampaign ? TEXT("The campaign") : TEXT("Scenario"), *Error);
		if (GEngine != nullptr)
		{
			GEngine->AddOnScreenDebugMessage(-1, 30.0f, FColor::Red,
				FString::Printf(TEXT("%s failed to load: %s"), bCampaign ? TEXT("The campaign") : TEXT("Scenario"), *Error));
		}
		if (bCampaign)
		{
			ShowMissionMenu();  // back to the menu, not an empty level
		}
		return;
	}
	if (bCampaign)
	{
		StartSeat = Sim->GetCampaignSeat();  // a continue's seat is the save's
	}
	const FString Cabin = CabinFile.IsEmpty() ? Sim->GetDefaultCabinFile() : (CabinFile == TEXT("none") ? FString() : CabinFile);
	if (!Cabin.IsEmpty() && !Sim->LoadCabin(Cabin, Error) && GEngine != nullptr)
	{
		GEngine->AddOnScreenDebugMessage(-1, 30.0f, FColor::Red, FString::Printf(TEXT("Cabin failed to load: %s"), *Error));
	}
	if (bUseCesiumGeoreference)
	{
		if (ACesiumGeoreference* Geo = ACesiumGeoreference::GetDefaultGeoreferenceForActor(this))
		{
			// Put the Unreal origin on the scenario origin, so the sim's local frame and Cesium agree.
			Geo->SetOriginLongitudeLatitudeHeight(Sim->GetOriginLongitudeLatitudeHeight());
			Sim->SetGeoreference(Geo);
		}
	}
	// After the georeference moves: CesiumSunSky turns its own sun by its clock when the globe moves under it.
	FindLevelSun();
	// ?SimTutorial=tutorials/<file>.json (the missions menu's tutorial) or -SimTutorial=: the guide over the scenario.
	const FString Guide = Sim->GetLaunchOption(TEXT("SimTutorial"));
	if (!Guide.IsEmpty())
	{
		if (!Guide.StartsWith(TEXT("tutorials/")) || Guide.Contains(TEXT("..")) || Guide.Contains(TEXT("\\")))
		{
			UE_LOG(LogSAM3D, Warning, TEXT("Tutorial '%s' refused: a guide is tutorials/<file>.json"), *Guide);
		}
		else if (!Sim->LoadTutorial(Guide, Error) && GEngine != nullptr)
		{
			GEngine->AddOnScreenDebugMessage(-1, 30.0f, FColor::Red, FString::Printf(TEXT("Tutorial failed to load: %s"), *Error));
		}
	}
	if (bSpawnPlayerVehicle)
	{
		SpawnPlayerVehicle(Sim);
	}
}

void ASimScenarioDirector::SpawnPlayerVehicle(USimWorldSubsystem* Sim)
{
	UClass* Class = PlayerVehicleClass ? PlayerVehicleClass.Get() : ASimOsaVehicle::StaticClass();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// At the scenario's position, facing its true heading (converted: with Cesium, Unreal X isn't north).
	const FRotator Facing(0.0, Sim->HeadingToYawDeg(Sim->GetUnitLocation(), Sim->GetUnitHeading()), 0.0);
	ASimOsaVehicle* Vehicle = GetWorld()->SpawnActor<ASimOsaVehicle>(Class, Sim->GetUnitLocation(), Facing, Params);
	APlayerController* Pc = UGameplayStatics::GetPlayerController(this, 0);
	if (Vehicle != nullptr && Pc != nullptr)
	{
		// The game mode's stand-in (a floating sphere) is left behind when the player takes the vehicle: remove it.
		APawn* StandIn = Pc->GetPawn();
		Pc->Possess(Vehicle);
		if (Pc->IsLocalController())
		{
			Pc->ResetIgnoreLookInput();
			Pc->ResetIgnoreMoveInput();
			SimPlayerMouse::Resume(Pc);
		}
		if (StandIn != nullptr && StandIn != Vehicle && StandIn->IsA<ADefaultPawn>())
		{
			StandIn->Destroy();
		}
	}
	PlayerVehicle = Vehicle;
	if (Vehicle != nullptr && !StartSeat.IsEmpty())
	{
		Vehicle->StartInSeat(StartSeat);
	}
	// -SimInstructor: start with the trainer's instructor panel open (roadmap 10.3; F9 in the game).
	if (Vehicle != nullptr && FParse::Param(FCommandLine::Get(), TEXT("SimInstructor")))
	{
		Vehicle->SetInstructorOpen(true);
	}
	// -SimCabinShots=<folder>: photograph every seat and instrument of the cabin (after -SimShotDelay= seconds, default
	// 20), then quit. With -game -RenderOffscreen, a run checked from its pictures alone.
	FString ShotFolder;
	if (Vehicle != nullptr && FParse::Value(FCommandLine::Get(), TEXT("SimCabinShots="), ShotFolder) && !ShotFolder.IsEmpty())
	{
		float Delay = 20.0f;
		FParse::Value(FCommandLine::Get(), TEXT("SimShotDelay="), Delay);
		Vehicle->StartCabinShots(ShotFolder, Delay);
		return;
	}
	const FString TourEnv = FPlatformMisc::GetEnvironmentVariable(TEXT("SAM3D_CABIN_TOUR"));
	if (Vehicle != nullptr && (bCabinTour || !TourEnv.IsEmpty()))
	{
		const float Seconds = TourEnv.IsEmpty() ? CabinTourSecondsPerView : FCString::Atof(*TourEnv);
		Vehicle->StartCabinTour(Seconds > 0.0f ? Seconds : CabinTourSecondsPerView);
	}
}

void ASimScenarioDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* MyWorld = GetWorld())
	{
		if (USimWorldSubsystem* Sim = MyWorld->GetSubsystem<USimWorldSubsystem>())
		{
			Sim->OnSimEvent.RemoveDynamic(this, &ASimScenarioDirector::HandleSimEvent);
			Sim->OnDebriefEntry.RemoveDynamic(this, &ASimScenarioDirector::HandleDebriefEntry);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void ASimScenarioDirector::FindLevelSun()
{
	LevelSun.Reset();
	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}
	if (TActorIterator<ASimSkyWeatherActor>(World))
	{
		return;  // the sky actor turns its own sun by the scenario's clock
	}
	// Any actor's atmosphere sun: a DirectionalLight actor's, or a component of another (OsaPractice's is CesiumSunSky's,
	// which no ADirectionalLight iterator finds: its sun stood at Cesium's own clock and 111000 lux).
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		TInlineComponentArray<UDirectionalLightComponent*> Lights(*It);
		for (UDirectionalLightComponent* Light : Lights)
		{
			if (Light == nullptr || !Light->IsUsedAsAtmosphereSunLight() || !Light->IsRegistered())
			{
				continue;
			}
			if (Light->GetMobility() != EComponentMobility::Movable)
			{
				Light->SetMobility(EComponentMobility::Movable);  // no static lighting in the project: nothing baked is lost
			}
			const float OwnLux = Light->Intensity;
			if (LevelSunLux > 0.0f)
			{
				Light->SetIntensity(LevelSunLux);
			}
			LevelSun = Light;
			NextLevelSunAt = 0.0f;
			UE_LOG(LogSAM3D, Log, TEXT("Sky: the level's sun %s.%s follows the scenario's sun, at %.0f lux (the level's own %.0f)"),
				*It->GetName(), *Light->GetName(), Light->Intensity, OwnLux);
			UpdateLevelSun();
			return;
		}
	}
}

void ASimScenarioDirector::ForgetScenarioActors()
{
    for (auto* Part:GetComponentsByTag(UHierarchicalInstancedStaticMeshComponent::StaticClass(),SignalPartTag))
        Part->DestroyComponent();
	int32 Gone = 0;
	for (TPair<int32, TObjectPtr<ASimEntityActor>>& It : SpawnedActors)
	{
		if (It.Value != nullptr)
		{
			It.Value->Destroy();
			++Gone;
		}
	}
	SpawnedActors.Empty();
	for (TObjectPtr<ASimPositionWork>& Work : PositionWorks)
	{
		if (Work != nullptr)
		{
			Work->Destroy();
		}
	}
	PositionWorks.Empty();
	for (TObjectPtr<AActor>& Site : NeighbourSites)
	{
		if (Site != nullptr)
		{
			Site->Destroy();
		}
	}
	if (USimFxSubsystem* Fx = GetWorld()->GetSubsystem<USimFxSubsystem>())
	{
		if (FSimFleetVisuals* Visuals = Fx->SiteVisuals()) Visuals->Clear();
	}
	NeighbourSites.Empty();
	NeighbourSiteAt.Empty();
	SiteMembers.Reset();
	SiteViews.Reset();
	NeighbourSiteGrounded.Empty();
	bNeighboursSpawned = false;
	bNeighbourFallbackPlaced = false;
	UE_LOG(LogSAM3D, Log, TEXT("A new scenario in place of the last: its %d entity actors, works and neighbour sites removed"), Gone);
}

void ASimScenarioDirector::UpdateLevelSun()
{
	UDirectionalLightComponent* Light = LevelSun.Get();
	const USimWorldSubsystem* Sim = GetWorld() != nullptr ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr;
	double ElevationDeg = 0.0;
	double AzimuthDeg = 0.0;
	bool bDaylight = true;
	float NightShare = 0.0f;
	if (Light == nullptr || Sim == nullptr || !Sim->GetSunNow(ElevationDeg, AzimuthDeg, bDaylight, NightShare))
	{
		return;
	}
	// The direction to the sun in Unreal (X north, Y east, Z up); the light shines the other way (as ASimSkyWeatherActor).
	const double El = FMath::DegreesToRadians(ElevationDeg);
	const double Az = FMath::DegreesToRadians(AzimuthDeg);
	const FVector ToSun(FMath::Cos(El) * FMath::Cos(Az), FMath::Cos(El) * FMath::Sin(Az), FMath::Sin(El));
	Light->SetWorldRotation((-ToSun).Rotation());
}

void ASimScenarioDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	TimeSinceBeginPlay += DeltaSeconds;
	USimWorldSubsystem* Sim = GetWorld()->GetSubsystem<USimWorldSubsystem>();
	if (Sim == nullptr)
	{
		return;
	}
	const void* RunnerNow = Sim->GetFxRunner();
	if (RunnerNow != SeenRunner)
	{
		if (SeenRunner != nullptr)
		{
			ForgetScenarioActors();
		}
		SeenRunner = RunnerNow;
	}
	if (LevelSun.IsValid() && TimeSinceBeginPlay >= NextLevelSunAt)
	{
		NextLevelSunAt = TimeSinceBeginPlay + 1.0f;
		UpdateLevelSun();
	}
	if (!bTerrainRequested && TerrainTileset != nullptr && Sim->IsScenarioRunning() &&
		TimeSinceBeginPlay >= TerrainSampleDelaySeconds)
	{
		bTerrainRequested = Sim->RequestCesiumTerrain(TerrainTileset, TerrainHalfSizeMeters, TerrainSpacingMeters);
	}
	SpawnMissingEntityActors();
#if WITH_DEV_AUTOMATION_TESTS
	// Disposable observer run only. It follows the first duty aircraft without
	// issuing orders or advancing an extra simulation tick.
	if (FApp::IsUnattended() && FParse::Param(FCommandLine::Get(),TEXT("SimSortieCheck")))
	{
		const auto* Session = Sim->GetCampaignSession();
		if (Session && !Session->Sorties().Planes().empty())
		{
			const auto& Tails = Session->Sorties().Planes();
			const bool bPhotographFuel = FParse::Param(FCommandLine::Get(),TEXT("SimFuelCheck"));
			const bool bRemote = FParse::Param(FCommandLine::Get(), TEXT("SimRemoteCheck"));
			std::size_t Selected = 0;
			using Remote = simcore::campaign::RemoteLeg;
			if (bRemote && RemoteTailIndex < 0)
			{
				for (std::size_t I=0; I<Tails.size(); ++I)
				{
					if (Tails[I].route.leg == Remote::None) continue;
					RemoteTailIndex = static_cast<int32>(I);
					if (Session->Campaign()->Supply().Rear().Fleet()[Tails[I].fleet].cargo) break;
				}
			}
			if (bRemote && RemoteTailIndex >= 0 && static_cast<std::size_t>(RemoteTailIndex)<Tails.size())
				Selected = static_cast<std::size_t>(RemoteTailIndex);
			using Link = simcore::campaign::LinkStage;
			if (bPhotographFuel && !bRemote)
				for (std::size_t I=0; I<Tails.size(); ++I)
					if (Tails[I].link==Link::Contact || Tails[I].link==Link::Breakaway || Tails[I].link==Link::Join || Tails[I].received_kg>0)
					{
						Selected=I;
						break;
					}
			const auto& Tail = Tails[Selected];
			const auto* Pilot = Session->Runner().TargetAircraft(Tail.Flight());
			const int32 Id = Pilot ? Pilot->id : 99000+static_cast<int32>(Selected);
			const int32 Stage = bRemote ? 100+static_cast<int32>(Tail.route.leg)*30+static_cast<int32>(Tail.phase) : Selected==0 ? static_cast<int32>(Tail.phase) :
				(Tail.link==Link::Contact ? (Tail.received_kg>=330 ? 32 : 31) : Tail.link==Link::Join ? 30 : Tail.link==Link::Breakaway ? 33 : 34);
			const FSimEntityState* Pose = Sim->FindEntityStateCached(Id);
			if (Pose && Pose->bAlive)
			{
				if (!SortieCamera.IsValid()) SortieCamera = GetWorld()->SpawnActor<ACameraActor>();
				if (auto* Camera = SortieCamera.Get())
				{
					const FVector At = Sim->GetRenderLocation(*Pose);
					const FRotator Heading(0.,Pose->Rotation.Yaw,0.);
					const bool bTransfer = Stage>=30 && Stage<=33;
					const FVector Aim = At+Heading.RotateVector(bTransfer ? FVector(2020.,0.,210.) : FVector::ZeroVector);
					const FVector Eye = Aim+Heading.RotateVector(bTransfer ? FVector(-1960.,8260.,1990.) : FVector(1820.,2450.,840.));
					Camera->SetActorLocationAndRotation(Eye,(Aim-Eye).Rotation());
					Camera->GetCameraComponent()->SetFieldOfView(46.f);
					if (auto* PC = GetWorld()->GetFirstPlayerController())
					{
						if (PC->MyHUD) PC->MyHUD->bShowHUD=false;
						PC->SetViewTarget(Camera);
					}
				}
				const bool bServing = Tail.phase == simcore::campaign::SortiePhase::Refuel || Tail.phase == simcore::campaign::SortiePhase::Rearm;
				if (LastSortieStage != Stage && Tail.elapsed > (bServing ? 15. : 2.) &&
					(Stage!=31 || Tail.received_kg>=30) && (Stage!=33 || Tail.link_s>1.))
				{
					LastSortieStage = Stage;
					if (bRemote)
					{
						UE_LOG(LogSAM3D,Log,TEXT("RemoteCheck stage=%d tail=%d bank=%.2f speed=%.1f cargo=%d balanced=%d decision=%s"),
							Stage, RemoteTailIndex, Pose->Rotation.Roll, Tail.velocity.HorizontalLength(),
							Session->Campaign()->Supply().Rear().Fleet()[Tail.fleet].cargo, Session->Campaign()->Supply().Rear().Balanced() ? 1 : 0, UTF8_TO_TCHAR(Tail.reason.c_str()));
					}
					else if (Selected!=0)
					{
						UE_LOG(LogSAM3D,Log,TEXT("FuelCheck stage=%d peer=%d received=%d kg balanced=%d"),Stage,Tail.mate,Tail.received_kg,Session->Campaign()->Supply().Rear().Balanced() ? 1 : 0);
					}
					UE_LOG(LogSAM3D,Log,TEXT("SortieCheck phase=%d id=%d model=%s gear=%.2f fuel=%.3f"),Stage,Id,*Pose->Model,Pose->GearExtension,Tail.fuel);
					if (!FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))
						FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Sortie_%02d.png"),Stage),false,false);
				}
			}
			const auto& Roster = Session->Sorties().Planes();
			const bool bReleased = Tail.launches > 0 && Tail.phase == simcore::campaign::SortiePhase::Ready;
			if ((bRemote ? (RemoteTailIndex>=0 && Tail.route.leg==Remote::None) : bPhotographFuel ? (LastSortieStage==34 && Tail.elapsed>10.) : (bReleased || Tail.launches>=2)) || Session->Runner().Time()>5300.)
			{
				int32 Relief = 0;
				for (const auto& Other : Roster)
					if (Other.base == Tail.base && Other.slot > 1 && Other.launches > 0) ++Relief;
				UE_LOG(LogSAM3D,Log,TEXT("SortieCheck launches=%d ready=%d roster=%d relief=%d balanced=%d"),
					Tail.launches, bReleased ? 1 : 0, static_cast<int32>(Roster.size()), Relief,
					Session->Campaign()->Supply().Rear().Balanced() ? 1 : 0);
				FGenericPlatformMisc::RequestExit(false);
			}
		}
	}
#endif
	UpdatePositionWorks();
	if (!bNeighboursSpawned && Sim->IsScenarioRunning())
	{
		SpawnNeighbourSites(Sim);
	}
	else if (bNeighboursSpawned && TimeSinceBeginPlay >= NextNeighbourGroundAt)
	{
		NextNeighbourGroundAt = TimeSinceBeginPlay + 1.0f;
		GroundNeighbourSites(TimeSinceBeginPlay - NeighboursSpawnedAt >= 60.0f);
	}
	if (bNeighboursSpawned && Sim->IsCampaign()) DriveSites(Sim);
	ShowStatus(Sim);
	if (!MenuTestFolder.IsEmpty())
	{
		RunMenuCheck(DeltaSeconds);
	}
}

void ASimScenarioDirector::RunMenuCheck(float DeltaSeconds)
{
#if WITH_DEV_AUTOMATION_TESTS
	if (FApp::IsUnattended() && FParse::Param(FCommandLine::Get(),TEXT("SimRosterCheck"))) return;
#endif
	// The mission the menu check started: the player's first view in his seat, then the mission's menu, then quit.
	ASimOsaVehicle* Vehicle = PlayerVehicle.Get();
	if (MenuTestStep == 0 && TimeSinceBeginPlay >= 25.0f)
	{
		FScreenshotRequest::RequestScreenshot(FPaths::Combine(MenuTestFolder, TEXT("started.png")), false, false);
		UE_LOG(LogSAM3D, Log, TEXT("Missions menu check: started.png, the player %s"),
			Vehicle != nullptr && Vehicle->IsHoldingSeat() ? *FString::Printf(TEXT("in the %s's seat"), *Vehicle->GetStationId()) : TEXT("in no seat"));
		MenuTestStep = 1;
	}
	else if (MenuTestStep == 1 && TimeSinceBeginPlay >= 27.0f)
	{
		if (Vehicle != nullptr)
		{
			Vehicle->SetMissionMenuOpen(true);
		}
		MenuTestStep = 2;
	}
	else if (MenuTestStep == 2 && TimeSinceBeginPlay >= 29.0f)
	{
		FScreenshotRequest::RequestScreenshot(FPaths::Combine(MenuTestFolder, TEXT("mission_menu.png")), false, false);
		MenuTestStep = 3;
	}
	else if (MenuTestStep == 3 && TimeSinceBeginPlay >= 31.0f)
	{
		USimWorldSubsystem* Sim = GetWorld()->GetSubsystem<USimWorldSubsystem>();
		if (Sim != nullptr && Sim->IsCampaign() && Vehicle != nullptr)
		{
			// A campaign (track O, O1): the pause menu's W, waited until something reaches the player (at most 10 minutes).
			Vehicle->SetMissionMenuOpen(false);
			Sim->SetCampaignWaiting(true);
			MenuTestWaitFrom = TimeSinceBeginPlay;
			MenuTestStep = 4;
			return;
		}
		UE_LOG(LogSAM3D, Log, TEXT("Missions menu check: done"));
		FGenericPlatformMisc::RequestExit(false);
	}
	else if (MenuTestStep == 4)
	{
		USimWorldSubsystem* Sim = GetWorld()->GetSubsystem<USimWorldSubsystem>();
		if (Sim == nullptr || !Sim->IsCampaignWaiting() || TimeSinceBeginPlay - MenuTestWaitFrom >= 600.0f)
		{
			FScreenshotRequest::RequestScreenshot(FPaths::Combine(MenuTestFolder, TEXT("woken.png")), false, false);
			UE_LOG(LogSAM3D, Log, TEXT("Missions menu check: woken.png after %.0f s of waiting: %s"), TimeSinceBeginPlay - MenuTestWaitFrom,
				Sim != nullptr ? *Sim->GetCampaignStatus() : TEXT("no sim"));
			MenuTestWaitFrom = TimeSinceBeginPlay;
			MenuTestStep = 5;
		}
	}
	else if (MenuTestStep == 5 && TimeSinceBeginPlay - MenuTestWaitFrom >= 2.0f)
	{
		UE_LOG(LogSAM3D, Log, TEXT("Missions menu check: done"));
		FGenericPlatformMisc::RequestExit(false);
	}
}

void ASimScenarioDirector::SpawnMissingEntityActors()
{
	UWorld* MyWorld = GetWorld();
	const USimWorldSubsystem* Sim = MyWorld ? MyWorld->GetSubsystem<USimWorldSubsystem>() : nullptr;
	if (Sim == nullptr)
	{
		return;
	}

	for (const FSimEntityState& State : Sim->GetEntityStatesCached())  // the frame's one snapshot, not a copy
	{
		if (!State.bAlive || SpawnedActors.Contains(State.Id))
		{
			continue;
		}
		TSubclassOf<ASimEntityActor> ClassToSpawn = State.bIsGround ? GroundActorClass : (State.bIsMissile ? MissileActorClass : AircraftActorClass);
		if (!ClassToSpawn)
		{
			ClassToSpawn = ASimEntityActor::StaticClass();
		}

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ASimEntityActor* Actor = MyWorld->SpawnActor<ASimEntityActor>(ClassToSpawn, State.Location, State.Rotation, Params);
		if (Actor != nullptr)
		{
			Actor->EntityId = State.Id;
			bool bVehicleMesh = false;
			Actor->SetActorScale3D(State.bIsGround ? GroundScale : (State.bIsMissile ? MissileScale : AircraftScale));
			if (State.bIsGround && (!GroundActorClass || GroundActorClass == ASimEntityActor::StaticClass()))
			{
				// A real model if there is one (the TZM, the fuel truck, the PU-12M), else the basic model, else a box.
				bVehicleMesh = Actor->UseVehicleModel(State.Kind);
				if (bVehicleMesh || Actor->UseBasicModel(State.Model))
				{
					Actor->SetActorScale3D(FVector(1.0));  // the models are built to size
				}
				else if (State.Kind == TEXT("launcher") || State.Kind == TEXT("dummy"))
				{
					Actor->UseOsaStandIn();  // a launcher, or a dummy position's mock-up of one
					Actor->SetActorScale3D(FVector(1.0));
				}
				else
				{
					Actor->UseGroundStandIn();
				}
			}
			else if (!State.bIsGround && Actor->GetClass() == ASimEntityActor::StaticClass() && Actor->UseBasicModel(State.Model))
			{
				// Aircraft at their real size (docs/scenery/), and missiles too: ours, the ARMs and the cruise missiles wear
				// their munition's mesh (FSimMunitionModels, docs/fx/README.md 4.3). MissileScale is only for the cone that
				// stands in for a missile without a model.
				Actor->SetActorScale3D(FVector(1.0));
			}
			UE_LOG(LogSAM3D, Log, TEXT("Entity %d '%s' drawn as %s"), State.Id, *State.Name,
				bVehicleMesh ? TEXT("a vehicle mesh") : (Actor->GetBasicModel().IsEmpty() ? TEXT("a placeholder") : *Actor->GetBasicModel()));
#if WITH_EDITOR
			Actor->SetActorLabel(FString::Printf(TEXT("%s_%d"), *State.Name, State.Id));
#endif
			SpawnedActors.Add(State.Id, Actor);
		}
	}
}

// One sample per battery, preserving each member's identity and offset through packing, travel and setup.
void ASimScenarioDirector::DriveSites(USimWorldSubsystem* Sim)
{
	const auto* Session = Sim->GetCampaignSession();
	const auto* Runner = Sim->GetScenarioRunner();
	if (!Session || !Runner || !Session->Campaign()) return;
	bool bViewsChanged = false, bTrip = false;
	int32 LastView = INDEX_NONE;
	simcore::Vec3 Centre{};
	double Heading = 0.;
	for (int32 I = 0; I < SiteMembers.Num(); ++I)
	{
		const FSiteMember& M = SiteMembers[I];
		AActor* Site = NeighbourSites[I];
		if (!IsValid(Site) || M.Id.IsEmpty() || !SiteViews.IsValidIndex(M.View)) continue;
		if (LastView != M.View)
		{
			LastView = M.View;
			bTrip = Session->SiteDrive(TCHAR_TO_UTF8(*M.Id), Centre, Heading);
			if (!bTrip) continue;
			const FVector View = Sim->ToUnreal(Runner->GroundEnu(Centre.x, Centre.y));
			bViewsChanged |= !SiteViews[M.View].Location.Equals(View, .01);
			SiteViews[M.View].Location = View;
		}
		if (!bTrip) continue;
		simcore::Vec3 Position{Centre.x + M.Offset.X, Centre.y + M.Offset.Y, 0.};
		double MemberHeading = Heading;
		Session->SiteMemberDrive(TCHAR_TO_UTF8(*M.Id), TCHAR_TO_UTF8(*M.Model), M.ModelOrdinal, Position, MemberHeading);
		const FVector At = Sim->ToUnreal(Runner->GroundEnu(Position.x, Position.y));
		if (NeighbourSiteAt[I].Equals(At, .01)) continue;
		NeighbourSiteAt[I] = At;
		FVector Ground, Normal;
		const bool bGround = Sim->GroundAt(At, Ground, &Normal, Site);
		NeighbourSiteGrounded[I] = bGround;
		const FRotator Facing(0., Sim->HeadingToYawDeg(At, MemberHeading), 0.);
		const FRotator Pose = bGround ? FRotationMatrix::MakeFromXZ(Facing.Vector(), Normal).Rotator() : Facing;
		Site->SetActorLocationAndRotation(bGround ? Ground : At, Pose);
	}
	if (bViewsChanged) Sim->SetViewPlaces(TEXT("Scenario"), TArray<FSimViewPlace>(SiteViews));
}

void ASimScenarioDirector::VisitMapSites(TFunctionRef<void(const FString&, int32, const FString&, const AActor&)> Visit) const
{
	for (int32 I = 0; I < SiteMembers.Num(); ++I)
	{
		const auto& M = SiteMembers[I];
		const auto* Actor = NeighbourSites[I].Get();
		if (!M.Id.IsEmpty() && IsValid(Actor) && !Actor->IsHidden()) Visit(M.Id, I, M.Model, *Actor);
	}
}

void ASimScenarioDirector::SpawnNeighbourSites(USimWorldSubsystem* Sim)
{
	const simcore::ScenarioRunner* Runner = Sim->GetScenarioRunner();
	const simcore::scenery::ModelLibrary* Lib = FSimBasicModels::Library();
	UWorld* MyWorld = GetWorld();
	if (Runner == nullptr || Lib == nullptr || MyWorld == nullptr)
	{
		return;
	}
	bNeighboursSpawned = true;
	NeighboursSpawnedAt = TimeSinceBeginPlay;
	int32 Vehicles = 0;
	TArray<FSimViewPlace> Places;  // each site, and each scenery model, for the views (F12)
	// One model standing on the ground at (east, north) of the scenario, facing a true heading: kept with the sites, so
	// it is put on the level's ground as they are.
	USimFxSubsystem* Fx = MyWorld->GetSubsystem<USimFxSubsystem>();
	FSimFleetVisuals* Visuals = Fx ? Fx->SiteVisuals() : nullptr;
	if (Visuals) Visuals->Clear();
	auto Stand = [&](const std::string& Model, double East, double North, double HeadingDeg,
		const FString& Group = FString(), const FString& Individual = FString())
	{
		const simcore::Vec3 Enu = Runner->GroundEnu(East, North);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* Site = MyWorld->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, Params);
		if (Site == nullptr)
		{
			return FVector::ZeroVector;
		}
		USceneComponent* Root = NewObject<USceneComponent>(Site, TEXT("Root"));
		Site->SetRootComponent(Root);
		Root->RegisterComponent();
		Site->Tags.Add(USimWorldSubsystem::GroundTag);  // a site is set on the ground, never the ground (roadmap R5)
		const FVector At = Sim->ToUnreal(Enu);  // through the level's georeference where it has one (Cesium's X is east)
		Site->SetActorLocationAndRotation(At, FRotator(0.0, Sim->HeadingToYawDeg(At, HeadingDeg), 0.0));
		FSimBasicModels::Build(UTF8_TO_TCHAR(Model.c_str()), Root);
		if (Visuals && !Group.IsEmpty()) Visuals->Register(Site, Group, Individual, UTF8_TO_TCHAR(Model.c_str()));
		NeighbourSites.Add(Site);
		NeighbourSiteAt.Add(At);
		SiteMembers.Add(FSiteMember{Group, FVector2D::ZeroVector, Places.Num(), UTF8_TO_TCHAR(Model.c_str())});
		// On a map's level its drawn ground at once (one ground, roadmap R5: the sim's GroundEnu is on it already).
		FVector Ground;
		const bool bOnMap = Sim->GetGroundMap() != nullptr && Sim->GroundAt(At, Ground, nullptr, Site);
		if (bOnMap)
		{
			Site->SetActorLocation(Ground);
		}
		NeighbourSiteGrounded.Add(bOnMap);
		++Vehicles;
		return At;
	};
	const std::vector<std::pair<std::string, simcore::Vec3>> Fighting = Runner->NeighbourLaunchers();
	// Include other mobile sites in a nationwide session even when the scenario
	// only described the immediate neighbourhood. Keep the runner's existing ids once.
	auto Sites = Runner->Neighbours();
	const auto* Session = Sim->GetCampaignSession();
	if (Session && Session->Campaign())
	{
		const auto& War = *Session->Campaign();
        InstallSignalPlant(*this,*Sim);
        const auto& Theatre = War.Data().theatre;
		for (size_t K = 0; K < Theatre.objects.size(); ++K)
		{
			const auto& Obj = Theatre.objects[K];
			if (!Obj.mobile || Obj.player || Obj.decoy || !Obj.defence.present || War.Truth()[K].overrun ||
				War.Truth()[K].function <= .05 || Lib->SiteLayout(Obj.defence.system).empty()) continue;
			bool bKnown = false;
			for (const auto& Record : Sites) if (Record.id == Obj.id) { bKnown = true; break; }
			if (bKnown) continue;
			simcore::ScenarioNeighbour Extra;
			Extra.id = Obj.id;
			Extra.name = Obj.name;
			Extra.system = Obj.defence.system;
			Extra.position = simcore::airwar::MoveFrame(simcore::LocalFrame(Theatre.origin),
				simcore::LocalFrame(Runner->Def().origin), War.Truth()[K].pos);
			Sites.push_back(Extra);
		}
	}
	for (const simcore::ScenarioNeighbour& Nb : Sites)
	{
		// An Osa battery that fights stands where its launchers fire from (the battery's combat formation); the others
		// as their system's site.
		std::vector<std::pair<std::string, simcore::Vec3>> Layout;
		const bool bNumbered = Runner->NeighbourFights(Nb.id);
		if (bNumbered)
		{
			if (Session && Session->Campaign() && Nb.launchers <= 0)
			{
				const auto& War = *Session->Campaign();
				const int Index = War.Data().theatre.IndexOf(Nb.id);
				if (Index >= 0 && War.Truth()[static_cast<size_t>(Index)].march != 0)
				{
					for (const auto& P : Runner->TravellingMembers(Nb))
						Layout.push_back({"osa_9a33", P - Nb.position});
				}
			}
			for (const std::pair<std::string, simcore::Vec3>& L : Fighting)
			{
				if (L.first == Nb.id)
				{
					Layout.push_back({"osa_9a33", simcore::Vec3{L.second.x - Nb.position.x, L.second.y - Nb.position.y, 0.0}});
				}
			}
		}
		else
		{
			// Use the exact manifest that drives weapon origins and road movement.
			auto FromRoster = [&](const simcore::airwar::FireUnit& Roster)
			{
				if (!Roster.Detailed()) return;
				for (size_t K = 0; K < Roster.parts.size(); ++K)
					Layout.emplace_back(Roster.parts[K].model, Roster.Place({}, K));
			};
			if (Session && Session->Campaign())
			{
				const auto& War = *Session->Campaign();
				const int Index = War.Data().theatre.IndexOf(Nb.id);
				if (Index >= 0) FromRoster(War.Truth()[static_cast<size_t>(Index)].equipment);
			}
			if (Layout.empty())
			{
				const auto& Batteries = Runner->LiveBatteries();
				const auto Found = Batteries.find(Nb.id);
				if (Found != Batteries.end()) FromRoster(Found->second.equipment);
				else if (Runner->Def().waves)
				{
					const auto* Defence = Runner->Def().waves->Defence(Nb.system);
					if (Defence)
					{
						simcore::airwar::FireUnit Roster;
						Roster.Scenario(Nb.id, Nb.system, Defence->missiles, Defence->channels);
						FromRoster(Roster);
					}
				}
			}
			if (Layout.empty()) Layout = Lib->SiteLayout(Nb.system);
		}
		const FString Group(UTF8_TO_TCHAR(Nb.id.c_str()));
		int32 Ordinal = 0;
		TMap<FString,int32> ModelCounts;
		for (const std::pair<std::string, simcore::Vec3>& V : Layout)
		{
			// Each vehicle faces out from the site's centre (an S-75's launchers round its radar).
			const double HeadingDeg = V.second.HorizontalLength() > 1.0 ? FMath::RadiansToDegrees(FMath::Atan2(V.second.x, V.second.y)) : 0.0;
			// Same identity convention as NeighbourLaunchers and the neighbour event feed.
			const FString Individual = bNumbered ? Group + TEXT("/") + FString::FromInt(++Ordinal) : FString();
			const int32 Before = SiteMembers.Num();
			Stand(V.first, Nb.position.x + V.second.x, Nb.position.y + V.second.y, HeadingDeg, Group, Individual);
			const int32 Slot = ModelCounts.FindOrAdd(UTF8_TO_TCHAR(V.first.c_str()))++;
			if (SiteMembers.Num() > Before)
			{
				SiteMembers.Last().Offset = FVector2D(V.second.x, V.second.y);
				SiteMembers.Last().ModelOrdinal = Slot;
			}
		}
		FSimViewPlace Place;
		Place.Name = UTF8_TO_TCHAR(Nb.name.c_str());
		Place.Location = Sim->ToUnreal(Runner->GroundEnu(Nb.position.x, Nb.position.y));
		Place.SizeM = Runner->NeighbourFights(Nb.id) ? 600.0 : 40.0;
		Places.Add(Place);
	}
	// The scenario's scenery: radars and whatever else stands there (the dynamic campaign testbed's).
	for (const simcore::ScenarioScenery& Sc : Runner->Scenery())
	{
		FSimViewPlace Place;
		Place.Name = UTF8_TO_TCHAR(Sc.name.c_str());
		Place.Location = Stand(Sc.model, Sc.position.x, Sc.position.y, Sc.heading_deg);
		Place.bFriendly = Sc.friendly;
		Place.SizeM = 15.0;
		Places.Add(Place);
	}
	SiteViews = Places;
	Sim->SetViewPlaces(TEXT("Scenario"), MoveTemp(Places));
	if (!Runner->Neighbours().empty() || !Runner->Scenery().empty())
	{
		UE_LOG(LogSAM3D, Log, TEXT("Neighbours: %d air defences and %d scenery models near the scenario, %d vehicles drawn"),
			static_cast<int32>(Runner->Neighbours().size()), static_cast<int32>(Runner->Scenery().size()), Vehicles);
	}
}

void ASimScenarioDirector::GroundNeighbourSites(bool bFirstMinuteOver)
{
	UWorld* MyWorld = GetWorld();
	if (MyWorld == nullptr)
	{
		return;
	}
	int32 Grounded = 0;
	for (int32 i = 0; i < NeighbourSites.Num(); ++i)
	{
		AActor* Site = NeighbourSites[i];
		if (Site == nullptr || NeighbourSiteGrounded[i])
		{
			Grounded += Site != nullptr ? 1 : 0;
			continue;
		}
		// The level's ground (USimWorldSubsystem::GroundAt: a map's drawn ground, else a ground-only trace 3 km either way).
		// A trace straight down a Cesium tile's seam can slip through, so a metre to each side too.
		const USimWorldSubsystem* Sim = MyWorld->GetSubsystem<USimWorldSubsystem>();
		const FVector At = NeighbourSiteAt[i];
		for (const FVector& Side : {FVector::ZeroVector, FVector(100.0, 0.0, 0.0), FVector(-100.0, 0.0, 0.0), FVector(0.0, 100.0, 0.0), FVector(0.0, -100.0, 0.0)})
		{
			FVector Ground;
			if (Sim != nullptr && Sim->GroundAt(At + Side, Ground, nullptr, Site))
			{
				Site->SetActorLocation(FVector(At.X, At.Y, Ground.Z));
				NeighbourSiteGrounded[i] = true;
				++Grounded;
				break;
			}
		}
	}
	if (Grounded == NeighbourSites.Num())
	{
		NextNeighbourGroundAt = TNumericLimits<float>::Max();  // all down (or none): no more traces
		if (Grounded > 0)
		{
			UE_LOG(LogSAM3D, Log, TEXT("Neighbours: all %d vehicles on the level's ground"), Grounded);
		}
		return;
	}
	if (bFirstMinuteOver && !bNeighbourFallbackPlaced)
	{
		// The far ones' tiles may never load with collision: put each as far under or over the scenario's ground as the
		// nearest one that found the level's (the globe's curve and the datum differ with the place), and keep trying.
		bNeighbourFallbackPlaced = true;
		for (int32 i = 0; i < NeighbourSites.Num(); ++i)
		{
			if (NeighbourSites[i] == nullptr || NeighbourSiteGrounded[i])
			{
				continue;
			}
			double BestD = TNumericLimits<double>::Max();
			double Offset = 0.0;
			for (int32 j = 0; j < NeighbourSites.Num(); ++j)
			{
				const double D = FVector::DistSquared2D(NeighbourSiteAt[i], NeighbourSiteAt[j]);
				if (NeighbourSites[j] != nullptr && NeighbourSiteGrounded[j] && D < BestD)
				{
					BestD = D;
					Offset = NeighbourSites[j]->GetActorLocation().Z - NeighbourSiteAt[j].Z;
				}
			}
			NeighbourSites[i]->SetActorLocation(NeighbourSiteAt[i] + FVector(0.0, 0.0, Offset));
		}
		UE_LOG(LogSAM3D, Log, TEXT("Neighbours: %d of %d vehicles on the level's ground, the rest by their nearest"),
			Grounded, NeighbourSites.Num());
	}
	if (bFirstMinuteOver)
	{
		NextNeighbourGroundAt += 4.0f;  // every 5 s after the first minute
	}
}

void ASimScenarioDirector::UpdatePositionWorks()
{
	UWorld* MyWorld = GetWorld();
	const USimWorldSubsystem* Sim = MyWorld ? MyWorld->GetSubsystem<USimWorldSubsystem>() : nullptr;
	if (Sim == nullptr)
	{
		return;
	}
	const TArray<FSimPositionWorkState> Works = Sim->GetPositionWorks();
	// The visible portion of the position register changes as the column moves.
	// Retire presentation actors only. The works remain at their original coordinates.
	while (PositionWorks.Num()>Works.Num())
	{
		if (ASimPositionWork* Last=PositionWorks.Last()) Last->Destroy();
		PositionWorks.Pop();
	}
	const auto* Local=Sim->IsCampaign() ? Sim->GetScenarioRunner() : nullptr;
	TArray<FName> Patterns;
	if (Local)
	{
		for (const auto& Place:Local->LocalPositions().stands)
		{
			if (Place.cover<.06 || (Place.point-Local->UnitPosition()).HorizontalLength()>4500.) continue;
			const auto Design=static_cast<simcore::works::Design>(Place.design);
			const double MaxCover=1.-simcore::works::Spec(Design).exposed;
			const int32 Stage=MaxCover>0. ? FMath::Clamp(FMath::FloorToInt(Place.cover*4./MaxCover),0,3) : 0;
			Patterns.Add(FName(*FString::Printf(TEXT("Field_%d_%d"),Place.design,Stage)));
		}
		const auto& Yard=Local->LocalPositions().farm;
		if (Yard.Near(Local->UnitPosition(),1800.))
		{
			Patterns.Add(FName(TEXT("FarmBarn")));
			Patterns.Add(FName(Yard.cached ? TEXT("FarmFull") : Yard.office ? TEXT("FarmDesk") : TEXT("FarmHouse")));
		}
	}
	for (int32 I = 0; I < Works.Num(); ++I)
	{
		const FSimPositionWorkState& W = Works[I];
		const FName Pattern=Patterns.IsValidIndex(I) ? Patterns[I] : FName(TEXT("Prepared"));
		if (PositionWorks.IsValidIndex(I) && PositionWorks[I])
		{
			ASimPositionWork* Old=PositionWorks[I];
			if (!Old->ActorHasTag(Pattern) || !Old->GetActorLocation().Equals(W.Location,1.) ||
				(Old->HasNets()!=W.bNets && Patterns.IsValidIndex(I)))
			{
				Old->Destroy();
				PositionWorks[I]=nullptr;
			}
		}
		if (!PositionWorks.IsValidIndex(I) || !PositionWorks[I])
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ASimPositionWork* Work = MyWorld->SpawnActor<ASimPositionWork>(ASimPositionWork::StaticClass(), W.Location,
				FRotator(0.0, W.YawDeg, 0.0), Params);
			if (Work == nullptr)
			{
				return;
			}
			Work->WorkIndex = I;
			Work->Tags.Add(Pattern);
			Work->Build(W.bEmplacement, W.bNets);
#if WITH_EDITOR
			Work->SetActorLabel(FString::Printf(TEXT("PositionWork_%d"), I));
#endif
			if (PositionWorks.IsValidIndex(I)) PositionWorks[I]=Work;
			else PositionWorks.Add(Work);
		}
		if (ASimPositionWork* Work = PositionWorks[I])
		{
			if (Work->HasNets() != W.bNets)
			{
				Work->SetNets(W.bNets);
			}
		}
	}
}

void ASimScenarioDirector::ShowStatus(const USimWorldSubsystem* Sim) const
{
	if (!bShowEventsOnScreen || GEngine == nullptr || !Sim->IsScenarioRunning())
	{
		return;
	}
	const UEnum* StateEnum = StaticEnum<ESimSubsystemState>();
	auto State = [&](const TCHAR* Id)
	{
		return StateEnum->GetNameStringByValue(static_cast<int64>(Sim->GetSubsystemState(Id)));
	};
	auto Lamp = [&](const TCHAR* Id) { return Sim->GetSimInput(Id) ? TEXT("ON") : TEXT("--"); };
	const FString Tracked = Sim->GetTrackedTarget();
	const FString Status = FString::Printf(
		TEXT("t=%.0fs  power %s  APU %s  antenna %s (%.0f%%)  SOC %s  SSC %s  missile prep %s  track %s  |  "
			 "captured %s  too low %s  caution %s  in zone %s%s"),
		Sim->GetSimTimeSeconds(), *State(TEXT("power")), *State(TEXT("apu_free")), *State(TEXT("search_antenna")),
		100.0 * Sim->GetSubsystemProgress(TEXT("search_antenna")), *State(TEXT("soc_transmitter")),
		*State(TEXT("ssc_transmitter")), *State(TEXT("missile_prep")), Tracked.IsEmpty() ? TEXT("none") : *Tracked,
		Lamp(TEXT("target_captured")), Lamp(TEXT("target_too_low")), Lamp(TEXT("target_near_zone")),
		Lamp(TEXT("target_in_zone")), Sim->IsScenarioFinished() ? TEXT("  |  SCENARIO ENDED") : TEXT(""));
	GEngine->AddOnScreenDebugMessage(1, 0.0f, FColor::Cyan, Status);
}

void ASimScenarioDirector::HandleSimEvent(const FSimEvent& Event)
{
	if (!bShowEventsOnScreen || GEngine == nullptr)
	{
		return;
	}
	const UEnum* EventEnum = StaticEnum<ESimEventType>();
	const FString TypeName = EventEnum ? EventEnum->GetNameStringByValue(static_cast<int64>(Event.Type)) : TEXT("?");
	const FString Message = FString::Printf(TEXT("t=%.2fs  %s  missile %d  aircraft %d  miss %.1f m"),
		Event.TimeSeconds, *TypeName, Event.MissileId, Event.AircraftId, Event.MissDistanceMeters);
	GEngine->AddOnScreenDebugMessage(-1, 10.0f, FColor::Yellow, Message);
}

void ASimScenarioDirector::HandleDebriefEntry(const FSimDebriefEntry& Entry)
{
	if (!bShowEventsOnScreen || GEngine == nullptr)
	{
		return;
	}
	FColor Colour = FColor::White;
	if (Entry.Kind == TEXT("HIT"))
	{
		Colour = FColor::Green;
	}
	else if (Entry.Kind == TEXT("MISS") || Entry.Kind == TEXT("FAULT") || Entry.Kind == TEXT("DEVIATION"))
	{
		Colour = FColor::Red;
	}
	else if (Entry.Kind == TEXT("LAUNCH"))
	{
		Colour = FColor::Orange;
	}
	const FString Who = Entry.Who.IsEmpty() ? TEXT("-") : Entry.Who;
	GEngine->AddOnScreenDebugMessage(-1, 12.0f, Colour,
		FString::Printf(TEXT("%6.1fs  %s  %s  %s  %s"), Entry.TimeSeconds, *Who, *Entry.Kind, *Entry.What, *Entry.Detail));
}
