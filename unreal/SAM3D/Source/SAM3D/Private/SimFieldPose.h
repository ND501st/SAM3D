#pragma once

#include "SimCoreIncludes.h"

// Presentation only. A common shovel axis for the handle and both wrists,
// measured from the worker's feet. A slow bite, lift, tip and return.
struct FSimFieldPose
{
	double Lift;
	double Tilt;

	explicit FSimFieldPose(double WorkSeconds)
	{
		const double Cycle = WorkSeconds * simcore::kTwoPi / 4.8;
		Lift = .16 * (1. - std::cos(Cycle));
		Tilt = .27 + .16 * std::sin(Cycle);
	}

	simcore::Vec3 Handle(const simcore::Vec3& Feet, const simcore::Vec3& Forward, double Height) const
	{
		return Feet + Forward * (.73 - std::sin(Tilt) * Height) +
			simcore::Vec3{0., 0., Lift + std::cos(Tilt) * Height};
	}

	void Grip(simcore::BodyPose& P, const simcore::MoverView& View, const simcore::BodyDims& Dims) const
	{
		const simcore::Vec3 Forward{std::sin(View.yaw_m), std::cos(View.yaw_m), 0.};
		for (int I = 0; I < 2; ++I)
		{
			const double Side = I == 0 ? -1. : 1.;
			const auto Wrist = Handle(View.feet_m, Forward, I == 0 ? .86 : 1.21);
			const auto Pole = (P.torso.right * Side - P.torso.up - Forward * .3).Normalized();
			const auto Ik = simcore::TwoBoneIk(P.shoulder[I], Wrist, Dims.UpperArm(), Dims.Forearm(), Pole);
			P.elbow[I] = Ik.mid;
			P.wrist[I] = Ik.end;
			P.hand_dir[I] = Forward;
			P.hand_shape[I] = simcore::HandShape::Grip;
		}
	}
};
