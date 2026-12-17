#include "SimMissionMenuHUD.h"

#include "SimTravelCard.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "SAM3D.h"
#include "Engine/GameInstance.h"
#include "SimAirCampaignSubsystem.h"
#include "UnrealClient.h"

namespace
{
	const FLinearColor Paper(0.93f, 0.92f, 0.86f, 1.0f);
	const FLinearColor Dim(0.62f, 0.64f, 0.58f, 1.0f);
	const FLinearColor Faint(0.42f, 0.44f, 0.40f, 1.0f);
	const FLinearColor Amber(1.0f, 0.78f, 0.35f, 1.0f);
	const FLinearColor Bad(1.0f, 0.4f, 0.3f, 1.0f);

	// The campaign is fought on the map's level when it exists (the district's ground, roads and towns, which the held
	// map prints from), as the air war's raids are (SimAirCampaignSubsystem); else on this one.
	FString CampaignLevel(const UObject* WorldContext)
	{
		const TCHAR* MapLevel = TEXT("/Game/Maps/KesmarkRange");
		return FPackageName::DoesPackageExist(MapLevel) ? FString(MapLevel) : UGameplayStatics::GetCurrentLevelName(WorldContext, true);
	}

	// Use the very same rectangles for drawing and hit testing. The row bounds
	// exclude the six-pixel gap below each entry.
	FBox2D PagingBox(const FBox2D& Edge, bool bAbove)
	{
		const double Y = bAbove ? Edge.Min.Y - 28.0 : Edge.Max.Y + 6.0;
		return FBox2D(FVector2D(Edge.Max.X - 136.0, Y), FVector2D(Edge.Max.X, Y + 24.0));
	}

	// The groups under Training (the rest are under Missions).
	bool IsTrainingGroup(const FString& Group)
	{
		return Group == TEXT("tutorial") || Group == TEXT("drills");
	}

	bool IsOsaVehicle(const FSimMissionVehicle& V)
	{
		return V.Id == TEXT("osa") || V.SystemId.StartsWith(TEXT("osa"));
	}

	bool IsPostVehicle(const FSimMissionVehicle& V)
	{
		return V.Id == TEXT("post") || V.SystemId.StartsWith(TEXT("pu12"));
	}

	const TCHAR* const AirWarFactions[] = {TEXT("rebels"), TEXT("neutral"), TEXT("warsaw_pact"), TEXT("nato")};
}

ASimMissionMenuHUD::ASimMissionMenuHUD()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
}

void ASimMissionMenuHUD::BeginPlay()
{
	Super::BeginPlay();
	Stack.Reset();
	Stack.Add(FFrame());
	if (USimWorldSubsystem* Sim = GetWorld() != nullptr ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr)
	{
		Sim->GetMissions(Missions, LoadError);
		// Listing missions temporarily parses the full set of district maps.
		if (FParse::Param(FCommandLine::Get(), TEXT("SimLocalScenery"))) FMemory::Trim();
		// The campaigns, with the Osa's mission beside the post's (track O, O3: campaigns.json "osa_mission").
		simcore::campaign::CampaignsData Data;
		std::string Error;
		if (simcore::campaign::LoadCampaignsData(std::string(TCHAR_TO_UTF8(*Sim->GetDataDirectory())), "campaign/campaigns.json", Data, &Error))
		{
			for (const simcore::campaign::CampaignAdversary& A : Data.adversaries)
			{
				FCampaign& C = Campaigns.AddDefaulted_GetRef();
				C.Id = UTF8_TO_TCHAR(A.id.c_str());
				C.Label = UTF8_TO_TCHAR(A.label.c_str());
				C.Line = UTF8_TO_TCHAR(A.line.c_str());
				C.Mission = FPaths::GetBaseFilename(UTF8_TO_TCHAR(A.mission.c_str()));
				C.OsaMission = A.osa_mission.empty() ? FString() : FPaths::GetBaseFilename(UTF8_TO_TCHAR(A.osa_mission.c_str()));
				C.bPlayable = A.playable;
				C.NotYet = UTF8_TO_TCHAR(A.not_yet.c_str());
			}
		}
		else
		{
			Note = TEXT("The campaigns don't load: ") + FString(UTF8_TO_TCHAR(Error.c_str()));
		}
		bHasSavedCampaign = Sim->ReadCampaignSave(SavedCampaignLabel, SavedCampaignAdversary, SavedCampaignSeat);
	}
	if (Missions.Num() > 0)
	{
		StartIndex = DefaultStart(Missions[0]);
		ResetTime();
	}
	UE_LOG(LogSAM3D, Log, TEXT("Missions menu: %d missions, %d campaigns%s%s"), Missions.Num(), Campaigns.Num(), LoadError.IsEmpty() ? TEXT("") : TEXT(", "), *LoadError);
	FParse::Value(FCommandLine::Get(), TEXT("SimMenuTest="), TestFolder);
	FParse::Value(FCommandLine::Get(), TEXT("SimMenuPick="), TestPick);
}

// ------------------------------------------------------------------ the missions' crews

TArray<ASimMissionMenuHUD::FStartChoice> ASimMissionMenuHUD::StartChoices(const FSimMission& Mission) const
{
	TArray<FStartChoice> Out;
	for (const FSimMissionVehicle& V : Mission.Vehicles)
	{
		const FString In = Mission.bLink ? V.Label + TEXT(": ") : FString();
		for (const FSimMissionSeat& S : V.Seats)
		{
			FStartChoice C;
			C.Vehicle = V.Id;
			C.Seat = S.Id;
			C.Label = FString::Printf(TEXT("%s%s, %s"), *In, *S.Label, S.bCommands ? TEXT("in command") : TEXT("in the crew"));
			C.Title = S.Title.IsEmpty() ? S.Label : S.Title;
			C.Duties = S.Duties;
			C.bCommands = S.bCommands;
			Out.Add(C);
		}
		FStartChoice Outside;
		Outside.Vehicle = V.Id;
		Outside.Label = FString::Printf(TEXT("%soutside, no seat (C, Tab and T take one)"), *In);
		Out.Add(Outside);
	}
	return Out;
}

int32 ASimMissionMenuHUD::DefaultStart(const FSimMission& Mission) const
{
	const TArray<FStartChoice> Choices = StartChoices(Mission);
	// The mission's own choice (missions.json "start": the tutorial starts outside, to show the views first).
	if (!Mission.Start.IsEmpty() && Mission.Vehicles.Num() > 0)
	{
		const FString Seat = Mission.Start == TEXT("outside") ? FString() : Mission.Start;
		for (int32 I = 0; I < Choices.Num(); ++I)
		{
			if (Choices[I].Vehicle == Mission.Vehicles[0].Id && Choices[I].Seat == Seat)
			{
				return I;
			}
		}
	}
	// Otherwise the first vehicle's commanding seat: the commander's view of the whole drill.
	if (Mission.Vehicles.Num() > 0)
	{
		for (int32 I = 0; I < Choices.Num(); ++I)
		{
			if (Choices[I].bCommands && Choices[I].Vehicle == Mission.Vehicles[0].Id)
			{
				return I;
			}
		}
	}
	return 0;
}

int32 ASimMissionMenuHUD::MissionIndexOf(const FString& Id) const
{
	for (int32 I = 0; I < Missions.Num(); ++I)
	{
		if (Missions[I].Id == Id)
		{
			return I;
		}
	}
	return INDEX_NONE;
}

TArray<int32> ASimMissionMenuHUD::MissionCrew() const
{
	TArray<int32> Out;
	if (!Missions.IsValidIndex(Selected))
	{
		return Out;
	}
	const TArray<FStartChoice> Choices = StartChoices(Missions[Selected]);
	for (int32 I = 0; I < Choices.Num(); ++I)
	{
		if (MissionVehicle.IsEmpty() || Choices[I].Vehicle == MissionVehicle)
		{
			Out.Add(I);
		}
	}
	return Out;
}

