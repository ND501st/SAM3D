#include "SimOsaVehicle.h"

#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "SimBasicModels.h"
#include "SimFieldPose.h"
#include "SAM3D.h"
#include "UnrealClient.h"
#include "SimViewComponent.h"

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
	// Real fixed-step run for the quiet drill. Uses the sheet's own actions and camera
	// hand-off. No accelerated project values or invented crew positions.
	static FString Capture;
	static const bool bCheck = FParse::Value(FCommandLine::Get(), TEXT("SimFieldCheck="), Capture);
	if (bCheck && R->Def().id == "field_detail" && bHoldingSeat)
	{
		using A = simcore::FieldAct;
		static int32 Phase = 0;
		static int32 Frames = 0;
		static int32 Hold = 0;
		static bool bPhoto = false;
		if (Hold > 0) { --Hold; return; }
		if (++Frames < 15 || Phase < 0) return;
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
		if (Phase > 0 && Phase < 18 && !Detail.Active()) { Fail(UTF8_TO_TCHAR(Detail.note.c_str())); return; }
		if (Phase > 0 && Phase < 18 && (!Detail.together || Body != EBodyMode::Ground)) return;
		if (Phase == 10 && Detail.task == A::Dig && !bPhoto) Photo(TEXT("07-shovels.png"));
		if (Phase == 10 && Detail.task == A::Pause) bPhoto = false;
		if (Phase > 0 && Phase < 18 && Detail.task != A::Pause && !Detail.Playing()) return;
		switch (Phase)
		{
		case 0:
			bFieldOpen = true;
			Sim->SetTimeScale(32.f);
			if (Photo(TEXT("01-detail.png"))) return;
			Order(A::Right);
			break;
		case 1:
			if (!Detail.lane || !FieldRoot.IsValid()) { Fail(TEXT("No lorry access or scenery")); return; }
			BodyYawDeg = 90.;
			BodyPitchDeg = -24.;
			Order(A::PostFirst);
			break;
		case 2: if (Photo(TEXT("02-brief.png"))) return; Order(A::Post); break;
		case 3: Order(A::Post); break;
		case 4: BodyPitchDeg = -14.; Order(A::Post); Hold = 40; break;
		case 5: if (Photo(TEXT("03-post.png"))) return; Order(A::Call); break;
		case 6:
			if (!Detail.Parked() || !WorksTruck.IsValid()) return;
			BodyYawDeg = 139.;
			BodyPitchDeg = -5.;
			Hold = 8;
			++Phase;
			break;
		case 7: if (Photo(TEXT("04-driver.png"))) return; Order(A::Unload); break;
		case 8: Order(A::Dig); break;
		case 9: BodyPitchDeg = -18.; Order(A::Dig); Hold = 55; break;
		case 10: Order(A::Dig); break;
		case 11: BodyYawDeg = 42.; BodyPitchDeg = -14.; Order(A::Roof); Hold = 212; break;
		case 12:
			if (!Detail.site.Roof()) { Fail(TEXT("Roof incomplete")); return; }
			if (Photo(TEXT("05-dugout.png"))) return;
			Order(A::Dominoes);
			break;
		case 13:
			BodyYawDeg = 90.;
			BodyPitchDeg = -35.;
			Hold = 8;
			++Phase;
			break;
		case 14: if (Photo(TEXT("06-dominoes.png"))) return; Order(A::Pause); break;
		case 15: Order(A::Sticks); Hold = 6; break;
		case 16: if (Photo(TEXT("08-matches.png"))) return; Order(A::Pause); break;
		case 17: Order(A::Return); break;
		case 18:
			if (Body != EBodyMode::Seat) return;
			for (const auto& H : R->Hatches()) if (H.second) return;
			UE_LOG(LogSAM3D, Log, TEXT("Field check passed   %.1f s   crew aboard, hatches shut"), R->Time());
			Phase = -1;
			FGenericPlatformMisc::RequestExit(false);
			break;
		}
		return;
	}
