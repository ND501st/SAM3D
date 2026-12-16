#include "SimSkyWeatherActor.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SAM3D.h"
#include "SimCoreIncludes.h"
#include "SimNightLook.h"
#include "SimWorldSubsystem.h"
#include "SimStormFx.h"

namespace
{
	// The clear air's own (Rayleigh) extinction at 550 nm, per km: about 0.0116 (the engine's default Rayleigh green
	// channel is 0.0135). What the visibility leaves beyond it is the haze's.
	constexpr double RayleighPerKm = 0.0135;
	// Of the haze's extinction, the share that scatters (the rest is absorbed): the engine's default single-scattering
	// albedo for Mie, 0.003996 / (0.003996 + 0.000444).
	constexpr double MieAlbedo = 0.9;
	// The engine's height fog takes its density and falloff per 1000 world units (FExponentialHeightFogSceneInfo divides
	// both by 1000): a density D is an extinction of D / 1000 per cm, 100 D per km; a falloff F an e-folding height of
	// 1000 / F cm. (Read from the engine's source as remembered; to be confirmed on the user's build with -SimMapShots.)
	constexpr double FogDensityPerExtinctionPerKm = 0.01;
	// The project's lux for a real one: the sun's 10 for about 100,000 lux of a high sun's clear sky (brown_1952).
	constexpr double ProjectLuxPerLux = 1e-4;
	// The sky dome's radius, cm: far beyond the drawn country (150 km), inside the infinite far plane.
	constexpr double SkyDomeRadiusCm = 1.0e8;
	// The moon's angular radius, rad (its mean 0.518 degree diameter; its distance's change of a tenth ignored).
	constexpr double MoonRadiusRad = 0.00452;
	// Earthshine on the moon's dark part, as a share of the sun's light on its lit part (a game value).
	constexpr double EarthshineShare = 0.002;

	FVector DirectionOf(double ElevationRad, double AzimuthRad)
	{
		// X north, Y east, Z up.
		const double Ce = FMath::Cos(ElevationRad);
		return FVector(Ce * FMath::Cos(AzimuthRad), Ce * FMath::Sin(AzimuthRad), FMath::Sin(ElevationRad));
	}
}

ASimSkyWeatherActor::ASimSkyWeatherActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(Root);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetAtmosphereSunLight(true);
	Sun->SetIntensity(10.0f);  // lux in the engine's default exposure; the atmosphere dims and reddens it low in the sky
	Sun->SetDynamicShadowDistanceMovableLight(20000.0f);  // shadows out to 200 m, then distance field / far shadows

	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(Root);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(Root);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->SetRealTimeCapture(true);

	Clouds = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("Clouds"));
	Clouds->SetupAttachment(Root);

	// ApplyWeather shares the visibility budget between distant aerosols and the shallow layer.
	HeightFog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("HeightFog"));
	HeightFog->SetupAttachment(Root);
	HeightFog->SetVolumetricFog(false);

	// The outdoors' exposure (OutdoorExposureBias), for every view not setting its own.
	Exposure = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Exposure"));
	Exposure->SetupAttachment(Root);
	Exposure->bUnbound = true;
	Exposure->Settings.bOverride_AutoExposureBias = true;

	// The moon (roadmap R8): the second atmosphere light, lighting the sky and the clouds; its disc is the dome's.
	MoonLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("MoonLight"));
	MoonLight->SetupAttachment(Root);
	MoonLight->SetMobility(EComponentMobility::Movable);
	MoonLight->SetAtmosphereSunLight(true);
	MoonLight->SetAtmosphereSunLightIndex(1);
	MoonLight->SetAtmosphereSunDiskColorScale(FLinearColor::Black);
	MoonLight->SetLightColor(FLinearColor(0.86f, 0.91f, 1.0f));  // a little blue: the night eye's (Purkinje)
	MoonLight->SetIntensity(0.0f);
	MoonLight->SetDynamicShadowDistanceMovableLight(20000.0f);
	MoonLight->SetVisibility(false);

	SkyDome = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SkyDome"));
	SkyDome->SetupAttachment(Root);
	SkyDome->SetMobility(EComponentMobility::Movable);
	SkyDome->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SkyDome->SetCastShadow(false);
	SkyDome->bReceivesDecals = false;
	SkyDome->bAffectDistanceFieldLighting = false;
	SkyDome->bAffectDynamicIndirectLighting = false;
	SkyDome->bVisibleInRayTracing = false;
	SkyDome->SetVisibility(false);
}