const FSimMissionVehicle* ASimMissionMenuHUD::CampaignCrewVehicle(const FCampaign& C, const FString& Vehicle) const
{
	const bool bOsa = Vehicle == TEXT("osa");
	// The war's own mission first (its vehicle is the one played), then any mission with that vehicle: the crews are the
	// system's (data/crew/<system>_crew.json), the same in every mission.
	const FString Own = bOsa ? C.OsaMission : C.Mission;
	const int32 OwnIndex = MissionIndexOf(Own);
	if (Missions.IsValidIndex(OwnIndex))
	{
		for (const FSimMissionVehicle& V : Missions[OwnIndex].Vehicles)
		{
			if (bOsa ? IsOsaVehicle(V) : IsPostVehicle(V))
			{
				return &V;
			}
		}
	}
	for (const FSimMission& M : Missions)
	{
		for (const FSimMissionVehicle& V : M.Vehicles)
		{
			if ((bOsa ? IsOsaVehicle(V) : IsPostVehicle(V)) && V.Seats.Num() > 0)
			{
				return &V;
			}
		}
	}
	return nullptr;
}

bool ASimMissionMenuHUD::Select(const FString& MissionId, const FString& VehicleId, const FString& SeatId)
{
	const int32 M = MissionIndexOf(MissionId);
	if (!Missions.IsValidIndex(M))
	{
		return false;
	}
	// No vehicle named: the mission's first (the only one but in a battery link).
	const FString Want = VehicleId.IsEmpty() && Missions[M].Vehicles.Num() > 0 ? Missions[M].Vehicles[0].Id : VehicleId;
	const TArray<FStartChoice> Choices = StartChoices(Missions[M]);
	for (int32 I = 0; I < Choices.Num(); ++I)
	{
		if (Choices[I].Seat == SeatId && Choices[I].Vehicle == Want)
		{
			Selected = M;
			StartIndex = I;
			MissionVehicle = Missions[M].bLink ? Want : FString();
			ResetTime();
			return true;
		}
	}
	return false;
}

// ------------------------------------------------------------------ starting

FString ASimMissionMenuHUD::TimeOptionsFor(const FSimMission& Mission, int32 TimeIndex, float Hour)
{
	if (Mission.bTimeFixed || !Mission.TimeOptions.IsValidIndex(TimeIndex))
	{
		return FString();
	}
	const FString& Preset = Mission.TimeOptions[TimeIndex];
	if (Preset == TEXT("mission"))
	{
		return FString();
	}
	if (Preset == TEXT("hour"))
	{
		return FString::Printf(TEXT("?SimTime=hour?SimHour=%.2f"), Hour);
	}
	return FString::Printf(TEXT("?SimTime=%s"), *Preset);
}

FString ASimMissionMenuHUD::OptionsFor(const FString& MissionId, const FString& VehicleId, const FString& SeatId, const FString& Tutorial,
	const FString& TimeOptions)
{
	FString Options = FString::Printf(TEXT("SimMission=%s"), *MissionId);
	if (!VehicleId.IsEmpty())
	{
		Options += FString::Printf(TEXT("?SimVehicle=%s"), *VehicleId);
	}
	if (!SeatId.IsEmpty())
	{
		Options += FString::Printf(TEXT("?SimSeat=%s"), *SeatId);
	}
	if (!Tutorial.IsEmpty())
	{
		Options += FString::Printf(TEXT("?SimTutorial=%s"), *Tutorial);
	}
	return Options + TimeOptions;
}

void ASimMissionMenuHUD::StartSelected()
{
	if (!Missions.IsValidIndex(Selected))
	{
		return;
	}
	const TArray<FStartChoice> Choices = StartChoices(Missions[Selected]);
	if (!Choices.IsValidIndex(StartIndex))
	{
		return;
	}
	// A mission on a map of its own (missions.json "level") opens that level; the rest reopen this one.
	const FString Level = Missions[Selected].Level.IsEmpty() ? UGameplayStatics::GetCurrentLevelName(this, true) : Missions[Selected].Level;
	const FString Options = OptionsFor(Missions[Selected].Id, Choices[StartIndex].Vehicle, Choices[StartIndex].Seat, Missions[Selected].Tutorial,
		TimeOptionsFor(Missions[Selected], TimeIndex, TimeHour));
	UE_LOG(LogSAM3D, Log, TEXT("Missions menu: starting %s in %s (%s)"), *Missions[Selected].Id, *Level, *Options);
	UGameplayStatics::OpenLevel(this, FName(*Level), true, Options);
}

void ASimMissionMenuHUD::StartCampaignSeat(const FString& Seat)
{
	if (!Campaigns.IsValidIndex(CampaignIndex))
	{
		return;
	}
	// A new campaign (track O, O1): the war's own mission, at its own hour, in the chosen seat (O3: osa:<station> in the
	// battery's Osa beside the post).
	FString Options = FString::Printf(TEXT("SimWar=new:%s"), *Campaigns[CampaignIndex].Id);
	if (!Seat.IsEmpty())
	{
		Options += FString::Printf(TEXT("?SimSeat=%s"), *Seat);
	}
	const FString WarLevel = CampaignLevel(this);
	UE_LOG(LogSAM3D, Log, TEXT("Missions menu: a new campaign in %s (%s)"), *WarLevel, *Options);
	UGameplayStatics::OpenLevel(this, FName(*WarLevel), true, Options);
}

void ASimMissionMenuHUD::ContinueSavedCampaign()
{
	if (!bHasSavedCampaign)
	{
		Note = TEXT("No campaign is saved yet.");
		return;
	}
	FString Options = TEXT("SimWar=continue");
	if (!SavedCampaignSeat.IsEmpty())
	{
		Options += FString::Printf(TEXT("?SimSeat=%s"), *SavedCampaignSeat);
	}
	UE_LOG(LogSAM3D, Log, TEXT("Missions menu: the saved campaign (%s, %s)"), *SavedCampaignLabel, *Options);
	UGameplayStatics::OpenLevel(this, FName(*CampaignLevel(this)), true, Options);
}

void ASimMissionMenuHUD::StartAirWarScreen(int32 Index)
{
	USimAirCampaignSubsystem* AirWar = GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<USimAirCampaignSubsystem>() : nullptr;
	if (AirWar == nullptr || Index < 0 || Index >= 4)
	{
		return;
	}
	FString Error;
	const int32 Seed = 1 + static_cast<int32>(FDateTime::Now().GetTicks() % 100000);
	if (!AirWar->NewCampaign(AirWarFactions[Index], Seed, Error))
	{
		Note = TEXT("The air war doesn't start: ") + Error;
		return;
	}
	USimAirCampaignSubsystem::OpenCampaignScreen(this);
}

void ASimMissionMenuHUD::ContinueAirWarScreen()
{
	USimAirCampaignSubsystem* AirWar = GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<USimAirCampaignSubsystem>() : nullptr;
	if (AirWar == nullptr)
	{
		return;
	}
	if (!AirWar->HasCampaign())
	{
		FString Error;
		if (!AirWar->HasSavedCampaign() || !AirWar->LoadSavedCampaign(Error))
		{
			Note = Error.IsEmpty() ? FString(TEXT("No air war to continue.")) : TEXT("The saved air war does not load: ") + Error;
			return;
		}
	}
	USimAirCampaignSubsystem::OpenCampaignScreen(this);
}

// ------------------------------------------------------------------ settings

void ASimMissionMenuHUD::CycleHelper()
{
	const FString Next = USimWorldSubsystem::NextHelperLevel(USimWorldSubsystem::GetHelperPreference());
	USimWorldSubsystem::SetHelperPreference(Next);
	UE_LOG(LogSAM3D, Log, TEXT("Missions menu: the helper %s"), *Next);
}

