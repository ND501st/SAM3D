#include "SimMissionMenuHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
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
	const FLinearColor Amber(1.0f, 0.78f, 0.35f, 1.0f);
	const FLinearColor Bad(1.0f, 0.4f, 0.3f, 1.0f);

	// The campaign is fought on the map's level when it exists (the district's ground, roads and towns, which the held
	// map prints from), as the air war's raids are (SimAirCampaignSubsystem); else on this one.
	FString CampaignLevel(const UObject* WorldContext)
	{
		const TCHAR* MapLevel = TEXT("/Game/Maps/KesmarkRange");
		return FPackageName::DoesPackageExist(MapLevel) ? FString(MapLevel) : UGameplayStatics::GetCurrentLevelName(WorldContext, true);
	}
}

ASimMissionMenuHUD::ASimMissionMenuHUD()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
}

void ASimMissionMenuHUD::BeginPlay()
{
	Super::BeginPlay();
	if (USimWorldSubsystem* Sim = GetWorld() != nullptr ? GetWorld()->GetSubsystem<USimWorldSubsystem>() : nullptr)
	{
		Sim->GetMissions(Missions, LoadError);
		FString CampaignError;
		if (!Sim->GetCampaignChoices(CampaignChoices, CampaignError))
		{
			CampaignNote = TEXT("The campaigns don't load: ") + CampaignError;
		}
		bHasSavedCampaign = Sim->ReadCampaignSave(SavedCampaignLabel, SavedCampaignAdversary, SavedCampaignSeat);
	}
	if (Missions.Num() > 0)
	{
		StartIndex = DefaultStart(Missions[0]);
		ResetTime();
	}
	UE_LOG(LogSAM3D, Log, TEXT("Missions menu: %d missions%s%s"), Missions.Num(), LoadError.IsEmpty() ? TEXT("") : TEXT(", "), *LoadError);
	FParse::Value(FCommandLine::Get(), TEXT("SimMenuTest="), TestFolder);
	FParse::Value(FCommandLine::Get(), TEXT("SimMenuPick="), TestPick);
}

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
			for (const FSimMissionSeat& S : Mission.Vehicles[0].Seats)
			{
				if (S.bCommands && Choices[I].Vehicle == Mission.Vehicles[0].Id && Choices[I].Seat == S.Id)
				{
					return I;
				}
			}
		}
	}
	return 0;
}

bool ASimMissionMenuHUD::Select(const FString& MissionId, const FString& VehicleId, const FString& SeatId)
{
	for (int32 M = 0; M < Missions.Num(); ++M)
	{
		if (Missions[M].Id != MissionId)
		{
			continue;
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
				ResetTime();
				return true;
			}
		}
	}
	return false;
}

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
	if (!CampaignWar.IsEmpty())
	{
		// A new campaign (track O, O1): the war's own mission, at its own hour, in the chosen seat.
		FString Options = FString::Printf(TEXT("SimWar=%s"), *CampaignWar);
		if (!Choices[StartIndex].Seat.IsEmpty())
		{
			Options += FString::Printf(TEXT("?SimSeat=%s"), *Choices[StartIndex].Seat);
		}
		CampaignWar.Reset();
		const FString WarLevel = CampaignLevel(this);
		UE_LOG(LogSAM3D, Log, TEXT("Missions menu: a new campaign in %s (%s)"), *WarLevel, *Options);
		UGameplayStatics::OpenLevel(this, FName(*WarLevel), true, Options);
		return;
	}
	const FString Options = OptionsFor(Missions[Selected].Id, Choices[StartIndex].Vehicle, Choices[StartIndex].Seat, Missions[Selected].Tutorial,
		TimeOptionsFor(Missions[Selected], TimeIndex, TimeHour));
	UE_LOG(LogSAM3D, Log, TEXT("Missions menu: starting %s in %s (%s)"), *Missions[Selected].Id, *Level, *Options);
	UGameplayStatics::OpenLevel(this, FName(*Level), true, Options);
}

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

