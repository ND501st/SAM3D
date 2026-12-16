#pragma once

#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "SimCoreIncludes.h"
#include "SimWorldSubsystem.h"
THIRD_PARTY_INCLUDES_START
#include "simcore/storm.hpp"
THIRD_PARTY_INCLUDES_END

namespace SimLocalWeather
{
inline FVector Eye(const UObject* Context)
{
	const auto* Camera = UGameplayStatics::GetPlayerCameraManager(Context, 0);
	return Camera ? Camera->GetCameraLocation() : FVector::ZeroVector;
}

inline simcore::WeatherSite Site(const simcore::MapData& Map, double E, double N)
{
	// Four opposed pairs distinguish a hollow from a uniform hillside.
	double Relief = 0., Water = 0., Wood = 0.;
	const double H = Map.GroundHeight(E, N);
	for (int32 I = 0; I < 8; ++I)
	{
		const double A = I * UE_DOUBLE_PI / 4.;
		const double X = FMath::Cos(A), Y = FMath::Sin(A);
		Relief += Map.GroundHeight(E + 640. * X, N + 640. * Y) - H;
		Water += Map.WaterAt(E + 95. * X, N + 95. * Y) ? .19 : 0.;
		Wood += Map.LandUseWood(E + 40. * X, N + 40. * Y) ? .125 : 0.;
	}
	if (Map.WaterAt(E, N)) Water = 1.;
	return {E, N, Relief * .125, FMath::Min(Water, 1.), Wood};
}

inline simcore::WeatherSite AtEye(const simcore::MapTerrain* Ground, const FVector& Camera)
{
	const auto Enu = USimWorldSubsystem::UnrealToEnu(Camera);
	if (!Ground) return {Enu.x, Enu.y};
	const auto P = Ground->Link().FrameToMap(Enu.x, Enu.y);
	return Site(Ground->Map(), P.east_m, P.north_m);
}

inline simcore::SurfaceWeather Sample(const simcore::ScenarioRunner& Session, const simcore::WeatherPreset& Preset,
	const simcore::WeatherSite& Location, double Second, double StudyHour)
{
	auto Clock = Session.Clock();
	if (StudyHour >= 0.) Clock.start_local_h = StudyHour;
	return simcore::SurfaceAt(Preset, Clock, StudyHour >= 0. ? 0. : FMath::FloorToDouble(Second), &Location);
}
}
