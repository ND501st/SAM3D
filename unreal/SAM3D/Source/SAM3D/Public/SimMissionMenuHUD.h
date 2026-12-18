#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SimWorldSubsystem.h"
#include "SimMissionMenuHUD.generated.h"

/**
 * The game's menu (roadmap M2: a person plays without touching the editor), as menus and submenus (the owner, 27 Nov 2026):
 *
 *   Main      Continue the campaign (when one is saved), Campaign, Missions, Training, Options, Quit
 *   Campaign  the enemy (data/campaign/campaigns.json) > the vehicle (the PU-12M, or the Osa beside it: the campaign's
 *             "osa_mission") > the crewman > ?SimWar=new:<id>?SimSeat=<station> (osa:<station> in the Osa)
 *   Missions  the groups of data/scenarios/missions.json (Training: the tutorial and the drills) > a mission > its
 *             briefing (start, the time of day) > the vehicle (a battery link) > the crewman >
 *             ?SimMission=<id>[?SimVehicle=post][?SimSeat=<station>][?SimTime=...]; a lesson starts in its own seat
 *   Options   the helper (docs/crew/14_HELPER.md) and the faults (docs/FAULTS.md), kept in GameUserSettings.ini
 *
 * Each page is a list on the left and a card on the right telling what the highlighted entry is. Keys: Up/Down (W/S) an
 * entry, Enter (Space) choose it, Left/Right (A/D) turn a setting, Esc (Backspace) back, H the helper, F the faults, T the
 * time of day on a briefing, Q quit from the main page; the mouse highlights and clicks. Shift+1-4 and Shift+C open the air
 * war's developer screen.
 *
 * Scripted check: -SimMenuTest=<folder> photographs the menu (menu.png), then -SimMenuPick=<mission>:<vehicle>:<seat>
 * (or campaign:<adversary>:<seat>, seat osa:<station> for the Osa) goes to that crewman's page, photographs it
 * (menu_pick.png) and starts it; without a pick it quits.
 */
UCLASS()
class SAM3D_API ASimMissionMenuHUD : public AHUD
{
	GENERATED_BODY()

public:
	ASimMissionMenuHUD();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void DrawHUD() override;

	/** Select a mission and where to start in it; false if there is no such mission, vehicle or seat. */
	bool Select(const FString& MissionId, const FString& VehicleId, const FString& SeatId);

	/** Reopen the level with the selected mission. */
	void StartSelected();

	/** The level options that start a mission in that vehicle and seat (seat "" = outside the vehicle), with its tutorial
	 *  guide if it has one (?SimTutorial). */
	static FString OptionsFor(const FString& MissionId, const FString& VehicleId, const FString& SeatId, const FString& Tutorial = FString(),
		const FString& TimeOptions = FString());

	/** The time of day's level options for a mission (roadmap R7): "?SimTime=dusk", "?SimTime=hour?SimHour=17.50", or empty
	 *  for the mission's own time and always for a mission that holds its time (the menu's hold). */
	static FString TimeOptionsFor(const FSimMission& Mission, int32 TimeIndex, float Hour);

	const TArray<FSimMission>& GetMissions() const { return Missions; }

private:
	enum class EPage : uint8
	{
		Main,
		Enemy,    // the campaign's enemy
		Vehicle,  // the campaign's or a battery link mission's vehicle
		Crew,     // who to play
		Groups,   // the missions' or the training's groups
		Missions, // a group's missions
		Brief,    // a mission: start, the time of day
		Options
	};
	struct FFrame
	{
		EPage Page = EPage::Main;
		int32 Highlight = 0;
	};
	/** One entry of a page, and the card shown beside the list while it is highlighted. */
	struct FItem
	{
		FString Label;
		FString Value;
		bool bEnabled = true;
		bool bSetting = false;  // Left and Right turn it
		FString Heading;
		TArray<FString> Body;
		TArray<FString> Bullets;
		FString Note;
		TFunction<void()> Choose;
		TFunction<void(int32)> Turn;
	};
	struct FStartChoice
	{
		FString Vehicle;
		FString Seat;
		FString Label;
		FString Title;  // the crewman (the crew data's title), "" outside
		TArray<FString> Duties;
		bool bCommands = false;
	};
	/** One enemy of the game's campaign (track O, O1) and the vehicles it may be played in. */
	struct FCampaign
	{
		FString Id;
		FString Label;
		FString Line;
		FString Mission;     // the PU-12M's mission id (its scenario's base name)
		FString OsaMission;  // the Osa's beside it, "" none
		bool bPlayable = false;
		FString NotYet;
	};