void ASimMissionMenuHUD::MoveSelection(int32 Step)
{
	if (Missions.Num() == 0)
	{
		return;
	}
	Selected = (Selected + Step + Missions.Num()) % Missions.Num();
	StartIndex = DefaultStart(Missions[Selected]);
	ResetTime();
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
	if (M.TimeOptions.IsValidIndex(TimeIndex) && M.TimeOptions[TimeIndex] == TEXT("hour"))
	{
		const int32 Minutes = FMath::RoundToInt(TimeHour * 60.0f) % (24 * 60);
		return FString::Printf(TEXT("An hour: %02d:%02d  (, and . move it)"), Minutes / 60, Minutes % 60);
	}
	return M.TimeLabels[TimeIndex];
}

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
	if (Pc == nullptr || Missions.Num() == 0)
	{
		if (Pc != nullptr && Pc->WasInputKeyJustPressed(EKeys::Q))
		{
			FGenericPlatformMisc::RequestExit(false);
		}
		return;
	}
	if (bChoosingCrew)
	{
		HandleCrewChoiceInput(Pc);
		return;
	}
	if (Pc->WasInputKeyJustPressed(EKeys::Down) || Pc->WasInputKeyJustPressed(EKeys::S))
	{
		MoveSelection(1);
	}
	if (Pc->WasInputKeyJustPressed(EKeys::Up) || Pc->WasInputKeyJustPressed(EKeys::W))
	{
		MoveSelection(-1);
	}
	const int32 Starts = StartChoices(Missions[Selected]).Num();
	if (Pc->WasInputKeyJustPressed(EKeys::Right) || Pc->WasInputKeyJustPressed(EKeys::D))
	{
		StartIndex = (StartIndex + 1) % FMath::Max(1, Starts);
	}
	if (Pc->WasInputKeyJustPressed(EKeys::Left) || Pc->WasInputKeyJustPressed(EKeys::A))
	{
		StartIndex = (StartIndex + Starts - 1) % FMath::Max(1, Starts);
	}
	if (Pc->WasInputKeyJustPressed(EKeys::Enter) || Pc->WasInputKeyJustPressed(EKeys::SpaceBar))
	{
		OpenCrewChoice();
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
	if (Pc->WasInputKeyJustPressed(EKeys::T))
	{
		CycleTime(Pc->IsInputKeyDown(EKeys::LeftShift) || Pc->IsInputKeyDown(EKeys::RightShift) ? -1 : 1);
	}
	const bool bHourChoice = !Missions[Selected].bTimeFixed && Missions[Selected].TimeOptions.IsValidIndex(TimeIndex) &&
		Missions[Selected].TimeOptions[TimeIndex] == TEXT("hour");
	if (bHourChoice && (Pc->WasInputKeyJustPressed(EKeys::Comma) || Pc->WasInputKeyJustPressed(EKeys::Period)))
	{
		TimeHour += Pc->WasInputKeyJustPressed(EKeys::Period) ? 0.5f : -0.5f;
		TimeHour = FMath::Fmod(TimeHour + 24.0f, 24.0f);
	}
	// The campaign (track O, O1): 1-4 a new one against that enemy, C the saved one. Shift: the air war's developer screen.
	const bool bShift = Pc->IsInputKeyDown(EKeys::LeftShift) || Pc->IsInputKeyDown(EKeys::RightShift);
	const FKey CampaignKeys[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four};
	for (int32 I = 0; I < 4; ++I)
	{
		if (Pc->WasInputKeyJustPressed(CampaignKeys[I]))
		{
			if (bShift)
			{
				StartCampaign(I);
			}
			else
			{
				NewCampaign(I);
			}
			return;
		}
	}
	if (Pc->WasInputKeyJustPressed(EKeys::C))
	{
		if (bShift)
		{
			ContinueCampaign();
		}
		else
		{
			ContinueSavedCampaign();
		}
		return;
	}
	if (Pc->WasInputKeyJustPressed(EKeys::Q))
	{
		FGenericPlatformMisc::RequestExit(false);
		return;
	}
	if (Pc->WasInputKeyJustPressed(EKeys::LeftMouseButton))
	{
		float Mx = 0.0f;
		float My = 0.0f;
		if (Pc->GetMousePosition(Mx, My))
		{
			const FVector2D At(Mx, My);
			if (StartBox.bIsValid && StartBox.IsInside(At))
			{
				OpenCrewChoice();
				return;
			}
			if (HelperBox.bIsValid && HelperBox.IsInside(At))
			{
				CycleHelper();
				return;
			}
			if (FaultsBox.bIsValid && FaultsBox.IsInside(At))
			{
				ToggleFaults();
				return;
			}
			if (TimeBox.bIsValid && TimeBox.IsInside(At))
			{
				CycleTime(1);
				return;
			}
			for (int32 I = 0; I < CampaignBoxes.Num(); ++I)
			{
				if (CampaignBoxes[I].bIsValid && CampaignBoxes[I].IsInside(At))
				{
					if (I < 4)
					{
						NewCampaign(I);
					}
					else
					{
						ContinueSavedCampaign();
					}
					return;
				}
			}
			for (int32 I = 0; I < RowBoxes.Num(); ++I)
			{
				if (RowBoxes[I].bIsValid && RowBoxes[I].IsInside(At) && I != Selected)
				{
					Selected = I;
					StartIndex = DefaultStart(Missions[Selected]);
					ResetTime();
				}
			}
		}
	}
}