void ASimMissionMenuHUD::ToggleFaults()
{
	const bool bOn = !USimWorldSubsystem::GetFaultsPreference();
	USimWorldSubsystem::SetFaultsPreference(bOn);
	UE_LOG(LogSAM3D, Log, TEXT("Missions menu: faults %s"), bOn ? TEXT("on") : TEXT("off"));
}

void ASimMissionMenuHUD::ResetTime()
{
	TimeIndex = 0;
	TimeHour = Missions.IsValidIndex(Selected) ? Missions[Selected].StartHour : 10.5f;
}

void ASimMissionMenuHUD::CycleTime(int32 Step)
{
	if (!Missions.IsValidIndex(Selected))
	{
		return;
	}
	const int32 Count = Missions[Selected].bTimeFixed ? 1 : FMath::Max(1, Missions[Selected].TimeOptions.Num());
	TimeIndex = (TimeIndex + Step + Count) % Count;
	UE_LOG(LogSAM3D, Log, TEXT("Missions menu: the time of day %s"), *TimeLabel());
}

bool ASimMissionMenuHUD::HourChosen() const
{
	return Missions.IsValidIndex(Selected) && !Missions[Selected].bTimeFixed && Missions[Selected].TimeOptions.IsValidIndex(TimeIndex) &&
		Missions[Selected].TimeOptions[TimeIndex] == TEXT("hour");
}

FString ASimMissionMenuHUD::TimeLabel() const
{
	if (!Missions.IsValidIndex(Selected))
	{
		return FString();
	}
	const FSimMission& M = Missions[Selected];
	if (M.bTimeFixed || !M.TimeLabels.IsValidIndex(TimeIndex))
	{
		return (M.TimeLabels.Num() > 0 ? M.TimeLabels[0] : FString(TEXT("The mission's own"))) + TEXT(" (held by the mission)");
	}
	return M.TimeLabels[TimeIndex];
}

FString ASimMissionMenuHUD::SavedSeatLabel() const
{
	FString Seat = SavedCampaignSeat;
	const bool bOsa = Seat.RemoveFromStart(TEXT("osa:"));
	Seat.RemoveFromStart(TEXT("post:"));
	Seat = Seat.Replace(TEXT("_"), TEXT(" "));
	if (Seat.IsEmpty())
	{
		return TEXT("the battery commander");
	}
	return FString::Printf(TEXT("the %s%s"), *Seat, bOsa ? TEXT(" in the Osa") : TEXT(" in the PU-12M"));
}

// ------------------------------------------------------------------ the pages

void ASimMissionMenuHUD::Push(EPage Page, int32 HighlightAt)
{
	FFrame F;
	F.Page = Page;
	F.Highlight = HighlightAt;
	Stack.Add(F);
	Scroll = 0;
	Note.Reset();
}

void ASimMissionMenuHUD::Back()
{
	if (Stack.Num() > 1)
	{
		Stack.Pop();
		Scroll = 0;
		Note.Reset();
	}
}

int32& ASimMissionMenuHUD::Highlight()
{
	if (Stack.Num() == 0)
	{
		Stack.Add(FFrame());
	}
	return Stack.Last().Highlight;
}

FString ASimMissionMenuHUD::PageTitle(EPage Page) const
{
	switch (Page)
	{
	case EPage::Enemy:
		return TEXT("Campaign");
	case EPage::Vehicle:  // the step before it named the war or the mission
		return Stack.Num() > 1 && Stack[1].Page == EPage::Enemy && Campaigns.IsValidIndex(CampaignIndex) ? Campaigns[CampaignIndex].Label : FString();
	case EPage::Crew:
		if (Stack.Num() > 1 && Stack[1].Page == EPage::Enemy)
		{
			if (CampaignVehicle == TEXT("osa"))
			{
				return TEXT("Osa 21");
			}
			return Stack.Num() > 2 && Stack[2].Page == EPage::Vehicle ? TEXT("PU-12M") : (Campaigns.IsValidIndex(CampaignIndex) ? Campaigns[CampaignIndex].Label : FString());
		}
		for (const FSimMissionVehicle& V : Missions.IsValidIndex(Selected) ? Missions[Selected].Vehicles : TArray<FSimMissionVehicle>())
		{
			if (V.Id == MissionVehicle)
			{
				return V.Label;
			}
		}
		return TEXT("Crew");
	case EPage::Groups:
		return bTrainingSection ? TEXT("Training") : TEXT("Missions");
	case EPage::Missions:
		for (const FSimMission& M : Missions)
		{
			if (M.GroupId == GroupId)
			{
				return M.GroupLabel;
			}
		}
		return GroupId;
	case EPage::Brief:
		return Missions.IsValidIndex(Selected) ? Missions[Selected].Title : FString();
	case EPage::Options:
		return TEXT("Options");
	default:
		return FString();
	}
}

FString ASimMissionMenuHUD::PageQuestion(EPage Page) const
{
	switch (Page)
	{
	case EPage::Main:
		return TEXT("Main menu");
	case EPage::Enemy:
		return TEXT("Choose your enemy");
	case EPage::Vehicle:
		return TEXT("Choose your vehicle");
	case EPage::Crew:
		return TEXT("Choose who you play");
	case EPage::Groups:
		return bTrainingSection ? TEXT("Training") : TEXT("Missions");
	case EPage::Missions:
		return PageTitle(EPage::Missions);
	case EPage::Brief:
		return TEXT("Briefing");
	case EPage::Options:
		return TEXT("Options");
	}
	return FString();
}

TArray<ASimMissionMenuHUD::FItem> ASimMissionMenuHUD::BuildItems()
{
	TArray<FItem> Out;
	switch (CurrentPage())
	{
	case EPage::Main:
		AddMainItems(Out);
		break;
	case EPage::Enemy:
		AddEnemyItems(Out);
		break;
	case EPage::Vehicle:
		AddVehicleItems(Out);
		break;
	case EPage::Crew:
		AddCrewItems(Out);
		break;
	case EPage::Groups:
		AddGroupItems(Out);
		break;
	case EPage::Missions:
		AddMissionItems(Out);
		break;
	case EPage::Brief:
		AddBriefItems(Out);
		break;
	case EPage::Options:
		AddOptionItems(Out);
		break;
	}
	return Out;
}

