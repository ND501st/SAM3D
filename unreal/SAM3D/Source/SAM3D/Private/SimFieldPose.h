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

	// Work and prop transforms use the same simulation clock. A halted task freezes
	// its tool. Breathing and a glance towards the speaker continue at rest.
	static double Settle(double Seconds, double End)
	{
		const double U = FMath::Clamp(FMath::Min(Seconds, End - Seconds) / 2.4, 0., 1.);
		return U*U*(3.-2.*U);
	}
	static double LoadHeight(double Seconds)
	{
		return .87 + .18 * std::cos(Seconds*simcore::kTwoPi/9.);
	}
	// Partner contacts on the first mark. The other half of the cycle belongs to the player.
	static double Mallet(const simcore::FieldParty& F)
	{
		const double P=F.rhythm.Phase();
		const double Arc=FMath::Clamp((P-.14)/(P<.14 ? .14 : .30),-1.,1.);
		return .5-.5*FMath::Cos(Arc*simcore::kPi);
	}
	static double Carry(const simcore::FieldParty& F)
	{
		if (!F.rhythm.Active() || !F.rhythm.Lift()) return LoadHeight(F.site.unload_s);
		const double P=F.rhythm.Phase();
		const double U=FMath::Clamp(FMath::Min((P-.24)/.22,(.92-P)/.19),0.,1.);
		return .76+.32*U*U*(3.-2.*U);
	}
	static simcore::BodyPose Task(const simcore::MoverView& M, const simcore::BodyDims& D,
		const simcore::FieldParty& F, double Now, bool bGuest)
	{
		using PoseVector=simcore::Vec3;
		using A=simcore::FieldAct;
		const A Job=F.together ? F.task : A::Pause;
		const PoseVector Z{0.,0.,1.};
		const PoseVector Ahead{std::sin(M.yaw_m),std::cos(M.yaw_m),0.};
		const PoseVector Right{Ahead.y,-Ahead.x,0.};
		const bool bDig=Job==A::Dig;
		const bool bTimber=Job==A::Unload;
		const bool bRoof=Job==A::Roof;
		const bool bPost=Job==A::Post;
		const bool bTalk=Job==A::PostFirst || Job==A::PitFirst || Job==A::Relief;
		const bool bGame=Job==A::Sticks || Job==A::Dominoes;
		const bool bSign=bGuest && F.loan_here && Job==A::Relief;
		const double T=bDig ? F.site.dig_s : bTimber ? F.site.unload_s : bRoof ? F.site.roof_s :
			bPost ? F.site.post_s : Job==A::Machine ? F.site.plant_s : bTalk ? F.elapsed_s : Now;
		const double Breath=std::sin(Now*1.31+(bGuest ? .8 : 0.));
		const double Cycle=T*simcore::kTwoPi/(bDig ? 4.8 : 6.8);
		const double Bend=.5+.5*std::cos(Cycle);
		const double Sit=Job==A::Rest && F.place==4 ? Settle(F.elapsed_s,300.) : 0.;
		const double Reach=bGame ? FMath::Clamp(F.game.reply_s*2.,0.,1.) : bSign ? Settle(F.elapsed_s,45.) : 0.;
		const bool bRaise=bPost && T>=60. && T<210.;
		simcore::SeatFrame Seat;
		Seat.station=M.station;
		Seat.floor_z=M.feet_m.z;
		Seat.forward=Ahead;
		Seat.right=Right;
		Seat.hip=M.feet_m-Ahead*.37+Z*(.52+D.hip_above_seat_m);
		Seat.eye=Seat.hip+Z*(D.SittingEye()-D.hip_above_seat_m);
		simcore::BodyTargets Goal;
		Goal.standing=1.-Sit;
		Goal.stand_hip=M.feet_m+Z*(D.hip_frac*D.stature_m);
		Goal.stand_forward=Ahead;
		Goal.lean.crouch_m=Job==A::Clear ? .23-.13*Bend : bDig ? .09+.19*Bend : bTimber ? .1+.085*Bend :
			bPost && T<60. ? .19+.16*Bend : .015+.08*Reach;
		Goal.lean.forward_rad=bDig ? .36+.5*Bend : bTimber ? .25+.15*Bend :
			bPost && T<60. ? .65 : bRoof || bRaise ? -.09 : .045+.14*Sit+.016*Breath+.38*Reach;
		Goal.lean.twist_rad=bDig ? .21*std::sin(Cycle) : bTalk ? .07*std::sin(Cycle) : 0.;
		Goal.lean.side_rad=.018*std::sin(T*.73);
		Goal.look=true;
		const double Gaze=bDig ? .21 : bTimber ? Carry(F) : bPost && T<60. ? .44 :
			bRaise || bRoof ? 2.08 : bGame || bSign ? .87 : bTalk && T<19. ? .99 : 1.53-.43*Sit;
		Goal.look_at=M.feet_m+Ahead*(bDig ? .7 : 1.35)+Z*Gaze+Right*(.12*std::sin(T*.62));
		Goal.nod_rad=bTalk && T>19. && T<23. ? .105*std::sin(5.*T) : .016*Breath;
		for (int32 I=0;I<2;++I)
		{
			const double Side=I==0 ? -1. : 1.;
			auto& W=Goal.hand[I];
			W.dir=Ahead;
			W.up=Z;
			W.shape=simcore::HandShape::Rest;
			Goal.hand_set[I]=true;
			if (bTimber)
			{
				W.wrist=M.feet_m+Ahead*.405+Right*(.28*Side)+Z*(Carry(F)-.049);
				W.shape=simcore::HandShape::Grip;
			}
			else if (Job==A::Clear)
			{
				W.wrist=M.feet_m+Ahead*(.38+.11*Bend)+Right*(.26*Side)+Z*(.63+.26*Bend);
				W.shape=simcore::HandShape::Grip;
			}
			else if (bGuest && bRoof)
			{
				W.wrist=M.feet_m+Ahead*.42+Right*(.24*Side)+Z*(1.44+.04*Breath);
				W.shape=simcore::HandShape::Grip;
			}
			else if (F.rhythm.Active() && !F.rhythm.Lift() && I==1)
			{
				const double Swing=Mallet(F);
				W.wrist=M.feet_m+Ahead*(.46-.18*Swing)+Right*.24+Z*((bRoof ? 1.22 : .91)+.46*Swing);
				W.dir=Ahead;
				W.shape=simcore::HandShape::Grip;
			}
			else if (bRoof || bRaise || bPost)
			{
				const double H=bRaise && F.rhythm.Active() ? 1.17+1.87*(Carry(F)-.76) :
					bRoof || bRaise ? 1.78+.13*std::sin(Cycle+Side) :
					T<60. ? .50+.13*std::cos(Cycle+Side) : .95;
				W.wrist=M.feet_m+Ahead*.425+Right*(.22*Side)+Z*H;
				W.shape=simcore::HandShape::Grip;
			}
			else if (Job==A::Machine && I==1)
			{
				W.wrist=M.feet_m+Ahead*(.28+.12*std::cos(Cycle))+Right*.28+Z*(1.61+.20*std::sin(Cycle));
				W.dir=(Z+Ahead*.38).Normalized();
				W.up=-Ahead;
			}
			else if ((bGame || bSign || (bTalk && T<17.)) && I==1)
			{
				const double H=F.site.Post() ? 1.01 : .84;
				W.wrist=M.feet_m+Ahead*(.33+.26*Reach)+Right*(.1+.075*std::sin(Cycle))+Z*H;
				W.shape=simcore::HandShape::Point;
			}
			else
			{
				const PoseVector Relax=M.feet_m+Ahead*(.068+.022*Breath)+Right*(Side*.267)+Z*(.82+.012*Breath);
				const PoseVector Knee=Seat.hip+Ahead*.39+Right*(Side*.18)+Z*.04;
				W.wrist=Relax+(Knee-Relax)*Sit;
				W.dir=(-Z+Ahead*(.18+.91*Sit)).Normalized();
				W.up=Right*Side;
			}
		}
		auto Pose=simcore::SolveBody(Seat,D,Goal);
		if (bDig) FSimFieldPose(T).Grip(Pose,M,D);
		return Pose;
	}
};