void ASimMissionMenuHUD::OpenCrewChoice()
{
	if (!Missions.IsValidIndex(Selected))
	{
		return;
	}
	const TArray<FStartChoice> Choices = StartChoices(Missions[Selected]);
	if (Choices.Num() <= 1)
	{
		StartSelected();  // nobody to choose between
		return;
	}
	if (!Choices.IsValidIndex(StartIndex))
	{
		StartIndex = DefaultStart(Missions[Selected]);
	}
	bChoosingCrew = true;
	UE_LOG(LogSAM3D, Log, TEXT("Missions menu: choosing who to play in %s"), *Missions[Selected].Id);
}

void ASimMissionMenuHUD::HandleCrewChoiceInput(APlayerController* Pc)
{
	const int32 Count = StartChoices(Missions[Selected]).Num();
	if (Pc->WasInputKeyJustPressed(EKeys::Escape) || Pc->WasInputKeyJustPressed(EKeys::BackSpace))
	{
		bChoosingCrew = false;
		CampaignWar.Reset();
		return;
	}
	if (Pc->WasInputKeyJustPressed(EKeys::Down) || Pc->WasInputKeyJustPressed(EKeys::S))
	{
		StartIndex = (StartIndex + 1) % FMath::Max(1, Count);
	}
	if (Pc->WasInputKeyJustPressed(EKeys::Up) || Pc->WasInputKeyJustPressed(EKeys::W))
	{
		StartIndex = (StartIndex + Count - 1) % FMath::Max(1, Count);
	}
	const FKey Numbers[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine};
	for (int32 I = 0; I < 9 && I < Count; ++I)
	{
		if (Pc->WasInputKeyJustPressed(Numbers[I]))
		{
			StartIndex = I;
		}
	}
	if (Pc->WasInputKeyJustPressed(EKeys::Enter) || Pc->WasInputKeyJustPressed(EKeys::SpaceBar))
	{
		bChoosingCrew = false;
		StartSelected();
		return;
	}
	if (Pc->WasInputKeyJustPressed(EKeys::LeftMouseButton))
	{
		float Mx = 0.0f;
		float My = 0.0f;
		if (!Pc->GetMousePosition(Mx, My))
		{
			return;
		}
		const FVector2D At(Mx, My);
		if (CrewPlayBox.bIsValid && CrewPlayBox.IsInside(At))
		{
			bChoosingCrew = false;
			StartSelected();
			return;
		}
		if (CrewBackBox.bIsValid && CrewBackBox.IsInside(At))
		{
			bChoosingCrew = false;
			CampaignWar.Reset();
			return;
		}
		for (int32 I = 0; I < CrewBoxes.Num(); ++I)
		{
			if (!CrewBoxes[I].bIsValid || !CrewBoxes[I].IsInside(At))
			{
				continue;
			}
			if (I == StartIndex)  // a second click on the chosen crewman plays him
			{
				bChoosingCrew = false;
				StartSelected();
				return;
			}
			StartIndex = I;
		}
	}
}

