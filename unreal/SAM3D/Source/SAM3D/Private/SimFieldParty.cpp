#include "SimOsaVehicle.h"
#include "SimFieldBook.h"
#include "SimPlayerMouse.h"

#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "SimBasicModels.h"
#include "SimFieldPlant.h"
#include "SimMapActor.h"
#include "Components/PointLightComponent.h"
#include "SimFieldPose.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "SAM3D.h"
#include "UnrealClient.h"
#include "SimViewComponent.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "EngineUtils.h"
#include "SimPositionWork.h"
#include "Camera/CameraActor.h"
#endif

// While a foot is on the ground the walker stays in the map frame. Actor-relative
// feet alone used to carry a dismounted player along with a departing vehicle.
void ASimOsaVehicle::KeepGroundPosition(USimWorldSubsystem* Sim)
{
	const auto* R = Sim->GetScenarioRunner();
	if (!R || Body != EBodyMode::Ground)
	{
		bGroundFixed = false;
		return;
	}
	const auto Pose = R->Pose();
	if (bGroundFixed)
	{
		simcore::VehiclePose Previous;
		Previous.origin = {LastGroundOrigin.X, LastGroundOrigin.Y, LastGroundOrigin.Z};
		Previous.heading_rad = LastGroundHeading;
		OutFeet = FromBodyM(Pose.ToBody(Previous.ToEnu(ToBodyM(OutFeet))));
		BodyYawDeg = FRotator::NormalizeAxis(BodyYawDeg + FMath::RadiansToDegrees(LastGroundHeading - Pose.heading_rad));
		OutFeet.Z = GroundZ(OutFeet);
	}
	LastGroundOrigin = FVector(Pose.origin.x, Pose.origin.y, Pose.origin.z);
	LastGroundHeading = Pose.heading_rad;
	bGroundFixed = true;
}

