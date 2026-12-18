#include "SimOsaVehicle.h"
#include "SimFieldPose.h"

#include "SimCrewAudioComponent.h"

#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "SAM3D.h"
#include "SimCabinComponent.h"
#include "SimCabinHUD.h"
#include "SimCrewBodiesComponent.h"
#include "SimCrewTorchComponent.h"
#include "SimCrewVoiceComponent.h"
#include "SimPu12MastComponent.h"
#include "SimBasicModels.h"
#include "SimFleetBody.h"
#include "Misc/App.h"
#include "SimMapActor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "SimViewComponent.h"
#include "SimWorldSubsystem.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

namespace
{
	std::string ToStdS(const FString& S) { return std::string(TCHAR_TO_UTF8(*S)); }
	FString ToFS(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); }

	// Engine cube is 100 cm on a side, centred on its origin.
	UStaticMeshComponent* MakeBox(AActor* Owner, USceneComponent* Parent, const TCHAR* Name, UStaticMesh* Cube,
		const FVector& SizeM, const FVector& OffsetM)
	{
		UStaticMeshComponent* Box = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Box->SetupAttachment(Parent);
		Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (Cube != nullptr)
		{
			Box->SetStaticMesh(Cube);
		}
		Box->SetRelativeScale3D(SizeM);
		Box->SetRelativeLocation(OffsetM * 100.0);
		return Box;
	}

	FSimCrewHotkey Hotkey(const FKey& Key, const TCHAR* Crew, const TCHAR* Procedure, bool bQueue = false)
	{
		FSimCrewHotkey H;
		H.Key = Key;
		H.Crew = Crew;
		H.Procedure = Procedure;
		H.bQueue = bQueue;
		return H;
	}
}

ASimOsaVehicle::ASimOsaVehicle()
{
	PrimaryActorTick.bCanEverTick = true;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cube = CubeMesh.Succeeded() ? CubeMesh.Object : nullptr;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	// Rough placeholder proportions: hull about 9.1 x 2.8 m (data/systems/osa.json lists the BAZ-5937 chassis).
	Hull = MakeBox(this, Root, TEXT("Hull"), Cube, FVector(9.1, 2.8, 1.6), FVector(0.0, 0.0, 1.4));

	TurretPivot = CreateDefaultSubobject<USceneComponent>(TEXT("TurretPivot"));
	TurretPivot->SetupAttachment(Root);
	TurretPivot->SetRelativeLocation(FVector(-100.0, 0.0, 220.0));
	Turret = MakeBox(this, TurretPivot, TEXT("Turret"), Cube, FVector(2.4, 2.0, 1.2), FVector(0.0, 0.0, 0.6));

	AntennaHinge = CreateDefaultSubobject<USceneComponent>(TEXT("AntennaHinge"));
	AntennaHinge->SetupAttachment(TurretPivot);
	AntennaHinge->SetRelativeLocation(FVector(-120.0, 0.0, 120.0));
	SearchAntenna = MakeBox(this, AntennaHinge, TEXT("SearchAntenna"), Cube, FVector(0.2, 2.4, 1.4), FVector(0.0, 0.0, 0.7));

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(Root);
	CameraBoom->TargetArmLength = 2500.0f;
	CameraBoom->SetRelativeRotation(FRotator(-15.0, 0.0, 0.0));
	CameraBoom->bDoCollisionTest = false;
	CameraBoom->bUsePawnControlRotation = true;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraBoom);

	// The outside lamps at the hull's corners (wwp_gecko g021, g009: a headlamp and a sidelight in each front corner's
	// box, the tail clusters in the rear plate's upper corners); off until the console lights them.
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const double Y = Side == 0 ? -110.0 : 110.0;
		USpotLightComponent* Head = CreateDefaultSubobject<USpotLightComponent>(Side == 0 ? TEXT("HeadlightLeft") : TEXT("HeadlightRight"));
		Head->SetupAttachment(Root);
		Head->SetRelativeLocation(FVector(455.0, Y, 130.0));
		Head->SetRelativeRotation(FRotator(-4.0, 0.0, 0.0));
		Head->SetIntensityUnits(ELightUnits::Candelas);
		Head->SetIntensity(20000.0f);
		Head->SetAttenuationRadius(6000.0f);
		Head->SetInnerConeAngle(8.0f);
		Head->SetOuterConeAngle(22.0f);
		Head->SetLightColor(FLinearColor(1.0f, 0.93f, 0.8f));
		Head->SetVisibility(false);
		Headlights.Add(Head);
		UPointLightComponent* SideLamp = CreateDefaultSubobject<UPointLightComponent>(Side == 0 ? TEXT("SidelightLeft") : TEXT("SidelightRight"));
		SideLamp->SetupAttachment(Root);
		SideLamp->SetRelativeLocation(FVector(455.0, Y * 1.18, 150.0));
		SideLamp->SetIntensityUnits(ELightUnits::Candelas);
		SideLamp->SetIntensity(30.0f);
		SideLamp->SetAttenuationRadius(400.0f);
		SideLamp->SetLightColor(FLinearColor(1.0f, 0.95f, 0.85f));
		SideLamp->SetVisibility(false);
		Sidelights.Add(SideLamp);
		UPointLightComponent* Tail = CreateDefaultSubobject<UPointLightComponent>(Side == 0 ? TEXT("TailLampLeft") : TEXT("TailLampRight"));
		Tail->SetupAttachment(Root);
		Tail->SetRelativeLocation(FVector(-457.0, Y * 1.18, 200.0));
		Tail->SetIntensityUnits(ELightUnits::Candelas);
		Tail->SetIntensity(15.0f);
		Tail->SetAttenuationRadius(300.0f);
		Tail->SetLightColor(FLinearColor(1.0f, 0.05f, 0.02f));
		Tail->SetVisibility(false);
		TailLamps.Add(Tail);
	}

	// The cabin's body frame has its origin at the root (ground under the hull centre), like the hull boxes.
	Cabin = CreateDefaultSubobject<USimCabinComponent>(TEXT("Cabin"));
	Cabin->SetupAttachment(Root);
	CrewBodies = CreateDefaultSubobject<USimCrewBodiesComponent>(TEXT("CrewBodies"));
	CrewBodies->SetupAttachment(Cabin);
	CrewTorch = CreateDefaultSubobject<USimCrewTorchComponent>(TEXT("CrewTorch"));
	CrewTorch->SetupAttachment(Root);
	CrewVoice = CreateDefaultSubobject<USimCrewVoiceComponent>(TEXT("CrewVoice"));
	Views = CreateDefaultSubobject<USimViewComponent>(TEXT("Views"));
	CrewAudio = CreateDefaultSubobject<USimCrewAudioComponent>(TEXT("CrewAudio"));
	CabinCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("CabinCamera"));
	CabinCamera->SetupAttachment(Root);
	CabinCamera->SetFieldOfView(80.0f);
	CabinCamera->bAutoActivate = false;
	// A fixed exposure for the closed cabin (a luminance, see CabinExposureBrightness): auto exposure would adapt to
	// the dark compartment and burn out everything its lamps light.
	CabinCamera->PostProcessSettings.bOverride_AutoExposureMinBrightness = true;
	CabinCamera->PostProcessSettings.bOverride_AutoExposureMaxBrightness = true;
	CabinCamera->PostProcessSettings.AutoExposureMinBrightness = CabinExposureBrightness;
	CabinCamera->PostProcessSettings.AutoExposureMaxBrightness = CabinExposureBrightness;
	// The engine's own compensation, which the brightness above was tuned with: the sky's outdoor bias is not the cabin's.
	CabinCamera->PostProcessSettings.bOverride_AutoExposureBias = true;
	CabinCamera->PostProcessSettings.AutoExposureBias = 1.0f;
	CabinHUDClass = ASimCabinHUD::StaticClass();

	CrewHotkeys = DefaultCrewHotkeys();
}

TArray<FSimCrewHotkey> ASimOsaVehicle::DefaultCrewHotkeys()
{
	// Placeholder crew orders until the order menu exists (phase 8). Crew names and procedures are the
	// practice scenario's (data/scenarios/osa_practice.json, data/procedures/osa_ak.json). Each procedure
	// belongs to one seat, so a key that starts a drill gives each seat involved its part.
	return {
		Hotkey(EKeys::One, TEXT("Driver"), TEXT("power_up")),
		Hotkey(EKeys::One, TEXT("Operator"), TEXT("equipment_on")),
		Hotkey(EKeys::Two, TEXT("Senior operator"), TEXT("search_on_march")),
		Hotkey(EKeys::Three, TEXT("Operator"), TEXT("deploy_at_halt"), true),
		Hotkey(EKeys::Three, TEXT("Driver"), TEXT("pto_on_line")),
		Hotkey(EKeys::Three, TEXT("Deputy commander"), TEXT("orient_vehicle")),
		Hotkey(EKeys::Four, TEXT("Senior operator"), TEXT("acquire_with_soc")),
		Hotkey(EKeys::Four, TEXT("Deputy commander"), TEXT("ready_capture"), true),
		Hotkey(EKeys::Four, TEXT("Operator"), TEXT("capture_with_ssc")),
		Hotkey(EKeys::Five, TEXT("Deputy commander"), TEXT("prepare_firing"), true),
		Hotkey(EKeys::Six, TEXT("Deputy commander"), TEXT("launch"), true),
		Hotkey(EKeys::Seven, TEXT("Senior operator"), TEXT("emcon_tv_azimuth")),
		Hotkey(EKeys::Seven, TEXT("Deputy commander"), TEXT("emcon_tv_engagement")),
		Hotkey(EKeys::Eight, TEXT("Operator"), TEXT("stow_ssc")),
		Hotkey(EKeys::Eight, TEXT("Deputy commander"), TEXT("stow_launch_console")),
		Hotkey(EKeys::Eight, TEXT("Driver"), TEXT("pto_off_line")),
		Hotkey(EKeys::Nine, TEXT("Senior operator"), TEXT("stop_search")),
		Hotkey(EKeys::Nine, TEXT("Operator"), TEXT("equipment_off"), true),
		Hotkey(EKeys::Nine, TEXT("Driver"), TEXT("power_down"), true),
	};
}

void ASimOsaVehicle::UpdateOutsideLamps(USimWorldSubsystem* Sim)
{
	const simcore::ScenarioRunner* R = Sim != nullptr ? Sim->GetScenarioRunner() : nullptr;
	simcore::OutsideLamps Lamps;
	if (R != nullptr && R->Def().has_vehicle_systems)
	{
		// From the console, which clients mirror: the lamps need no stepped systems.
		Lamps = simcore::OutsideLampsOf(R->Def().vehicle_systems, R->Console());
	}
	for (USpotLightComponent* L : Headlights)
	{
		L->SetVisibility(Lamps.headlights);
	}
	for (UPointLightComponent* L : Sidelights)
	{
		L->SetVisibility(Lamps.sidelights);
	}
	for (UPointLightComponent* L : TailLamps)
	{
		L->SetVisibility(Lamps.rear);
	}
}

void ASimOsaVehicle::BeginPlay()
{
	Super::BeginPlay();
	HeadingDeg = GetActorRotation().Yaw;
	FollowGround();
}

void ASimOsaVehicle::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	APlayerController* Pc = Cast<APlayerController>(NewController);
	if (Pc != nullptr && CabinHUDClass)
	{
		Pc->ClientSetHUD(CabinHUDClass);
	}
}

void ASimOsaVehicle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APlayerController* Pc = Cast<APlayerController>(GetController());
	USimWorldSubsystem* Sim = GetWorld() ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr;
	// The radio journal held before the eyes takes the keyboard (digits, Enter, Esc): nothing else hears them this frame.
	const bool bWasAtJournal = bAtJournal;
	if (bAtJournal)
	{
		HandleJournal(Pc, Sim);
	}
	// The held map open (M) takes the keys and the mouse the same way.
	const bool bMapWasOpen = Views->InMap();
	APlayerController* KeysPc = bWasAtJournal || bHeldMapOpen || bMapWasOpen ? nullptr : Pc;
	// Esc: the mission's menu (unless the crew menu is open: Esc closes that). Nothing else moves while it is open.
	if (KeysPc != nullptr && Sim != nullptr && Sim->IsScenarioRunning() && !bMenuOpen && !bTouring && Pc->WasInputKeyJustPressed(EKeys::Escape))
	{
		SetMissionMenuOpen(!bMissionMenuOpen);
	}
	if (bMissionMenuOpen)
	{
		HandleMissionMenu(Pc);
		return;
	}
	// The camera views (F1-F12) and the time keys; the free camera's W A S D are its own, not the driver's.
	if (!bTouring && ShotDelayLeft < 0.0f)
	{
		Views->UpdateViews(bHeldMapOpen || bWasAtJournal || bMenuOpen || bInstructorOpen ? nullptr : Pc, DeltaSeconds);
		if (Views->InMap()) KeysPc = nullptr;
	}
	if (Sim && Pc && bHoldingSeat && Sim->IsCampaign())
	{
		auto* Unit=Sim->GetScenarioRunner();
		const std::string NapStation=TCHAR_TO_UTF8(*StationId);
		if (Unit && Unit->Sleeping(NapStation))
		{
			if (Pc->WasInputKeyJustPressed(EKeys::Slash))
			{
				if (Unit->Party().Active()) Unit->FieldOrder(NapStation,simcore::FieldAct::Pause);
				Unit->WakeSeat(NapStation);
			}
			KeysPc=nullptr;
		}
	}
	// W A S D are the walker's feet while he is up in the cabin or out of the vehicle, not the driver's. In a mission only
	// the driver's seat drives the hull (the commander orders it); with no scenario running the hull is the player's.
	const bool bDriverSeat = bInCabin && Body == EBodyMode::Seat && StationId == TEXT("driver");
	const bool bMayDrive = bDriverSeat || (Sim == nullptr || !Sim->IsScenarioRunning());
	Drive(DeltaSeconds, Views->IsFreeCamera() || IsWalking() || IsOutside() || !bMayDrive ? nullptr : KeysPc);
	if (bAutoBrake && SpeedMps == 0.0)
	{
		bAutoBrake = false;  // the lesson autoplay's halt is made
	}
	FollowGround();
	UpdateOutsideLamps(Sim);
	if (Sim != nullptr && Sim->IsScenarioRunning())
	{
		if (KeysPc != nullptr && !bMenuOpen && !IsOutside() && Sim->IsBatteryLink() && Pc->WasInputKeyJustPressed(SwitchVehicleKey))
		{
			Sim->SwitchLinkedVehicle();
		}
		ConfigureForScenario(Sim);
		// The menu's seat, once the cabin has its stations.
		if (!PendingSeat.IsEmpty() && Cabin->GetNumStations() > 0)
		{
			for (int32 I = 0; I < Cabin->GetNumStations(); ++I)
			{
				if (Cabin->GetStationId(I) == PendingSeat)
				{
					Station = I;
					if (SetInCabin(true))
					{
						Sim->TakeCrewSeat(PendingSeat, TEXT("Player"));
						FeedbackText = FString::Printf(TEXT("Your seat: %s"), *StationLabel);
						FeedbackSecondsLeft = 4.0f;
					}
				}
			}
			UE_LOG(LogSAM3D, Log, TEXT("Mission start: the player in the %s's seat"), *PendingSeat);
			PendingSeat.Reset();
		}
		UpdateSim(Sim);
		KeepGroundPosition(Sim);
		UpdateFieldArt(Sim);
		if (KeysPc != nullptr && Pc->WasInputKeyJustPressed(EKeys::F9) && (bInstructorOpen || Sim->CanInstruct()))
		{
			SetInstructorOpen(!bInstructorOpen);
		}
		if (bInstructorOpen)
		{
			HandleInstructor(KeysPc, Sim);
		}
		else if (!bMenuOpen)
		{
			HandleHotkeys(KeysPc, Sim);
		}
		AnimateFromSim(Sim);
	}
	HandleCabin(DeltaSeconds, KeysPc);
	if (Sim != nullptr && Sim->IsScenarioRunning() && !bInstructorOpen)
	{
		// The player's body out of his seat to simcore (docs/crew/13_OUT_OF_THE_VEHICLE.md): ten times a second.
		BodyReportClock += DeltaSeconds;
		if (bInCabin && BodyReportClock >= 0.1f)
		{
			BodyReportClock = 0.0f;
			ReportBody(Sim);
		}
		UpdateJobMarkers(Sim);
		HandleCrew(KeysPc, Sim, DeltaSeconds);
		HandleField(KeysPc, Sim);
		if (bIsPost && !bMenuOpen)
		{
			HandlePost(KeysPc);
		}
	}
	// A lesson's highlight wins over the helper's (it is set after HandleCrew's).
	const FString LessonHand = Sim != nullptr && Sim->HasTutorial() ? HandleLesson(KeysPc, Sim, DeltaSeconds) : FString();
	// The body at the camera's seat isn't drawn (first person); the ghost hand shows the advised move.
	// Walking, his own body is the one he walks in: the seat he holds is empty (another's seat keeps its crewman).
	const FString Own = bWalking || IsOutside() ? (bHoldingSeat ? StationId : FString()) : Cabin->GetStationId(Station);
	CrewBodies->SetHiddenStation(bInCabin && !bViewOverride ? Own : FString());
	// Nothing of a crewmate inside his head: a hand's breadth seated, more on his feet among them.
	const bool bStanding = bInCabin && !bViewOverride && StandStation == Station;
	CrewBodies->SetClearAround(CabinCamera->GetComponentLocation(), !bInCabin || bViewOverride ? 0.0f : (bStanding ? 60.0f : (bWalking || IsOutside() ? 35.0f : 22.0f)));
	// In a lesson only the lesson's hand (the helper could point elsewhere). The helper's hand is the last of its hints:
	// once the player has waited longer than his seat's NPC would, or when watching the crewman.
	const bool bLesson = Sim != nullptr && Sim->HasTutorial();
	const FSimHelpStep* Top = bLesson ? nullptr : HelpTop();
	// Not on a hand wheel: following a target is the player's own continuous work, and a hand on it looks like taking over.
	const bool bHand = Top != nullptr && Top->Kind == TEXT("control") && (Help.bHesitating || Help.Level == TEXT("demonstrate"));
	CrewBodies->SetGhostHand(StationId, bLesson ? LessonHand : (bHand ? Top->Control : FString()));
	// The crew's torches (roadmap R8): the player's from his hand where he looks. L lights it (out of the vehicle, in
	// the dark: inside the cabin's lamps serve), Shift+L changes its filter (white, blue, red, green). In a lesson L is the
	// lesson's (the head onto the step's control).
	CrewTorch->SetPlayer(bHoldingSeat ? StationId : FString(), CabinCamera->GetComponentLocation(), CabinCamera->GetComponentRotation());
	if (KeysPc != nullptr && !bMenuOpen && !bLesson && KeysPc->WasInputKeyJustPressed(EKeys::L))
	{
		if (KeysPc->IsInputKeyDown(EKeys::LeftShift) || KeysPc->IsInputKeyDown(EKeys::RightShift))
		{
			FeedbackText = TEXT("Torch filter: ") + CrewTorch->CyclePlayerFilter();
		}
		else if (CrewTorch->TogglePlayerTorch())
		{
			FeedbackText = IsOutside() ? TEXT("Torch on") : TEXT("Torch: lit once you are out of the vehicle");
		}
		else
		{
			FeedbackText = TEXT("Torch off");
		}
		FeedbackSecondsLeft = 2.5f;
	}
	RunNightShots(Sim, DeltaSeconds);
}