void ASimMissionMenuHUD::DrawCrewChoice(float W, float H)
{
	UFont* Medium = GEngine->GetMediumFont();
	UFont* Small = GEngine->GetSmallFont();
	const TArray<FStartChoice> Choices = StartChoices(Missions[Selected]);
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.6f), 0.0f, 0.0f, W, H);
	const float PanelW = FMath::Min(760.0f, W * 0.7f);
	const float RowH = 28.0f;
	int32 MostDuties = 2;  // room for the longest list shown (at most five lines), so the panel doesn't jump
	for (const FStartChoice& C : Choices)
	{
		MostDuties = FMath::Max(MostDuties, FMath::Min(5, C.Duties.Num()));
	}
	const float DutiesH = 20.0f * MostDuties;
	const float PanelH = FMath::Min(H * 0.9f, 110.0f + RowH * Choices.Num() + DutiesH + 100.0f);
	const float X = (W - PanelW) * 0.5f;
	float Y = (H - PanelH) * 0.5f;
	DrawRect(FLinearColor(0.03f, 0.04f, 0.03f, 0.97f), X, Y, PanelW, PanelH);
	DrawLine(X, Y, X + PanelW, Y, Amber, 2.0f);
	const float In = X + 22.0f;
	const float TextW = PanelW - 44.0f;
	Y += 16.0f;
	DrawText(TEXT("Who do you play?"), Amber, In, Y, Medium);
	Y += 28.0f;
	Y = DrawWrapped(CampaignWar.IsEmpty() ? Missions[Selected].Title : CampaignLabel, In, Y, TextW, Small, Dim, 2.0f) + 10.0f;

	CrewBoxes.SetNum(Choices.Num());
	for (int32 I = 0; I < Choices.Num(); ++I)
	{
		const FStartChoice& C = Choices[I];
		CrewBoxes[I] = FBox2D(FVector2D(In - 8.0f, Y - 3.0f), FVector2D(In - 8.0f + TextW + 16.0f, Y + RowH - 5.0f));
		const bool bOn = I == StartIndex;
		if (bOn)
		{
			DrawRect(FLinearColor(1.0f, 0.78f, 0.35f, 0.18f), In - 8.0f, Y - 3.0f, TextW + 16.0f, RowH - 2.0f);
		}
		const FString Who = C.Seat.IsEmpty() ? C.Label : FString::Printf(TEXT("%s  (%s)"), *C.Title, C.bCommands ? TEXT("in command") : TEXT("in the crew"));
		const FString Line = FString::Printf(TEXT("%s  %s"), I < 9 ? *FString::FromInt(I + 1) : TEXT(" "), *Who);
		DrawText(Line, bOn ? Paper : Dim, In, Y, Medium);
		Y += RowH;
	}

	// The chosen crewman's duties: what playing him means.
	Y += 8.0f;
	const FStartChoice& Chosen = Choices.IsValidIndex(StartIndex) ? Choices[StartIndex] : Choices[0];
	if (Chosen.Seat.IsEmpty())
	{
		Y = DrawWrapped(TEXT("You start outside the vehicle, with no seat: look round, then C, Tab and T take one."), In, Y, TextW, Small, Paper, 2.0f);
	}
	else
	{
		for (int32 D = 0; D < Chosen.Duties.Num() && D < 5; ++D)
		{
			Y = DrawWrapped(TEXT("- ") + Chosen.Duties[D], In, Y, TextW, Small, Paper, 1.0f);
		}
	}

	// Play and Back.
	const float Bw = 150.0f;
	const float Bh = 32.0f;
	const float By = (H + PanelH) * 0.5f - Bh - 14.0f;
	CrewPlayBox = FBox2D(FVector2D(In, By), FVector2D(In + Bw, By + Bh));
	DrawRect(FLinearColor(1.0f, 0.78f, 0.35f, 0.85f), In, By, Bw, Bh);
	DrawText(TEXT("Play"), FLinearColor(0.05f, 0.05f, 0.04f, 1.0f), In + 54.0f, By + 6.0f, Medium);
	CrewBackBox = FBox2D(FVector2D(In + Bw + 16.0f, By), FVector2D(In + 2.0f * Bw + 16.0f, By + Bh));
	DrawRect(FLinearColor(0.3f, 0.3f, 0.28f, 0.85f), In + Bw + 16.0f, By, Bw, Bh);
	DrawText(TEXT("Back"), Paper, In + Bw + 16.0f + 52.0f, By + 6.0f, Medium);
	DrawText(TEXT("Up / Down or 1-9 a crewman    Enter or a second click plays him    Esc back"), Dim, In, By - 24.0f, Small);
}

