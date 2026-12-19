#include "SimWorldSubsystem.h"

#include "SimBasicModels.h"
#include "SimMunitionModels.h"
#include "Stats/Stats.h"

// "stat SAM3DFx": the weapons effects' costs (docs/fx/README.md 5); the entity snapshot is one of them. The group is
// declared once, in the effects' header (a second declaration in the same unity translation unit would not compile).
#if __has_include("SimFxImpl.h")
#include "SimFxImpl.h"
#else
DECLARE_STATS_GROUP(TEXT("SAM3DFx"), STATGROUP_SAM3DFx, STATCAT_Advanced);
#endif
DECLARE_CYCLE_STAT(TEXT("Entity snapshot"), STAT_SimFxEntitySnapshot, STATGROUP_SAM3DFx);

#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "SimReview.h"

#include <algorithm>

#include "Cesium3DTileset.h"
#include "CesiumGeoreference.h"
#include "CesiumSampleHeightResult.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "SAM3D.h"
#include "SimCrewSeatComponent.h"
#include "SimKnowledgeComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "SimEntityActor.h"
#include "SimMapActor.h"
#include "Subsystems/EngineSubsystem.h"

namespace
{
	constexpr double MetersToCm = 100.0;
	constexpr int32 MissileIdBase = 100000;  // display ids for engagement-model missiles
	constexpr int32 ArmIdBase = 150000;      // display ids for anti-radiation missiles (EM layer, roadmap E6)
	constexpr int32 GroundIdBase = 200000;   // display ids for the battery's vehicles and dummy positions
	constexpr int32 VisitorIdBase = 250000;  // display ids for the chain of command's carriers on the ground (roadmap P1)
	constexpr int32 MoverIdBase = 300000;    // display ids for the world's movers in sight (roadmap G11): mover * 1000 + vehicle

	ESimEventType ToUnrealEventType(simcore::EventType Type)
	{
		switch (Type)
		{
		case simcore::EventType::MissileLaunched: return ESimEventType::MissileLaunched;
		case simcore::EventType::MissileDetonated: return ESimEventType::MissileDetonated;
		case simcore::EventType::MissileMissed: return ESimEventType::MissileMissed;
		case simcore::EventType::MissileSelfDestructed: return ESimEventType::MissileSelfDestructed;
		case simcore::EventType::MissileHitGround: return ESimEventType::MissileHitGround;
		case simcore::EventType::AircraftDestroyed: return ESimEventType::AircraftDestroyed;
		}
		return ESimEventType::MissileLaunched;
	}

	ESimSubsystemState ToUnrealState(simcore::SubsystemState State)
	{
		switch (State)
		{
		case simcore::SubsystemState::Off: return ESimSubsystemState::Off;
		case simcore::SubsystemState::Starting: return ESimSubsystemState::Starting;
		case simcore::SubsystemState::Ready: return ESimSubsystemState::Ready;
		case simcore::SubsystemState::Stopping: return ESimSubsystemState::Stopping;
		case simcore::SubsystemState::Fault: return ESimSubsystemState::Fault;
		}
		return ESimSubsystemState::Off;
	}

	std::string ToStd(const FString& S) { return std::string(TCHAR_TO_UTF8(*S)); }
	FString ToF(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); }
	// The control moved (or the move went to the server).
	bool ActionMoved(ESimPlayerActionResult R)
	{
		return R == ESimPlayerActionResult::Moved || R == ESimPlayerActionResult::Accepted || R == ESimPlayerActionResult::AcceptedEarly ||
			   R == ESimPlayerActionResult::OutOfOrder || R == ESimPlayerActionResult::Sent;
	}
}

// ---------------------------------------------------------------------------------------------- coordinates

FVector USimWorldSubsystem::EnuToUnreal(const simcore::Vec3& Enu)
{
	// ENU (x=E, y=N, z=U) metres -> Unreal (X=N, Y=E, Z=U) centimetres.
	return FVector(Enu.y * MetersToCm, Enu.x * MetersToCm, Enu.z * MetersToCm);
}

simcore::Vec3 USimWorldSubsystem::UnrealToEnu(const FVector& Unreal)
{
	return simcore::Vec3(Unreal.Y / MetersToCm, Unreal.X / MetersToCm, Unreal.Z / MetersToCm);
}

FVector USimWorldSubsystem::ToUnreal(const simcore::Vec3& Enu) const
{
	const simcore::LocalFrame* Frame = ActiveFrame();
	ACesiumGeoreference* Geo = Georeference.Get();
	if (Frame == nullptr || Geo == nullptr)
	{
		return EnuToUnreal(Enu);
	}
	const simcore::GeoPoint G = Frame->EnuToGeodetic(Enu);
	return Geo->TransformLongitudeLatitudeHeightPositionToUnreal(FVector(G.LonDeg(), G.LatDeg(), G.alt_m));
}

simcore::Vec3 USimWorldSubsystem::ToEnu(const FVector& Unreal) const
{
	const simcore::LocalFrame* Frame = ActiveFrame();
	ACesiumGeoreference* Geo = Georeference.Get();
	if (Frame == nullptr || Geo == nullptr)
	{
		return UnrealToEnu(Unreal);
	}
	const FVector Llh = Geo->TransformUnrealPositionToLongitudeLatitudeHeight(Unreal);
	return Frame->GeodeticToEnu(simcore::GeoPoint::FromDegrees(Llh.Y, Llh.X, Llh.Z));
}

void USimWorldSubsystem::SetGeoreference(ACesiumGeoreference* InGeoreference)
{
	Georeference = InGeoreference;
}

const simcore::World* USimWorldSubsystem::ActiveWorld() const
{
	if (Runner)
	{
		return &Runner->GetWorld();
	}
	return SimWorld.Get();
}

simcore::World* USimWorldSubsystem::GetSimWorld() const
{
	if (Runner)
	{
		return &Runner->GetWorld();
	}
	return SimWorld.Get();
}

const simcore::LocalFrame* USimWorldSubsystem::ActiveFrame() const
{
	const simcore::World* W = ActiveWorld();
	return W ? &W->Frame() : nullptr;
}

// ---------------------------------------------------------------------------------------------- lifecycle

void USimWorldSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	ResetSimulation(45.0, 25.0, 0.0);
	StopCesiumSplatSubsystem();
}

// Cesium for Unreal 2.30's Gaussian splat subsystem (an engine subsystem, alive across maps) keeps raw pointers to its
// Niagara actor and the world it spawned it in, invisible to the garbage collector. When a map is opened again (the
// missions menu, a restart) the new world can come at the old one's address, and its Tick then calls IsValid on the
// freed actor: "Assertion failed: Index >= 0" in UCesiumGaussianSplatSubsystem::Tick. SAM3D draws no Gaussian splats,
// so the subsystem is stopped in game worlds: its own Deinitialize turns its tick off and drops the pointers (it runs
// again harmlessly at exit). The class is private to the plugin, so it is found by name.
void USimWorldSubsystem::StopCesiumSplatSubsystem()
{
	static bool bStopped = false;
	if (bStopped || GEngine == nullptr)
	{
		return;
	}
	UClass* SplatClass = FindObject<UClass>(nullptr, TEXT("/Script/CesiumRuntime.CesiumGaussianSplatSubsystem"));
	UEngineSubsystem* Splats = SplatClass != nullptr ? GEngine->GetEngineSubsystemBase(SplatClass) : nullptr;
	if (Splats == nullptr)
	{
		return;
	}
	Splats->Deinitialize();
	bStopped = true;
	UE_LOG(LogSAM3D, Log, TEXT("Cesium's Gaussian splat subsystem stopped (no splats drawn; it crashes on a map reload)"));
}

void USimWorldSubsystem::Deinitialize()
{
	EmLayer.Reset();
	ClearScenario();
	SampledTerrain.Reset();
	SimWorld.Reset();
	Super::Deinitialize();
}

bool USimWorldSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId USimWorldSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(USimWorldSubsystem, STATGROUP_Tickables);
}

namespace
{
TAutoConsoleVariable<float> CVarSimTimeScale(TEXT("sam3d.TimeScale"), 1.0f,
	TEXT("Time compression: how fast sim time runs against real time, 0.25 to 32 (1 = real time)."), ECVF_Default);
TAutoConsoleVariable<float> CVarSimWaitScale(TEXT("sam3d.WaitScale"), 360.0f,
	TEXT("The campaign's wait (the pause menu's W, track O): how fast sim time runs until something reaches the player, 1 to 600 (360: the owner, 27 Nov 2026, three times the first 120)."),
	ECVF_Default);
TAutoConsoleVariable<float> CVarSimStepBudgetMs(TEXT("sam3d.StepBudgetMs"), 30.0f,
	TEXT("The most wall time one frame spends stepping the simulation, in ms (8 to 250): past it the frame's remaining sim time is let go, so the campaign's wait and time compression run as fast as the machine allows and the game keeps drawing and answering keys."),
	ECVF_Default);

constexpr float MinTimeScale = 0.25f;
constexpr float MaxTimeScale = 32.0f;
}

float USimWorldSubsystem::GetTimeScale() const
{
	return FMath::Clamp(CVarSimTimeScale.GetValueOnGameThread(), MinTimeScale, MaxTimeScale);
}

void USimWorldSubsystem::SetTimeScale(float Scale)
{
	CVarSimTimeScale->Set(FMath::Clamp(Scale, MinTimeScale, MaxTimeScale), ECVF_SetByCode);
}

void USimWorldSubsystem::Tick(float DeltaTime)
{
	// After the sim has stepped (whichever way this function returns), the server sends players their knowledge.
	struct FPumpAfterStep
	{
		USimWorldSubsystem* Self;
		~FPumpAfterStep()
		{
			Self->PumpKnowledge();
			Self->PumpConsole();
			Self->TickGroundCheck();
		}
	} PumpAfterStep{this};
	// The frame's one entity snapshot, after the steps (docs/fx/README.md 4.3): built right after them, so this tick's own
	// broadcasts see them, else on the way out (before the pump above). The effects and their sound after this tick and the
	// entity actors early next frame all read it. Built by the first reader of a new frame instead, the actors' before
	// this tick, a step then rebuilt it for the effects: two BuildEntityLists on every frame that stepped (the fix-up
	// review of 1 Nov).
	struct FSnapshotAfterStep
	{
		const USimWorldSubsystem* Self;
		bool bBuilt;
		void Build()
		{
			Self->RebuildEntityCache();
			bBuilt = true;
		}
		~FSnapshotAfterStep()
		{
			if (!bBuilt)
			{
				Build();
			}
		}
	} SnapshotAfterStep{this, false};

	// The campaign's wait runs faster than any time compression, until the director wakes the player (track O, O1).
	const double Scale = bCampaignWaiting && Session ? FMath::Clamp(CVarSimWaitScale.GetValueOnGameThread(), 1.0f, 600.0f) : GetTimeScale();
	if (EmLayer && EmLayer->IsRunning())
	{
		if (!bPaused)
		{
			if (!IsMirrorOnly())
			{
				EmLayer->Advance(DeltaTime * Scale);
			}
		}
		EmLayer->Draw(GetWorld(), [this](const simcore::Vec3& Enu) { return ToUnreal(Enu); });
	}
	else if (Runner != nullptr && Runner->Em() != nullptr && FSimEmLayer::ScenarioOverlayOn())
	{
		// The scenario's own EM world, on its terrain (sam3d.em.Scenario 1, roadmap E3).
		if (!EmLayer)
		{
			EmLayer = MakeUnique<FSimEmLayer>();
		}
		EmLayer->DrawScene(GetWorld(), Runner->Em()->World().Scene(), [this](const simcore::Vec3& Enu) { return ToUnreal(Enu); });
	}
	if (bPaused || IsMirrorOnly())
	{
		return;  // a network client mirrors the server's simulation; it never steps its own
	}
	// Fixed-step simulation, decoupled from frame rate and sped up by the time scale. Clamp the frame time to avoid a
	// spiral of death after hitches; the step caps grow with the scale so compression isn't lost to them.
	Accumulator += FMath::Min(static_cast<double>(DeltaTime), 0.25) * Scale;
	const int32 ScaleSteps = FMath::CeilToInt32(FMath::Max(1.0, Scale));

	if (Runner)
	{
		// The frame's steps are held to a wall-clock budget: the wait at 360x asked for 1800 steps in a frame (a quarter
		// second's worth), and once a step cost more (the air war's first raid made it six times dearer) every frame took
		// seconds, which made the frames longer and asked for more steps: the game all but froze while it waited (the owner's
		// campaign, 2 Dec 2026). Past the budget the rest of the frame's sim time is let go, not carried.
		const double StepsUntil = FPlatformTime::Seconds() + 0.001 * FMath::Clamp(CVarSimStepBudgetMs.GetValueOnGameThread(), 8.0f, 250.0f);
		int32 Steps = 0;
		while (Accumulator >= ScenarioStepSeconds && Steps < 20 * ScaleSteps && !(Link ? Link->Finished() : Runner->Finished()))
		{
			if (Steps > 0 && (Steps & 7) == 0 && FPlatformTime::Seconds() >= StepsUntil)
			{
				Accumulator = 0.0;
				break;
			}
			if (Link)
			{
				Link->Step(ScenarioStepSeconds);  // both vehicles of the battery
			}
			else if (Session)
			{
				const bool bWasWaiting = bCampaignWaiting;
				Session->Step(ScenarioStepSeconds);  // the campaign: the runner with the enemy's air war on its clock
				if (ReviewRecorder) SampleReview();
				AfterCampaignStep();
				if (bWasWaiting && !bCampaignWaiting)
				{
					Accumulator = 0.0;  // woken: the rest of the frame's waited time is not run at the wait's speed
					break;
				}
			}
			else
			{
				Runner->Step(ScenarioStepSeconds);
			}
			if (ReviewRecorder && !Session) SampleReview();
			Accumulator -= ScenarioStepSeconds;
			++Steps;
		}
		SnapshotAfterStep.Build();
		BroadcastNewDebriefEntries();
		UpdateTutorial(DeltaTime);
		return;
	}

	if (!SimWorld)
	{
		return;
	}
	int32 Steps = 0;
	while (Accumulator >= FixedStepSeconds && Steps < 100 * ScaleSteps)
	{
		if (bDemoActive)
		{
			RunDemoFireControl();
		}
		SimWorld->Step(FixedStepSeconds);
		if (ReviewRecorder) SampleReview();
		Accumulator -= FixedStepSeconds;
		++Steps;
	}
	SnapshotAfterStep.Build();
	BroadcastEvents();
}

// ---------------------------------------------------------------------------------------------- demo mode

void USimWorldSubsystem::ResetSimulation(double OriginLatitudeDeg, double OriginLongitudeDeg, double OriginAltitudeM)
{
	StopEmDemo();  // it runs on the old world's frame and terrain
	ClearScenario();
	SampledTerrain.Reset();
	// Flat ground at the origin's altitude.
	DemoGround = simcore::FlatTerrain(OriginAltitudeM);
	SimWorld = MakeUnique<simcore::World>(
		simcore::GeoPoint::FromDegrees(OriginLatitudeDeg, OriginLongitudeDeg, OriginAltitudeM), &DemoGround);
	ResetEntityCache();
	Accumulator = 0.0;
	bDemoActive = false;
	bDemoLaunched = false;
	DemoTargetId = -1;
	UE_LOG(LogSAM3D, Log, TEXT("Sim reset at origin %.6f, %.6f, %.1f m"), OriginLatitudeDeg, OriginLongitudeDeg, OriginAltitudeM);
}

void USimWorldSubsystem::StartDemoScenario()
{
	if (!SimWorld)
	{
		return;
	}

	// Generic placeholder parameters (same as simcore/examples/engagement_demo.cpp).
	DemoRadar = simcore::RadarParams();
	DemoRadar.peak_power_w = 100e3;
	DemoRadar.antenna_gain_db = 35.0;
	DemoRadar.wavelength_m = 0.03;
	DemoRadar.bandwidth_hz = 1e6;
	DemoRadar.noise_figure_db = 5.0;
	DemoRadar.system_losses_db = 6.0;
	DemoRadar.detection_threshold_db = 13.0;
	DemoRadar.max_instrumented_range_m = 45000.0;

	DemoMissile = simcore::MissileParams();
	DemoMissile.launch_mass_kg = 150.0;
	DemoMissile.burnout_mass_kg = 90.0;
	DemoMissile.boost_thrust_n = 30000.0;
	DemoMissile.boost_time_s = 2.5;
	DemoMissile.sustain_thrust_n = 4000.0;
	DemoMissile.sustain_time_s = 10.0;
	DemoMissile.reference_area_m2 = 0.025;
	DemoMissile.drag_coefficient = 0.35;
	DemoMissile.max_lateral_accel_mps2 = 25.0 * simcore::kStandardGravity;
	DemoMissile.navigation_constant = 4.0;
	DemoMissile.proximity_fuze_radius_m = 15.0;
	DemoMissile.lethal_radius_m = 10.0;
	DemoMissile.max_flight_time_s = 40.0;
	DemoMissile.min_guided_speed_mps = 250.0;

	DemoSite = simcore::Vec3(0.0, 0.0, 5.0);

	simcore::Aircraft Target;
	Target.name = "Bandit 1";
	Target.position = simcore::Vec3(-6000.0, 40000.0, 3000.0);
	Target.speed_mps = 250.0;
	Target.rcs_m2 = 5.0;
	Target.max_turn_rate_rad_s = simcore::DegToRad(4.0);
	Target.waypoints = {simcore::Vec3(-1500.0, 15000.0, 2500.0), simcore::Vec3(2000.0, -30000.0, 2500.0)};
	DemoTargetId = SimWorld->AddAircraft(Target);
	InvalidateEntityCache();

	bDemoActive = true;
	bDemoLaunched = false;
	BeginReview();
	UE_LOG(LogSAM3D, Log, TEXT("Demo scenario started: target id %d"), DemoTargetId);
}

void USimWorldSubsystem::RunDemoFireControl()
{
	const simcore::Aircraft* Target = SimWorld->FindAircraft(DemoTargetId);
	if (Target == nullptr || !Target->alive || bDemoLaunched)
	{
		return;
	}
	const simcore::DetectionResult Det = simcore::EvaluateDetection(
		DemoRadar, SimWorld->Frame(), SimWorld->GetTerrain(), DemoSite, simcore::Vec3(), Target->position, Target->rcs_m2);
	if (Det.detected && Det.range_m <= DemoLaunchRangeM)
	{
		SimWorld->LaunchMissile(DemoMissile, DemoSite, Det.azimuth_rad, Det.elevation_rad + simcore::DegToRad(10.0), DemoTargetId);
		bDemoLaunched = true;
	}
}

void USimWorldSubsystem::BroadcastEvents()
{
	for (const simcore::SimEvent& E : SimWorld->DrainEvents())
	{
		FSimEvent Out;
		Out.Type = ToUnrealEventType(E.type);
		Out.TimeSeconds = E.time_s;
		Out.MissileId = E.missile_id;
		Out.AircraftId = E.aircraft_id;
		Out.MissDistanceMeters = E.miss_distance_m;
		UE_LOG(LogSAM3D, Log, TEXT("t=%.2fs event %d missile %d aircraft %d miss %.1f m"),
			Out.TimeSeconds, static_cast<int32>(Out.Type), Out.MissileId, Out.AircraftId, Out.MissDistanceMeters);
		OnSimEvent.Broadcast(Out);
	}
}

// ---------------------------------------------------------------------------------------------- scenario mode

FString USimWorldSubsystem::ResolveDataDirectory() const
{
	if (!DataDirectory.IsEmpty())
	{
		return DataDirectory;
	}
	// <repo>/unreal/SAM3D/SAM3D.uproject -> <repo>/data
	return FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT(".."), TEXT(".."), TEXT("data")));
}

void USimWorldSubsystem::BeginReview()
{
	if (!FParse::Param(FCommandLine::Get(), TEXT("SimReview")) && GetLaunchOption(TEXT("SimReview")) != TEXT("1")) return;
	ReviewRecorder = OpenSimReview("Unreal");
	if (!ReviewRecorder) return;
	if (Session && Session->MutableCampaign()) Session->MutableCampaign()->Observe(ReviewRecorder);
	SampleReview();
}

void USimWorldSubsystem::SampleReview(bool bFinal)
{
	if (!ReviewRecorder) return;
	if (Session)
	{
		ReviewRecorder->SessionStep(*Session, bFinal);
		if (bFinal && Session->Campaign()) ReviewRecorder->Frame(*Session->Campaign(), true);
	}
	else if (Link)
	{
		ReviewRecorder->SceneStep(Link->Post(), "Post", 0.0, bFinal);
		ReviewRecorder->SceneStep(Link->Osa(), "Osa " + Link->Callsign(), 0.0, bFinal);
	}
	else if (Runner) ReviewRecorder->SceneStep(*Runner, "Station", 0.0, bFinal);
	else if (SimWorld) ReviewRecorder->WorldStep(*SimWorld);
	if (bFinal || !ReviewRecorder->Good())
	{
		ReviewRecorder->Close();
		if (!ReviewRecorder->Good()) UE_LOG(LogSAM3D, Warning, TEXT("Review recording stopped on a write error"));
		ReviewRecorder.reset();
	}
}