void ASimMissionMenuHUD::AddMainItems(TArray<FItem>& Out)
{
	if (bHasSavedCampaign)
	{
		FString Against = SavedCampaignAdversary;
		for (const FCampaign& C : Campaigns)
		{
			if (C.Id == SavedCampaignAdversary)
			{
				Against = C.Label.ToLower();
			}
		}
		FItem& I = Out.AddDefaulted_GetRef();
		I.Label = TEXT("Continue the campaign");
		I.Value = SavedCampaignLabel;
		I.Heading = TEXT("Continue");
		I.Body.Add(FString::Printf(TEXT("%s: the war against %s, as %s."), *SavedCampaignLabel, *Against, *SavedSeatLabel()));
		I.Note = TEXT("The campaign is saved at each evening briefing and comes back there.");
		I.Choose = [this]() { ContinueSavedCampaign(); };
	}
	{
		FItem& I = Out.AddDefaulted_GetRef();
		I.Label = TEXT("Campaign");
		I.Heading = TEXT("Campaign");
		I.Body.Add(TEXT("Battery 21's war against one enemy, for two weeks. Its raids come when they come, and you know only what reaches you: "
			"the regiment's orders, the warning net, the crews' reports."));
		I.Body.Add(TEXT("Choose the enemy, then the PU-12M command post or the Osa beside it, then who you play."));
		I.Choose = [this]() { Push(EPage::Enemy); };
	}
	{
		FItem& I = Out.AddDefaulted_GetRef();
		I.Label = TEXT("Missions");
		I.Heading = TEXT("Missions");
		I.Body.Add(TEXT("Single missions: the battery's work, ranges and history, raids planned by the enemy's air command, and the test map."));
		I.Body.Add(TEXT("NPC commanders run the crew and the battery by the drill; take any seat and do your part."));
		I.Choose = [this]()
		{
			bTrainingSection = false;
			Push(EPage::Groups);
		};
	}
	{
		FItem& I = Out.AddDefaulted_GetRef();
		I.Label = TEXT("Training");
		I.Heading = TEXT("Training");
		I.Body.Add(TEXT("The lessons, one seat at a time in the Osa and in the PU-12M, then scripted drills: each step lights up the control to work."));
		I.Choose = [this]()
		{
			bTrainingSection = true;
			Push(EPage::Groups);
		};
	}
	{
		FItem& I = Out.AddDefaulted_GetRef();
		I.Label = TEXT("Options");
		I.Heading = TEXT("Options");
		I.Body.Add(TEXT("The helper and the faults, kept for every mission and the campaign."));
		I.Value = FString::Printf(TEXT("Helper: %s"), *USimWorldSubsystem::HelperLevelLabel(USimWorldSubsystem::GetHelperPreference()));
		I.Choose = [this]() { Push(EPage::Options); };
	}
	{
		FItem& I = Out.AddDefaulted_GetRef();
		I.Label = TEXT("Quit");
		I.Heading = TEXT("Quit");
		I.Body.Add(TEXT("Back to the desktop. The campaign stays saved at its last evening briefing."));
		I.Choose = []() { FGenericPlatformMisc::RequestExit(false); };
	}
}

void ASimMissionMenuHUD::AddEnemyItems(TArray<FItem>& Out)
{
	for (int32 Index = 0; Index < Campaigns.Num(); ++Index)
	{
		const FCampaign& C = Campaigns[Index];
		FItem& I = Out.AddDefaulted_GetRef();
		I.Label = C.Label;
		I.Value = C.bPlayable ? FString() : TEXT("not yet");
		I.bEnabled = C.bPlayable;
		I.Heading = C.Label;
		I.Body.Add(C.Line);
		if (!C.bPlayable)
		{
			I.Note = TEXT("Not yet: ") + C.NotYet;
		}
		else
		{
			I.Note = C.OsaMission.IsEmpty() ? FString(TEXT("Played in the PU-12M command post.")) : FString(TEXT("Played in the PU-12M command post or the Osa 21 beside it."));
		}
		I.Choose = [this, Index]()
		{
			CampaignIndex = Index;
			MissionVehicle.Reset();
			if (Campaigns[Index].OsaMission.IsEmpty())
			{
				CampaignVehicle = TEXT("post");
				Push(EPage::Crew);
			}
			else
			{
				CampaignVehicle.Reset();
				Push(EPage::Vehicle);
			}
		};
	}
	if (Out.Num() == 0)
	{
		Note = Note.IsEmpty() ? FString(TEXT("No campaigns are listed (data/campaign/campaigns.json).")) : Note;
	}
}

void ASimMissionMenuHUD::AddVehicleItems(TArray<FItem>& Out)
{
	const bool bCampaign = Stack.Num() > 1 && Stack[1].Page == EPage::Enemy;
	if (bCampaign && Campaigns.IsValidIndex(CampaignIndex))
	{
		const FCampaign& C = Campaigns[CampaignIndex];
		struct FVehicleChoice
		{
			const TCHAR* Id;
			const TCHAR* Label;
			const TCHAR* Body;
		};
		const FVehicleChoice Choices[] = {
			{TEXT("post"), TEXT("PU-12M command post"),
				TEXT("The battery's post: the plotting board and the air picture from the regiment, the radios to the launchers, the regiment's "
					 "orders and the battery commander's plan. Its people command and plot; they do not shoot.")},
			{TEXT("osa"), TEXT("Osa 21, the launcher"),
				TEXT("The battery's Osa beside the post: its radars, its missiles and its five men. It takes its targets from the post's orders and "
					 "its own search, and fires.")},
		};
		for (const FVehicleChoice& V : Choices)
		{
			const FString Id = V.Id;
			if (Id == TEXT("osa") && C.OsaMission.IsEmpty())
			{
				continue;
			}
			const FSimMissionVehicle* Crew = CampaignCrewVehicle(C, Id);
			FItem& I = Out.AddDefaulted_GetRef();
			I.Label = V.Label;
			I.Heading = V.Label;
			I.Body.Add(V.Body);
			if (Crew != nullptr)
			{
				for (const FSimMissionSeat& S : Crew->Seats)
				{
					I.Bullets.Add(S.Title.IsEmpty() ? S.Label : S.Title);
				}
			}
			I.bEnabled = Crew != nullptr;
			I.Note = Crew != nullptr ? FString() : FString(TEXT("Its crew isn't in the missions list."));
			I.Choose = [this, Id]()
			{
				CampaignVehicle = Id;
				Push(EPage::Crew);
			};
		}
		return;
	}
	if (!Missions.IsValidIndex(Selected))
	{
		return;
	}
	for (const FSimMissionVehicle& V : Missions[Selected].Vehicles)
	{
		const FString Id = V.Id;
		FItem& I = Out.AddDefaulted_GetRef();
		I.Label = V.Label;
		I.Heading = V.Label;
		I.Body.Add(Missions[Selected].Name);
		for (const FSimMissionSeat& S : V.Seats)
		{
			I.Bullets.Add(S.Title.IsEmpty() ? S.Label : S.Title);
		}
		I.Choose = [this, Id]()
		{
			MissionVehicle = Id;
			Push(EPage::Crew);
		};
	}
}

void ASimMissionMenuHUD::AddCrewItems(TArray<FItem>& Out)
{
	const bool bCampaign = Stack.Num() > 1 && Stack[1].Page == EPage::Enemy;
	if (bCampaign)
	{
		if (!Campaigns.IsValidIndex(CampaignIndex))
		{
			return;
		}
		const FCampaign& C = Campaigns[CampaignIndex];
		const bool bOsa = CampaignVehicle == TEXT("osa");
		const FSimMissionVehicle* Crew = CampaignCrewVehicle(C, CampaignVehicle);
		if (Crew == nullptr)
		{
			Note = TEXT("This vehicle's crew isn't in the missions list.");
			return;
		}
		for (const FSimMissionSeat& S : Crew->Seats)
		{
			const FString Seat = bOsa ? TEXT("osa:") + S.Id : S.Id;
			FItem& I = Out.AddDefaulted_GetRef();
			I.Label = S.Title.IsEmpty() ? S.Label : S.Title;
			I.Value = S.bCommands ? TEXT("in command") : TEXT("in the crew");
			I.Heading = I.Label;
			I.Body.Add(FString::Printf(TEXT("%s, %s. %s"), *C.Label, bOsa ? TEXT("in the Osa 21") : TEXT("in the PU-12M"),
				S.bCommands ? TEXT("You give the orders; the crew carries them out.") : TEXT("Your commander gives the orders; you do your part.")));
			I.Bullets = S.Duties;
			I.Choose = [this, Seat]() { StartCampaignSeat(Seat); };
		}
		return;
	}
	if (!Missions.IsValidIndex(Selected))
	{
		return;
	}
	const TArray<FStartChoice> Choices = StartChoices(Missions[Selected]);
	for (const int32 Index : MissionCrew())
	{
		const FStartChoice& C = Choices[Index];
		FItem& I = Out.AddDefaulted_GetRef();
		if (C.Seat.IsEmpty())
		{
			I.Label = TEXT("Outside, no seat");
			I.Heading = I.Label;
			I.Body.Add(TEXT("You start outside the vehicle with no seat: look round, then C, Tab and T take one."));
		}
		else
		{
			I.Label = C.Title;
			I.Value = C.bCommands ? TEXT("in command") : TEXT("in the crew");
			I.Heading = C.Title;
			I.Body.Add(C.bCommands ? TEXT("You give the orders; the crew carries them out.") : TEXT("Your commander gives the orders; you do your part."));
			I.Bullets = C.Duties;
		}
		I.Choose = [this, Index]()
		{
			StartIndex = Index;
			StartSelected();
		};
	}
}