float ASimMissionMenuHUD::DrawWrapped(const FString& Text, float X, float Y, float Width, UFont* Font, const FLinearColor& Colour, float LineGap)
{
	TArray<FString> Words;
	Text.ParseIntoArrayWS(Words);
	FString Line;
	float LineH = 0.0f;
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
		LineH = FMath::Max(LineH, H);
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

void ASimMissionMenuHUD::DrawHUD()
{
	Super::DrawHUD();
	if (Canvas == nullptr || GEngine == nullptr)
	{
		return;
	}
	UFont* Large = GEngine->GetLargeFont();
	UFont* Medium = GEngine->GetMediumFont();
	UFont* Small = GEngine->GetSmallFont();
	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;
	const float Margin = FMath::Max(24.0f, W * 0.04f);
	DrawRect(FLinearColor(0.015f, 0.02f, 0.015f, 0.86f), 0.0f, 0.0f, W, H);

	float Y = Margin * 0.8f;
	DrawText(TEXT("SAM3D"), Amber, Margin, Y, Large, 1.4f);
	Y += 46.0f;
	DrawText(TEXT("9K33M2 Osa-AK battery, 1985: the campaign (1-4, C continues it), or a training mission and your seat"), Dim, Margin, Y, Medium);
	Y += 34.0f;
	DrawLine(Margin, Y, W - Margin, Y, FLinearColor(1.0f, 0.78f, 0.35f, 0.4f), 1.0f);
	Y += 14.0f;
	if (Missions.Num() == 0)
	{
		DrawWrapped(LoadError.IsEmpty() ? FString(TEXT("No missions.")) : TEXT("The missions don't load: ") + LoadError, Margin, Y, W - 2.0f * Margin, Medium, Bad);
		DrawText(TEXT("Q quit"), Dim, Margin, H - Margin, Medium);
		return;
	}

	// The list, by group.
	const float ListW = W * 0.38f;
	const float Top = Y;
	RowBoxes.SetNum(Missions.Num());
	FString Group;
	for (int32 I = 0; I < Missions.Num(); ++I)
	{
		const FSimMission& M = Missions[I];
		if (M.GroupId != Group)
		{
			Group = M.GroupId;
			Y += I == 0 ? 0.0f : 10.0f;
			DrawText(M.GroupLabel.ToUpper(), Amber, Margin, Y, Medium);
			Y += 26.0f;
		}
		const float RowH = 24.0f;
		RowBoxes[I] = FBox2D(FVector2D(Margin, Y - 2.0f), FVector2D(Margin + ListW, Y + RowH - 2.0f));
		if (I == Selected)
		{
			DrawRect(FLinearColor(1.0f, 0.78f, 0.35f, 0.18f), Margin - 6.0f, Y - 2.0f, ListW, RowH);
		}
		DrawText(M.Title, I == Selected ? Paper : Dim, Margin + 8.0f, Y, Medium);
		Y += RowH;
	}

	// The selected mission.
	const FSimMission& M = Missions[Selected];
	const float X = Margin + ListW + Margin;
	const float Width = W - X - Margin;
	Y = Top;
	Y = DrawWrapped(M.Name, X, Y, Width, Medium, Paper, 4.0f) + 8.0f;
	Y = DrawWrapped(M.Description, X, Y, Width, Small, Paper, 3.0f) + 12.0f;
	Y = DrawWrapped(M.GroupNotes, X, Y, Width, Small, Dim, 3.0f) + 18.0f;
	const TArray<FStartChoice> Choices = StartChoices(M);
	if (Choices.IsValidIndex(StartIndex))
	{
		DrawText(TEXT("Start as"), Amber, X, Y, Medium);
		Y += 26.0f;
		DrawText(FString::Printf(TEXT("<  %s  >"), *Choices[StartIndex].Label), Paper, X, Y, Medium);
		Y += 26.0f;
		DrawText(FString::Printf(TEXT("%d of %d: Start shows the whole crew to choose from (Left and Right here)"), StartIndex + 1, Choices.Num()), Dim, X, Y, Small);
		Y += 30.0f;
	}
	// The helper: what the seat's NPC would do, highlighted like a lesson's step (docs/crew/14_HELPER.md).
	DrawText(TEXT("Helper"), Amber, X, Y, Medium);
	Y += 26.0f;
	const FString HelperLine = FString::Printf(TEXT("<  %s  >"), *USimWorldSubsystem::HelperLevelLabel(USimWorldSubsystem::GetHelperPreference()));
	float Hw = 0.0f;
	float Hh = 0.0f;
	GetTextSize(HelperLine, Hw, Hh, Medium);
	HelperBox = FBox2D(FVector2D(X, Y - 2.0f), FVector2D(X + Hw, Y + Hh + 2.0f));
	DrawText(HelperLine, Paper, X, Y, Medium);
	Y += 26.0f;
	DrawText(TEXT("H turns it: the switch, wheel, order or report your seat's crewman would take next, lit in the cabin"), Dim, X, Y, Small);
	Y += 30.0f;
	// Faults that come about by themselves (docs/FAULTS.md): on unless turned off here.
	DrawText(TEXT("Faults"), Amber, X, Y, Medium);
	Y += 26.0f;
	const FString FaultsLine = FString::Printf(TEXT("<  %s  >"), USimWorldSubsystem::GetFaultsPreference() ? TEXT("On") : TEXT("Off"));
	float Fw = 0.0f;
	float Fh = 0.0f;
	GetTextSize(FaultsLine, Fw, Fh, Medium);
	FaultsBox = FBox2D(FVector2D(X, Y - 2.0f), FVector2D(X + Fw, Y + Fh + 2.0f));
	DrawText(FaultsLine, Paper, X, Y, Medium);
	Y += 26.0f;
	DrawText(TEXT("F turns it: the vehicle's blocks fail by chance, by their hours, heat and maintenance; the crew finds them by its checks"), Dim, X, Y, Small);
	Y += 30.0f;
	// The time of day (roadmap R7): by the scenario's own sun at its place and date.
	DrawText(TEXT("Time of day"), Amber, X, Y, Medium);
	Y += 26.0f;
	const FString TimeLine = M.bTimeFixed ? TimeLabel() : FString::Printf(TEXT("<  %s  >"), *TimeLabel());
	float Tw = 0.0f;
	float Th = 0.0f;
	GetTextSize(TimeLine, Tw, Th, Medium);
	TimeBox = M.bTimeFixed ? FBox2D(ForceInit) : FBox2D(FVector2D(X, Y - 2.0f), FVector2D(X + Tw, Y + Th + 2.0f));
	DrawText(TimeLine, M.bTimeFixed ? Dim : Paper, X, Y, Medium);
	Y += 26.0f;
	DrawText(M.bTimeFixed ? FString(TEXT("This mission plays at its own time.")) : FString(TEXT("T turns it: the light, the TV, the night march and the sky all follow the sun")),
		Dim, X, Y, Small);
	Y += 30.0f;
	const float Bw = 160.0f;
	const float Bh = 34.0f;
	StartBox = FBox2D(FVector2D(X, Y), FVector2D(X + Bw, Y + Bh));
	DrawRect(FLinearColor(1.0f, 0.78f, 0.35f, 0.85f), X, Y, Bw, Bh);
	DrawText(TEXT("Start"), FLinearColor(0.05f, 0.05f, 0.04f, 1.0f), X + 52.0f, Y + 7.0f, Medium);

	const float BoxW = FMath::Min(460.0f, W * 0.32f);
	DrawCampaignBox(W - Margin - BoxW, H - Margin - 250.0f, BoxW);

	DrawText(TEXT("Up / Down a mission    H the helper    T the time of day (, . the hour)    Enter choose who to play    1-4 a campaign, C continue (Shift: the air war's developer screen)    Q quit    (in a mission: Esc for the menu)"),
		Dim, Margin, H - Margin, Small);

	if (bChoosingCrew)
	{
		DrawCrewChoice(W, H);
	}
}

namespace
{
	const TCHAR* const CampaignFactions[] = {TEXT("rebels"), TEXT("neutral"), TEXT("warsaw_pact"), TEXT("nato")};
}

void ASimMissionMenuHUD::StartCampaign(int32 Index)
{
	USimAirCampaignSubsystem* AirWar = GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<USimAirCampaignSubsystem>() : nullptr;
	if (AirWar == nullptr || Index < 0 || Index >= 4)
	{
		return;
	}
	FString Error;
	const int32 Seed = 1 + static_cast<int32>(FDateTime::Now().GetTicks() % 100000);
	if (!AirWar->NewCampaign(CampaignFactions[Index], Seed, Error))
	{
		LoadError = TEXT("The campaign doesn't start: ") + Error;
		return;
	}
	USimAirCampaignSubsystem::OpenCampaignScreen(this);
}

void ASimMissionMenuHUD::ContinueCampaign()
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
			LoadError = Error.IsEmpty() ? FString(TEXT("No campaign to continue.")) : TEXT("The saved campaign does not load: ") + Error;
			return;
		}
	}
	USimAirCampaignSubsystem::OpenCampaignScreen(this);
}