void ASimOsaVehicle::HandleField(APlayerController* Pc, USimWorldSubsystem* Sim)
{
	auto* R = Sim->GetScenarioRunner();
	if (!Pc || !R || !bInCabin || bMenuOpen || bAtJournal || bHeldMapOpen || bViewOverride || Views->IsFreeCamera()) return;
#if WITH_DEV_AUTOMATION_TESTS
	// Exercise the normal campaign and the seat's own sheet, with saving suppressed by SimMenuTest.
	static FString Folder;
	static const bool bRosterCheck=FApp::IsUnattended() && FParse::Param(FCommandLine::Get(),TEXT("SimRosterCheck")) &&
		FParse::Value(FCommandLine::Get(),TEXT("SimMenuTest="),Folder);
	if (bRosterCheck && Sim->IsCampaign() && bHoldingSeat)
	{
		static int32 Pass=0;
		static int32 Finish=0;
		Sim->SetTimeScale(32.f);
		bFieldOpen=true;
		const auto& Sheet=R->Party();
		if (!Pass && R->Time()>90. && Sheet.campaign)
		{
			FScreenshotRequest::RequestScreenshot(FPaths::Combine(Folder,TEXT("on-watch.png")),false,false);
			UE_LOG(LogSAM3D,Log,TEXT("Watch slip   %s"),UTF8_TO_TCHAR(Sheet.roster.c_str()));
			Pass=1;
		}
		if (Pass==1 && Sheet.off_watch)
		{
			FScreenshotRequest::RequestScreenshot(FPaths::Combine(Folder,TEXT("relieved.png")),false,false);
			UE_LOG(LogSAM3D,Log,TEXT("Relief reached crew   %s"),UTF8_TO_TCHAR(Sheet.roster.c_str()));
			Pass=2;
		}
		static bool bNapped=false;
		static bool bChecked=false;
		static bool bEntered=false;
		if (Pass==2 && Sheet.off_watch && !bNapped && R->Time()>7320.)
		{
			const auto Reason=R->FieldOrder(TCHAR_TO_UTF8(*StationId),simcore::FieldAct::Nap);
			if (Reason.empty()) bNapped=true;
		}
		if (Pass==2 && !Sheet.off_watch && ++Finish>6)
		{
			const auto* Person=R->RestBook().Get(TCHAR_TO_UTF8(*StationId));
			if (!bNapped || !Person || Person->chair_s<121. || Person->Sleeping() ||
				Person->credited_s<=0. || Person->credited_s>.401*Person->chair_s)
			{
				UE_LOG(LogSAM3D,Error,TEXT("Chair nap was not credited correctly"));
			}
			else
				UE_LOG(LogSAM3D,Log,TEXT("Chair nap passed   %.1f s slept   %.1f s credited"),Person->chair_s,Person->credited_s);
			UE_LOG(LogSAM3D,Log,TEXT("Campaign roster passed   %.1f s"),R->Time());
			Pass=3;
		}
		if (Pass==3 && Sim->GetGroundMap())
		{
			auto* Map=Sim->GetGroundMap();
			for (const auto& Bay:R->LocalPositions().stands)
			{
				if (Bay.dug<.999 || (Bay.point-R->UnitPosition()).HorizontalLength()>28.) continue;
				if (!bChecked)
				{
					int32 Good=0;
					for (double Y:{-17.,-11.,-5.,0.,5.,11.,17.})
					{
						const auto Q=Bay.Frame().ToEnu({.35,Y,0.});
						const FVector At=USimWorldSubsystem::EnuToUnreal(Q);
						FVector Drawn,Roll;
						if (Map->DrawnGroundAt(At,Drawn) && Map->GroundAt(At,Roll) && FMath::Abs(Drawn.Z-Roll.Z)<4.)
							++Good;
					}
					if (Good==7)
					{
						UE_LOG(LogSAM3D,Log,TEXT("Drive surface passed   seven samples   depth %.2f m"),Bay.Depth());
						bChecked=true;
					}
				}
				if (R->LaneVehicle() && Bay.Fits(R->UnitPosition()) && bChecked && !bEntered)
				{
					UE_LOG(LogSAM3D,Log,TEXT("Guided drive passed   %.1f s   %s"),R->Time(),UTF8_TO_TCHAR(R->LaneSlip().c_str()));
					bEntered=true;
					Finish=0;
				}
			}
			if (bEntered)
			{
				static TWeakObjectPtr<ACameraActor> SurveyCam;
				if (!SurveyCam.IsValid()) SurveyCam=GetWorld()->SpawnActor<ACameraActor>();
				++Finish;
				bFieldOpen=false;
				const int32 Take=(Finish-1)/24;
				const FName Mark(Take==0 ? TEXT("FarmBarn") : TEXT("FarmHouse"));
				for (TActorIterator<ASimPositionWork> It(GetWorld()); It && Take<3; ++It)
				{
					if (Take==2 ? ((It->GetActorLocation()-GetActorLocation()).Size2D()>500. || It->ActorHasTag(FName(TEXT("FarmBarn")))) :
						!It->ActorHasTag(Mark)) continue;
					const FVector Eye=Take==0 ? FVector(-1870.,-350.,250.) :
						Take==1 ? FVector(-300.,-50.,155.) : FVector(-2020.,900.,930.);
					const FVector TargetPoint=Take==2 ? FVector(0.,0.,85.) : FVector(190.,0.,127.);
					const FTransform Frame=It->GetActorTransform();
					if (SurveyCam.IsValid())
					{
						SurveyCam->SetActorLocationAndRotation(Frame.TransformPosition(Eye),
							Frame.TransformVector(TargetPoint-Eye).Rotation());
						Pc->SetViewTarget(SurveyCam.Get());
					}
					if (Finish%24==22)
					{
						const FString Shot=Take==0 ? TEXT("barn.png") : Take==1 ? TEXT("office.png") : TEXT("bay.png");
						FScreenshotRequest::RequestScreenshot(FPaths::Combine(Folder,Shot),false,false);
						UE_LOG(LogSAM3D,Log,TEXT("Surveyed interior or bay   %s"),*Shot);
					}
					break;
				}
				if (Finish>73) FGenericPlatformMisc::RequestExit(false);
			}
		}
		if (R->Time()>31500. && !bEntered)
		{
			UE_LOG(LogSAM3D,Error,TEXT("No completed drive in the campaign check"));
			FGenericPlatformMisc::RequestExit(false);
		}
		return;
	}
	// Real fixed-step run for the quiet drill. Uses the sheet's own actions and camera
	// hand-off. No accelerated project values or invented crew positions.
	static FString Capture;
	static const bool bCheck = FParse::Value(FCommandLine::Get(), TEXT("SimFieldCheck="), Capture);
	if (bCheck && (R->Def().id == "field_detail" || R->Def().id == "field_osa") && bHoldingSeat)
	{
		using A = simcore::FieldAct;
		static int32 Phase = 0;
		static int32 Frames = 0;
		static int32 Hold = 0;
		static bool bPhoto = false;
		if (Hold > 0) { --Hold; return; }
		++Frames;
		static int32 FootProbe=0;
		static double TestYaw=0.;
		if (FParse::Param(FCommandLine::Get(),TEXT("SimLookCheck")))
		{
			if (Frames==4) { TestYaw=LookYawDeg; SimPlayerMouse::Nudge(Pc); }
			if (Body==EBodyMode::Ground && Phase==1 && R->Party().together && FootProbe<5)
			{
				if (++FootProbe==1) { TestYaw=BodyYawDeg; SimPlayerMouse::Nudge(Pc); }
				if (FootProbe<5) return;
			}
			if (Frames==10 || (Phase==1 && FootProbe==5))
			{
				const double Moved=(Frames==10 ? LookYawDeg : BodyYawDeg)-TestYaw;
				if (FMath::Abs(Moved)<.001 || !SimPlayerMouse::Captured(Pc))
					{ UE_LOG(LogSAM3D,Error,TEXT("Mouse check failed in body mode %d  movement %.2f"),int32(Body),Moved); }
				else
					{ UE_LOG(LogSAM3D,Log,TEXT("Mouse check passed %s  movement %.2f"),Frames==10 ? TEXT("cabin") : TEXT("walking"),Moved); }
			}
		}
		if (Frames < 15 || Phase < 0) return;
		const std::string FieldSeat = TCHAR_TO_UTF8(*StationId);
		const auto& Detail = R->Party();
		auto Fail = [](const FString& Reason)
		{
			UE_LOG(LogSAM3D, Error, TEXT("Field check failed at %d   %s"), Phase, *Reason);
			Phase = -1;
			FGenericPlatformMisc::RequestExit(false);
		};
		auto Photo = [](const TCHAR* Name)
		{
			if (bPhoto) { bPhoto = false; return false; }
			bPhoto = true;
			FScreenshotRequest::RequestScreenshot(FPaths::Combine(Capture, Name), false, false);
			UE_LOG(LogSAM3D, Log, TEXT("Field check   %s"), Name);
			return true;
		};
		auto Order = [&](A Action)
		{
			const std::string Error = R->FieldOrder(FieldSeat, Action);
			if (!Error.empty()) { Fail(UTF8_TO_TCHAR(Error.c_str())); return; }
			if (R->Mover(FieldSeat)->Moving()) StartGuide();
			++Phase;
		};
		if (R->Finished()) { Fail(TEXT("Clock expired")); return; }
		if (Phase>0 && Phase<22 && !Detail.Active()) { Fail(UTF8_TO_TCHAR(Detail.note.c_str())); return; }
		if (Phase>0 && Phase<22 && (!Detail.together || Body!=EBodyMode::Ground)) return;
		// Opt-in development check. Play both rhythms at 1x before resuming
		// the normal fast-forward drill. Do not synthesize completed work.
		const bool bHands=FApp::IsUnattended() && FParse::Param(FCommandLine::Get(),TEXT("SimHandsCheck"));
		static int32 Lessons=0;
		if (bHands && (Phase==4 || Phase==5) && Lessons<Phase-3 && Detail.task==A::Post)
		{
			if (!Detail.rhythm.Active())
			{
				Sim->SetTimeScale(1.f);
				const auto Error=R->FieldOrder(FieldSeat,A::Rhythm);
				if (!Error.empty()) Fail(UTF8_TO_TCHAR(Error.c_str()));
				BodyPitchDeg=Detail.rhythm.Lift() ? 3. : -13.;
				return;
			}
			const auto& Play=Detail.rhythm;
			if (Play.missed>2) { Fail(TEXT("Could not follow partner")); return; }
			if (Play.matched==2)
			{
				UE_LOG(LogSAM3D,Log,TEXT("Work rhythm passed  %s    %d matches"),Play.Lift() ? TEXT("lift") : TEXT("hammer"),Play.matched);
				R->FieldOrder(FieldSeat,A::Assist);
				++Lessons;
				BodyPitchDeg=-15.;
				Sim->SetTimeScale(32.f);
				return;
			}
			const double P=Play.Phase();
			static int32 Plates=0;
			if (Play.matched==1 && P>.50 && P<.57 && !Play.tried && Plates==Lessons)
			{
				++Plates;
				Photo(Play.Lift() ? TEXT("03c-carry.png") : TEXT("03b-hammer.png"));
				bPhoto=false;
			}
			if (!Play.tried && !Play.held && P>=(Play.Lift() ? .3 : .57)) R->FieldOrder(FieldSeat,A::Beat);
			if (Play.held && P>.74) R->LowerFieldLoad(FieldSeat);
			return;
		}
		static bool bDepotPhoto=false;
		if (bHands && Phase==7 && Detail.haul.Coming() && !bDepotPhoto)
		{
			FieldPage=2;
			Photo(TEXT("04a-depot.png"));
			bDepotPhoto=true; bPhoto=false;
			UE_LOG(LogSAM3D,Log,TEXT("Depot road   %.1f m   %.1f s"),Detail.haul.road.length_m,Detail.haul.road.time_s);
		}
		if (Phase==7 && !Detail.haul.Coming() && Detail.journey.state==simcore::FieldJourney::State::Loading) bPhoto=false;
		if (Phase==9 && Detail.task==A::Unload && Detail.site.unload_s>30. && !bPhoto)
			Photo(TEXT("05b-unload.png"));
		if (Phase==17 && Detail.task==A::Rest && Detail.elapsed_s>120. && !bPhoto)
			Photo(TEXT("07a-rest.png"));
		if (Phase==3 && Detail.loan_here && Detail.elapsed_s>20. && !bPhoto) Photo(TEXT("03-handover.png"));
		if (Phase==12 && (Detail.task==A::Dig || Detail.task==A::Machine) && !bPhoto &&
			(!Detail.linked || Detail.site.plant_s>170.)) Photo(TEXT("06-excavation.png"));
		if (Phase>0 && Phase<22 && Detail.task!=A::Pause && !Detail.Playing()) return;
		switch (Phase)
		{
		case 0:
			bFieldOpen=true;
			Sim->SetTimeScale(32.f);
			{
				static bool bFirst=true;
				if (bFirst)
				{
					bFirst=false;
					Photo(TEXT("01-detail.png"));
					bPhoto=false;
					return;
				}
				// The chief may have gone out on his survey before the
				// player takes the seat. Wait for the actual mover to return.
				if (Detail.linked || Sim->IsBatteryLink())
				{
					const auto* Chief=R->Mover("commander");
					if (!Chief || Chief->Moving() || Chief->Place()!=simcore::BodyPlace::Seated)
					{
						if (R->Time()>900.) Fail(TEXT("Chief did not return from survey"));
						return;
					}
					UE_LOG(LogSAM3D,Log,TEXT("Chief back aboard at %.1f s"),R->Time());
				}
				Order(A::Right);
				break;
			}
		case 1:
			if (!Detail.lane || !FieldRoot.IsValid()) { Fail(TEXT("No lorry lane or scenery")); return; }
			BodyYawDeg=90.; BodyPitchDeg=-18.;
			Order(A::PostFirst);
			break;
		case 2:
			if (Photo(TEXT("02-brief.png"))) return;
			BodyYawDeg=-152.; BodyPitchDeg=-15.;
			if (Detail.linked) Order(A::Relief); else ++Phase;
			break;
		case 3:
			bPhoto=false;
			if (Detail.linked && !Detail.site.joint) { Fail(TEXT("No signed work sheet")); return; }
			BodyYawDeg=90.; Order(A::Post); break;
		case 4: Order(A::Post); break;
		case 5: Order(A::Post); Hold=40; break;
		case 6: if (Photo(TEXT("04-canvas.png"))) return; Order(A::Call); break;
		case 7:
			if (Detail.journey.Draw() && !Detail.Parked() && !bPhoto)
			{
				FieldPage=2;
				Photo(TEXT("04b-stores.png"));
				UE_LOG(LogSAM3D,Log,TEXT("Lorry travelling   %.1f m   %s"),Detail.journey.along_m,
					Detail.journey.from_road ? TEXT("road") : TEXT("holding point"));
			}
			if (!Detail.Parked() || !WorksTruck.IsValid()) return;
			FieldPage=0;
			bPhoto=false;
			BodyYawDeg=139.; BodyPitchDeg=-5.; Hold=8; ++Phase; break;
		case 8: if (Photo(TEXT("05-timber.png"))) return; BodyPitchDeg=-27.; Order(A::Unload); break;
		case 9: bPhoto=false; Order(A::Dig); break;
		case 10:
			if (Detail.linked) { BodyYawDeg=31.; BodyPitchDeg=-2.; Order(A::Request); }
			else ++Phase;
			break;
		case 11:
			if (Detail.linked && !Detail.OnSite()) return;
			if (Detail.linked && !bPhoto && !FMath::IsNearlyEqual(BodyYawDeg,32.,.01)) { BodyYawDeg=32.; BodyPitchDeg=-1.; Hold=8; return; }
			if (Detail.linked && Photo(TEXT("05a-arrival.png"))) return;
			if (Detail.linked)
			{
				UE_LOG(LogSAM3D,Log,TEXT("Excavator route   %.1f m   %s"),Detail.journey.arc.back(),
					Detail.journey.from_road ? TEXT("road") : TEXT("holding point"));
			}
			Order(Detail.linked ? A::Machine : A::Dig);
			Hold=30; break;
		case 12:
			bPhoto=false;
			if (Detail.machine) return;
			Order(A::Dig); break;
		case 13: Order(A::Roof); Hold=210; break;
		case 14:
			if (!Detail.site.Roof()) { Fail(TEXT("Roof incomplete")); return; }
			Order(A::Enter); Hold=7; break;
		case 15:
		{
			auto* Map = Sim->GetGroundMap();
			if (!Map) { Fail(TEXT("No ground map")); return; }
			// Query the actual triangle buffers, separately from the walker's
			// height function. Check the approach, the ramp and the floor.
			for (double Y : {3.5,5.75,8.2,9.5,10.7})
			{
				const auto Q = Detail.site.frame.ToEnu({-.67,Y,0.});
				const FVector At=USimWorldSubsystem::EnuToUnreal(Q);
				FVector Drawn,Walk;
				if (!Map->DrawnGroundAt(At,Drawn) || !Map->GroundAt(At,Walk) || FMath::Abs(Drawn.Z-Walk.Z)>4.)
				{
					Fail(FString::Printf(TEXT("Ground mismatch at %.2f"),Y)); return;
				}
				UE_LOG(LogSAM3D,Log,TEXT("Cut check %.2f    surface %.2f    drawn %.2f"),Y,Walk.Z,Drawn.Z);
			}
			const FVector Feet=GetActorTransform().TransformPosition(OutFeet);
			const auto P=Detail.site.frame.ToBody(USimWorldSubsystem::UnrealToEnu(Feet));
			if (P.y<9. || P.y>10. || Detail.site.Floor(P.x,P.y)>-1.8) { Fail(TEXT("Not inside")); return; }
			BodyYawDeg=31.; BodyPitchDeg=-10.; Hold=9;
			++Phase; break;
		}
		case 16:
			if (Photo(TEXT("07-interior.png"))) return;
			BodyYawDeg=90.; BodyPitchDeg=-11.;
			Order(A::Rest); Hold=22; break;
		case 17:
		{
			static bool bFaceRamp=false;
			if (!bFaceRamp) { bFaceRamp=true; bPhoto=false; BodyYawDeg=151.; BodyPitchDeg=-7.; Hold=7; return; }
			static int32 Damage=0;
			if (!Damage && Photo(TEXT("08-doorway.png"))) return;
			if (bHands && Detail.linked && !Damage)
			{
				// Only in the opt-in test, apply the same event as an in-game
				// impact to the middle bay. Normal practice is always quiet.
				R->FieldImpact(Detail.site.Point(4),6.);
				if (Detail.site.broken!=2 || Detail.site.Roof() || !Detail.site.Debris() || !Detail.site.reissue)
					{ Fail(TEXT("Middle bay remained intact")); return; }
				BodyPitchDeg=64.; BodyYawDeg=90.;
				Damage=1;
				Hold=15;
				return;
			}
			if (Damage==1)
			{
				if (Detail.shaken_s>0.) return;
				if (Photo(TEXT("08b-breach.png"))) return;
				UE_LOG(LogSAM3D,Log,TEXT("Breach check passed  middle bay   other bays standing"));
				BodyPitchDeg=-7.; BodyYawDeg=151.;
				Damage=2;
			}
			Order(A::Leave); Hold=10; break;
		}
		case 18: BodyYawDeg=90.; BodyPitchDeg=-35.; Order(A::Dominoes); Hold=7; break;
		case 19: if (Photo(TEXT("09-dominoes.png"))) return; Order(A::Pause); break;
		case 20: Order(A::Sticks); Hold=6; break;
		case 21:
			if (Photo(TEXT("10-matches.png"))) return;
			if (Detail.Playing()) { Order(A::Pause); --Phase; bPhoto=true; break; }
			Order(A::Return); break;
		case 22:
			if (Body!=EBodyMode::Seat) return;
			for (const auto& H : R->Hatches()) if (H.second) return;
			UE_LOG(LogSAM3D,Log,TEXT("Field check passed   %.1f s   crew aboard, hatches shut"), R->Time());
			Phase=-1;
			FGenericPlatformMisc::RequestExit(false);
			break;
		}
		return;
	}
#endif

	const auto& Current=R->Party();
	if (Current.rhythm.Active() && Current.leader==TCHAR_TO_UTF8(*StationId) && bHoldingSeat &&
		!Sim->IsMirrorOnly() && !Sim->IsSimPaused())
	{
		if (Pc->WasInputKeyJustReleased(EKeys::Slash)) R->LowerFieldLoad(Current.leader);
		if (!bFieldOpen || Sim->GetTimeScale()>1.01f || Pc->WasInputKeyJustPressed(EKeys::Semicolon) ||
			Pc->WasInputKeyJustPressed(EKeys::O) || Pc->WasInputKeyJustPressed(EKeys::G) ||
			Pc->WasInputKeyJustPressed(EKeys::M) || Pc->WasInputKeyJustPressed(EKeys::V))
			R->FieldOrder(Current.leader,simcore::FieldAct::Assist);
	}
	if (Pc->WasInputKeyJustPressed(EKeys::O) || Pc->WasInputKeyJustPressed(EKeys::G) ||
		Pc->WasInputKeyJustPressed(EKeys::M) || Pc->WasInputKeyJustPressed(EKeys::V))
	{
		bFieldOpen=false;
		return;
	}
	if (Pc->WasInputKeyJustPressed(EKeys::Semicolon))
	{
		bFieldOpen = !bFieldOpen;
		FieldPage=0;
		FieldLastTask=INDEX_NONE;
		FieldNotice.Reset();
		FieldPick = 0;
	}
	if (!bFieldOpen) return;
	const auto& F = R->Party();
	if (F.Active() && F.leader!=TCHAR_TO_UTF8(*StationId)) { bFieldOpen=false; return; }
	if (FieldLastTask!=int32(F.task) || Pc->WasInputKeyJustPressed(EKeys::BackSpace))
	{
		FieldPage=FieldPick=0;
		FieldNotice.Reset();
		FieldLastTask=int32(F.task);
	}
	const FSimFieldBook Book(F,FieldPage,R,TCHAR_TO_UTF8(*StationId));
	const int32 N=Book.Rows.Num();
	if (!N) return;
	FieldPick = FMath::Clamp(FieldPick, 0, N - 1);
	const int32 Delta = int32(Pc->WasInputKeyJustPressed(EKeys::Period)) - int32(Pc->WasInputKeyJustPressed(EKeys::Comma));
	if (Delta)
	{
		FieldPick = (FieldPick + Delta + N) % N;
		FieldNotice.Reset();
	}
	if (!Pc->WasInputKeyJustPressed(EKeys::Slash)) return;
	const auto& Row=Book.Rows[FieldPick];
	if (Row.Target>=0)
	{
		FieldPage=Row.Target;
		FieldPick=0;
		FieldNotice.Reset();
		return;
	}
	if (!bHoldingSeat || !R->HasVehicle() || Sim->IsMirrorOnly() || Sim->IsTutorialStrict() || Sim->IsSimPaused())
	{
		FieldNotice = TEXT("Take a seat in a running local mission outside a guided lesson");
		return;
	}
	if (Body == EBodyMode::Guided)
	{
		FieldNotice = TEXT("Finish the walk first   F to board");
		return;
	}
	ReportBody(Sim);
	const std::string FieldSeat = TCHAR_TO_UTF8(*StationId);
	const auto Action = Row.Act;
	const std::string Error = R->FieldOrder(FieldSeat, Action);
	FieldNotice = UTF8_TO_TCHAR(Error.c_str());
	if (!Error.empty()) return;
	if (Action==simcore::FieldAct::Rhythm) Sim->SetTimeScale(1.f);
	FieldPage=FieldPick=0;
	const auto* M = R->Mover(FieldSeat);
	if (M && M->Moving()) StartGuide();
	if (Action == simcore::FieldAct::Return) bFieldOpen = false;
}