void USimWorldSubsystem::ClearScenario()
{
	SampleReview(true);
	HelpMemoState = simcore::HelpMemo();
	Tutorial.Reset();
	TutorialUiState = simcore::TutorialUi();
	Runner = nullptr;
	Link.Reset();
	OwnedRunner.Reset();
	CampaignDirector.Reset();
	Session.Reset();
	bCampaignWaiting = false;
	CampaignWoken.Reset();
	CampaignWokenAtS = -1.0;
	CampaignSavedLabel.Reset();
	ResetEntityCache();
}

bool USimWorldSubsystem::LoadScenario(const FString& ScenarioFile, FString& OutError)
{
	const FString DataDir = ResolveDataDirectory();
	const FString Path = FPaths::Combine(DataDir, ScenarioFile);
	std::string Error;
	// A battery link (a file with "link_id": two scenarios, the Osa's and the post's) or one scenario.
	FString Text;
	const bool bLink = FFileHelper::LoadFileToString(Text, *Path) && Text.Contains(TEXT("\"link_id\""));
	TUniquePtr<simcore::BatteryLink> NewLink;
	TUniquePtr<simcore::ScenarioRunner> NewRunner;
	// The time of day (roadmap R7): the menu's ?SimTime=<preset> (and ?SimHour=<h> for an hour), or -SimTime= on the
	// command line (a developer's override, even of a mission that holds its time). None: the mission's own.
	simcore::TimePreset TimeChoice = simcore::TimePreset::Mission;
	double TimeHour = 0.0;
	{
		const FString TimeOption = GetLaunchOption(TEXT("SimTime"));
		if (!TimeOption.IsEmpty() && !simcore::ParseTimePreset(ToStd(TimeOption.ToLower()), TimeChoice))
		{
			UE_LOG(LogSAM3D, Warning, TEXT("SimTime=%s is not mission, dawn, day, dusk, night or hour: the mission's own time"), *TimeOption);
			TimeChoice = simcore::TimePreset::Mission;
		}
		FString ShotsFolder;
		if (TimeOption.IsEmpty() && (FParse::Param(FCommandLine::Get(), TEXT("SimFxShotsNight")) ||
			FParse::Value(FCommandLine::Get(), TEXT("-SimFxShotsNight="), ShotsFolder)))
		{
			TimeChoice = simcore::TimePreset::Night;  // the effects' night photographs (docs/fx/README.md)
		}
		const FString HourOption = GetLaunchOption(TEXT("SimHour"));
		if (!HourOption.IsEmpty())
		{
			TimeHour = FCString::Atod(*HourOption);
			if (TimeOption.IsEmpty())
			{
				TimeChoice = simcore::TimePreset::Hour;  // -SimHour=17.5 alone means that hour
			}
		}
	}
	// -SimDate=YYYY-MM-DD: a developer's override of the sky clock's date (the moon's phase and place, the sun's hours;
	// roadmap R8's night shots). The ground's crops keep the scenario's own date.
	FString DateOption;
	FParse::Value(FCommandLine::Get(), TEXT("SimDate="), DateOption);
	const std::string DateStd = ToStd(DateOption);
	const auto ApplyTime = [TimeChoice, TimeHour, DateStd](simcore::ScenarioDef& Def)
	{
		int Year = 0;
		int Day = 0;
		if (!DateStd.empty() && simcore::ParseIsoDate(DateStd, Year, Day))
		{
			Def.year = Year;
			Def.clock.day_of_year = Day;
			Def.clock.year = Year;
		}
		simcore::ApplyTimeChoice(Def, TimeChoice, TimeHour);
	};
	if (bLink)
	{
		std::unique_ptr<simcore::BatteryLink> Loaded = simcore::LoadBatteryLinkFile(ToStd(Path), ToStd(DataDir), &Error, nullptr, ApplyTime);
		if (Loaded)
		{
			NewLink = TUniquePtr<simcore::BatteryLink>(Loaded.release());
		}
	}
	else
	{
		simcore::ScenarioDef Def;
		simcore::ConsoleData Console;
		if (simcore::LoadScenarioFile(ToStd(Path), ToStd(DataDir), Def, Console, &Error))
		{
			ApplyTime(Def);
			NewRunner = MakeUnique<simcore::ScenarioRunner>(std::move(Def), std::move(Console));
		}
	}
	if (!NewLink && !NewRunner)
	{
		OutError = ToF(Error);
		UE_LOG(LogSAM3D, Error, TEXT("Scenario failed to load: %s"), *OutError);
		return false;
	}
	StopEmDemo();  // it runs on the old world's frame and terrain
	SimWorld.Reset();
	bDemoActive = false;
	SampledTerrain.Reset();
	Cabin.Reset();
	ClearScenario();
	if (NewLink)
	{
		Link = MoveTemp(NewLink);
		// The player starts in the Osa; SimVehicle=post (the menu's ?SimVehicle or -SimVehicle) puts him in the PU-12M.
		Runner = GetLaunchOption(TEXT("SimVehicle")) == TEXT("post") ? &Link->Post() : &Link->Osa();
	}
	else
	{
		OwnedRunner = MoveTemp(NewRunner);
		Runner = OwnedRunner.Get();
	}
	Accumulator = 0.0;
	DebriefEntriesSent = 0;
	bHasServerSky = false;  // a client takes the server's sky again with its next console (roadmap S8)
	ResetEntityCache();
	BeginReview();
	UE_LOG(LogSAM3D, Log, TEXT("Scenario loaded: %s (%s)%s"), *ToF(Runner->Def().name), *Path,
		Link ? *FString::Printf(TEXT(", a battery link: the player in %s"), Runner == &Link->Post() ? TEXT("the PU-12M") : TEXT("the Osa")) : TEXT(""));
	{
		const simcore::SunLight& Light = Runner->LightNow();
		const FString Chosen = TimeChoice == simcore::TimePreset::Mission ? FString(TEXT("the mission's own")) : ToF(simcore::TimePresetName(TimeChoice));
		UE_LOG(LogSAM3D, Log, TEXT("Time of day: %s %s (%s, the sun %.1f deg)"), *Chosen,
			*ToF(simcore::FormatLocalHour(Runner->Clock().start_local_h)), *ToF(simcore::LightPhaseName(Light.phase)), Light.sun_elevation_deg);
	}
	ApplyHelperLevel();
	ApplyFaultsPreference();
	LoadCrewPresentation(DataDir);
	BroadcastNewDebriefEntries();
	return true;
}

// ---------------------------------------------------------------------------------------------- the campaign (track O, O1)

namespace
{
	const TCHAR* const CampaignsFile = TEXT("campaign/campaigns.json");
}

FString USimWorldSubsystem::CampaignSaveFile()
{
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Campaign"), TEXT("campaign.json"));
}

bool USimWorldSubsystem::GetCampaignChoices(TArray<FSimCampaignChoice>& Out, FString& OutError) const
{
	Out.Reset();
	simcore::campaign::CampaignsData Data;
	std::string Error;
	if (!simcore::campaign::LoadCampaignsData(ToStd(ResolveDataDirectory()), ToStd(CampaignsFile), Data, &Error))
	{
		OutError = ToF(Error);
		return false;
	}
	for (const simcore::campaign::CampaignAdversary& A : Data.adversaries)
	{
		FSimCampaignChoice& C = Out.AddDefaulted_GetRef();
		C.Id = ToF(A.id);
		C.Label = ToF(A.label);
		C.Line = ToF(A.line);
		C.Mission = ToF(A.mission);
		C.bPlayable = A.playable;
		C.NotYet = ToF(A.not_yet);
	}
	return true;
}

bool USimWorldSubsystem::ReadCampaignSave(FString& OutLabel, FString& OutAdversary, FString& OutSeat) const
{
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *CampaignSaveFile()))
	{
		return false;
	}
	simcore::campaign::CampaignSave Save;
	if (!simcore::campaign::LoadCampaignSaveJson(ToStd(Text), Save))
	{
		return false;
	}
	OutLabel = ToF(Save.label);
	OutAdversary = ToF(Save.adversary);
	OutSeat = ToF(Save.seat);
	return true;
}

bool USimWorldSubsystem::StartCampaign(const FString& How, const FString& Seat, FString& OutError)
{
	const FString DataDir = ResolveDataDirectory();
	const std::string Data = ToStd(DataDir);
	std::string Error;
	simcore::campaign::MissionSessionDef Def;
	simcore::campaign::CampaignSave Header;
	simcore::campaign::CampaignSave Saved;  // a continue's: Def points into its battery until the session has started
	if (How.StartsWith(TEXT("new:")))
	{
		simcore::campaign::CampaignsData Campaigns;
		if (!simcore::campaign::LoadCampaignsData(Data, ToStd(CampaignsFile), Campaigns, &Error) ||
			!simcore::campaign::NewCampaign(Campaigns, ToStd(How.Mid(4)), Data, ToStd(Seat), Def, Header, &Error))
		{
			OutError = ToF(Error);
			return false;
		}
#if WITH_DEV_AUTOMATION_TESTS
		// Photograph a daylight duty cycle, including the morning support window.
		if (FApp::IsUnattended() && FParse::Param(FCommandLine::Get(), TEXT("SimSortieCheck")))
		{
			Def.day = 2;
			Def.start_hour = FParse::Param(FCommandLine::Get(), TEXT("SimRemoteCheck")) ? 9.98 : 10.;
		}
#endif
	}
	else if (How == TEXT("continue"))
	{
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *CampaignSaveFile()))
		{
			OutError = TEXT("No campaign is saved yet.");
			return false;
		}
		if (!simcore::campaign::LoadCampaignSaveJson(ToStd(Text), Saved, &Error))
		{
			OutError = TEXT("The saved campaign does not read: ") + ToF(Error);
			return false;
		}
		if (!Seat.IsEmpty())
		{
			Saved.seat = ToStd(Seat);
		}
		Header = Saved;
		Def = simcore::campaign::ResumeCampaign(Saved, Data);
	}
	else
	{
		OutError = FString::Printf(TEXT("SimWar=%s is not new:<adversary> or continue"), *How);
		return false;
	}
	TUniquePtr<simcore::campaign::MissionSession> NewSession = MakeUnique<simcore::campaign::MissionSession>();
	if (!NewSession->Start(Def, Data, &Error))
	{
		OutError = ToF(Error);
		UE_LOG(LogSAM3D, Error, TEXT("The campaign does not start: %s"), *OutError);
		return false;
	}
	StopEmDemo();
	SimWorld.Reset();
	bDemoActive = false;
	SampledTerrain.Reset();
	Cabin.Reset();
	ClearScenario();
	Session = MoveTemp(NewSession);
	// O3: a launcher commander's seat ("osa:<station>") is played in the battery's Osa beside the post.
	const FString SavedSeat = ToF(Header.seat);
	const bool bOsaSeat = SavedSeat.StartsWith(TEXT("osa:")) && Session->Osa() != nullptr;
	Runner = bOsaSeat ? Session->Osa() : &Session->Runner();
	BeginReview();
	CampaignHeader = Header;
	CampaignSeat = Header.seat.empty() ? ToF(Runner->Cmdr()) : SavedSeat;
	CampaignSeat.RemoveFromStart(TEXT("osa:"));
	CampaignSeat.RemoveFromStart(TEXT("post:"));
	CampaignEnemy = ToF(Header.adversary);  // as the menu names it ("the rebels")
	{
		TArray<FSimCampaignChoice> Choices;
		FString Ignored;
		GetCampaignChoices(Choices, Ignored);
		for (const FSimCampaignChoice& C : Choices)
		{
			if (C.Id == CampaignEnemy)
			{
				CampaignEnemy = C.Label.ToLower();
			}
		}
	}
	CampaignDirector = MakeUnique<simcore::campaign::Director>(ToStd(CampaignSeat));
	CampaignDirector->FollowPlayer("Player");  // the seat the player takes with T (TakeCrewSeat)
	CampaignSavedLabel = ToF(Saved.label);
	Accumulator = 0.0;
	DebriefEntriesSent = 0;
	bHasServerSky = false;
	ResetEntityCache();
	UE_LOG(LogSAM3D, Log, TEXT("Campaign %s: against %s, %s, as %s (the war's hour %.2f)"), How == TEXT("continue") ? TEXT("continued") : TEXT("begun"),
		*CampaignEnemy, *ToF(simcore::FormatLocalHour(Runner->Clock().start_local_h)), *CampaignSeat, Session->CampaignHourAtStart());
	ApplyHelperLevel();
	LoadCrewPresentation(DataDir);
	BroadcastNewDebriefEntries();
	return true;
}

void USimWorldSubsystem::SetCampaignWaiting(bool bWait)
{
	if (!Session || bWait == bCampaignWaiting)
	{
		return;
	}
	bCampaignWaiting = bWait && !Runner->Finished();
	Accumulator = 0.0;
	UE_LOG(LogSAM3D, Log, TEXT("Campaign: %s at %s"), bCampaignWaiting ? TEXT("waiting") : TEXT("the wait stopped"),
		*ToF(simcore::FormatLocalHour(Runner->Clock().LocalHourAt(Runner->Time()))));
}