void ASimMissionMenuHUD::NewCampaign(int32 Index)
{
	if (!CampaignChoices.IsValidIndex(Index))
	{
		return;
	}
	const FSimCampaignChoice& C = CampaignChoices[Index];
	if (!C.bPlayable)
	{
		CampaignNote = FString::Printf(TEXT("%s: not yet, %s."), *C.Label, *C.NotYet);
		return;
	}
	// The crew to choose from is the war's opening mission's (the battery's post and its people).
	const FString MissionId = FPaths::GetBaseFilename(C.Mission);
	int32 Found = INDEX_NONE;
	for (int32 I = 0; I < Missions.Num(); ++I)
	{
		if (Missions[I].Id == MissionId)
		{
			Found = I;
		}
	}
	if (Found == INDEX_NONE)
	{
		CampaignNote = FString::Printf(TEXT("The campaign's mission %s is not in the missions list."), *MissionId);
		return;
	}
	Selected = Found;
	StartIndex = DefaultStart(Missions[Selected]);
	ResetTime();
	CampaignWar = TEXT("new:") + C.Id;
	CampaignLabel = FString::Printf(TEXT("A campaign against %s. %s"), *C.Label.ToLower(), *C.Line);
	CampaignNote.Reset();
	UE_LOG(LogSAM3D, Log, TEXT("Missions menu: a new campaign against %s: choosing who to play"), *C.Id);
	OpenCrewChoice();
}

