#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SimWorldSubsystem.h"
#include "SimScenarioDirector.generated.h"

class ACesium3DTileset;
class ASimEntityActor;
class ASimOsaVehicle;

/** When the missions menu (ASimMissionMenuHUD) shows instead of the director's ScenarioFile. */
UENUM(BlueprintType)
enum class ESimMissionMenu : uint8
{
	/** Never: play ScenarioFile (or the command line's). */
	Never,
	/** In a standalone game (the packaged game, -game), not in the editor's Play. */
	StandaloneGame,
	/** Always, the editor's Play too. */
	Always
};

/**
 * Drop one of these into a level and press Play.
 *
 * With ScenarioFile set (the default), it loads that scenario (data/scenarios/...), moves the Cesium
 * georeference origin onto the scenario's origin, samples terrain heights from TerrainTileset for the
 * simulation, spawns and possesses the player's vehicle at the unit's position, spawns a proxy actor for
 * every target and missile, and prints the debrief on screen as it happens.
 * With ScenarioFile empty, it runs the older generic demo engagement instead.
 */
UCLASS(Blueprintable)
class SAM3D_API ASimScenarioDirector : public AActor
{
	GENERATED_BODY()

public:
	ASimScenarioDirector();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	// Iterate the actual placed models, including support vehicles without an effects rig.
	void VisitMapSites(TFunctionRef<void(const FString&, int32, const FString&, const AActor&)> Visit) const;

	/** When the missions menu shows first. A mission chosen there reopens the level with ?SimMission=<id> (and
	 *  ?SimVehicle, ?SimSeat), which the director plays whatever this says; ?SimMenu opens the menu again. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Scenario")
	ESimMissionMenu MissionMenu = ESimMissionMenu::StandaloneGame;

	/** Scenario to play, relative to the data folder. Empty = the generic demo engagement. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Scenario")
	FString ScenarioFile = TEXT("scenarios/osa_battery_practice.json");

	/** 3D cabin layout for the scenario's console, relative to the data folder. Empty = the scenario's own vehicle's
	 *  (cabins/<its system>.json: the Osa's, the PU-12M's), if there is one; "none" = no cabin. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Scenario")
	FString CabinFile;

	/**
	 * Hands-free test mode: the player's vehicle tours its cabin (every seat and instrument) while the scenario
	 * plays. Also switched on by the environment variable SAM3D_CABIN_TOUR=<seconds per view> when the editor
	 * starts, so a run can be checked from screenshots and the log without touching the keyboard.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Testing")
	bool bCabinTour = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Testing", meta = (ClampMin = "1"))
	float CabinTourSecondsPerView = 6.0f;

	/** Move the level's Cesium georeference so its origin is the scenario origin, and convert through it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Cesium")
	bool bUseCesiumGeoreference = true;

	/** Cesium terrain tileset (e.g. Cesium World Terrain) to sample heights from. Optional. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Cesium")
	TObjectPtr<ACesium3DTileset> TerrainTileset;

	/** Seconds to wait after BeginPlay before sampling, so the tileset has started loading. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Cesium")
	float TerrainSampleDelaySeconds = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Cesium")
	double TerrainHalfSizeMeters = 30000.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Cesium")
	double TerrainSpacingMeters = 300.0;

	/** Spawn the player's vehicle at the scenario unit's position and possess it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Scenario")
	bool bSpawnPlayerVehicle = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Scenario")
	TSubclassOf<ASimOsaVehicle> PlayerVehicleClass;

	/** Demo mode only: geodetic origin of the local sim frame. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Demo")
	double OriginLatitudeDeg = 45.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Demo")
	double OriginLongitudeDeg = 25.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Demo")
	double OriginAltitudeM = 300.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Demo")
	bool bStartDemoOnBeginPlay = true;

	/** Print sim events / debrief lines and a status line on screen. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Scenario")
	bool bShowEventsOnScreen = true;

	/** Actor classes to spawn for sim entities (defaults to ASimEntityActor with a cone). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Scenario")
	TSubclassOf<ASimEntityActor> AircraftActorClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Scenario")
	TSubclassOf<ASimEntityActor> MissileActorClass;

	/** Placeholder cone is 1 m; scale it up so it's visible at range. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Scenario")
	FVector AircraftScale = FVector(15.0);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Scenario")
	FVector MissileScale = FVector(4.0);

	/** Actor for the battery's other vehicles and dummy positions (roadmap 7.7); default: a box stand-in. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Battery")
	TSubclassOf<ASimEntityActor> GroundActorClass;

	/** Box size for the ground stand-in (the engine cube is 1 m): about a 9A33's 9 x 3 x 3 m. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Battery")
	FVector GroundScale = FVector(9.0, 3.0, 3.0);

	/**
	 * A level without the sky actor (OsaPractice, its CesiumSunSky): its sun's intensity in lux, set once the scenario
	 * starts. The project's light scale is ASimSkyWeatherActor's 10-lux sun: auto exposure runs without the extended
	 * luminance range (it cannot darken past a few cd/m2), and the effects' brightness is tuned to it (effects.json
	 * sun_reference_lux). Cesium's physical 111000-lux sun burnt every outside view white. 0 keeps the level's own.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Sky", meta = (ClampMin = "0"))
	float LevelSunLux = 10.0f;

private:
	UFUNCTION()
	void HandleSimEvent(const FSimEvent& Event);

	UFUNCTION()
	void HandleDebriefEntry(const FSimDebriefEntry& Entry);

	void StartScenario(USimWorldSubsystem* Sim);
	void ShowMissionMenu();
	/** The air war's campaign screen (ASimCampaignHUD), for ?SimCampaign. */
	void ShowCampaignScreen();
	bool ShouldShowMissionMenu() const;
	void RunMenuCheck(float DeltaSeconds);
	void SpawnPlayerVehicle(USimWorldSubsystem* Sim);
	void SpawnMissingEntityActors();
	/** The prepared position's works (roadmap 7.6): spawned once each, their nets following the sim. */
	void UpdatePositionWorks();
	/** Our other air defences near the scenario (a raid's neighbours), drawn where they stand: each system's site from the
	 *  model library (simcore ModelLibrary::SiteLayout), on the scenario's ground. Once, when the scenario runs. */
	void SpawnNeighbourSites(USimWorldSubsystem* Sim);
	/** Sets each neighbour vehicle on the level's ground, which the sim's flat or map ground need not match and whose
	 *  Cesium tiles load after the spawn: a trace each second for the first minute, then every 5 s; after the minute one
	 *  that has found none is put as far from the scenario's ground as the others were. */
	void GroundNeighbourSites(bool bFirstMinuteOver);
	void ShowStatus(const USimWorldSubsystem* Sim) const;
	/** A level without the sky actor (OsaPractice): its own atmosphere sun (a DirectionalLight actor's, or a component of
	 *  another actor such as CesiumSunSky's) turned by the scenario's sun once a second (roadmap R7) and set to
	 *  LevelSunLux; never a second sun spawned. A sun that is not Movable is made Movable (the project has no static
	 *  lighting). */
	void FindLevelSun();
	void UpdateLevelSun();
	TWeakObjectPtr<class UDirectionalLightComponent> LevelSun;
	float NextLevelSunAt = 0.0f;
	/** A scenario loaded in place of the one running (the air battle check's second, an automation test's): its entities
	 *  reuse the old one's ids, so the old one's actors, works and neighbour sites go and are spawned again for it. */
	void ForgetScenarioActors();
	const void* SeenRunner = nullptr;

	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<ASimEntityActor>> SpawnedActors;