#endif

	if (Pc->WasInputKeyJustPressed(EKeys::Semicolon))
	{
		bFieldOpen = !bFieldOpen;
		FieldNotice.Reset();
		FieldPick = 0;
	}
	if (!bFieldOpen) return;
	const auto& F = R->Party();
	const auto Options = F.Choices();
	const int32 N = static_cast<int32>(Options.size());
	if (!N) return;
	FieldPick = FMath::Clamp(FieldPick, 0, N - 1);
	const int32 Delta = int32(Pc->WasInputKeyJustPressed(EKeys::Period)) - int32(Pc->WasInputKeyJustPressed(EKeys::Comma));
	if (Delta)
	{
		FieldPick = (FieldPick + Delta + N) % N;
		FieldNotice.Reset();
	}
	if (!Pc->WasInputKeyJustPressed(EKeys::Slash)) return;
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
	const auto Action = Options[FieldPick].act;
	const std::string Error = R->FieldOrder(FieldSeat, Action);
	FieldNotice = UTF8_TO_TCHAR(Error.c_str());
	if (!Error.empty()) return;
	FieldPick = 0;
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

// All art hangs from the surveyed map position. Earth relief follows the
// convention in SimPositionWork. It never changes the simulation terrain.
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
	const int32 Stage = (Table << 10) + (bDigging ? 512 : 0) + Bank + (S.post_s >= 60. ? 8 : 0) + (S.post_s >= 210. ? 16 : 0) +
		(S.Post() ? 32 : 0) + (S.Timber() ? 64 : 0) + (S.Roof() ? 128 : 0) + (F.truck && F.dispatch_s >= 78. ? 256 : 0);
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
		if (bDigging)
		{
			auto* Shaft = Part({8,0,0}, {.038,.038,1.22}, Wood, FRotator::ZeroRotator, Shape::Cylinder);
			auto* Blade = Part({8,0,0}, {.22,.04,.28}, Iron);
			Shaft->ComponentTags.Add(TEXT("WorkShaft"));
			Blade->ComponentTags.Add(TEXT("WorkBlade"));
		}
		const double Cut = Level(8.,0.);
		if (Bank)
		{
			Part({8.96,0,Cut+.019}, {3.92,2.42,.035}, Soil);
			for (double Side : {-1.,1.})
			{
				for (int32 I=-3; I<=3; ++I)
					Part({9.15+I*.45,Side*1.58,Cut+.03}, {1.1,1.13,.2+Bank*.31+.06*(I%2)}, Soil, FRotator::ZeroRotator, Shape::Sphere);
				if (S.Roof()) Part({9.98,Side*1.13,Cut+.41}, {2.08,.12,.82}, Wood);
			}
		}
		if (S.Timber())
		{
			for (int32 I=-4; I<=4; ++I)
			{
				const FVector At = S.Roof() ? FVector(9.98+I*.244,0,Cut+.92) : FVector(-4.+(I+5)%4*.25,1.8,Level(-4.,1.8)+.12+(I+5)/4*.24);
				Part(At, {.24,.24,3.5}, I%2 ? Wood : TEXT("#674B33"), FRotator(0.,0.,90.), Shape::Cylinder);
			}
			if (S.Roof())
			{
				Part({10.,0,Cut+1.075}, {1.98,3.19,.095}, Soil);
				for (int32 I=-3; I<=3; ++I)
					Part({10.+.04*(I%2),I*.42,Cut+1.11}, {2.02,.78,.17+.03*(I%3)},
						I%2 ? TEXT("#53512C") : TEXT("#615635"),FRotator::ZeroRotator,Shape::Sphere);
				for (double Side : {-1.,1.})
					Part({9.,Side*1.04,Cut+.41},{.15,.14,.82},Wood,FRotator::ZeroRotator,Shape::Cylinder);
			}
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
	if (WorksTruck.IsValid())
	{
		const auto At = S.frame.ToBody(F.TruckAt());
		WorksTruck->SetRelativeLocationAndRotation(FVector(At.y, At.x, Level(At.y,At.x)) * 100., FRotator(0.,90.,0.));
	}
}