void ASimSkyWeatherActor::BeginPlay()
{
	Super::BeginPlay();
	SetActorTransform(FTransform::Identity);
	if (FParse::Param(FCommandLine::Get(), TEXT("SimCloudCells")))
	{
		bDrawCloudCells = true;  // the sim's own cloud, as boxes: what the TV cannot see through
	}
	FParse::Value(FCommandLine::Get(), TEXT("SimExposureBias="), OutdoorExposureBias);
	Exposure->Settings.AutoExposureBias = OutdoorExposureBias;
	// -SimFixedExposure=<ev>: no eye adaptation, a fixed exposure of <ev> stops (the plot lab's, terrain roadmap L12 and
	// A.3.20: every pass rendered at the same exposure, so a darker wood is darker, not re-exposed).
	float FixedEv = 0.0f;
	if (FParse::Value(FCommandLine::Get(), TEXT("SimFixedExposure="), FixedEv))
	{
		Exposure->Settings.bOverride_AutoExposureMethod = true;
		Exposure->Settings.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
		Exposure->Settings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
		Exposure->Settings.AutoExposureApplyPhysicalCameraExposure = false;
		Exposure->Settings.AutoExposureBias = FixedEv;
		UE_LOG(LogTemp, Log, TEXT("Sky: a fixed exposure of %.2f EV"), FixedEv);
	}
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst")))
	{
		CloudMaterial = UMaterialInstanceDynamic::Create(M, this);
		Clouds->SetMaterial(CloudMaterial);
		TArray<FMaterialParameterInfo> Infos;
		TArray<FGuid> Ids;
		CloudMaterial->GetAllScalarParameterInfo(Infos, Ids);
		FString Names;
		for (const FMaterialParameterInfo& I : Infos)
		{
			float V = 0.0f;
			CloudMaterial->GetScalarParameterValue(I, V);
			Names += FString::Printf(TEXT(" %s=%g"), *I.Name.ToString(), V);
		}
		UE_LOG(LogSAM3D, Log, TEXT("Sky: the cloud material's scalars:%s"), *Names);
	}
	SunBaseLux = Sun->Intensity;
	FogBaseColor = HeightFog->FogInscatteringLuminance;
	SetupNight();
	bWeatherVolumes = bWeatherVolumes && !FParse::Param(FCommandLine::Get(), TEXT("SimLeanSky"));
	Sun->bCastCloudShadows = bVolumetricClouds && bWeatherVolumes;
	Sun->bCastShadowsOnAtmosphere = bWeatherVolumes;
	Sun->CloudShadowExtent = 24.f;
	Sun->CloudShadowMapResolutionScale = .75f;
	Sun->CloudShadowRaySampleCountScale = .6f;
	Sun->CloudShadowStrength = .76f;
	Sun->CloudShadowOnAtmosphereStrength = 1.f;
	Sun->CloudShadowOnSurfaceStrength = .78f;
	Sun->SetCastVolumetricShadow(bWeatherVolumes);
	Sun->SetEnableLightShaftOcclusion(bWeatherVolumes);
	Sun->SetOcclusionMaskDarkness(.26f);
	Sun->SetOcclusionDepthRange(115000.f);
	Sun->SetEnableLightShaftBloom(bWeatherVolumes);
	Sun->SetBloomThreshold(1.15f);
	Sun->SetBloomMaxBrightness(2.1f);
	StormFx = MakeShared<FSimStormFx>();
	StormFx->Init(this, bWeatherVolumes);
	Sun->MarkRenderStateDirty();
	Timer = 0.0f;
}

void ASimSkyWeatherActor::SetupNight()
{
	// -SimNoNightSky: the old pitch-black night, to compare.
	if (FParse::Param(FCommandLine::Get(), TEXT("SimNoNightSky")))
	{
		bNightSky = false;
	}
	// The night's look from the command line, to tune by eye (docs/LIGHT.md section 8).
	FParse::Value(FCommandLine::Get(), TEXT("SimNightFloorEv="), NightFloorEv100);
	FParse::Value(FCommandLine::Get(), TEXT("SimMoonlessStops="), MoonlessStops);
	FParse::Value(FCommandLine::Get(), TEXT("SimFullMoonStops="), FullMoonStops);
	FParse::Value(FCommandLine::Get(), TEXT("SimStarGain="), StarGain);
	FParse::Value(FCommandLine::Get(), TEXT("SimMilkyWayGain="), MilkyWayGain);
	FParse::Value(FCommandLine::Get(), TEXT("SimMoonDiscGain="), MoonDiscGain);
	if (!bNightSky)
	{
		return;
	}
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/EngineSky/SM_SkySphere.SM_SkySphere"));
	UMaterialInterface* Night = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/SAM3D/Sky/M_SkyNight.M_SkyNight"));
	if (Sphere == nullptr || Night == nullptr)
	{
		UE_LOG(LogSAM3D, Warning, TEXT("Sky: no %s: the night has no stars or moon (run tools/ue_make_sky_assets.py)"),
			Sphere == nullptr ? TEXT("sky sphere mesh") : TEXT("M_SkyNight"));
		return;
	}
	SkyDome->SetStaticMesh(Sphere);
	SkyMaterial = UMaterialInstanceDynamic::Create(Night, this);
	SkyDome->SetMaterial(0, SkyMaterial);
	const double MeshRadius = FMath::Max(1.0, static_cast<double>(Sphere->GetBounds().SphereRadius));
	SkyDome->SetWorldScale3D(FVector(SkyDomeRadiusCm / MeshRadius));
	SkyDome->SetVisibility(true);
	UE_LOG(LogSAM3D, Log, TEXT("Sky: the night sky dome drawn (the sphere's radius %.0f cm, scaled to %.0f km)"), MeshRadius, SkyDomeRadiusCm / 1e5);
}

void ASimSkyWeatherActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Timer -= DeltaSeconds;
	const bool bRefresh = Timer <= 0.f;
	if (bRefresh)
	{
		Timer = .5f;
		ApplyWeather();
		UpdateSun();
	}
	// The cells drift with the wind at each layer's height.
	USimWorldSubsystem* Sim = GetWorld()->GetSubsystem<USimWorldSubsystem>();
	const simcore::World* W = Sim != nullptr ? Sim->GetSimWorld() : nullptr;
	if (W && Sim->GetScenarioRunner() && StormFx)
	{
		StormFx->Tick(this, *Sim->GetScenarioRunner(), W->GetWeather().Preset(), Sim->GetSimTimeSeconds(), StudyHour, Sim->GetTimeScale() <= 2.f);
	}
	else if (StormFx && StormFx->LastTime >= 0.) StormFx->Reset();
	if (!bRefresh) return;
	if (W != nullptr)
	{
		const simcore::Weather& Wx = W->GetWeather();
		for (int32 i = 0; i < CloudCells.Num() && i < static_cast<int32>(Wx.LayerCount()); ++i)
		{
			if (CloudCells[i] != nullptr)
			{
				CloudCells[i]->SetRelativeLocation(USimWorldSubsystem::EnuToUnreal(Wx.LayerDrift(static_cast<std::size_t>(i))));
			}
		}
	}
}