void USimWorldSubsystem::AfterCampaignStep()
{
	if (CampaignDirector)
	{
		const std::vector<simcore::campaign::Wake> Wakes = CampaignDirector->Step(*Runner);
		// O1: the director follows the player to the seat he takes, and the save's seat is that one.
		const FString NowSeat = ToF(CampaignDirector->Seat());
		if (NowSeat != CampaignSeat)
		{
			CampaignSeat = NowSeat;
			const bool bInOsa = Session->Osa() != nullptr && Runner == Session->Osa();
			CampaignHeader.seat = ToStd((bInOsa ? FString(TEXT("osa:")) : FString()) + CampaignSeat);
			UE_LOG(LogSAM3D, Log, TEXT("Campaign: the director follows the player to the %s's seat"), *CampaignSeat);
		}
		if (!Wakes.empty())
		{
			CampaignWoken = ToF(Wakes.back().detail);
			CampaignWokenAtS = Runner->Time();
			if (bCampaignWaiting)
			{
				bCampaignWaiting = false;
				UE_LOG(LogSAM3D, Log, TEXT("Campaign: woken at %s (%s): %s"), *ToF(simcore::FormatLocalHour(Runner->Clock().LocalHourAt(Runner->Time()))),
					*ToF(Wakes.back().why), *CampaignWoken);
			}
		}
	}
	// The seam at the regiment's evening briefing or at a new task's start: the campaign's save, and a wait ends there.
	simcore::campaign::MissionSession::Seam Seam;
	if (Session->TakeSeam(Seam))
	{
		const simcore::campaign::CampaignSave Save = simcore::campaign::SaveOfSeam(CampaignHeader, *Session, Seam);
		const FString File = CampaignSaveFile();
		FString MenuTest;
		if (FParse::Value(FCommandLine::Get(), TEXT("SimMenuTest="), MenuTest))
		{
			// A scripted menu check never overwrites the player's campaign.
			UE_LOG(LogSAM3D, Log, TEXT("Campaign: %s not saved (a menu check)"), *ToF(Save.label));
		}
		else if (FFileHelper::SaveStringToFile(ToF(simcore::campaign::CampaignSaveJson(Save)), *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
		{
			CampaignSavedLabel = ToF(Save.label);
			UE_LOG(LogSAM3D, Log, TEXT("Campaign saved: %s (%s)"), *CampaignSavedLabel, *File);
		}
		else
		{
			UE_LOG(LogSAM3D, Error, TEXT("Campaign: the save could not be written to %s"), *File);
		}
		CampaignWoken = Seam.kind == "task" ? FString::Printf(TEXT("the regiment's new task (saved: %s)"), *CampaignSavedLabel)
											: FString::Printf(TEXT("the regiment's evening briefing (saved: %s)"), *CampaignSavedLabel);
		CampaignWokenAtS = Runner->Time();
		bCampaignWaiting = false;
	}
}

FString USimWorldSubsystem::GetCampaignRevealText() const
{
	if (!Session || Runner == nullptr)
	{
		return FString();
	}
	return ToF(simcore::campaign::MakeReveal(*Session).Text());
}

FString USimWorldSubsystem::GetCampaignStatus() const
{
	if (!Session || Runner == nullptr)
	{
		return FString();
	}
	const double T = Runner->Time();
	const double StartHour = Session->Campaign() != nullptr ? Session->Campaign()->Data().theatre.start_hour : 0.0;
	const int32 Day = FMath::FloorToInt32((Session->CampaignHourAtStart() + T / 3600.0 + StartHour) / 24.0) + 1;
	FString Line = FString::Printf(TEXT("Campaign against %s   Day %d, %s"), *CampaignEnemy, Day, *ToF(simcore::FormatLocalHour(Runner->Clock().LocalHourAt(T))));
	if (bCampaignWaiting)
	{
		return Line + TEXT("   waiting until something reaches you (Esc stops)");
	}
	if (CampaignWokenAtS >= 0.0 && T - CampaignWokenAtS < 120.0)
	{
		return Line + TEXT("   ") + CampaignWoken;
	}
	return Line + TEXT("   Esc, W: wait");
}

bool USimWorldSubsystem::SwitchLinkedVehicle()
{
	// Networked, each player chooses his vehicle when he joins (-SimVehicle=post) and his seat says which; a mid-game
	// move would need his streams and his seat moved with him, so it is single player only.
	if (!Link || IsMirrorOnly() || (GetWorld() != nullptr && GetWorld()->GetNetMode() != NM_Standalone))
	{
		return false;
	}
	Runner = Runner == &Link->Osa() ? &Link->Post() : &Link->Osa();
	ResetEntityCache();  // its world's aircraft and its movers
	const FString DataDir = ResolveDataDirectory();
	const FString CabinFile = GetDefaultCabinFile();
	FString Error;
	if (CabinFile.IsEmpty() || !LoadCabin(CabinFile, Error))
	{
		Cabin.Reset();
	}
	LoadCrewPresentation(DataDir);
	DebriefEntriesSent = Runner->Log().Entries().size();  // its log from here on (not replayed)
	UE_LOG(LogSAM3D, Log, TEXT("Battery link: the player moves to %s"), Runner == &Link->Post() ? TEXT("the PU-12M") : TEXT("the Osa"));
	return true;
}

FString USimWorldSubsystem::GetOtherLinkedVehicle() const
{
	if (!Link)
	{
		return FString();
	}
	return Runner == &Link->Post() ? FString::Printf(TEXT("the Osa %s"), *ToF(Link->Callsign())) : FString(TEXT("the PU-12M"));
}

void USimWorldSubsystem::LoadCrewPresentation(const FString& DataDir)
{
	std::string Error;
	// The crew's bodies and voices (roadmap 8.10): presentation data, so a scenario runs without them.
	{
		TUniquePtr<simcore::BodyData> Bodies = MakeUnique<simcore::BodyData>();
		if (simcore::LoadBodyDataFile(ToStd(FPaths::Combine(DataDir, TEXT("crew/body.json"))), *Bodies, &Error))
		{
			CrewBodies = MoveTemp(Bodies);
		}
		else
		{
			CrewBodies.Reset();
			UE_LOG(LogSAM3D, Warning, TEXT("Crew bodies: %s"), *ToF(Error));
		}
		TUniquePtr<simcore::VoiceData> Voices = MakeUnique<simcore::VoiceData>();
		const simcore::CrewData* Crew = Runner->Def().has_crew_data ? &Runner->Def().crew_data : nullptr;
		if (simcore::LoadVoiceDataFile(ToStd(FPaths::Combine(DataDir, TEXT("crew/voices.json"))), Crew, *Voices, &Error))
		{
			CrewVoices = MoveTemp(Voices);
		}
		else
		{
			CrewVoices.Reset();
			UE_LOG(LogSAM3D, Warning, TEXT("Crew voices: %s"), *ToF(Error));
		}
	}
}

bool USimWorldSubsystem::RequestC2Source(const FString& SourceId, const FString& Why)
{
	simcore::ScenarioRunner* ActiveRunner = GetScenarioRunner();
	if (ActiveRunner == nullptr)
	{
		return false;
	}
	return ActiveRunner->RequestC2Source(std::string(TCHAR_TO_UTF8(*SourceId)), "Player", std::string(TCHAR_TO_UTF8(*Why)));
}

bool USimWorldSubsystem::TuneC2Radio(int32 Set, int32 Preset)
{
	simcore::ScenarioRunner* ActiveRunner = GetScenarioRunner();
	return ActiveRunner != nullptr && ActiveRunner->TuneC2Radio(Set, Preset, "Player");
}

bool USimWorldSubsystem::ListenToC2Radio(int32 Set)
{
	simcore::ScenarioRunner* ActiveRunner = GetScenarioRunner();
	return ActiveRunner != nullptr && ActiveRunner->ListenToC2Radio(Set, "Player");
}

int32 USimWorldSubsystem::GetC2RadioPreset(int32 Set) const
{
	const simcore::ScenarioRunner* ActiveRunner = GetScenarioRunner();
	if (ActiveRunner == nullptr || ActiveRunner->C2() == nullptr || Set < 0 || Set > 1)
	{
		return 0;
	}
	return ActiveRunner->C2()->Radios()[static_cast<size_t>(Set)].preset;
}

FString USimWorldSubsystem::GetC2PresetSource(int32 Preset) const
{
	const simcore::ScenarioRunner* ActiveRunner = GetScenarioRunner();
	if (ActiveRunner == nullptr || ActiveRunner->C2() == nullptr)
	{
		return FString();
	}
	return FString(UTF8_TO_TCHAR(ActiveRunner->C2()->PresetSource(Preset).c_str()));
}

FString USimWorldSubsystem::GetActiveC2Source() const
{
	const simcore::ScenarioRunner* ActiveRunner = GetScenarioRunner();
	if (ActiveRunner == nullptr || ActiveRunner->C2() == nullptr)
	{
		return FString();
	}
	return FString(UTF8_TO_TCHAR(ActiveRunner->C2()->ActiveId().c_str()));
}

TArray<FString> USimWorldSubsystem::GetC2SourceIds() const
{
	TArray<FString> Ids;
	const simcore::ScenarioRunner* ActiveRunner = GetScenarioRunner();
	if (ActiveRunner != nullptr && ActiveRunner->C2() != nullptr)
	{
		for (size_t i = 0; i < ActiveRunner->C2()->Size(); ++i)
		{
			Ids.Add(FString(UTF8_TO_TCHAR(ActiveRunner->C2()->Def(i).id.c_str())));
		}
	}
	return Ids;
}

bool USimWorldSubsystem::LoadCabin(const FString& CabinFile, FString& OutError)
{
	if (!Runner)
	{
		OutError = TEXT("load a scenario first");
		return false;
	}
	const FString Path = FPaths::Combine(ResolveDataDirectory(), CabinFile);
	TUniquePtr<simcore::CabinLayout> Loaded = MakeUnique<simcore::CabinLayout>();
	std::string Error;
	if (!simcore::LoadCabinFile(ToStd(Path), Runner->Console(), *Loaded, &Error))
	{
		OutError = ToF(Error);
		UE_LOG(LogSAM3D, Error, TEXT("Cabin failed to load: %s"), *OutError);
		return false;
	}
	for (const std::string& Id : Loaded->UnplacedControls(Runner->Console().panel))
	{
		UE_LOG(LogSAM3D, Warning, TEXT("Cabin %s doesn't place control %s"), *CabinFile, *ToF(Id));
	}
	Cabin = MoveTemp(Loaded);
	UE_LOG(LogSAM3D, Log, TEXT("Cabin loaded: %s"), *Path);
	return true;
}

static ESimPlayerActionResult ToActionResult(simcore::StepResult Result)
{
	switch (Result)
	{
	case simcore::StepResult::Accepted: return ESimPlayerActionResult::Accepted;
	case simcore::StepResult::AcceptedEarly: return ESimPlayerActionResult::AcceptedEarly;
	case simcore::StepResult::NotNextStep: return ESimPlayerActionResult::OutOfOrder;
	case simcore::StepResult::WaitRequired: return ESimPlayerActionResult::NotYet;
	case simcore::StepResult::Blocked: return ESimPlayerActionResult::Blocked;
	case simcore::StepResult::ProcedureComplete: return ESimPlayerActionResult::Moved;
	// A multi-position switch turned one click toward the position its step wants: a move on the way, not a mistake.
	case simcore::StepResult::Toward: return ESimPlayerActionResult::Moved;
	case simcore::StepResult::UnknownControl:
	case simcore::StepResult::InvalidPosition: break;
	}
	return ESimPlayerActionResult::Invalid;
}

ESimPlayerActionResult USimWorldSubsystem::PlayerSetControl(const FString& ControlId, int32 Position)
{
	// Multiplayer crew: a seated player's hands go through the seat (to the server, or straight in on the server).
	if (USimCrewSeatComponent* Seat = LocalCrewSeat.Get())
	{
		if (!Seat->SeatRole.IsEmpty())
		{
			if (IsMirrorOnly())
			{
				Seat->SetControl(ControlId, Position);
				return ESimPlayerActionResult::Sent;
			}
			if (!Runner)
			{
				return ESimPlayerActionResult::Invalid;
			}
			std::string Why;
			const simcore::StepResult R = Runner->SeatSet(ToStd(Seat->SeatRole), ToStd(ControlId), Position, &Why);
			BroadcastNewDebriefEntries();
			return ToActionResult(R);
		}
	}
	if (!Runner || IsMirrorOnly())
	{
		return ESimPlayerActionResult::Invalid;
	}
	// A single player who took the control's seat (T in the cabin, docs/crew/08): his move goes through the seat, so the
	// orders he was given there (and the NPC commander watching them) see it.
	if (const simcore::ControlDef* Def = Runner->Console().panel.Find(ToStd(ControlId)))
	{
		if (!Def->station.empty() && !Runner->SeatHolder(Def->station).empty())
		{
			std::string Why;
			const simcore::StepResult R = Runner->SeatSet(Def->station, ToStd(ControlId), Position, &Why);
			BroadcastNewDebriefEntries();
			return ToActionResult(R);
		}
	}
	const simcore::StepResult Result = Runner->PlayerSet(ToStd(ControlId), Position);
	BroadcastNewDebriefEntries();
	return ToActionResult(Result);
}

bool USimWorldSubsystem::PlayerTurnWheel(const FString& ControlId, double Value)
{
	LastWheelRefusal.Reset();
	// At a held seat simcore says why a turn did nothing: the servo has it, its lock, its stop.
	auto Turn = [this, &ControlId, Value](const std::string& Role)
	{
		std::string Why;
		const bool bTurned = Runner->SeatTurn(Role, ToStd(ControlId), Value, &Why);
		LastWheelRefusal = bTurned ? FString() : ToF(Why);
		return bTurned;
	};
	if (USimCrewSeatComponent* Seat = LocalCrewSeat.Get())
	{
		if (!Seat->SeatRole.IsEmpty())
		{
			if (IsMirrorOnly())
			{
				Seat->TurnWheel(ControlId, Value);
				return true;
			}
			return Runner && Turn(ToStd(Seat->SeatRole));
		}
	}
	if (Runner && !IsMirrorOnly())
	{
		if (const simcore::ControlDef* Def = Runner->Console().panel.Find(ToStd(ControlId)))
		{
			if (!Def->station.empty() && !Runner->SeatHolder(Def->station).empty())
			{
				return Turn(Def->station);
			}
		}
	}
	return Runner && !IsMirrorOnly() && Runner->PlayerTurn(ToStd(ControlId), Value);
}

bool USimWorldSubsystem::SetPlayerProcedure(const FString& ProcedureId)
{
	if (!Runner || !Runner->SetPlayerProcedure(ToStd(ProcedureId)))
	{
		return false;
	}
	BroadcastNewDebriefEntries();
	return true;
}

bool USimWorldSubsystem::IsLampLit(const FString& LampId) const
{
	if (!Runner || !Cabin)
	{
		return false;
	}
	const std::string Id = ToStd(LampId);
	for (const simcore::CabinLamp& Lamp : Cabin->lamps)
	{
		if (Lamp.id == Id)
		{
			return simcore::CabinLayout::LampLit(Lamp, Runner->Console().panel, Runner->Console().equipment);
		}
	}
	return false;
}

// ---------------------------------------------------------------------------------------------- the tutorial guide

bool USimWorldSubsystem::LoadTutorial(const FString& TutorialFile, FString& OutError)
{
	Tutorial.Reset();
	TutorialUiState = simcore::TutorialUi();
	if (!Runner)
	{
		OutError = TEXT("no scenario running");
		return false;
	}
	simcore::TutorialDef Def;
	std::string Error;
	if (!simcore::LoadTutorialFile(ToStd(ResolveDataDirectory()), ToStd(TutorialFile), Def, &Error) ||
		!simcore::CheckTutorialAgainst(Def, *Runner, &Error))
	{
		OutError = ToF(Error);
		return false;
	}
	Tutorial = MakeUnique<simcore::TutorialGuide>(std::move(Def));
	if (!Tutorial->Bind(*Runner, &Error))
	{
		OutError = ToF(Error);
		Tutorial.Reset();
		return false;
	}
	Tutorial->SetPlayerName(simcore::ScenarioRunner::kPlayerName);
	TutorialStepShownAt = 0.0;
	TutorialLastDone.Reset();
	TutorialLastDoneAt = -1000.0;
	bTutorialFastForward = false;
	UE_LOG(LogSAM3D, Log, TEXT("Tutorial: %s, %d steps%s"), *TutorialFile, static_cast<int32>(Tutorial->Count()),
		Tutorial->Def().strict ? TEXT(", strict") : TEXT(""));
	OnTutorialStep();
	return true;
}

FSimTutorialStep USimWorldSubsystem::GetTutorialStep() const
{
	FSimTutorialStep Out;
	const simcore::TutorialStep* Step = Tutorial && Runner ? Tutorial->Current() : nullptr;
	if (Step == nullptr)
	{
		return Out;
	}
	const simcore::TutorialStatus St = Tutorial->Status(*Runner, TutorialUiState);
	Out.Guide = ToF(Tutorial->Def().title);
	Out.Chapter = ToF(St.chapter);
	Out.Number = static_cast<int32>(Tutorial->Index()) + 1;
	Out.Count = static_cast<int32>(Tutorial->Count());
	Out.Id = ToF(Step->id);
	Out.Title = ToF(Step->title);
	for (const std::string& L : Step->lines)
	{
		Out.Lines.Add(ToF(L));
	}
	Out.Why = ToF(Step->why);
	Out.Hint = ToF(Step->hint);
	switch (St.phase)
	{
	case simcore::TutorialStatus::Phase::Read: Out.Phase = ESimTutorialPhase::Read; break;
	case simcore::TutorialStatus::Phase::Wait: Out.Phase = ESimTutorialPhase::Wait; break;
	case simcore::TutorialStatus::Phase::Act: Out.Phase = ESimTutorialPhase::Act; break;
	case simcore::TutorialStatus::Phase::Watch: Out.Phase = ESimTutorialPhase::Watch; break;
	case simcore::TutorialStatus::Phase::End: Out.Phase = ESimTutorialPhase::End; break;
	default: Out.Phase = ESimTutorialPhase::None; break;
	}
	Out.WaitText = ToF(St.wait_text);
	Out.Control = ToF(St.control);
	Out.ControlLabel = ToF(St.control_label);
	Out.Station = ToF(St.station);
	Out.Place = ToF(St.place);
	Out.PlaceLabel = ToF(St.place_label);
	Out.Away = ToF(St.away);
	Out.Position = St.position;
	Out.PositionLabel = ToF(St.position_label);
	Out.CurrentPosition = St.current_position;
	Out.bWheel = St.wheel;
	Out.bTargetKnown = St.target_known;
	Out.Target = St.target;
	Out.Tolerance = St.tolerance;
	Out.Value = St.value;
	Out.bWraps = St.wraps;
	Out.bOnMark = St.on_mark;
	Out.Order = ToF(St.order);
	Out.OrderRu = ToF(St.order_ru);
	Out.OrderEn = ToF(St.order_en);
	Out.bReport = St.report;
	Out.Look = Step->look.empty() ? Out.Control : ToF(Step->look);
	Out.Feedback = ToF(St.feedback);
	Out.bFastForward = St.fast_forward;
	Out.Seat = ToF(Tutorial->Def().seat);
	Out.bStrict = Tutorial->Def().strict;
	for (const simcore::TutorialCondition& C : Step->done_when)
	{
		Out.DoneWhen.Add(ToF(C.text));
	}
	Out.bLast = Tutorial->AtEnd();
	Out.bReview = St.review;
	Out.bInstructor = St.instructor;
	Out.bCanGoBack = Tutorial->Index() > 0;
	Out.ShownSeconds = static_cast<float>(TutorialUiState.real_time_s - TutorialStepShownAt);
	Out.LastDone = TutorialLastDone;
	Out.LastDoneSeconds = static_cast<float>(TutorialUiState.real_time_s - TutorialLastDoneAt);
	return Out;
}

void USimWorldSubsystem::SkipTutorialStep()
{
	if (Tutorial && Runner && CanSkipTutorialStep())
	{
		// Passed at once, or the instructor does it and the step finishes as if the learner had (the next comes up then).
		const size_t Was = Tutorial->Index();
		Tutorial->Skip(*Runner, TutorialUiState);
		if (Tutorial->Index() != Was)
		{
			TutorialStepShownAt = TutorialUiState.real_time_s;
			OnTutorialStep();
		}
		UE_LOG(LogSAM3D, Log, TEXT("Tutorial: step %d skipped%s"), static_cast<int32>(Was) + 1,
			Tutorial->Index() != Was ? TEXT("") : TEXT(": the instructor does it"));
	}
}

bool USimWorldSubsystem::CanSkipTutorialStep() const
{
	return Tutorial && !Tutorial->AtEnd();
}

void USimWorldSubsystem::BackTutorialStep()
{
	if (Tutorial && Runner && Tutorial->Back(*Runner, TutorialUiState))
	{
		TutorialStepShownAt = TutorialUiState.real_time_s;
		OnTutorialStep();
		UE_LOG(LogSAM3D, Log, TEXT("Tutorial: back to step %d"), static_cast<int32>(Tutorial->Index()) + 1);
	}
}

void USimWorldSubsystem::NoteTutorialContinue()
{
	if (Tutorial)
	{
		++TutorialUiState.continues;
	}
}

FString USimWorldSubsystem::GetTutorialRefusal(const FString& ControlId) const
{
	return Tutorial && Runner ? ToF(Tutorial->Refusal(*Runner, ToStd(ControlId), TutorialUiState)) : FString();
}

FString USimWorldSubsystem::GetTutorialMenuRefusal(const FString& CalloutId) const
{
	return Tutorial && Runner ? ToF(Tutorial->MenuRefusal(*Runner, ToStd(CalloutId), TutorialUiState)) : FString();
}

bool USimWorldSubsystem::IsTutorialStrict() const
{
	return Tutorial && Tutorial->Def().strict;
}

bool USimWorldSubsystem::TakeTutorialSpeech(FString& OutLine)
{
	if (TutorialSpeech.IsEmpty())
	{
		return false;
	}
	OutLine = MoveTemp(TutorialSpeech);
	TutorialSpeech.Reset();
	return true;
}

void USimWorldSubsystem::OnTutorialStep()
{
	// The instructor says the new step: its title, and its first line when it is an action (a reading step's lines are
	// read on the card).
	const simcore::TutorialStep* Step = Tutorial ? Tutorial->Current() : nullptr;
	if (Step == nullptr)
	{
		return;
	}
	std::string Words = simcore::InstructorSpeech(Step->title);
	if (!Step->continue_key && !Step->lines.empty())
	{
		const char Last = Words.empty() ? '.' : Words.back();
		Words += Last == '!' || Last == '?' || Last == '.' || Last == ':' ? " " : ". ";
		Words += simcore::InstructorSpeech(Step->lines[0]);
	}
	TutorialSpeech = ToF(Words);
}

void USimWorldSubsystem::SetTutorialView(const FString& ViewKey, bool bInCabin, const FString& Seat, const FString& Holding)
{
	TutorialUiState.view = ToStd(ViewKey);
	TutorialUiState.views_used.insert(TutorialUiState.view);
	TutorialUiState.in_cabin = bInCabin;
	TutorialUiState.seat = ToStd(Seat);
	TutorialUiState.holding = ToStd(Holding);
}

void USimWorldSubsystem::NoteTutorialEvent(const FString& Event)
{
	if (Tutorial)
	{
		TutorialUiState.events.insert(ToStd(Event));
	}
}

void USimWorldSubsystem::UpdateTutorial(float DeltaTime)
{
	if (!Tutorial || !Runner)
	{
		return;
	}
	TutorialUiState.real_time_s += DeltaTime;  // not while paused: the tick returns before this
	const std::size_t Was = Tutorial->Index();
	if (Tutorial->Update(*Runner, TutorialUiState))
	{
		TutorialStepShownAt = TutorialUiState.real_time_s;
		TutorialLastDone = ToF(Tutorial->Def().steps[Was].title);
		TutorialLastDoneAt = TutorialUiState.real_time_s;
		OnTutorialStep();
		UE_LOG(LogSAM3D, Log, TEXT("Tutorial: step %d done at t=%.0f s, now '%s'"), static_cast<int32>(Was) + 1, Runner->Time(),
			Tutorial->Current() != nullptr ? *ToF(Tutorial->Current()->title) : TEXT("-"));
	}
	// A step that only waits (for the turbine, a warm-up, the target to come in) runs time faster, as the lesson says; the
	// learner's own choice of time (Ctrl+Z) wins, and time goes back to normal when there is something to do.
	const simcore::TutorialStatus St = Tutorial->Status(*Runner, TutorialUiState);
	const bool bWaiting = St.fast_forward &&
		(St.phase == simcore::TutorialStatus::Phase::Wait || St.phase == simcore::TutorialStatus::Phase::Watch);
	if (bWaiting && !bTutorialFastForward && GetTimeScale() <= 1.0f)
	{
		SetTimeScale(8.0f);
		bTutorialFastForward = true;
	}
	else if (!bWaiting && bTutorialFastForward)
	{
		if (GetTimeScale() == 8.0f)
		{
			SetTimeScale(1.0f);
		}
		bTutorialFastForward = false;
	}
}

bool USimWorldSubsystem::IsScenarioFinished() const
{
	return Runner && Runner->Finished();
}

FVector USimWorldSubsystem::GetOriginLongitudeLatitudeHeight() const
{
	const simcore::LocalFrame* Frame = ActiveFrame();
	if (Frame == nullptr)
	{
		return FVector::ZeroVector;
	}
	const simcore::GeoPoint& O = Frame->Origin();
	return FVector(O.LonDeg(), O.LatDeg(), O.alt_m);
}

FString USimWorldSubsystem::GetDebriefText() const
{
	return Runner ? ToF(Runner->Debrief()) : FString();
}

bool USimWorldSubsystem::GetSearchAntennaAzimuth(double& OutTrueAzimuthDeg) const
{
	simcore::EmSensorLink* Em = Runner != nullptr ? Runner->Em() : nullptr;
	if (Em == nullptr)
	{
		return false;
	}
	OutTrueAzimuthDeg = Em->SearchAntennaAzimuthDeg();
	return true;
}

FString USimWorldSubsystem::GetScenarioName() const
{
	return Runner ? ToF(Runner->Def().name) : FString();
}

bool USimWorldSubsystem::GetMissions(TArray<FSimMission>& OutMissions, FString& OutError) const
{
	OutMissions.Reset();
	simcore::MissionCatalog Catalog;
	std::string Error;
	if (!simcore::LoadMissionCatalog(ToStd(ResolveDataDirectory()), Catalog, &Error))
	{
		OutError = ToF(Error);
		return false;
	}
	for (const simcore::MissionGroup& G : Catalog.groups)
	{
		for (const simcore::MissionDef& M : G.missions)
		{
			FSimMission& Out = OutMissions.AddDefaulted_GetRef();
			Out.Id = ToF(M.id);
			Out.Title = ToF(M.title);
			Out.GroupId = ToF(G.id);
			Out.GroupLabel = ToF(G.label);
			Out.GroupNotes = ToF(G.notes);
			Out.Name = ToF(M.name);
			Out.Description = ToF(M.description);
			Out.bLink = M.link;
			Out.Level = ToF(M.level);
			Out.Tutorial = ToF(M.tutorial);
			Out.Start = ToF(M.start);
			Out.bTimeFixed = M.time_fixed;
			Out.StartHour = static_cast<float>(M.clock.start_local_h);
			for (const simcore::TimePreset P : M.time_options)
			{
				Out.TimeOptions.Add(ToF(simcore::TimePresetName(P)));
			}
			for (const std::string& Label : simcore::TimeChoiceLabels(M))
			{
				Out.TimeLabels.Add(ToF(Label));
			}
			for (const simcore::MissionVehicle& V : M.vehicles)
			{
				FSimMissionVehicle& OutV = Out.Vehicles.AddDefaulted_GetRef();
				OutV.Id = ToF(V.id);
				OutV.Label = ToF(V.label);
				OutV.SystemId = ToF(V.system_id);
				for (const simcore::MissionSeat& S : V.seats)
				{
					FSimMissionSeat& OutS = OutV.Seats.AddDefaulted_GetRef();
					OutS.Id = ToF(S.id);
					OutS.Label = ToF(S.label);
					OutS.bCommands = S.commands;
					OutS.Title = ToF(S.title);
					for (const std::string& Duty : S.duties)
					{
						OutS.Duties.Add(ToF(Duty));
					}
				}
			}
		}
	}
	OutError.Reset();
	return true;
}

FString USimWorldSubsystem::GetLaunchOption(const FString& Key) const
{
	const FString Match = Key + TEXT("=");
	if (const UWorld* World = GetWorld())
	{
		for (const FString& Op : World->URL.Op)
		{
			if (Op.StartsWith(Match, ESearchCase::IgnoreCase))
			{
				return Op.Mid(Match.Len());
			}
		}
	}
	FString Value;
	FParse::Value(FCommandLine::Get(), *Match, Value);
	return Value;
}

bool USimWorldSubsystem::HasUrlOption(const FString& Key) const
{
	if (const UWorld* World = GetWorld())
	{
		for (const FString& Op : World->URL.Op)
		{
			if (Op.Equals(Key, ESearchCase::IgnoreCase) || Op.StartsWith(Key + TEXT("="), ESearchCase::IgnoreCase))
			{
				return true;
			}
		}
	}
	return false;
}

void USimWorldSubsystem::BroadcastNewDebriefEntries()
{
	if (!Runner)
	{
		return;
	}
	const std::vector<simcore::DebriefEntry>& Entries = Runner->Log().Entries();
	for (; DebriefEntriesSent < Entries.size(); ++DebriefEntriesSent)
	{
		const simcore::DebriefEntry& E = Entries[DebriefEntriesSent];
		FSimDebriefEntry Out;
		Out.TimeSeconds = E.time_s;
		Out.Kind = ToF(simcore::ToString(E.kind));
		Out.Who = ToF(E.who);
		Out.What = ToF(E.what);
		Out.Detail = ToF(E.detail);
		UE_LOG(LogSAM3D, Log, TEXT("%8.1f s  %-16s %-10s %s  %s"), Out.TimeSeconds, *Out.Who, *Out.Kind, *Out.What, *Out.Detail);
		OnDebriefEntry.Broadcast(Out);
	}
}

void USimWorldSubsystem::SetUnitLocation(const FVector& UnrealLocation)
{
	if (Runner)
	{
		Runner->SetUnitPosition(ToEnu(UnrealLocation));
	}
}

FVector USimWorldSubsystem::GetUnitLocation() const
{
	return Runner ? ToUnreal(Runner->UnitPosition()) : FVector::ZeroVector;
}

void USimWorldSubsystem::SetUnitHeading(double HeadingDeg)
{
	if (Runner)
	{
		Runner->SetUnitHeading(HeadingDeg);
	}
}

double USimWorldSubsystem::YawToHeadingDeg(const FVector& Location, double YawDeg) const
{
	// The direction 100 m ahead, in ENU: its bearing is the heading.
	const FVector Ahead = Location + FRotator(0.0, YawDeg, 0.0).Vector() * 10000.0;
	const simcore::Vec3 A = ToEnu(Location);
	const simcore::Vec3 B = ToEnu(Ahead);
	return FMath::RadiansToDegrees(FMath::Atan2(B.x - A.x, B.y - A.y));
}

double USimWorldSubsystem::HeadingToYawDeg(const FVector& Location, double HeadingDeg) const
{
	const double H = FMath::DegreesToRadians(HeadingDeg);
	const simcore::Vec3 A = ToEnu(Location);
	const FVector From = ToUnreal(A);
	const FVector To = ToUnreal(A + simcore::Vec3{100.0 * FMath::Sin(H), 100.0 * FMath::Cos(H), 0.0});
	return (To - From).Rotation().Yaw;
}

double USimWorldSubsystem::GetUnitHeading() const
{
	return Runner ? Runner->Engagement().UnitHeadingDeg() : 0.0;
}

double USimWorldSubsystem::IndicatedToTrueAzimuth(double IndicatedDeg) const
{
	return Runner ? Runner->Engagement().IndicatedToTrueDeg(IndicatedDeg) : IndicatedDeg;
}

// ---------------------------------------------------------------------------------------------- console

int32 USimWorldSubsystem::GetControlPosition(const FString& ControlId) const
{
	return Runner ? Runner->Console().panel.Get(ToStd(ControlId)) : -1;
}

bool USimWorldSubsystem::SetControlPosition(const FString& ControlId, int32 Position)
{
	return Runner && Runner->Console().panel.Set(ToStd(ControlId), Position);
}

double USimWorldSubsystem::GetWheelValue(const FString& ControlId) const
{
	return Runner ? Runner->Console().panel.GetValue(ToStd(ControlId)) : 0.0;
}

FString USimWorldSubsystem::GetWheelDriven(const FString& ControlId) const
{
	return Runner ? ToF(Runner->WheelDriven(ToStd(ControlId))) : FString();
}

bool USimWorldSubsystem::SetWheelValue(const FString& ControlId, double Value)
{
	return Runner && Runner->Console().panel.SetValue(ToStd(ControlId), Value);
}

ESimSubsystemState USimWorldSubsystem::GetSubsystemState(const FString& SubsystemId) const
{
	return Runner ? ToUnrealState(Runner->Console().equipment.State(ToStd(SubsystemId))) : ESimSubsystemState::Off;
}

double USimWorldSubsystem::GetSubsystemProgress(const FString& SubsystemId) const
{
	return Runner ? Runner->Console().equipment.Progress(ToStd(SubsystemId)) : 0.0;
}

bool USimWorldSubsystem::GetSimInput(const FString& InputId) const
{
	return Runner && Runner->Console().equipment.GetInput(ToStd(InputId));
}

bool USimWorldSubsystem::SetSimInput(const FString& InputId, bool bValue)
{
	return Runner && Runner->Console().equipment.SetInput(ToStd(InputId), bValue);
}

bool USimWorldSubsystem::OrderCrew(const FString& CrewName, const FString& ProcedureId, bool bQueue)
{
	if (!Runner)
	{
		return false;
	}
	simcore::CrewMember* Crew = Runner->Crew(ToStd(CrewName));
	const simcore::Procedure* Proc = Runner->Console().FindProcedure(ToStd(ProcedureId));
	if (Crew == nullptr || Proc == nullptr)
	{
		UE_LOG(LogSAM3D, Warning, TEXT("OrderCrew: unknown crew '%s' or procedure '%s'"), *CrewName, *ProcedureId);
		return false;
	}
	// Through the runner, so the R-124 intercom decides whether the order arrives at once or is shouted.
	Runner->GiveOrder(*Crew, *Proc, bQueue);
	return true;
}

bool USimWorldSubsystem::GiveCrewOrder(const FString& OrderId)
{
	return Runner && Runner->GiveCrewOrder(ToStd(OrderId));
}

simcore::command::HeldMap USimWorldSubsystem::GetHeldMap(const FString& Station, FString& OutHolder) const
{
	OutHolder.Reset();
	if (!Runner)
	{
		return simcore::command::HeldMap();
	}
	std::string Holder = Session.IsValid() ? Session->PlayerPost() : std::string();
	if (Session.IsValid() && Session->Osa() != nullptr && Runner == Session->Osa())
	{
		Holder = Session->OsaCallsign() + ":commander";  // O3: the Osa's commander holds his own card
	}
	if (Holder.empty())
	{
		const simcore::Battery* B = Runner->GetBattery();
		if (Station == TEXT("battery_commander") && Runner->HasTask())
		{
			Holder = Runner->BatteryCommanderPost();
		}
		else if (B != nullptr && B->Own() != nullptr)
		{
			Holder = B->Own()->def.id + ":commander";
		}
	}
	OutHolder = ToF(Holder);
	return Session.IsValid() ? Session->HeldMapFor(Holder) : Runner->HeldMapOf(Holder);
}

void USimWorldSubsystem::GetSceneSubtitles(TArray<FString>& OutLines, FString& OutAway) const
{
	OutLines.Reset();
	OutAway.Reset();
	if (!Runner)
	{
		return;
	}
	// A line stays up this long after it is spoken (sam3d); the two newest.
	constexpr double SubtitleSeconds = 8.0;
	const double Now = Runner->Time();
	for (const simcore::campaign::SceneLine& L : Runner->SceneLines())
	{
		if (L.at_s <= Now + 1e-6 && Now - L.at_s < SubtitleSeconds)
		{
			OutLines.Add(ToF(L.speaker) + TEXT(": ") + ToF(L.text));
		}
	}
	while (OutLines.Num() > 2)
	{
		OutLines.RemoveAt(0);
	}
	if (Session.IsValid() && Runner == &Session->Runner() && CampaignSeat == ToF(Runner->Cmdr()) && !Runner->CommanderAway().empty())
	{
		OutAway = TEXT("You are ") + ToF(Runner->CommanderAway()) + TEXT(".");
	}
}

bool USimWorldSubsystem::CanDecideOnMap(const FString& Station) const
{
	return Runner && Runner->HasTask() && Runner->TaskReceivedS() >= 0.0 && Station == TEXT("battery_commander") && !IsMirrorOnly();
}

bool USimWorldSubsystem::GiveCombatOrderFromMap(const simcore::command::BatteryDecision& Decision, TArray<FString>& OutBreaches, FString& OutWhy)
{
	OutBreaches.Reset();
	OutWhy.Reset();
	if (!Runner || !Runner->HasTask())
	{
		OutWhy = TEXT("no task from the regiment");
		return false;
	}
	for (const simcore::command::DecisionBreach& B : Runner->SetBatteryDecision(Decision))
	{
		OutBreaches.Add(ToF(B.text));
	}
	if (!Runner->GiveCrewOrder("order_battery_combat_order"))
	{
		OutWhy = ToF(Runner->LastRefusal());
		return false;
	}
	return true;
}

bool USimWorldSubsystem::CanChooseSpotOnMap(const FString& Station) const
{
	return Runner && Station == TEXT("commander") && Runner->CanChooseSpot() && !IsMirrorOnly();
}

bool USimWorldSubsystem::ChooseSpotFromMap(const simcore::Vec3& At, FString& OutWhy)
{
	OutWhy.Reset();
	if (!Runner || !Runner->ChooseSpot(At))
	{
		OutWhy = Runner ? ToF(Runner->LastRefusal()) : FString(TEXT("no session"));
		return false;
	}
	return true;
}

bool USimWorldSubsystem::GetTaskPlace(const FString& Id, simcore::Vec3& Out) const
{
	return Runner && Runner->TaskPlace(ToStd(Id), Out);
}

FSimDrillAdvice USimWorldSubsystem::GetAssistance(const FString& Station) const
{
	FSimDrillAdvice Out;
	if (!Runner)
	{
		return Out;
	}
	const simcore::AssistView V = Runner->Assistance(ToStd(Station));
	Out.Station = Station;
	Out.Task = ToF(V.task);
	if (!V.show)
	{
		return Out;
	}
	Out.bValid = true;
	Out.Control = ToF(V.control);
	Out.Position = V.position;
	Out.Description = ToF(V.description);
	Out.DueInSeconds = V.due_in_s;
	Out.bDemonstrating = V.demonstrating;
	for (const std::string& W : V.why)
	{
		Out.Why.Add(ToF(W));
	}
	return Out;
}

bool USimWorldSubsystem::SetAssistLevel(const FString& Level)
{
	simcore::AssistLevel L = simcore::AssistLevel::Guided;
	if (!Runner || !simcore::ParseAssistLevel(ToStd(Level), L))
	{
		return false;
	}
	if (Link)  // both vehicles: the player may move to the other
	{
		SetRunnerHelper(Link->Osa(), L);
		SetRunnerHelper(Link->Post(), L);
	}
	else
	{
		SetRunnerHelper(*Runner, L);
	}
	return true;
}

void USimWorldSubsystem::SetRunnerHelper(simcore::ScenarioRunner& R, simcore::AssistLevel Level)
{
	R.SetAssistLevel(Level);
	R.SetHelper(Level == simcore::AssistLevel::Guided || Level == simcore::AssistLevel::Hint);
}

void USimWorldSubsystem::ApplyHelperLevel()
{
	const FString Wanted = HasUrlOption(TEXT("SimHelper")) ? GetLaunchOption(TEXT("SimHelper")) : GetHelperPreference();
	simcore::AssistLevel L = simcore::AssistLevel::Unassisted;
	if (!simcore::ParseAssistLevel(ToStd(Wanted), L) || L == simcore::AssistLevel::Exam)
	{
		L = simcore::AssistLevel::Unassisted;
	}
	auto Apply = [L](simcore::ScenarioRunner& R)
	{
		if (R.GetAssistLevel() != simcore::AssistLevel::Exam)  // an exam is unassisted, whatever the menu says
		{
			SetRunnerHelper(R, L);
		}
	};
	if (Link)
	{
		Apply(Link->Osa());
		Apply(Link->Post());
	}
	else if (Runner)
	{
		Apply(*Runner);
	}
	UE_LOG(LogSAM3D, Log, TEXT("Helper: %s"), *HelperLevelLabel(GetAssistLevel()));
}

namespace
{
	const TCHAR* const HelperSection = TEXT("SAM3D.Helper");
	const TCHAR* const FaultsSection = TEXT("SAM3D.Faults");
}

bool USimWorldSubsystem::GetFaultsPreference()
{
	bool bOn = true;
	if (GConfig != nullptr)
	{
		GConfig->GetBool(FaultsSection, TEXT("On"), bOn, GGameUserSettingsIni);
	}
	return bOn;
}

void USimWorldSubsystem::SetFaultsPreference(bool bOn)
{
	if (GConfig == nullptr)
	{
		return;
	}
	GConfig->SetBool(FaultsSection, TEXT("On"), bOn, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void USimWorldSubsystem::ApplyFaultsPreference()
{
	const bool bOn = HasUrlOption(TEXT("SimFaults")) ? GetLaunchOption(TEXT("SimFaults")) != TEXT("0") : GetFaultsPreference();
	// Off turns the dice off; on leaves the scenario's own choice (a lesson keeps them off).
	auto Apply = [bOn](simcore::ScenarioRunner& R)
	{
		if (!bOn)
		{
			R.SetRandomFaults(false);
		}
	};
	if (Link)
	{
		Apply(Link->Osa());
		Apply(Link->Post());
	}
	else if (Runner)
	{
		Apply(*Runner);
	}
	UE_LOG(LogSAM3D, Log, TEXT("Faults: %s"), Runner != nullptr && Runner->RandomFaults() ? TEXT("they come by themselves") : TEXT("only the scenario's"));
}

FString USimWorldSubsystem::GetHelperPreference()
{
	FString Level;
	if (GConfig == nullptr || !GConfig->GetString(HelperSection, TEXT("Level"), Level, GGameUserSettingsIni))
	{
		return TEXT("unassisted");
	}
	simcore::AssistLevel L;
	return simcore::ParseAssistLevel(ToStd(Level), L) && L != simcore::AssistLevel::Exam ? Level : FString(TEXT("unassisted"));
}

void USimWorldSubsystem::SetHelperPreference(const FString& Level)
{
	simcore::AssistLevel L;
	if (GConfig == nullptr || !simcore::ParseAssistLevel(ToStd(Level), L) || L == simcore::AssistLevel::Exam)
	{
		return;
	}
	GConfig->SetString(HelperSection, TEXT("Level"), *Level, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

FString USimWorldSubsystem::NextHelperLevel(const FString& Level)
{
	if (Level == TEXT("unassisted"))
	{
		return TEXT("hint");
	}
	if (Level == TEXT("hint"))
	{
		return TEXT("guided");
	}
	return TEXT("unassisted");
}

FString USimWorldSubsystem::HelperLevelLabel(const FString& Level)
{
	if (Level == TEXT("guided"))
	{
		return TEXT("On (the next move shown at once)");
	}
	if (Level == TEXT("hint"))
	{
		return TEXT("Hints (shown when you hesitate)");
	}
	if (Level == TEXT("demonstrate"))
	{
		return TEXT("Watch the crewman");
	}
	if (Level == TEXT("exam"))
	{
		return TEXT("Off (an exam)");
	}
	return TEXT("Off");
}

FString USimWorldSubsystem::HelperLevelShort(const FString& Level)
{
	return Level == TEXT("guided") ? FString(TEXT("On")) : Level == TEXT("hint") ? FString(TEXT("Hints")) : Level == TEXT("demonstrate") ? FString(TEXT("Watch")) : FString(TEXT("Off"));
}

FSimSeatHelp USimWorldSubsystem::GetHelp(const FString& Station) const
{
	FSimSeatHelp Out;
	if (!Runner)
	{
		return Out;
	}
	const simcore::SeatHelp H = simcore::HelpFor(*Runner, ToStd(Station), &HelpMemoState);
	Out.Level = ToF(simcore::ToString(H.level));
	Out.bShown = H.shown;
	Out.bHesitating = H.hesitating;
	for (const simcore::HelpStep& S : H.steps)
	{
		FSimHelpStep& O = Out.Steps.AddDefaulted_GetRef();
		O.Kind = ToF(simcore::ToString(S.kind));
		O.Source = ToF(S.source);
		O.Rule = ToF(S.rule);
		O.Text = ToF(S.text);
		O.Control = ToF(S.control);
		O.ControlLabel = ToF(S.control_label);
		O.Position = S.position;
		O.PositionLabel = ToF(S.position_label);
		O.Target = S.target;
		O.Value = S.value;
		O.bOnMark = S.on_mark;
		O.Callout = ToF(S.callout);
		O.WordsRu = ToF(S.words_ru);
		O.WordsEn = ToF(S.words_en);
		O.Number = S.number;
		O.Callsign = ToF(S.callsign);
		O.WaitingFor = ToF(S.waiting_for);
		O.Blocked = ToF(S.blocked);
		O.DueInSeconds = S.due_in_s;
	}
	return Out;
}

bool USimWorldSubsystem::DoHelpMove(const FString& Station, FString& OutWhy)
{
	if (!Runner || IsMirrorOnly())
	{
		OutWhy = TEXT("no scenario");
		return false;
	}
	// The first move it can make, as the helper's follower in the tests does (simcore/helper.hpp, HelpFollower): one it
	// cannot do from here (a job outside: the aiming circle out ahead) is passed over for the next, and named. Before, N
	// tried only the first, said "That is done outside" every time, and «К маршу!» below it was never given (the owner's
	// campaign, 4 Dec 2026).
	FString Refused;
	for (const simcore::HelpStep& S : simcore::HelpMoves(*Runner, ToStd(Station)))
	{
		if (S.kind == simcore::HelpStep::Kind::Wait || S.kind == simcore::HelpStep::Kind::Halt || !S.blocked.empty())
		{
			continue;  // a wait has nothing to do; the halt is the driver's brake (his keys)
		}
		std::string Why;
		if (simcore::HelpDo(*Runner, S, &Why))
		{
			OutWhy = Refused.IsEmpty() ? ToF(S.text) : ToF(S.text) + TEXT("   (passed over: ") + Refused + TEXT(")");
			BroadcastNewDebriefEntries();
			return true;
		}
		if (Refused.IsEmpty())
		{
			Refused = ToF(S.text + ": " + Why);
		}
	}
	OutWhy = Refused.IsEmpty() ? FString(TEXT("nothing to do now")) : Refused;
	BroadcastNewDebriefEntries();
	return false;
}

FString USimWorldSubsystem::GetAssistLevel() const
{
	return Runner ? ToF(simcore::ToString(Runner->GetAssistLevel())) : FString();
}

FSimMoveVerdict USimWorldSubsystem::GetLastMoveVerdict(const FString& Station) const
{
	FSimMoveVerdict Out;
	const simcore::MoveVerdict* V = Runner ? Runner->LastVerdict(ToStd(Station)) : nullptr;
	if (V == nullptr)
	{
		return Out;
	}
	Out.bValid = true;
	Out.TimeSeconds = V->time_s;
	Out.Control = ToF(V->control);
	Out.Position = V->position;
	Out.bBest = V->best;
	Out.BestControl = ToF(V->best_control);
	Out.BestDescription = ToF(V->best_description);
	Out.CostSeconds = V->cost_s;
	return Out;
}

bool USimWorldSubsystem::TryCrewOrder(const FString& OrderId, FString& OutReason)
{
	if (!Runner)
	{
		OutReason = TEXT("no scenario");
		return false;
	}
	simcore::ScenarioRunner::OrderCheck Why;
	const bool bOk = Runner->TryCrewOrder(ToStd(OrderId), &Why);
	OutReason = bOk ? FString() : FString::Printf(TEXT("%s / %s"), *ToF(Why.reason_ru), *ToF(Why.reason_en));
	return bOk;
}

TArray<FSimInstructorTrack> USimWorldSubsystem::GetInstructorPicture() const
{
	TArray<FSimInstructorTrack> Out;
	if (!Runner)
	{
		return Out;
	}
	const simcore::Vec3 Unit = Runner->Def().unit_position;
	for (const simcore::ScenarioRunner::InstructorTrack& T : Runner->InstructorPicture())
	{
		FSimInstructorTrack F;
		F.Id = ToF(T.id);
		F.Name = ToF(T.name);
		const simcore::Vec3 Rel = T.position - Unit;
		F.RangeKm = FMath::Sqrt(Rel.x * Rel.x + Rel.y * Rel.y) / 1000.0;
		F.AzimuthDeg = FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(Rel.x, Rel.y)) + 360.0, 360.0);
		F.HeadingDeg = T.heading_deg;
		F.SpeedMps = T.speed_mps;
		F.AglM = T.agl_m;
		F.bHeld = T.held;
		F.bHasJammer = T.has_jammer;
		F.bJamming = T.jamming;
		Out.Add(F);
	}
	Out.Sort([](const FSimInstructorTrack& A, const FSimInstructorTrack& B) { return A.RangeKm < B.RangeKm; });
	return Out;
}

bool USimWorldSubsystem::Instruct(const FString& Target, const FString& Kind, double Value, FString& OutWhy)
{
	if (!CanInstruct())
	{
		OutWhy = TEXT("the instructor's seat works where the simulation runs");
		return false;
	}
	simcore::InstructorOrder Order;
	if (!simcore::InstructorKindFrom(ToStd(Kind), Order.kind))
	{
		OutWhy = FString::Printf(TEXT("unknown order '%s'"), *Kind);
		return false;
	}
	Order.target = ToStd(Target);
	Order.value = Value;
	std::string Why;
	const bool bOk = Runner->Instruct(Order, &Why);
	OutWhy = bOk ? FString() : ToF(Why);
	return bOk;
}

bool USimWorldSubsystem::InstructorEnterDrone(double BearingDeg, double RangeKm, double HeightM, FString& OutId, FString& OutWhy)
{
	if (!CanInstruct())
	{
		OutWhy = TEXT("the instructor's seat works where the simulation runs");
		return false;
	}
	// A fresh id: i1, i2, ...
	TSet<FString> Taken;
	for (const simcore::ScenarioTarget& T : Runner->Def().targets)
	{
		Taken.Add(ToF(T.id));
	}
	int32 N = 1;
	while (Taken.Contains(FString::Printf(TEXT("i%d"), N)))
	{
		++N;
	}
	OutId = FString::Printf(TEXT("i%d"), N);
	const double B = FMath::DegreesToRadians(BearingDeg);
	const simcore::Vec3 Unit = Runner->Def().unit_position;
	simcore::ScenarioTarget T;
	T.id = ToStd(OutId);
	T.name = "Instructor's drone (placeholder)";
	T.type = "Air+FixedWing+Drone";
	T.target_class = "drone";
	T.size_m = 4.0;
	T.speed_mps = 150.0;
	T.rcs_m2 = 1.0;
	// From RangeKm out on the bearing, straight past the vehicle 2 km to its side and on as far again.
	const simcore::Vec3 Out{FMath::Sin(B), FMath::Cos(B), 0.0};
	const simcore::Vec3 Side{Out.y, -Out.x, 0.0};
	T.start = Unit + Out * (RangeKm * 1000.0) + simcore::Vec3{0.0, 0.0, HeightM};
	T.waypoints = {Unit - Out * (RangeKm * 1000.0) + Side * 2000.0 + simcore::Vec3{0.0, 0.0, HeightM}};
	T.start = T.start + Side * 2000.0;
	std::string Why;
	const bool bOk = Runner->InstructorEnter(T, &Why);
	OutWhy = bOk ? FString() : ToF(Why);
	return bOk;
}

FSimDrillAdvice USimWorldSubsystem::GetDrillAdvice(const FString& Station, const FString& TaskId) const
{
	FSimDrillAdvice Out;
	if (!Runner || Runner->Drill() == nullptr || !Runner->Def().has_crew_data)
	{
		return Out;
	}
	const simcore::CrewTask* Task = Runner->Def().crew_data.FindTask(ToStd(TaskId));
	if (Task == nullptr)
	{
		return Out;
	}
	const simcore::DrillMaster& Drill = *Runner->Drill();
	const simcore::DrillAdvice A = Drill.NextFor(ToStd(Station), Drill.GoalFor(*Task), Runner->Console());
	Out.Station = Station;
	if (A.control.empty())
	{
		return Out;
	}
	Out.bValid = true;
	Out.Control = ToF(A.control);
	Out.Position = A.position;
	Out.Procedure = ToF(A.procedure);
	Out.Description = ToF(A.description);
	Out.DueInSeconds = A.due_in_s;
	for (const std::string& W : A.why)
	{
		Out.Why.Add(ToF(W));
	}
	return Out;
}

bool USimWorldSubsystem::IsCrewTaskDone(const FString& TaskId) const
{
	if (!Runner || !Runner->Def().has_crew_data)
	{
		return false;
	}
	const simcore::CrewTask* Task = Runner->Def().crew_data.FindTask(ToStd(TaskId));
	const simcore::ConsoleData& C = Runner->Console();
	return Task != nullptr && C.equipment.AllHold(Task->conditions, C.panel);
}

TArray<FSimCrewMenuEntry> USimWorldSubsystem::GetCrewMenu(const FString& Station) const
{
	TArray<FSimCrewMenuEntry> Out;
	if (!Runner || !Runner->Def().has_crew_data)
	{
		return Out;
	}
	const simcore::CrewData& Crew = Runner->Def().crew_data;
	const std::string Seat = ToStd(Station);
	const bool bCommander = Seat == Crew.commander;
	// The seat's lines (after the orders, what the commander says on the air himself: the read-back of a designation),
	// placed in the crew data's sectors (docs/crew/15_TALK.md section 5).
	std::vector<std::string> Unplaced;
	const std::vector<std::string> Lines = simcore::MenuLines(Crew, Seat, Runner->PlayerRadioReports(Seat));
	const std::vector<std::vector<std::string>> Placed = simcore::PlaceInMenu(Crew, Lines, &Unplaced);
	const auto Add = [&](const std::string& Id, int32 Sector)
	{
		const simcore::CalloutDef* C = Crew.FindCallout(Id);
		if (C == nullptr)
		{
			return;
		}
		const simcore::OrderDef* Order = nullptr;
		for (const simcore::OrderDef& O : Crew.orders)
		{
			if (bCommander && O.callout == Id)
			{
				Order = &O;
				break;
			}
		}
		FSimCrewMenuEntry E;
		E.Id = ToF(Id);
		E.Sector = Sector;
		if (Order != nullptr)
		{
			E.Ru = ToF(C->ru);
			E.En = ToF(C->en);
			E.bOrder = true;
			E.Doer = ToF(simcore::OrderDoer(Crew, *Order));
			const simcore::ScenarioRunner::OrderCheck Check = Runner->CheckOrder(Id);
			E.bAvailable = Check.can;
			E.Reason = Check.can ? FString() : FString::Printf(TEXT("%s / %s"), *ToF(Check.reason_ru), *ToF(Check.reason_en));
		}
		else
		{
			// The words as he would say them: the report he would read out, his seat's number; other blanks «…».
			const std::pair<std::string, std::string> Words = Runner->ReportWords(Seat, Id);
			E.Ru = ToF(Words.first);
			E.En = ToF(Words.second);
			const bool bToCrew = C->to.empty() || C->to == "any" || C->to == Seat;
			E.Doer = C->kind == simcore::CalloutKind::Radio ? FString(TEXT("battery")) : bToCrew ? FString(TEXT("crew")) : ToF(C->to);
		}
		Out.Add(E);
	};
	for (std::size_t K = 0; K < Placed.size(); ++K)
	{
		for (const std::string& Id : Placed[K])
		{
			Add(Id, static_cast<int32>(K));
		}
	}
	// A line the menu's data misses (a crew without a layout): after the sectors, eight to a sector "Other".
	for (std::size_t I = 0; I < Unplaced.size(); ++I)
	{
		Add(Unplaced[I], static_cast<int32>(Crew.menu.size() + I / simcore::kMenuSectorLines));
	}
	return Out;
}

TArray<FSimCrewMenuGroup> USimWorldSubsystem::GetCrewMenuSectors() const
{
	TArray<FSimCrewMenuGroup> Out;
	if (Runner && Runner->Def().has_crew_data)
	{
		for (const simcore::MenuSectorDef& S : Runner->Def().crew_data.menu)
		{
			Out.Add({ToF(S.id), ToF(S.ru), ToF(S.en)});
		}
	}
	return Out;
}

TArray<FSimCrewMenuGroup> USimWorldSubsystem::GetCrewMenuDoers() const
{
	TArray<FSimCrewMenuGroup> Out;
	if (!Runner || !Runner->Def().has_crew_data)
	{
		return Out;
	}
	Out.Add({TEXT("crew"), TEXT("Расчёт"), TEXT("The crew")});
	for (const simcore::CrewSeatDef& S : Runner->Def().crew_data.seats)
	{
		Out.Add({ToF(S.station), ToF(S.title_ru), ToF(S.title_en)});
	}
	Out.Add({TEXT("battery"), TEXT("Батарея"), TEXT("The battery")});
	return Out;
}

bool USimWorldSubsystem::PlayerReply(const FString& Station, const FString& Reply, FString& OutWhy)
{
	OutWhy.Reset();
	if (!Runner)
	{
		return false;
	}
	const bool bOk = Runner->PlayerReply(ToStd(Station), ToStd(Reply));
	if (!bOk)
	{
		OutWhy = Runner->LastRefusal().empty() ? FString(TEXT("not now")) : ToF(Runner->LastRefusal());
	}
	return bOk;
}

FString USimWorldSubsystem::GlossLine(const FString& Ru) const
{
	return CrewVoices.IsValid() ? ToF(simcore::GlossLine(ToStd(Ru), *CrewVoices)) : FString();
}

TArray<FSimHeardTarget> USimWorldSubsystem::GetSeatPicture(const FString& Station, double MaxAgeSeconds) const
{
	TArray<FSimHeardTarget> Out;
	const simcore::CrewPicture* Picture = Runner ? Runner->PictureOf(ToStd(Station)) : nullptr;
	if (Picture == nullptr)
	{
		return Out;
	}
	for (const simcore::KnownTarget& K : Picture->Recent(Runner->Time(), MaxAgeSeconds))
	{
		FSimHeardTarget H;
		H.Number = K.number;
		if (K.has_azimuth)
		{
			const double Deg = FMath::Fmod(FMath::Fmod(K.azimuth_deg, 360.0) + 360.0, 360.0);
			const int32 Mils = FMath::RoundToInt32(Deg / 360.0 * 6000.0) % 6000;
			H.Azimuth = FString::Printf(TEXT("%02d-%02d"), Mils / 100, Mils % 100);
			H.bTrueAzimuth = K.true_azimuth;
		}
		H.RangeKm = K.has_range ? K.range_m / 1000.0 : -1.0;
		H.HeightM = K.has_height ? K.height_m : -1.0;
		H.AgeSeconds = Runner->Time() - K.time_s;
		H.Source = ToF(K.source);
		H.bFriendly = K.friendly;
		H.bNoReply = K.interrogated && !K.friendly;
		Out.Add(H);
	}
	Out.Sort([](const FSimHeardTarget& A, const FSimHeardTarget& B) { return A.AgeSeconds < B.AgeSeconds; });
	return Out;
}

TArray<FSimPositionWorkState> USimWorldSubsystem::GetPositionWorks() const
{
	TArray<FSimPositionWorkState> Out;
	simcore::em::ViewExtras Scratch;
	const simcore::em::ViewExtras* X = GetViewExtras(Scratch);
	if (X == nullptr)
	{
		return Out;
	}
	for (const simcore::em::ViewWork& K : X->works)
	{
		FSimPositionWorkState W;
		W.Location = ToUnreal(K.ground);  // its ground point (roadmap R5)
		W.YawDeg = HeadingToYawDeg(W.Location, K.heading_deg);
		W.bEmplacement = K.emplacement;
		W.bNets = K.nets;
		Out.Add(W);
	}
	return Out;
}

bool USimWorldSubsystem::AssignBatteryTarget(const FString& Callsign, const FString& Target)
{
	return Runner && Runner->AssignBatteryTarget(ToStd(Callsign), ToStd(Target));
}

TArray<FSimBatteryShooter> USimWorldSubsystem::GetBatteryShooters() const
{
	TArray<FSimBatteryShooter> Out;
	const simcore::BatteryFire* Fire = Runner ? Runner->GetBatteryFire() : nullptr;
	if (Fire == nullptr)
	{
		return Out;
	}
	for (const simcore::BatteryFire::Shooter& S : Fire->Shooters())
	{
		FSimBatteryShooter O;
		O.Callsign = ToF(S.callsign);
		O.Missiles = S.missiles;
		O.Target = ToF(S.target);
		O.bDeployed = S.deployed;
		switch (S.phase)
		{
		case simcore::BatteryFire::Phase::Idle: O.Phase = TEXT("idle"); break;
		case simcore::BatteryFire::Phase::Acquiring: O.Phase = TEXT("acquiring"); break;
		case simcore::BatteryFire::Phase::Tracking: O.Phase = TEXT("tracking"); break;
		case simcore::BatteryFire::Phase::Preparing: O.Phase = TEXT("preparing"); break;
		case simcore::BatteryFire::Phase::InFlight: O.Phase = TEXT("missile in flight"); break;
		}
		Out.Add(O);
	}
	return Out;
}

bool USimWorldSubsystem::PlayerSay(const FString& Station, const FString& CalloutId)
{
	return Runner && Runner->PlayerSay(ToStd(Station), ToStd(CalloutId));
}

FString USimWorldSubsystem::GetCrewSeatHolder(const FString& Station) const
{
	return Runner ? ToF(Runner->SeatHolder(ToStd(Station))) : FString();
}

FString USimWorldSubsystem::GetTrackedTarget() const
{
	return (Runner && Runner->EngagementOn()) ? ToF(Runner->Engagement().TrackedTarget()) : FString();
}

// ---------------------------------------------------------------------------------------------- terrain

bool USimWorldSubsystem::RequestCesiumTerrain(ACesium3DTileset* Tileset, double HalfSizeMeters, double SpacingMeters)
{
	const simcore::LocalFrame* Frame = ActiveFrame();
	if (Tileset == nullptr || Frame == nullptr || !Runner || HalfSizeMeters <= 0.0 || SpacingMeters <= 0.0)
	{
		return false;
	}
	const int32 Count = FMath::FloorToInt32(2.0 * HalfSizeMeters / SpacingMeters) + 1;
	TArray<FVector> Positions;
	Positions.Reserve(Count * Count);
	for (int32 Row = 0; Row < Count; ++Row)  // row 0 = southmost, as simcore::GridTerrain expects
	{
		for (int32 Col = 0; Col < Count; ++Col)
		{
			const simcore::Vec3 Enu(-HalfSizeMeters + Col * SpacingMeters, -HalfSizeMeters + Row * SpacingMeters, 0.0);
			const simcore::GeoPoint G = Frame->EnuToGeodetic(Enu);
			Positions.Add(FVector(G.LonDeg(), G.LatDeg(), 0.0));
		}
	}
	const int32 Serial = ++TerrainRequestSerial;
	const double Fallback = Frame->Origin().alt_m;
	UE_LOG(LogSAM3D, Log, TEXT("Sampling Cesium terrain: %d x %d points, %.0f m spacing"), Count, Count, SpacingMeters);
	Tileset->SampleHeightMostDetailed(Positions, FCesiumSampleHeightMostDetailedCallback::CreateWeakLambda(this,
		[this, Serial, Count, HalfSizeMeters, SpacingMeters, Fallback](
			ACesium3DTileset*, const TArray<FCesiumSampleHeightResult>& Results, const TArray<FString>& Warnings)
		{
			if (Serial != TerrainRequestSerial || !Runner)
			{
				return;  // superseded, or the scenario ended
			}
			std::vector<double> Heights;
			Heights.reserve(Results.Num());
			int32 Failed = 0;
			for (const FCesiumSampleHeightResult& R : Results)
			{
				Heights.push_back(R.SampleSuccess ? R.LongitudeLatitudeHeight.Z : Fallback);
				Failed += R.SampleSuccess ? 0 : 1;
			}
			for (const FString& W : Warnings)
			{
				UE_LOG(LogSAM3D, Warning, TEXT("Cesium height sampling: %s"), *W);
			}
			const bool bOk = Results.Num() == Count * Count && Failed < Results.Num();
			if (bOk)
			{
				TUniquePtr<simcore::GridTerrain> Grid = MakeUnique<simcore::GridTerrain>(
					-HalfSizeMeters, -HalfSizeMeters, SpacingMeters, Count, Count, std::move(Heights));
				Runner->SetTerrain(Grid.Get());  // point the sim at the new grid before the old one goes away
				if (EmLayer && EmLayer->IsRunning())
				{
					UE_LOG(LogSAM3D, Log, TEXT("Terrain replaced: EM layer stopped (sam3d.em.Start to restart on it)"));
					EmLayer->Stop();
				}
				SampledTerrain = MoveTemp(Grid);
			}
			UE_LOG(LogSAM3D, Log, TEXT("Cesium terrain %s: %d samples, %d failed"), bOk ? TEXT("ready") : TEXT("failed"),
				Results.Num(), Failed);
			OnTerrainReady.Broadcast(bOk);
		}));
	return true;
}

// ---------------------------------------------------------------------------------------------- electromagnetic layer

bool USimWorldSubsystem::StartEmDemo(FString& OutError)
{
	const simcore::World* W = ActiveWorld();
	if (W == nullptr)
	{
		OutError = TEXT("no sim world: load a scenario or reset the simulation first");
		return false;
	}
	if (!EmLayer)
	{
		EmLayer = MakeUnique<FSimEmLayer>();
	}
	return EmLayer->StartDemo(ResolveDataDirectory(), W->Frame().Origin(), &W->GetTerrain(), OutError);
}

void USimWorldSubsystem::StopEmDemo()
{
	if (EmLayer)
	{
		EmLayer->Stop();
	}
}

bool USimWorldSubsystem::IsEmDemoRunning() const
{
	return EmLayer && EmLayer->IsRunning();
}

double USimWorldSubsystem::GetEmTimeSeconds() const
{
	return EmLayer ? EmLayer->GetTimeSeconds() : 0.0;
}

FString USimWorldSubsystem::GetEmStatusText() const
{
	return EmLayer ? EmLayer->GetStatusText() : FString(TEXT("EM layer not running"));
}

// ---------------------------------------------------------------------------------------------- entities

FSimEntityState USimWorldSubsystem::MakeState(int32 Id, const FString& Name, bool bMissile, bool bAlive,
	const simcore::Vec3& Pos, const simcore::Vec3& Vel) const
{
	FSimEntityState S;
	S.Id = Id;
	S.Name = Name;
	S.bIsMissile = bMissile;
	S.bAlive = bAlive;
	S.Location = ToUnreal(Pos);
	S.Velocity = ToUnreal(Pos + Vel) - S.Location;  // per second, in the display frame
	S.Rotation = S.Velocity.IsNearlyZero() ? FRotator::ZeroRotator : S.Velocity.Rotation();
	return S;
}

simcore::ScenarioRunner* USimWorldSubsystem::GetFxRunner() const
{
	// In a battery link the Osa fires, whichever vehicle the player is in (both share an origin: battery_link.hpp).
	return Link ? &Link->Osa() : Runner;
}

double USimWorldSubsystem::GetRenderTimeSeconds() const
{
	const double Now = GetSimTimeSeconds();
	if (bPaused || IsMirrorOnly())
	{
		return Now;
	}
	if (Runner)
	{
		// The leftover is under a step while the sim keeps up; a finished scenario no longer steps (its accumulator grows).
		return (Link ? Link->Finished() : Runner->Finished()) ? Now : Now + FMath::Clamp(Accumulator, 0.0, ScenarioStepSeconds);
	}
	return SimWorld ? Now + FMath::Clamp(Accumulator, 0.0, FixedStepSeconds) : Now;
}

FVector USimWorldSubsystem::GetRenderLocation(const FSimEntityState& State) const
{
	if (!State.bAlive)
	{
		return State.Location;
	}
	// At most 0.15 s ahead: three scenario steps, so a hitch or a clock jump can't throw it far off its path; and never
	// into the ground (roadmap R5): a diving aircraft or a weapon stops at it until the next step.
	double Ahead = FMath::Clamp(GetRenderTimeSeconds() - State.SimTimeSeconds, 0.0, 0.15);
	if (State.GroundClearSeconds >= 0.0)
	{
		Ahead = FMath::Min(Ahead, State.GroundClearSeconds);
	}
	return State.Location + State.Velocity * Ahead;
}

// ---------------------------------------------------------------------------------------------- the ground (roadmap R5)

const FName USimWorldSubsystem::GroundTag(TEXT("SimNotGround"));

void USimWorldSubsystem::SetGroundMap(ASimMapActor* Map)
{
	GroundMap = Map;
}

ASimMapActor* USimWorldSubsystem::GetGroundMap() const
{
	return GroundMap.Get();
}

bool USimWorldSubsystem::GroundAt(const FVector& Where, FVector& OutGround, FVector* OutNormal, const AActor* Ignore) const
{
	// One ground: on a map's level the drawn triangles themselves, as the sim samples them, with no trace.
	if (const ASimMapActor* Map = GroundMap.Get())
	{
		if (Map->GroundAt(Where, OutGround, OutNormal))
		{
			return true;
		}
	}
	return TraceGroundAt(Where, OutGround, OutNormal, Ignore);
}

bool USimWorldSubsystem::TraceGroundAt(const FVector& Where, FVector& OutGround, FVector* OutNormal, const AActor* Ignore) const
{
	// A level without a map actor (Cesium's tiles, docs/ARCHITECTURE.md "Known limitations"): the first static surface
	// from 3 km over to 3 km under, only the ground's kind (WorldStatic), never a vehicle, a pawn or a site set on it.
	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return false;
	}
	const FVector Reach(0.0, 0.0, 300000.0);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SimGround), false, Ignore);
	TArray<FHitResult> Hits;
	World->LineTraceMultiByObjectType(Hits, Where + Reach, Where - Reach, FCollisionObjectQueryParams(ECC_WorldStatic), Params);
	for (const FHitResult& Hit : Hits)
	{
		const AActor* Actor = Hit.GetActor();
		if (Actor != nullptr && (Actor->IsA<ASimEntityActor>() || Actor->IsA<APawn>() || Actor->ActorHasTag(GroundTag)))
		{
			continue;
		}
		OutGround = Hit.ImpactPoint;
		if (OutNormal != nullptr)
		{
			*OutNormal = Hit.ImpactNormal;
		}
		return true;
	}
	return false;
}

void USimWorldSubsystem::StartGroundCheck(double Seconds, bool bExitAfter)
{
	GroundCheckUntil = GetSimTimeSeconds() + FMath::Max(1.0, Seconds);
	GroundCheckNext = 0.0;
	GroundChecks = 0;
	GroundListings = 0;
	GroundListed.Reset();
	bGroundCheckExit = bExitAfter;
	UE_LOG(LogSAM3D, Log, TEXT("Ground check: started for %.0f s of sim time"), Seconds);
}

void USimWorldSubsystem::TickGroundCheck()
{
	if (!bGroundCheckArgRead)
	{
		bGroundCheckArgRead = true;
		float Seconds = 0.0f;
		if (FParse::Value(FCommandLine::Get(), TEXT("SimGroundCheck="), Seconds) && Seconds > 0.0f)
		{
			StartGroundCheck(Seconds, true);
		}
	}
	if (GroundCheckUntil < 0.0)
	{
		return;
	}
	UWorld* World = GetWorld();
	const double Now = GetSimTimeSeconds();
	const bool bOver = Now >= GroundCheckUntil || (Runner != nullptr && (Link ? Link->Finished() : Runner->Finished()));
	if (World != nullptr && Now >= GroundCheckNext && Runner != nullptr)
	{
		GroundCheckNext = Now + 1.0;
		++GroundChecks;
		for (TActorIterator<ASimEntityActor> It(World); It; ++It)
		{
			const ASimEntityActor* Actor = *It;
			const FSimEntityState* State = Actor->IsHidden() ? nullptr : FindEntityStateCached(Actor->EntityId);
			if (State == nullptr || !State->bAlive)
			{
				continue;
			}
			const FVector At = Actor->GetActorLocation();
			FVector Ground;
			// On a map's level judged against the ground tiles' meshes as built (DrawnGroundAt), not GroundAt, which
			// placed the ground items: a placement and a drawing that disagree show (roadmap R5's review).
			const ASimMapActor* Map = GroundMap.Get();
			const bool bHasGround = Map != nullptr ? Map->DrawnGroundAt(At, Ground) : GroundAt(At, Ground, nullptr, Actor);
			if (!bHasGround)
			{
				continue;
			}
			double Bottom = At.Z;
			if (!State->bIsGround && !State->bIsMissile && !State->bIsWeapon)
			{
				FVector Origin, Extent;
				Actor->GetActorBounds(false, Origin, Extent);
				Bottom = Origin.Z - Extent.Z;  // an aircraft by its model's lowest point
			}
			const double BelowM = (Ground.Z - Bottom) / 100.0;
			const bool bBelow = BelowM > 0.25;
			const bool bFloats = State->bIsGround && -BelowM > 1.0;
			if (!bBelow && !bFloats)
			{
				continue;
			}
			++GroundListings;
			const FString Name = State->Name.IsEmpty() ? Actor->GetName() : State->Name;
			bool bSeen = false;
			GroundListed.Add(Name, &bSeen);
			if (!bSeen)
			{
				const simcore::Vec3 Enu = ToEnu(At);
				UE_LOG(LogSAM3D, Warning, TEXT("%s: %s by %.2f m at %.0f, %.0f (t %.1f s)"), bBelow ? TEXT("Below ground") : TEXT("Floats"),
					*Name, FMath::Abs(BelowM), Enu.x, Enu.y, Now);
			}
		}
	}
	if (bOver)
	{
		UE_LOG(LogSAM3D, Log, TEXT("Ground check: %s, %d checks over %.0f s, %d listings of %d things"),
			GroundListings == 0 ? TEXT("PASS") : TEXT("FAIL"), GroundChecks, Now, GroundListings, GroundListed.Num());
		GroundCheckUntil = -1.0;
		if (bGroundCheckExit)
		{
			FPlatformMisc::RequestExit(false);
		}
	}
}

namespace
{
FAutoConsoleCommandWithWorldAndArgs GSimGroundCheckCommand(TEXT("sam3d.ground.check"),
	TEXT("sam3d.ground.check [seconds=60]: every shown entity against the drawn ground once a second, logging what is under it (roadmap R5)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		USimWorldSubsystem* Sim = World != nullptr ? World->GetSubsystem<USimWorldSubsystem>() : nullptr;
		if (Sim != nullptr)
		{
			Sim->StartGroundCheck(Args.Num() > 0 ? FCString::Atod(*Args[0]) : 60.0, false);
		}
	}));
}

