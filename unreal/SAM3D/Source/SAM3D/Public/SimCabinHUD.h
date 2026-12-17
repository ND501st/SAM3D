#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SimCabinHUD.generated.h"

/** The held map's view, its cached map and the commander's draft (SimHeldMap.cpp). */
struct FSimHeldMapState;

/**
 * The player's HUD: in the cabin a crosshair, the name and state of the control under it, feedback from the last action
 * and the key help; outside, the camera view's name (F1-F11). Everywhere the radio lines, the time compression, the
 * tutorial guide's step (N skips it) and the keys card (G).
 */
UCLASS()
class SAM3D_API ASimCabinHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

	/** Show every key (toggled with G). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Guide")
	bool bShowKeys = false;

	/** Show the PU-12 plotting board (toggled with B). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Board")
	bool bShowBoard = false;

	/** The seat's map case open (toggled with O): the papers the chain of command has handed in (roadmap P1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Command")
	bool bShowMapCase = false;
	/** The map was taken out of the open map case: folded, it goes back into it. */
	bool bMapFromCase = false;

	/** The holder's map full screen (toggled with M; track O, O2): the sheet with what reached him, each mark's source on
	 *  hover; at the battery commander's seat his decision drawn on it and the combat order given from it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Command")
	bool bShowHeldMap = false;

	/** The reveal full screen (V in the campaign's pause menu; track O, O5): what our side believed beside the truth. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Campaign")
	bool bShowReveal = false;


	/** The lesson card's lower edge this frame (0: no card); the crew menu opens below it. */
	float GuideBottom = 0.0f;

	/** Radio lines shown at the bottom left, and how long one stays (sim seconds): a subtitle of what is being said, not a
	 * record. In the PU-12M the record is the radiotelephonist's journal on his table (radio_journal.hpp). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Radio")
	int32 RadioLines = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SAM3D|Radio")
	float RadioLineSeconds = 10.f;

	/** The air-picture net's reports fade much sooner: the plotter writes from what he heard, not from the screen. */
	UPROPERTY(EditAnywhere, Category = "SAM3D|HUD")
	float AirPictureLineSeconds = 6.f;