void ASimSkyWeatherActor::ApplyWeather()
{
	USimWorldSubsystem* Sim = GetWorld()->GetSubsystem<USimWorldSubsystem>();
	const simcore::World* W = Sim != nullptr ? Sim->GetSimWorld() : nullptr;
	if (W == nullptr)
	{
		return;
	}
	const simcore::Weather& Wx = W->GetWeather();
	const simcore::GeoPoint& O = W->Frame().Origin();
	const FVector Origin(O.LonDeg(), O.LatDeg(), O.alt_m);
	const FString PresetId = UTF8_TO_TCHAR(Wx.Preset().id.c_str());
	const bool bChanged = PresetId != AppliedPreset || !Origin.Equals(AppliedOrigin, 1e-9);
	const double Second = StudyHour >= 0. ? 86400. + StudyHour * 3600. : FMath::FloorToDouble(Sim->GetSimTimeSeconds());
	const FVector Eye = SimLocalWeather::Eye(this);
	if (!bChanged && LastWeatherSecond == Second && LastSampleAt.Equals(Eye, 100.)) return;
	LastSampleAt = Eye;
	LastWeatherSecond = Second;
	AppliedPreset = PresetId;
	AppliedOrigin = Origin;
	const auto* Runner = Sim->GetScenarioRunner();
	simcore::SurfaceWeather Air;
	const auto* Ground = Runner ? Runner->MapGround() : nullptr;
	const auto Site = SimLocalWeather::AtEye(Ground, Eye);
	if (Runner) Air = SimLocalWeather::Sample(*Runner, Wx.Preset(), Site, Second, StudyHour);
	else Air.visibility_km = Wx.Preset().visibility_km;

	if (bChanged || StudyHour >= 0.) StormFx->Reset();
	StormFx->Site = Site;
	StormFx->Air = Air;
	StormFx->bStudy = StudyHour >= 0.;
	const auto Wind = Wx.WindAt(Wx.GroundM() + 10., 10.);
	StormFx->Drift = FVector(Wind.y, Wind.x, 0.);
	StormFx->UpdateMist(this, Ground, bWeatherVolumes && bHeightFog, bChanged || StudyHour >= 0.);
	if (StudyHour >= 0.)
		UE_LOG(LogSAM3D, Log, TEXT("Storm site %.4f %.4f %.5f %.5f %.5f"), Site.east_m, Site.north_m,
			Site.relief_m, Site.water, Site.shelter);

	Storm = float(Air.storm);
	Moisture = float(FMath::Clamp(.9 * Air.fog + .34 * Air.rain_mmh / 8., 0., 1.));
	Overcast = float(Air.cover);
	// Put the excess extinction of shallow fog close to the ground rather
	// than making the whole atmosphere opaque above a misty morning.
	const double VisKm = FMath::Max(.35, Air.visibility_km);
	const double MieExt = FMath::Max(.004 / MieAlbedo, 3.912 / VisKm - RayleighPerKm);
	const double FogShare = bHeightFog ? FMath::Clamp(double(HeightFogShare) + .16 + .63 * Air.fog + .31 * Storm, 0., .94) : 0.;
	const double AtmosphereExt = bHeightFog ? FMath::Min(.15, MieExt * (1. - FogShare)) : MieExt;
	Atmosphere->SetMieScatteringScale(float(AtmosphereExt * MieAlbedo));
	Atmosphere->SetMieAbsorptionScale(float(AtmosphereExt * (1. - MieAlbedo)));
	Atmosphere->SetMieAnisotropy(.78f + .095f * Moisture);
	Atmosphere->SetMieExponentialDistribution(1.2f - .55f * Moisture);
	HeightFog->SetVisibility(bHeightFog);
	HeightFog->SetVolumetricFog(bHeightFog && bWeatherVolumes);
	if (bHeightFog)
	{
		const double HeightM = FMath::Lerp(FMath::Max(100., double(HeightFogScaleHeightKm) * 1000.), 75., FMath::Sqrt(FMath::Max(Air.fog, .7 * Air.storm)));
		HeightFog->SetFogDensity(float((MieExt - AtmosphereExt) * FogDensityPerExtinctionPerKm));
		HeightFog->SetFogHeightFalloff(float(10. / HeightM));
		HeightFog->SetVolumetricFogDistance(180000.f);
		HeightFog->SetVolumetricFogNearFadeInDistance(180.f);
		HeightFog->SetVolumetricFogExtinctionScale(.82f + .23f * Moisture);
		HeightFog->SetVolumetricFogAlbedo(FColor(226, 231, 235));
		HeightFog->SetStartDistance(0.f);
	}
	Atmosphere->SetGroundAlbedo(FColor(60, 64, 40));  // the plain's farmland beyond the drawn ground
	// -SimAtmoGround=R,G,B: a probe, the planet's colour the atmosphere shows where no ground is drawn (a hole shows it).
	{
		FString Probe;
		if (FParse::Value(FCommandLine::Get(), TEXT("SimAtmoGround="), Probe, false))
		{
			TArray<FString> Parts;
			Probe.ParseIntoArray(Parts, TEXT(","));
			if (Parts.Num() == 3)
			{
				Atmosphere->SetGroundAlbedo(FColor(FCString::Atoi(*Parts[0]), FCString::Atoi(*Parts[1]), FCString::Atoi(*Parts[2])));
			}
		}
	}

	// Choose the dominant deck so a thin ragged layer cannot hide a rain ceiling.
	int32 Main = -1;
	for (int32 i = 0; i < static_cast<int32>(Wx.LayerCount()); ++i)
		if (Main < 0 || Wx.LayerCover(i) > Wx.LayerCover(Main)) Main = i;
	// The camera can also be well above the cloud deck. Fade visible
	// precipitation into the cloud rather than wrapping drops around a high view.
	StormFx->RainTopCm = (Wx.GroundM() + 1800. - O.alt_m) * 100.;
	double CeilingM = 0.;
	if (Main >= 0)
	{
		const auto& Layer = Wx.LayerDef(static_cast<std::size_t>(Main));
		CeilingM = Layer.base_from_lcl ? Wx.GroundM() + FMath::Max(380.,
			simcore::LiftingCondensationHeightM(Air.temperature_c, Air.dewpoint_c)) : Layer.base_m;
		StormFx->RainTopCm = (CeilingM + FMath::Min(450., Layer.thickness_m * .4) - O.alt_m) * 100.;
	}
	const bool bClouds = bVolumetricClouds && Main >= 0;
	Clouds->SetVisibility(bClouds);
	if (bClouds)
	{
		const simcore::CloudLayerDef& L = Wx.LayerDef(static_cast<std::size_t>(Main));
		Clouds->SetLayerBottomAltitude(float(FMath::Max(.05, (CeilingM - O.alt_m) / 1000.)));
		Clouds->SetLayerHeight(static_cast<float>(FMath::Max(0.1, L.thickness_m / 1000.0 + 4.5 * Storm)));
		if (CloudMaterial != nullptr)
		{
			// Cache the base bias before assigning the first per-session value.
			float Default = 0.0f;
			if (!bHaveDefaultCoverage && CloudMaterial->GetScalarParameterValue(TEXT("Cloud_GlobalCoverage"), Default))
			{
				DefaultCoverage = Default;
				bHaveDefaultCoverage = true;
			}
			const double Cover = Runner ? Air.cover : Wx.LayerCover(Main);
			if (bHaveDefaultCoverage)
			{
				// The material's layout scale from the layer's cell size (A.3.33): 0.04 per metre, so fair cumulus (1200 m)
				// takes 48, separate cells with blue between; stratocumulus (2500 m) 100, altostratus (6000 m) 240, near the
				// material's own 256 (soft banks). Judged by eye at 16, 48, 128 and 256 against fair cumulus.
				float Scale = static_cast<float>(FMath::Clamp(0.04 * L.cell_m, 16.0, 512.0));
				// -SimCloudScale=<v> (A.3.33, a measurement): the layout scale itself.
				FParse::Value(FCommandLine::Get(), TEXT("SimCloudScale="), Scale);
				Scale = FMath::Clamp(Scale, 1.f, 512.f);
				CloudMaterial->SetScalarParameterValue(TEXT("Layout_CloudGlobalScale"), Scale);
				// The coverage for the layer's cover, through the sky's cloud share measured at each coverage (A.3.32-33: the
				// plot lab's sky cameras, the 14 plots' directions, a pixel cloud where brighter than the cloudless sky at
				// -0.5), at two layout scales, and between them by the scale's logarithm. At 256: -0.2 none, 0.0 30 %, +0.1
				// 56 %. At 48: -0.2 11 %, -0.1 26 %, 0.0 45 % (none at -0.27, extrapolated). A full overcast at the default
				// + 1 (0.8). The old line (the default + 1.2 (cover - 5/8)) showed no cloud below 5 oktas.
				auto Through = [Cover](const double* Share, const double* Coverage, int32 N)
				{
					for (int32 k = 1; k < N; ++k)
					{
						if (Cover <= Share[k])
						{
							const double T = (Cover - Share[k - 1]) / (Share[k] - Share[k - 1]);
							return Coverage[k - 1] + FMath::Clamp(T, 0.0, 1.0) * (Coverage[k] - Coverage[k - 1]);
						}
					}
					return Coverage[N - 1];
				};
				static const double Share48[] = {0.0, 0.107, 0.256, 0.449, 1.0};
				static const double Coverage48[] = {-0.27, -0.2, -0.1, 0.0, 0.8};
				static const double Share256[] = {0.0, 0.30, 0.56, 1.0};
				static const double Coverage256[] = {-0.2, 0.0, 0.1, 0.8};
				const double ScaleBlend = FMath::Clamp((FMath::Log2(static_cast<double>(Scale)) - FMath::Log2(48.0)) / (FMath::Log2(256.0) - FMath::Log2(48.0)), 0.0, 1.0);
				const double Interp = FMath::Lerp(Through(Share48, Coverage48, 5), Through(Share256, Coverage256, 4), ScaleBlend);
				// The storm layer thickens by kilometres. Limit its additional bias so
				// the lower ceiling retains relief at the storm peak.
				float Value = FMath::Lerp(float(Interp), FMath::Min(.31f, float(Interp)), Storm);
				if (Cover >= .999) Value = DefaultCoverage + 1.f;
				// -SimCloudCoverage=<v> (A.3.32, a measurement): the material's coverage itself, to measure the sky's
				// cloud share against it.
				FParse::Value(FCommandLine::Get(), TEXT("SimCloudCoverage="), Value);
				CloudMaterial->SetScalarParameterValue(TEXT("Cloud_GlobalCoverage"), Value);
				if (bChanged || StudyHour >= 0.)
					UE_LOG(LogSAM3D, Log, TEXT("Sky layout scale %.1f, cloud bias %.3f for %.1f percent"), Scale, Value, Cover * 100.);
			}
			CloudMaterial->SetScalarParameterValue(TEXT("Cloud_GlobalDensity"), .008f + .002f * Storm);
		}
	}
	if (bChanged || StudyHour >= 0.)
	{
		UE_LOG(LogSAM3D, Log, TEXT("Weather %s hour=%.3f air=%.2fC dewpoint=%.2fC rh=%.1f vis=%.3fkm fog=%.3f rain=%.2fmm/h storm=%.3f road=%.3f soil=%.3f cloud=%.3f volume=%d"),
			*PresetId, Runner ? (StudyHour >= 0. ? StudyHour : Runner->Clock().LocalHourAt(Second)) : 0.,
			Air.temperature_c, Air.dewpoint_c, Air.humidity_pct, VisKm, Air.fog, Air.rain_mmh, Air.storm, Air.PavementWet(), Air.SoilWet(), Air.cover,
			int32(bWeatherVolumes && bHeightFog));
	}
	if (bChanged) BuildCloudCells();
}