void ASimOsaVehicle::RunNightShots(USimWorldSubsystem* Sim, float DeltaSeconds)
{
	if (NightShotStep == -1)
	{
		NightShotStep = -2;
		if (FParse::Value(FCommandLine::Get(), TEXT("SimNightShots="), NightShotFolder) && !NightShotFolder.IsEmpty())
		{
			float Delay = 20.0f;
			FParse::Value(FCommandLine::Get(), TEXT("SimShotDelay="), Delay);
			NightShotStep = 0;
			NightShotClock = -Delay;
			UE_LOG(LogSAM3D, Log, TEXT("Night shots: into %s after %.0f s"), *NightShotFolder, Delay);
		}
	}
	const simcore::ScenarioRunner* R = Sim != nullptr ? Sim->GetScenarioRunner() : nullptr;
	if (NightShotStep < 0 || R == nullptr)
	{
		return;
	}
	NightShotClock += DeltaSeconds;
	const simcore::SunLight& L = R->LightNow();
	auto Quit = [this](const FString& Why)
	{
		UE_LOG(LogSAM3D, Log, TEXT("Night shots: %s"), *Why);
		NightShotStep = -2;
		FGenericPlatformMisc::RequestExit(false);
	};
	auto Shot = [this, &L](const TCHAR* Name)
	{
		const FString File = FPaths::Combine(NightShotFolder, Name);
		FScreenshotRequest::RequestScreenshot(File, false, false);
		UE_LOG(LogSAM3D, Log, TEXT("Night shot: %s (sun %.1f deg, moon %.1f deg up at %.0f deg, %.0f %% lit; the player's torch %s, %s)"), *File,
			L.sun_elevation_deg, L.moon_elevation_deg, L.moon_azimuth_deg, L.moon_illuminated * 100.0,
			CrewTorch->IsPlayerTorchLit() ? TEXT("lit") : TEXT("out"), UTF8_TO_TCHAR(CrewTorch->GetTorches().PlayerFilter().c_str()));
		NightShotClock = 0.0f;
		++NightShotStep;
	};
	// The moon's bearing in the vehicle's frame (Unreal's yaw is the azimuth: X north, Y east).
	const double MoonYaw = FRotator::NormalizeAxis(L.moon_azimuth_deg - GetActorRotation().Yaw);
	switch (NightShotStep)
	{
	case 0:
	{
		// Out by the nearest way down off the road's traffic side, his torch wanted.
		if (NightShotClock < 0.0f)
		{
			return;
		}
		const simcore::VehicleDef* V = R->Vehicle();
		if (V == nullptr || V->ways.empty() || !bHoldingSeat)
		{
			Quit(TEXT("no seat or no way down: start in a seat (?SimSeat=)"));
			return;
		}
		const simcore::VehicleWayDown* Way = &V->ways.front();
		for (const simcore::VehicleWayDown& W : V->ways)
		{
			if (!simcore::WayOnSide(W, R->TrafficSide()))
			{
				Way = &W;
				break;
			}
		}
		if (!CrewTorch->GetTorches().PlayerWants())
		{
			CrewTorch->TogglePlayerTorch();
		}
		if (!GoBody(Sim, simcore::MoveGoal::OnGround(R->Pose().ToEnu(Way->bottom_m))))
		{
			Quit(TEXT("could not go out: ") + FeedbackText);
			return;
		}
		NightShotStep = 1;
		NightShotClock = 0.0f;
		return;
	}
	case 1:
		if (Body == EBodyMode::Ground)
		{
			NightShotStep = 2;
			NightShotClock = 0.0f;
		}
		else if (NightShotClock > 240.0f)
		{
			Quit(TEXT("never reached the ground"));
		}
		return;
	case 2:
		// Off the hull at the drill's walk (1.4 m/s): twelve metres out to the side he came down, so the vehicle no longer
		// fills the view.
		if (NightShotClock < 12.0f / 1.4f)
		{
			const double Side = OutFeet.Y >= 0.0 ? 1.0 : -1.0;
			BodyYawDeg = 90.0 * Side;
			BodyPitchDeg = 0.0;
			OutFeet.Y += Side * 140.0 * DeltaSeconds;
			OutFeet.Z = GroundZ(OutFeet);
		}
		else
		{
			NightShotStep = 3;
			NightShotClock = 0.0f;
		}
		return;
	case 3:
		// The moon (or, with none up, the sky to the south), well up in the frame with the horizon below it.
		BodyYawDeg = L.moon_elevation_deg > 0.0 ? MoonYaw : FRotator::NormalizeAxis(180.0 - GetActorRotation().Yaw);
		BodyPitchDeg = L.moon_elevation_deg > 0.0 ? FMath::Clamp(L.moon_elevation_deg - 12.0, 8.0, 60.0) : 25.0;
		if (NightShotClock > 5.0f)
		{
			Shot(TEXT("01_sky_moon.png"));
		}
		return;
	case 4:
		// The ground a few steps ahead, by his torch through its blue filter and by the moon.
		BodyYawDeg = MoonYaw + 150.0;
		BodyPitchDeg = -22.0;
		if (NightShotClock > 3.0f)
		{
			Shot(TEXT("02_ground_torch_blue.png"));
		}
		return;
	case 5:
		// The white filter from here on (not in the blue picture's own frame: the screenshot is of the next frame drawn).
		for (int32 I = 0; I < 4 && CrewTorch->GetTorches().PlayerFilter() != "white"; ++I)
		{
			CrewTorch->CyclePlayerFilter();
		}
		if (NightShotClock > 3.0f)
		{
			Shot(TEXT("03_ground_torch_white.png"));
		}
		return;
	case 6:
	{
		// Back at the vehicle, the horizon and the sky over it.
		BodyYawDeg = FMath::RadiansToDegrees(FMath::Atan2(-OutFeet.Y, -OutFeet.X));
		BodyPitchDeg = 4.0;
		if (NightShotClock > 3.0f)
		{
			Shot(TEXT("04_vehicle.png"));
		}
		return;
	}
	default:
		if (NightShotClock > 2.0f)
		{
			Quit(TEXT("done"));
		}
		return;
	}
}

const FSimHelpStep* ASimOsaVehicle::HelpTop() const
{
	return bAssist && Help.bShown && Help.Steps.Num() > 0 ? &Help.Steps[0] : nullptr;
}

void ASimOsaVehicle::CycleHelper(bool bWithWatch)
{
	USimWorldSubsystem* Sim = GetWorld() != nullptr ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr;
	if (Sim == nullptr || Sim->GetAssistLevel() == TEXT("exam"))
	{
		return;
	}
	const FString Now = Sim->GetAssistLevel();
	FString Next = USimWorldSubsystem::NextHelperLevel(Now);
	if (bWithWatch && Now == TEXT("guided"))
	{
		Next = TEXT("demonstrate");  // in the cabin the round goes on to watching the seat's NPC at work
	}
	Sim->SetAssistLevel(Next);
	USimWorldSubsystem::SetHelperPreference(Next);
	AssistLevel = Next;
	bAssist = Next != TEXT("unassisted");
	AssistClock = 0.0f;
	if (!bAssist)
	{
		Cabin->SetAdvisedControl(FString());
		Help = FSimSeatHelp();
	}
}

int32 ASimOsaVehicle::GetHelpTargetNumber() const
{
	const FSimHelpStep* Top = HelpTop();
	return Top != nullptr && (Top->Kind == TEXT("designate") || Top->Kind == TEXT("plot")) ? Top->Number : INDEX_NONE;
}

FString ASimOsaVehicle::GetHelpCallsign() const
{
	const FSimHelpStep* Top = HelpTop();
	return Top != nullptr && Top->Kind == TEXT("designate") ? Top->Callsign : FString();
}

// ---------------------------------------------------------------------------------------------- lessons

int32 ASimOsaVehicle::FindStation(const FString& Id) const
{
	for (int32 I = 0; I < Cabin->GetNumStations(); ++I)
	{
		if (Cabin->GetStationId(I) == Id)
		{
			return I;
		}
	}
	return INDEX_NONE;
}

FString ASimOsaVehicle::HandleLesson(APlayerController* Pc, USimWorldSubsystem* Sim, float DeltaSeconds)
{
	const FSimTutorialStep Step = Sim->GetTutorialStep();
	if (Pc != nullptr && !bMenuOpen)
	{
		// Enter: a reading step is read (always the same key, always shown on the card).
		if (Pc->WasInputKeyJustPressed(EKeys::Enter))
		{
			Sim->NoteTutorialContinue();
		}
		// L: the head onto what the step shows.
		if (Pc->WasInputKeyJustPressed(EKeys::L))
		{
			LookAtLessonTarget();
		}
	}
	// The step's control pulses in the cabin (while it waits too: the learner finds it ahead), or a tour step's control
	// or lamp; the ghost hand reaches for it from the lesson's seat when it is time.
	const bool bAction = Step.Phase == ESimTutorialPhase::Act || Step.Phase == ESimTutorialPhase::Wait;
	if (bAction && !Step.Control.IsEmpty())
	{
		Cabin->SetAdvisedControlAt(Step.Control, Step.Position);  // a control worked by its own buttons shows the one to press
	}
	else
	{
		Cabin->SetAdvisedControl(Step.Look);
	}
	RunLessonAutoplay(Sim, Step, DeltaSeconds);
	// The ghost hand is the last of the growing hints (with the card's "Press L"): a demonstration for a learner who
	// hasn't found the control in 25 s. From the start it would cover the very control and its label.
	const bool bAtSeat = bInCabin && (Step.Seat.IsEmpty() || StationId == Step.Seat);
	// A skipped step: it shows the instructor's move at once.
	return Step.Phase == ESimTutorialPhase::Act && !Step.Control.IsEmpty() && bAtSeat && (Step.ShownSeconds > 25.0f || Step.bInstructor)
		? Step.Control : FString();
}

void ASimOsaVehicle::LookAtLessonTarget()
{
	USimWorldSubsystem* Sim = GetWorld() != nullptr ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr;
	if (Sim == nullptr || !Sim->HasTutorial())
	{
		return;
	}
	const FSimTutorialStep Step = Sim->GetTutorialStep();
	const FString Target = !Step.Look.IsEmpty() ? Step.Look : Step.Control;
	if (Target.IsEmpty())
	{
		FeedbackText = TEXT("Nothing to look at in this step");
		FeedbackSecondsLeft = 2.0f;
		return;
	}
	// Out of the vehicle: a job's step leads him to its place over the ground, as its switch does from inside; for a
	// control inside he walks back in himself first: nothing carries him to his seat.
	if (IsOutside())
	{
		const simcore::ScenarioRunner* R = Sim->GetScenarioRunner();
		if (!Step.Place.IsEmpty() && R != nullptr && !IsLed())
		{
			if (Step.Away.IsEmpty())
			{
				FeedbackText = TEXT("You are there: left click works it (the mouse wheel picks which of its jobs)");
			}
			else if (GoBody(Sim, R->PlaceGoal(ToStdS(Step.Place))))
			{
				FeedbackText = FString::Printf(TEXT("To %s"), *Step.PlaceLabel);
			}
			FeedbackSecondsLeft = 3.0f;
			Sim->NoteTutorialEvent(TEXT("look"));
			return;
		}
		FeedbackText = TEXT("You are outside: climb back in to your seat first (F at the hatch)");
		FeedbackSecondsLeft = 3.0f;
		return;
	}
	// From the lesson's seat: into the cabin, or back to it (sitting down if he was up and walking).
	bWalking = false;
	const int32 Seat = Step.Seat.IsEmpty() ? INDEX_NONE : FindStation(Step.Seat);
	if (Seat != INDEX_NONE && Seat != Station)
	{
		Station = Seat;
		DraggedWheel = INDEX_NONE;
	}
	if (!bInCabin && !SetInCabin(true))
	{
		return;
	}
	FVector World;
	FVector Facing;
	FString Label;
	FVector Eye;
	FRotator View;
	FString SeatLabel;
	if (!Cabin->GetHighlightTarget(Target, World, Label, Facing) || !Cabin->GetStationView(Station, Eye, View, SeatLabel))
	{
		return;
	}
	// The eye and the target in the vehicle's frame (the cabin camera sits at Eye on the root). A control of this seat
	// beyond arm's reach: he gets up and steps in front of it (simcore/crew_body.hpp), 70 cm off its panel, his eye at
	// the seat's height (the compartment is too low to stand straight). From the seat the deputy commander's gyro panel
	// is nearly edge-on, 1.5 m off, and its switches hide one another.
	const FVector At = GetActorTransform().InverseTransformPosition(World);
	const int32 TargetItem = Cabin->FindItem(Target);
	// Out of reach, or behind him past the head's turn (the PU-12M driver's input board at his back, a metre off). What is
	// within a seated arm's reach he turns to on his seat, up to the seated turn: stood 70 cm off the Osa operator's 0096
	// door (147 degrees round, 0.8 m off), his own seat's back stood between him and its buttons.
	const double Round = FMath::Abs(FRotator::NormalizeAxis((At - Eye).Rotation().Yaw - View.Yaw));
	const bool bBehind = Round > ((At - Eye).Size() <= SeatedReachCm ? SeatedTurnDeg : 130.0);
	const bool bOwnFar = TargetItem != INDEX_NONE && Cabin->GetItemStation(TargetItem) == Cabin->GetStationId(Station) &&
		((At - Eye).Size() > 0.9 * CabinReachCm || bBehind);
	FVector Front = At + GetActorTransform().InverseTransformVectorNoScale(Facing).GetSafeNormal() * 70.0;
	Front.Z = Eye.Z;
	StandOffset = bOwnFar ? Front - Eye : FVector::ZeroVector;
	StandStation = bOwnFar ? Station : INDEX_NONE;
	const FRotator Want = (At - Eye - StandOffset).Rotation();
	const double Turn = bOwnFar ? 180.0 : SeatedTurnDeg;  // stood up in front of it, he turns as he likes
	LookYawDeg = FMath::Clamp(FRotator::NormalizeAxis(Want.Yaw - View.Yaw), -Turn, Turn);
	LookPitchDeg = FMath::Clamp(FRotator::NormalizeAxis(Want.Pitch - View.Pitch), -70.0, 60.0);
	ApplyStationView();
	Sim->NoteTutorialEvent(TEXT("look"));
}

void ASimOsaVehicle::RunLessonAutoplay(USimWorldSubsystem* Sim, const FSimTutorialStep& Step, float DeltaSeconds)
{
	if (!bAutoplayAsked)
	{
		bAutoplayAsked = true;
		FParse::Value(FCommandLine::Get(), TEXT("SimTutorialAutoplay="), AutoplayFolder);
		if (!AutoplayFolder.IsEmpty())
		{
			UE_LOG(LogSAM3D, Log, TEXT("Lesson autoplay: into %s"), *AutoplayFolder);
		}
	}
	if (AutoplayFolder.IsEmpty() || Step.Count == 0)
	{
		return;
	}
	if (Step.Number != AutoStep)
	{
		AutoStep = Step.Number;
		AutoClock = 0.0f;
		bAutoLooked = bAutoShot = bAutoUi = bAutoReachChecked = bAutoWatched = false;
		AutoClicks = 0;
	}
	AutoClock += DeltaSeconds;
	// Look where the step points, photograph the step as the learner sees it, then do it as he would.
	if (AutoClock > 0.5f && !bAutoLooked && bInCabin && (!Step.Look.IsEmpty() || !Step.Control.IsEmpty()))
	{
		LookAtLessonTarget();
		bAutoLooked = true;
		// A wheel worked against a display: the photograph shows what the learner sees holding it (the watch view).
		const int32 Wheel = Step.bWheel ? Cabin->FindItem(Step.Control) : INDEX_NONE;
		FVector Shown;
		FVector Facing;
		FString Label;
		const FString Watch = Wheel != INDEX_NONE ? Cabin->GetWheelWatch(Wheel) : FString();
		if (!Watch.IsEmpty() && Cabin->GetHighlightTarget(Watch, Shown, Label, Facing) && LookAnglesTo(Shown, LookYawDeg, LookPitchDeg))
		{
			ApplyStationView();
			bAutoWatched = true;
		}
	}
	if (bAutoWatched && AutoClock > 1.9f)
	{
		LookAtLessonTarget();  // back to the wheel, as letting it go does
		bAutoWatched = false;
	}
	const bool bReady = Step.Phase == ESimTutorialPhase::Read || Step.Phase == ESimTutorialPhase::Act || Step.Phase == ESimTutorialPhase::End;
	if (AutoClock > 1.5f && !bAutoShot && bReady)
	{
		const FString File = FPaths::Combine(AutoplayFolder, FString::Printf(TEXT("%02d_%s.png"), Step.Number, *Step.Id));
		FScreenshotRequest::RequestScreenshot(File, true, false);
		UE_LOG(LogSAM3D, Log, TEXT("Lesson autoplay: step %d/%d '%s' (%s) at t=%.0f s"), Step.Number, Step.Count, *Step.Title,
			*StaticEnum<ESimTutorialPhase>()->GetNameStringByValue(static_cast<int64>(Step.Phase)), Sim->GetSimTimeSeconds());
		bAutoShot = true;
	}
	if (Step.Phase == ESimTutorialPhase::End)
	{
		AutoEndClock = AutoEndClock < 0.0f ? 0.0f : AutoEndClock + DeltaSeconds;
		if (AutoEndClock > 4.0f)
		{
			UE_LOG(LogSAM3D, Log, TEXT("Lesson autoplay: done"));
			FGenericPlatformMisc::RequestExit(false);
			AutoplayFolder.Reset();
		}
		return;
	}
	// An order or a report: the crew menu opens first, as the learner opens it (the photograph shows the line marked).
	if (Step.Phase == ESimTutorialPhase::Act && !Step.Order.IsEmpty() && AutoClock > 0.8f && AutoClicks == 0 && !bMenuOpen && bInCabin)
	{
		OpenCrewMenu(Sim, true);
	}
	if (AutoClock < 2.2f)
	{
		return;
	}
	if (Step.Phase == ESimTutorialPhase::Read)
	{
		Sim->NoteTutorialContinue();
		AutoClock = -100.0f;  // until the next step comes up
		return;
	}
	if (Step.Phase == ESimTutorialPhase::Act && (Step.bWheel || !Step.Control.IsEmpty() || !Step.Order.IsEmpty()))
	{
		// Not where the control is worked: out to a job's place over the ground (from inside, the click below takes him),
		// or back in to his seat for a control inside (led by the ways: the autoplay doesn't climb by the keys). Once
		// there, the step is looked at and clicked afresh.
		if (!Step.Away.IsEmpty() && (Step.Place.IsEmpty() || IsOutside()))
		{
			const simcore::ScenarioRunner* R = Sim->GetScenarioRunner();
			if (!IsLed() && R != nullptr &&
				GoBody(Sim, Step.Place.IsEmpty() ? simcore::MoveGoal::Seat() : R->PlaceGoal(ToStdS(Step.Place))))
			{
				UE_LOG(LogSAM3D, Log, TEXT("Lesson autoplay: step %d '%s': led %s"), Step.Number, *Step.Title, *Step.Away);
			}
			AutoClock = 1.0f;
			AutoClicks = 0;
			bAutoLooked = bAutoReachChecked = false;
			return;
		}
		// As a person would: after L, the cross is on the step's control and in reach (the autoplay's own hand doesn't
		// need it, so it says so here). Outside, a job is worked at its place, not under the cross.
		if (!bAutoReachChecked && !Step.Control.IsEmpty() && !IsOutside())
		{
			bAutoReachChecked = true;
			const int32 Want = Cabin->FindItem(Step.Control);
			if (HoveredItem != Want)
			{
				UE_LOG(LogSAM3D, Warning, TEXT("Lesson autoplay: step %d '%s': after L the cross isn't on %s (on: %s)"), Step.Number, *Step.Title,
					*Step.Control, HoveredItem == INDEX_NONE ? TEXT("nothing in reach") : *Cabin->GetItemControl(HoveredItem));
			}
			else if (Cabin->HasButton(Want, Step.Position) && HoveredButton != Step.Position)
			{
				// A control worked by its own buttons: the cross must be on the one the step presses (ВКЛ., not ОТКЛ.).
				UE_LOG(LogSAM3D, Warning, TEXT("Lesson autoplay: step %d '%s': after L the cross is on %s but not its button for %d (on: %s)"),
					Step.Number, *Step.Title, *Step.Control, Step.Position, *Cabin->DescribeItemAt(HoveredItem, HoveredButton));
			}
			else
			{
				UE_LOG(LogSAM3D, Log, TEXT("Lesson autoplay: step %d: the cross is on %s"), Step.Number, *Cabin->DescribeItemAt(HoveredItem, HoveredButton));
			}
		}
		if (Step.bWheel)
		{
			// By hand: at most 15 degrees or 1.5 km a second, onto the mark.
			const double Err = Step.bWraps ? FMath::Fmod(Step.Target - Step.Value + 540.0, 360.0) - 180.0 : Step.Target - Step.Value;
			const double Rate = (Step.bWraps ? 15.0 : 1500.0) * DeltaSeconds;
			if (Sim->GetTutorialRefusal(Step.Control).IsEmpty())
			{
				Sim->PlayerTurnWheel(Step.Control, Step.Value + FMath::Clamp(Err, -Rate, Rate));
			}
			return;
		}
		if (!Step.Control.IsEmpty() && AutoClock > 2.2f + 0.8f * static_cast<float>(AutoClicks))
		{
			// A click on the item, the way the step's position lies (a selector steps one position a click).
			const int32 Item = Cabin->FindItem(Step.Control);
			if (Item != INDEX_NONE && Sim->GetTutorialRefusal(Step.Control).IsEmpty())
			{
				ShowFeedback(ClickOrGoOut(Item, Step.Position >= Step.CurrentPosition ? 1 : -1, Step.Position));  // its own button, if it has one
			}
			++AutoClicks;
			return;
		}
		if (!Step.Order.IsEmpty() && AutoClock > 2.2f + 1.5f * static_cast<float>(AutoClicks))
		{
			// The crew menu's line, as a learner picks it.
			bMenuOpen = false;
			if (Sim->GetTutorialMenuRefusal(Step.Order).IsEmpty())
			{
				FString Why;
				const bool bOk = Step.bReport ? Sim->PlayerSay(Step.Seat, Step.Order) : Sim->TryCrewOrder(Step.Order, Why);
				FeedbackText = FString::Printf(TEXT("%s %s%s"), Step.bReport ? TEXT("Report:") : TEXT("Order:"), *Step.OrderRu,
					bOk ? TEXT("") : *FString::Printf(TEXT("  (not now: %s)"), *Why));
				FeedbackSecondsLeft = 3.0f;
			}
			++AutoClicks;
		}
		return;
	}
	// The front end's own conditions (the basics): the views, the cabin, the seats, the keys, driving.
	if (bAutoUi)
	{
		return;
	}
	bAutoUi = true;
	for (const FString& C : Step.DoneWhen)
	{
		FString Head;
		FString Arg;
		if (!C.Split(TEXT(":"), &Head, &Arg))
		{
			Head = C;
		}
		if (Head == TEXT("view"))
		{
			Views->SetViewByKey(Arg);
		}
		else if (Head == TEXT("cabin"))
		{
			SetInCabin(true);
		}
		else if (Head == TEXT("seat"))
		{
			const int32 Seat = FindStation(Arg);
			if (Seat != INDEX_NONE)
			{
				Station = Seat;
				SetInCabin(true);
			}
		}
		else if (Head == TEXT("ui"))
		{
			if (Arg == TEXT("time_faster"))
			{
				Sim->SetTimeScale(2.0f);
			}
			else if (Arg == TEXT("time_normal"))
			{
				Sim->SetTimeScale(1.0f);
			}
			Sim->NoteTutorialEvent(Arg);
		}
		else if (Head == TEXT("plotted"))
		{
			// The plotter: ] then P, as the learner does.
			PickTarget(1);
			PlotPicked();
			bAutoUi = false;  // and again a little later if it didn't take (still writing the last), or to keep the board
			AutoClock = Step.DoneWhen.Contains(TEXT("designated")) ? -13.0f : 1.0f;  // fresh for the commander
		}
		else if (Head == TEXT("designated") && !Step.DoneWhen.Contains(TEXT("plotted")) && StationId != Sim->GetCommanderStation())
		{
			// The plotter waiting for the commander: the board kept fresh, the next target again every 15 s or so.
			PickTarget(1);
			PlotPicked();
			bAutoUi = false;
			AutoClock = -13.0f;
		}
		else if (Head == TEXT("moved"))
		{
			AutoThrottle = 1.0;
			bAutoBrake = false;
		}
		else if (Head == TEXT("input") && Arg == TEXT("vehicle_stopped"))
		{
			AutoThrottle = 0.0;
			bAutoBrake = true;
		}
	}
}

