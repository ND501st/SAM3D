#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "Misc/App.h"
#include "SimWorldSubsystem.h"

// Bound the work done BEFORE actors, HISM buffers and collision bodies are allocated.
// Distances in this class are map metres. Unreal actor positions are centimetres.
struct FSimSceneryWindow
{
	// Cover every local placement out to 10 km, including a full tile at the edge.
	// The campaign and the observer map continue to use the entire district.
	static constexpr double TerrainReachM = 10000.;

	static bool Enabled()
	{
		static const bool bLocal = FParse::Param(FCommandLine::Get(), TEXT("SimLocalScenery"));
		return bLocal;
	}

	static FVector PlayerLocation(UWorld* World)
	{
		const auto* Sim = World ? World->GetSubsystem<USimWorldSubsystem>() : nullptr;
		if (!Sim || !Sim->IsScenarioRunning()) return FVector::ZeroVector;
		FVector Centre = Sim->GetUnitLocation();
#if WITH_DEV_AUTOMATION_TESTS
		// The single-sortie camera test can run with a small scenery budget.
		// Keep the departure field loaded during the patrol and the return.
		if (Enabled() && FApp::IsUnattended() && FParse::Param(FCommandLine::Get(), TEXT("SimSortieCheck")))
		{
			static TWeakObjectPtr<UWorld> CaptureWorld;
			static FVector Ramp = FVector::ZeroVector;
			if (CaptureWorld.Get() != World)
			{
				if (const FSimEntityState* Lead = Sim->FindEntityStateCached(99000))
				{
					Ramp = Lead->Location;
					CaptureWorld = World;
				}
			}
			if (CaptureWorld.Get() == World) return Ramp;
		}
		// Exercise streaming with the observer open without changing campaign positions.
		static const bool bCheck = FApp::IsUnattended() &&
			FParse::Param(FCommandLine::Get(), TEXT("SimSceneryReloadCheck"));
		if (bCheck)
		{
			const double T = World->GetRealTimeSeconds();
			if (T >= 4. && T < 14.) Centre.Y += 330000.;
			if (T >= 8. && T < 14.) Centre.X += 340000.;
		}
#endif
		return Centre;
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