void USimWorldSubsystem::ResetEntityCache()
{
	EntityCache.Reset();
	EntityCachePrev.Reset();
	EntityIndex.Reset();
	GoneEntities.Reset();
	GroundIdentities.Reset();
	EntityCacheFrame = MAX_uint64;
	bEntityCacheDirty = true;
	AircraftLooks.Reset();
	AircraftLookTargets = 0;
	ArmModels.Reset();
	OurMissileModelId.Reset();
	MissileLaunches.Reset();
	FxFeedCursor = 0;
	FxFeedRunner = nullptr;
}

const FSimAircraftLook& USimWorldSubsystem::AircraftLookOf(const simcore::Aircraft& A) const
{
	const size_t TargetCount = Runner ? Runner->Def().targets.size() : 0;
	if (TargetCount < AircraftLookTargets)
	{
		AircraftLooks.Reset();  // another scenario: look them up again (targets joining one only add to it; ids are new)
	}
	AircraftLookTargets = TargetCount;
	if (const FSimAircraftLook* Found = AircraftLooks.Find(A.id))
	{
		return *Found;
	}
	// Its basic model: its scenario target's own, else its class's (docs/scenery/).
	FSimAircraftLook Look;
	Look.Name = ToF(A.name);
	const simcore::scenery::ModelLibrary* Models = FSimBasicModels::Library();
	if (Runner)
	{
		// The newest first: a package's or a wave's aircraft joined at the end (thousands over a testbed's hours).
		const std::vector<simcore::ScenarioTarget>& Targets = Runner->Def().targets;
		for (auto It = Targets.rbegin(); It != Targets.rend(); ++It)
		{
			const simcore::ScenarioTarget& T = *It;
			if (T.name == A.name || T.id == A.name)
			{
				if (Models != nullptr)
				{
					std::string Model = T.model;
					if (Model.empty() && Runner->Def().air_fight.present)
					{
						// A fighter of the scenario's air battle with no model of its own (roadmap B13): its type's, when the
						// library draws it. Never for ours: an enemy's type id would draw one of ours as the enemy (our
						// regiments' pairs carry their own model, B10).
						for (const simcore::airwar::AirFightFighterDef& F : Runner->Def().air_fight.fighters)
						{
							if (F.target == T.id && F.faction != "ours" && Models->Find(F.type) != nullptr)
							{
								Model = F.type;
								break;
							}
						}
					}
					Look.Model = ToF(Models->ForTarget(Model, T.target_class, T.type));
				}
				Look.bFriendly = T.friendly;
				Look.bIsWeapon = T.weapon;
				break;
			}
		}
	}
	return AircraftLooks.Add(A.id, MoveTemp(Look));
}

