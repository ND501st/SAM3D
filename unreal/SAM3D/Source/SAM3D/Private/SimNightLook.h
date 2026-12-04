#pragma once

#include "CoreMinimal.h"

/**
 * How the night is shown (roadmap R8, docs/LIGHT.md section 8): the real light on the ground in lux (simcore's
 * SkyLuxOfSun and MoonLux, a moonless night 0.001 lux, a full moon high 0.25) to the light Unreal is given, in the
 * project's units (the sun 10 lux for about 100,000). Taken straight, the night is 18 to 26 stops below the day and far
 * below the auto exposure's floor: pitch black. The eye adapts some of the way and compresses the rest (brightness
 * goes roughly as a power of the light, Stevens), so the night's light is mapped by a power law between two anchors,
 * in stops from the mid grey the exposure shows at its floor: a moonless night `MoonlessStops` (dim: the horizon, the
 * vehicles' shapes), a full moon high `FullMoonStops` (dark but readable, never day). The exposure's floor is set in
 * EV100 (`FloorEv100`) so the outdoor view cannot brighten a night to day. Game values, tuned by eye against
 * -SimNightShots; the twilight runs into the day's light without a step.
 */
struct FSimNightLook
{
	double FloorEv100 = -4.0;
	double MoonlessStops = -5.5;
	double FullMoonStops = -2.0;
	double MoonlessLux = 0.001;
	double FullMoonLux = 0.25;

	/** The illuminance whose mid grey (albedo 0.18) the exposure shows as mid grey at its floor, in the project's lux. */
	double FloorMidGreyLux() const
	{
		// EV100 to the luminance the exposure takes for mid grey: L = 2^EV x 12.5 / 100 cd/m2; E = pi L / 0.18.
		return FMath::Pow(2.0, FloorEv100) * 0.125 * UE_DOUBLE_PI / 0.18;
	}

	/** The stops gained a stop of real light (the power law's exponent). */
	double Gamma() const
	{
		return (FullMoonStops - MoonlessStops) / FMath::Log2(FullMoonLux / MoonlessLux);
	}

	/** Real lux on the ground to the project's lux. */
	double EngineLux(double RealLux) const
	{
		if (RealLux <= 0.0)
		{
			return 0.0;
		}
		const double Stops = MoonlessStops + Gamma() * FMath::Log2(RealLux / MoonlessLux);
		return FloorMidGreyLux() * FMath::Pow(2.0, Stops);
	}

	/** A local light of RealCd candela (a torch), given in the project's candela so that at RefM metres it lights as the
	 *  mapping says; nearer and farther it falls as the square of the range. */
	double EngineCandela(double RealCd, double RefM = 3.0) const
	{
		return EngineLux(RealCd / (RefM * RefM)) * RefM * RefM;
	}

	/** The look in use: the sky actor's (its properties), or these defaults on a level without one. */
	static FSimNightLook& Current()
	{
		static FSimNightLook Look;
		return Look;
	}
};
