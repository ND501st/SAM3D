#include "SimSkyWeatherActor.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SAM3D.h"
#include "SimCoreIncludes.h"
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
}

void ASimSkyWeatherActor::BeginPlay()
{
	Super::BeginPlay();
	SetActorTransform(FTransform::Identity);
	if (FParse::Param(FCommandLine::Get(), TEXT("SimCloudCells")))
	{
		bDrawCloudCells = true;  // the sim's own cloud, as boxes: what the TV cannot see through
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
	Atmosphere->SetGroundAlbedo(FColor(60, 64, 40));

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
	if (Sim != nullptr && Sim->GetSkyClock(Clock))
	{
		// The scenario's own sun (roadmap R7): the one the simulation's light is read from.
		if (StudyHour >= 0.) Clock.start_local_h = StudyHour;
		SetSunDirection(Clock.SunAtSession(StudyHour >= 0. ? 0. : Sim->GetSimTimeSeconds()));
		return;
	}
	const simcore::World* W = Sim != nullptr ? Sim->GetSimWorld() : nullptr;
	const double LatDeg = W != nullptr ? W->Frame().Origin().LatDeg() : 46.9;
	const double LonDeg = W != nullptr ? W->Frame().Origin().LonDeg() : 19.7;
	const double SimHours = Sim != nullptr ? Sim->GetSimTimeSeconds() / 3600.0 : 0.0;
	double Utc = LocalTimeHours - UtcOffsetHours + SimHours;
	int32 Day = DayOfYear;
	while (Utc >= 24.0)
	{
		Utc -= 24.0;
		Day = Day % 365 + 1;
	}
	while (Utc < 0.0)
	{
		Utc += 24.0;
		Day = Day > 1 ? Day - 1 : 365;
	}
	SetSunDirection(simcore::SunAt(LatDeg, LonDeg, Day, Utc));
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
	Sun->SetIntensity(10.f * Daylight * (1.f - .18f * Overcast - .60f * Storm));
	// Low sun through broken cloud or a tree line. Keep the forward lobe
	// narrow near sunrise, and suppress flare below a rain ceiling.
	const float Shafts = Daylight * Low * (1.f - Storm);
	Sun->SetVolumetricScatteringIntensity(1.f + Low + Moisture * .38f + Shafts * 1.9f);
	HeightFog->SetVolumetricFogScatteringDistribution(.48f + .13f * Moisture + .19f * Shafts);
	SkyLight->SetIntensity((.28f + .72f * SkyDay) * (1.f - .36f * Storm));
	// Cool afterglow once the sun has set. Keep night fog dim under auto exposure.
	const FLinearColor Twilight(.09f + .31f * Warm, .16f + .09f * Warm, .32f - .14f * Warm);
	HeightFog->SetFogInscatteringColor(FLinearColor::LerpUsingHSV(Twilight, FLinearColor(.45f, .53f, .63f), 1.f - Low)
		* ((.003f + .76f * SkyDay * SkyDay) * (1.f - .65f * Storm)));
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