void ASimOsaVehicle::SetInstructorOpen(bool bOpen)
{
	bInstructorOpen = bOpen;
	bMenuOpen = false;
	InstructorFeedback.Reset();
}

void ASimOsaVehicle::HandleInstructor(APlayerController* Pc, USimWorldSubsystem* Sim)
{
	if (Pc == nullptr || Sim == nullptr || !Sim->CanInstruct())
	{
		bInstructorOpen = false;
		return;
	}
	if (Pc->WasInputKeyJustPressed(EKeys::Escape))
	{
		SetInstructorOpen(false);
		return;
	}
	const TArray<FSimInstructorTrack> Picture = Sim->GetInstructorPicture();
	int32 Pick = Picture.IndexOfByPredicate([this](const FSimInstructorTrack& T) { return T.Id == InstructorPick; });
	if (Pick == INDEX_NONE && Picture.Num() > 0)
	{
		Pick = 0;
	}
	if (Pc->WasInputKeyJustPressed(EKeys::Tab) && Picture.Num() > 0)
	{
		Pick = (Pick + 1) % Picture.Num();
	}
	InstructorPick = Pick != INDEX_NONE ? Picture[Pick].Id : FString();
	FString Why;
	const auto Give = [&](const TCHAR* Kind, double Value, const FString& Done)
	{
		if (InstructorPick.IsEmpty())
		{
			InstructorFeedback = TEXT("No target in the sky: N enters one");
			return;
		}
		InstructorFeedback = Sim->Instruct(InstructorPick, Kind, Value, Why) ? Done : FString::Printf(TEXT("%s: %s"), *InstructorPick, *Why);
	};
	if (Pc->WasInputKeyJustPressed(EKeys::N))
	{
		// A training drone 30 km out, on the bearing the hull faces, 1500 m up.
		const double Bearing = FMath::Fmod(GetActorRotation().Yaw + 360.0, 360.0);
		FString Id;
		InstructorFeedback = Sim->InstructorEnterDrone(Bearing, 30.0, 1500.0, Id, Why) ? FString::Printf(TEXT("%s enters the picture"), *Id) : Why;
		if (!Id.IsEmpty() && Why.IsEmpty())
		{
			InstructorPick = Id;
		}
		return;
	}
	if (Pick == INDEX_NONE)
	{
		return;
	}
	const FSimInstructorTrack& T = Picture[Pick];
	if (Pc->WasInputKeyJustPressed(EKeys::Left) || Pc->WasInputKeyJustPressed(EKeys::Right))
	{
		const double To = FMath::Fmod(T.HeadingDeg + (Pc->WasInputKeyJustPressed(EKeys::Left) ? -30.0 : 30.0) + 360.0, 360.0);
		Give(TEXT("turn"), To, FString::Printf(TEXT("%s: onto %03.0f degrees"), *T.Id, To));
	}
	if (Pc->WasInputKeyJustPressed(EKeys::Up) || Pc->WasInputKeyJustPressed(EKeys::Down))
	{
		const double Step = T.AglM < 400.0 ? 50.0 : 250.0;
		const double To = FMath::Clamp(T.AglM + (Pc->WasInputKeyJustPressed(EKeys::Up) ? Step : -Step), 10.0, 6000.0);
		Give(TEXT("height"), FMath::RoundToDouble(To / 10.0) * 10.0, FString::Printf(TEXT("%s: to %.0f m above the ground"), *T.Id, To));
	}
	if (Pc->WasInputKeyJustPressed(EKeys::Hyphen) || Pc->WasInputKeyJustPressed(EKeys::Equals))
	{
		const double To = T.SpeedMps + (Pc->WasInputKeyJustPressed(EKeys::Equals) ? 25.0 : -25.0);
		Give(TEXT("speed"), To, FString::Printf(TEXT("%s: %.0f m/s"), *T.Id, To));
	}
	if (Pc->WasInputKeyJustPressed(EKeys::E))
	{
		Give(TEXT("evade"), 0.0, FString::Printf(TEXT("%s manoeuvres"), *T.Id));
	}
	if (Pc->WasInputKeyJustPressed(EKeys::J))
	{
		Give(TEXT("jam"), T.bJamming ? 0.0 : 1.0, FString::Printf(TEXT("%s: jammer %s"), *T.Id, T.bJamming ? TEXT("off") : TEXT("on")));
	}
	if (Pc->WasInputKeyJustPressed(EKeys::R))
	{
		Give(TEXT("release"), 0.0, FString::Printf(TEXT("%s goes back to its route"), *T.Id));
	}
}

void ASimOsaVehicle::HandleCrew(APlayerController* Pc, USimWorldSubsystem* Sim, float DeltaSeconds)
{
	StationId = bInCabin ? Cabin->GetStationId(Station) : FString();
	bHoldingSeat = !StationId.IsEmpty() && !Sim->GetCrewSeatHolder(StationId).IsEmpty();
	if (Pc == nullptr || !bInCabin || StationId.IsEmpty())
	{
		Cabin->SetAdvisedControl(FString());
		bMenuOpen = false;
		return;
	}
	// T: take this seat (its NPC stops and its orders become yours), or give it back.
	if (Pc->WasInputKeyJustPressed(EKeys::T) && IsOutside())
	{
		FeedbackText = TEXT("Board before handing over your seat");
		FeedbackSecondsLeft = 3.f;
	}
	else if (Pc->WasInputKeyJustPressed(EKeys::T) && Sim->IsTutorialStrict())
	{
		FeedbackText = TEXT("The lesson keeps you in your seat");
		FeedbackSecondsLeft = 2.5f;
	}
	else if (Pc->WasInputKeyJustPressed(EKeys::T))
	{
		if (bHoldingSeat)
		{
			Sim->LeaveCrewSeat(StationId);
		}
		else
		{
			Sim->TakeCrewSeat(StationId, TEXT("Player"));
		}
		bHoldingSeat = !Sim->GetCrewSeatHolder(StationId).IsEmpty();
	}
	// H: the helper's level, round and round: off, hints, on, watch the crewman (docs/crew/14_HELPER.md). An exam
	// scenario keeps it off. The choice is kept for the next missions (the missions menu shows it).
	if (Pc->WasInputKeyJustPressed(EKeys::H) && Sim->GetAssistLevel() != TEXT("exam"))
	{
		CycleHelper(true);
		FeedbackText = TEXT("Helper: ") + USimWorldSubsystem::HelperLevelLabel(AssistLevel);
		FeedbackSecondsLeft = 2.5f;
	}
	// N (outside a lesson, where N is the lesson's): the helper makes its move for you, as the player's hand would.
	if (bAssist && !Sim->HasTutorial() && bHoldingSeat && Pc->WasInputKeyJustPressed(EKeys::N))
	{
		FString Why;
		Sim->DoHelpMove(StationId, Why);
		FeedbackText = TEXT("Helper: ") + Why;
		FeedbackSecondsLeft = 2.5f;
		AssistClock = 0.0f;
	}
	if (bAssist)
	{
		AssistClock -= DeltaSeconds;
		if (AssistClock <= 0.0f)
		{
			AssistClock = 0.5f;
			Help = Sim->GetHelp(StationId);
			// The move's control pulses in the cabin, a waiting one too (the player finds it ahead), as a lesson's does.
			const FSimHelpStep* Top = HelpTop();
			Cabin->SetAdvisedControlAt(Top != nullptr ? Top->Control : FString(), Top != nullptr ? Top->Position : INDEX_NONE);
		}
	}
	LastVerdict = Sim->GetLastMoveVerdict(StationId);
	// The voice paths (docs/crew/12_COMMUNICATIONS.md): J the headset on or off, K / Shift+K the box's selector round, Y a
	// ringing line or telephone answered (again: put down). Each goes through the seat's own control, like a click on it.
	if (Pc->WasInputKeyJustPressed(EKeys::J))
	{
		const FSimSeatComms Before = Sim->GetSeatComms(StationId);
		const bool bDone = Sim->ToggleHeadset(StationId);
		FeedbackText = !Before.bVoice || Before.BoxName.IsEmpty() ? FString(TEXT("No headset to plug in at this seat"))
					   : bDone ? FString(Before.bHeadset ? TEXT("Headset off: you hear only the cabin") : TEXT("Headset on, plugged into ") + Before.BoxName)
							   : FString(TEXT("Not now"));
		FeedbackSecondsLeft = 2.5f;
	}
	if (Pc->WasInputKeyJustPressed(EKeys::K))
	{
		const bool bBack = Pc->IsInputKeyDown(EKeys::LeftShift) || Pc->IsInputKeyDown(EKeys::RightShift);
		if (Sim->TurnBox(StationId, bBack ? -1 : 1))
		{
			const FSimSeatComms After = Sim->GetSeatComms(StationId);
			FeedbackText = FString::Printf(TEXT("%s on %s"), *After.BoxName, *After.Channel);
		}
		else
		{
			FeedbackText = TEXT("No box to turn at this seat");
		}
		FeedbackSecondsLeft = 2.0f;
	}
	if (Pc->WasInputKeyJustPressed(EKeys::Y))
	{
		FeedbackText = Sim->AnswerCall(StationId) ? FString(TEXT("Line answered")) : FString(TEXT("Nothing rings here"));
		FeedbackSecondsLeft = 2.0f;
	}
	// The quick replies (docs/crew/15_TALK.md section 5): U «Есть!», I «Выполнено!», P «Повторите!» (the last line said to
	// him is said again).
	const TPair<FKey, const TCHAR*> Replies[3] = {{AckKey, TEXT("ack")}, {DoneKey, TEXT("done")}, {SayAgainKey, TEXT("say_again")}};
	for (const TPair<FKey, const TCHAR*>& R : Replies)
	{
		if (!Pc->WasInputKeyJustPressed(R.Key))
		{
			continue;
		}
		const TCHAR* Said = R.Key == AckKey ? TEXT("Есть!") : R.Key == DoneKey ? TEXT("Выполнено!") : TEXT("Повторите!");
		FString Why;
		FeedbackText = Sim->PlayerReply(StationId, R.Value, Why) ? FString::Printf(TEXT("You: «%s»"), Said)
																  : FString::Printf(TEXT("«%s»: %s"), Said, *Why);
		FeedbackSecondsLeft = 2.5f;
	}
	// Caps Lock: the radial crew menu (docs/crew/15_TALK.md section 5). A tap opens it and another closes it; held, a
	// flick of the mouse out past the ring opens the sector it points at, and letting go says the line pointed at.
	if (Pc->WasInputKeyJustPressed(CrewMenuKey))
	{
		Sim->NoteTutorialEvent(TEXT("crew_menu"));
		if (bMenuOpen)
		{
			bMenuOpen = false;
		}
		else
		{
			OpenCrewMenu(Sim);
			MenuHeldSeconds = 0.0f;
		}
	}
	if (!bMenuOpen)
	{
		return;
	}
	MenuAdvised = AdvisedMenuLine(Sim);
	const TArray<FSimCrewMenuSlot> Ring = GetCrewMenuRing();
	MenuHover = MenuPlaceAt(MenuCursor, Ring.Num());
	static constexpr double OpenPx = 110.0;
	if (MenuLevel == 0 && MenuHover != INDEX_NONE && !Ring[MenuHover].bEmpty && MenuCursor.Size() > OpenPx)
	{
		PickMenuPlace(MenuHover, Sim);
		return;
	}
	if (MenuHeldSeconds >= 0.0f)
	{
		if (Pc->IsInputKeyDown(CrewMenuKey))
		{
			MenuHeldSeconds += DeltaSeconds;
		}
		else
		{
			const bool bFlicked = MenuHeldSeconds > 0.25f;  // a tap leaves the menu open for the keys or a click
			MenuHeldSeconds = -1.0f;
			if (bFlicked)
			{
				if (MenuHover != INDEX_NONE)
				{
					PickMenuPlace(MenuHover, Sim);
				}
				else
				{
					bMenuOpen = false;  // let go in the middle: nothing said
				}
				return;
			}
		}
	}
	if (Pc->WasInputKeyJustPressed(EKeys::Escape))
	{
		bMenuOpen = false;
		return;
	}
	if (Pc->WasInputKeyJustPressed(EKeys::BackSpace))
	{
		bMenuOpen = MenuLevel != 0;
		MenuLevel = 0;
		MenuGroup = INDEX_NONE;
		MenuPage = 0;
		MenuCursor = FVector2D::ZeroVector;
		return;
	}
	// Tab at the commander's seat: by subject, or seat first (whom, then what).
	if (Pc->WasInputKeyJustPressed(EKeys::Tab) && StationId == Sim->GetCommanderStation())
	{
		bMenuSeatFirst = !bMenuSeatFirst;
		MenuLevel = 0;
		MenuGroup = INDEX_NONE;
		MenuPage = 0;
		MenuCursor = FVector2D::ZeroVector;
		return;
	}
	// A group of more than eight lines (seat first): 9 or the wheel, the next eight.
	if (MenuLevel == 1 && (Pc->WasInputKeyJustPressed(EKeys::Nine) || Pc->WasInputKeyJustPressed(EKeys::MouseScrollDown) ||
							  Pc->WasInputKeyJustPressed(EKeys::MouseScrollUp)))
	{
		MenuPage = (MenuPage + 1) % GetCrewMenuPages();
	}
	// 0: the advised line at once (the lesson's, or the helper's pick).
	if (Pc->WasInputKeyJustPressed(EKeys::Zero) && !MenuAdvised.IsEmpty())
	{
		const int32 At = MenuEntries.IndexOfByPredicate([this](const FSimCrewMenuEntry& E) { return E.Id == MenuAdvised; });
		if (At != INDEX_NONE)
		{
			SayMenuEntry(At, Sim);
			return;
		}
	}
	// 1-8: the place, the first at the top and on clockwise, as the mouse points; or a click on the place pointed at.
	static const FKey Digits[8] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight};
	for (int32 I = 0; I < 8; ++I)
	{
		if (Pc->WasInputKeyJustPressed(Digits[I]))
		{
			PickMenuPlace(I, Sim);
			return;
		}
	}
	if (Pc->WasInputKeyJustPressed(EKeys::LeftMouseButton) && MenuHover != INDEX_NONE)
	{
		PickMenuPlace(MenuHover, Sim);
	}
}

void ASimOsaVehicle::OpenCrewMenu(USimWorldSubsystem* Sim, bool bAtAdvised)
{
	bMenuOpen = true;
	MenuEntries = Sim->GetCrewMenu(StationId);
	MenuSectors = Sim->GetCrewMenuSectors();
	MenuDoers = Sim->GetCrewMenuDoers();
	bMenuSeatFirst = bMenuSeatFirst && StationId == Sim->GetCommanderStation();
	MenuLevel = 0;
	MenuGroup = INDEX_NONE;
	MenuPage = 0;
	MenuCursor = FVector2D::ZeroVector;
	MenuHover = INDEX_NONE;
	MenuHeldSeconds = -1.0f;
	MenuAdvised = AdvisedMenuLine(Sim);
	if (!bAtAdvised || MenuAdvised.IsEmpty())
	{
		return;
	}
	const TArray<FSimCrewMenuGroup> Groups = MenuGroups();
	for (int32 G = 0; G < Groups.Num(); ++G)
	{
		const int32 K = MenuGroupLines(G).IndexOfByPredicate([this](int32 I) { return MenuEntries[I].Id == MenuAdvised; });
		if (K != INDEX_NONE)
		{
			MenuLevel = 1;
			MenuGroup = G;
			MenuPage = K / 8;
			return;
		}
	}
}

TArray<FSimCrewMenuGroup> ASimOsaVehicle::MenuGroups() const
{
	if (bMenuSeatFirst)
	{
		return MenuDoers;
	}
	// The crew data's sectors in their places; a line its layout misses goes to a sector "Other" after them.
	TArray<FSimCrewMenuGroup> Out = MenuSectors;
	for (const FSimCrewMenuEntry& E : MenuEntries)
	{
		while (E.Sector >= Out.Num())
		{
			Out.Add({TEXT("other"), TEXT("Прочее"), TEXT("Other")});
		}
	}
	return Out;
}

TArray<int32> ASimOsaVehicle::MenuGroupLines(int32 Group) const
{
	TArray<int32> Out;
	const TArray<FSimCrewMenuGroup> Groups = MenuGroups();
	if (!Groups.IsValidIndex(Group))
	{
		return Out;
	}
	for (int32 I = 0; I < MenuEntries.Num(); ++I)
	{
		if (bMenuSeatFirst ? MenuEntries[I].Doer == Groups[Group].Id : MenuEntries[I].Sector == Group)
		{
			Out.Add(I);
		}
	}
	return Out;
}