void ASimMissionMenuHUD::AddGroupItems(TArray<FItem>& Out)
{
	TArray<FString> Seen;
	for (const FSimMission& M : Missions)
	{
		if (IsTrainingGroup(M.GroupId) != bTrainingSection || Seen.Contains(M.GroupId))
		{
			continue;
		}
		Seen.Add(M.GroupId);
		int32 Count = 0;
		for (const FSimMission& Other : Missions)
		{
			Count += Other.GroupId == M.GroupId ? 1 : 0;
		}
		const FString Id = M.GroupId;
		FItem& I = Out.AddDefaulted_GetRef();
		I.Label = M.GroupLabel;
		I.Value = FString::Printf(TEXT("%d"), Count);
		I.Heading = M.GroupLabel;
		I.Body.Add(M.GroupNotes);
		I.Choose = [this, Id]()
		{
			GroupId = Id;
			Push(EPage::Missions);
		};
	}
}

void ASimMissionMenuHUD::AddMissionItems(TArray<FItem>& Out)
{
	for (int32 Index = 0; Index < Missions.Num(); ++Index)
	{
		const FSimMission& M = Missions[Index];
		if (M.GroupId != GroupId)
		{
			continue;
		}
		FItem& I = Out.AddDefaulted_GetRef();
		I.Label = M.Title;
		I.Heading = M.Name;
		I.Body.Add(M.Description);
		TArray<FString> In;
		for (const FSimMissionVehicle& V : M.Vehicles)
		{
			In.Add(V.Label);
		}
		I.Note = In.Num() > 0 ? TEXT("In: ") + FString::Join(In, TEXT(" and ")) : FString();
		if (!M.Tutorial.IsEmpty())
		{
			I.Note += TEXT(". A lesson: it starts in its own seat.");
		}
		I.Choose = [this, Index]()
		{
			Selected = Index;
			StartIndex = DefaultStart(Missions[Index]);
			MissionVehicle.Reset();
			CampaignIndex = INDEX_NONE;
			ResetTime();
			if (!Missions[Index].Tutorial.IsEmpty())
			{
				StartSelected();  // a lesson is for its own seat
				return;
			}
			Push(EPage::Brief);
		};
	}
}

void ASimMissionMenuHUD::AddBriefItems(TArray<FItem>& Out)
{
	if (!Missions.IsValidIndex(Selected))
	{
		return;
	}
	const FSimMission& M = Missions[Selected];
	auto Card = [&M](FItem& I)
	{
		I.Heading = M.Name;
		I.Body.Add(M.Description);
	};
	{
		FItem& I = Out.AddDefaulted_GetRef();
		I.Label = M.bLink ? TEXT("Choose the vehicle") : TEXT("Choose who you play");
		Card(I);
		I.Note = TEXT("Then Enter on a crewman starts the mission.");
		I.Choose = [this]()
		{
			const FSimMission& Mission = Missions[Selected];
			if (Mission.bLink && Mission.Vehicles.Num() > 1)
			{
				Push(EPage::Vehicle);
				return;
			}
			MissionVehicle.Reset();
			if (StartChoices(Mission).Num() <= 1)
			{
				StartSelected();  // nobody to choose between
				return;
			}
			// The crew page opens on the mission's own start.
			const TArray<int32> Crew = MissionCrew();
			const int32 At = Crew.Find(DefaultStart(Mission));
			Push(EPage::Crew, At == INDEX_NONE ? 0 : At);
		};
	}
	{
		FItem& I = Out.AddDefaulted_GetRef();
		I.Label = TEXT("Time of day");
		I.Value = TimeLabel();
		I.bSetting = !M.bTimeFixed;
		I.bEnabled = !M.bTimeFixed;
		Card(I);
		I.Note = M.bTimeFixed ? FString(TEXT("This mission plays at its own time."))
							  : FString(TEXT("Left and Right (or T) turn it: the light, the TV, the night march and the sky all follow the sun."));
		I.Choose = [this]() { CycleTime(1); };
		I.Turn = [this](int32 Step) { CycleTime(Step); };
	}
	if (HourChosen())
	{
		const int32 Minutes = FMath::RoundToInt(TimeHour * 60.0f) % (24 * 60);
		FItem& I = Out.AddDefaulted_GetRef();
		I.Label = TEXT("The hour");
		I.Value = FString::Printf(TEXT("%02d:%02d"), Minutes / 60, Minutes % 60);
		I.bSetting = true;
		Card(I);
		I.Note = TEXT("Left and Right move it by half an hour.");
		I.Choose = [this]() { TimeHour = FMath::Fmod(TimeHour + 0.5f, 24.0f); };
		I.Turn = [this](int32 Step) { TimeHour = FMath::Fmod(TimeHour + 0.5f * static_cast<float>(Step) + 24.0f, 24.0f); };
	}
}

void ASimMissionMenuHUD::AddOptionItems(TArray<FItem>& Out)
{
	{
		FItem& I = Out.AddDefaulted_GetRef();
		I.Label = TEXT("Helper");
		I.Value = USimWorldSubsystem::HelperLevelLabel(USimWorldSubsystem::GetHelperPreference());
		I.bSetting = true;
		I.Heading = TEXT("The helper");
		I.Body.Add(TEXT("The switch, wheel, order or report your seat's crewman would take next, lit in the cabin. Off, hints, or on."));
		I.Note = TEXT("H turns it from any page.");
		I.Choose = [this]() { CycleHelper(); };
		I.Turn = [this](int32) { CycleHelper(); };
	}
	{
		FItem& I = Out.AddDefaulted_GetRef();
		I.Label = TEXT("Faults");
		I.Value = USimWorldSubsystem::GetFaultsPreference() ? TEXT("On") : TEXT("Off");
		I.bSetting = true;
		I.Heading = TEXT("Faults");
		I.Body.Add(TEXT("The vehicle's blocks fail by chance, by their hours, heat and maintenance; the crew finds them by its checks."));
		I.Note = TEXT("F turns it from any page.");
		I.Choose = [this]() { ToggleFaults(); };
		I.Turn = [this](int32) { ToggleFaults(); };
	}
}

// ------------------------------------------------------------------ input

void ASimMissionMenuHUD::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	HandleInput();
	if (!TestFolder.IsEmpty())
	{
		RunScriptedCheck(DeltaSeconds);
	}
}