	UPROPERTY(Transient)
	TArray<TObjectPtr<class ASimPositionWork>> PositionWorks;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> NeighbourSites;
	/** Each neighbour vehicle's place by the sim, and whether it stands on the level's ground yet. */
	struct FSiteMember
	{
		FString Id;
		FVector2D Offset;
		int32 View;
		FString Model;
		int32 ModelOrdinal = 0;
	};
	TArray<FSiteMember> SiteMembers;
	TArray<FSimViewPlace> SiteViews;
	void DriveSites(USimWorldSubsystem* Sim);
	TArray<FVector> NeighbourSiteAt;
	TArray<bool> NeighbourSiteGrounded;
	bool bNeighboursSpawned = false;
	bool bNeighbourFallbackPlaced = false;
	float NeighboursSpawnedAt = 0.0f;
	float NextNeighbourGroundAt = 0.0f;

	bool bTerrainRequested = false;
	float TimeSinceBeginPlay = 0.0f;
	/** The menu's seat for the player's vehicle (?SimSeat). */
	FString StartSeat;
	/** ?SimWar=new:<adversary> or continue: the game's campaign instead of a scenario (track O, O1). */
	FString CampaignWar;
	bool bMissionMenuShown = false;
	TWeakObjectPtr<ASimOsaVehicle> PlayerVehicle;
	/** -SimMenuTest=<folder>, in a mission started from the menu: its first view and its menu photographed, then quit. */
	TWeakObjectPtr<class ACameraActor> SortieCamera;
	int32 LastSortieStage = -1;
	int32 RemoteTailIndex = -1;
	FString MenuTestFolder;
	int32 MenuTestStep = 0;
	float MenuTestWaitFrom = 0.0f;
};