TArray<FSimCrewMenuSlot> ASimOsaVehicle::GetCrewMenuRing() const
{
	TArray<FSimCrewMenuSlot> Out;
	if (!bMenuOpen)
	{
		return Out;
	}
	const auto Advised = [this](int32 I) { return !MenuAdvised.IsEmpty() && MenuEntries[I].Id == MenuAdvised; };
	if (MenuLevel == 0)
	{
		const TArray<FSimCrewMenuGroup> Groups = MenuGroups();
		for (int32 G = 0; G < Groups.Num(); ++G)
		{
			const TArray<int32> Lines = MenuGroupLines(G);
			FSimCrewMenuSlot S;
			S.Ru = Groups[G].Ru;
			S.En = Groups[G].En;
			S.bEmpty = Lines.Num() == 0;
			S.bAdvised = Lines.ContainsByPredicate(Advised);
			Out.Add(S);
		}
		return Out;
	}
	const TArray<int32> Lines = MenuGroupLines(MenuGroup);
	for (int32 K = MenuPage * 8; K < FMath::Min(Lines.Num(), MenuPage * 8 + 8); ++K)
	{
		const FSimCrewMenuEntry& E = MenuEntries[Lines[K]];
		FSimCrewMenuSlot S;
		S.Ru = E.Ru;
		S.En = E.En;
		S.Reason = E.bAvailable ? FString() : E.Reason;
		S.bAdvised = Advised(Lines[K]);
		S.Entry = Lines[K];
		Out.Add(S);
	}
	return Out;
}

FString ASimOsaVehicle::GetCrewMenuTitle() const
{
	const TArray<FSimCrewMenuGroup> Groups = MenuGroups();
	if (MenuLevel == 1 && Groups.IsValidIndex(MenuGroup))
	{
		return FString::Printf(TEXT("%s (%s)"), *Groups[MenuGroup].Ru, *Groups[MenuGroup].En);
	}
	return bMenuSeatFirst ? FString(TEXT("Кому? (To whom?)")) : FString(TEXT("Команды и доклады (Orders and reports)"));
}

int32 ASimOsaVehicle::GetCrewMenuPages() const
{
	return MenuLevel == 1 ? FMath::Max(1, (MenuGroupLines(MenuGroup).Num() + 7) / 8) : 1;
}

int32 ASimOsaVehicle::MenuPlaceAt(const FVector2D& Cursor, int32 Places)
{
	// Out of the dead centre, the nearest of the eight directions: the first at the top, then clockwise (screen y down).
	if (Cursor.Size() < 28.0)
	{
		return INDEX_NONE;
	}
	const double Deg = FMath::RadiansToDegrees(FMath::Atan2(Cursor.X, -Cursor.Y));
	const int32 Place = (FMath::RoundToInt32(Deg / 45.0) + 8) % 8;
	return Place < Places ? Place : INDEX_NONE;
}

void ASimOsaVehicle::PickMenuPlace(int32 Place, USimWorldSubsystem* Sim)
{
	const TArray<FSimCrewMenuSlot> Ring = GetCrewMenuRing();
	if (!Ring.IsValidIndex(Place))
	{
		return;
	}
	if (MenuLevel == 1)
	{
		SayMenuEntry(Ring[Place].Entry, Sim);
		return;
	}
	if (Ring[Place].bEmpty)
	{
		FeedbackText = FString::Printf(TEXT("%s: nothing of yours to say there"), *Ring[Place].En);
		FeedbackSecondsLeft = 2.0f;
		return;
	}
	MenuLevel = 1;
	MenuGroup = Place;
	MenuPage = 0;
	MenuCursor = FVector2D::ZeroVector;
	MenuHover = INDEX_NONE;
	// The page holding the advised line, if this group has it.
	const int32 K = MenuGroupLines(Place).IndexOfByPredicate([this](int32 I) { return !MenuAdvised.IsEmpty() && MenuEntries[I].Id == MenuAdvised; });
	MenuPage = K != INDEX_NONE ? K / 8 : 0;
}

void ASimOsaVehicle::SayMenuEntry(int32 Entry, USimWorldSubsystem* Sim)
{
	if (!MenuEntries.IsValidIndex(Entry))
	{
		return;
	}
	const FSimCrewMenuEntry E = MenuEntries[Entry];
	// A lesson: only the line its step asks for.
	const FString Refusal = Sim->GetTutorialMenuRefusal(E.Id);
	if (!Refusal.IsEmpty())
	{
		FeedbackText = Refusal;
		FeedbackSecondsLeft = 3.0f;
		return;
	}
	FString Reason;
	const bool bOk = E.bOrder ? Sim->TryCrewOrder(E.Id, Reason) : Sim->PlayerSay(StationId, E.Id);
	const FString NotNow = FString::Printf(TEXT("  (not now: %s)"), Reason.IsEmpty() ? TEXT("can't") : *Reason);
	FeedbackText = FString::Printf(TEXT("%s %s%s"), E.bOrder ? TEXT("Order:") : TEXT("Report:"), *E.Ru, bOk ? TEXT("") : *NotNow);
	FeedbackSecondsLeft = 3.0f;
	bMenuOpen = false;
	// Track O, O3: «Я к командиру батареи»: he goes himself, led over the ground to where the battery commander gathers
	// his vehicle commanders (no teleport); there at the order's end, he gets his card.
	const simcore::ScenarioRunner* R = Sim->GetScenarioRunner();
	if (bOk && E.Id == TEXT("order_to_gathering") && R != nullptr && GoBody(Sim, R->PlaceGoal("gathering")))
	{
		FeedbackText = TEXT("Out to the battery commander for the combat order");
		FeedbackSecondsLeft = 4.0f;
	}
}

FString ASimOsaVehicle::AdvisedMenuLine(const USimWorldSubsystem* Sim) const
{
	if (Sim != nullptr && Sim->HasTutorial())
	{
		return Sim->GetTutorialStep().Order;
	}
	for (int32 I = 0; bAssist && Help.bShown && I < Help.Steps.Num(); ++I)
	{
		const FSimHelpStep& S = Help.Steps[I];
		if ((S.Kind == TEXT("order") || S.Kind == TEXT("report")) && S.Blocked.IsEmpty())
		{
			return S.Callout;
		}
	}
	return FString();
}

void ASimOsaVehicle::TakeMenuMouse(float& Dx, float& Dy)
{
	if (!bMenuOpen)
	{
		return;
	}
	// Screen axes: x right, y down (the mouse's y is up).
	MenuCursor += FVector2D(Dx, -Dy) * MenuPxPerMouseUnit;
	const double Max = 160.0;
	if (MenuCursor.Size() > Max)
	{
		MenuCursor = MenuCursor.GetSafeNormal() * Max;
	}
	Dx = Dy = 0.0f;
}

void ASimOsaVehicle::Drive(float DeltaSeconds, APlayerController* Pc)
{
	double Throttle = 0.0;
	double Steer = 0.0;
	bool bBrake = false;
	if (Pc != nullptr)
	{
		Throttle = (Pc->IsInputKeyDown(EKeys::W) ? 1.0 : 0.0) - (Pc->IsInputKeyDown(EKeys::S) ? 1.0 : 0.0);
		Steer = (Pc->IsInputKeyDown(EKeys::D) ? 1.0 : 0.0) - (Pc->IsInputKeyDown(EKeys::A) ? 1.0 : 0.0);
		bBrake = Pc->IsInputKeyDown(EKeys::SpaceBar);
	}
	// The lesson autoplay's feet (when no key is down): forward, under 0.4 of full speed, or braking to a halt.
	if (Throttle == 0.0 && AutoThrottle != 0.0 && FMath::Abs(SpeedMps) < 0.4 * MaxSpeedMps)
	{
		Throttle = AutoThrottle;
	}
	bBrake = bBrake || bAutoBrake;
	USimWorldSubsystem* Sim = GetWorld()->GetSubsystem<USimWorldSubsystem>();
	auto* Wheels = FindComponentByClass<USimFleetBody>();
	simcore::nav::DriveLimits Limits{MaxSpeedMps, AccelerationMps2, BrakingMps2, TurnRateDegPerS, 4.1, 1.7};
	if (Wheels && Wheels->HasSteering())
	{
		Limits.wheelbase_m = Wheels->BaseMetres();
		Limits.rear_offset_m = Wheels->RearOffsetMetres();
	}
	if (Sim && Sim->IsScenarioRunning())
	{
		auto* Runner = Sim->GetScenarioRunner();
		if (!Runner || Sim->IsMirrorOnly()) return;
		if (Sim->IsCampaign())
		{
			// The signed lane stays under battery control. A driver can creep along
			// it but cannot take over the formation's cross-country movement.
			const bool bFree=Pc && !bFieldOpen && !bMenuOpen && !bAtJournal && !bHeldMapOpen && !Sim->IsSimPaused();
			Runner->LaneInput(bFree && !bBrake ? Throttle : 0.);
			return;
		}
		if (Sim->IsBatteryLink() || Runner->Def().battery_drive_own) return;
		if (Sim->IsSimPaused()) { Runner->Drive({}, Limits); return; }
#if WITH_DEV_AUTOMATION_TESTS
		if (FApp::IsUnattended() && FParse::Param(FCommandLine::Get(), TEXT("SimDriveCheck")))
		{
			const double T = Runner->Time();
			Throttle = T < 1. ? 0. : T < 6. ? 1. : T < 12. ? -1. : 0.;
			Steer = T > 2. && T < 11. ? .55 : 0.;
			bBrake = T >= 12.;
			if (FMath::FloorToInt(T * 4.) != LastDriveLog)
			{
				LastDriveLog = FMath::FloorToInt(T * 4.);
				const FVector Front = Wheels ? Wheels->ReadFrontWheels() : FVector::ZeroVector;
				const auto P = Runner->UnitPosition();
				UE_LOG(LogSAM3D, Log, TEXT("DriveCheck t=%.3f east=%.3f north=%.3f heading=%.3f speed=%.3f left=%.4f right=%.4f roll=%.4f wheels=%d"),
					T, P.x, P.y, Runner->Def().unit_heading_deg, Runner->Driver().speed_mps,
					Front.X, Front.Y, Front.Z, Wheels ? Wheels->CountGroup(1) : 0);
			}
		}
#endif
		Runner->Drive({Throttle, Steer, bBrake}, Limits);
		SpeedMps = Runner->Driver().speed_mps;
		if (Wheels) Wheels->DriverSteer(Runner->Driver().steer_rad);
		return;
	}
	// A free preview has no runner. In this local frame yaw zero is +X.
	FVector P = GetActorLocation();
	double East = P.Y * .01, North = P.X * .01;
	PreviewDriver.Advance(East, North, HeadingDeg, FMath::Min(.1, double(DeltaSeconds)), {Throttle, Steer, bBrake}, Limits);
	SpeedMps = PreviewDriver.speed_mps;
	SetActorLocation(FVector(North * 100., East * 100., P.Z));
}

void ASimOsaVehicle::FollowGround()
{
	// Sit on the level's ground (USimWorldSubsystem::GroundAt, roadmap R5): a map's drawn triangles where the level has a
	// map actor, else the first static surface on a ground-only trace from 3 km over (Cesium's tiles have collision; a
	// trace that starts inside the ground never hits its surface, and the vehicle can begin under the real terrain).
	const USimWorldSubsystem* Sim = GetWorld() != nullptr ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr;
	FVector Ground, Normal;
	if (Sim != nullptr && Sim->GroundAt(GetActorLocation(), Ground, &Normal, this))
	{
		const FVector Forward=FRotator(0.,HeadingDeg,0.).Vector();
		const auto* Unit=Sim->GetScenarioRunner();
		if (Unit && Unit->LaneVehicle())
		{
			// Support the chassis across the break in slope with three axle
			// samples. Avoid pivoting the whole hull on the centre wheel.
			FVector Front,Rear;
			const FVector Reach=Forward*205.;
			if (Sim->GroundAt(GetActorLocation()+Reach,Front,nullptr,this) &&
				Sim->GroundAt(GetActorLocation()-Reach,Rear,nullptr,this))
			{
				const double Grade=(Front.Z-Rear.Z)/410.;
				const FVector Side=FVector::CrossProduct(FVector::UpVector,Forward);
				const double Cross=-FVector::DotProduct(Side,Normal)/FMath::Max(.1,Normal.Z);
				Normal=(FVector::UpVector-Forward*Grade-Side*Cross).GetSafeNormal();
				Ground.Z=FMath::Max(Ground.Z,(Front.Z+Rear.Z)*.5);
			}
		}
		const FRotator Pitch = FRotationMatrix::MakeFromXZ(Forward,Normal).Rotator();
		SetActorLocationAndRotation(Ground, Pitch);
	}
	else
	{
		SetActorRotation(FRotator(0.0, HeadingDeg, 0.0));
	}
}

void ASimOsaVehicle::UpdateSim(USimWorldSubsystem* Sim)
{
	const auto* Runner = Sim->GetScenarioRunner();
	if (!Runner) return;
	const bool bOrdered = Sim->IsCampaign() || Sim->IsBatteryLink() || Sim->IsMirrorOnly() || Runner->Def().battery_drive_own;
	FVector At = Sim->GetUnitLocation();
	const FVector Here = GetActorLocation();
	double Yaw = Sim->HeadingToYawDeg(At, Sim->GetUnitHeading());
	const double T = Runner->Time();
	if (bOrdered && LastDriveSample >= 0. && T > LastDriveSample && T > RoadPose.Time)
	{
		const double Signed = FVector::DotProduct(FVector(At.X-RoadPose.End.X, At.Y-RoadPose.End.Y, 0.), FRotator(0., Yaw, 0.).Vector());
		SpeedMps = FMath::Clamp(Signed * .01 / (T - LastDriveSample), -MaxSpeedMps, MaxSpeedMps);
	}
	RoadPose.Sample(At, Yaw, T, Sim->GetRenderTimeSeconds(), LastDriveSample < 0. || Sim->IsSimPaused() || Sim->IsMirrorOnly());
	LastDriveSample = T;
	if (FVector::DistSquared2D(At, Here) > 1.e-6 || FMath::Abs(FMath::FindDeltaAngleDegrees(HeadingDeg, Yaw)) > .001)
	{
		HeadingDeg = Yaw;
		SetActorLocation(FVector(At.X, At.Y, Here.Z));
		FollowGround();
	}
	if (!bOrdered) Sim->SetSimInput(StoppedInput, FMath::Abs(SpeedMps) < StoppedBelowMps);
}

void ASimOsaVehicle::ConfigureForScenario(USimWorldSubsystem* Sim)
{
	const void* Now = Sim->GetScenarioRunner();
	if (Now == ConfiguredFor)
	{
		return;
	}
	ClearFieldArt();
	bFieldOpen = bGroundFixed = false;
	FieldNotice.Reset();
	if (ConfiguredFor != nullptr)
	{
		// A battery link: the player moved to the other vehicle. Out of the cabin, the vehicle where that one stands, the
		// old one's parts gone (its cabin rebuilds from the new layout).
		SetInCabin(false);
		SpeedMps = 0.0;
		const FVector At = Sim->GetUnitLocation();
		HeadingDeg = Sim->HeadingToYawDeg(At, Sim->GetUnitHeading());
		SetActorLocation(At - FVector(0.0, 0.0, 300.0));
		FollowGround();
		// (renamed first: the next switch makes them again under the same names)
		if (OsaExterior)
		{
			TArray<USceneComponent*> Art;
			OsaExterior->GetChildrenComponents(true, Art);
			for (int32 I = Art.Num()-1; I >= 0; --I) if (IsValid(Art[I])) Art[I]->DestroyComponent();
			OsaExterior->DestroyComponent();
			OsaExterior = nullptr;
		}
		if (PostExterior != nullptr)
		{
			TArray<USceneComponent*> Art;
			PostExterior->GetChildrenComponents(true,Art);
			for (int32 I=Art.Num()-1; I>=0; --I) if (IsValid(Art[I])) Art[I]->DestroyComponent();
			PostExterior->Rename(*MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), TEXT("PostExteriorRemoved")).ToString());
			PostExterior->DestroyComponent();
			PostExterior = nullptr;
		}
		if (PostMast != nullptr)
		{
			PostMast->Rename(*MakeUniqueObjectName(this, USimPu12MastComponent::StaticClass(), TEXT("PostMastRemoved")).ToString());
			PostMast->DestroyComponent();
			PostMast = nullptr;
		}
		CrewHotkeys = DefaultCrewHotkeys();
		Station = 0;
		PickedTarget = INDEX_NONE;
		bMenuOpen = false;
		FeedbackText = FString::Printf(TEXT("In %s"), Sim->IsCommandPost() ? TEXT("the PU-12M") : TEXT("the Osa"));
		FeedbackSecondsLeft = 3.0f;
	}
	ConfiguredFor = Now;
	LastDriveSample = -1.;
	// The helper's level the scenario started with (the missions menu's choice, kept between missions).
	AssistLevel = Sim->GetAssistLevel();
	bAssist = AssistLevel == TEXT("guided") || AssistLevel == TEXT("hint") || AssistLevel == TEXT("demonstrate");
	AssistClock = 0.0f;
	Help = FSimSeatHelp();
	bIsPost = Sim->IsCommandPost();
	if (!bIsPost)
	{
		if (!FParse::Param(FCommandLine::Get(), TEXT("SimPannoniaLegacy")) &&
			FPaths::FileExists(FPaths::ProjectDir()/TEXT("../../build/placement/runtime/fleet_osa_9a33.motion")))
		{
			OsaExterior = NewObject<USceneComponent>(this);
			OsaExterior->SetupAttachment(Root);
			OsaExterior->ComponentTags.Add(TEXT("PlayerExterior"));
			OsaExterior->RegisterComponent();
			if (FSimBasicModels::Build(TEXT("osa_9a33"), OsaExterior) > 0) OsaExterior->SetVisibility(!bInCabin, true);
			else { OsaExterior->DestroyComponent(); OsaExterior = nullptr; }
		}
		for (UStaticMeshComponent* Box : {Hull.Get(), Turret.Get(), SearchAntenna.Get()})
		{
			if (Box != nullptr)
			{
				Box->SetVisibility(!bInCabin && !OsaExterior);
			}
		}
		Cabin->SetCabinHidden(false);
		return;
	}
	// The PU-12M: its traced exterior (tools/blender/pu12m_model.py, imported to /Game/SAM3D/Vehicles) and its mast
	// (USimPu12MastComponent) instead of the Osa's placeholder boxes; its origin is the middle of the wheelbase on the
	// ground, as the cabin layout's body frame (data/cabins/pu12m.json).
	for (UStaticMeshComponent* Box : {Hull.Get(), Turret.Get(), SearchAntenna.Get()})
	{
		if (Box != nullptr)
		{
			Box->SetVisibility(false);
		}
	}
	PostExterior = NewObject<UStaticMeshComponent>(this, TEXT("PostExterior"));
	PostExterior->SetupAttachment(Root);
	PostExterior->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PostExterior->RegisterComponent();
	const bool bFleet=FPaths::FileExists(FPaths::ProjectDir()/TEXT("../../build/placement/runtime/fleet_pu12m.mesh")) &&
		!FParse::Param(FCommandLine::Get(),TEXT("SimPannoniaLegacy")) && FSimBasicModels::Build(TEXT("pu12m"),PostExterior,nullptr)>0;
	if (!bFleet)
	{
		PostExterior->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/SAM3D/Vehicles/SM_PU12M.SM_PU12M"),nullptr,LOAD_NoWarn | LOAD_Quiet));
	}
	PostExterior->SetVisibility(!bInCabin,true);
	Cabin->SetCabinHidden(!bInCabin);
	PostMast = NewObject<USimPu12MastComponent>(this, TEXT("PostMast"));
	PostMast->SetupAttachment(Root);
	PostMast->RegisterComponent();
	// The crew's drills go through the crew menu (Caps Lock) here; the number keys pick launchers in the commander's seat.
	CrewHotkeys.Reset();
	UE_LOG(LogSAM3D, Log, TEXT("Vehicle: the PU-12M command post%s"), bFleet ? TEXT(" (fleet)") : TEXT(" (legacy)"));
}