void ASimSkyWeatherActor::UpdateSun()
{
	USimWorldSubsystem* Sim = GetWorld()->GetSubsystem<USimWorldSubsystem>();
	simcore::SkyClock Clock;
	double T = 0.0;
	if (Sim != nullptr && Sim->GetSkyClock(Clock))
	{
		// The scenario's own sun (roadmap R7): the one the simulation's light is read from; on a network client the
		// server's clock at the server's time (roadmap S8).
		T = Sim->GetSkyTimeSeconds();
		if (StudyHour >= 0.) { Clock.start_local_h = StudyHour; T = 0.; }
	}
	else
	{
		// The editor's fallback: the actor's own date and hour at the origin, moving on with the sim's time.
		const simcore::World* W = Sim != nullptr ? Sim->GetSimWorld() : nullptr;
		Clock.lat_deg = W != nullptr ? W->Frame().Origin().LatDeg() : 46.9;
		Clock.lon_deg = W != nullptr ? W->Frame().Origin().LonDeg() : 19.7;
		Clock.day_of_year = DayOfYear;
		Clock.utc_offset_h = UtcOffsetHours;
		Clock.start_local_h = LocalTimeHours;
		T = Sim != nullptr ? Sim->GetSimTimeSeconds() : 0.0;
	}
	SetSunDirection(Clock.SunAtSession(T));
	UpdateNight(Clock, T);
}