void ASimMissionMenuHUD::HandleInput()
{
	APlayerController* Pc = PlayerOwner;
	if (Pc == nullptr)
	{
		return;
	}
	const bool bShift = Pc->IsInputKeyDown(EKeys::LeftShift) || Pc->IsInputKeyDown(EKeys::RightShift);
	// The air war's developer screen.
	if (bShift)
	{
		const FKey Keys[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four};
		for (int32 I = 0; I < 4; ++I)
		{
			if (Pc->WasInputKeyJustPressed(Keys[I]))
			{
				StartAirWarScreen(I);
				return;
			}
		}
		if (Pc->WasInputKeyJustPressed(EKeys::C))
		{
			ContinueAirWarScreen();
			return;
		}
	}
	if (Pc->WasInputKeyJustPressed(EKeys::Escape) || Pc->WasInputKeyJustPressed(EKeys::BackSpace))
	{
		Back();
		return;
	}
	if (CurrentPage() == EPage::Main && Pc->WasInputKeyJustPressed(EKeys::Q))
	{
		FGenericPlatformMisc::RequestExit(false);
		return;
	}
	if (Pc->WasInputKeyJustPressed(EKeys::H))
	{
		CycleHelper();
	}
	if (Pc->WasInputKeyJustPressed(EKeys::F))
	{
		ToggleFaults();
	}
	if (CurrentPage() == EPage::Brief && Pc->WasInputKeyJustPressed(EKeys::T))
	{
		CycleTime(bShift ? -1 : 1);
	}

	TArray<FItem> Items = BuildItems();
	if (Items.Num() == 0)
	{
		return;
	}
	int32& At = Highlight();
	At = FMath::Clamp(At, 0, Items.Num() - 1);
	if (Pc->WasInputKeyJustPressed(EKeys::Down) || Pc->WasInputKeyJustPressed(EKeys::S))
	{
		At = (At + 1) % Items.Num();
	}
	if (Pc->WasInputKeyJustPressed(EKeys::Up) || Pc->WasInputKeyJustPressed(EKeys::W))
	{
		At = (At + Items.Num() - 1) % Items.Num();
	}
	const int32 Turn = (Pc->WasInputKeyJustPressed(EKeys::Right) || Pc->WasInputKeyJustPressed(EKeys::D)) ? 1
		: (Pc->WasInputKeyJustPressed(EKeys::Left) || Pc->WasInputKeyJustPressed(EKeys::A)) ? -1 : 0;
	if (Turn != 0 && Items[At].bSetting && Items[At].bEnabled && Items[At].Turn)
	{
		Items[At].Turn(Turn);
		return;
	}
	auto ChooseAt = [this, &Items](int32 Index)
	{
		const FItem& I = Items[Index];
		if (!I.bEnabled)
		{
			Note = I.Note.IsEmpty() ? FString(TEXT("Not available.")) : I.Note;
			return;
		}
		Note.Reset();
		if (I.Choose)
		{
			I.Choose();
		}
	};
	if (Pc->WasInputKeyJustPressed(EKeys::Enter) || Pc->WasInputKeyJustPressed(EKeys::SpaceBar) || Pc->WasInputKeyJustPressed(EKeys::Right) ||
		Pc->WasInputKeyJustPressed(EKeys::D))
	{
		ChooseAt(At);
		return;
	}
	// The mouse: hovering highlights, a click chooses (a setting turns), the Back button goes back.
	FVector2D Mouse(-1.0, -1.0);
	Pc->GetMousePosition(Mouse.X, Mouse.Y);
#if WITH_DEV_AUTOMATION_TESTS
	// The opt-in paging test supplies a pointer in canvas pixels without moving the system mouse.
	if (!TestFolder.IsEmpty() && TestPick == TEXT("paging"))
	{
		Mouse = FVector2D(-1.0, -1.0);
		if (TestStep == 2 || TestStep == 3)
		{
			for (int32 I = 0; I < ItemBoxes.Num(); ++I)
			{
				const int32 Edge = TestStep == 2 ? ItemBoxes.Num() - 1 - I : I;
				if (ItemBoxes[Edge].bIsValid)
				{
					Mouse = PagingBox(ItemBoxes[Edge], TestStep == 3).GetCenter();
					break;
				}
			}
		}
		else if ((TestStep == 4 || TestStep == 5) && ItemBoxes.IsValidIndex(2))
		{
			Mouse = ItemBoxes[2].GetCenter();
		}
	}
#endif
	const bool bMoved = !Mouse.Equals(LastMouse, 0.5f);
	LastMouse = Mouse;
	int32 Under = INDEX_NONE;
	int32 First = INDEX_NONE;
	int32 Last = INDEX_NONE;
	for (int32 I = 0; I < ItemBoxes.Num() && I < Items.Num(); ++I)
	{
		if (!ItemBoxes[I].bIsValid)
		{
			continue;
		}
		if (First == INDEX_NONE)
		{
			First = I;
		}
		Last = I;
		if (ItemBoxes[I].IsInside(Mouse))
		{
			Under = I;
		}
	}
	if (bMoved && Under != INDEX_NONE)
	{
		At = Under;
	}
	const bool bClick = Pc->WasInputKeyJustPressed(EKeys::LeftMouseButton);
	if (First != INDEX_NONE && ItemBoxes.Num() == Items.Num())
	{
		const int32 Rows = Last - First + 1;
		const bool bAbove = First > 0 && PagingBox(ItemBoxes[First], true).IsInside(Mouse);
		const bool bBelow = Last + 1 < Items.Num() && PagingBox(ItemBoxes[Last], false).IsInside(Mouse);
		const bool bPrevious = (bClick && bAbove) || (First > 0 && Pc->WasInputKeyJustPressed(EKeys::PageUp));
		const bool bNext = (bClick && bBelow) || (Last + 1 < Items.Num() && Pc->WasInputKeyJustPressed(EKeys::PageDown));
		if (bPrevious || bNext)
		{
			Scroll = FMath::Clamp(First + (bPrevious ? -Rows : Rows), 0, Items.Num() - Rows);
			At = bPrevious ? Scroll : Last + 1;
			Note.Reset();
			return;
		}
		const FBox2D List(ItemBoxes[First].Min, ItemBoxes[Last].Max);
		const int32 Wheel = (Pc->WasInputKeyJustPressed(EKeys::MouseScrollDown) ? 1 : 0)
			- (Pc->WasInputKeyJustPressed(EKeys::MouseScrollUp) ? 1 : 0);
		if (!bClick && Wheel != 0 && (List.IsInside(Mouse) || bAbove || bBelow))
		{
			// Keep focus on the same visible row so DrawHUD won't undo the scroll.
			Scroll = FMath::Clamp(First + Wheel, 0, Items.Num() - Rows);
			const int32 Focus = Under != INDEX_NONE ? Under : FMath::Clamp(At, First, Last);
			At = Scroll + (Focus - First);
			Note.Reset();
			return;
		}
	}
	if (bClick)
	{
		if (BackBox.bIsValid && BackBox.IsInside(Mouse))
		{
			Back();
			return;
		}
		if (Under != INDEX_NONE)
		{
			At = Under;
			ChooseAt(Under);
		}
	}
	if (Pc->WasInputKeyJustPressed(EKeys::RightMouseButton))
	{
		Back();
	}
}

// ------------------------------------------------------------------ drawing

float ASimMissionMenuHUD::DrawWrapped(const FString& Text, float X, float Y, float Width, UFont* Font, const FLinearColor& Colour, float LineGap)
{
	TArray<FString> Words;
	Text.ParseIntoArrayWS(Words);
	FString Line;
	auto Flush = [&]()
	{
		if (Line.IsEmpty())
		{
			return;
		}
		float W = 0.0f;
		float H = 0.0f;
		GetTextSize(Line, W, H, Font);
		DrawText(Line, Colour, X, Y, Font);
		Y += H + LineGap;
		Line.Reset();
	};
	for (const FString& Word : Words)
	{
		const FString Try = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
		float W = 0.0f;
		float H = 0.0f;
		GetTextSize(Try, W, H, Font);
		if (W > Width && !Line.IsEmpty())
		{
			Flush();
			Line = Word;
		}
		else
		{
			Line = Try;
		}
	}
	Flush();
	return Y;
}