void ASimOsaVehicle::ClearFieldArt()
{
	if (USceneComponent* Base = FieldRoot.Get())
	{
		TArray<USceneComponent*> Parts;
		Base->GetChildrenComponents(true, Parts);
		for (int32 I = Parts.Num() - 1; I >= 0; --I) Parts[I]->DestroyComponent();
		Base->DestroyComponent();
	}
	FieldRoot.Reset();
	WorksTruck.Reset();
	FieldStage = INDEX_NONE;
}

// The map actor cuts the terrain. The removable frame holds the timber
// lining, shelters, tools and the approaching vehicles at the surveyed site.
void ASimOsaVehicle::UpdateFieldArt(USimWorldSubsystem* Sim)
{
	const auto* R = Sim->GetScenarioRunner();
	if (!R || !R->Party().site.marked)
	{
		if (FieldRoot.IsValid()) ClearFieldArt();
		return;
	}
	const auto& F = R->Party();
	const auto& S = F.site;
	const auto Pose = R->Pose();
	FVector Anchor = FromBodyM(Pose.ToBody(S.frame.origin));
	if (Anchor.SizeSquared2D() > FMath::Square(150000.))
	{
		if (FieldRoot.IsValid()) ClearFieldArt();
		return;
	}
	Anchor.Z = GroundZ(Anchor);
	const FRotator Rot(0., FMath::RadiansToDegrees(Pose.ToBodyYaw(S.frame.heading_rad)), 0.);
	// Store ground offsets locally so an inclined vehicle never lifts the
	// table or the cut into the player camera.
	auto Level = [&](double X, double Y)
	{
		return .01 * (GroundZ(Anchor + Rot.RotateVector(FVector(X,Y,0.)*100.)) - Anchor.Z);
	};
	const int32 Bank = S.Pit() ? 6 : S.dig_s > 0. ? 1 + int32(S.dig_s / 360.) : 0;
	const bool bDigging = F.together && F.task == simcore::FieldAct::Dig;
	// Refresh the two actual racks only on a change of hand. Backs keep
	// the mate's values hidden. Match heads shrink with the live pile.
	const bool bTiles = F.task == simcore::FieldAct::Dominoes;
	const bool bMatches = F.task == simcore::FieldAct::Sticks;
	const int32 Table = bTiles ? 32 + int32(F.game.hands[0].size()) * 8 + int32(F.game.hands[1].size())
		: bMatches ? F.game.left + 1 : 0;
	const bool bHandling = F.together && F.task==simcore::FieldAct::Unload;
	const bool bPlant = F.journey.Draw() && F.journey.plant;
	const bool bRhythm=F.rhythm.Active() && F.together;
	const bool bHammer=bRhythm && !F.rhythm.Lift();
	const bool bRaise=F.together && F.task==simcore::FieldAct::Post && S.post_s>=60. && S.post_s<210.;
	const int32 Stage = (bRaise ? 1<<29 : 0) + (S.broken<<22) + (S.Debris() ? 1<<25 : 0) + (bRhythm ? 1<<26 : 0) +
		(bHammer ? 1<<27 : 0) + (F.task==simcore::FieldAct::Roof && F.loan_here ? 1<<28 : 0) +
		(bHandling ? 1 << 21 : 0) + (bPlant ? 1 << 20 : 0) + (Table << 10) + (bDigging ? 512 : 0) + Bank + (S.post_s >= 60. ? 8 : 0) + (S.post_s >= 210. ? 16 : 0) +
		(S.Post() ? 32 : 0) + (S.Timber() ? 64 : 0) + (S.Roof() ? 128 : 0) + (F.journey.Draw() && !F.journey.plant ? 256 : 0);
	if (FieldStage != Stage || !FieldRoot.IsValid())
	{
		ClearFieldArt();
		FieldStage = Stage;
		auto* Base = NewObject<USceneComponent>(this);
		Base->SetupAttachment(GetRootComponent());
		Base->RegisterComponent();
		FieldRoot = Base;
		using Shape = simcore::scenery::Shape;
		auto Part = [this, Base](FVector At, FVector Size, const TCHAR* Paint, FRotator Turn = FRotator::ZeroRotator, Shape Form = Shape::Box)
		{
			auto* C = NewObject<UStaticMeshComponent>(this);
			C->SetupAttachment(Base);
			C->SetStaticMesh(FSimBasicModels::ShapeMesh(Form));
			C->SetMaterial(0, FSimBasicModels::ColourMaterial(FString(Paint)));
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetGenerateOverlapEvents(false);
			C->SetRelativeLocationAndRotation(At * 100., Turn);
			C->SetRelativeScale3D(Size);
			C->RegisterComponent();
			return C;
		};
		const TCHAR* Wood = TEXT("#87633F");
		const TCHAR* Olive = TEXT("#555A39");
		const TCHAR* Iron = TEXT("#424543");
		const TCHAR* Paper = TEXT("#D2C49A");
		const TCHAR* Soil = TEXT("#684A33");
		// The pair starts with a map case laid over a stores box.
		const double H = S.Post() ? .84 : .49;
		Part({0,0,.23}, {.83,.53,.46}, Wood);
		for (double Side : {-1.,1.})
		{
			Part({Side*.31,0,.232}, {.04,.54,.47}, Iron);
			if (!bDigging || Side < 0.) Part({.74,Side*.48,.62}, {.039,.039,1.25}, Wood, FRotator(0.,0.,Side*9.), Shape::Cylinder);
			if (!bDigging || Side < 0.) Part({.74,Side*.41,.155}, {.035,.19,.28}, Iron, FRotator(0.,0.,Side*9.));
			if (S.Post())
			{
				Part({Side*.52,0,.4}, {.05,.67,.8}, Wood);
				Part({.49,Side*.28,.86}, {.29,.21,.055}, Olive);
			}
		}
		if (S.Post()) Part({0,0,.815}, {1.38,.88,.05}, Wood);
		Part({0,0,H}, {.59,.43,.043}, TEXT("#533824"));
		Part({0,0,H+.024}, {.54,.38,.006}, Paper);
		if (bTiles)
		{
			const TCHAR* Ivory = TEXT("#F1DFC0");
			const TCHAR* Black = TEXT("#201D1A");
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const auto& Rack = F.game.hands[Side];
				for (int32 I=0; I<int32(Rack.size()); ++I)
				{
					const double X = ((int32(Rack.size())-1)*.5 - I)*.062;
					const double Y = Side ? .108 : -.108;
					Part({X,Y,H+.036},{.043,.085,.018},Black);
					if (Side) continue;
					Part({X,Y,H+.046},{.04,.081,.002},Ivory);
					Part({X,Y,H+.048},{.04,.0015,.002},Black);
					for (int32 Half=0; Half<=1; ++Half)
					{
						const int32 N = Half ? Rack[I]%7 : Rack[I]/7;
						auto Pip = [&](int32 U,int32 V)
						{
							Part({X+.012*U,Y+(Half ? .021 : -.021)+.012*V,H+.048},{.008,.008,.002},Black,FRotator::ZeroRotator,Shape::Cylinder);
						};
						if (N%2) Pip(0,0);
						if (N>=2) { Pip(-1,-1); Pip(1,1); }
						if (N>=4) { Pip(-1,1); Pip(1,-1); }
						if (N==6) { Pip(-1,0); Pip(1,0); }
					}
				}
			}
		}
		else if (bMatches)
		{
			for (int32 I=0; I<F.game.left; ++I)
			{
				const double X = (I-7.5)*.027;
				Part({X,0,H+.032},{.006,.067,.006},Wood);
				Part({X,.034,H+.032},{.01,.015,.009},TEXT("#812D19"),FRotator::ZeroRotator,Shape::Sphere);
			}
		}
		else
		{
			for (int32 I=-2; I<=2; ++I)
				Part({I*.09,0,H+.028}, {.001,.36,.001}, Olive);
			for (int32 I=-1; I<=1; ++I)
				Part({0,I*.09,H+.028}, {.52,.001,.001}, Olive);
			for (int32 I=-8; I<=8; ++I)
				Part({I*.03,.06*FMath::Sin(.47*I),H+.029},{.038,.004,.001},TEXT("#497278"),
					FRotator(0.,38.*FMath::Cos(.47*I),0.));
			Part({-.071,-.032,H+.03},{.013,.013,.002},TEXT("#953A25"));
			Part({.04,.12,H+.035}, {.18,.01,.01}, Iron, FRotator(0,23,0));
		}
		for (double Side : {-1.,1.})
		{
			if (S.post_s >= 60.) for (double End : {-1.,1.})
			{
				const double Pole = S.post_s >= 210. ? 2. : .34;
				Part({End*1.78,Side*1.59,Pole*.5-.08}, {.065,.065,Pole+.16}, Wood, FRotator::ZeroRotator, Shape::Cylinder);
			}
			if (S.post_s >= 210.)
			{
				Part({0,Side*.825,2.265}, {3.79,1.78,.043}, Olive, FRotator(0.,0.,Side*18.));
				Part({0,Side*1.61,1.73}, {3.7,.04,.48}, Olive);
				Part({1.79,Side*.94,1.01}, {.04,1.4,2.02}, Olive);
			}
		}
		if (bRhythm)
		{
			auto* Sound=NewObject<UAudioComponent>(this);
			Sound->SetupAttachment(Base);
			Sound->bAutoActivate=false;
			Sound->SetVolumeMultiplier(.32f);
			Sound->RegisterComponent();
		}
		if (bRaise)
		{
			// A rolled fly tied to its pole. Leave a grip on either side of the middle binding.
			auto Roll=[&](double X,double Radius,double Span,const TCHAR* Finish)
			{
				auto* Piece=Part({X,0,0},{2.*Radius,2.*Radius,Span},Finish,FRotator(90.,0.,0.),Shape::Cylinder);
				Piece->ComponentTags.Add(TEXT("RolledFly"));
			};
			Roll(0.,.027,1.82,Wood);
			Roll(0.,.060,1.56,Olive);
			for (double Side : {-1.,1.})
			{
				Roll(Side*.77,.063,.026,TEXT("#41462C"));
				Roll(Side*.58,.065,.047,TEXT("#725238"));
				Roll(Side*.59,.067,.006,Iron);
				Roll(Side*.87,.030,.042,Iron);
			}
			Roll(0.,.064,.045,TEXT("#725238"));
		}
		if (bHammer)
		{
			auto* Handle=Part({0,0,0},{.034,.034,.37},Wood,FRotator::ZeroRotator,Shape::Cylinder);
			Handle->ComponentTags.Add(TEXT("MalletGrip"));
			auto* Head=Part({0,0,0},{.084,.165,.09},Iron);
			Head->ComponentTags.Add(TEXT("MalletHead"));
		}
		if (F.task==simcore::FieldAct::Roof && F.loan_here)
		{
			const double Z=Level(8.,-2.55)+1.39;
			Part({8.21,-1.06,Z-.12},{.15,2.6,.16},Wood,FRotator(0.,0.,5.));
		}
		if (bHandling)
		{
			auto* Beam=Part({-6.,.50,1.},{.13,.13,1.52},Wood,FRotator(90.,0.,0.),Shape::Cylinder);
			Beam->ComponentTags.Add(TEXT("WorkTimber"));
		}
		if (bDigging)
		{
			auto* Shaft = Part({8,0,0}, {.038,.038,1.22}, Wood, FRotator::ZeroRotator, Shape::Cylinder);
			auto* Blade = Part({8,0,0}, {.22,.04,.28}, Iron);
			Shaft->ComponentTags.Add(TEXT("WorkShaft"));
			Blade->ComponentTags.Add(TEXT("WorkBlade"));
		}
		// Excavation itself lives in the map tile. These components follow the
		// rim, leaving the entire sloping entrance open to the player.
		const double Grade = .5*(Level(9.,-1.85)+Level(9.,1.85));
		const double Floor = Grade-1.85;
		if (Bank)
		{
			for (double Side : {-1.,1.})
			{
				for (int32 I=0; I<9; ++I)
				{
					if (bPlant && Side>0.) continue;
					const double X = 6.85+I*.51;
					Part({X,Side*(2.22+.06*(I%3)),Level(X,Side*2.2)},
						{1.07,1.03,.13+Bank*.185+.07*(I%3)}, I%3 ? Soil : TEXT("#58432D"), FRotator::ZeroRotator, Shape::Sphere);
				}
			}
		}
		if (S.Timber() && !S.Roof())
		{
			for(int32 I=0; I<15; ++I)
				Part({-4.+I%5*.22,1.8,Level(-4.,1.8)+.11+I/5*.22},{.21,.21,3.94},I%2 ? Wood : TEXT("#69513C"),FRotator(0.,0.,90.),Shape::Cylinder);
		}
		if (S.Roof() || S.broken)
		{
			const TCHAR* Pine = TEXT("#A58257");
			const TCHAR* Dark = TEXT("#58412B");
			const TCHAR* Sack = TEXT("#716A47");
			// Keep each short board on the actual sloping approach even on a
			// tilted map tile. Do not span the mouth with a horizontal sill.
			for (int32 I=0; I<17; ++I)
			{
				const double X=4.14+.197*I;
				const double Z=Level(X,0.);
				const double Pitch=FMath::RadiansToDegrees(FMath::Atan2(Level(X+.09,0.)-Level(X-.09,0.),.18));
				const double Roll=FMath::RadiansToDegrees(FMath::Atan2(Level(X,-1.)-Level(X,1.),2.));
				Part({X,0,Z+.006},{.204,1.59,.026},I%3 ? Wood : Dark,FRotator(Pitch,0.,Roll));
				for (double Side : {-1.,1.})
				{
					const double Bottom=Level(X,1.50*Side)-.13;
					const double Top=Level(X,1.78*Side)+.08+.018*(I%3);
					Part({X,1.614*Side,(Bottom+Top)*.5},{.195,.11,Top-Bottom},I%4 ? Dark : Wood);
					if (I%4==0) Part({X,1.518*Side,(Bottom+Top)*.5},{.113,.101,Top-Bottom+.15},Wood);
				}
			}
			// Floorboards, lining, joists, end grain and sod. Leave light
			// through the open end. The sleeping shelves run down the sides.
			for (int32 I=0; I<18; ++I)
				Part({7.59+.194*I,0,Floor+.017},{.19,3.26,.044},I%3 ? Wood : Dark);
			for (int32 I=0; I<12; ++I)
			{
				const double Z=Floor+.085+I*.176;
				Part({10.96,0,Z},{.11,3.28,.173},I%2 ? Wood : Pine);
				for (double Side : {-1.,1.})
					Part({9.20,Side*1.60,Z},{3.48,.1,.173},I%3 ? Wood : Dark);
			}
			for (double Side : {-1.,1.})
			{
				for (int32 I=0; I<3; ++I)
				{
					const double X=7.59+I*1.58;
					Part({X,Side*1.48,Floor+1.04},{.12,.14,2.08},Dark);
					Part({X,Side*1.48,Floor+1.74},{.126,.145,.053},Iron);
				}
				Part({9.56,Side*1.33,Floor+.385},{2.15,.43,.075},Pine);
				Part({9.54,Side*1.33,Floor+.47},{2.04,.42,.11},Sack);
				Part({10.36,Side*1.33,Floor+.61},{.205,.205,.39},Olive,FRotator(0,0,90.),Shape::Cylinder);
				for (double X : {8.62,10.34})
					Part({X,Side*1.22,Floor+.20},{.085,.085,.40},Dark);
			}
			for (int32 I=0; I<17; ++I)
			{
				const double X=7.50+I*.214;
				if (!S.Covered(X))
				{
					for (double Edge : {-1.,1.})
					{
						const double Stub=.45+.09*(I%4);
						Part({X,Edge*(2.06-Stub*.5),Grade+.31},{.21,.21,Stub},Dark,
							FRotator(0.,0.,90.-Edge*(7.+4.*(I%3))),Shape::Cylinder);
					}
					if (S.Debris() && I%2)
						Part({X,1.1*(I%4==1 ? -1. : 1.),Floor+.25},{.16,.16,.82},Dark,
							FRotator(13.,23.*I,70.),Shape::Cylinder);
					continue;
				}
				Part({X,0,Grade+.35},{.22,.22,4.12},I%2 ? Wood : Dark,FRotator(0.,0.,90.),Shape::Cylinder);
			}
			for (double X : {7.58,9.17,10.75})
				Part({X,0,Grade+.17},{.12,3.1,.15},Pine);
			for (int32 Bay=0;Bay<3;++Bay)
			{
				const double X=7.5+(Bay+.5)*3.5/3.;
				if (!S.Covered(X)) continue;
				Part({X,0,Grade+.49},{1.18,4.15,.115},Soil);
				for (int32 I=-4; I<=4; ++I)
					Part({X+.035*(I%2),I*.463,Grade+.56},{1.29,.91,.24+.036*(I%3)},I%2 ? TEXT("#545331") : TEXT("#615635"),
						FRotator::ZeroRotator,Shape::Sphere);
			}
			// Small shelf with a bottle, enamel mugs, a folded letter and a shaded lamp.
			Part({10.73,0,Floor+1.02},{.35,1.82,.07},Dark);
			Part({10.71,-.48,Floor+1.19},{.15,.15,.28},Olive,FRotator::ZeroRotator,Shape::Cylinder);
			Part({10.71,-.48,Floor+1.36},{.063,.063,.08},Iron,FRotator::ZeroRotator,Shape::Cylinder);
			Part({10.68,.04,Floor+1.06},{.20,.27,.009},Paper,FRotator(0.,11.,0.));
			for (double Y : {.38,.62})
			{
				Part({10.68,Y,Floor+1.11},{.11,.11,.11},Paper,FRotator::ZeroRotator,Shape::Cylinder);
				Part({10.68,Y,Floor+1.165},{.115,.115,.009},Iron,FRotator::ZeroRotator,Shape::Cylinder);
				Part({10.68,Y-.065,Floor+1.11},{.026,.041,.053},Paper);
			}
			Part({10.67,-.80,Floor+1.23},{.145,.145,.36},Iron,FRotator::ZeroRotator,Shape::Cylinder);
			Part({10.67,-.80,Floor+1.24},{.152,.152,.185},TEXT("#FFE2A4"),FRotator::ZeroRotator,Shape::Cylinder);
			auto* Light = NewObject<UPointLightComponent>(this);
			Light->SetupAttachment(Base);
			Light->SetRelativeLocation({1044.,-79.,100.*(Floor+1.26)});
			Light->SetMobility(EComponentMobility::Movable);
			Light->SetLightColor(FLinearColor(1.f,.66f,.33f));
			Light->SetIntensity(715.f);
			Light->SetAttenuationRadius(370.f);
			Light->SetCastShadows(false);
			Light->RegisterComponent();
		}
		if (bPlant)
		{
			auto* Plant = NewObject<USceneComponent>(this);
			Plant->SetupAttachment(Base);
			Plant->ComponentTags.Add(TEXT("PlayerExterior"));
			Plant->RegisterComponent();
			WorksTruck=Plant;
			FSimFieldPlant::Build(Plant);
		}

		if ((Stage & 256) != 0)
		{
			auto* Truck = NewObject<USceneComponent>(this);
			Truck->SetupAttachment(Base);
			Truck->ComponentTags.Add(TEXT("PlayerExterior"));
			Truck->RegisterComponent();
			WorksTruck = Truck;
			FSimBasicModels::Build(TEXT("ural_truck"), Truck);
		}
	}
	FieldRoot->SetRelativeLocationAndRotation(Anchor, Rot);
	if (bDigging)
	{
		const FSimFieldPose Motion(S.dig_s);
		const auto* Mate = R->Mover(F.partner);
		if (Mate)
		{
			auto Feet = S.frame.ToBody(Mate->View(Pose).feet_enu);
			Feet.z = Level(Feet.y,Feet.x);
			for (USceneComponent* Piece : FieldRoot->GetAttachChildren())
			{
				const bool bShaft = Piece->ComponentHasTag(TEXT("WorkShaft"));
				if (!bShaft && !Piece->ComponentHasTag(TEXT("WorkBlade"))) continue;
				const auto P = Motion.Handle(Feet, {-1.,0.,0.}, bShaft ? .76 : .14);
				Piece->SetRelativeLocationAndRotation(FVector(P.y,P.x,P.z)*100., FRotator(0.,0.,FMath::RadiansToDegrees(Motion.Tilt)));
			}
		}
	}
	if (bHandling)
	{
		const double Height=FSimFieldPose::Carry(F)+Level(-6.,.9);
		for (USceneComponent* Piece:FieldRoot->GetAttachChildren())
			if (Piece->ComponentHasTag(TEXT("WorkTimber"))) Piece->SetRelativeLocation({-600.,49.5,Height*100.});
	}
	if ((bHammer || bRaise) && Sim->GetBodyData())
	{
		if (const auto* Mate=R->Mover(F.partner))
		{
			// Use the same solved wrist as the body in the work site's own frame.
			auto M=Mate->View(Pose);
			M.feet_m=S.frame.ToBody(M.feet_enu);
			M.feet_m.z=Level(M.feet_m.y,M.feet_m.x);
			M.yaw_m=simcore::DegToRad(-90.);
			const auto Solved=FSimFieldPose::Task(M,Sim->GetBodyData()->dims,F,R->Time(),false);
			if (bRaise)
			{
				const auto Grip=(Solved.wrist[0]+Solved.wrist[1])*.5;
				for (USceneComponent* Piece:FieldRoot->GetAttachChildren())
				{
					if (!Piece->ComponentHasTag(TEXT("RolledFly"))) continue;
					Piece->SetRelativeLocation({Piece->GetRelativeLocation().X,(Grip.x-.055)*100.,(Grip.z+.035)*100.});
				}
			}
			else
			{
				const auto Hand=Solved.wrist[1];
				const double Rise=FSimFieldPose::Mallet(F);
				const double Angle=.27+Rise*1.23;
				const FVector Knuckles(Hand.y,Hand.x,Hand.z);
				const FVector Axis(0.,-FMath::Cos(Angle),FMath::Sin(Angle));
				for (USceneComponent* Piece:FieldRoot->GetAttachChildren())
				{
					const bool bHead=Piece->ComponentHasTag(TEXT("MalletHead"));
					if (!bHead && !Piece->ComponentHasTag(TEXT("MalletGrip"))) continue;
					Piece->SetRelativeLocationAndRotation((Knuckles+Axis*(bHead ? .285 : .124))*100.,
						FRotator(0.,0.,90.-FMath::RadiansToDegrees(Angle)));
				}
			}
		}
	}
	if (bRhythm)
	{
		// Short original wooden knocks. One cue per transition even when the
		// viewport renders many frames per simulation tick.
		for (USceneComponent* Part:FieldRoot->GetAttachChildren())
		{
			auto* Sound=Cast<UAudioComponent>(Part);
			if (!Sound) continue;
			const double P=F.rhythm.Phase();
			const bool bCue=bHammer ? P>=.14 && P<.32 : (P>=.21 && P<.36) || (P>=.68 && P<.81);
			auto Pulse=[&](const FName Key,bool bNow,double Hz)
			{
				if (!bNow) { Sound->ComponentTags.Remove(Key); return; }
				if (Sound->ComponentHasTag(Key)) return;
				Sound->ComponentTags.Add(Key);
				Sound->Stop();
				auto* Wave=NewObject<USoundWaveProcedural>(Sound);
				Wave->NumChannels=1;
				Wave->SetSampleRate(24000);
				Wave->Duration=.18f;
				Wave->bLooping=false;
				TArray<int16> Samples;
				Samples.Reserve(4320);
				for (int32 I=0;I<4320;++I)
				{
					const double T=I/24000., A=Hz*T*simcore::kTwoPi;
					Samples.Add(int16(14600.*std::exp(-32.*T)*(std::sin(A)+.43*std::sin(2.67*A)+
						.36*std::exp(-150.*T)*std::sin(12.8*A))));
				}
				Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()),Samples.Num()*sizeof(int16));
				Sound->SetSound(Wave);
				Sound->Play();
			};
			Pulse(TEXT("MateCue"),bCue,bHammer ? 202. : 127.);
			Pulse(TEXT("ReplyCue"),F.rhythm.tried && !F.rhythm.feedback.empty() && F.rhythm.run>0,269.);
			if (!bCue && !F.rhythm.tried && Sound->IsPlaying()) Sound->Stop();
		}
	}
	if (WorksTruck.IsValid() && F.journey.Draw())
	{
		auto At=S.frame.ToBody(F.journey.At());
		const double Heading=S.frame.ToBodyYaw(F.journey.heading_rad);
		// The surveyed lorry point follows its rear bogie. The Ural art origin
		// is further forward. Leave the receiving pair clear of the tailboard.
		if (!bPlant)
		{
			At.x+=2.10*std::sin(Heading);
			At.y+=2.10*std::cos(Heading);
		}
		const double Base=Level(At.y,At.x);
		const double Yaw=FMath::RadiansToDegrees(Heading);
		WorksTruck->SetRelativeLocationAndRotation(FVector(At.y,At.x,Base)*100.,FRotator(0.,Yaw,0.));
		if (bPlant) FSimFieldPlant::Pose(WorksTruck.Get(),S,Level(8.,2.)-Base,F.OnSite());
	}
}