namespace
{
	// Map pads are separate one-metre cube instances over the terrain sampled by the actor.
	// Keep the player frame and the simulation untouched. Only the two exterior roots follow the pad.
	FVector PostArtOffset(ASimMapActor* Map, const FTransform& Frame)
	{
		if (!Map) return FVector::ZeroVector;
		const auto* Pads = FindObjectFast<UInstancedStaticMeshComponent>(Map, FName(TEXT("Map_pad")));
		if (!Pads || !Pads->IsRegistered()) return FVector::ZeroVector;
		const FVector At = Frame.GetLocation();
		double Lift = 0.;
		for (int32 Index : Pads->GetInstancesOverlappingSphere(At, 75.f, true))
		{
			FTransform Pad;
			if (!Pads->GetInstanceTransform(Index, Pad, true)) continue;
			FVector Local = Pad.InverseTransformPosition(At);
			if (FMath::Abs(Local.X) > 50. || FMath::Abs(Local.Y) > 50.) continue;
			Local.Z = 50.;
			const double Rise = Pad.TransformPosition(Local).Z - At.Z;
			if (Rise > Lift && Rise <= 60.) Lift = Rise;
		}
		return Frame.InverseTransformVector(FVector(0.,0.,Lift));
	}
}

void ASimOsaVehicle::AnimateFromSim(const USimWorldSubsystem* Sim)
{
	if (bIsPost)
	{
		if (PostExterior && PostMast)
		{
			const FVector Offset = PostArtOffset(Sim->GetGroundMap(), GetActorTransform());
			if (!PostExterior->GetRelativeLocation().Equals(Offset, .01))
			{
				PostExterior->SetRelativeLocation(Offset);
				PostMast->SetRelativeLocation(Offset);
				UE_LOG(LogSAM3D, Verbose, TEXT("PU-12M visual ground offset %s"), *Offset.ToString());
			}
		}
		// The mast at the console's mast_up progress (the radio operator cranking it), the AB-1 out once it is set down.
		if (PostMast != nullptr)
		{
			PostMast->SetExtension(FMath::Max(0.f, Sim->GetPostMastExtension()));
			PostMast->SetGeneratorOut(Sim->IsPostGeneratorOut());
		}
		return;
	}
	// The wheel's azimuth is in the crew's frame (the gyro half-compass, engagement.hpp): as true azimuth from north,
	// minus the hull's true heading, it is the turret's yaw on the hull (relative, so the same in either mapping).
	const double AzimuthFromNorth = Sim->IndicatedToTrueAzimuth(Sim->GetWheelValue(TurretAzimuthWheel));
	TurretPivot->SetRelativeRotation(FRotator(0.0, AzimuthFromNorth - Sim->GetUnitHeading(), 0.0));
	// 1 = raised (upright), 0 = folded back 90 degrees for transport.
	const double Raised = Sim->GetSubsystemProgress(SearchAntennaSubsystem);
	// The search antenna turns on its own (33 rpm) once raised: with the EM layer, where its beam points (roadmap E3),
	// relative to the turret it stands on.
	double AntennaYaw = 0.0;
	double AntennaTrueAz = 0.0;
	if (Raised >= 1.0 && Sim->GetSearchAntennaAzimuth(AntennaTrueAz))
	{
		AntennaYaw = FRotator::NormalizeAxis(AntennaTrueAz - AzimuthFromNorth);
	}
	AntennaHinge->SetRelativeRotation(FRotator(-90.0 * (1.0 - Raised), AntennaYaw, 0.0));
	if (OsaExterior)
	{
		if (auto* Rig = FindComponentByClass<USimFleetBody>())
			Rig->CrewPose(AzimuthFromNorth - Sim->GetUnitHeading(), AntennaHinge->GetRelativeRotation());
	}
}

void ASimOsaVehicle::HandleHotkeys(APlayerController* Pc, USimWorldSubsystem* Sim)
{
	if (Pc == nullptr)
	{
		return;
	}
	if (Sim->IsTutorialStrict())
	{
		return;  // a lesson gives the orders itself
	}
	for (const FSimCrewHotkey& H : CrewHotkeys)
	{
		if (!Pc->WasInputKeyJustPressed(H.Key))
		{
			continue;
		}
		const bool bOk = Sim->OrderCrew(H.Crew, H.Procedure, H.bQueue);
		if (GEngine != nullptr)
		{
			GEngine->AddOnScreenDebugMessage(-1, 5.0f, bOk ? FColor::White : FColor::Red,
				FString::Printf(TEXT("Order: %s -> %s%s%s"), *H.Crew, *H.Procedure, H.bQueue ? TEXT(" (queued)") : TEXT(""),
					bOk ? TEXT("") : TEXT("  FAILED")));
		}
	}
}

// ---------------------------------------------------------------------------------------------- the command post

TArray<int32> ASimOsaVehicle::PickList() const
{
	const USimWorldSubsystem* Sim = GetWorld() ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr;
	if (Sim == nullptr || !bIsPost || StationId.IsEmpty())
	{
		return {};
	}
	if (StationId == Sim->GetCommanderStation())
	{
		return Sim->GetPostBoardNumbers();
	}
	// The plotter: what he heard on the air-picture net (the board's numbers). The tube is the commander's.
	return Sim->GetPostHeardNumbers();
}

void ASimOsaVehicle::PickTarget(int32 Direction)
{
	const TArray<int32> List = PickList();
	if (List.Num() == 0)
	{
		PickedTarget = INDEX_NONE;
		return;
	}
	const int32 At = List.IndexOfByKey(PickedTarget);
	const int32 Next = At == INDEX_NONE ? (Direction >= 0 ? 0 : List.Num() - 1) : (At + (Direction >= 0 ? 1 : -1) + List.Num()) % List.Num();
	PickedTarget = List[Next];
	if (USimWorldSubsystem* Sim = GetWorld() ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr)
	{
		Sim->NoteTutorialEvent(TEXT("pick"));  // a lesson's "pick it" step
	}
}

bool ASimOsaVehicle::DesignatePicked(int32 LauncherIndex)
{
	USimWorldSubsystem* Sim = GetWorld() ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr;
	if (Sim == nullptr || PickedTarget < 0)
	{
		return false;
	}
	const TArray<FSimLauncherStatus> Launchers = Sim->GetLauncherStatus();
	if (!Launchers.IsValidIndex(LauncherIndex))
	{
		return false;
	}
	const bool bOk = Sim->DesignateBatteryTarget(Launchers[LauncherIndex].Callsign, PickedTarget);
	FeedbackText = bOk ? FString::Printf(TEXT("Target %d to %s"), PickedTarget, *Launchers[LauncherIndex].Callsign)
		: FString::Printf(TEXT("Can't give %d to %s now (the net down, the launcher empty, or the number gone)"), PickedTarget,
			*Launchers[LauncherIndex].Callsign);
	FeedbackSecondsLeft = 3.0f;
	return bOk;
}

bool ASimOsaVehicle::PlotPicked()
{
	USimWorldSubsystem* Sim = GetWorld() ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr;
	if (Sim == nullptr || PickedTarget < 0)
	{
		return false;
	}
	const bool bOk = Sim->PlotPostTrack(PickedTarget);
	FeedbackText = bOk ? FString::Printf(TEXT("Plotting %02d"), PickedTarget)
		: TEXT("Not now: take the seat (T), and finish the last mark first");
	FeedbackSecondsLeft = 2.5f;
	return bOk;
}

void ASimOsaVehicle::HandlePost(APlayerController* Pc)
{
	const USimWorldSubsystem* Sim = GetWorld() ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr;
	if (Pc == nullptr || Sim == nullptr || !bInCabin || StationId.IsEmpty())
	{
		return;
	}
	if (!PickList().Contains(PickedTarget))
	{
		PickedTarget = INDEX_NONE;
	}
	if (StationId == Sim->GetCommanderStation())
	{
		// The commander picks a board number with [ ] and gives it to a launcher with 1-5. (The plotter picks his on the
		// board itself, with the mouse wheel: HandleBoard.)
		if (Pc->WasInputKeyJustPressed(EKeys::RightBracket))
		{
			PickTarget(1);
		}
		if (Pc->WasInputKeyJustPressed(EKeys::LeftBracket))
		{
			PickTarget(-1);
		}
		static const FKey Digits[5] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five};
		for (int32 I = 0; I < 5; ++I)
		{
			if (Pc->WasInputKeyJustPressed(Digits[I]))
			{
				DesignatePicked(I);
			}
		}
	}
}

void ASimOsaVehicle::HandleBoard(APlayerController* Pc, const FVector& Start, const FVector& Forward)
{
	// The plotter's hands on the plotting board: the cross on its glass, the mouse wheel turns through the numbers he
	// can write (the reports he heard), a click writes the picked one where the cross is.
	bOnBoard = false;
	USimWorldSubsystem* Sim = GetWorld() ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr;
	if (Pc == nullptr || Sim == nullptr || !bIsPost || StationId.IsEmpty() || StationId != Sim->GetPlotterStation() || Cabin == nullptr)
	{
		return;
	}
	FVector2D Uv;
	double DistanceCm = 0.0, East = 0.0, North = 0.0, Mpb = 0.0;
	if (!Sim->IsPostBoardOpen() || !Cabin->TraceBoard(Start, Start + Forward * StandingReachCm, Uv, DistanceCm, East, North, Mpb))
	{
		return;
	}
	// The latch on its frame wins (to fold the board).
	if (HoveredItem != INDEX_NONE && Cabin->GetItemControl(HoveredItem) == TEXT("map.board"))
	{
		return;
	}
	bOnBoard = true;
	HoveredItem = INDEX_NONE;
	Cabin->SetHighlightedItem(INDEX_NONE);
	HoverText.Empty();
	if (!PickList().Contains(PickedTarget))
	{
		PickedTarget = INDEX_NONE;
	}
	const int32 Notches = (Pc->WasInputKeyJustPressed(EKeys::MouseScrollUp) ? 1 : 0) - (Pc->WasInputKeyJustPressed(EKeys::MouseScrollDown) ? 1 : 0);
	if (Notches != 0)
	{
		PickTarget(Notches > 0 ? 1 : -1);
	}
	if (PickedTarget == INDEX_NONE && PickList().Num() > 0)
	{
		PickedTarget = PickList()[0];  // the oldest report waiting first
	}
	if (Pc->WasInputKeyJustPressed(EKeys::LeftMouseButton))
	{
		if (!IsHoldingSeat())
		{
			FeedbackText = TEXT("Take the seat first: T");
		}
		else if (PickedTarget < 0)
		{
			FeedbackText = TEXT("Nothing to write: listen for a report");
		}
		else
		{
			const float Miss = Sim->PlotPostAt(PickedTarget, East, North, Mpb);
			if (Miss >= 0.0f)
			{
				LastPlotMissCm = Miss;
				LastPlotTime = GetWorld()->GetTimeSeconds();
				FeedbackText = FString::Printf(TEXT("%d written (%.0f cm off)"), PickedTarget, Miss);
				PickedTarget = INDEX_NONE;
			}
			else
			{
				FeedbackText = TEXT("Not now: finish the last mark first");
			}
		}
		FeedbackSecondsLeft = 2.0f;
	}
}

// ---------------------------------------------------------------------------------------------- the radio journal

void ASimOsaVehicle::HandleJournalPage(APlayerController* Pc, const FVector& Start, const FVector& Forward)
{
	// The radiotelephonist's journal open on his table (simcore/radio_journal.hpp): a click on the page holds it before the
	// eyes. Everyone may read it; only its keeper writes.
	bOnJournal = false;
	double DistanceCm = 0.0;
	if (Pc == nullptr || !bIsPost || Cabin == nullptr || !Cabin->TraceDocument(Start, Start + Forward * StandingReachCm, TEXT("radio_journal"), DistanceCm))
	{
		return;
	}
	// A control nearer than the page (the pencil on it, a knob over it) wins.
	if (HoveredItem != INDEX_NONE && Cabin->GetItemControl(HoveredItem) != TEXT("journal.write"))
	{
		return;
	}
	bOnJournal = true;
	HoveredItem = INDEX_NONE;
	Cabin->SetHighlightedItem(INDEX_NONE);
	const USimWorldSubsystem* Sim = GetWorld() != nullptr ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr;
	const bool bKeeper = Sim != nullptr && !StationId.IsEmpty() && StationId == Sim->GetJournalKeeper();
	HoverText = bKeeper ? TEXT("Radio journal (журнал радиосвязи): click to write") : TEXT("Radio journal (журнал радиосвязи): click to read");
	if (Pc->WasInputKeyJustPressed(EKeys::LeftMouseButton))
	{
		OpenJournal();
	}
}

void ASimOsaVehicle::HandleWorkingMap(APlayerController* Pc, const FVector& Start, const FVector& Forward)
{
	// The PU-12M's table (track O, O2): the battery commander's working map folded on his desk. Any seat at the post may look
	// at it there; it goes with him, so while he is away the desk is bare (simcore's DocumentText gives nothing).
	bOnWorkingMap = false;
	double DistanceCm = 0.0;
	if (Pc == nullptr || !bIsPost || Cabin == nullptr ||
		!Cabin->TraceDocument(Start, Start + Forward * StandingReachCm, TEXT("working_map"), DistanceCm))
	{
		return;
	}
	const USimWorldSubsystem* Sim = GetWorld() != nullptr ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr;
	if (Sim == nullptr || Sim->GetDocumentLines(TEXT("working_map")).Num() == 0)
	{
		return;
	}
	if (HoveredItem != INDEX_NONE)
	{
		return;  // a control over the paper wins
	}
	bOnWorkingMap = true;
	Cabin->SetHighlightedItem(INDEX_NONE);
	HoverText = TEXT("Working map (рабочая карта): click to open");
	if (Pc->WasInputKeyJustPressed(EKeys::LeftMouseButton))
	{
		bWorkingMapRequested = true;
	}
}

bool ASimOsaVehicle::OpenJournal()
{
	// The page comes up before him (the HUD draws it, ASimCabinHUD::DrawJournal): the cabin's own copy is too small and too
	// dim to write on. The camera stays where he sits.
	USimWorldSubsystem* Sim = GetWorld() != nullptr ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr;
	if (Sim == nullptr)
	{
		return false;
	}
	bJournalWriter = !StationId.IsEmpty() && StationId == Sim->GetJournalKeeper() && IsHoldingSeat();
	if (bJournalWriter && !Sim->IsJournalDrafting() && !Sim->JournalBegin(StationId))
	{
		FeedbackText = TEXT("Nothing heard to write: the page is up to date");
		FeedbackSecondsLeft = 2.5f;
	}
	bAtJournal = true;
	return true;
}

void ASimOsaVehicle::CloseJournal()
{
	bAtJournal = false;
	bJournalWriter = false;
}

void ASimOsaVehicle::HandleJournal(APlayerController* Pc, USimWorldSubsystem* Sim)
{
	if (Pc == nullptr || Sim == nullptr)
	{
		return;
	}
	if (Pc->WasInputKeyJustPressed(EKeys::Escape) || Pc->WasInputKeyJustPressed(EKeys::RightMouseButton))
	{
		CloseJournal();
		return;
	}
	if (!bJournalWriter)
	{
		return;  // reading only
	}
	if (!Sim->IsJournalDrafting())
	{
		// Between lines: Enter or a click takes the next message he heard.
		if ((Pc->WasInputKeyJustPressed(EKeys::Enter) || Pc->WasInputKeyJustPressed(EKeys::LeftMouseButton)) && !Sim->JournalBegin(StationId))
		{
			FeedbackText = TEXT("Nothing heard to write");
			FeedbackSecondsLeft = 2.0f;
		}
		return;
	}
	static const FKey Digits[10] = {EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven,
		EKeys::Eight, EKeys::Nine};
	static const FKey Pad[10] = {EKeys::NumPadZero, EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour,
		EKeys::NumPadFive, EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine};
	for (int32 D = 0; D < 10; ++D)
	{
		if (Pc->WasInputKeyJustPressed(Digits[D]) || Pc->WasInputKeyJustPressed(Pad[D]))
		{
			Sim->JournalType(StationId, D);
		}
	}
	if (Pc->WasInputKeyJustPressed(EKeys::BackSpace))
	{
		Sim->JournalRub(StationId);
	}
	if (Pc->WasInputKeyJustPressed(EKeys::Tab))
	{
		Sim->JournalNextBox(StationId, Pc->IsInputKeyDown(EKeys::LeftShift) || Pc->IsInputKeyDown(EKeys::RightShift) ? -1 : 1);
	}
	const bool bLine = Pc->WasInputKeyJustPressed(EKeys::Enter);
	const bool bShort = Pc->WasInputKeyJustPressed(EKeys::S);
	if ((bLine || bShort) && Sim->JournalFinish(StationId, bShort))
	{
		Sim->JournalBegin(StationId);  // the next message he heard, if any, straight on the next line
	}
}

// ---------------------------------------------------------------------------------------------- the mission's menu

void ASimOsaVehicle::StartInSeat(const FString& SeatId)
{
	PendingSeat = SeatId;
}

bool ASimOsaVehicle::CanLeaveMission() const
{
	return GetWorld() != nullptr && GetWorld()->GetNetMode() == NM_Standalone;
}

void ASimOsaVehicle::SetMissionMenuOpen(bool bOpen)
{
	bMissionMenuOpen = bOpen;
	USimWorldSubsystem* Sim = GetWorld() != nullptr ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr;
	if (Sim != nullptr && CanLeaveMission())
	{
		Sim->SetSimPaused(bOpen);  // a networked game runs on for the others
	}
	if (Sim != nullptr && bOpen)
	{
		Sim->SetCampaignWaiting(false);  // Esc stops the campaign's wait
	}
	DraggedWheel = INDEX_NONE;
}

void ASimOsaVehicle::HandleMissionMenu(APlayerController* Pc)
{
	if (Pc == nullptr)
	{
		return;
	}
	if (Pc->WasInputKeyJustPressed(EKeys::Enter))
	{
		SetMissionMenuOpen(false);
		return;
	}
	if (Pc->WasInputKeyJustPressed(EKeys::Q))
	{
		FGenericPlatformMisc::RequestExit(false);
		return;
	}
	// H: the helper off, hints, on (kept for the next missions).
	if (Pc->WasInputKeyJustPressed(EKeys::H))
	{
		CycleHelper(false);
	}
	if (!CanLeaveMission())
	{
		return;
	}
	const FName Level(*UGameplayStatics::GetCurrentLevelName(this, true));
	USimWorldSubsystem* Sim = GetWorld() != nullptr ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr;
	if (Sim != nullptr && Sim->IsCampaign())
	{
		// The campaign (track O, O1): W waits until something reaches you; R goes back to the last save (the evening
		// briefing); M the menu (the campaign stays saved).
		if (Pc->WasInputKeyJustPressed(EKeys::W) && !Sim->IsScenarioFinished())
		{
			SetMissionMenuOpen(false);
			Sim->SetCampaignWaiting(true);
		}
		else if (Pc->WasInputKeyJustPressed(EKeys::R))
		{
			// The seat in its vehicle: a campaign played in the Osa (O3) keeps its "osa:" (GetCampaignSeat is the station alone).
			FString SavedLabel;
			FString SavedAdversary;
			FString SavedSeat;
			const bool bInOsa = Sim->ReadCampaignSave(SavedLabel, SavedAdversary, SavedSeat) && SavedSeat.StartsWith(TEXT("osa:"));
			const FString Options = FString::Printf(TEXT("SimWar=continue?SimSeat=%s%s"), bInOsa ? TEXT("osa:") : TEXT(""), *Sim->GetCampaignSeat());
			UE_LOG(LogSAM3D, Log, TEXT("Mission menu: the campaign from its last save (%s)"), *Options);
			UGameplayStatics::OpenLevel(this, Level, true, Options);
		}
		else if (Pc->WasInputKeyJustPressed(EKeys::M))
		{
			UGameplayStatics::OpenLevel(this, Level, true, TEXT("SimMenu"));
		}
		return;
	}
	if (Pc->WasInputKeyJustPressed(EKeys::R))
	{
		// The same mission from the start: the level's own options again (or the command line's scenario).
		const FString Options = FString::Join(GetWorld()->URL.Op, TEXT("?"));
		UE_LOG(LogSAM3D, Log, TEXT("Mission menu: restart (%s)"), *Options);
		UGameplayStatics::OpenLevel(this, Level, true, Options);
	}
	else if (Pc->WasInputKeyJustPressed(EKeys::M))
	{
		UE_LOG(LogSAM3D, Log, TEXT("Mission menu: to the missions"));
		UGameplayStatics::OpenLevel(this, Level, true, TEXT("SimMenu"));
	}
}

// ---------------------------------------------------------------------------------------------- cabin