void ASimMissionMenuHUD::DrawCard(const FItem& Item, float X, float Y, float W, float H)
{
	UFont* Medium = GEngine->GetMediumFont();
	UFont* Small = GEngine->GetSmallFont();
	DrawRect(FLinearColor(0.05f, 0.06f, 0.05f, 0.92f), X, Y, W, H);
	DrawLine(X, Y, X + W, Y, Amber, 2.0f);
	const float In = X + 24.0f;
	const float TextW = W - 48.0f;
	float Cy = Y + 20.0f;
	// The heading larger when it fits on a line (a mission's long name wraps at the normal size).
	float Hw = 0.0f;
	float Hh = 0.0f;
	GetTextSize(Item.Heading, Hw, Hh, Medium, 1.4f);
	if (Hw <= TextW)
	{
		DrawText(Item.Heading, Paper, In, Cy, Medium, 1.4f);
		Cy += Hh + 14.0f;
	}
	else
	{
		Cy = DrawWrapped(Item.Heading, In, Cy, TextW, Medium, Paper, 4.0f) + 10.0f;
	}
	for (const FString& Para : Item.Body)
	{
		if (!Para.IsEmpty())
		{
			Cy = DrawWrapped(Para, In, Cy, TextW, Small, Paper, 3.0f) + 10.0f;
		}
	}
	if (Item.Bullets.Num() > 0)
	{
		Cy += 4.0f;
		for (const FString& B : Item.Bullets)
		{
			if (Cy > Y + H - 60.0f)
			{
				DrawText(TEXT("..."), Dim, In, Cy, Small);
				Cy += 18.0f;
				break;
			}
			DrawText(TEXT("-"), Amber, In, Cy, Small);
			Cy = DrawWrapped(B, In + 16.0f, Cy, TextW - 16.0f, Small, Paper, 2.0f) + 3.0f;
		}
		Cy += 8.0f;
	}
	if (!Item.Note.IsEmpty())
	{
		DrawWrapped(Item.Note, In, FMath::Max(Cy, Y + H - 56.0f), TextW, Small, Dim, 2.0f);
	}
}

void ASimMissionMenuHUD::DrawHUD()
{
	Super::DrawHUD();
	if (SimTravelCard::DrawPending(*this, Canvas))
	{
		return;
	}
	if (Canvas == nullptr || GEngine == nullptr)
	{
		return;
	}
	UFont* Large = GEngine->GetLargeFont();
	UFont* Medium = GEngine->GetMediumFont();
	UFont* Small = GEngine->GetSmallFont();
	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;
	const float Margin = FMath::Max(24.0f, W * 0.05f);
	DrawRect(FLinearColor(0.012f, 0.016f, 0.012f, 0.985f), 0.0f, 0.0f, W, H);

	// The title and where you are.
	float Y = Margin * 0.6f;
	DrawText(TEXT("SAM3D"), Amber, Margin, Y, Large, 3.0f);
	Y += 70.0f;
	DrawText(TEXT("9K33M2 Osa-AK battery, 1985"), Dim, Margin, Y, Medium, 1.1f);
	Y += 34.0f;
	TArray<FString> Crumbs;
	for (int32 I = 1; I < Stack.Num(); ++I)
	{
		const FString T = PageTitle(Stack[I].Page);
		if (!T.IsEmpty() && (Crumbs.Num() == 0 || Crumbs.Last() != T))
		{
			Crumbs.Add(T);
		}
	}
	if (Crumbs.Num() > 0)
	{
		DrawText(FString::Join(Crumbs, TEXT("   /   ")).ToUpper(), Amber, Margin, Y, Small);
	}
	Y += 22.0f;
	DrawLine(Margin, Y, W - Margin, Y, FLinearColor(1.0f, 0.78f, 0.35f, 0.35f), 1.0f);
	Y += 22.0f;

	if (Missions.Num() == 0 && !LoadError.IsEmpty())
	{
		DrawWrapped(TEXT("The missions don't load: ") + LoadError, Margin, Y, W - 2.0f * Margin, Medium, Bad);
	}

	// The page: its question, then its entries.
	const TArray<FItem> Items = BuildItems();
	const bool bMain = CurrentPage() == EPage::Main;
	const float ListW = FMath::Clamp(W * 0.36f, 360.0f, 600.0f);
	DrawText(PageQuestion(CurrentPage()), Amber, Margin, Y, Medium, 1.4f);
	Y += 46.0f;
	const float Top = Y;
	const float RowH = bMain ? 52.0f : 40.0f;
	const float Bottom = H - Margin - 70.0f;
	const int32 Visible = FMath::Max(1, FMath::FloorToInt((Bottom - Top) / RowH));
	const int32 At = Stack.Num() > 0 ? FMath::Clamp(Stack.Last().Highlight, 0, FMath::Max(0, Items.Num() - 1)) : 0;
	Scroll = FMath::Clamp(Scroll, FMath::Max(0, At - Visible + 1), At);
	Scroll = FMath::Clamp(Scroll, 0, FMath::Max(0, Items.Num() - Visible));
	ItemBoxes.Init(FBox2D(ForceInit), Items.Num());
	for (int32 I = Scroll; I < Items.Num() && I < Scroll + Visible; ++I)
	{
		const FItem& It = Items[I];
		const bool bOn = I == At;
		ItemBoxes[I] = FBox2D(FVector2D(Margin, Y), FVector2D(Margin + ListW, Y + RowH - 6.0f));
		if (bOn)
		{
			DrawRect(FLinearColor(1.0f, 0.78f, 0.35f, 0.16f), Margin, Y, ListW, RowH - 6.0f);
			DrawRect(Amber, Margin, Y, 4.0f, RowH - 6.0f);
		}
		const FLinearColor Colour = !It.bEnabled ? Faint : bOn ? Paper : Dim;
		const float TextY = Y + (RowH - 6.0f) * 0.5f - (bMain ? 13.0f : 10.0f);
		DrawText(It.Label, Colour, Margin + 18.0f, TextY, Medium, bMain ? 1.3f : 1.0f);
		if (!It.Value.IsEmpty())
		{
			const FString Value = It.bSetting ? FString::Printf(TEXT("<  %s  >"), *It.Value) : It.Value;
			float Vw = 0.0f;
			float Vh = 0.0f;
			GetTextSize(Value, Vw, Vh, Small);
			const float MaxW = ListW * 0.55f;
			FString Shown = Value;
			while (Vw > MaxW && Shown.Len() > 4)
			{
				Shown = Shown.LeftChop(5) + TEXT("...");
				GetTextSize(Shown, Vw, Vh, Small);
			}
			DrawText(Shown, It.bSetting && bOn ? Amber : Colour, Margin + ListW - Vw - 14.0f, Y + (RowH - 6.0f) * 0.5f - Vh * 0.5f, Small);
		}
		Y += RowH;
	}
	auto DrawPaging = [&](int32 Edge, bool bAbove)
	{
		const FBox2D Box = PagingBox(ItemBoxes[Edge], bAbove);
		const bool bHover = Box.IsInside(LastMouse);
		DrawRect(FLinearColor(0.09f, 0.10f, 0.085f, 0.98f), Box.Min.X, Box.Min.Y, Box.GetSize().X, Box.GetSize().Y);
		DrawText(bAbove ? TEXT("PgUp   More above") : TEXT("PgDn   More below"), bHover ? Amber : Paper, Box.Min.X + 8.0, Box.Min.Y + 4.0, Small);
	};
	if (Scroll > 0)
	{
		DrawPaging(Scroll, true);
	}
	if (Scroll + Visible < Items.Num())
	{
		DrawPaging(Scroll + Visible - 1, false);
	}
	if (!Note.IsEmpty())
	{
		DrawWrapped(Note, Margin, FMath::Min(Y + 26.0f, Bottom), ListW, Small, Bad, 2.0f);
	}

	// The card: what the highlighted entry is.
	if (Items.IsValidIndex(At))
	{
		const float CardX = Margin + ListW + Margin * 0.8f;
		DrawCard(Items[At], CardX, Top, W - CardX - Margin, Bottom - Top);
	}

	// Back, and the keys.
	const float Fy = H - Margin - 34.0f;
	if (Stack.Num() > 1)
	{
		const float Bw = 120.0f;
		const float Bh = 34.0f;
		BackBox = FBox2D(FVector2D(Margin, Fy), FVector2D(Margin + Bw, Fy + Bh));
		DrawRect(FLinearColor(0.3f, 0.3f, 0.28f, 0.85f), Margin, Fy, Bw, Bh);
		DrawText(TEXT("Back"), Paper, Margin + 40.0f, Fy + 7.0f, Medium);
	}
	else
	{
		BackBox = FBox2D(ForceInit);
	}
	const bool bAnySetting = Items.ContainsByPredicate([](const FItem& I) { return I.bSetting; });
	FString Keys = TEXT("Up / Down choose    Enter select");
	if (bAnySetting)
	{
		Keys += TEXT("    Left / Right change");
	}
	Keys += Stack.Num() > 1 ? TEXT("    Esc back") : TEXT("    Q quit");
	Keys += TEXT("    H helper    F faults");
	DrawText(Keys, Dim, Margin + (Stack.Num() > 1 ? 140.0f : 0.0f), Fy + 9.0f, Small);
	if (bMain && FParse::Param(FCommandLine::Get(), TEXT("SimDevHints")))
	{
		const FString Dev = TEXT("Shift+1-4 / Shift+C: the air war's staff screen (developer)");
		float Dw = 0.0f;
		float Dh = 0.0f;
		GetTextSize(Dev, Dw, Dh, Small);
		DrawText(Dev, Faint, W - Margin - Dw, Fy + 9.0f, Small);
	}
}