const FString& USimWorldSubsystem::ArmModelOf(const std::string& LibraryName) const
{
	const FString Name = ToF(LibraryName);
	if (const FString* Found = ArmModels.Find(Name))
	{
		return *Found;
	}
	const simcore::scenery::MunitionSpec* Spec = FSimMunitionModels::Resolve(Name);
	if (Spec == nullptr && Runner != nullptr && Runner->Em() != nullptr)
	{
		// The EM layer lists an ARM by its library name ("AGM-45 Shrike class ..."); the munitions library knows it by its
		// library id (agm45_class_shrike, an alias).
		for (const simcore::em::ArmDef& Def : Runner->Em()->World().Scene().lib.arms)
		{
			if (Def.name == LibraryName)
			{
				Spec = FSimMunitionModels::Resolve(ToF(Def.id));
				break;
			}
		}
	}
	return ArmModels.Add(Name, Spec != nullptr && Spec->HasMesh() ? ToF(Spec->id) : FString(TEXT("missile_arm")));
}

const FString& USimWorldSubsystem::OurMissileModel() const
{
	if (OurMissileModelId.IsEmpty())
	{
		// Our system's missile (the Osa-AK's 9M33M2, an Osa-AKM's 9M33M3) when the munitions library knows it; else the
		// 9M33's basic model id, which the library also maps.
		OurMissileModelId = TEXT("missile_9m33");
		const simcore::ScenarioRunner* Fx = GetFxRunner();
		const simcore::scenery::MunitionSpec* Spec = Fx != nullptr ? FSimMunitionModels::Resolve(ToF(Fx->Console().system_id)) : nullptr;
		if (Spec != nullptr && Spec->kind == "sam" && Spec->HasMesh())
		{
			OurMissileModelId = ToF(Spec->id);
		}
	}
	return OurMissileModelId;
}