	TArray<FStartChoice> StartChoices(const FSimMission& Mission) const;
	int32 DefaultStart(const FSimMission& Mission) const;

	// The pages.
	TArray<FItem> BuildItems();
	void AddMainItems(TArray<FItem>& Out);
	void AddEnemyItems(TArray<FItem>& Out);
	void AddVehicleItems(TArray<FItem>& Out);
	void AddCrewItems(TArray<FItem>& Out);
	void AddGroupItems(TArray<FItem>& Out);
	void AddMissionItems(TArray<FItem>& Out);
	void AddBriefItems(TArray<FItem>& Out);
	void AddOptionItems(TArray<FItem>& Out);
	FString PageTitle(EPage Page) const;
	FString PageQuestion(EPage Page) const;
	void Push(EPage Page, int32 Highlight = 0);
	void Back();
	EPage CurrentPage() const { return Stack.Num() > 0 ? Stack.Last().Page : EPage::Main; }
	int32& Highlight();

	// What the pages chose.
	bool bTrainingSection = false;
	FString GroupId;
	FString MissionVehicle;  // a battery link mission's vehicle ("" the mission's only one)
	int32 CampaignIndex = INDEX_NONE;
	FString CampaignVehicle;  // "post" or "osa"
	/** The crew a campaign is played with: the PU-12M's (its mission's) or the Osa's. */
	const FSimMissionVehicle* CampaignCrewVehicle(const FCampaign& C, const FString& Vehicle) const;
	int32 MissionIndexOf(const FString& Id) const;
	/** A mission's crewmen in the vehicle chosen (index into StartChoices). */
	TArray<int32> MissionCrew() const;

	// Starting.
	void StartCampaignSeat(const FString& Seat);
	void ContinueSavedCampaign();
	/** The air war's developer screen (Shift+1-4): a campaign against adversary 0-3 and its screen; Shift+C continues. */
	void StartAirWarScreen(int32 Index);
	void ContinueAirWarScreen();

	// Settings.
	void CycleHelper();
	void ToggleFaults();
	void ResetTime();
	void CycleTime(int32 Step);
	bool HourChosen() const;
	FString TimeLabel() const;

	// Drawing and input.
	void HandleInput();
	float DrawWrapped(const FString& Text, float X, float Y, float Width, UFont* Font, const FLinearColor& Colour, float LineGap = 2.0f);
	void DrawCard(const FItem& Item, float X, float Y, float W, float H);
	FString SavedSeatLabel() const;
	TArray<FBox2D> ItemBoxes;
	FBox2D DetailBox = FBox2D(ForceInit);
	FString DetailItem;
	FBox2D BackBox = FBox2D(ForceInit);
	FVector2D LastMouse = FVector2D(-1.0f, -1.0f);
	int32 Scroll = 0;

	TArray<FFrame> Stack;
	TArray<FSimMission> Missions;
	TArray<FCampaign> Campaigns;
	FString LoadError;
	/** Why the last choice did nothing (not yet playable, nothing saved), shown under the list until the page changes. */
	FString Note;
	bool bHasSavedCampaign = false;
	FString SavedCampaignLabel;
	FString SavedCampaignAdversary;
	FString SavedCampaignSeat;

	int32 Selected = 0;
	int32 StartIndex = 0;
	int32 TimeIndex = 0;
	float TimeHour = 10.5f;

	void RunScriptedCheck(float DeltaSeconds);
	FString TestFolder;
	FString TestPick;
	float TestClock = 0.0f;
	int32 TestStep = 0;
	FString TestCampaignSeat;
};