bool ASimOsaVehicle::SetInCabin(bool bEnter)
{
	if (bEnter && Cabin->GetNumStations() == 0)
	{
		FeedbackText = TEXT("No cabin layout loaded");
		FeedbackSecondsLeft = 3.0f;
		return false;
	}
	bInCabin = bEnter;
	StandStation = INDEX_NONE;  // in or out, he sits down
	bWalking = false;
	Body = EBodyMode::Seat;
	bOutsideLook = false;
	Camera->SetActive(!bEnter);
	CabinCamera->SetActive(bEnter);
	// The placeholder hull's boxes enclose the cabin: from inside they would close the windows to Lumen's sky light
	// (a closed mesh is solid to its distance fields), so they are hidden while the camera is in the cabin.
	for (UStaticMeshComponent* Outside : {Hull.Get(), Turret.Get(), SearchAntenna.Get()})
	{
		if (Outside != nullptr)
		{
			Outside->SetVisibility(!bEnter && !bIsPost && !OsaExterior);
		}
	}
	if (OsaExterior) OsaExterior->SetVisibility(!bEnter, true);
	if (PostExterior != nullptr)
	{
		PostExterior->SetVisibility(!bEnter,true);
	}
	// The PU-12M's compartment is closed: from outside nothing of it shows, and its lining (thick, to keep Lumen's sky
	// out) would stand through the hull.
	Cabin->SetCabinHidden(bIsPost && !bEnter);
	SetDaylightShut(bIsPost && bEnter);
	DraggedWheel = INDEX_NONE;
	HoveredItem = INDEX_NONE;
	HoverText.Reset();
	Cabin->SetHighlightedItem(INDEX_NONE);
	if (bEnter)
	{
		Station = FMath::Clamp(Station, 0, Cabin->GetNumStations() - 1);
		ApplyStationView();
	}
	return true;
}

void ASimOsaVehicle::SetDaylightShut(bool bShut)
{
	// The PU-12M's hatches are shut and its windscreens' armoured covers closed (the squad leader and driver drawing): no
	// daylight reaches the compartment, only its lamps light it. Lumen still lets the sky light seep through the hull's
	// lining and paints the cream walls mauve, so while the camera is inside, the sky lights are put out. (The Osa's cabin
	// has windows: its daylight stays.)
	if (bShut)
	{
		for (TObjectIterator<USkyLightComponent> It; It; ++It)
		{
			USkyLightComponent* Sky = *It;
			if (Sky != nullptr && Sky->GetWorld() == GetWorld() && !ShutSkyLights.Contains(Sky))
			{
				ShutSkyLights.Add(Sky, Sky->Intensity);
				Sky->SetIntensity(0.0f);
			}
		}
		return;
	}
	for (const TPair<TWeakObjectPtr<USkyLightComponent>, float>& Shut : ShutSkyLights)
	{
		if (USkyLightComponent* Sky = Shut.Key.Get())
		{
			Sky->SetIntensity(Shut.Value);
		}
	}
	ShutSkyLights.Reset();
}

void ASimOsaVehicle::SetCabinViewOverride(FVector BodyLocationM, FRotator Rotation, float FovDeg)
{
	if (!bInCabin && !SetInCabin(true))
	{
		return;
	}
	bTouring = false;
	bViewOverride = true;
	// The layout's body frame (x right, y forward, z up, m) to the vehicle's (X forward, Y right, Z up, cm).
	OverrideLocation = FVector(BodyLocationM.Y, BodyLocationM.X, BodyLocationM.Z) * 100.0;
	OverrideRotation = Rotation;
	CabinCamera->SetFieldOfView(FovDeg);
	ApplyStationView();
}

void ASimOsaVehicle::ClearCabinViewOverride()
{
	bViewOverride = false;
	CabinCamera->SetFieldOfView(80.0f);
	ApplyStationView();
}

void ASimOsaVehicle::ApplyStationView()
{
	if (bViewOverride)
	{
		CabinCamera->SetRelativeLocationAndRotation(OverrideLocation, OverrideRotation);
		return;
	}
	if (Body == EBodyMode::Guided)
	{
		return;  // FollowGuide places the eye along the way
	}
	if (Body == EBodyMode::Hull || Body == EBodyMode::Ground)
	{
		const USimWorldSubsystem* Sim = GetWorld() != nullptr ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr;
		const simcore::BodyData* B = Sim != nullptr ? Sim->GetBodyData() : nullptr;
		const double Eye = B != nullptr ? 100.0 * B->dims.eye_frac * B->dims.stature_m : 161.0;
		CabinCamera->SetRelativeLocationAndRotation(OutFeet + FVector(0.0, 0.0, Eye), FRotator(BodyPitchDeg, BodyYawDeg, 0.0));
		return;
	}
	if (bWalking)
	{
		CabinCamera->SetRelativeLocationAndRotation(WalkEye, FRotator(WalkPitchDeg, WalkYawDeg, 0.0));
		return;
	}
	FVector Eye;
	FRotator View;
	if (Cabin->GetStationView(Station, Eye, View, StationLabel))
	{
		const FVector Stand = StandStation == Station ? StandOffset : FVector::ZeroVector;
		CabinCamera->SetRelativeLocationAndRotation(
			Eye + Stand, FRotator(FMath::Clamp(View.Pitch + LookPitchDeg, -85.0, 85.0), View.Yaw + LookYawDeg, 0.0));
	}
}

void ASimOsaVehicle::ShowFeedback(ESimPlayerActionResult Result)
{
	// Only physical refusals are shown: procedure mistakes go to the debrief, as in SAM Simulator.
	switch (Result)
	{
	case ESimPlayerActionResult::Blocked:
		FeedbackText = TEXT("Blocked: open its cover or lock first (keys turn one step at a time)");
		break;
	case ESimPlayerActionResult::NotYet:
		FeedbackText = TEXT("Not yet");
		break;
	case ESimPlayerActionResult::Invalid:
		FeedbackText = TEXT("Nothing happens");
		break;
	default:
		return;
	}
	FeedbackSecondsLeft = 2.0f;
}

void ASimOsaVehicle::HandleCabin(float DeltaSeconds, APlayerController* Pc)
{
	FeedbackSecondsLeft = FMath::Max(0.0f, FeedbackSecondsLeft - DeltaSeconds);
	if (Pc == nullptr)
	{
		return;
	}
	if (ShotDelayLeft >= 0.0f)
	{
		ShotDelayLeft -= DeltaSeconds;
		if (ShotDelayLeft < 0.0f)
		{
			StartCabinTour(3.0f);
		}
	}
	if (!bMenuOpen && Pc->WasInputKeyJustPressed(CabinKey))
	{
		if (bTouring)
		{
			StopCabinTour();
		}
		else if (IsOutside())
		{
			FeedbackText = TEXT("You are out of the vehicle: climb back in first (F at the hatch)");
			FeedbackSecondsLeft = 3.0f;
		}
		else
		{
			SetInCabin(!bInCabin);
		}
	}
	if (bTouring)
	{
		UpdateTour(DeltaSeconds);
		return;
	}
	if (!bInCabin)
	{
		bViewOverride = false;
		return;
	}
	if (bViewOverride)
	{
		ApplyStationView();
		return;
	}
	// Out of the vehicle, or led along a way: his feet and eyes are HandleOutside's.
	USimWorldSubsystem* BodySim = GetWorld() != nullptr ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr;
	if (IsOutside())
	{
		HandleOutside(DeltaSeconds, Pc, BodySim);
		return;
	}
	Body = bWalking ? EBodyMode::Cabin : EBodyMode::Seat;
	// The instructor's panel has Tab while open, the crew menu its keys.
	if (!bInstructorOpen && !bMenuOpen && Pc->WasInputKeyJustPressed(NextStationKey))
	{
		NextStation();
	}
	if (!bMenuOpen && Pc->WasInputKeyJustPressed(StandKey))
	{
		ToggleWalking();
	}
	// A spring lever (ВЛЕВО — ВПРАВО) is held only while its mouse button is: let go, it springs back.
	if (HeldLever != INDEX_NONE && (!AutoplayFolder.IsEmpty() || !Pc->IsInputKeyDown(HeldLeverKey)))
	{
		Cabin->LetGoItem(HeldLever);
		HeldLever = INDEX_NONE;
	}
	if (!bMenuOpen && Pc->WasInputKeyJustPressed(ClimbKey) && BodySim != nullptr)
	{
		Body = bWalking ? EBodyMode::Cabin : EBodyMode::Seat;
		Climb(BodySim);
		if (IsOutside())
		{
			return;
		}
	}
	if (bWalking)
	{
		// His feet: W A S D along where he looks, on the floor the cabin has.
		const double Fwd = (Pc->IsInputKeyDown(EKeys::W) ? 1.0 : 0.0) - (Pc->IsInputKeyDown(EKeys::S) ? 1.0 : 0.0);
		const double Side = (Pc->IsInputKeyDown(EKeys::D) ? 1.0 : 0.0) - (Pc->IsInputKeyDown(EKeys::A) ? 1.0 : 0.0);
		const FVector Move = FRotator(0.0, WalkYawDeg, 0.0).Vector() * Fwd + FRotator(0.0, WalkYawDeg + 90.0, 0.0).Vector() * Side;
		if (!Move.IsNearlyZero())
		{
			WalkEye = Cabin->WalkStep(WalkEye, WalkEye + Move.GetSafeNormal() * WalkSpeedCmPerS * DeltaSeconds);
		}
	}

	// Mouse: turns the dragged hand wheel, otherwise turns the head (the crew menu's cursor while it is open).
	float Dx = 0.0f;
	float Dy = 0.0f;
	Pc->GetInputMouseDelta(Dx, Dy);
	TakeMenuMouse(Dx, Dy);
	// A lesson playing itself (-SimTutorialAutoplay) takes no mouse: a hand on the desk would move its head and its wheels.
	const bool bAutoplaying = !AutoplayFolder.IsEmpty();
	if (bAutoplaying)
	{
		Dx = Dy = 0.0f;
	}
	if (DraggedWheel != INDEX_NONE && (bAutoplaying || !Pc->IsInputKeyDown(EKeys::LeftMouseButton)))
	{
		DraggedWheel = INDEX_NONE;
		bWatchReturn = bWheelWatch;  // let go: the head comes back to the wheel
		bWheelWatch = false;
	}
	const double Ease = 1.0 - FMath::Exp(-10.0 * static_cast<double>(DeltaSeconds));  // about a tenth of a second
	if (DraggedWheel != INDEX_NONE)
	{
		if (Dx != 0.0f && !Cabin->TurnWheel(DraggedWheel, Dx * WheelTurnsPerMouseUnit))
		{
			FeedbackText = WheelRefusal(DraggedWheel);
			FeedbackSecondsLeft = 2.0f;
		}
		// Eyes on the display the wheel is worked against (the range gate on the echo, the line on the target).
		if (bWheelWatch)
		{
			LookYawDeg += (WatchYawDeg - LookYawDeg) * Ease;
			LookPitchDeg += (WatchPitchDeg - LookPitchDeg) * Ease;
		}
	}
	else if (bWalking)
	{
		// On his feet he turns all the way round.
		WalkYawDeg = FRotator::NormalizeAxis(WalkYawDeg + Dx * CabinLookDegPerMouseUnit);
		WalkPitchDeg = FMath::Clamp(WalkPitchDeg + Dy * CabinLookDegPerMouseUnit, -80.0, 70.0);
	}
	else
	{
		// Head and shoulders turned in the seat: far enough round to see and reach the distribution cabinet behind the rear
		// seat (0096-9M2 is 139-158 degrees round from the operator's eye). Stood up at his own panel, he turns as he likes.
		const double Turn = StandStation == Station ? 180.0 : SeatedTurnDeg;
		LookYawDeg = FMath::Clamp(LookYawDeg + Dx * CabinLookDegPerMouseUnit, -Turn, Turn);
		LookPitchDeg = FMath::Clamp(LookPitchDeg + Dy * CabinLookDegPerMouseUnit, -70.0, 60.0);
		if (bWatchReturn && (Dx != 0.0f || Dy != 0.0f))
		{
			bWatchReturn = false;  // he looks round himself
		}
		if (bWatchReturn)
		{
			LookYawDeg += (ReturnYawDeg - LookYawDeg) * Ease;
			LookPitchDeg += (ReturnPitchDeg - LookPitchDeg) * Ease;
			bWatchReturn = FMath::Abs(ReturnYawDeg - LookYawDeg) + FMath::Abs(ReturnPitchDeg - LookPitchDeg) > 0.05;
		}
	}
	ApplyStationView();
	if (bMenuOpen)
	{
		// The crew menu has the clicks.
		HoveredItem = INDEX_NONE;
		Cabin->SetHighlightedItem(INDEX_NONE);
		HoverText.Reset();
		return;
	}

	// An arm's length for anything; further for this seat's own controls, which the crewman stands and steps to.
	const FVector Start = CabinCamera->GetComponentLocation();
	const FVector Forward = CabinCamera->GetForwardVector();
	// What the cross is on comes first, near or (his own) far; only then the small control it passes a hair from: a near
	// miss at arm's length must not take a click meant for the seat's own switch the cross is on further off.
	int32 Button = INDEX_NONE;
	int32 Reached = INDEX_NONE;
	for (const bool bNearMiss : {false, true})
	{
		Reached = Cabin->TracePick(Start, Start + Forward * CabinReachCm, bNearMiss, Button);
		if (Reached == INDEX_NONE && !StationId.IsEmpty())
		{
			const int32 Far = Cabin->TracePick(Start, Start + Forward * StandingReachCm, bNearMiss, Button);
			Reached = Far != INDEX_NONE && Cabin->GetItemStation(Far) == StationId ? Far : INDEX_NONE;
		}
		if (Reached != INDEX_NONE)
		{
			break;
		}
	}
	HoveredItem = DraggedWheel != INDEX_NONE ? DraggedWheel : Reached;
	HoveredButton = DraggedWheel != INDEX_NONE || Reached == INDEX_NONE ? INDEX_NONE : Button;
	Cabin->SetHighlightedItem(HoveredItem);
	HoverText = Cabin->DescribeItemAt(HoveredItem, HoveredButton);
	if (DraggedWheel == INDEX_NONE && AutoplayFolder.IsEmpty())
	{
		HandleBoard(Pc, Start, Forward);
		if (bOnBoard)
		{
			return;
		}
		HandleJournalPage(Pc, Start, Forward);
		if (bOnJournal)
		{
			return;
		}
		HandleWorkingMap(Pc, Start, Forward);
		if (bOnWorkingMap)
		{
			return;
		}
	}
	if (HoveredItem == INDEX_NONE)
	{
		return;
	}
	// A lesson that only lets the step's control work says why another won't move.
	USimWorldSubsystem* LessonSim = GetWorld() != nullptr ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr;
	FString Refusal = LessonSim != nullptr ? LessonSim->GetTutorialRefusal(Cabin->GetItemControl(HoveredItem)) : FString();
	// A wheel the equipment turns itself now (the tracking servo, the elevation search): hands off, and say why, on the
	// wheel itself for as long as it lasts (a lock can hold the antenna for minutes).
	if (Refusal.IsEmpty() && LessonSim != nullptr && Cabin->IsWheel(HoveredItem))
	{
		const FString Driven = LessonSim->GetWheelDriven(Cabin->GetItemControl(HoveredItem));
		if (!Driven.IsEmpty())
		{
			Refusal = TEXT("Hands off: ") + Driven;
			HoverText += TEXT("   ") + Refusal;
		}
	}
	auto Refuse = [this, &Refusal]()
	{
		FeedbackText = Refusal;
		FeedbackSecondsLeft = 3.0f;
	};
	if (bAutoplaying)
	{
		return;
	}
	if (Cabin->IsWheel(HoveredItem))
	{
		// A right click on a wheel works its lock (SAM Simulator's way, samsim_osa p22): the collar on АЗИМУТ's hub is
		// small and sits in the wheel, so a click aimed at it found the wheel (the owner's campaign, 2 Dec 2026).
		const int32 Lock = Cabin->GetItemGuard(HoveredItem);
		if (Lock != INDEX_NONE && Pc->WasInputKeyJustPressed(EKeys::RightMouseButton))
		{
			const FString LockRefusal = LessonSim != nullptr ? LessonSim->GetTutorialRefusal(Cabin->GetItemControl(Lock)) : FString();
			if (!LockRefusal.IsEmpty())
			{
				FeedbackText = LockRefusal;
				FeedbackSecondsLeft = 3.0f;
			}
			else
			{
				const bool bLocked = LessonSim != nullptr && LessonSim->GetScenarioRunner() != nullptr &&
									 LessonSim->GetScenarioRunner()->Console().panel.Get(TCHAR_TO_UTF8(*Cabin->GetItemControl(Lock))) < 1;
				ShowFeedback(ClickOrGoOut(Lock, bLocked ? 1 : -1));
			}
			return;
		}
		if (Pc->WasInputKeyJustPressed(EKeys::LeftMouseButton))
		{
			if (Refusal.IsEmpty())
			{
				DraggedWheel = HoveredItem;
				StartWheelWatch(HoveredItem);
			}
			else
			{
				Refuse();
			}
		}
		const double Notches = (Pc->WasInputKeyJustPressed(EKeys::MouseScrollUp) ? 1.0 : 0.0) -
							   (Pc->WasInputKeyJustPressed(EKeys::MouseScrollDown) ? 1.0 : 0.0);
		if (Notches != 0.0 && !Refusal.IsEmpty())
		{
			Refuse();
		}
		else if (Notches != 0.0 && !Cabin->TurnWheel(HoveredItem, Notches * WheelTurnsPerScrollNotch))
		{
			FeedbackText = WheelRefusal(HoveredItem);
			FeedbackSecondsLeft = 2.0f;
		}
		return;
	}
	const bool bLeft = Pc->WasInputKeyJustPressed(EKeys::LeftMouseButton);
	const bool bRight = Pc->WasInputKeyJustPressed(EKeys::RightMouseButton);
	if ((bLeft || bRight) && !Refusal.IsEmpty())
	{
		Refuse();
	}
	else if (bLeft || bRight)
	{
		const ESimPlayerActionResult Result = ClickOrGoOut(HoveredItem, bLeft ? 1 : -1, HoveredButton);
		ShowFeedback(Result);
		if (Cabin->IsSpringLever(HoveredItem) && Result != ESimPlayerActionResult::Blocked &&
			Result != ESimPlayerActionResult::NotYet && Result != ESimPlayerActionResult::Invalid)
		{
			HeldLever = HoveredItem;  // held while this button is down
			HeldLeverKey = bLeft ? EKeys::LeftMouseButton : EKeys::RightMouseButton;
		}
	}
}

FString ASimOsaVehicle::WheelRefusal(int32 Item) const
{
	// Simcore's reason (the servo has it, its lock, its stop), else the equipment's, else its lock.
	const USimWorldSubsystem* Sim = GetWorld() != nullptr ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr;
	const FString Why = Sim != nullptr ? Sim->GetWheelRefusal() : FString();
	if (!Why.IsEmpty())
	{
		return Why;
	}
	const FString Driven = Sim != nullptr && Cabin != nullptr ? Sim->GetWheelDriven(Cabin->GetItemControl(Item)) : FString();
	return Driven.IsEmpty() ? FString(TEXT("Locked: release the wheel lock first")) : TEXT("Hands off: ") + Driven;
}

bool ASimOsaVehicle::LookAnglesTo(const FVector& World, double& OutYawDeg, double& OutPitchDeg) const
{
	FVector Eye;
	FRotator View;
	FString Label;
	if (!Cabin->GetStationView(Station, Eye, View, Label))
	{
		return false;
	}
	const FVector Stand = StandStation == Station ? StandOffset : FVector::ZeroVector;
	const FRotator Want = (GetActorTransform().InverseTransformPosition(World) - Eye - Stand).Rotation();
	const double Turn = StandStation == Station ? 180.0 : SeatedTurnDeg;
	OutYawDeg = FMath::Clamp(FRotator::NormalizeAxis(Want.Yaw - View.Yaw), -Turn, Turn);
	OutPitchDeg = FMath::Clamp(FRotator::NormalizeAxis(Want.Pitch - View.Pitch), -70.0, 60.0);
	return true;
}