void ASimSkyWeatherActor::UpdateNight(const simcore::SkyClock& Clock, double SessionSeconds)
{
	FSimNightLook& Look = FSimNightLook::Current();
	Look.FloorEv100 = NightFloorEv100;
	Look.MoonlessStops = MoonlessStops;
	Look.FullMoonStops = FullMoonStops;
	USimWorldSubsystem* Sim = GetWorld()->GetSubsystem<USimWorldSubsystem>();
	const simcore::ScenarioRunner* R = Sim != nullptr ? Sim->GetScenarioRunner() : nullptr;
	const simcore::LightValues Values = R != nullptr ? R->Def().light_values : simcore::LightValues();
	Look.MoonlessLux = Values.moonless_lux;
	Look.FullMoonLux = Values.full_moon_lux;
	const simcore::SunLight L = simcore::LightAt(Clock, SessionSeconds, Values);

	// The exposure's floor: the outdoor view adapts no further into the dark. Its units are EV100 with the extended
	// luminance range (the engine's default for new projects), else the scene's luminance.
	static const TConsoleVariableData<int32>* Extended =
		IConsoleManager::Get().FindTConsoleVariableDataInt(TEXT("r.DefaultFeature.AutoExposure.ExtendDefaultLuminanceRange"));
	const bool bEv100 = Extended == nullptr || Extended->GetValueOnGameThread() != 0;
	Exposure->Settings.bOverride_AutoExposureMinBrightness = bNightSky;
	Exposure->Settings.AutoExposureMinBrightness =
		bEv100 ? NightFloorEv100 : static_cast<float>(0.125 * FMath::Pow(2.0, static_cast<double>(NightFloorEv100)));

	const double SkyReal = simcore::SkyLuxOfSun(L.sun_elevation_deg);
	const double MoonReal = bNightSky ? L.moon_lux : 0.0;
	const double SunPhys = SkyReal * ProjectLuxPerLux * (SunBaseLux / 10.0);
	// The twilight: the sun below the horizon lights only the atmosphere (the planet shades the ground), so its glow and
	// the sky light it gives are raised to the mapped twilight by the sun's gain, coming in over the last degrees above
	// the horizon and gone in the full night, where the airglow takes over.
	double SunGain = 1.0;
	if (bNightSky)
	{
		const double Mapped = Look.EngineLux(SkyReal) - Look.EngineLux(Look.MoonlessLux);
		const double Ratio = SunPhys > 1e-12 ? FMath::Max(1.0, Mapped / SunPhys) : 1.0;
		const double W = FMath::SmoothStep(0.0, 1.0, (3.0 - L.sun_elevation_deg) / 4.0);
		SunGain = FMath::Min(1.0 + W * (Ratio - 1.0), 1.0e5);
	}
	Sun->SetIntensity(static_cast<float>(SunBaseLux * SunGain * (1. - .18 * Overcast - .60 * Storm)));

	// The moon's light: its share of the whole night's mapped light, a directional light at its place.
	const double Total = Look.EngineLux(SkyReal + MoonReal);
	const double MoonShare = MoonReal > 0.0 ? MoonReal / (SkyReal + MoonReal) : 0.0;
	const double MoonEl = FMath::DegreesToRadians(L.moon_elevation_deg);
	const double MoonAz = FMath::DegreesToRadians(L.moon_azimuth_deg);
	const FVector ToMoon = DirectionOf(MoonEl, MoonAz);
	const bool bMoonLit = bNightSky && MoonShare > 1e-4 && L.moon_elevation_deg > 0.0;
	MoonLight->SetVisibility(bMoonLit);
	if (bMoonLit)
	{
		MoonLight->SetWorldRotation((-ToMoon).Rotation());
		MoonLight->SetIntensity(static_cast<float>(Total * MoonShare / FMath::Max(FMath::Sin(MoonEl), 0.05)));
	}

	// The haze glows by the light there is: by day its own colour, at night next to nothing.
	const double LightNow = FMath::Max(SunPhys, Total);
	HeightFog->SetFogInscatteringColor(FogBaseColor * static_cast<float>(FMath::Clamp(LightNow / 5.0, 0.0, 1.0)));

	if (SkyMaterial != nullptr)
	{
		const simcore::HorizonToEquatorial M = simcore::HorizonToEquatorialAt(Clock.lat_deg, Clock.LocalSiderealDegAtSession(SessionSeconds));
		auto Row = [](const simcore::Vec3& V)
		{ return FLinearColor(static_cast<float>(V.x), static_cast<float>(V.y), static_cast<float>(V.z), 0.0f); };
		SkyMaterial->SetVectorParameterValue(TEXT("EqX"), Row(M.row_x));
		SkyMaterial->SetVectorParameterValue(TEXT("EqY"), Row(M.row_y));
		SkyMaterial->SetVectorParameterValue(TEXT("EqZ"), Row(M.row_z));
		const FVector ToSun = DirectionOf(FMath::DegreesToRadians(L.sun_elevation_deg), FMath::DegreesToRadians(L.sun_azimuth_deg));
		SkyMaterial->SetVectorParameterValue(TEXT("MoonDir"), FLinearColor(ToMoon.X, ToMoon.Y, ToMoon.Z, 0.0f));
		SkyMaterial->SetVectorParameterValue(TEXT("SunDir"), FLinearColor(ToSun.X, ToSun.Y, ToSun.Z, 0.0f));
		// The floor's mid grey luminance: the unit the stars, the Milky Way and the moon's disc are given in.
		const double MidGrey = 0.125 * FMath::Pow(2.0, static_cast<double>(NightFloorEv100));
		// The stars come out as the sky darkens (they are there by day, under a sky far too bright to show them; this
		// keeps the brightest from showing at noon).
		const double StarsOut = FMath::Square(simcore::NightShare(L.sun_elevation_deg));
		const double Disc = MoonDiscGain * MidGrey;
		SkyMaterial->SetVectorParameterValue(TEXT("MoonParams"),
			FLinearColor(static_cast<float>(MoonRadiusRad), static_cast<float>(Disc), static_cast<float>(EarthshineShare),
				static_cast<float>(Disc * 0.002 * L.moon_illuminated)));
		// The airglow's zenith luminance: the sky dome gives the moonless night's mapped light, pi L x 1.6 (the van Rhijn
		// brightening averaged over the sky).
		const double Airglow = Look.EngineLux(Look.MoonlessLux) / (UE_DOUBLE_PI * 1.6);
		SkyMaterial->SetVectorParameterValue(TEXT("NightParams"),
			FLinearColor(static_cast<float>(StarGain * MidGrey * StarsOut), static_cast<float>(Airglow),
				static_cast<float>(ExtinctionMagPerAirmass * 0.921), static_cast<float>(MilkyWayGain * MidGrey * StarsOut)));
	}
	// Logged at the start and every ten minutes of the session's clock.
	if (!bLoggedNight || SessionSeconds - LastNightLogSeconds >= 600.0 || SessionSeconds < LastNightLogSeconds)
	{
		LastNightLogSeconds = SessionSeconds;
		bLoggedNight = true;
		UE_LOG(LogSAM3D, Log,
			TEXT("Sky: night light: sun %.1f deg (%.3g lux, gain %.3g), moon %.1f deg %.0f %% lit (%.3g lux, its light %.3g), night light %.3g of the project's lux, floor %.1f EV100%s"),
			L.sun_elevation_deg, SkyReal, SunGain, L.moon_elevation_deg, L.moon_illuminated * 100.0, MoonReal,
			bMoonLit ? MoonLight->Intensity : 0.0f, Total, NightFloorEv100, SkyMaterial != nullptr ? TEXT(", the sky dome drawn") : TEXT(", no sky dome"));
	}
}