void ASimMissionMenuHUD::ContinueSavedCampaign()
{
	if (!bHasSavedCampaign)
	{
		CampaignNote = TEXT("No campaign is saved yet: 1 starts one.");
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

void ASimMissionMenuHUD::DrawCampaignBox(float X, float Y, float Width)
{
	UFont* Medium = GEngine->GetMediumFont();
	UFont* Small = GEngine->GetSmallFont();
	DrawRect(FLinearColor(1.0f, 0.78f, 0.35f, 0.1f), X - 10.0f, Y - 6.0f, Width + 20.0f, 240.0f);
	DrawText(TEXT("CAMPAIGN"), Amber, X, Y, Medium);
	Y += 26.0f;
	Y = DrawWrapped(TEXT("Battery 21's war against one enemy: its raids come when they come, and you know only what reaches you. Saved at each evening briefing."),
		X, Y, Width, Small, Dim, 2.0f) + 6.0f;
	CampaignBoxes.SetNum(5);
	for (int32 I = 0; I < 4; ++I)
	{
		if (!CampaignChoices.IsValidIndex(I))
		{
			CampaignBoxes[I] = FBox2D(ForceInit);
			continue;
		}
		const FSimCampaignChoice& C = CampaignChoices[I];
		CampaignBoxes[I] = FBox2D(FVector2D(X - 4.0f, Y - 2.0f), FVector2D(X + Width, Y + 20.0f));
		DrawText(FString::Printf(TEXT("%d  %s%s"), I + 1, *C.Label, C.bPlayable ? TEXT("") : TEXT("   (not yet)")), C.bPlayable ? Paper : Dim, X, Y, Small);
		Y += 22.0f;
	}
	if (bHasSavedCampaign)
	{
		FString Against = SavedCampaignAdversary;
		for (const FSimCampaignChoice& C : CampaignChoices)
		{
			if (C.Id == SavedCampaignAdversary)
			{
				Against = C.Label.ToLower();
			}
		}
		CampaignBoxes[4] = FBox2D(FVector2D(X - 4.0f, Y - 2.0f), FVector2D(X + Width, Y + 20.0f));
		DrawText(FString::Printf(TEXT("C  Continue: %s, against %s, as the %s"), *SavedCampaignLabel, *Against, *SavedCampaignSeat.Replace(TEXT("_"), TEXT(" "))),
			Amber, X, Y, Small);
		Y += 22.0f;
	}
	else
	{
		CampaignBoxes[4] = FBox2D(ForceInit);
	}
	if (!CampaignNote.IsEmpty())
	{
		DrawWrapped(CampaignNote, X, Y + 4.0f, Width, Small, Bad, 2.0f);
	}
}

void ASimMissionMenuHUD::RunScriptedCheck(float DeltaSeconds)
{
	TestClock += DeltaSeconds;
	if (TestStep == 0 && TestClock >= 4.0f)
	{
		FScreenshotRequest::RequestScreenshot(FPaths::Combine(TestFolder, TEXT("menu.png")), false, false);
		UE_LOG(LogSAM3D, Log, TEXT("Missions menu check: menu.png"));
		TestStep = 1;
	}
	else if (TestStep == 1 && TestClock >= 6.0f)
	{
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
		if (Parts[0] == TEXT("campaign"))
		{
			// campaign:<adversary>:<seat> (track O, O1): a new campaign's crew choice, the seat picked in it.
			for (int32 I = 0; I < CampaignChoices.Num(); ++I)
			{
				if (CampaignChoices[I].Id == Parts[1])
				{
					NewCampaign(I);
				}
			}
			const TArray<FStartChoice> Choices = CampaignWar.IsEmpty() ? TArray<FStartChoice>() : StartChoices(Missions[Selected]);
			bool bSeat = false;
			for (int32 I = 0; I < Choices.Num(); ++I)
			{
				if (Choices[I].Seat == Parts[2])
				{
					StartIndex = I;
					bSeat = true;
				}
			}
			UE_LOG(LogSAM3D, Log, TEXT("Missions menu check: pick %s -> %s"), *TestPick, bSeat ? TEXT("found") : TEXT("NOT FOUND"));
			if (!bSeat)
			{
				FGenericPlatformMisc::RequestExit(false);
				return;
			}
			TestStep = 2;
			return;
		}
		const bool bFound = Select(Parts[0], Parts[1], Parts[2]);
		UE_LOG(LogSAM3D, Log, TEXT("Missions menu check: pick %s -> %s"), *TestPick, bFound ? TEXT("found") : TEXT("NOT FOUND"));
		if (!bFound)
		{
			FGenericPlatformMisc::RequestExit(false);
			return;
		}
		OpenCrewChoice();  // the crew, as a player sees it after Start (photographed with the pick)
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
		bChoosingCrew = false;
		StartSelected();
	}
}