void USimWorldSubsystem::ReadFxLaunches(const simcore::ScenarioRunner& FxRunner) const
{
	if (FxFeedRunner != &FxRunner)
	{
		FxFeedRunner = &FxRunner;  // another runner's feed: its own numbers
		FxFeedCursor = 0;
		MissileLaunches.Reset();
	}
	const simcore::fx::Feed& Feed = FxRunner.Fx();
	if (Feed.Last() <= FxFeedCursor)
	{
		return;
	}
	for (const simcore::fx::Event& E : Feed.Since(FxFeedCursor))
	{
		if (E.kind == simcore::fx::EventKind::MissileLaunch)
		{
			FSimFxMissileLaunch& L = MissileLaunches.FindOrAdd(E.number);
			L.Position = E.position;
			L.Velocity = E.velocity;
			L.TimeSeconds = E.t_s;
			L.EndTimeSeconds = E.end_t_s;
			const simcore::scenery::MunitionSpec* Spec = E.weapon.empty() ? nullptr : FSimMunitionModels::Resolve(ToF(E.weapon));
			L.Model = Spec != nullptr && Spec->HasMesh() ? ToF(Spec->id) : FString();
		}
	}
	FxFeedCursor = Feed.Last();
}

bool USimWorldSubsystem::MissileDisplayState(const simcore::ScenarioRunner& FxRunner, int32 Number, const simcore::Vec3& SimPos,
	const simcore::Vec3& SimVel, simcore::Vec3& OutPos, simcore::Vec3& OutVel) const
{
	const FSimFxMissileLaunch* L = MissileLaunches.Find(Number);
	if (L == nullptr || L->Velocity.Length() < 1e-6)
	{
		return false;  // no launch heard: the simulation's line
	}
	const double Since = FxRunner.Time() - L->TimeSeconds;
	OutPos = simcore::fx::MissileDisplayPosition(L->Position, L->Velocity, Since, SimPos);
	OutVel = simcore::fx::MissileDisplayVelocity(L->Position, L->Velocity, Since, SimPos, SimVel);
	return true;
}

const TArray<FSimEntityState>& USimWorldSubsystem::GetEntityStatesCached() const
{
	// Tick builds it once a frame after the steps, so last frame's is this frame's until this frame's tick; older than that
	// (no tick: a world not ticking) it is built here.
	if (bEntityCacheDirty || EntityCacheFrame == MAX_uint64 || GFrameCounter > EntityCacheFrame + 1)
	{
		RebuildEntityCache();
	}
	return EntityCache;
}

const FSimEntityState* USimWorldSubsystem::FindEntityStateCached(int32 Id) const
{
	const TArray<FSimEntityState>& States = GetEntityStatesCached();
	if (const int32* At = EntityIndex.Find(Id))
	{
		return &States[*At];
	}
	return GoneEntities.Find(Id);
}

TArray<FSimEntityState> USimWorldSubsystem::GetEntityStates() const
{
	return GetEntityStatesCached();
}

void USimWorldSubsystem::RebuildEntityCache() const
{
	SCOPE_CYCLE_COUNTER(STAT_SimFxEntitySnapshot);
	EntityCacheFrame = GFrameCounter;
	bEntityCacheDirty = false;
	// The last snapshot is kept a moment: whoever has left the list since is remembered where it was.
	Swap(EntityCache, EntityCachePrev);
	EntityCache.Reset();
	EntityIndex.Reset();
	TArray<FSimEntityState>& Out = EntityCache;
	if (const simcore::World* W = ActiveWorld())
	{
		BuildEntityList(*W, Out);
	}
	const double Now = GetSimTimeSeconds();
	EntityIndex.Reserve(Out.Num());
	for (int32 I = 0; I < Out.Num(); ++I)
	{
		Out[I].SimTimeSeconds = Now;
		EntityIndex.Add(Out[I].Id, I);
	}
	// A missile that has finished, a mover gone out of sight: its last state, not alive (where it was, not the origin).
	for (FSimEntityState& Old : EntityCachePrev)
	{
		if (Old.Id >= MissileIdBase && Old.bAlive && !EntityIndex.Contains(Old.Id))
		{
			Old.bAlive = false;
			GoneEntities.Add(Old.Id, MoveTemp(Old));
		}
	}
	EntityCachePrev.Reset();
}

namespace
{
// How long something at P moving at V may be carried on before its lowest point (`BottomM` under P) meets the world's
// ground (roadmap R5): negative when it is not coming down.
double GroundClearOf(const simcore::World& W, const simcore::Vec3& P, const simcore::Vec3& V, double BottomM)
{
	if (V.z >= 0.0)
	{
		return -1.0;
	}
	const double Gap = W.Frame().AltitudeOf(P) - BottomM - W.GetTerrain().HeightAt(P.x, P.y);
	return FMath::Max(0.0, Gap) / -V.z;
}
}

void USimWorldSubsystem::BuildEntityList(const simcore::World& InWorld, TArray<FSimEntityState>& Out) const
{
	const simcore::World* W = &InWorld;
	const simcore::scenery::ModelLibrary* Models = FSimBasicModels::Library();
	for (const simcore::Aircraft& A : W->AircraftList())
	{
		if (A.line_driven) continue; // rendered once by the flight-line feed below
		const FSimAircraftLook& Look = AircraftLookOf(A);
		FSimEntityState& S = Out.Add_GetRef(MakeState(A.id, Look.Name, false, A.alive, A.position, A.velocity));
		S.Model = Look.Model;
		S.bFriendly = Look.bFriendly;
		S.bIsWeapon = Look.bIsWeapon;
		S.GroundClearSeconds = GroundClearOf(*W, A.position, A.velocity, Look.bIsWeapon ? 0.0 : A.bottom_m);
		if (A.attitude_set && !Look.bIsWeapon)
		{
			// The nose, not the track (roadmap R3): yaw and pitch from its heading and pitch, the roll its bank (right
			// wing down > 0, as Unreal's roll). Taken through the display frame like the velocity above.
			const double CosPitch = FMath::Cos(A.pitch_rad);
			const simcore::Vec3 Nose{FMath::Sin(A.heading_rad) * CosPitch, FMath::Cos(A.heading_rad) * CosPitch, FMath::Sin(A.pitch_rad)};
			const FVector NoseDir = ToUnreal(A.position + Nose * 100.0) - S.Location;
			if (!NoseDir.IsNearlyZero())
			{
				S.Rotation = NoseDir.Rotation();
				S.Rotation.Roll = FMath::RadiansToDegrees(A.bank_rad);
			}
		}
	}
	// The regular aircraft feed owns patrols. The same model stays on the
	// flight line during departure, recovery and servicing, including a queued spawn.
	if (Session && Runner && W == &Runner->GetWorld())
	{
		const auto& Line = Session->Sorties();
		for (std::size_t I = 0; I < Line.Planes().size(); ++I)
		{
			if (!Line.DrawPose(I, *Runner)) continue;
			const auto& Tail = Line.Planes()[I];
			FSimEntityState& S = Out.Add_GetRef(MakeState(99000 + static_cast<int32>(I), ToF(Tail.Tail()), false, true, Tail.position, Tail.velocity));
			S.Model = ToF(Line.Model(I));
			S.bFlightLine = true;
			const auto Stage = Tail.phase;
			using Link = simcore::campaign::LinkStage;
			S.bHose = Tail.kit && Tail.link==Link::Orbit && Tail.mate>=0;
			S.bProbe = !Tail.kit && (Tail.link==Link::Join || Tail.link==Link::Contact || Tail.link==Link::Breakaway);
			using SortieStage = simcore::campaign::SortiePhase;
			const bool bRotary = simcore::airwar::RunwayFor(Line.Model(I)) == simcore::airwar::RunwayClass::Rotary;
			if (!bRotary && (Stage <= SortieStage::Takeoff || (Stage >= SortieStage::Rollout && Stage <= SortieStage::Rearm))) S.GearExtension = 1.;
			else if (Stage == SortieStage::Climb) S.GearExtension = FMath::Clamp(1.-Tail.elapsed/6.,0.,1.);
			else if (Stage == SortieStage::Final || Stage == SortieStage::Emergency) S.GearExtension = FMath::Clamp(Tail.elapsed/6.,0.,1.);
			S.bFriendly = true;
			S.Rotation.Yaw = HeadingToYawDeg(S.Location, FMath::RadiansToDegrees(Tail.heading));
			if (Tail.phase == simcore::campaign::SortiePhase::Hold || Tail.phase == simcore::campaign::SortiePhase::Stack)
				S.Rotation.Roll = 35.;
			if (Tail.route.leg != simcore::campaign::RemoteLeg::None || Tail.order == simcore::campaign::AirOrder::Inspect)
				S.Rotation.Roll = FMath::RadiansToDegrees(Tail.bank_rad);
			using Phase = simcore::campaign::SortiePhase;
			if (Line.Managed(I) && (Tail.phase == Phase::Refuel || Tail.phase == Phase::Rearm || Tail.phase == Phase::Repair))
			{
				const bool bFuel = Tail.phase == Phase::Refuel;
				const bool bRepair = Tail.phase == Phase::Repair;
				const FString Name = ToF(Tail.Tail()) + (bFuel ? TEXT(" tanker") : bRepair ? TEXT(" workshop") : TEXT(" loader"));
				const int32 Id = GroundIdentities.FindOrAdd(Name, GroundIdBase + GroundIdentities.Num());
				FSimEntityState Truck = MakeState(Id, Name, false, true, Line.ServiceTruck(I,*Runner), {});
				Truck.Rotation = FRotator(0., S.Rotation.Yaw, 0.);
				Truck.SimTimeSeconds = GetSimTimeSeconds();
				Truck.bFlightLine = Truck.bIsGround = Truck.bFriendly = true;
				Truck.Kind = bFuel ? TEXT("fuel") : TEXT("maintenance");
				Truck.Model = bFuel ? TEXT("atz_38") : bRepair ? TEXT("air_workshop") : TEXT("air_flight_load");
				Out.Add(Truck);
			}
		}
		if (const auto* War = Session->Campaign())
		{
			const auto& Teams = War->Rebuilding().Teams();
			for (std::size_t I=0; I<Teams.size(); ++I)
			{
				simcore::Vec3 At;
				double Heading = 0.;
				if (!Session->EngineerTruck(I, At, Heading)) continue;
				const FString Name = FString::Printf(TEXT("Engineer transport %d"),static_cast<int32>(I+1));
				const int32 Id = GroundIdentities.FindOrAdd(Name,GroundIdBase+GroundIdentities.Num());
				auto Truck = MakeState(Id,Name,false,true,At,{});
				Truck.bIsGround = Truck.bFriendly = true;
				Truck.Kind = TEXT("engineers");
				Truck.Model = TEXT("air_paving");
				Truck.SimTimeSeconds = GetSimTimeSeconds();
				Truck.Rotation.Yaw = HeadingToYawDeg(Truck.Location,Heading);
				Out.Add(Truck);
			}
		}
	}
	for (const simcore::Missile& M : W->MissileList())
	{
		FSimEntityState S = MakeState(M.id, TEXT("Missile"), true, M.Active(), M.position, M.velocity);
		S.bFriendly = true;
		if (Models != nullptr)
		{
			S.Model = ToF(Models->ForTarget(std::string(), "missile", std::string()));
		}
		Out.Add(S);
	}
	// The battery's other vehicles and the dummy positions (roadmap 7.7).
	{
		simcore::em::ViewExtras Scratch;
		if (const simcore::em::ViewExtras* X = GetViewExtras(Scratch))
		{
			for (int32 I = 0; I < static_cast<int32>(X->battery.size()); ++I)
			{
				const simcore::em::ViewVehicle& V = X->battery[static_cast<size_t>(I)];
				// On its ground point (roadmap R5): the row's position is where its antennas are.
				// A vehicle can leave on a road job and later rejoin. Never lend its rig to the next row.
				const FString Name = ToF(V.id);
				const int32 Id = GroundIdentities.FindOrAdd(Name, GroundIdBase + GroundIdentities.Num());
				FSimEntityState S = MakeState(Id, Name, false, true, V.ground, simcore::Vec3{});
				S.Rotation = FRotator(0.0, HeadingToYawDeg(S.Location, V.heading_deg), 0.0);
				S.bIsGround = true;
				S.bFriendly = true;
				S.Kind = UTF8_TO_TCHAR(V.kind.c_str());
				S.bDeployed = V.deployed;
				if (Models != nullptr)
				{
					S.Model = ToF(Models->ForGround(V.kind));
				}
				Out.Add(S);
			}
		}
	}
	if (Runner && !IsMirrorOnly())
	{
		// Our missiles, from the runner that fires them (in a battery link the Osa's, whichever vehicle the player is in),
		// drawn on their display path: out of the launcher at its angle, gathering onto the simulation's line
		// (simcore/fx/trajectories.hpp; docs/fx/README.md 3.3).
		if (simcore::ScenarioRunner* Fx = GetFxRunner())
		{
			ReadFxLaunches(*Fx);
			const FString& MissileModel = OurMissileModel();
			for (const simcore::EngagementModel::MissileView& M : Fx->MissilesInFlight())
			{
				simcore::Vec3 Pos = M.position;
				simcore::Vec3 Vel = M.velocity;
				MissileDisplayState(*Fx, M.number, M.position, M.velocity, Pos, Vel);
				FSimEntityState& S = Out.Add_GetRef(MakeState(MissileIdBase + M.number, FString::Printf(TEXT("Missile %d"), M.number),
					true, true, Pos, Vel));
				const FSimFxMissileLaunch* Launch = MissileLaunches.Find(M.number);
				S.Model = Launch != nullptr && !Launch->Model.IsEmpty() ? Launch->Model : MissileModel;
				S.bFriendly = true;
			}
		}
		// The enemy's anti-radiation missiles in flight, drawn like missiles (one that has burst is no longer listed), each
		// with its munition's model.
		for (const simcore::EmSensorLink::ArmView& A : Runner->ArmsInFlight())
		{
			FSimEntityState& S = Out.Add_GetRef(MakeState(ArmIdBase + A.id, UTF8_TO_TCHAR(A.name.c_str()), true, true, A.position, A.velocity));
			S.Model = ArmModelOf(A.name);
			S.GroundClearSeconds = GroundClearOf(*W, A.position, A.velocity, 0.0);
		}
		// Someone coming over the ground with a message from the chain of command: a runner, a despatch rider, the
		// courier's car (roadmap P1). Listed while he is in the world; gone, his actor hides.
		for (const simcore::ScenarioRunner::VisitorState& V : Runner->Visitors())
		{
			FSimEntityState S = MakeState(VisitorIdBase + V.index, ToF(V.from.empty() ? V.id : V.from), false, true, V.position,
				simcore::Vec3{});
			S.Rotation = FRotator(0.0, HeadingToYawDeg(S.Location, V.heading_deg), 0.0);
			S.bIsGround = true;
			S.Kind = TEXT("visitor");
			S.bFriendly = true;
			S.Model = ToF(V.model);
			Out.Add(S);
		}
		// The world's movers inside the visual range (roadmap G11): another unit's column, a convoy, a carrier, each
		// vehicle where the simulation has it. Out of range they are not listed, and their actors hide. With the ground
		// war in the session (track F, F5.2) its battalions and companies near the battery are movers too: the enemy's
		// listed only while within sight, drawn by its own models (never ours) and not friendly.
		for (const simcore::ScenarioRunner::WorldMover& V : Runner->MoversInView())
		{
			FSimEntityState S = MakeState(MoverIdBase + V.id, ToF(V.mover), false, true, V.position, simcore::Vec3{});
			S.Rotation = FRotator(0.0, HeadingToYawDeg(S.Location, V.heading_deg), 0.0);
			S.bIsGround = true;
			S.Kind = ToF(V.kind);
			S.bFriendly = !V.enemy;
			S.Model = ToF(V.model);
			Out.Add(S);
		}
	}
}