void ASimSkyWeatherActor::SetSunDirection(const simcore::SunPosition& S)
{
	// The direction to the sun in Unreal (X north, Y east, Z up); the light shines the other way.
	const double Ce = FMath::Cos(S.elevation_rad);
	const FVector ToSun(Ce * FMath::Cos(S.azimuth_rad), Ce * FMath::Sin(S.azimuth_rad), FMath::Sin(S.elevation_rad));
	Sun->SetWorldRotation((-ToSun).Rotation());
	const float Alt = float(FMath::RadiansToDegrees(S.elevation_rad));
	const float Daylight = FMath::SmoothStep(-3.f, 6.f, Alt);
	const float Low = 1.f - FMath::SmoothStep(1.f, 19.f, Alt);
	const float Warm = Low * FMath::SmoothStep(-6.f, .3f, Alt) * (1.f - .74f * Storm);
	const float SkyDay = FMath::SmoothStep(-7.f, 5.f, Alt);
	StormFx->Light = .009f + .86f * SkyDay * (1.f - .74f * Storm);
	Sun->SetBloomScale(.16f * Daylight * (.25f + .75f * Low) * (1.f - Storm));
	Sun->SetLightColor(FLinearColor(1.f, 1.f - .24f * Warm, 1.f - .46f * Warm));

	// Low sun through broken cloud or a tree line. Keep the forward lobe
	// narrow near sunrise, and suppress flare below a rain ceiling.
	const float Shafts = Daylight * Low * (1.f - Storm);
	Sun->SetVolumetricScatteringIntensity(1.f + Low + Moisture * .38f + Shafts * 1.9f);
	HeightFog->SetVolumetricFogScatteringDistribution(.48f + .13f * Moisture + .19f * Shafts);
	SkyLight->SetIntensity((.28f + .72f * SkyDay) * (1.f - .36f * Storm));
	// Cool afterglow once the sun has set. Keep night fog dim under auto exposure.
	const FLinearColor Twilight(.09f + .31f * Warm, .16f + .09f * Warm, .32f - .14f * Warm);
	FogBaseColor = FLinearColor::LerpUsingHSV(Twilight, FLinearColor(.45f, .53f, .63f), 1.f - Low)
		* ((.003f + .76f * SkyDay * SkyDay) * (1.f - .65f * Storm));
}

