#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "SimWorldSubsystem.h"

// Bound the work done BEFORE actors, HISM buffers and collision bodies are allocated.
// Distances in this class are map metres. Unreal actor positions are centimetres.
struct FSimSceneryWindow
{
	static bool Enabled()
	{
		static const bool bLocal = FParse::Param(FCommandLine::Get(), TEXT("SimLocalScenery"));
		return bLocal;
	}

	static FVector PlayerLocation(UWorld* World)
	{
		const auto* Sim = World ? World->GetSubsystem<USimWorldSubsystem>() : nullptr;
		return Sim && Sim->IsScenarioRunning() ? Sim->GetUnitLocation() : FVector::ZeroVector;
	}

	explicit FSimSceneryWindow(UWorld* World, const simcore::MapFrameLink& Link)
	{
		if (Enabled())
		{
			const auto P = USimWorldSubsystem::UnrealToEnu(PlayerLocation(World));
			const auto Centre = Link.FrameToMap(P.x, P.y);
			East = Centre.east_m;
			North = Centre.north_m;
		}
	}

	bool Contains(double E, double N, double Radius = 6000.) const
	{
		return !Enabled() || (FMath::Abs(E-East) <= Radius && FMath::Abs(N-North) <= Radius);
	}

	bool Intersects(double E0, double N0, double E1, double N1, double Radius) const
	{
		return !Enabled() || (FMath::Max(E0,E1) >= East-Radius && FMath::Min(E0,E1) <= East+Radius &&
			FMath::Max(N0,N1) >= North-Radius && FMath::Min(N0,N1) <= North+Radius);
	}

	double East = 0.;
	double North = 0.;
};
