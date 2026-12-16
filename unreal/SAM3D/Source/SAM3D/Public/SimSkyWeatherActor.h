#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SimSkyWeatherActor.generated.h"

class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UHierarchicalInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPostProcessComponent;
class USceneComponent;
class UStaticMeshComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
class UVolumetricCloudComponent;
namespace simcore
{
	struct SkyClock;
	struct SunPosition;
}

/**
 * The sky over a map level, from the sim's weather (simcore/weather.hpp: the scenario's "weather" preset) and the sun's
 * place (simcore/solar.hpp) for the scenario's latitude, the day and the hour:
 *
 * - the sun: a directional light at the sun's elevation and azimuth, lighting a physically based sky atmosphere
 *   (Rayleigh and Mie scattering), whose aerosol (Mie) scattering is set from the day's visibility by Koschmieder
 *   (extinction 3.912 / visibility, less the air's own Rayleigh part), so the haze over 40 km reads as it would;
 * - the haze near the ground (roadmap R6): an exponential height fog drawing HeightFogShare of that extinction (the
 *   atmosphere keeps the rest), with a shallower volumetric layer on moist mornings;
 * - the cloud: the engine's volumetric cloud on the weather's main layer (its base, depth and cover), and, if asked,
 *   the sim's own cloud field as low-poly cells: exactly the cloud the TV sight cannot see through, drifting with the
 *   wind at its height. The volumetric cloud is the look; the cells are the truth.
 *
 * The sky reaches past any map: the atmosphere is the planet's, and the cloud covers the whole airspace.
 *
 * One sun (roadmap R7, simcore/light.hpp): with a scenario loaded, the sun is the scenario's own sky clock (its origin,
 * "date", "utc_offset_h" and start hour, which the missions menu's time of day sets) at the sim's time, the same sun the
 * TV, the battery's night and the visual range read. DayOfYear, LocalTimeHours and UtcOffsetHours are only the editor's
 * fallback, for a level played without a scenario.
 *
 * The night (roadmap R8, docs/LIGHT.md section 8): a sky dome (M_SkyNight, an IsSky material: the atmosphere's own sky
 * plus the stars and the Milky Way turned by the scenario's sidereal time, the airglow and the moon's disc at its phase,
 * all from the same sky clock), the moon as a second atmosphere light, and the night's light mapped from its lux to what
 * the exposure shows (FSimNightLook): dark, but the ground, the vehicles and the horizon can be made out under a moon,
 * and dimly without one. The atmosphere scatters the moon's light into a moonlit sky; the sky light captures the dome,
 * so the airglow and the moonlit sky light the ground; the haze's own glow dims with the light.
 */
UCLASS()
class SAM3D_API ASimSkyWeatherActor : public AActor
{
	GENERATED_BODY()

public:
	ASimSkyWeatherActor();