private:
	int32 ArrivalFrames = 0;
	/** The radio lines, the newest at the bottom, ending above Bottom (clear of the PU-12M's aids); with bGloss (the
	 *  helper on) what a line's abbreviations and azimuths mean, under it. */
	void DrawRadio(class USimWorldSubsystem* Sim, class UFont* Font, float Bottom, const FString& Station, bool bGloss = false);
	/** The radio journal's page held up before the eyes: ruled paper, the entries in the radiotelephonist's hand, the line
	 * being written with its printed words and a box for each group of digits. */
	void DrawJournal(class USimWorldSubsystem* Sim, const class ASimOsaVehicle* Vehicle);
	/** The player's own voice paths, bottom left (his headset, his box, its lamps, a call): returns the height drawn. */
	float DrawComms(class USimWorldSubsystem* Sim, const class ASimOsaVehicle* Vehicle, class UFont* Font, float Bottom);
	/** Where the PU-12M's aids start at this seat (the radio lines stay above it); the screen's foot otherwise. */
	float PostAidsTop(class USimWorldSubsystem* Sim, const class ASimOsaVehicle* Vehicle) const;
	/** A faint dark backing for a block of text over the bright instruments. */
	void DrawBacking(float X, float Y, float W, float H);
	void DrawCrew(const class ASimOsaVehicle* Vehicle, class UFont* Font);
	/** The radial crew menu (Caps Lock), over the middle of the view. */
	void DrawCrewMenu(const class ASimOsaVehicle* Vehicle, class UFont* Font);
	/** The PU-12 board (B); in a launcher the designations heard, and beside them what the seat's crewman knows of the air
	 *  (his own picture: what I've heard). */
	void DrawBoard(class USimWorldSubsystem* Sim, class UFont* Font, const FString& Station);
	/** The seat's map case (O): the newest paper on top, read in full; the others' titles under it, leafed through with
	 *  PgUp/PgDn. At the battery commander's seat in the post the pile ends in the day's marks for his crews (track O,
	 *  O5): Up/Down a crew, Left/Right his mark. Closed, a line when a paper has come in since it was last opened. */
	void DrawMapCase(class USimWorldSubsystem* Sim, class UFont* Font, const FString& Station, class APlayerController* Pc);
	/** Papers in the map case when it was last open (a new one is pointed out). */
	int32 PapersRead = 0;
	/** How many sheets down the pile the case is open at (0: the newest). */
	int32 MapCaseBack = 0;
	/** The crew picked on the marks sheet. */
	int32 MarkRow = 0;
	void DrawPost(class USimWorldSubsystem* Sim, const class ASimOsaVehicle* Vehicle, class UFont* Font);
	/** The camera view's name, the view's last note and the time compression, at the top. */
	void DrawView(class USimWorldSubsystem* Sim, const class ASimOsaVehicle* Vehicle);
	/** The lesson's step card (docs/research/TUTORIAL_DESIGN_2026-10.md): where it is, the action in one line, the
	 *  control and its position, what for, and a status line that always says what happens next. Top right (the left
	 *  while the board is up). */
	void DrawGuide(class USimWorldSubsystem* Sim, const class ASimOsaVehicle* Vehicle);
	/** The step's control on the screen: a bracket round it with the position to set beside it, or an arrow at the
	 *  screen's edge pointing to it when it is out of view. */
	void DrawLessonMarker(const struct FSimTutorialStep& Step, const class ASimOsaVehicle* Vehicle);
	/** A wheel step: where the wheel is against the mark, and which way to turn it. Its height; drawn only with bDraw.
	 *  S is the card's size factor, TextScale its words'. */
	float DrawWheelGauge(const struct FSimTutorialStep& Step, float X, float Y, float Width, float S, float TextScale, bool bDraw);
	/** A tick, drawn (the engine's font has no glyph for one); its box is Size square from the top left. */
	void DrawTick(float X, float Y, float Size, const FLinearColor& Color);
	/** An arrowhead pointing along Dir, its tip at Tip. */
	void DrawArrowhead(FVector2f Tip, FVector2f Dir, float Size, const FLinearColor& Color, float Thickness);
	/** Every key, by what it is for (G). */
	void DrawKeys(const class ASimOsaVehicle* Vehicle);
	/** Text broken into lines no wider than Width. */
	TArray<FString> Wrap(const FString& Text, float Width, class UFont* Font, float Scale = 1.0f);
	/** Esc in a mission: resume, restart, the missions, quit; the debrief's summary once the scenario has ended. */
	void DrawMissionMenu(class USimWorldSubsystem* Sim, const class ASimOsaVehicle* Vehicle);
	/** The reveal page (V in the campaign's pause menu): the records and the regiment's marks, then the truth's ledgers and
	 *  the enemy's journal, in two columns. */
	void DrawReveal(class USimWorldSubsystem* Sim);
	void DrawInstructor(class USimWorldSubsystem* Sim, const class ASimOsaVehicle* Vehicle);
	/** M: open or close the held map; it takes the mouse (a cursor) and the keys from the cabin. */
	void SetHeldMapOpen(APlayerController* Pc, class ASimOsaVehicle* Vehicle, bool bOpen);
	/** The held map (M): its keys and mouse, then the sheet drawn (SimHeldMap.cpp). */
	void DrawHeldMap(class USimWorldSubsystem* Sim, class ASimOsaVehicle* Vehicle, APlayerController* Pc);
	/** -SimHeldMapShot=<file.png>: once the campaign's task has reached the player, open M and photograph it, then with a
	 *  decision drawn, then quit (one look, track O's O2). */
	void TickHeldMapShot(class USimWorldSubsystem* Sim, class ASimOsaVehicle* Vehicle, APlayerController* Pc);
	TSharedPtr<FSimHeldMapState> HeldMapState;
	bool bHeldMapShotParsed = false;
	FString HeldMapShotFile;
	int32 HeldMapShotStep = 0;
	double HeldMapShotClock = 0.0;
	double PointerFlashUntil = 0.0;

};
