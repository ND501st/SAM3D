#pragma once

#include "CoreMinimal.h"

// Draw one fixed step behind the sim. Pauses, teleports and new actors start at the current sample.
struct FSimRoadPose
{
	double Time = -1.;
	double Span = 0.;
	FVector Start = FVector::ZeroVector;
	FVector End = FVector::ZeroVector;
	double StartYaw = 0., EndYaw = 0.;

	void Sample(FVector& At, double& Yaw, double T, double RenderTime, bool bReset)
	{
		if (bReset || Time < 0. || T < Time || T-Time > .25 || FVector::DistSquared(End, At) > 2500.*2500.)
		{
			Time = T;
			Start = End = At;
			StartYaw = EndYaw = Yaw;
			Span = 0.;
			return;
		}
		if (T > Time)
		{
			Start = End;
			StartYaw = EndYaw;
			End = At;
			EndYaw = Yaw;
			Span = T-Time;
			Time = T;
		}
		if (Span <= 0.) return;
		const double Blend = FMath::Clamp((RenderTime - Time)/Span, 0., 1.);
		At = FMath::Lerp(Start, End, Blend);
		Yaw = StartYaw + Blend*FMath::FindDeltaAngleDegrees(StartYaw, EndYaw);
	}
};
