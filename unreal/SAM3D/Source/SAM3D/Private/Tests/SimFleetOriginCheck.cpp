// Opt-in integration check against the actual director-spawned art. Runs only in an
// unattended diagnostic game. It never pushes a synthetic event into the simulation.
#include "SimFxImpl.h"
#include "SimFleetBody.h"
#include "SAM3D.h"

#if WITH_DEV_AUTOMATION_TESTS
void SimCheckFleetOrigins(FSimFxWorld& Live)
{
	using simcore::fx::EventKind;
	auto Test = MakeUnique<FSimFxWorld>();
	Test->Sim = Live.Sim;
	Test->Tune = Live.Tune;
	Test->Fleet = Live.Fleet;
	Test->Fleet.Cycle.Reset();
	Test->Now = 1.;
	TSet<FString> Models;
	TSet<USimFleetBody*> Seen;
	int32 Bad = 0, Guns = 0, Shells = 0, Launchers = 0;
	// Deliberately put the feed's group position well outside every test socket.
	for (const auto& Member : Test->Fleet.Members)
	{
		USimFleetBody* Rig = Member.Rig.Get();
		if (!Rig || !Rig->CanPoseForEffect() || Seen.Contains(Rig))
		{
			++Bad;
			continue;
		}
		Seen.Add(Rig);
		const FVector Root = Rig->GetComponentLocation();
		const FTransform Base = Rig->GetComponentTransform();
		const FString Source = Member.Individual.IsEmpty() ? Member.Group : Member.Individual;
		const bool bLaunch = Member.bLauncher;
		const bool bShell = Member.Model == TEXT("ks30_gun");
		const int32 Hidden = Rig->HiddenProps();
		FVector OldTip;
		bool bOK = Rig->PoseForEffect(Root - FVector(90000.,45000.,-12000.), bLaunch, false, OldTip);
		bOK &= Test->Fleet.Pick(Source, !bLaunch) == nullptr;
		bOK &= Test->Fleet.Pick(Source + TEXT("_missing"), bLaunch) == nullptr;
		simcore::fx::Event E;
		E.kind = bLaunch ? EventKind::SamLaunch : bShell ? EventKind::FlakBurst : EventKind::GunPass;
		E.t_s = 1.;
		E.end_t_s = 6.;
		E.seq = Seen.Num();
		E.source = TCHAR_TO_UTF8(*Source);
		E.weapon = bShell ? "ks30" : bLaunch ? "kub" : "zu23";
		E.position = Test->ToE(Root + FVector(-3300.,1900.,0.));
		E.aim = Test->ToE(Root + FVector(90000.,45000.,12000.));
		FVector Expected;
		bOK &= Rig->PoseForEffect(Test->ToU(E.aim), bLaunch, false, Expected);
		bOK &= Rig->HiddenProps() == Hidden && FVector::DistSquared2D(OldTip, Expected) > 100.;
		Test->OnEvent(E);
		FVector Drawn = FVector::ZeroVector;
		if (bLaunch && !Test->Missiles.IsEmpty() && !Test->Bursts.IsEmpty())
		{
			++Launchers;
			const FSimFxMissile& M = Test->Missiles.Last();
			Drawn = Test->ToU(M.P0);
			bOK &= M.Launcher.Get() == Rig && M.Source == Source && Drawn.Equals(Test->Bursts.Last().Pos, 1.);
			bOK &= Rig->HiddenProps() == Hidden + 1;
		}
		else if (!bLaunch && !Test->GunPasses.IsEmpty())
		{
			FSimFxGunPass& G = Test->GunPasses.Last();
			if (bShell && !G.Rounds.IsEmpty() && G.Rounds[0].FlashPosition.IsSet())
			{
				++Shells;
				Drawn = G.Rounds[0].FlashPosition.GetValue();
				bOK &= (G.Rounds[0].Muzzle-E.position).LengthSquared() < 1.e-8;
			}
			else
			{
				++Guns;
				Test->UpdateGunPasses();
				Drawn = G.SiteU;
				const int32 Count = Member.Model == TEXT("zsu_23_4") ? 4 : Member.Model == TEXT("zu23") ? 2 : 1;
				bOK &= G.Tips.Num() == Count;
				for (const auto& Round : G.Rounds)
				{
					const FVector Point = Test->ToU(Round.Muzzle);
					bOK &= G.Tips.ContainsByPredicate([&](const FVector& Tip){return Tip.Equals(Point, 1.);});
				}
				// A second frame with a changed presentation endpoint must actually turn the part.
				G.AimFallback = Test->ToE(Root + FVector(-45000.,90000.,12000.));
				Test->UpdateGunPasses();
				bOK &= !Drawn.Equals(G.SiteU, 1.);
			}
			bOK &= G.Mount.Get() == Rig;
		}
		else bOK = false;
		bOK &= Base.Equals(Rig->GetComponentTransform(), .001) && Drawn.Equals(Expected, 1.);
		bOK &= FVector::Dist(Drawn, Test->ToU(E.position)) > 1000.;
		if (!Models.Contains(Member.Model) || !bOK)
		{
			UE_LOG(LogSAM3D, Display, TEXT("Fleet check %s source=%s model=%s socketErrorCm=%.3f turnCm=%.2f"),
				bOK ? TEXT("PASS") : TEXT("FAIL"), *Source, *Member.Model, FVector::Dist(Drawn,Expected), FVector::Dist(OldTip,Expected));
		}
		if (!bOK) ++Bad;
		Models.Add(Member.Model);
		Test->Missiles.Reset();
		Test->Bursts.Reset();
		Test->GunPasses.Reset();
	}
	Test->Fleet.Clear();
	if (Test->Fleet.Pick(TEXT("osa_22/1"), true)) ++Bad;
	UE_LOG(LogSAM3D, Display, TEXT("Fleet probe models=%d rigs=%d launches=%d gunPasses=%d flak=%d errors=%d"),
		Models.Num(), Seen.Num(), Launchers, Guns, Shells, Bad);
}
#endif