// ------------------------------------------------------------------ the scripted check

void ASimMissionMenuHUD::RunScriptedCheck(float DeltaSeconds)
{
	TestClock += DeltaSeconds;
#if WITH_DEV_AUTOMATION_TESTS
	// Run with -SimMenuTest=<local folder> -SimMenuPick=paging at 1280x720.
	// Test the actual controller and HUD without entering a lesson or touching a save.
	if (TestPick == TEXT("paging"))
	{
		if (TestClock < (TestStep == 0 ? 4.0f : 0.5f))
		{
			return;
		}
		TestClock = 0.0f;
		if (TestStep == 0)
		{
			bTrainingSection = true;
			GroupId = TEXT("tutorial");
			Push(EPage::Missions);
			++TestStep;
			return;
		}
		const FKey Inputs[] = { EKeys::LeftMouseButton, EKeys::LeftMouseButton, EKeys::MouseScrollDown,
			EKeys::MouseScrollUp, EKeys::PageDown, EKeys::PageUp };
		const int32 Expected[] = { 0, 3, 0, 1, 0, 3, 0 };
		UE_LOG(LogSAM3D, Log, TEXT("Menu paging step %d scroll %d focus %d"), TestStep, Scroll, Highlight());
		if (!PlayerOwner || CurrentPage() != EPage::Missions || Scroll != Expected[TestStep - 1] ||
			!ItemBoxes.IsValidIndex(Highlight()) || !ItemBoxes[Highlight()].bIsValid)
		{
			UE_LOG(LogSAM3D, Error, TEXT("Menu paging failed at step %d"), TestStep);
			FGenericPlatformMisc::RequestExit(false);
			return;
		}
		if (TestStep > static_cast<int32>(UE_ARRAY_COUNT(Inputs)))
		{
			UE_LOG(LogSAM3D, Log, TEXT("Menu paging passed"));
			FGenericPlatformMisc::RequestExit(false);
			return;
		}
		const FKey Input = Inputs[TestStep - 1];
		++TestStep;
		PlayerOwner->InputKey(FInputKeyEventArgs::CreateSimulated(Input, IE_Pressed, 1.0f));
		PlayerOwner->InputKey(FInputKeyEventArgs::CreateSimulated(Input, IE_Released, 0.0f));
		return;
	}
#endif
	if (TestStep == 0 && TestClock >= 4.0f)
	{
		FScreenshotRequest::RequestScreenshot(FPaths::Combine(TestFolder, TEXT("menu.png")), false, false);
		UE_LOG(LogSAM3D, Log, TEXT("Missions menu check: menu.png"));
		TestStep = 1;
	}
	else if (TestStep == 1 && TestClock >= 6.0f)
	{
		if (TestPick == TEXT("continue") && FApp::IsUnattended())
		{
			TestStep = 4;
			ContinueSavedCampaign();
			return;
		}
		if (TestPick.IsEmpty())
		{
			FGenericPlatformMisc::RequestExit(false);
			return;
		}
		TArray<FString> Parts;
		TestPick.ParseIntoArray(Parts, TEXT(":"), false);
		while (Parts.Num() < 3)
		{
			Parts.Add(FString());
		}
		bool bFound = false;
		Stack.SetNum(1);
		if (Parts[0] == TEXT("campaign"))
		{
			// campaign:<adversary>:<seat> (track O, O1), the seat osa:<station> in the Osa (O3): its crewman's page.
			FString Seat = Parts[2];
			for (int32 I = 3; I < Parts.Num(); ++I)
			{
				Seat += TEXT(":") + Parts[I];
			}
			for (int32 I = 0; I < Campaigns.Num(); ++I)
			{
				if (Campaigns[I].Id != Parts[1] || !Campaigns[I].bPlayable)
				{
					continue;
				}
				CampaignIndex = I;
				MissionVehicle.Reset();
				CampaignVehicle = Seat.StartsWith(TEXT("osa:")) ? TEXT("osa") : TEXT("post");
				Push(EPage::Enemy, I);
				if (!Campaigns[I].OsaMission.IsEmpty())
				{
					Push(EPage::Vehicle, CampaignVehicle == TEXT("osa") ? 1 : 0);
				}
				Push(EPage::Crew);
				const FSimMissionVehicle* Crew = CampaignCrewVehicle(Campaigns[I], CampaignVehicle);
				FString Station = Seat;
				Station.RemoveFromStart(TEXT("osa:"));
				for (int32 S = 0; Crew != nullptr && S < Crew->Seats.Num(); ++S)
				{
					if (Crew->Seats[S].Id == Station)
					{
						Highlight() = S;
						bFound = true;
					}
				}
				TestCampaignSeat = Seat;
			}
		}
		else if (Select(Parts[0], Parts[1], Parts[2]))
		{
			bTrainingSection = IsTrainingGroup(Missions[Selected].GroupId);
			GroupId = Missions[Selected].GroupId;
			Push(EPage::Groups);
			Push(EPage::Missions);
			Push(EPage::Brief);
			if (Missions[Selected].bLink && Missions[Selected].Vehicles.Num() > 1)
			{
				Push(EPage::Vehicle);
			}
			Push(EPage::Crew, MissionCrew().Find(StartIndex));
			bFound = true;
		}
		UE_LOG(LogSAM3D, Log, TEXT("Missions menu check: pick %s -> %s"), *TestPick, bFound ? TEXT("found") : TEXT("NOT FOUND"));
		if (!bFound)
		{
			FGenericPlatformMisc::RequestExit(false);
			return;
		}
		TestStep = 2;
	}
	else if (TestStep == 2 && TestClock >= 8.0f)
	{
		FScreenshotRequest::RequestScreenshot(FPaths::Combine(TestFolder, TEXT("menu_pick.png")), false, false);
		TestStep = 3;
	}
	else if (TestStep == 3 && TestClock >= 10.0f)
	{
		TestStep = 4;
		if (!TestCampaignSeat.IsEmpty())
		{
			StartCampaignSeat(TestCampaignSeat);
		}
		else
		{
			StartSelected();
		}
	}
}