void USimWorldSubsystem::SetViewPlaces(FName Owner, TArray<FSimViewPlace>&& Places)
{
	if (!ViewPlaceOwners.Contains(Owner))
	{
		ViewPlaceOwners.Add(Owner);
	}
	ViewPlaces.Add(Owner, MoveTemp(Places));
}

TArray<FSimViewPlace> USimWorldSubsystem::GetViewPlaces() const
{
	TArray<FSimViewPlace> Out;
	for (const FName& Owner : ViewPlaceOwners)
	{
		if (const TArray<FSimViewPlace>* Places = ViewPlaces.Find(Owner))
		{
			Out.Append(*Places);
		}
	}
	return Out;
}

bool USimWorldSubsystem::GetEntityState(int32 Id, FSimEntityState& OutState) const
{
	if (const FSimEntityState* S = FindEntityStateCached(Id))
	{
		OutState = *S;
		return true;
	}
	// A display id this snapshot never listed (a missile that finished before it was seen, a mover after the player
	// changed vehicle): no longer alive, so its actor hides where it is.
	if (Id >= MissileIdBase && Runner)
	{
		OutState = FSimEntityState();
		OutState.Id = Id;
		OutState.bIsMissile = Id < GroundIdBase;
		OutState.bIsGround = Id >= GroundIdBase;
		OutState.bAlive = false;
		OutState.SimTimeSeconds = GetSimTimeSeconds();
		return true;
	}
	return false;
}

bool USimWorldSubsystem::GetSunNow(double& ElevationDeg, double& AzimuthDeg, bool& bDaylight, float& NightShare) const
{
	if (!Runner)
	{
		return false;
	}
	// A network client never steps: its light is the server's sky at the server's time (roadmap S8).
	const simcore::SunLight Light =
		IsMirrorOnly() && bHasServerSky ? simcore::LightAt(ServerSky, ServerSkySeconds, Runner->Def().light_values) : Runner->LightNow();
	ElevationDeg = Light.sun_elevation_deg;
	AzimuthDeg = Light.sun_azimuth_deg;
	bDaylight = Light.daylight;
	NightShare = static_cast<float>(Light.night_share);
	return true;
}

bool USimWorldSubsystem::GetSkyClock(simcore::SkyClock& Out) const
{
	if (!Runner)
	{
		return false;
	}
	Out = IsMirrorOnly() && bHasServerSky ? ServerSky : Runner->Clock();
	return true;
}

int32 USimWorldSubsystem::GetScenarioYear() const
{
	return Runner ? Runner->Def().year : 1985;
}

double USimWorldSubsystem::GetSkyTimeSeconds() const
{
	return IsMirrorOnly() && bHasServerSky ? ServerSkySeconds : GetSimTimeSeconds();
}

void USimWorldSubsystem::ApplyServerSky(double StartLocalHours, int32 DayOfYear, int32 Year, double ServerSimSeconds)
{
	if (!Runner || !IsMirrorOnly())
	{
		return;  // no scenario yet, or this machine runs the simulation itself
	}
	simcore::SkyClock Sky = Runner->Clock();  // the place and the clock's offset are the scenario's, the same file
	const bool bFirst = !bHasServerSky;
	const bool bMoved = FMath::Abs(Sky.start_local_h - StartLocalHours) > 1e-6 || Sky.day_of_year != DayOfYear || Sky.year != Year;
	Sky.start_local_h = StartLocalHours;
	Sky.day_of_year = FMath::Clamp(DayOfYear, 1, 366);
	Sky.year = Year;
	ServerSky = Sky;
	ServerSkySeconds = FMath::Max(0.0, ServerSimSeconds);
	bHasServerSky = true;
	if (bFirst)
	{
		UE_LOG(LogSAM3D, Log, TEXT("Sky: the server's clock, %s on day %d of %d%s"), *ToF(simcore::FormatLocalHour(StartLocalHours)), Sky.day_of_year,
			Year, bMoved ? *FString::Printf(TEXT(" (this machine was launched at %s)"), *ToF(simcore::FormatLocalHour(Runner->Clock().start_local_h))) : TEXT(""));
	}
}

double USimWorldSubsystem::GetSimTimeSeconds() const
{
	if (Runner)
	{
		return Runner->Time();
	}
	return SimWorld ? SimWorld->Time() : 0.0;
}

// ------------------------------------------------------------------ multiplayer knowledge (roadmap E10)

void USimWorldSubsystem::RegisterKnowledgeClient(USimKnowledgeComponent* Client)
{
	if (Client == nullptr || KnowledgeClients.Contains(Client))
	{
		return;
	}
	if (!Replicator)
	{
		Replicator = MakeUnique<simcore::em::KnowledgeReplicator>();
	}
	const int32 Node = Client->NodeId != 0 ? Client->NodeId : GetDefaultKnowledgeNode();
	Client->SetReplicatorHandle(Replicator->AddClient(Node));
	Client->SendAccumulator() = 1e9;  // the first view goes out at once
	KnowledgeClients.Add(Client);
}

void USimWorldSubsystem::UnregisterKnowledgeClient(USimKnowledgeComponent* Client)
{
	KnowledgeClients.Remove(Client);
}

void USimWorldSubsystem::AckKnowledge(USimKnowledgeComponent* Client, uint32 Seq)
{
	if (Replicator && Client != nullptr && Client->GetReplicatorHandle() != INDEX_NONE)
	{
		Replicator->Ack(Client->GetReplicatorHandle(), Seq);
	}
}

const simcore::em::EmScene* USimWorldSubsystem::GetActiveEmScene() const
{
	if (Runner && Runner->Em() != nullptr)
	{
		return &Runner->Em()->World().Scene();
	}
	if (EmLayer && EmLayer->IsRunning())
	{
		return EmLayer->GetScene();
	}
	return nullptr;
}

int32 USimWorldSubsystem::GetDefaultKnowledgeNode() const
{
	return Runner && Runner->Em() != nullptr ? Runner->Em()->UnitNodeId() : 0;
}

void USimWorldSubsystem::SetLocalKnowledge(USimKnowledgeComponent* Knowledge)
{
	LocalKnowledge = Knowledge;
}

void USimWorldSubsystem::ClearLocalKnowledge(USimKnowledgeComponent* Knowledge)
{
	if (LocalKnowledge.Get() == Knowledge)
	{
		LocalKnowledge.Reset();
	}
}

const simcore::em::ViewScope* USimWorldSubsystem::GetMirroredScope() const
{
	const USimKnowledgeComponent* K = LocalKnowledge.Get();
	return K != nullptr && K->GetView().scope.valid ? &K->GetView().scope : nullptr;
}

void USimWorldSubsystem::PumpKnowledge()
{
	if (!Replicator || KnowledgeClients.Num() == 0 || GetWorld() == nullptr || GetWorld()->GetNetMode() == NM_Client)
	{
		return;
	}
	const simcore::em::EmScene* Scene = GetActiveEmScene();
	if (Scene == nullptr && !Runner)
	{
		return;
	}
	// Sim time, not frame time: a paused or time-compressed sim sends by its own clock.
	const double Now = Runner ? Runner->Time() : Scene->time_s;
	double Dt = LastKnowledgeSimTime >= 0.0 ? Now - LastKnowledgeSimTime : 0.0;
	if (Dt < 0.0)
	{
		Dt = 0.0;  // a new scene started
	}
	LastKnowledgeSimTime = Now;
	KnowledgeClients.RemoveAll([](const TWeakObjectPtr<USimKnowledgeComponent>& C) { return !C.IsValid(); });
	for (const TWeakObjectPtr<USimKnowledgeComponent>& Weak : KnowledgeClients)
	{
		USimKnowledgeComponent* Client = Weak.Get();
		double& Acc = Client->SendAccumulator();
		Acc += Dt;
		if (Acc < Client->SendPeriodSeconds)
		{
			continue;
		}
		Acc = 0.0;
		const int32 Handle = Client->GetReplicatorHandle();
		// In a battery link, the player's own vehicle (his seat says which): its sensors' scene, its unit, its extras.
		const USimCrewSeatComponent* Seat = Client->GetOwner() != nullptr ? Client->GetOwner()->FindComponentByClass<USimCrewSeatComponent>() : nullptr;
		simcore::ScenarioRunner* R = Seat != nullptr ? RunnerFor(Seat->SeatVehicle) : Runner;
		const simcore::em::EmScene* ClientScene = R != Runner ? (R->Em() != nullptr ? &R->Em()->World().Scene() : nullptr) : Scene;
		const int32 Node = Client->NodeId != 0 ? Client->NodeId
			: R != Runner ? (R->Em() != nullptr ? R->Em()->UnitNodeId() : 0) : GetDefaultKnowledgeNode();
		if (Replicator->Node(Handle) != Node)
		{
			Replicator->SetNode(Handle, Node);
		}
		// The scopes as the crew sees them ride along (echoes keyed opaquely per player).
		simcore::EchoKeys& Keys = EchoKeysByClient[Handle];
		const std::vector<std::uint8_t> Bytes = Replicator->Produce(Handle, ClientScene, [R, &Keys, Now](simcore::em::KnowledgeView& V) {
			V.time_s = Now;
			if (R != nullptr && R->EngagementOn())
			{
				V.scope = simcore::ToViewScope(simcore::ScopeFeedOf(R->Engagement(), R->GetLauncher(), R->Time(), R->Fuel(), R->OwnDash()), Keys);
			}
			if (R != nullptr)
			{
				V.extras = R->ViewExtrasNow(16);
			}
		});
		TArray<uint8> Packet;
		Packet.Append(Bytes.data(), static_cast<int32>(Bytes.size()));
		Client->SendKnowledge(Packet);
	}
}

// ------------------------------------------------------------------ multiplayer crew

bool USimWorldSubsystem::IsMirrorOnly() const
{
	return GetWorld() != nullptr && GetWorld()->GetNetMode() == NM_Client;
}

void USimWorldSubsystem::RegisterCrewSeat(USimCrewSeatComponent* Seat)
{
	if (Seat != nullptr && !CrewSeats.Contains(Seat))
	{
		Seat->SendAccumulator() = 1e9;  // the first snapshot goes out at once
		CrewSeats.Add(Seat);
	}
}

void USimWorldSubsystem::UnregisterCrewSeat(USimCrewSeatComponent* Seat)
{
	CrewSeats.Remove(Seat);
}

void USimWorldSubsystem::SetLocalCrewSeat(USimCrewSeatComponent* Seat)
{
	LocalCrewSeat = Seat;
}

void USimWorldSubsystem::ClearLocalCrewSeat(USimCrewSeatComponent* Seat)
{
	if (LocalCrewSeat.Get() == Seat)
	{
		LocalCrewSeat.Reset();
	}
}

simcore::ScenarioRunner* USimWorldSubsystem::RunnerFor(const FString& Vehicle) const
{
	if (!Link || Vehicle.IsEmpty())
	{
		return Runner;
	}
	return Vehicle == TEXT("post") ? &Link->Post() : &Link->Osa();
}

FString USimWorldSubsystem::GetLocalVehicle() const
{
	if (!Link)
	{
		return FString();
	}
	return Runner == &Link->Post() ? FString(TEXT("post")) : FString(TEXT("osa"));
}

bool USimWorldSubsystem::TakeCrewSeat(const FString& Role, const FString& Player, const FString& Vehicle)
{
	simcore::ScenarioRunner* In = RunnerFor(Vehicle);
	const bool bOk = In != nullptr && In->TakeSeat(ToStd(Role), ToStd(Player));
	BroadcastNewDebriefEntries();
	return bOk;
}

void USimWorldSubsystem::LeaveCrewSeat(const FString& Role, const FString& Vehicle)
{
	if (simcore::ScenarioRunner* In = RunnerFor(Vehicle))
	{
		In->LeaveSeat(ToStd(Role));
		BroadcastNewDebriefEntries();
	}
}

bool USimWorldSubsystem::SeatSetControl(const FString& Role, const FString& ControlId, int32 Position, FString& Why, const FString& Vehicle)
{
	simcore::ScenarioRunner* In = RunnerFor(Vehicle);
	if (In == nullptr)
	{
		Why = TEXT("no scenario");
		return false;
	}
	std::string W;
	const simcore::StepResult R = In->SeatSet(ToStd(Role), ToStd(ControlId), Position, &W);
	BroadcastNewDebriefEntries();
	const ESimPlayerActionResult A = ToActionResult(R);
	const bool bMoved = A == ESimPlayerActionResult::Accepted || A == ESimPlayerActionResult::AcceptedEarly ||
		A == ESimPlayerActionResult::OutOfOrder || A == ESimPlayerActionResult::Moved;
	if (!bMoved)
	{
		Why = W.empty() ? FString(StaticEnum<ESimPlayerActionResult>()->GetNameStringByValue(static_cast<int64>(A))) : FString(UTF8_TO_TCHAR(W.c_str()));
	}
	return bMoved;
}

void USimWorldSubsystem::ReportPlayerBody(const FString& Station, simcore::BodyPlace Place, const simcore::Vec3& FeetM, double YawRad)
{
	if (USimCrewSeatComponent* Seat = LocalCrewSeat.Get())
	{
		if (!Seat->SeatRole.IsEmpty() && IsMirrorOnly())
		{
			Seat->SetBody(static_cast<int32>(Place), FVector(FeetM.x, FeetM.y, FeetM.z), YawRad);
			if (Runner)
			{
				Runner->SetPlayerBody(ToStd(Station), Place, FeetM, YawRad);  // this machine plans his next way from it
			}
			return;
		}
	}
	if (Runner)
	{
		Runner->SetPlayerBody(ToStd(Station), Place, FeetM, YawRad);
	}
}

void USimWorldSubsystem::SeatSetBody(const FString& Role, int32 Place, const FVector& FeetM, double YawRad, const FString& Vehicle)
{
	simcore::ScenarioRunner* In = RunnerFor(Vehicle);
	if (In != nullptr && Place >= 0 && Place <= static_cast<int32>(simcore::BodyPlace::Ground))
	{
		In->SetPlayerBody(ToStd(Role), static_cast<simcore::BodyPlace>(Place), simcore::Vec3{FeetM.X, FeetM.Y, FeetM.Z}, YawRad);
	}
}

bool USimWorldSubsystem::PlayerBodyGoTo(const FString& Station, const simcore::MoveGoal& Goal, FString& Why)
{
	if (!Runner)
	{
		Why = TEXT("no scenario");
		return false;
	}
	std::string W;
	const bool bOk = Runner->PlayerGoTo(ToStd(Station), Goal, &W);
	Why = UTF8_TO_TCHAR(W.c_str());
	return bOk;
}

void USimWorldSubsystem::StepPlayerBody(const FString& Station, float DeltaSeconds)
{
	if (Runner && IsMirrorOnly() && !IsSimPaused())
	{
		Runner->StepMover(ToStd(Station), static_cast<double>(DeltaSeconds) * GetTimeScale());
	}
}

bool USimWorldSubsystem::SeatTurnWheel(const FString& Role, const FString& ControlId, double Value, FString& Why, const FString& Vehicle)
{
	std::string W;
	simcore::ScenarioRunner* In = RunnerFor(Vehicle);
	const bool bOk = In != nullptr && In->SeatTurn(ToStd(Role), ToStd(ControlId), Value, &W);
	Why = UTF8_TO_TCHAR(W.c_str());
	return bOk;
}

bool USimWorldSubsystem::ApplyConsoleSnapshot(const TArray<uint8>& Bytes, uint32& Seq)
{
	if (!Runner)
	{
		return false;  // this machine has not loaded the scenario yet
	}
	const std::vector<std::uint8_t> Packet(Bytes.GetData(), Bytes.GetData() + Bytes.Num());
	std::uint32_t S = Seq;
	if (!simcore::ApplyConsoleState(Packet, Runner->Console(), &S))
	{
		return false;
	}
	Seq = S;
	return true;
}

FString USimWorldSubsystem::GetSeatHolder(const FString& Role) const
{
	return Runner ? FString(UTF8_TO_TCHAR(Runner->SeatHolder(ToStd(Role)).c_str())) : FString();
}

void USimWorldSubsystem::PumpConsole()
{
	if (!Runner || CrewSeats.Num() == 0 || IsMirrorOnly())
	{
		return;
	}
	double Dt = LastConsoleSimTime >= 0.0 ? Runner->Time() - LastConsoleSimTime : 0.0;
	if (Dt < 0.0)
	{
		Dt = 0.0;  // a new scenario started
	}
	LastConsoleSimTime = Runner->Time();
	CrewSeats.RemoveAll([](const TWeakObjectPtr<USimCrewSeatComponent>& S) { return !S.IsValid(); });
	for (const TWeakObjectPtr<USimCrewSeatComponent>& Weak : CrewSeats)
	{
		USimCrewSeatComponent* Seat = Weak.Get();
		simcore::ScenarioRunner* In = RunnerFor(Seat->SeatVehicle);  // a battery link: the player's own vehicle
		// The seat's procedure for the player's UI (owner-only replicated properties).
		FString ProcId;
		int32 Step = 0;
		if (!Seat->SeatRole.IsEmpty())
		{
			if (const simcore::ProcedureTracker* T = In->SeatTracker(ToStd(Seat->SeatRole)))
			{
				ProcId = UTF8_TO_TCHAR(T->GetProcedure().id.c_str());
				Step = T->IsComplete() ? 0 : static_cast<int32>(T->NextIndex()) + 1;
			}
		}
		Seat->SeatProcedureId = ProcId;
		Seat->SeatProcedureStep = Step;
		double& Acc = Seat->SendAccumulator();
		Acc += Dt;
		if (Acc < Seat->ConsoleSendPeriodSeconds)
		{
			continue;
		}
		Acc = 0.0;
		const std::vector<std::uint8_t> Bytes = In->ConsoleSnapshot(Seat->NextSnapshotSeq());
		TArray<uint8> Packet;
		Packet.Append(Bytes.data(), static_cast<int32>(Bytes.size()));
		Seat->SendConsole(Packet);
		// The sky with it (roadmap S8): the server's start hour and time, so a client's sun and light are this one's.
		const simcore::SkyClock& Sky = In->Clock();
		Seat->SendSky(Sky.start_local_h, Sky.day_of_year, Sky.year, In->Time());
	}
}