void ASimOsaVehicle::StartWheelWatch(int32 Item)
{
	bWheelWatch = false;
	bWatchReturn = false;
	const FString Display = Cabin->GetWheelWatch(Item);
	FVector World;
	FVector Facing;
	FString Label;
	if (Display.IsEmpty() || !Cabin->GetHighlightTarget(Display, World, Label, Facing) || !LookAnglesTo(World, WatchYawDeg, WatchPitchDeg))
	{
		return;
	}
	ReturnYawDeg = LookYawDeg;
	ReturnPitchDeg = LookPitchDeg;
	bWheelWatch = true;
}

void ASimOsaVehicle::ToggleWalking()
{
	if (bWalking)
	{
		const int32 Seat = Cabin->SeatNear(WalkEye, 60.0);
		if (Seat == INDEX_NONE)
		{
			FeedbackText = TEXT("No seat here: walk up to one, then X sits you down (Tab: back to a seat)");
			FeedbackSecondsLeft = 3.0f;
			return;
		}
		bWalking = false;
		Station = Seat;
		LookYawDeg = 0.0;
		LookPitchDeg = 0.0;
		ApplyStationView();
		FeedbackText = FString::Printf(TEXT("Sat down: %s%s"), *StationLabel, TEXT("   (T takes the seat over)"));
		FeedbackSecondsLeft = 3.0f;
		return;
	}
	FVector Eye;
	FVector SeatEye;
	FRotator View;
	FString Label;
	if (!Cabin->GetStandUpPoint(Station, Eye) || !Cabin->GetStationView(Station, SeatEye, View, Label))
	{
		FeedbackText = TEXT("No room to get up here");
		FeedbackSecondsLeft = 2.0f;
		return;
	}
	bWalking = true;
	StandStation = INDEX_NONE;
	DraggedWheel = INDEX_NONE;
	bWheelWatch = bWatchReturn = false;
	WalkEye = Eye;
	WalkYawDeg = FRotator::NormalizeAxis(View.Yaw + LookYawDeg);
	WalkPitchDeg = FMath::Clamp(View.Pitch + LookPitchDeg, -80.0, 70.0);
	ApplyStationView();
	FeedbackText = TEXT("On your feet: W A S D walk, X sits you down at a seat");
	FeedbackSecondsLeft = 3.0f;
}

void ASimOsaVehicle::NextStation()
{
	bWalking = false;
	Station = (Station + 1) % FMath::Max(1, Cabin->GetNumStations());
	LookYawDeg = 0.0;
	LookPitchDeg = 0.0;
	DraggedWheel = INDEX_NONE;
	if (bInCabin)
	{
		ApplyStationView();
	}
}

// ---------------------------------------------------------------------------------------------- cabin tour

void ASimOsaVehicle::StartCabinTour(float SecondsPerView)
{
	bTouring = true;
	TourSecondsPerView = FMath::Max(1.0f, SecondsPerView);
	TourViews.Reset();  // built once the cabin layout is loaded
	TourIndex = 0;
	TourClock = 0.0f;
	UE_LOG(LogSAM3D, Log, TEXT("Cabin tour: starting, %.0f s per view"), TourSecondsPerView);
}

void ASimOsaVehicle::StartCabinShots(const FString& Folder, float DelaySeconds)
{
	ShotFolder = Folder;
	ShotDelayLeft = FMath::Max(0.0f, DelaySeconds);
	ShotTaken = INDEX_NONE;
	UE_LOG(LogSAM3D, Log, TEXT("Cabin shots: into %s after %.0f s"), *Folder, ShotDelayLeft);
}

void ASimOsaVehicle::StopCabinTour()
{
	bTouring = false;
	CabinCamera->SetFieldOfView(80.0f);
	LookYawDeg = 0.0;
	LookPitchDeg = 0.0;
	UE_LOG(LogSAM3D, Log, TEXT("Cabin tour: stopped"));
}

void ASimOsaVehicle::UpdateTour(float DeltaSeconds)
{
	if (TourViews.IsEmpty())
	{
		const int32 Stations = Cabin->GetNumStations();
		if (Stations == 0)
		{
			return;  // no cabin yet
		}
		// Each seat as the operator sits, then a close-up of each instrument read from that seat.
		for (int32 S = 0; S < Stations; ++S)
		{
			FSimCabinTourView Seat;
			Seat.Station = S;
			FVector Eye;
			FRotator View;
			Cabin->GetStationView(S, Eye, View, Seat.Label);
			TourViews.Add(Seat);
			for (int32 D = 0; D < Cabin->GetNumDisplays(); ++D)
			{
				FSimCabinTourView Close;
				FString DisplayLabel;
				if (Cabin->GetDisplayView(D, Close.Station, Close.Target, DisplayLabel) && Close.Station == S)
				{
					Close.bLookAt = true;
					Close.Label = Seat.Label + TEXT(" - ") + DisplayLabel;
					TourViews.Add(Close);
				}
			}
			// -SimShotsAround: the seat's surroundings too, to look for parts running into each other.
			if (FParse::Param(FCommandLine::Get(), TEXT("SimShotsAround")))
			{
				static const struct { double Yaw, Pitch; const TCHAR* Name; } Around[] = {
					{-90.0, -10.0, TEXT("left")}, {90.0, -10.0, TEXT("right")}, {180.0, -5.0, TEXT("behind")},
					{0.0, -55.0, TEXT("down")}, {0.0, 40.0, TEXT("up")}};
				for (const auto& A : Around)
				{
					FSimCabinTourView Look = Seat;
					Look.YawDeg = A.Yaw;
					Look.PitchDeg = A.Pitch;
					Look.FovDeg = 100.0f;
					Look.Label = Seat.Label + TEXT(" - ") + A.Name;
					TourViews.Add(Look);
				}
			}
		}
		SetInCabin(true);
		TourIndex = 0;
		TourClock = 0.0f;
		ShowTourView();
		return;
	}
	TourClock += DeltaSeconds;
	if (!ShotFolder.IsEmpty() && ShotTaken != TourIndex && TourClock >= 0.75f * TourSecondsPerView)
	{
		// The picture late in the view: the lamps and the exposure have settled.
		FString Name = TourViews[TourIndex].Label.Replace(TEXT(" "), TEXT("_")).Replace(TEXT("/"), TEXT("_"));
		const FString File = FPaths::Combine(ShotFolder, FString::Printf(TEXT("%02d_%s.png"), TourIndex + 1, *Name));
		FScreenshotRequest::RequestScreenshot(File, FParse::Param(FCommandLine::Get(), TEXT("SimShotsUI")), false);  // -SimShotsUI: with the HUD
		UE_LOG(LogSAM3D, Log, TEXT("Cabin shot: %s"), *File);
		ShotTaken = TourIndex;
	}
	if (TourClock >= TourSecondsPerView)
	{
		TourClock = 0.0f;
		if (!ShotFolder.IsEmpty() && TourIndex + 1 >= TourViews.Num())
		{
			UE_LOG(LogSAM3D, Log, TEXT("Cabin shots: done"));
			FGenericPlatformMisc::RequestExit(false);
			return;
		}
		TourIndex = (TourIndex + 1) % TourViews.Num();
		ShowTourView();
	}
	ApplyStationView();
	HoverText = FString::Printf(TEXT("Cabin tour %d/%d: %s"), TourIndex + 1, TourViews.Num(), *TourViews[TourIndex].Label);
}

void ASimOsaVehicle::ShowTourView()
{
	const FSimCabinTourView& V = TourViews[TourIndex];
	Station = V.Station;
	LookYawDeg = 0.0;
	LookPitchDeg = 0.0;
	FVector Eye;
	FRotator View;
	if (Cabin->GetStationView(Station, Eye, View, StationLabel) && V.bLookAt)
	{
		const FRotator Want = (V.Target - Eye).Rotation();
		LookYawDeg = FRotator::NormalizeAxis(Want.Yaw - View.Yaw);
		LookPitchDeg = Want.Pitch - View.Pitch;
	}
	else
	{
		LookYawDeg = V.YawDeg;
		LookPitchDeg = V.PitchDeg;
	}
	CabinCamera->SetFieldOfView(V.bLookAt ? 40.0f : (V.FovDeg > 0.0f ? V.FovDeg : 80.0f));
	ApplyStationView();
	const USimWorldSubsystem* Sim = GetWorld() != nullptr ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr;
	UE_LOG(LogSAM3D, Log, TEXT("Cabin tour view %d/%d at t=%.0f s: %s"), TourIndex + 1, TourViews.Num(),
		Sim != nullptr ? Sim->GetSimTimeSeconds() : 0.0, *V.Label);
}

// ---------------------------------------------------------------------------------------------- out of the vehicle
// docs/crew/13_OUT_OF_THE_VEHICLE.md: through a hatch onto the roof, down a side by a wheel, over the ground, and back the
// same way. Every climb is simcore's leg (CrewMover), walked in first person; nothing is a teleport.

namespace
{
	// The eye above the feet standing upright (data/crew/body.json), and stooping in a compartment.
	double StandingEyeCm(const USimWorldSubsystem* Sim)
	{
		const simcore::BodyData* B = Sim != nullptr ? Sim->GetBodyData() : nullptr;
		const double Normal=B ? 100.0*B->dims.eye_frac*B->dims.stature_m : 161.0;
		if (B && Sim->GetScenarioRunner())
		{
			const auto& F=Sim->GetScenarioRunner()->Party();
			if (F.together && F.task==simcore::FieldAct::Rest && F.place==4)
			{
				const double Seated=100.*(.52+B->dims.SittingEye());
				return FMath::Lerp(Normal,Seated,FSimFieldPose::Settle(F.elapsed_s,300.));
			}
		}
		return Normal;
	}
}

FString ASimOsaVehicle::GetBodyText() const
{
	switch (Body)
	{
	case EBodyMode::Cabin: return TEXT("On your feet inside");
	case EBodyMode::Guided: return TEXT("On your way (X stop, F back)");
	case EBodyMode::Hull: return TEXT("On the roof");
	case EBodyMode::Ground: return TEXT("On the ground");
	default: return FString();
	}
}

double ASimOsaVehicle::GroundZ(const FVector& VehicleCm) const
{
	// The level's ground round the vehicle (USimWorldSubsystem::GroundAt, roadmap R5), in the vehicle's frame.
	const USimWorldSubsystem* Sim = GetWorld() != nullptr ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr;
	const FTransform T = GetActorTransform();
	const FVector At = T.TransformPosition(FVector(VehicleCm.X, VehicleCm.Y, 0.0));
	FVector Ground;
	if (Sim != nullptr && Sim->GroundAt(At, Ground, nullptr, this))
	{
		return T.InverseTransformPosition(Ground).Z;
	}
	return 0.0;  // the ground the vehicle stands on
}

void ASimOsaVehicle::SetOutsideLook(bool bOutside)
{
	if (bOutside == bOutsideLook)
	{
		return;
	}
	bOutsideLook = bOutside;
	// Outside, the hull is seen and the daylight is in; the closed compartment (the PU-12M's) is hidden as from the orbit
	// camera. Back in, as SetInCabin has it.
	for (UStaticMeshComponent* Outside : {Hull.Get(), Turret.Get(), SearchAntenna.Get()})
	{
		if (Outside != nullptr)
		{
			Outside->SetVisibility(bOutside && !bIsPost && !OsaExterior);
		}
	}
	if (OsaExterior) OsaExterior->SetVisibility(bOutside, true);
	if (PostExterior != nullptr)
	{
		PostExterior->SetVisibility(bOutside,true);
	}
	Cabin->SetCabinHidden(bIsPost && bOutside);
	SetDaylightShut(bIsPost && !bOutside);
	// Out of the vehicle his eyes adapt as the outside views' do (the world's exposure, the night's floor: roadmap R8,
	// docs/LIGHT.md section 8); the cabin's fixed exposure is for the closed compartment only.
	CabinCamera->PostProcessSettings.bOverride_AutoExposureMinBrightness = !bOutside;
	CabinCamera->PostProcessSettings.bOverride_AutoExposureMaxBrightness = !bOutside;
	CabinCamera->PostProcessSettings.bOverride_AutoExposureBias = !bOutside;
}

bool ASimOsaVehicle::GoBody(USimWorldSubsystem* Sim, const simcore::MoveGoal& Goal)
{
	const simcore::ScenarioRunner* R = Sim != nullptr ? Sim->GetScenarioRunner() : nullptr;
	if (R == nullptr || !R->HasVehicle())
	{
		FeedbackText = TEXT("This vehicle has no ways out yet (data/vehicles)");
		FeedbackSecondsLeft = 3.0f;
		return false;
	}
	if (!bHoldingSeat || StationId.IsEmpty())
	{
		FeedbackText = TEXT("Take the seat first (T): you go out as its crewman");
		FeedbackSecondsLeft = 3.0f;
		return false;
	}
	ReportBody(Sim);  // where he is now: the way starts there
	FString Why;
	if (!Sim->PlayerBodyGoTo(StationId, Goal, Why))
	{
		FeedbackText = Why.IsEmpty() ? FString(TEXT("No way there")) : Why;
		FeedbackSecondsLeft = 4.0f;
		return false;
	}
	StartGuide();
	return true;
}

void ASimOsaVehicle::StartGuide()
{
	bGroundFixed = false;
	Body = EBodyMode::Guided;
	bWalking = false;
	StandStation = INDEX_NONE;
	DraggedWheel = INDEX_NONE;
	bWheelWatch = bWatchReturn = false;
	BodyYawDeg = 0.0;  // led: the head's turn off the way he goes
	BodyPitchDeg = 0.0;
	HoverText.Reset();
	Cabin->SetHighlightedItem(INDEX_NONE);
}

void ASimOsaVehicle::Climb(USimWorldSubsystem* Sim)
{
	const simcore::ScenarioRunner* R = Sim != nullptr ? Sim->GetScenarioRunner() : nullptr;
	const simcore::VehicleDef* V = R != nullptr ? R->Vehicle() : nullptr;
	if (V == nullptr)
	{
		FeedbackText = TEXT("This vehicle has no ways out yet (data/vehicles)");
		FeedbackSecondsLeft = 3.0f;
		return;
	}
	const std::string Me = ToStdS(StationId);
	APlayerController* Pc = Cast<APlayerController>(GetController());
	if (Pc && (Pc->IsInputKeyDown(EKeys::LeftShift) || Pc->IsInputKeyDown(EKeys::RightShift)))
	{
		if (Body == EBodyMode::Ground || Body == EBodyMode::Hull)
		{
			if (GoBody(Sim, simcore::MoveGoal::Seat()))
			{
				Sim->GetScenarioRunner()->StandDown("Returning to the vehicle");
				PendingJob.Reset();
			}
			return;
		}
		if (Body == EBodyMode::Seat && Cabin->GetStationId(Station) == StationId)
		{
			for (const auto& Way : V->ways)
			{
				if (simcore::WayOnSide(Way, R->TrafficSide())) continue;
				GoBody(Sim, simcore::MoveGoal::OnGround(R->Pose().ToEnu(Way.bottom_m)));
				return;
			}
		}
	}
	auto Near2 = [](const simcore::Vec3& A, const simcore::Vec3& B) { return std::hypot(A.x - B.x, A.y - B.y); };
	switch (Body)
	{
	case EBodyMode::Seat:
	{
		if (Cabin->GetStationId(Station) != StationId)
		{
			FeedbackText = TEXT("Your own seat first (Tab): you go out as its crewman");
			FeedbackSecondsLeft = 3.0f;
			return;
		}
		for (const simcore::VehicleExit& E : V->exits)
		{
			for (const std::string& S : E.stations)
			{
				if (S == Me && !E.emergency)
				{
					if (GoBody(Sim, simcore::MoveGoal::OnHull(E.out_m)))
					{
						FeedbackText = FString::Printf(TEXT("Out by %s"), *ToFS(E.label));
						FeedbackSecondsLeft = 3.0f;
					}
					return;
				}
			}
		}
		return;
	}
	case EBodyMode::Cabin:
	{
		const simcore::Vec3 Feet = ToBodyM(WalkEye);
		const simcore::VehicleExit* Best = nullptr;
		double BestD = 0.9;
		for (const simcore::VehicleExit& E : V->exits)
		{
			const double D = Near2(Feet, E.under_m);
			if (!E.emergency && D < BestD)
			{
				BestD = D;
				Best = &E;
			}
		}
		if (Best == nullptr)
		{
			FeedbackText = TEXT("No hatch above you: stand under one (F climbs out)");
			FeedbackSecondsLeft = 3.0f;
			return;
		}
		GoBody(Sim, simcore::MoveGoal::OnHull(Best->out_m));
		return;
	}
	case EBodyMode::Hull:
	{
		const simcore::Vec3 Feet = ToBodyM(OutFeet);
		for (const simcore::VehicleWayDown& W : V->ways)
		{
			if (Near2(Feet, W.top_m) < 0.9)
			{
				// At a road nobody gets off on the traffic side (stroevoy_ustav_1993 art. 147, 154).
				if (simcore::WayOnSide(W, R->TrafficSide()))
				{
					FeedbackText = TEXT("Not down this side: the road's traffic is here. Down the other side");
					FeedbackSecondsLeft = 3.0f;
					return;
				}
				GoBody(Sim, simcore::MoveGoal::OnGround(R->Pose().ToEnu(W.bottom_m)));
				return;
			}
		}
		for (const simcore::VehicleExit& E : V->exits)
		{
			if (!E.to_ground && Near2(Feet, E.out_m) < 0.9)
			{
				GoBody(Sim, simcore::MoveGoal::InCabin(E.under_m));
				return;
			}
		}
		FeedbackText = TEXT("Walk to a hatch to climb in, or to the edge by a wheel to climb down");
		FeedbackSecondsLeft = 3.0f;
		return;
	}
	case EBodyMode::Ground:
	{
		const simcore::Vec3 Feet = ToBodyM(OutFeet);
		for (const simcore::VehicleWayDown& W : V->ways)
		{
			if (Near2(Feet, W.bottom_m) < 1.5)
			{
				if (simcore::WayOnSide(W, R->TrafficSide()))
				{
					FeedbackText = TEXT("Not up this side: the road's traffic is here. Up by a wheel on the other side");
					FeedbackSecondsLeft = 3.0f;
					return;
				}
				GoBody(Sim, simcore::MoveGoal::OnHull(W.top_m));
				return;
			}
		}
		FeedbackText = TEXT("Walk up to a wheel on the vehicle's side to climb up");
		FeedbackSecondsLeft = 3.0f;
		return;
	}
	default:
		return;
	}
}

bool ASimOsaVehicle::StopGuided(USimWorldSubsystem* Sim)
{
	const simcore::ScenarioRunner* R = Sim != nullptr ? Sim->GetScenarioRunner() : nullptr;
	const simcore::CrewMover* M = R != nullptr ? R->Mover(ToStdS(StationId)) : nullptr;
	if (M == nullptr)
	{
		return false;
	}
	const simcore::MoverView V = M->View(R->Pose());
	// Only on his feet on the ground: a climb out or in, a way down by the wheels, ends first.
	if (V.place != simcore::BodyPlace::Ground || (V.leg_active && V.leg != simcore::LegKind::GroundWalk))
	{
		FeedbackText = TEXT("Not now: you stop once you are on the ground (F turns you back)");
		FeedbackSecondsLeft = 3.0f;
		return false;
	}
	if (!Sim->GetScenarioRunner()->StopOnFoot(ToStdS(StationId))) return false;
	PendingJob.Reset();
	bGroundFixed = false;
	Body = EBodyMode::Ground;
	OutFeet = FromBodyM(V.feet_m);
	OutFeet.Z = GroundZ(OutFeet);
	BodyYawDeg = FRotator::NormalizeAxis(FMath::RadiansToDegrees(V.yaw_m) + BodyYawDeg);
	HoverText.Reset();
	ReportBody(Sim);  // he stands here: the way he was led is dropped
	FeedbackText = TEXT("You stopped: W A S D to walk, F by a wheel climbs up");
	FeedbackSecondsLeft = 3.0f;
	return true;
}