	/** Day of the year (1-366; 288: 15 October). Editor fallback: a loaded scenario's sky clock wins. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Sky", meta = (ClampMin = "1", ClampMax = "366"))
	int32 DayOfYear = 288;

	/** Local time at the start, hours; the sky moves on with sim time. Editor fallback: a loaded scenario's sky clock wins. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Sky", meta = (ClampMin = "0", ClampMax = "24"))
	float LocalTimeHours = 10.5f;

	/** Local time minus UTC (Central European Time: 1). Editor fallback: a loaded scenario's sky clock wins. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Sky")
	float UtcOffsetHours = 1.0f;

	/** Draw the sim's cloud cells (low-poly): what blocks the TV sight. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Sky")
	bool bDrawCloudCells = false;

	/** Draw the engine's volumetric cloud on the main layer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Sky")
	bool bVolumetricClouds = true;

	/** How far out the cloud cells are drawn, km. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Sky", meta = (ClampMin = "5", ClampMax = "200"))
	float CloudCellRadiusKm = 60.0f;

	/** Draw the haze near the ground as an exponential height fog (roadmap R6), its density from the day's visibility. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Sky")
	bool bHeightFog = true;

	/** Of the haze's extinction at the ground (Koschmieder, from the visibility), the share the height fog draws; the sky
	 *  atmosphere's aerosol keeps the rest, so the two together still give the day's visibility. A game value, to be tuned
	 *  against -SimMapShots. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Sky", meta = (ClampMin = "0", ClampMax = "1"))
	float HeightFogShare = 0.3f;

	/** The height over which the fog's density falls by e, km: the haze's boundary layer, as the atmosphere's aerosol. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Sky", meta = (ClampMin = "0.1", ClampMax = "10"))
	float HeightFogScaleHeightKm = 1.2f;

	/** The outdoor views' exposure compensation, EV (the engine's own is +1, which lifts the plain's dark ground to a
	 *  light sand). Set by an unbound post process, so every view outdoors takes it; the cabin and its displays set
	 *  their own. A game value, tuned against -SimMapShots (track T); -SimExposureBias=<ev> overrides it to tune. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Sky", meta = (ClampMin = "-4", ClampMax = "4"))
	float OutdoorExposureBias = 0.0f;

	/** Draw the night: the sky dome with the stars, the Milky Way, the airglow and the moon, and the moon's light. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Sky|Night")
	bool bNightSky = true;

	/** The outdoor exposure's floor at night, EV100: the eye adapts no further. A game value (FSimNightLook). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Sky|Night", meta = (ClampMin = "-10", ClampMax = "4"))
	float NightFloorEv100 = -4.0f;

	/** A moonless night's light on the ground, in stops from mid grey at the floor. A game value (FSimNightLook). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Sky|Night", meta = (ClampMin = "-12", ClampMax = "0"))
	float MoonlessStops = -5.5f;

	/** A full moon's light on the ground, high, in stops from mid grey at the floor. A game value (FSimNightLook). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Sky|Night", meta = (ClampMin = "-8", ClampMax = "2"))
	float FullMoonStops = -2.0f;

	/** A magnitude 1 star's peak, in the floor's mid grey luminance. A game value, by eye. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Sky|Night", meta = (ClampMin = "0", ClampMax = "1000"))
	float StarGain = 30.0f;

	/** The Milky Way at its brightest, in the floor's mid grey luminance. A game value, by eye. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Sky|Night", meta = (ClampMin = "0", ClampMax = "10"))
	float MilkyWayGain = 0.25f;

	/** The moon's full disc, in the floor's mid grey luminance. A game value, by eye. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Sky|Night", meta = (ClampMin = "0", ClampMax = "10000"))
	float MoonDiscGain = 60.0f;

	/** The clear air's extinction at 550 nm, magnitudes an air mass (the stars and the moon dim and redden low down). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Sky|Night", meta = (ClampMin = "0", ClampMax = "2"))
	float ExtinctionMagPerAirmass = 0.2f;


	/** Limit nearby volumetrics without changing the simulation or the distant atmosphere. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Sky")
	bool bWeatherVolumes = true;

	// Fixed-camera weather study only. Never changes the session clock.
	void SetWeatherStudyHour(double Hour) { StudyHour = Hour; Timer = 0.f; }
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	TSharedPtr<struct FSimStormFx> StormFx;
	FVector LastSampleAt = FVector(1.e12);
	void ApplyWeather();
	void UpdateSun();
	void SetSunDirection(const simcore::SunPosition& S);
	void SetupNight();
	void UpdateNight(const simcore::SkyClock& Clock, double SessionSeconds);
	void BuildCloudCells();

	UPROPERTY(VisibleAnywhere, Category = "SAM3D|Sky")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "SAM3D|Sky")
	TObjectPtr<UDirectionalLightComponent> Sun;

	UPROPERTY(VisibleAnywhere, Category = "SAM3D|Sky")
	TObjectPtr<USkyAtmosphereComponent> Atmosphere;

	UPROPERTY(VisibleAnywhere, Category = "SAM3D|Sky")
	TObjectPtr<USkyLightComponent> SkyLight;

	UPROPERTY(VisibleAnywhere, Category = "SAM3D|Sky")
	TObjectPtr<UVolumetricCloudComponent> Clouds;

	UPROPERTY(VisibleAnywhere, Category = "SAM3D|Sky")
	TObjectPtr<UExponentialHeightFogComponent> HeightFog;

	UPROPERTY(VisibleAnywhere, Category = "SAM3D|Sky")
	TObjectPtr<UPostProcessComponent> Exposure;

	/** The moon's light (roadmap R8): the second atmosphere light, its disc drawn by the sky dome, not the atmosphere. */
	UPROPERTY(VisibleAnywhere, Category = "SAM3D|Sky")
	TObjectPtr<UDirectionalLightComponent> MoonLight;

	/** The sky dome (roadmap R8): M_SkyNight on a sphere far beyond the map. */
	UPROPERTY(VisibleAnywhere, Category = "SAM3D|Sky")
	TObjectPtr<UStaticMeshComponent> SkyDome;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SkyMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CloudMaterial;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> CloudCells;

	FString AppliedPreset;      // the weather the sky was last set for
	FVector AppliedOrigin = FVector(1e9);
	float Timer = 0.0f;
	double StudyHour = -1.;
	double LastWeatherSecond = -1.;
	float Storm = 0.f;
	float Moisture = 0.f;
	float Overcast = 0.f;
	float DefaultCoverage = 0.0f;  // the cloud material's own coverage, read once
	bool bHaveDefaultCoverage = false;
	float SunBaseLux = 10.0f;         // the sun's own intensity, before the twilight's gain
	FLinearColor FogBaseColor = FLinearColor::White;  // the haze's inscattering by day, read once
	bool bLoggedNight = false;
	double LastNightLogSeconds = 0.0;
};