// ------------------------------------------------------------------ battery, board and radio (roadmap 7.7)

const simcore::em::ViewExtras* USimWorldSubsystem::GetViewExtras(simcore::em::ViewExtras& Scratch) const
{
	if (IsMirrorOnly())
	{
		const USimKnowledgeComponent* K = LocalKnowledge.Get();
		return K != nullptr && K->GetView().extras.valid ? &K->GetView().extras : nullptr;
	}
	if (!Runner)
	{
		return nullptr;
	}
	Scratch = Runner->ViewExtrasNow(16);
	return &Scratch;
}

simcore::Vec3 USimWorldSubsystem::BatteryCentreEnu() const
{
	if (IsMirrorOnly())
	{
		if (const simcore::em::ViewScope* Sc = GetMirroredScope())
		{
			return Sc->unit_position;
		}
	}
	return Runner ? Runner->UnitPosition() : simcore::Vec3{};
}

TArray<FSimBoardMark> USimWorldSubsystem::GetBoardMarks() const
{
	TArray<FSimBoardMark> Out;
	simcore::em::ViewExtras Scratch;
	const simcore::em::ViewExtras* X = GetViewExtras(Scratch);
	if (X == nullptr)
	{
		return Out;
	}
	const simcore::Vec3 Centre = BatteryCentreEnu();
	for (const simcore::em::ViewBoardMark& M : X->board)
	{
		FSimBoardMark B;
		B.Number = M.number;
		B.Stamp = M.stamp;
		B.HeightHm = M.height_hm;
		B.Code = M.code;
		B.EastNorthMeters = FVector2D(M.position.x - Centre.x, M.position.y - Centre.y);
		Out.Add(B);
	}
	return Out;
}

TArray<float> USimWorldSubsystem::GetBoardRangeRings() const
{
	TArray<float> Out;
	const simcore::PlottingBoard* Board = Runner ? Runner->Board() : nullptr;
	if (Board != nullptr)
	{
		for (double R : Board->Def().range_rings_m)
		{
			Out.Add(static_cast<float>(R));
		}
	}
	if (Out.Num() == 0)
	{
		Out = {50000.f, 100000.f, 150000.f, 200000.f};
	}
	return Out;
}

float USimWorldSubsystem::GetPostMastExtension() const
{
	if (!Runner || Runner->Post() == nullptr || !Runner->Console().equipment.Has("mast_up"))
	{
		return -1.f;
	}
	return static_cast<float>(Runner->Console().equipment.Progress("mast_up"));
}

bool USimWorldSubsystem::IsPostGeneratorOut() const
{
	// (a network client reads the mirrored console: mast_up and ab1_placed's progress come in its snapshots)
	return Runner && Runner->Post() != nullptr && Runner->Console().equipment.Has("ab1_placed") &&
		Runner->Console().equipment.Progress("ab1_placed") >= 0.5;
}

bool USimWorldSubsystem::IsCommandPost() const
{
	return Runner && Runner->Post() != nullptr;
}

simcore::PostFeed USimWorldSubsystem::GetPostFeed() const
{
	if (IsMirrorOnly())
	{
		simcore::em::ViewExtras Scratch;
		const simcore::em::ViewExtras* X = GetViewExtras(Scratch);
		return X != nullptr ? simcore::FromViewExtras(*X) : simcore::PostFeed();
	}
	return Runner ? Runner->PostFeedNow() : simcore::PostFeed();
}

TArray<int32> USimWorldSubsystem::GetPostTrackNumbers() const
{
	TArray<int32> Out;
	std::vector<simcore::CommandPost::ScopeMark> Marks = GetPostFeed().scope;
	std::sort(Marks.begin(), Marks.end(), [](const simcore::CommandPost::ScopeMark& A, const simcore::CommandPost::ScopeMark& B) {
		return A.x * A.x + A.y * A.y < B.x * B.x + B.y * B.y;
	});
	for (const simcore::CommandPost::ScopeMark& M : Marks)
	{
		if (M.number >= 0)  // an echo not taken off has no number
		{
			Out.Add(M.number);
		}
	}
	return Out;
}

TArray<int32> USimWorldSubsystem::GetPostBoardNumbers() const
{
	TArray<int32> Out;
	const simcore::PostFeed Feed = GetPostFeed();
	const simcore::Vec3 At = Feed.position;
	std::vector<simcore::em::ViewBoardMark> Marks = simcore::LatestMarks(Feed);
	std::sort(Marks.begin(), Marks.end(), [&At](const simcore::em::ViewBoardMark& A, const simcore::em::ViewBoardMark& B) {
		return (A.position - At).HorizontalLength() < (B.position - At).HorizontalLength();
	});
	for (const simcore::em::ViewBoardMark& M : Marks)
	{
		Out.Add(M.number);
	}
	return Out;
}

TArray<FVector4f> USimWorldSubsystem::GetPostBoardReadings() const
{
	// By eye, from the crosses' minute labels (simcore/board_reading.hpp), as the glass shows them.
	const simcore::PostFeed Feed = GetPostFeed();
	std::vector<simcore::BoardFix> Fixes;
	for (const simcore::em::ViewBoardMark& M : Feed.glass)
	{
		Fixes.push_back({std::to_string(M.number), M.number, M.position, 60.0 * M.stamp});
	}
	std::vector<simcore::BoardReading> Read = simcore::ReadBoard(Fixes, Feed.position);
	std::sort(Read.begin(), Read.end(), [](const simcore::BoardReading& A, const simcore::BoardReading& B) { return A.range_m < B.range_m; });
	TArray<FVector4f> Out;
	for (const simcore::BoardReading& R : Read)
	{
		Out.Add(FVector4f(static_cast<float>(R.number), static_cast<float>(R.range_m / 1000.0),
			R.has_speed ? static_cast<float>(R.velocity_mps.HorizontalLength()) : -1.0f,
			R.arrival_s >= 0.0 ? static_cast<float>(R.arrival_s / 60.0) : -1.0f));
	}
	return Out;
}

FString USimWorldSubsystem::GetPostCommandText() const
{
	return FString(UTF8_TO_TCHAR(GetPostFeed().command_text.c_str()));
}

float USimWorldSubsystem::PlotPostAt(int32 Number, double EastM, double NorthM, double MetresPerBoardM)
{
	if (!Runner || IsMirrorOnly())
	{
		return -1.0f;
	}
	const simcore::CommandPost::PlotResult R = Runner->PlayerPlotAt(Number, EastM, NorthM, MetresPerBoardM);
	return R.ok ? static_cast<float>(100.0 * R.miss_board_m) : -1.0f;
}

bool USimWorldSubsystem::IsPostBoardOpen() const
{
	return !Runner || Runner->Post() == nullptr || Runner->Post()->BoardOpen();
}

TArray<int32> USimWorldSubsystem::GetPostHeardNumbers() const
{
	TArray<int32> Out;
	for (int N : GetPostFeed().heard)
	{
		Out.Add(N);
	}
	return Out;
}

TArray<FSimLauncherStatus> USimWorldSubsystem::GetLauncherStatus() const
{
	TArray<FSimLauncherStatus> Out;
	for (const simcore::LauncherStatus& L : GetPostFeed().launchers)
	{
		FSimLauncherStatus S;
		S.Callsign = ToF(L.callsign);
		S.State = ToF(simcore::LauncherStateName(L.state));
		S.Missiles = L.missiles;
		S.TargetNumber = L.target_number;
		Out.Add(S);
	}
	return Out;
}

bool USimWorldSubsystem::DesignateBatteryTarget(const FString& Callsign, int32 Number)
{
	// A seated player in multiplayer: through the seat (to the server; the answer comes back as an action result).
	if (USimCrewSeatComponent* Seat = LocalCrewSeat.Get())
	{
		if (!Seat->SeatRole.IsEmpty())
		{
			if (IsMirrorOnly())
			{
				Seat->Designate(Callsign, Number);
				return true;
			}
			FString Why;
			return SeatDesignate(Seat->SeatRole, Callsign, Number, Why, Seat->SeatVehicle);
		}
	}
	return Runner && !IsMirrorOnly() && Runner->DesignateBatteryTarget(ToStd(Callsign), Number);
}

bool USimWorldSubsystem::PlotPostTrack(int32 Number)
{
	if (USimCrewSeatComponent* Seat = LocalCrewSeat.Get())
	{
		if (!Seat->SeatRole.IsEmpty())
		{
			if (IsMirrorOnly())
			{
				Seat->PlotTrack(Number);
				return true;
			}
			FString Why;
			return SeatPlot(Seat->SeatRole, Number, Why, Seat->SeatVehicle);
		}
	}
	return Runner && !IsMirrorOnly() && Runner->PlayerPlot(Number);
}

bool USimWorldSubsystem::SeatDesignate(const FString& Role, const FString& Callsign, int32 Number, FString& Why, const FString& Vehicle)
{
	std::string W;
	simcore::ScenarioRunner* In = RunnerFor(Vehicle);
	const bool bOk = In != nullptr && In->SeatDesignate(ToStd(Role), ToStd(Callsign), Number, &W);
	Why = In != nullptr ? ToF(W) : FString(TEXT("no scenario"));
	BroadcastNewDebriefEntries();
	return bOk;
}

bool USimWorldSubsystem::SeatPlot(const FString& Role, int32 Number, FString& Why, const FString& Vehicle)
{
	std::string W;
	simcore::ScenarioRunner* In = RunnerFor(Vehicle);
	const bool bOk = In != nullptr && In->SeatPlot(ToStd(Role), Number, &W);
	Why = In != nullptr ? ToF(W) : FString(TEXT("no scenario"));
	return bOk;
}

FString USimWorldSubsystem::GetDefaultCabinFile() const
{
	if (!Runner || Runner->Console().system_id.empty())
	{
		return FString();
	}
	const FString File = FString::Printf(TEXT("cabins/%s.json"), *ToF(Runner->Console().system_id));
	return FPaths::FileExists(FPaths::Combine(ResolveDataDirectory(), File)) ? File : FString();
}

FString USimWorldSubsystem::GetCommanderStation() const
{
	return Runner && Runner->Def().has_crew_data ? ToF(Runner->Def().crew_data.commander) : FString();
}

FString USimWorldSubsystem::GetPlotterStation() const
{
	return Runner && Runner->Console().has_post ? ToF(Runner->Console().post_plotter) : FString();
}

TArray<FSimRadioMessage> USimWorldSubsystem::GetRadioMessages(int32 MaxCount) const
{
	TArray<FSimRadioMessage> Out;
	simcore::em::ViewExtras Scratch;
	const simcore::em::ViewExtras* X = GetViewExtras(Scratch);
	if (X == nullptr)
	{
		return Out;
	}
	const int32 N = static_cast<int32>(X->radio.size());
	for (int32 I = FMath::Max(0, N - MaxCount); I < N; ++I)
	{
		const simcore::em::ViewRadio& R = X->radio[static_cast<size_t>(I)];
		FSimRadioMessage M;
		M.TimeSeconds = R.time_s;
		M.Net = UTF8_TO_TCHAR(R.net.c_str());
		M.From = UTF8_TO_TCHAR(R.from.c_str());
		M.Text = UTF8_TO_TCHAR(R.text.c_str());
		M.bCallout = R.callout;
		M.bRouted = R.routed;
		for (const std::string& H : R.heard_by)
		{
			M.HeardBy.Add(ToF(H));
		}
		Out.Add(M);
	}
	return Out;
}

TArray<FSimPaper> USimWorldSubsystem::GetMapCase(const FString& Station) const
{
	TArray<FSimPaper> Out;
	if (!Runner || Station.IsEmpty())
	{
		return Out;
	}
	for (const simcore::HeldPaper& P : Runner->MapCase(TCHAR_TO_UTF8(*Station)))
	{
		FSimPaper Paper;
		Paper.TimeSeconds = P.time_s;
		Paper.Title = ToF(P.title);
		Paper.Text = ToF(P.text);
		Paper.From = ToF(P.from);
		Paper.Clock = ToF(Runner->TaskClock(P.time_s));
		Out.Add(Paper);
	}
	return Out;
}

bool USimWorldSubsystem::IsMapAtSeat(const FString& Station, FString& OutWhere) const
{
	OutWhere.Reset();
	if (!Runner || Runner->MapAtSeat(ToStd(Station)))
	{
		return true;
	}
	OutWhere = ToF(Runner->CommanderAway());
	return false;
}

TArray<FSimCrewMark> USimWorldSubsystem::GetCrewMarks(const FString& Station, FString& OutGraded) const
{
	TArray<FSimCrewMark> Out;
	OutGraded.Reset();
	if (!Runner || Runner->Post() == nullptr || Station != TEXT("battery_commander"))
	{
		return Out;
	}
	for (const simcore::campaign::CrewGrade& G : Runner->ProposedCrewGrades())
	{
		FSimCrewMark M;
		M.Crew = ToF(G.crew);
		M.Grade = G.grade;
		FString Reasons;
		for (const std::string& R : G.reasons)
		{
			Reasons += (Reasons.IsEmpty() ? FString() : FString(TEXT(" "))) + ToF(R);
		}
		M.Reasons = Reasons;
		M.bByPlayer = G.by_player;
		Out.Add(M);
	}
	if (!Runner->CrewMarks().empty())
	{
		OutGraded = ToF(Runner->TaskClock(Runner->CrewsGradedS()));
	}
	return Out;
}

bool USimWorldSubsystem::SetCrewMark(const FString& Crew, int32 Grade)
{
	return Runner && Runner->Post() != nullptr && Runner->SetCrewMark(ToStd(Crew), Grade);
}

FSimSeatComms USimWorldSubsystem::GetSeatComms(const FString& Station) const
{
	FSimSeatComms C;
	const simcore::VoiceComms* V = Runner ? Runner->Voice() : nullptr;
	if (V == nullptr || Station.IsEmpty())
	{
		return C;
	}
	const std::string St = ToStd(Station);
	const simcore::ConsoleData& Con = Runner->Console();
	C.bVoice = true;
	C.bUnboxed = V->Unboxed(St);
	const simcore::VoiceBoxDef* Box = V->BoxOf(St);
	if (Box == nullptr)
	{
		return C;
	}
	C.bHeadset = V->HeadsetOn(St);
	C.bPowered = V->Powered();
	C.BoxName = ToF(Box->name);
	const std::string Sel = V->Selected(St);
	C.Channel = Sel == "intercom" ? FString(TEXT("ВС")) : ToF(V->Name(Sel));
	if (!V->Monitored(St).empty())
	{
		C.Monitor = ToF(V->Name(V->Monitored(St)));
	}
	auto Reaches = [Box](const std::string& Set) {
		for (const std::string& P : Box->positions)
		{
			if (P == Set) return true;
		}
		for (const std::string& P : Box->radio_select_sets)
		{
			if (P == Set) return true;
		}
		return Box->radio == Set;
	};
	for (const simcore::VoiceSetDef& S : Con.voice.sets)
	{
		if (!Reaches(S.id))
		{
			continue;
		}
		C.SetNames.Add(ToF(S.name));
		C.SetLive.Add(Runner->SetHearsItsNet(S.id));
	}
	const std::string Called = Box->id + "_call";
	C.bCalled = Con.equipment.HasInput(Called) && Con.equipment.GetInput(Called);
	for (int32 N = 1; N <= static_cast<int32>(Box->lines.size()); ++N)
	{
		const std::string Id = "line" + std::to_string(N) + "_call";
		if (Con.equipment.HasInput(Id) && Con.equipment.GetInput(Id))
		{
			C.RingingLines.Add(N);
		}
	}
	for (int L : V->LinesUp(St))
	{
		C.LinesUp.Add(L);
	}
	for (const simcore::VoicePhoneDef& P : Con.voice.phones)
	{
		if (P.station != St)
		{
			continue;
		}
		C.bPhoneTaken = V->PhoneTaken(P.id);
		C.bPhoneRinging = Con.equipment.HasInput(P.id + "_call") && Con.equipment.GetInput(P.id + "_call");
	}
	return C;
}

bool USimWorldSubsystem::ToggleHeadset(const FString& Station)
{
	const simcore::VoiceComms* V = Runner ? Runner->Voice() : nullptr;
	const simcore::VoiceBoxDef* Box = V != nullptr ? V->BoxOf(ToStd(Station)) : nullptr;
	if (Box == nullptr)
	{
		return false;
	}
	const ESimPlayerActionResult R = PlayerSetControl(ToF(Box->headset), V->HeadsetOn(ToStd(Station)) ? 0 : 1);
	return ActionMoved(R);
}

bool USimWorldSubsystem::TurnBox(const FString& Station, int32 Direction)
{
	const simcore::VoiceComms* V = Runner ? Runner->Voice() : nullptr;
	const simcore::VoiceBoxDef* Box = V != nullptr ? V->BoxOf(ToStd(Station)) : nullptr;
	if (Box == nullptr || Box->selector.empty() || Box->positions.empty())
	{
		return false;
	}
	const int32 N = static_cast<int32>(Box->positions.size());
	const int32 Now = Runner->Console().panel.Get(Box->selector);
	const int32 Next = ((Now + (Direction >= 0 ? 1 : -1)) % N + N) % N;
	const ESimPlayerActionResult R = PlayerSetControl(ToF(Box->selector), Next);
	return ActionMoved(R);
}

bool USimWorldSubsystem::AnswerCall(const FString& Station)
{
	const simcore::VoiceComms* V = Runner ? Runner->Voice() : nullptr;
	if (V == nullptr)
	{
		return false;
	}
	const FSimSeatComms C = GetSeatComms(Station);
	const simcore::VoiceBoxDef* Box = V->BoxOf(ToStd(Station));
	if (Box != nullptr && C.RingingLines.Num() > 0)
	{
		const int32 L = C.RingingLines[0];
		const ESimPlayerActionResult R = PlayerSetControl(ToF(Box->lines[static_cast<size_t>(L - 1)]), 1);
		return ActionMoved(R);
	}
	for (const simcore::VoicePhoneDef& P : Runner->Console().voice.phones)
	{
		if (P.station != ToStd(Station))
		{
			continue;
		}
		const ESimPlayerActionResult R = PlayerSetControl(ToF(P.handset), V->PhoneTaken(P.id) ? 0 : 1);
		return ActionMoved(R);
	}
	if (Box != nullptr && C.LinesUp.Num() > 0)  // nothing ringing: put the raised line down
	{
		const ESimPlayerActionResult R = PlayerSetControl(ToF(Box->lines[static_cast<size_t>(C.LinesUp[0] - 1)]), 0);
		return ActionMoved(R);
	}
	return false;
}

bool USimWorldSubsystem::JournalBegin(const FString& Role)
{
	return Runner && !IsMirrorOnly() && Runner->JournalBegin(ToStd(Role));
}

bool USimWorldSubsystem::JournalType(const FString& Role, int32 Digit)
{
	return Runner && !IsMirrorOnly() && Digit >= 0 && Digit <= 9 && Runner->JournalType(ToStd(Role), static_cast<char>('0' + Digit));
}

bool USimWorldSubsystem::JournalRub(const FString& Role)
{
	return Runner && !IsMirrorOnly() && Runner->JournalRub(ToStd(Role));
}

bool USimWorldSubsystem::JournalNextBox(const FString& Role, int32 Step)
{
	return Runner && !IsMirrorOnly() && Runner->JournalNextBox(ToStd(Role), Step);
}

bool USimWorldSubsystem::JournalFinish(const FString& Role, bool bBrief)
{
	const bool bOk = Runner && !IsMirrorOnly() && Runner->JournalFinish(ToStd(Role), bBrief);
	if (bOk)
	{
		BroadcastNewDebriefEntries();
	}
	return bOk;
}

bool USimWorldSubsystem::IsJournalDrafting() const
{
	return Runner && Runner->Journal().Draft() != nullptr;
}

bool USimWorldSubsystem::GetJournalDraft(FString& Lead, TArray<FString>& Words, TArray<FString>& Typed, TArray<int32>& Widths,
	int32& Box) const
{
	const simcore::JournalDraft* D = Runner ? Runner->Journal().Draft() : nullptr;
	if (D == nullptr)
	{
		return false;
	}
	const int32 S = static_cast<int32>(D->message.heard_s);
	Lead = FString::Printf(TEXT("Ч+%02d:%02d  %s:"), S / 60, S % 60, *ToF(D->message.from));
	Words.Reset();
	Typed.Reset();
	Widths.Reset();
	for (const std::string& W : D->words)
	{
		Words.Add(ToF(W));
	}
	for (std::size_t I = 0; I < D->said.size(); ++I)
	{
		Typed.Add(ToF(D->typed[I]));
		Widths.Add(static_cast<int32>(D->said[I].size()));
	}
	Box = static_cast<int32>(D->box);
	return true;
}

FString USimWorldSubsystem::GetJournalKeeper() const
{
	return Runner ? ToF(Runner->Console().post_journal_keeper) : FString();
}

TArray<FString> USimWorldSubsystem::GetDocumentLines(const FString& Document) const
{
	// The paper as typed: simcore's (the radio data's form, the talk tables), in Russian as issued.
	TArray<FString> Out;
	if (Runner)
	{
		for (const std::string& L : Runner->DocumentText(ToStd(Document)))
		{
			Out.Add(ToF(L));
		}
	}
	return Out;
}