void ASimOsaVehicle::FollowGuide(USimWorldSubsystem* Sim, float DeltaSeconds)
{
	const simcore::ScenarioRunner* R = Sim != nullptr ? Sim->GetScenarioRunner() : nullptr;
	const simcore::CrewMover* M = R != nullptr ? R->Mover(ToStdS(StationId)) : nullptr;
	if (M == nullptr)
	{
		Body = EBodyMode::Seat;
		return;
	}
	Sim->StepPlayerBody(StationId, DeltaSeconds);  // a client leads his own walk
	const simcore::MoverView V = M->View(R->Pose());
	SetOutsideLook(!V.inside);
	const double Stand = StandingEyeCm(Sim);
	const simcore::CabinLayout* Layout = Sim->GetCabinLayout();
	const double Stoop = Layout != nullptr && Layout->stand_eye_m > 0.0 ? 100.0 * Layout->stand_eye_m : 100.0 * V.feet_m.z + 0.83 * Stand;
	FVector Eye = FromBodyM(V.feet_m);
	if (V.place == simcore::BodyPlace::Ground) Eye.Z = GroundZ(Eye);
	if (V.place == simcore::BodyPlace::Hatch)
	{
		// Out of the hatch he straightens up: from the compartment's stoop to his full height over the roof.
		const double In = V.leg == simcore::LegKind::ClimbIn ? V.leg_progress : 1.0 - V.leg_progress;
		Eye.Z = FMath::Lerp(Eye.Z + Stand, Stoop, FMath::Clamp(In, 0.0, 1.0));
	}
	else if (V.inside)
	{
		Eye.Z = Stoop;
	}
	else
	{
		Eye.Z += Stand;
	}
	CabinCamera->SetRelativeLocationAndRotation(Eye, FRotator(BodyPitchDeg, FMath::RadiansToDegrees(V.yaw_m) + BodyYawDeg, 0.0));
	const bool bCanStop = V.place == simcore::BodyPlace::Ground && V.leg == simcore::LegKind::GroundWalk;
	const FString Progress = V.leg_progress > 0. ? FString::Printf(TEXT("  %d%%"), FMath::RoundToInt(V.leg_progress * 100.)) : FString();
	HoverText = FString::Printf(TEXT("%s%s   %s"), *ToFS(simcore::ToString(V.leg)), *Progress,
		bCanStop ? TEXT("X stop   F board") : TEXT("F return to seat"));
	if (M->Moving())
	{
		return;
	}
	// Arrived: he is where the way ended.
	const double Yaw = FRotator::NormalizeAxis(FMath::RadiansToDegrees(V.yaw_m) + BodyYawDeg);
	HoverText.Reset();
	switch (V.place)
	{
	case simcore::BodyPlace::Hull:
	case simcore::BodyPlace::Ground:
		Body = V.place == simcore::BodyPlace::Hull ? EBodyMode::Hull : EBodyMode::Ground;
		OutFeet = FromBodyM(V.feet_m);
		if (Body == EBodyMode::Ground)
		{
			OutFeet.Z = GroundZ(OutFeet);
		}
		BodyYawDeg = Yaw;
		if (Body == EBodyMode::Ground && R->Party().Active() && R->Party().leader == ToStdS(StationId))
		{
			BodyYawDeg = FMath::RadiansToDegrees(R->Pose().ToBodyYaw(R->Party().site.frame.heading_rad))
				+ (R->Party().place == 4 ? 127. : R->Party().place == 3 ? 72. :
					R->Party().place == 1 && R->Party().site.Roof() ? 42. : 90.);
			BodyPitchDeg = R->Party().place >= 2 ? -6. : -20.;
		}
		FeedbackText = Body == EBodyMode::Hull ? TEXT("On the roof: W A S D, F at a hatch or by a wheel") : TEXT("On the ground: W A S D, Shift runs, F by a wheel climbs up");
		FeedbackSecondsLeft = 3.0f;
		break;
	case simcore::BodyPlace::Cabin:
		Body = EBodyMode::Cabin;
		bWalking = true;
		WalkEye = FromBodyM(V.feet_m);
		WalkEye.Z = Stoop;
		WalkYawDeg = Yaw;
		WalkPitchDeg = BodyPitchDeg;
		SetOutsideLook(false);
		FeedbackText = TEXT("Inside: X sits you down at a seat");
		FeedbackSecondsLeft = 3.0f;
		break;
	default:
	{
		Body = EBodyMode::Seat;
		bWalking = false;
		const int32 Mine = FindStation(StationId);
		Station = Mine != INDEX_NONE ? Mine : Station;
		LookYawDeg = LookPitchDeg = 0.0;
		SetOutsideLook(false);
		break;
	}
	}
	BodyPitchDeg = Body == EBodyMode::Cabin ? 0.0 : BodyPitchDeg;
	ApplyStationView();
	// A job he was walked out to: worked now that he is there.
	if (!PendingJob.IsEmpty())
	{
		const int32 Item = Cabin->FindItem(PendingJob);
		if (V.place == simcore::BodyPlace::Ground && Item != INDEX_NONE)
		{
			ShowFeedback(Cabin->ClickItemAt(Item, PendingJobDirection, PendingJobPosition));
		}
		PendingJob.Reset();
	}
}

void ASimOsaVehicle::ReportBody(USimWorldSubsystem* Sim)
{
	const simcore::ScenarioRunner* R = Sim != nullptr ? Sim->GetScenarioRunner() : nullptr;
	if (R == nullptr || !R->HasVehicle() || !bHoldingSeat || StationId.IsEmpty() || Body == EBodyMode::Guided)
	{
		return;
	}
	simcore::BodyPlace Place = simcore::BodyPlace::Seated;
	simcore::Vec3 Feet;
	double YawDeg = 0.0;
	switch (Body)
	{
	case EBodyMode::Cabin:
	{
		Place = simcore::BodyPlace::Cabin;
		Feet = ToBodyM(WalkEye);
		const simcore::VehicleSeat* Seat = R->Vehicle()->Seat(ToStdS(StationId));
		Feet.z = Seat != nullptr ? Seat->stand_m.z : 0.6;
		YawDeg = WalkYawDeg;
		break;
	}
	case EBodyMode::Hull:
	case EBodyMode::Ground:
		Place = Body == EBodyMode::Hull ? simcore::BodyPlace::Hull : simcore::BodyPlace::Ground;
		Feet = ToBodyM(OutFeet);
		YawDeg = BodyYawDeg;
		break;
	default:
		break;
	}
	Sim->ReportPlayerBody(StationId, Place, Feet, FMath::DegreesToRadians(YawDeg));
}

ESimPlayerActionResult ASimOsaVehicle::ClickOrGoOut(int32 Item, int32 Direction, int32 Position)
{
	USimWorldSubsystem* Sim = GetWorld() != nullptr ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr;
	const simcore::ScenarioRunner* R = Sim != nullptr ? Sim->GetScenarioRunner() : nullptr;
	const FString Control = Cabin->GetItemControl(Item);
	if (R != nullptr && R->HasVehicle() && bHoldingSeat && !Control.IsEmpty() && (Body == EBodyMode::Seat || Body == EBodyMode::Cabin))
	{
		const std::string Place = R->JobPlace(ToStdS(Control));
		const simcore::ControlDef* Def = R->Console().panel.Find(ToStdS(Control));
		if (!Place.empty() && Def != nullptr && ToFS(Def->station) == StationId)
		{
			// The case of a job done outside (the AB-1, the aiming circle, a line's far end): he takes it out to where it is
			// worked (a line's cable paid out on the way, at its pace).
			PendingJob = Control;
			PendingJobDirection = Direction;
			PendingJobPosition = Position;
			const simcore::VehiclePlace* P = R->Vehicle()->Place(Place);
			const int32 Line = simcore::LinePlace(Place);
			if (GoBody(Sim, R->PlaceGoal(Place)))
			{
				const FString Where = P != nullptr ? ToFS(P->label) : Line != 0 ? FString::Printf(TEXT("the far end of line %d, paying the cable out"), Line) : ToFS(Place);
				FeedbackText = FString::Printf(TEXT("Out to %s"), *Where);
				FeedbackSecondsLeft = 4.0f;
				return ESimPlayerActionResult::Sent;
			}
			PendingJob.Reset();
			return ESimPlayerActionResult::Blocked;
		}
	}
	return Cabin->ClickItemAt(Item, Direction, Position);
}

void ASimOsaVehicle::UpdateJobMarkers(USimWorldSubsystem* Sim)
{
	const simcore::ScenarioRunner* R = Sim != nullptr ? Sim->GetScenarioRunner() : nullptr;
	const simcore::VehicleDef* V = R != nullptr ? R->Vehicle() : nullptr;
	if (V == nullptr)
	{
		return;
	}
	// The job's object on the ground while it is set up there (the AB-1 set, the aiming circle on its tripod); a stake
	// marks the spot otherwise. Engine basic shapes until real models exist.
	for (const simcore::VehicleJob& J : V->jobs)
	{
		const FString Id = ToFS(J.place);
		const simcore::VehiclePlace* P = V->Place(J.place);
		if (P == nullptr)
		{
			continue;
		}
		TObjectPtr<UStaticMeshComponent>* Found = JobMarkers.Find(Id);
		if (Found == nullptr)
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetupAttachment(Root);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->RegisterComponent();
			Found = &JobMarkers.Add(Id, C);
		}
		UStaticMeshComponent* C = Found->Get();
		const bool bSet = R->Console().panel.Get(J.control) >= 1;
		const bool bBox = J.place == "ab1";
		const TCHAR* Shape = bSet && bBox ? TEXT("/Engine/BasicShapes/Cube.Cube") : TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Shape);
		if (C->GetStaticMesh() != Mesh)
		{
			C->SetStaticMesh(Mesh);
		}
		const FVector Size = bSet ? (bBox ? FVector(0.6, 0.45, 0.55) : FVector(0.12, 0.12, 1.3)) : FVector(0.04, 0.04, 0.5);
		FVector At = FromBodyM(P->face_m);
		At.Z = GroundZ(At) + 50.0 * Size.Z;
		C->SetRelativeLocation(At);
		C->SetRelativeScale3D(Size);
		C->SetVisibility(!bInCabin || IsOutside() || !bIsPost);
	}
}

void ASimOsaVehicle::HandleOutside(float DeltaSeconds, APlayerController* Pc, USimWorldSubsystem* Sim)
{
	if (Body == EBodyMode::Guided)
	{
		float Dx = 0.0f;
		float Dy = 0.0f;
		Pc->GetInputMouseDelta(Dx, Dy);
		TakeMenuMouse(Dx, Dy);
		BodyYawDeg = FMath::Clamp(BodyYawDeg + Dx * CabinLookDegPerMouseUnit, -120.0, 120.0);
		BodyPitchDeg = FMath::Clamp(BodyPitchDeg + Dy * CabinLookDegPerMouseUnit, -70.0, 60.0);
		// Led along a way he can still change his mind: X stops him where he is, F turns him back to his seat (the
		// owner's campaign, 3 Dec 2026: led off to the battery commander's for half an hour with no way back).
		if (!bMenuOpen && Pc->WasInputKeyJustPressed(StandKey) && StopGuided(Sim))
		{
			return;
		}
		if (!bMenuOpen && Pc->WasInputKeyJustPressed(ClimbKey) && Sim != nullptr)
		{
			if (GoBody(Sim, simcore::MoveGoal::Seat()))
			{
				if (Sim->GetScenarioRunner()) Sim->GetScenarioRunner()->StandDown("Returning to the vehicle");
				PendingJob.Reset();
				FeedbackText = TEXT("Back to your seat");
				FeedbackSecondsLeft = 3.0f;
			}
		}
		FollowGuide(Sim, DeltaSeconds);
		return;
	}
	const simcore::ScenarioRunner* R = Sim != nullptr ? Sim->GetScenarioRunner() : nullptr;
	const simcore::VehicleDef* V = R != nullptr ? R->Vehicle() : nullptr;
	if (V == nullptr)
	{
		return;
	}
	SetOutsideLook(true);
	float Dx = 0.0f;
	float Dy = 0.0f;
	Pc->GetInputMouseDelta(Dx, Dy);
	TakeMenuMouse(Dx, Dy);
	BodyYawDeg = FRotator::NormalizeAxis(BodyYawDeg + Dx * CabinLookDegPerMouseUnit);
	BodyPitchDeg = FMath::Clamp(BodyPitchDeg + Dy * CabinLookDegPerMouseUnit, -80.0, 70.0);
	// His feet: W A S D along where he looks.
	const double Fwd = (Pc->IsInputKeyDown(EKeys::W) ? 1.0 : 0.0) - (Pc->IsInputKeyDown(EKeys::S) ? 1.0 : 0.0);
	const double Side = (Pc->IsInputKeyDown(EKeys::D) ? 1.0 : 0.0) - (Pc->IsInputKeyDown(EKeys::A) ? 1.0 : 0.0);
	const FVector Move = (FRotator(0.0, BodyYawDeg, 0.0).Vector() * Fwd + FRotator(0.0, BodyYawDeg + 90.0, 0.0).Vector() * Side).GetSafeNormal2D();
	const simcore::GaitDef& Gait = R->Walking().gait;
	if (!Move.IsNearlyZero())
	{
		if (Body == EBodyMode::Hull)
		{
			// On the roof's walkable part only: not past its edges, not onto the antenna unit or the mast; along an edge he
			// slides.
			const double Step = 100.0 * Gait.hull_mps * DeltaSeconds;
			auto Ok = [V](const FVector& P) { return V->OnHull(P.Y / 100.0, P.X / 100.0); };
			const FVector To = OutFeet + Move * Step;
			if (Ok(To))
			{
				OutFeet = To;
			}
			else if (Ok(FVector(To.X, OutFeet.Y, OutFeet.Z)))
			{
				OutFeet.X = To.X;
			}
			else if (Ok(FVector(OutFeet.X, To.Y, OutFeet.Z)))
			{
				OutFeet.Y = To.Y;
			}
			OutFeet.Z = 100.0 * V->hull_top_m;
		}
		else
		{
			// Over the ground at the drill's pace, slowed up a slope (Tobler) and in a wood, never into the hull.
			const double Ahead = (GroundZ(OutFeet + Move * 25.0) - GroundZ(OutFeet)) / 25.0;
			const simcore::Vec3 Enu = R->Pose().ToEnu(ToBodyM(OutFeet));
			double Mps = simcore::GroundSpeed(Gait, nullptr, R->MapGround(), Enu.x, Enu.y, 0.0, 1.0, Pc->IsInputKeyDown(RunKey));
			Mps = std::fabs(Ahead) > Gait.steepest ? 0.0 : Mps * simcore::ToblerFactor(Ahead);
			const FVector To = OutFeet + Move * (100.0 * Mps * DeltaSeconds);
			const simcore::Vec3 B = ToBodyM(To);
			const simcore::PlanRect& F = V->footprint;
			const bool bUnder = B.x > F.x0 - 0.3 && B.x < F.x1 + 0.3 && B.y > F.y0 - 0.3 && B.y < F.y1 + 0.3;
			const auto& Site = R->Party().site;
			if (!bUnder && R->LocalPositions().farm.Walk(Enu,R->Pose().ToEnu(B)) && (!Site.marked || Site.Walkable(Site.frame.ToBody(Enu),Site.frame.ToBody(R->Pose().ToEnu(B)))))
			{
				OutFeet = To;
			}
			OutFeet.Z = GroundZ(OutFeet);
		}
	}
	CabinCamera->SetRelativeLocationAndRotation(OutFeet + FVector(0.0, 0.0, StandingEyeCm(Sim)), FRotator(BodyPitchDeg, BodyYawDeg, 0.0));
	if (Body==EBodyMode::Ground && !bMenuOpen && bHoldingSeat && !bFieldOpen)
	{
		const auto AtFarm=R->Pose().ToEnu(ToBodyM(OutFeet));
		const auto Prompt=R->FarmPrompt(AtFarm,ToStdS(StationId));
		if (!Prompt.empty())
		{
			HoveredJob.Reset();
			HoverText=ToFS(Prompt);
			if (Pc->WasInputKeyJustPressed(ClimbKey))
			{
				ReportBody(Sim);
				FeedbackText=ToFS(Sim->GetScenarioRunner()->UseFarm(ToStdS(StationId)));
				FeedbackSecondsLeft=3.f;
			}
			return;
		}
	}
	if (!bMenuOpen && Pc->WasInputKeyJustPressed(ClimbKey))
	{
		Climb(Sim);
		return;
	}
	// What F does here, and a job of his seat in front of him (left click works it, right click steps it back).
	HoverText.Reset();
	HoveredJob.Reset();
	const simcore::Vec3 Feet = ToBodyM(OutFeet);
	const FVector Look = FRotator(BodyPitchDeg, BodyYawDeg, 0.0).Vector();
	const FVector EyeAt = OutFeet + FVector(0.0, 0.0, StandingEyeCm(Sim));
	// The jobs of his seat at the place he looks at, within 3 m: the first not yet done (else the last), or the one the
	// mouse wheel picked.
	TArray<const simcore::VehicleJob*> Here;
	for (const simcore::VehicleJob& J : V->jobs)
	{
		const simcore::VehiclePlace* P = V->Place(J.place);
		if (P == nullptr || ToFS(J.station) != StationId || Body != EBodyMode::Ground)
		{
			continue;
		}
		FVector Obj = FromBodyM(P->face_m);
		Obj.Z = GroundZ(Obj) + 50.0;
		const FVector To = Obj - EyeAt;
		if (To.Size() < 300.0 && FVector::DotProduct(To.GetSafeNormal(), Look) > 0.85 && (Here.Num() == 0 || Here[0]->place == J.place))
		{
			Here.Add(&J);
		}
	}
	if (Here.Num() == 0)
	{
		JobPick = -1;
	}
	else
	{
		if (Here.Num() > 1 && (Pc->WasInputKeyJustPressed(EKeys::MouseScrollUp) || Pc->WasInputKeyJustPressed(EKeys::MouseScrollDown)))
		{
			JobPick = (FMath::Max(JobPick, 0) + 1) % Here.Num();
		}
		int32 Pick = JobPick >= 0 && JobPick < Here.Num() ? JobPick : Here.Num() - 1;
		if (JobPick < 0)
		{
			for (int32 I = Here.Num() - 1; I >= 0; --I)
			{
				if (R->Console().panel.Get(Here[I]->control) == 0)
				{
					Pick = I;
				}
			}
		}
		HoveredJob = ToFS(Here[Pick]->control);
		const simcore::ControlDef* Def = R->Console().panel.Find(Here[Pick]->control);
		HoverText = FString::Printf(TEXT("%s   (left click%s)"), Def != nullptr ? *ToFS(Def->label) : *HoveredJob,
			Here.Num() > 1 ? TEXT("; wheel: the next job here") : TEXT(""));
	}
	if (HoverText.IsEmpty())
	{
		for (const simcore::VehicleWayDown& W : V->ways)
		{
			const simcore::Vec3& At = Body == EBodyMode::Hull ? W.top_m : W.bottom_m;
			if (std::hypot(Feet.x - At.x, Feet.y - At.y) < (Body == EBodyMode::Hull ? 0.9 : 1.5))
			{
				HoverText = simcore::WayOnSide(W, R->TrafficSide()) ? TEXT("Traffic side   Use the opposite wheel") :
					FString::Printf(TEXT("F climb %s   %s"), Body == EBodyMode::Hull ? TEXT("down") : TEXT("up"), *ToFS(W.label));
				break;
			}
		}
		if (Body == EBodyMode::Hull && HoverText.IsEmpty())
		{
			for (const simcore::VehicleExit& E : V->exits)
			{
				if (!E.to_ground && std::hypot(Feet.x - E.out_m.x, Feet.y - E.out_m.y) < 0.9)
				{
					HoverText = FString::Printf(TEXT("F climb in   %s"), *ToFS(E.label));
					break;
				}
			}
		}
		if (HoverText.IsEmpty())
		{
			HoverText = Body == EBodyMode::Hull ? TEXT("Walk to a wheel or hatch   Shift+F board") :
				FString::Printf(TEXT("Shift+F board   %.0f m to vehicle"), Feet.HorizontalLength());
		}
	}
	if (!HoveredJob.IsEmpty())
	{
		const int32 Item = Cabin->FindItem(HoveredJob);
		const bool bLeft = Pc->WasInputKeyJustPressed(EKeys::LeftMouseButton);
		const bool bRight = Pc->WasInputKeyJustPressed(EKeys::RightMouseButton);
		if (Item != INDEX_NONE && (bLeft || bRight))
		{
			ReportBody(Sim);  // simcore checks he is at the place
			ShowFeedback(Cabin->ClickItem(Item, bLeft ? 1 : -1));
		}
	}
}