void ASimSkyWeatherActor::BuildCloudCells()
{
	for (UHierarchicalInstancedStaticMeshComponent* C : CloudCells)
	{
		if (C != nullptr)
		{
			C->DestroyComponent();
		}
	}
	CloudCells.Reset();
	USimWorldSubsystem* Sim = GetWorld()->GetSubsystem<USimWorldSubsystem>();
	const simcore::World* W = Sim != nullptr ? Sim->GetSimWorld() : nullptr;
	if (!bDrawCloudCells || W == nullptr)
	{
		return;
	}
	const simcore::Weather& Wx = W->GetWeather();
	const simcore::LocalFrame& Frame = W->Frame();
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	const double R = CloudCellRadiusKm * 1000.0;
	for (std::size_t i = 0; i < Wx.LayerCount(); ++i)
	{
		const simcore::CloudLayerDef& L = Wx.LayerDef(i);
		const double Step = FMath::Max(400.0, 0.5 * L.cell_m);
		TArray<FTransform> Cells;
		for (const simcore::CloudCell& C : Wx.Cells(i, -R, -R, R, R, Step))
		{
			if (C.east_m * C.east_m + C.north_m * C.north_m > R * R)
			{
				continue;
			}
			// The cell's middle at its height above sea level, in the scenario's frame (below the plane far out).
			simcore::GeoPoint G = Frame.EnuToGeodetic({C.east_m, C.north_m, 0.0});
			G.alt_m = 0.5 * (C.base_m + C.top_m);
			const FVector At = USimWorldSubsystem::EnuToUnreal(Frame.GeodeticToEnu(G));
			Cells.Add(FTransform(FRotator::ZeroRotator, At, FVector(Step, Step, C.top_m - C.base_m)));  // the cube is 1 m
		}
		UHierarchicalInstancedStaticMeshComponent* H = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		H->SetupAttachment(Root);
		H->SetStaticMesh(Cube);
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Base, this);
		Mid->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.85f, 0.86f, 0.88f));
		H->SetMaterial(0, Mid);
		H->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		H->RegisterComponent();
		H->AddInstances(Cells, false, true);
		H->SetRelativeLocation(USimWorldSubsystem::EnuToUnreal(Wx.LayerDrift(i)));
		CloudCells.Add(H);
		UE_LOG(LogSAM3D, Log, TEXT("Sky: %d cloud cells of '%s' drawn"), Cells.Num(), UTF8_TO_TCHAR(L.id.c_str()));
	}
}
